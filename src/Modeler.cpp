#include "Modeler.hpp"
#include "Draw.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
constexpr float pi = 3.14159265358979323846f;
constexpr std::array<float, 3> clay{0.63f, 0.32f, 0.21f};
constexpr std::array<std::array<float, 3>, 3> finishes{{
    {{0.93f, 0.92f, 0.88f}}, {{0.37f, 0.68f, 0.59f}}, {{0.18f, 0.21f, 0.28f}}
}};

Vec3 normal(Vec3 n) {
    const float length = std::sqrt(n.x*n.x + n.y*n.y + n.z*n.z);
    if (length < 1e-8f) return {};
    return {n.x/length, n.y/length, n.z/length};
}
Vec3 faceNormal(Vec3 a, Vec3 b, Vec3 c) {
    b = {b.x-a.x, b.y-a.y, b.z-a.z};
    c = {c.x-a.x, c.y-a.y, c.z-a.z};
    return normal({b.y*c.z-b.z*c.y, b.z*c.x-b.x*c.z, b.x*c.y-b.y*c.x});
}

ProfilePoint blend(ProfilePoint a, ProfilePoint b, float t) {
    return {a.radius+(b.radius-a.radius)*t, a.height+(b.height-a.height)*t};
}
std::vector<ProfilePoint> interpolate(const std::vector<ProfilePoint>& points, int mode) {
    if (mode == 0 || points.size() < 3) return points;
    std::vector<ProfilePoint> result;
    if (mode == 2) {
        for (int step = 0; step <= 48; ++step) {
            auto row = points;
            for (std::size_t n = row.size(); n > 1; --n)
                for (std::size_t j = 0; j+1 < n; ++j) row[j] = blend(row[j],row[j+1],step/48.0f);
            result.push_back(row.front());
        }
        return result;
    }
    for (std::size_t i = 0; i+1 < points.size(); ++i) {
        const auto a = points[i ? i-1 : i], b = points[i], c = points[i+1];
        const auto d = points[std::min(i+2, points.size()-1)];
        for (int step = 0; step < 8; ++step) {
            const float t = step/8.0f;
            auto sample = [t](float a, float b, float c, float d) {
                return b + .5f*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(-a+3*b-3*c+d)));
            };
            result.push_back({std::max(0.f,sample(a.radius,b.radius,c.radius,d.radius)),
                              std::clamp(sample(a.height,b.height,c.height,d.height),b.height,c.height)});
        }
    }
    result.push_back(points.back());
    return result;
}

Mesh revolve(const std::vector<ProfilePoint>& points, int sweep) {
    Mesh mesh;
    if (points.size() < 2) return mesh;
    mesh.minY = points.front().height;
    mesh.maxY = points.back().height;
    for (auto p : points) mesh.maxRadius = std::max(mesh.maxRadius,p.radius);
    constexpr int slices = 48;
    auto vertex = [&](std::size_t row, int slice) {
        const auto p = points[row];
        const float angle = sweep*pi/180 * (slice == slices && sweep == 360 ? 0 : slice)/slices;
        const float c = std::cos(angle), s = std::sin(angle);
        const auto low = points[row ? row-1 : 0];
        const auto high = points[std::min(row+1, points.size()-1)];
        const float dy = high.height-low.height;
        const float dr = high.radius-low.radius;
        const auto n = p.radius == 0 ? normal({0,-dr,0}) : normal({dy*c,-dr,dy*s});
        return Vertex{{p.radius*c,p.height,p.radius*s},n};
    };
    auto add = [&](Vertex a, Vertex b, Vertex c) {
        const auto n = faceNormal(a.position,b.position,c.position);
        if (n.x || n.y || n.z) mesh.triangles.push_back({a,b,c});
    };
    for (std::size_t row = 0; row+1 < points.size(); ++row) {
        for (int slice = 0; slice < slices; ++slice) {
            auto a = vertex(row,slice), b = vertex(row+1,slice);
            auto c = vertex(row+1,slice+1), d = vertex(row,slice+1);
            add(a,b,c);
            add(a,c,d);
        }
    }
    return mesh;
}

struct Panel {
    float axis, top, bottom, span;
    Panel(int w, int h) : axis(w*.11f), top(std::min(126.f,h*.35f)), bottom(std::max(h-118.f,h*.65f)),
                         span(std::min(w*.32f, (bottom-top)*.85f)) {}
    ProfilePoint point(int x, int y) const {
        return {std::clamp((x-axis)/span,0.f,1.f),std::clamp((bottom-y)/(bottom-top),0.f,1.f)};
    }
    float x(ProfilePoint p) const { return axis + p.radius*span; }
    float y(ProfilePoint p) const { return bottom - p.height*(bottom-top); }
};
}

Mesh loadObject(const std::filesystem::path& file, const std::vector<ProfilePoint>& fallback) {
    std::ifstream input(file);
    std::vector<ProfilePoint> points;
    ProfilePoint point;
    while (input >> point.radius >> point.height) {
        if (point.radius < 0 || !std::isfinite(point.radius) || !std::isfinite(point.height) ||
            (!points.empty() && point.height < points.back().height)) return revolve(fallback,360);
        points.push_back(point);
    }
    if (!input.eof() || points.size() < 2 || points.front().height >= points.back().height)
        return revolve(fallback,360);
    auto mesh = revolve(points,360);
    return mesh.triangles.empty() ? revolve(fallback,360) : mesh;
}

void drawObject(const Mesh& mesh, float x, float y, float z, float height, float angle, bool smooth) {
    if (mesh.triangles.empty() || mesh.maxY <= mesh.minY) return;
    const float scale = height/(mesh.maxY-mesh.minY);
    glPushMatrix();
    glTranslatef(x,y,z);
    glRotatef(angle,0,1,0);
    glScalef(scale,scale,scale);
    glTranslatef(0,-mesh.minY,0);
    glBegin(GL_TRIANGLES);
    for (const auto& triangle : mesh.triangles) {
        const auto face = faceNormal(triangle[0].position, triangle[1].position, triangle[2].position);
        for (const auto& v : triangle) {
            const auto n = smooth && (v.normal.x || v.normal.y || v.normal.z) ? v.normal : face;
            glNormal3f(n.x,n.y,n.z);
            glVertex3f(v.position.x,v.position.y,v.position.z);
        }
    }
    glEnd();
    glPopMatrix();
}

void Modeler::begin(int pedestal) {
    slot = pedestal;
    selected = -1;
    palette = 0;
    firing = -1;
    dragging = false;
    points.clear();
    rebuild();
}
void Modeler::rebuild() {
    auto sorted = points;
    std::stable_sort(sorted.begin(),sorted.end(),[](auto a, auto b) {return a.height < b.height;});
    draft = revolve(interpolate(sorted,curve),sweep);
}
void Modeler::key(unsigned char key) {
    if (firing >= 0) return;
    switch (key) {
        case '\r':
            if (points.size() >= 2 && !draft.triangles.empty() && draft.maxY-draft.minY >= .04f)
                firing = 0;
            return;
        case '1': case '2': case '3': palette = key-'1'; return;
        case 'f': smooth = !smooth; return;
        case 'g': wire = !wire; return;
        case 'c': curve = (curve+1)%3; break;
        case '[': sweep = std::max(30,sweep-15); break;
        case ']': sweep = std::min(360,sweep+15); break;
        case 8: case 127:
            if (selected >= 0) { points.erase(points.begin()+selected); selected = -1; }
            break;
        default: return;
    }
    rebuild();
}
bool Modeler::update(double dt) {
    if (firing < 0) return false;
    firing += dt;
    if (firing < 1) return false;
    works[slot] = std::move(draft);
    colors[slot] = finishes[palette];
    return true;
}

void Modeler::mouse(int button, int state, int x, int y, int w, int h) {
    if (firing >= 0) return;
    if (state == GLUT_UP) { dragging = false; return; }
    const Panel panel(w,h);
    if (x < panel.axis-10 || x > panel.axis+panel.span+10 || y < panel.top-10 || y > panel.bottom+10)
        return;
    selected = -1;
    float nearest = 13;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const float gap = std::hypot(x-panel.x(points[i]),y-panel.y(points[i]));
        if (gap < nearest) { nearest = gap; selected = static_cast<int>(i); }
    }
    if (button == GLUT_RIGHT_BUTTON) { key(127); return; }
    if (button != GLUT_LEFT_BUTTON) return;
    if (selected < 0 && points.size() < 64) {
        selected = static_cast<int>(points.size());
        points.push_back(panel.point(x,y));
    }
    dragging = selected >= 0;
    rebuild();
}
void Modeler::drag(int x, int y, int w, int h) {
    if (!dragging || firing >= 0 || selected < 0) return;
    points[selected] = Panel(w,h).point(x,y);
    rebuild();
}

void Modeler::draw(int w, int h, double animation) const {
    const Panel panel(w,h);
    const int split = int(w*.52f);
    glViewport(split,0,w-split,h);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    for (int i = 1; i <= 4; ++i) glDisable(GL_LIGHT0+i);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(40,double(w-split)/h,.05,100);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const float diameter = draft.maxY > draft.minY ? 2.7f*draft.maxRadius/(draft.maxY-draft.minY) : 0.f;
    const double zoom = std::max(1.0, double(diameter)*h/(3.0*(w-split)));
    gluLookAt(3*zoom,.65+1.45*zoom,4*zoom,0,.65,0,0,1,0);
    const GLfloat lighting[]{1,.91f,.8f,1}, ambient[]{.38f,.38f,.38f,1}, pos[]{2,4,3,1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    glLightfv(GL_LIGHT0,GL_POSITION,pos);
    glLightfv(GL_LIGHT0,GL_DIFFUSE,lighting);
    glLightf(GL_LIGHT0,GL_QUADRATIC_ATTENUATION,0);
    const double progress = std::clamp(firing,0.0,1.0);
    std::array<float,3> color{};
    for (int i = 0; i < 3; ++i) color[i] = float(clay[i]+(finishes[palette][i]-clay[i])*progress);
    glColor3fv(color.data());
    if (wire) glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
    drawObject(draft,0,0,0,1.35f,float(animation*35),smooth);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);

    glViewport(0,0,w,h);
    overlay(w,h);
    glColor3f(.07f,.09f,.12f); rect(0,0,float(split),float(h));
    glColor3f(.16f,.22f,.27f);
    for (int i = 0; i <= 8; ++i) {
        rect(panel.axis+panel.span*i/8,panel.top,1,panel.bottom-panel.top);
        rect(panel.axis,panel.top+(panel.bottom-panel.top)*i/8,panel.span,1);
    }
    glColor3f(.56f,.73f,.76f); rect(panel.axis,panel.top,2,panel.bottom-panel.top);
    auto profile = points;
    std::stable_sort(profile.begin(),profile.end(),[](auto a, auto b) { return a.height < b.height; });
    glColor3f(.95f,.72f,.48f);
    glBegin(GL_LINE_STRIP);
    for (auto p : interpolate(profile,curve)) glVertex2f(panel.x(p),panel.y(p));
    glEnd();
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (int(i) == selected) glColor3f(1,1,.74f); else glColor3f(.86f,.62f,.44f);
        rect(panel.x(points[i])-4,panel.y(points[i])-4,8,8);
    }
    glColor3f(.96f,.92f,.82f);
    label(24,42,"POTTERY WORKSHOP",GLUT_BITMAP_TIMES_ROMAN_24);
    label(24,72,"Pedestal "+std::to_string(slot+1)+" / 4");
    label(24,98,"Click to add  |  Drag to move  |  Right click to delete",GLUT_BITMAP_HELVETICA_12);
    const char* names[]{"Linear","Catmull-Rom","Bezier"};
    label(24,h-82,std::string("C: ")+names[curve]+"   F: "+(smooth?"Smooth":"Flat")+
          "   G: Wire   [ / ]: "+std::to_string(sweep)+" deg",GLUT_BITMAP_HELVETICA_12);
    label(24,h-62,"1: Porcelain   2: Celadon   3: Black glaze",GLUT_BITMAP_HELVETICA_12);
    glColor3fv(finishes[palette].data()); rect(24,h-46,18,18);
    glColor3f(.96f,.92f,.82f);
    label(53,h-32,firing >= 0 ? "Firing..." : draft.triangles.empty() || draft.maxY-draft.minY < .04f
          ? "Add two points at different heights" : "Enter: Fire pottery");
    label(split+24,h-32,"Tab: Return to gallery",GLUT_BITMAP_HELVETICA_12);
}
