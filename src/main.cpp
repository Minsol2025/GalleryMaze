#include "Draw.hpp"
#include "Gallery.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace {
std::filesystem::path dataFolder(const char* executable) {
#ifdef _WIN32
    std::wstring path(32768,L'\0');
    const auto size = GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if (size && size < path.size()) {
        path.resize(size);
        return std::filesystem::path(path).parent_path();
    }
#elif defined(__APPLE__)
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr,&size);
    std::string path(size,'\0');
    if (_NSGetExecutablePath(path.data(),&size) == 0)
        return std::filesystem::canonical(path.c_str()).parent_path();
#else
    std::error_code error;
    const auto path = std::filesystem::read_symlink("/proc/self/exe",error);
    if (!error) return path.parent_path();
#endif
    return std::filesystem::absolute(executable).parent_path();
}

std::unique_ptr<Maze> maze;
std::unique_ptr<Game> game;
Modeler modeler;
Gallery gallery;
double pitch = 0;
int lookButtons = 0, lastMouseX = 0, lastMouseY = 0;
Mesh pedestal, shard;
int width = 1120, height = 700, lastFrame = 0;
std::array<bool,256> keys{}, arrows{};

void display() {
    glViewport(0,0,width,height);
    if (modeler.active()) glClearColor(.086f,.12f,.15f,1);
    else glClearColor(.027f,.033f,.04f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    if (modeler.active()) modeler.draw(width,height,game->animation);
    else gallery.draw(*game,modeler,pedestal,shard,width,height,pitch);
    glutSwapBuffers();
}
void resize(int w,int h) {
    width = std::max(w,1);
    height = std::max(h,1);
}
void tick(int) {
    const int now = glutGet(GLUT_ELAPSED_TIME);
    const double dt = std::clamp((now-lastFrame)/1000.0,0.0,.05);
    lastFrame = now;
    if (modeler.active()) {
        game->advanceTime(dt);
        if (modeler.update(dt)) {
            game->place(modeler.current());
            modeler.cancel();
        }
    } else {
        const double forward = int(keys['w']||arrows[GLUT_KEY_UP])-int(keys['s']||arrows[GLUT_KEY_DOWN]);
        game->update(dt,forward,int(keys['d'])-int(keys['a']),int(arrows[GLUT_KEY_RIGHT])-int(arrows[GLUT_KEY_LEFT]));
    }
    glutPostRedisplay();
    glutTimerFunc(16,tick,0);
}
unsigned char lower(unsigned char key) {
    return key >= 'A' && key <= 'Z' ? key-'A'+'a' : key;
}
void down(unsigned char raw,int,int) {
    const unsigned char key = lower(raw);
    keys[key] = true;
    if (key == 27) { glutLeaveMainLoop(); return; }
    if (key == '\t') {
        lookButtons = 0;
        if (modeler.active()) modeler.cancel();
        else if (const int slot = game->usablePedestal(); slot >= 0) modeler.begin(slot);
        keys.fill(false);
        arrows.fill(false);
        return;
    }
    if (modeler.active()) modeler.key(key);
    else if (key == '\r' && game->phase != Game::Phase::Playing) {
        modeler = Modeler{};
        game->reset();
        pitch = 0;
        lookButtons = 0;
        keys.fill(false);
        arrows.fill(false);
    }
}
void up(unsigned char key,int,int) { keys[lower(key)] = false; }
void specialDown(int key,int,int) {
    if (!modeler.active() && key >= 0 && key < int(arrows.size())) arrows[key] = true;
}
void specialUp(int key,int,int) {
    if (key >= 0 && key < int(arrows.size())) arrows[key] = false;
}
void mouse(int button,int state,int x,int y) {
    if (modeler.active()) {
        modeler.mouse(button,state,x,y,width,height);
        return;
    }
    const int buttonFlag = button == GLUT_LEFT_BUTTON ? 1 : button == GLUT_MIDDLE_BUTTON ? 2 : 0;
    if (buttonFlag == 0) return;
    if (state == GLUT_UP) {
        lookButtons &= ~buttonFlag;
    } else if (game->phase == Game::Phase::Playing) {
        lookButtons |= buttonFlag;
        lastMouseX = x;
        lastMouseY = y;
    }
}
void drag(int x,int y) {
    if (modeler.active()) {
        modeler.drag(x,y,width,height);
        return;
    }
    if (!lookButtons || game->phase != Game::Phase::Playing) return;
    constexpr double degreesPerPixel = .23;
    game->yaw = std::remainder(game->yaw+(x-lastMouseX)*degreesPerPixel,360.0);
    pitch = std::clamp(pitch-(y-lastMouseY)*degreesPerPixel,-85.0,85.0);
    lastMouseX = x;
    lastMouseY = y;
    glutPostRedisplay();
}
}

int main(int argc,char** argv) {
    try {
        const auto folder = dataFolder(argv[0]);
        maze = std::make_unique<Maze>(folder/"maze.txt");
        game = std::make_unique<Game>(*maze);
        pedestal = loadObject(folder/"models/pedestal.dat",{{0,0},{.42f,0},{.42f,.8f},{0,.8f}});
        shard = loadObject(folder/"models/shard.dat",{{0,0},{.08f,0},{.08f,.3f},{0,.3f}});
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB|GLUT_DEPTH|GLUT_STENCIL);
    glutInitWindowSize(width,height);
    glutCreateWindow("Midnight Porcelain");
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutIgnoreKeyRepeat(1);
    glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_COLOR_MATERIAL);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE,GL_TRUE);
    gallery.initialize();
    glutDisplayFunc(display);
    glutReshapeFunc(resize);
    glutKeyboardFunc(down);
    glutKeyboardUpFunc(up);
    glutSpecialFunc(specialDown);
    glutSpecialUpFunc(specialUp);
    glutMouseFunc(mouse);
    glutMotionFunc(drag);
    glutVisibilityFunc([](int state) {
        if (state != GLUT_VISIBLE) {
            keys.fill(false);
            arrows.fill(false);
            lookButtons = 0;
        }
    });
    lastFrame = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16,tick,0);
    glutMainLoop();
}
