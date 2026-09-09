/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "TutorialLevel.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <iostream>

namespace
{
    TutorialRenderer renderer;
    TutorialLevel level;
    int previousTime = 0;
    bool closing = false;
    HWND gameWindow = nullptr;

    void RenderScene()
    {
        level.Draw(renderer);
        glutSwapBuffers();
    }
    void Resize(int width, int height) { renderer.Resize(width, height); }
    void KeyDown(unsigned char key, int, int) { level.KeyDown(key); }
    void KeyUp(unsigned char key, int, int) { level.KeyUp(key); }
    void Close()
    {
        closing = true;
        renderer.Shutdown();
    }
    void Tick(int)
    {
        if (closing) return;
        const int now = glutGet(GLUT_ELAPSED_TIME);
        const float dt = (std::min)((now - previousTime) / 1000.0f, 0.05f);
        previousTime = now;
        if (!gameWindow || GetForegroundWindow() == gameWindow)
            level.Update(dt);
        else
            level.ClearInput();
        glutPostRedisplay();
        glutTimerFunc(16, Tick, 0);
    }
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_COMPATIBILITY_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 800);
    glutCreateWindow("Ashes - Refuge Seven / Tutorial");
    gameWindow = GetActiveWindow();
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 compatibility support is required. GLEW: "
            << glewGetErrorString(result) << std::endl;
        return 1;
    }
    if (!renderer.Initialize()) return 1;
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(RenderScene);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutCloseFunc(Close);
    previousTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    return 0;
}
