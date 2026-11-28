#include "Gallery.hpp"
#include "Draw.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace {
constexpr float wallHeight = 2.4f;
GLuint texture(bool floor) {
    constexpr int size = 128;
    std::array<unsigned char,size*size*3> rgb{};
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const int grain = ((x*37 + y*53 + x*y*11) % 13)-6;
            int red = 185+grain, green = 179+grain, blue = 162+grain;
            if (floor) {
                const int plank = y/32;
                const int variant = (plank*17)%23;
                const bool seam = y%32 < 2 || (x+plank*41)%128 < 2;
                const int streak = int(8*std::sin(y*2.1 + .75*std::sin(x*.19)));
                red = seam ? 44 : 105+variant+streak+grain;
                green = seam ? 30 : 63+variant+streak+grain;
                blue = seam ? 24 : 39+variant/2+streak+grain;
            } else if (y < 9 || y > 121) {
                red = 91+grain; green = 77+grain; blue = 65+grain;
            }
            const auto i = (y*size+x)*3;
            rgb[i] = static_cast<unsigned char>(red);
            rgb[i+1] = static_cast<unsigned char>(green);
            rgb[i+2] = static_cast<unsigned char>(blue);
        }
    }
    GLuint handle;
    glGenTextures(1,&handle);
    glBindTexture(GL_TEXTURE_2D,handle);
    gluBuild2DMipmaps(GL_TEXTURE_2D,GL_RGB,size,size,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    return handle;
}

void surface(Vec3 p, Vec3 u, Vec3 v, Vec3 n) {
    glNormal3f(n.x,n.y,n.z);
    const bool reverse = (u.y*v.z-u.z*v.y)*n.x + (u.z*v.x-u.x*v.z)*n.y +
                         (u.x*v.y-u.y*v.x)*n.z < 0;
    glBegin(GL_QUADS);
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 4; ++i) {
            constexpr std::array<std::array<int,2>,4> corners{{{0,0},{1,0},{1,1},{0,1}}};
            for (int k = 0; k < 4; ++k) {
                const auto offset = corners[reverse ? 3-k : k];
                const float s=(i+offset[0])*.25f, t=(j+offset[1])*.25f;
                glTexCoord2f(s,t);
                glVertex3f(p.x+u.x*s+v.x*t,p.y+u.y*s+v.y*t,p.z+u.z*s+v.z*t);
            }
        }
    }
    glEnd();
}

void light(GLenum id, Point point, float y, const GLfloat* diffuse, float quadratic) {
    const GLfloat pos[]{float(point.x),y,float(point.z),1};
    glEnable(id);
    glLightfv(id,GL_POSITION,pos);
    glLightfv(id,GL_DIFFUSE,diffuse);
    glLightf(id,GL_CONSTANT_ATTENUATION,1);
    glLightf(id,GL_LINEAR_ATTENUATION,0);
    glLightf(id,GL_QUADRATIC_ATTENUATION,quadratic);
}

void door(const Game& game) {
    const auto p = game.map.exit;
    const int col = int(p.x/2), row = int(p.z/2);
    glPushMatrix();
    glTranslatef(float(p.x),0,float(p.z));
    if (!game.map.wall(col,row+1)) glRotatef(180,0,1,0);
    else if (!game.map.wall(col-1,row)) glRotatef(90,0,1,0);
    else if (!game.map.wall(col+1,row)) glRotatef(-90,0,1,0);
    glTranslatef(0,0,-.98f);
    const GLfloat teal[]{.12f,.48f,.39f,1}, amber[]{.48f,.28f,.10f,1}, dark[]{0,0,0,1};
    glMaterialfv(GL_FRONT_AND_BACK,GL_EMISSION,game.exitOpen()?teal:amber);
    glColor3f(.48f,.35f,.19f);
    auto panel = [](float x,float y,float width,float height) {
        surface({x,y,0},{width,0,0},{0,height,0},{0,0,-1});
    };
    panel(-.97f,0,.13f,2.32f);
    panel(.84f,0,.13f,2.32f);
    panel(-.84f,2.17f,1.68f,.15f);
    glMaterialfv(GL_FRONT_AND_BACK,GL_EMISSION,dark);
    if (!game.exitOpen()) {
        glColor3f(.23f,.15f,.10f);
        panel(-.83f,0,.81f,2.16f);
        panel(.02f,0,.81f,2.16f);
        glMaterialfv(GL_FRONT_AND_BACK,GL_EMISSION,amber);
        glColor3f(.6f,.46f,.23f);
        panel(-.13f,.99f,.09f,.12f);
        panel(.04f,.99f,.09f,.12f);
        glMaterialfv(GL_FRONT_AND_BACK,GL_EMISSION,dark);
    }
    glPopMatrix();
}

// Follow the player along the corridor. Stop before geometry intersects the camera.
double followDistance(const Game& game, Point forward) {
    constexpr double clearance = .18;
    double available = 0;
    for (int step = 1; step <= 26; ++step) {
        const double trial = step*.1;
        const Point camera{game.player.x-forward.x*trial,game.player.z-forward.z*trial};
        for (double dz : {-clearance, clearance}) {
            for (double dx : {-clearance, clearance}) {
                const int col = int(std::floor((camera.x+dx)/Maze::cell));
                const int row = int(std::floor((camera.z+dz)/Maze::cell));
                if (game.map.wall(col,row) || (!game.exitOpen() && game.map.rows[row][col]=='E'))
                    return available;
            }
        }
        for (const auto stand : game.map.pedestals)
            if (distance(stand,camera)<.45+clearance) return available;
        available = trial;
    }
    return available;
}

void drawPlayer(Point at, double yaw) {
    glPushMatrix();
    glTranslatef(float(at.x),0,float(at.z));
    glRotatef(float(-yaw),0,1,0);
    glPushMatrix();
    glTranslatef(0,.69f,0);
    glScalef(.25f,.58f,.19f);
    glColor3f(.12f,.45f,.48f);
    glutSolidSphere(1,16,12);
    glPopMatrix();
    glTranslatef(0,1.27f,0);
    glColor3f(.69f,.48f,.33f);
    glutSolidSphere(.17,16,12);
    glPopMatrix();
}

void minimap(const Game& game, int w, int h) {
    const float size = std::min({189.f,w*.30f,h*.40f,w*.5f-210});
    if (size < 42) return;
    const float tile = size/Maze::size, x = 28, y = h-28-size;
    glColor4f(.035f,.05f,.06f,.94f);
    rect(x-8,y-8,size+16,size+16);
    for (int row = 0; row < Maze::size; ++row) {
        for (int col = 0; col < Maze::size; ++col) {
            if (game.map.wall(col,row)) glColor3f(.13f,.18f,.21f);
            else glColor3f(.47f,.52f,.53f);
            rect(x+col*tile,y+row*tile,tile,tile);
        }
    }
    auto mapX = [&](Point p) { return x+float(p.x/Maze::cell)*tile; };
    auto mapY = [&](Point p) { return y+float(p.z/Maze::cell)*tile; };
    auto marker = [&](Point p,float scale) {
        const float radius = tile*scale*.5f;
        rect(mapX(p)-radius,mapY(p)-radius,2*radius,2*radius);
    };
    if (game.exitOpen()) glColor3f(.26f,.94f,.64f);
    else glColor3f(.99f,.43f,.34f);
    marker(game.map.exit,.85f);
    for (std::size_t i = 0; i < game.map.pedestals.size(); ++i) {
        if (game.lightAge[i] >= 0) glColor3f(.44f,.85f,.66f);
        else glColor3f(.79f,.65f,.96f);
        marker(game.map.pedestals[i],.75f);
    }
    glColor3f(1,.81f,.32f);
    for (std::size_t i = 0; i < game.map.shards.size(); ++i)
        if (!game.collected[i]) marker(game.map.shards[i],.53f);
    const double radians = game.yaw*3.141592653589793/180;
    const float fx = float(std::sin(radians)), fy = -float(std::cos(radians));
    const float px = mapX(game.player), py = mapY(game.player);
    const float r = std::max(4.f,tile*.8f);
    glColor3f(.58f,.95f,1);
    glBegin(GL_TRIANGLES);
    glVertex2f(px+fx*r,py+fy*r);
    glVertex2f(px-fx*r*.52f-fy*r*.60f,py-fy*r*.52f+fx*r*.60f);
    glVertex2f(px-fx*r*.52f+fy*r*.60f,py-fy*r*.52f-fx*r*.60f);
    glEnd();
}

void hud(const Game& game, int w, int h, ViewMode view) {
    overlay(w,h);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(.035f,.05f,.06f,.91f);
    rect(20,20,248,125);
    glColor3f(.79f,.65f,.40f); rect(20,20,3,125);
    glColor3f(.96f,.92f,.81f);
    label(35,45,"MIDNIGHT PORCELAIN",GLUT_BITMAP_HELVETICA_12);
    label(35,74,"Shards  "+std::to_string(game.inventory)+"     Stands  "+std::to_string(game.filled)+"/4");
    std::ostringstream time;
    time << std::fixed << std::setprecision(1) << game.elapsed << " s";
    glColor3f(.73f,.80f,.78f);
    label(35,103,time.str(),GLUT_BITMAP_HELVETICA_12);
    label(35,126,view == ViewMode::FirstPerson ? "V: Switch view  |  First person" : "V: Switch view  |  Third person",
          GLUT_BITMAP_HELVETICA_12);
    if (game.phase == Game::Phase::Playing) minimap(game,w,h);
    if (view == ViewMode::FirstPerson) {
        glColor4f(.92f,.86f,.70f,.65f);
        rect(w/2.f-6,h/2.f,13,1);
        rect(w/2.f,h/2.f-6,1,13);
    }

    std::string prompt;
    if (game.usablePedestal() >= 0) prompt = "TAB    Shape pottery";
    else if (game.nearbyPedestal() >= 0 && game.phase == Game::Phase::Playing)
        prompt = "Two light shards are required";
    else if (game.exitOpen()) prompt = "The exit is open";
    if (!prompt.empty()) {
        glColor4f(.035f,.05f,.06f,.9f);
        rect(w/2.f-169,h-79.f,338,42);
        glColor3f(.98f,.88f,.68f);
        label(w/2.f-148,h-51.f,prompt);
    }
    if (game.phase != Game::Phase::Playing) {
        const bool cleared = game.phase == Game::Phase::Cleared;
        glColor4f(.028f,.041f,.055f,cleared?.69f:.85f);
        rect(0,0,float(w),float(h));
        const float x = w/2.f-255, y = h/2.f-119;
        glColor3f(.77f,.63f,.41f); rect(x,y,510,2);
        glColor3f(.98f,.92f,.80f);
        label(x,y+48,cleared?"THE GALLERY IS LIT":"MIDNIGHT PORCELAIN",GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(.78f,.85f,.83f);
        label(x,y+88,cleared?"Gallery restored in "+time.str():"Gather light shards and shape four ceramics.");
        label(x,y+114,cleared?"All four pieces are on display.":"Two shards activate a pedestal. Fill all four to open the exit.");
        glColor3f(.66f,.75f,.74f);
        label(x,y+160,"W / S: Forward / back     A / D: Strafe     Arrows: Move / turn",GLUT_BITMAP_HELVETICA_12);
        glColor3f(.97f,.81f,.55f);
        label(x,y+202,cleared?"ENTER    Play again":"ENTER    Enter the gallery");
    }
    glDisable(GL_BLEND);
}
}

void Gallery::initialize() {
    walls = texture(false);
    wood = texture(true);
}

void Gallery::draw(const Game& game, const Modeler& modeler, const Mesh& pedestal,
                   const Mesh& shard, int w, int h, ViewMode view) const {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(65,double(w)/h,.05,200);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const auto p = game.player;
    const double angle = game.yaw*3.141592653589793/180;
    const Point forward{std::sin(angle),-std::cos(angle)};
    const double follow = view == ViewMode::ThirdPerson ? followDistance(game,forward) : 0;
    if (follow >= .55) {
        gluLookAt(p.x-forward.x*follow,1.55+follow*.14,p.z-forward.z*follow,
                  p.x+forward.x*1.35,1.1,p.z+forward.z*1.35,0,1,0);
    } else {
        gluLookAt(p.x,1.2,p.z,p.x+forward.x,1.2,p.z+forward.z,0,1,0);
    }
    const float level = game.exitOpen()?.8f:.05f;
    const GLfloat ambient[]{level,level,level,1};
    const GLfloat flashlight[]{.95f,.90f,.76f,1}, exhibit[]{1,.75f,.42f,1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    light(GL_LIGHT0,p,1.5f,flashlight,.17f);
    for (int i = 0; i < 4; ++i) {
        const auto radius = game.radius(i);
        if (radius < .1) glDisable(GL_LIGHT1+i);
        else light(GL_LIGHT1+i,game.map.pedestals[i],2,exhibit,float(4/(radius*radius)));
    }

    glColor3f(1,1,1);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,wood);
    for (int row = 0; row < Maze::size; ++row)
        for (int col = 0; col < Maze::size; ++col)
            if (!game.map.wall(col,row)) surface({col*2.f,0,row*2.f},{2,0,0},{0,0,2},{0,1,0});
    glBindTexture(GL_TEXTURE_2D,walls);
    for (int row = 0; row < Maze::size; ++row) {
        for (int col = 0; col < Maze::size; ++col) {
            if (game.map.wall(col,row)) continue;
            const float x = col*2.f, z = row*2.f;
            const Vec3 up{0,wallHeight,0};
            if (game.map.wall(col,row-1)) surface({x,0,z},{2,0,0},up,{0,0,1});
            if (game.map.wall(col,row+1)) surface({x,0,z+2},{2,0,0},up,{0,0,-1});
            if (game.map.wall(col-1,row)) surface({x,0,z},{0,0,2},up,{1,0,0});
            if (game.map.wall(col+1,row)) surface({x+2,0,z},{0,0,2},up,{-1,0,0});
        }
    }
    glDisable(GL_TEXTURE_2D);
    glColor3f(.29f,.31f,.33f);
    for (int row = 0; row < Maze::size; ++row)
        for (int col = 0; col < Maze::size; ++col)
            if (!game.map.wall(col,row)) surface({col*2.f,wallHeight,row*2.f},{2,0,0},{0,0,2},{0,-1,0});
    door(game);

    for (int i = 0; i < 4; ++i) {
        const Point at = game.map.pedestals[i];
        glColor3f(.69f,.66f,.61f);
        drawObject(pedestal,float(at.x),0,float(at.z),.8f,0);
        if (game.lightAge[i] >= 0) {
            glColor3fv(modeler.getColor(i).data());
            drawObject(modeler.getMesh(i),float(at.x),.8f,float(at.z),.6f,float(game.animation*20));
        }
    }
    const GLfloat gold[]{.92f,.60f,.18f,1}, off[]{0,0,0,1};
    glColor3f(1,.72f,.27f);
    glMaterialfv(GL_FRONT_AND_BACK,GL_EMISSION,gold);
    for (std::size_t i = 0; i < game.map.shards.size(); ++i) {
        if (game.collected[i]) continue;
        const Point at = game.map.shards[i];
        drawObject(shard,float(at.x),float(.9+.1*std::sin(game.animation*2.5)),float(at.z),
                   .3f,float(game.animation*90),false);
    }
    glMaterialfv(GL_FRONT_AND_BACK,GL_EMISSION,off);
    if (follow >= .55) drawPlayer(p,game.yaw);
    hud(game,w,h,view);
}
