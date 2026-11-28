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
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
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
    double previousTime = 0;
    GLFWwindow* gameWindow = nullptr;
    double lastUpdateMilliseconds = 0;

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
        const auto swapStart = std::chrono::steady_clock::now();
        glfwSwapBuffers(gameWindow);
        const auto swapEnd = std::chrono::steady_clock::now();
        const auto& profile = level.LastRenderProfile();
        static double profileSeconds = 0;
        static double updateTotal = 0, worldTotal = 0, postTotal = 0, interfaceTotal = 0, uploadTotal = 0;
        static double swapTotal = 0;
        static double pathBuildTotal = 0;
        static unsigned int profileFrames = 0;
        const auto milliseconds = [](auto start, auto end)
        {
            return std::chrono::duration<double, std::milli>(end - start).count();
        };
        profileSeconds += frameSeconds;
        updateTotal += lastUpdateMilliseconds;
        worldTotal += profile.worldMilliseconds;
        postTotal += profile.postMilliseconds;
        interfaceTotal += profile.interfaceMilliseconds;
        uploadTotal += profile.uploadMilliseconds;
        swapTotal += milliseconds(swapStart, swapEnd);
        pathBuildTotal += level.DistanceFieldBuilds();
        ++profileFrames;
        if (profileSeconds >= 1)
        {
            const double inv = 1.0 / profileFrames;
            std::cout << "[성능 ms/프레임] 갱신 " << updateTotal * inv << " / 월드 " << worldTotal * inv
                      << " / 후처리 " << postTotal * inv << " / UI " << interfaceTotal * inv
                      << " / UI 업로드 " << uploadTotal * inv << " / 화면교체 " << swapTotal * inv
                      << " / 보이는 액터 " << profile.visibleWorldActors << " / 탐색 "
                      << profile.visitedWorldActors << " / 경로 생성 " << pathBuildTotal * inv << '\n';
            profileSeconds = updateTotal = worldTotal = postTotal = interfaceTotal = uploadTotal = swapTotal =
                pathBuildTotal = 0;
            profileFrames = 0;
        }
        static std::uint64_t frameNumber = 0;
        const auto& drawStats = renderer.DrawStats();
        monitorFrame.drawCalls = renderer.DrawCallCount();
        monitorFrame.worldDrawCalls = drawStats.world;
        monitorFrame.uiDrawCalls = drawStats.ui;
        monitorFrame.postDrawCalls = drawStats.postProcess;
        std::cout << "[프레임 " << ++frameNumber << "] 드로우콜: " << renderer.DrawCallCount() << " (월드 "
                  << drawStats.world << " / UI " << drawStats.ui << " / 후처리 " << drawStats.postProcess << ")\n";
    }
    void Resize(GLFWwindow*, int width, int height)
    {
        if (width > 0 && height > 0)
        {
            renderer.Resize(width, height);
        }
    }
    void Key(GLFWwindow*, int key, int, int action, int)
    {
        if (action == GLFW_REPEAT)
        {
            return;
        }
        if (action == GLFW_PRESS && key == GLFW_KEY_F8 && !monitor.OpenBrowser())
        {
            std::cerr << "모니터 창을 열지 못했습니다. 로컬 주소와 Monitor 폴더를 확인하세요.\n";
        }
        if (action == GLFW_PRESS && key == GLFW_KEY_F9)
        {
            backgroundSimulation = !backgroundSimulation;
            level.ClearInput();
            std::cout << "백그라운드 진행: " << (backgroundSimulation ? "켜짐" : "꺼짐") << '\n';
        }
        int gameKey = -1;
        if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
        {
            gameKey = 'a' + key - GLFW_KEY_A;
        }
        else if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
        {
            gameKey = '0' + key - GLFW_KEY_0;
        }
        else if (key == GLFW_KEY_ESCAPE)
        {
            gameKey = 27;
        }
        else if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)
        {
            gameKey = 13;
        }
        else if (key == GLFW_KEY_SPACE)
        {
            gameKey = ' ';
        }
        if (gameKey >= 0)
        {
            if (action == GLFW_PRESS)
            {
                level.KeyDown(static_cast<unsigned char>(gameKey));
            }
            else if (action == GLFW_RELEASE)
            {
                level.KeyUp(static_cast<unsigned char>(gameKey));
            }
        }
    }
    void Focus(GLFWwindow*, int focused)
    {
        monitorFrame.focused = focused == GLFW_TRUE;
        if (!focused)
        {
            level.ClearInput();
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
    void MouseMove(GLFWwindow* window, double x, double y)
    {
        int width = 0, height = 0, pixelsX = 0, pixelsY = 0;
        glfwGetWindowSize(window, &width, &height);
        glfwGetFramebufferSize(window, &pixelsX, &pixelsY);
        if (width > 0 && height > 0 && pixelsX > 0 && pixelsY > 0)
        {
            // GLFW cursor coordinates are logical units; the renderer uses framebuffer pixels.
            level.MouseMove(renderer.MouseToScreen(static_cast<int>(x * pixelsX / width),
                                                  static_cast<int>(y * pixelsY / height)));
        }
    }
    void MouseButton(GLFWwindow* window, int button, int action, int)
    {
        double x = 0, y = 0;
        glfwGetCursorPos(window, &x, &y);
        MouseMove(window, x, y);
        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            level.MouseButton(action == GLFW_PRESS);
        }
    }
    void Tick()
    {
        const double now = glfwGetTime();
        const float dt = static_cast<float>((std::min)(now - previousTime, 0.05));
        previousTime = now;
        monitorFrame.focused = glfwGetWindowAttrib(gameWindow, GLFW_FOCUSED) == GLFW_TRUE;
        monitorFrame.backgroundSimulation = backgroundSimulation;
        if (!monitorFrame.focused)
        {
            level.ClearInput();
        }
        if (monitorFrame.focused || backgroundSimulation)
        {
            const auto updateStart = std::chrono::steady_clock::now();
            level.Update(dt);
            lastUpdateMilliseconds =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - updateStart).count();
        }
        else
        {
            lastUpdateMilliseconds = 0;
        }
        static auto nextSnapshot = std::chrono::steady_clock::now();
        const auto monitorNow = std::chrono::steady_clock::now();
        if (monitorNow >= nextSnapshot)
        {
            PublishMonitor();
            nextSnapshot = monitorNow + std::chrono::milliseconds(500);
        }
    }
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    glfwSetErrorCallback([](int code, const char* message)
    {
        std::cerr << "GLFW 오류 " << code << ": " << message << '\n';
    });
    if (!glfwInit())
    {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_RED_BITS, 8);
    glfwWindowHint(GLFW_GREEN_BITS, 8);
    glfwWindowHint(GLFW_BLUE_BITS, 8);
    glfwWindowHint(GLFW_ALPHA_BITS, 8);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SAMPLES, 0);
    gameWindow = glfwCreateWindow(1280, 800, "제1구역 · 폐허 훈련장", nullptr, nullptr);
    if (!gameWindow)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(gameWindow);
    // Preserve the previous 16 ms timer cadence without adding a second vsync wait.
    glfwSwapInterval(0);
    glewExperimental = GL_TRUE;
    const GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 지원이 필요합니다: " << glewGetErrorString(result) << '\n';
        glfwDestroyWindow(gameWindow);
        glfwTerminate();
        return 1;
    }
    if (!renderer.Initialize())
    {
        glfwDestroyWindow(gameWindow);
        glfwTerminate();
        return 1;
    }
    int width = 0, height = 0;
    glfwGetFramebufferSize(gameWindow, &width, &height);
    Resize(gameWindow, width, height);
    glfwSetFramebufferSizeCallback(gameWindow, Resize);
    glfwSetKeyCallback(gameWindow, Key);
    glfwSetCursorPosCallback(gameWindow, MouseMove);
    glfwSetMouseButtonCallback(gameWindow, MouseButton);
    glfwSetWindowFocusCallback(gameWindow, Focus);
    level.Prepare(renderer);
    monitor.Start();
    monitorFrame.focused = glfwGetWindowAttrib(gameWindow, GLFW_FOCUSED) == GLFW_TRUE;
    PublishMonitor();
    previousTime = glfwGetTime();
    double nextFrame = previousTime;
    while (!glfwWindowShouldClose(gameWindow))
    {
        glfwPollEvents();
        if (glfwWindowShouldClose(gameWindow))
        {
            break;
        }
        const double now = glfwGetTime();
        if (now < nextFrame)
        {
            glfwWaitEventsTimeout(nextFrame - now);
            continue;
        }
        Tick();
        glfwGetFramebufferSize(gameWindow, &width, &height);
        if (width > 0 && height > 0 && !glfwGetWindowAttrib(gameWindow, GLFW_ICONIFIED))
        {
            RenderScene();
        }
        nextFrame = now + .016;
    }
    level.SaveProgress();
    monitor.Stop();
    // GPU resources must be released before destroying the current GL context.
    renderer.Shutdown();
    glfwDestroyWindow(gameWindow);
    gameWindow = nullptr;
    glfwTerminate();
    return 0;
}
