#pragma once

#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES

#include <EGL/egl.h>
#include <android_native_app_glue.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#include <chrono>
#include <cstdint>
#include <vector>

#include "audio/AudioEngine.h"
#include "game/Game.h"
#include "render/Renderer.h"

class XrApp {
public:
    bool init(android_app* app);
    void shutdown();

    void pollEvents();
    void frame();
    bool exitRequested() const { return exitRequested_; }

private:
    struct Eye {
        XrSwapchain swapchain = XR_NULL_HANDLE;
        uint32_t width = 0;
        uint32_t height = 0;
        std::vector<XrSwapchainImageOpenGLESKHR> images;
    };

    bool createInstance(android_app* app);
    bool createEgl();
    bool createSession();
    bool createActions();
    void pulseHaptics(int side, float strength);
    bool createSwapchains();
    void onSessionStateChanged(XrSessionState state);
    HandInput readHand(int side, XrTime time, float dt);
    bool readButtonPressed(int actionIndex);

    XrInstance instance_ = XR_NULL_HANDLE;
    XrSystemId systemId_ = XR_NULL_SYSTEM_ID;
    XrSession session_ = XR_NULL_HANDLE;
    XrSpace stageSpace_ = XR_NULL_HANDLE;
    XrActionSet actionSet_ = XR_NULL_HANDLE;
    XrAction actions_[5] = {};
    XrAction hapticAction_ = XR_NULL_HANDLE;
    XrPath handPaths_[2] = {};
    XrSpace handSpaces_[2] = {};
    Vec3 lastHandPosition_[2];
    bool handTracked_[2] = {false, false};

    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLConfig config_ = nullptr;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface pbuffer_ = EGL_NO_SURFACE;

    std::vector<XrViewConfigurationView> viewConfigs_;
    std::vector<XrView> views_;
    std::vector<Eye> eyes_;

    bool sessionRunning_ = false;
    bool exitRequested_ = false;
    std::chrono::steady_clock::time_point lastFrameTime_;

    Renderer renderer_;
    Game game_;
    AudioEngine audio_;
};
