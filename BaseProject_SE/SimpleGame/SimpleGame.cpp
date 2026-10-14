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
#include "MonitorServer.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>

namespace
{
    Renderer renderer;
    TutorialLevel level;
    MonitorServer monitor;
    Monitoring::Frame monitorFrame;
    bool backgroundSimulation = false;
    std::uint64_t monitorSequence = 0;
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
                monitorFrame.fps = sampleFrames / sampleSeconds;
                monitorFrame.milliseconds = sampleSeconds * 1000 / sampleFrames;
                sampleSeconds = 0;
                sampleFrames = 0;
            }
        }
        level.Draw(renderer);
        glutSwapBuffers();
        static std::uint64_t frameNumber = 0;
        const auto& drawStats = renderer.DrawStats();
        monitorFrame.drawCalls = renderer.DrawCallCount();
        monitorFrame.worldDrawCalls = drawStats.world;
        monitorFrame.uiDrawCalls = drawStats.ui;
        monitorFrame.postDrawCalls = drawStats.postProcess;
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
    void SpecialKey(int key, int, int)
    {
        if (key == GLUT_KEY_F8 && !monitor.OpenBrowser())
        {
            std::cerr << "모니터 창을 열지 못했습니다. 시작 로그의 로컬 주소와 Monitor 폴더를 확인하세요.\n";
        }
        if (key == GLUT_KEY_F9)
        {
            backgroundSimulation = !backgroundSimulation;
            level.ClearInput();
            std::cout << "백그라운드 진행: " << (backgroundSimulation ? "켜짐" : "꺼짐") << '\n';
        }
    }
    void PublishMonitor()
    {
        if (!monitor.Running())
        {
            return;
        }
        auto snapshot = level.CaptureMonitorSnapshot();
        snapshot.instanceId = monitor.InstanceId();
        snapshot.sequence = ++monitorSequence;
        snapshot.capturedAtUnixMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
                .count());
        snapshot.frame = monitorFrame;
        if (snapshot.simulationState == "running" && !monitorFrame.focused && !backgroundSimulation)
        {
            snapshot.simulationState = "unfocused";
        }
        monitor.Publish(Monitoring::Serialize(snapshot));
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
        monitor.Stop();
        renderer.Shutdown();
    }
    void Tick(int)
    {
        if (closing)
            return;
        const int now = glutGet(GLUT_ELAPSED_TIME);
        const float dt = (std::min)((now - previousTime) / 1000.0f, 0.05f);
        previousTime = now;
        monitorFrame.focused = !gameWindow || GetForegroundWindow() == gameWindow;
        monitorFrame.backgroundSimulation = backgroundSimulation;
        if (!monitorFrame.focused)
        {
            level.ClearInput();
        }
        if (monitorFrame.focused || backgroundSimulation)
        {
            level.Update(dt);
        }
        static auto nextSnapshot = std::chrono::steady_clock::now();
        const auto monitorNow = std::chrono::steady_clock::now();
        if (monitorNow >= nextSnapshot)
        {
            PublishMonitor();
            nextSnapshot = monitorNow + std::chrono::milliseconds(500);
        }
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
    monitor.Start();
    PublishMonitor();
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(RenderScene);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(SpecialKey);
    glutPassiveMotionFunc(MouseMove);
    glutMotionFunc(MouseMove);
    glutMouseFunc(MouseButton);
    glutCloseFunc(Close);
    previousTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    monitor.Stop();
    return 0;
}
