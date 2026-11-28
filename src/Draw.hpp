#pragma once
#include <GL/freeglut.h>
#include <string>

inline void overlay(int w, int h) {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}
inline void rect(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x,y); glVertex2f(x+w,y); glVertex2f(x+w,y+h); glVertex2f(x,y+h);
    glEnd();
}
inline void label(float x, float y, const std::string& value, void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x,y);
    glutBitmapString(font, reinterpret_cast<const unsigned char*>(value.c_str()));
}
