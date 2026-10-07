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
#include <chrono>
#include <cstdint>
#include <iostream>

namespace
{
    Renderer renderer;
    TutorialLevel level;
    int previousTime = 0;
    bool closing = false;
    HWND gameWindow = nullptr;

    void RenderScene()
    {
        // 제한된 게임 dt 대신 실제 렌더 콜백 간격을 측정한다. 스왑/타이머 대기도 포함한다.
        const auto now = std::chrono::steady_clock::now();
        static auto previousFrame = now;
        static double sampleSeconds = 0;
        static unsigned int sampleFrames = 0;
        const double frameSeconds = std::chrono::duration<double>(now - previousFrame).count();
        previousFrame = now;
        if (frameSeconds > 0)
        {
            sampleSeconds += frameSeconds;
            ++sampleFrames;
            if (sampleSeconds >= .5)
            {
                level.SetFrameTiming(sampleFrames / sampleSeconds, sampleSeconds * 1000 / sampleFrames);
                sampleSeconds = 0;
                sampleFrames = 0;
            }
        }
        level.Draw(renderer);
        glutSwapBuffers();
        static std::uint64_t frameNumber = 0;
        const auto& drawStats = renderer.DrawStats();
        std::cout << "[프레임 " << ++frameNumber << "] 드로우콜: " << renderer.DrawCallCount() << " (월드 "
                  << drawStats.world << " / UI " << drawStats.ui << " / 후처리 " << drawStats.postProcess << ")\n";
    }
    void Resize(int width, int height)
    {
        renderer.Resize(width, height);
    }
    void KeyDown(unsigned char key, int, int)
    {
        level.KeyDown(key);
    }
    void KeyUp(unsigned char key, int, int)
    {
        level.KeyUp(key);
    }
    void MouseMove(int x, int y)
    {
        level.MouseMove(renderer.MouseToScreen(x, y));
    }
    void MouseButton(int button, int state, int x, int y)
    {
        MouseMove(x, y);
        if (button == GLUT_LEFT_BUTTON)
            level.MouseButton(state == GLUT_DOWN);
    }
    void Close()
    {
        closing = true;
        renderer.Shutdown();
    }
    void Tick(int)
    {
        if (closing)
            return;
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
    SetConsoleOutputCP(CP_UTF8);
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 800);
    glutCreateWindow("Refuge Seven");
    gameWindow = GetActiveWindow();
    if (gameWindow)
        SetWindowTextW(gameWindow, L"제1구역 · 폐허 훈련장");
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 지원이 필요합니다. 그래픽 초기화 결과: " << glewGetErrorString(result) << std::endl;
        return 1;
    }
    if (!renderer.Initialize())
        return 1;
    level.Prepare(renderer);
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(RenderScene);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutPassiveMotionFunc(MouseMove);
    glutMotionFunc(MouseMove);
    glutMouseFunc(MouseButton);
    glutCloseFunc(Close);
    previousTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    return 0;
}
