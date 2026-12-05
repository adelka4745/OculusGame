#include "xr/XrApp.h"

#include <android/log.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#define LOG_TAG "OculusGame"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define XR_CHECK(call, what)                                              \
    do {                                                                  \
        const XrResult result_ = (call);                                  \
        if (XR_FAILED(result_)) {                                         \
            LOGE("%s failed: %d", what, static_cast<int>(result_));       \
            return false;                                                 \
        }                                                                 \
    } while (0)

namespace {

constexpr const char* kActionSetName = "gameplay";
constexpr const char* kLeftHandSubaction = "/user/hand/left";
constexpr const char* kRightHandSubaction = "/user/hand/right";

enum ActionIndex { kAimPose = 0, kTrigger = 1, kGrip = 2, kSwitchMap = 3, kToggleShop = 4 };

struct Mat4 {
    float m[16];
};

// Проекция по углам поля зрения OpenXR (column-major, как ожидает OpenGL ES).
Mat4 projectionFromFov(const XrFovf& fov, float nearZ, float farZ) {
    const float l = std::tan(fov.angleLeft);
    const float r = std::tan(fov.angleRight);
    const float d = std::tan(fov.angleDown);
    const float u = std::tan(fov.angleUp);
    const float w = r - l;
    const float h = u - d;
    Mat4 p{};
    p.m[0] = 2.0f / w;
    p.m[5] = 2.0f / h;
    p.m[8] = (r + l) / w;
    p.m[9] = (u + d) / h;
    p.m[10] = -(farZ + nearZ) / (farZ - nearZ);
    p.m[11] = -1.0f;
    p.m[14] = -(2.0f * farZ * nearZ) / (farZ - nearZ);
    return p;
}

// Вид = обратная матрица позы головы: поворот транспонируется, перенос пересчитывается.
Mat4 viewFromPose(const XrPosef& pose) {
    const XrQuaternionf& q = pose.orientation;
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    // Матрица поворота камеры R; view = R^T * T(-p).
    const float r00 = 1 - 2 * (yy + zz), r01 = 2 * (xy - wz), r02 = 2 * (xz + wy);
    const float r10 = 2 * (xy + wz), r11 = 1 - 2 * (xx + zz), r12 = 2 * (yz - wx);
    const float r20 = 2 * (xz - wy), r21 = 2 * (yz + wx), r22 = 1 - 2 * (xx + yy);
    const XrVector3f& t = pose.position;
    const float tx = -(r00 * t.x + r10 * t.y + r20 * t.z);
    const float ty = -(r01 * t.x + r11 * t.y + r21 * t.z);
    const float tz = -(r02 * t.x + r12 * t.y + r22 * t.z);
    Mat4 v{};
    v.m[0] = r00; v.m[4] = r10; v.m[8] = r20;  v.m[12] = tx;
    v.m[1] = r01; v.m[5] = r11; v.m[9] = r21;  v.m[13] = ty;
    v.m[2] = r02; v.m[6] = r12; v.m[10] = r22; v.m[14] = tz;
    v.m[3] = 0;   v.m[7] = 0;   v.m[11] = 0;   v.m[15] = 1;
    return v;
}

Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 out{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                out.m[col * 4 + row] += a.m[k * 4 + row] * b.m[col * 4 + k];
    return out;
}

Vec3 toVec3(const XrVector3f& v) { return {v.x, v.y, v.z}; }

// Поворот головы вокруг вертикальной оси: направление взгляда -Z, поэтому yaw = atan2(-fwd.x, -fwd.z).
float headYaw(const XrQuaternionf& q) {
    const float fwdX = -2.0f * (q.x * q.z + q.w * q.y);
    const float fwdZ = -(1.0f - 2.0f * (q.x * q.x + q.y * q.y));
    return std::atan2(-fwdX, -fwdZ);
}

// Поворот ориентации на yaw вокруг вертикальной оси: та же операция, что Game::rotateTracking для позиций.
XrQuaternionf rotateYaw(const XrQuaternionf& q, float yaw) {
    const float s = std::sin(yaw * 0.5f);
    const float c = std::cos(yaw * 0.5f);
    return {c * q.x + s * q.z, c * q.y + s * q.w, c * q.z - s * q.x, c * q.w - s * q.y};
}

}  // namespace

bool XrApp::init(android_app* app) {
    lastFrameTime_ = std::chrono::steady_clock::now();
    return createInstance(app) && createEgl() && createSession() && createActions() &&
           createSwapchains() && renderer_.init() && audio_.start();
}

bool XrApp::createInstance(android_app* app) {
    PFN_xrInitializeLoaderKHR initializeLoader = nullptr;
    xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR",
                          reinterpret_cast<PFN_xrVoidFunction*>(&initializeLoader));
    if (initializeLoader) {
        XrLoaderInitInfoAndroidKHR loaderInfo{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        loaderInfo.applicationVM = app->activity->vm;
        loaderInfo.applicationContext = app->activity->clazz;
        initializeLoader(reinterpret_cast<const XrLoaderInitInfoBaseHeaderKHR*>(&loaderInfo));
    }

    const char* extensions[] = {XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,
                                XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};

    XrInstanceCreateInfoAndroidKHR androidInfo{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
    androidInfo.applicationVM = app->activity->vm;
    androidInfo.applicationActivity = app->activity->clazz;

    XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
    info.next = &androidInfo;
    std::strncpy(info.applicationInfo.applicationName, "OculusGame", XR_MAX_APPLICATION_NAME_SIZE - 1);
    info.applicationInfo.applicationVersion = 1;
    std::strncpy(info.applicationInfo.engineName, "none", XR_MAX_ENGINE_NAME_SIZE - 1);
    info.applicationInfo.apiVersion = XR_API_VERSION_1_0;
    info.enabledExtensionCount = 2;
    info.enabledExtensionNames = extensions;

    XR_CHECK(xrCreateInstance(&info, &instance_), "xrCreateInstance");

    XrSystemGetInfo systemInfo{XR_TYPE_SYSTEM_GET_INFO};
    systemInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XR_CHECK(xrGetSystem(instance_, &systemInfo, &systemId_), "xrGetSystem");

    XrGraphicsRequirementsOpenGLESKHR glesReq{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
    PFN_xrGetOpenGLESGraphicsRequirementsKHR getReqs = nullptr;
    xrGetInstanceProcAddr(instance_, "xrGetOpenGLESGraphicsRequirementsKHR",
                          reinterpret_cast<PFN_xrVoidFunction*>(&getReqs));
    if (getReqs) XR_CHECK(getReqs(instance_, systemId_, &glesReq), "xrGetOpenGLESGraphicsRequirementsKHR");

    uint32_t viewCount = 0;
    XR_CHECK(xrEnumerateViewConfigurationViews(instance_, systemId_,
                                               XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0, &viewCount, nullptr),
             "xrEnumerateViewConfigurationViews(count)");
    viewConfigs_.assign(viewCount, {XR_TYPE_VIEW_CONFIGURATION_VIEW});
    XR_CHECK(xrEnumerateViewConfigurationViews(instance_, systemId_,
                                               XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, viewCount, &viewCount,
                                               viewConfigs_.data()),
             "xrEnumerateViewConfigurationViews");
    views_.assign(viewCount, {XR_TYPE_VIEW});
    game_.loadMap(MapType::Forest);
    return true;
}

bool XrApp::createEgl() {
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY || !eglInitialize(display_, nullptr, nullptr)) return false;

    const EGLint configAttribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE};
    EGLint numConfigs = 0;
    if (!eglChooseConfig(display_, configAttribs, &config_, 1, &numConfigs) || numConfigs == 0) return false;

    const EGLint contextAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, contextAttribs);
    if (context_ == EGL_NO_CONTEXT) return false;

    const EGLint pbufferAttribs[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    pbuffer_ = eglCreatePbufferSurface(display_, config_, pbufferAttribs);
    if (pbuffer_ == EGL_NO_SURFACE) return false;

    return eglMakeCurrent(display_, pbuffer_, pbuffer_, context_) == EGL_TRUE;
}

bool XrApp::createSession() {
    XrGraphicsBindingOpenGLESAndroidKHR binding{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};
    binding.display = display_;
    binding.config = config_;
    binding.context = context_;

    XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
    info.next = &binding;
    info.systemId = systemId_;
    XR_CHECK(xrCreateSession(instance_, &info, &session_), "xrCreateSession");

    XrReferenceSpaceCreateInfo spaceInfo{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
    spaceInfo.poseInReferenceSpace.orientation.w = 1.0f;
    if (XR_FAILED(xrCreateReferenceSpace(session_, &spaceInfo, &stageSpace_))) {
        spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        XR_CHECK(xrCreateReferenceSpace(session_, &spaceInfo, &stageSpace_), "xrCreateReferenceSpace");
    }
    LOGI("reference space type: %s", spaceInfo.referenceSpaceType == XR_REFERENCE_SPACE_TYPE_STAGE ? "STAGE" : "LOCAL");
    return true;
}

bool XrApp::createActions() {
    XrActionSetCreateInfo setInfo{XR_TYPE_ACTION_SET_CREATE_INFO};
    std::strncpy(setInfo.actionSetName, kActionSetName, XR_MAX_ACTION_SET_NAME_SIZE - 1);
    std::strncpy(setInfo.localizedActionSetName, "Gameplay", XR_MAX_LOCALIZED_ACTION_SET_NAME_SIZE - 1);
    XR_CHECK(xrCreateActionSet(instance_, &setInfo, &actionSet_), "xrCreateActionSet");

    XR_CHECK(xrStringToPath(instance_, kLeftHandSubaction, &handPaths_[0]), "xrStringToPath(left)");
    XR_CHECK(xrStringToPath(instance_, kRightHandSubaction, &handPaths_[1]), "xrStringToPath(right)");

    const XrActionType types[5] = {XR_ACTION_TYPE_POSE_INPUT, XR_ACTION_TYPE_FLOAT_INPUT,
                                   XR_ACTION_TYPE_BOOLEAN_INPUT, XR_ACTION_TYPE_BOOLEAN_INPUT,
                                   XR_ACTION_TYPE_BOOLEAN_INPUT};
    const char* names[5] = {"aim_pose", "trigger", "grip", "switch_map", "toggle_shop"};
    for (int i = 0; i < 5; ++i) {
        XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
        info.actionType = types[i];
        std::strncpy(info.actionName, names[i], XR_MAX_ACTION_NAME_SIZE - 1);
        std::strncpy(info.localizedActionName, names[i], XR_MAX_LOCALIZED_ACTION_NAME_SIZE - 1);
        info.countSubactionPaths = 2;
        info.subactionPaths = handPaths_;
        XR_CHECK(xrCreateAction(actionSet_, &info, &actions_[i]), "xrCreateAction");
    }

    XrActionCreateInfo hapticInfo{XR_TYPE_ACTION_CREATE_INFO};
    hapticInfo.actionType = XR_ACTION_TYPE_VIBRATION_OUTPUT;
    std::strncpy(hapticInfo.actionName, "haptic", XR_MAX_ACTION_NAME_SIZE - 1);
    std::strncpy(hapticInfo.localizedActionName, "haptic", XR_MAX_LOCALIZED_ACTION_NAME_SIZE - 1);
    hapticInfo.countSubactionPaths = 2;
    hapticInfo.subactionPaths = handPaths_;
    XR_CHECK(xrCreateAction(actionSet_, &hapticInfo, &hapticAction_), "xrCreateAction(haptic)");

    // Пути биндингов для разных шлемов; профиль, который runtime не знает, пропускаем.
    struct Profile {
        const char* path;
        const char* aim;
        const char* trigger;
        const char* grip;
        const char* switchMap;
        const char* shop;
    };
    const Profile profiles[] = {
        {"/interaction_profiles/oculus/touch_controller",
         "/user/hand/%s/input/grip/pose", "/user/hand/%s/input/trigger/value", "/user/hand/%s/input/squeeze/value",
         "/user/hand/left/input/x/click", "/user/hand/left/input/y/click"},
        {"/interaction_profiles/bytedance/pico4_controller",
         "/user/hand/%s/input/grip/pose", "/user/hand/%s/input/trigger/value", "/user/hand/%s/input/squeeze/value",
         "/user/hand/left/input/x/click", "/user/hand/left/input/y/click"},
        {"/interaction_profiles/valve/index_controller",
         "/user/hand/%s/input/grip/pose", "/user/hand/%s/input/trigger/value", "/user/hand/%s/input/squeeze/value", nullptr, nullptr},
        {"/interaction_profiles/microsoft/motion_controller",
         "/user/hand/%s/input/grip/pose", "/user/hand/%s/input/trigger/value", "/user/hand/%s/input/squeeze/value", nullptr, nullptr},
        {"/interaction_profiles/khr/simple_controller",
         "/user/hand/%s/input/grip/pose", "/user/hand/%s/input/select/click", nullptr, nullptr, nullptr},
    };

    for (const Profile& profile : profiles) {
        XrPath profilePath;
        if (XR_FAILED(xrStringToPath(instance_, profile.path, &profilePath))) continue;

        std::vector<XrActionSuggestedBinding> bindings;
        for (int hand = 0; hand < 2; ++hand) {
            const char* side = hand == 0 ? "left" : "right";
            char buffer[128];
            auto add = [&](int actionIndex, const char* pattern) {
                if (!pattern) return;
                std::snprintf(buffer, sizeof(buffer), pattern, side);
                XrPath path;
                if (XR_FAILED(xrStringToPath(instance_, buffer, &path))) return;
                bindings.push_back({actions_[actionIndex], path});
            };
            add(kAimPose, profile.aim);
            add(kTrigger, profile.trigger);
            add(kGrip, profile.grip);
            if (hand == 0 && profile.switchMap) {
                XrPath switchPath;
                if (XR_SUCCEEDED(xrStringToPath(instance_, profile.switchMap, &switchPath))) {
                    bindings.push_back({actions_[kSwitchMap], switchPath});
                }
            }
            if (hand == 0 && profile.shop) {
                XrPath shopPath;
                if (XR_SUCCEEDED(xrStringToPath(instance_, profile.shop, &shopPath))) {
                    bindings.push_back({actions_[kToggleShop], shopPath});
                }
            }
            std::snprintf(buffer, sizeof(buffer), "/user/hand/%s/output/haptic", side);
            XrPath hapticPath;
            if (XR_SUCCEEDED(xrStringToPath(instance_, buffer, &hapticPath))) {
                bindings.push_back({hapticAction_, hapticPath});
            }
        }

        XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        suggested.interactionProfile = profilePath;
        suggested.suggestedBindings = bindings.data();
        suggested.countSuggestedBindings = static_cast<uint32_t>(bindings.size());
        xrSuggestInteractionProfileBindings(instance_, &suggested);
    }

    XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
    attach.countActionSets = 1;
    attach.actionSets = &actionSet_;
    XR_CHECK(xrAttachSessionActionSets(session_, &attach), "xrAttachSessionActionSets");

    for (int hand = 0; hand < 2; ++hand) {
        XrActionSpaceCreateInfo spaceInfo{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        spaceInfo.action = actions_[kAimPose];
        spaceInfo.subactionPath = handPaths_[hand];
        spaceInfo.poseInActionSpace.orientation.w = 1.0f;
        XR_CHECK(xrCreateActionSpace(session_, &spaceInfo, &handSpaces_[hand]), "xrCreateActionSpace");
    }
    return true;
}

bool XrApp::createSwapchains() {
    uint32_t formatCount = 0;
    XR_CHECK(xrEnumerateSwapchainFormats(session_, 0, &formatCount, nullptr), "xrEnumerateSwapchainFormats(count)");
    std::vector<int64_t> formats(formatCount);
    XR_CHECK(xrEnumerateSwapchainFormats(session_, formatCount, &formatCount, formats.data()),
             "xrEnumerateSwapchainFormats");
    const int64_t colorFormat = GL_SRGB8_ALPHA8;

    eyes_.resize(viewConfigs_.size());
    for (size_t i = 0; i < viewConfigs_.size(); ++i) {
        Eye& eye = eyes_[i];
        eye.width = viewConfigs_[i].recommendedImageRectWidth;
        eye.height = viewConfigs_[i].recommendedImageRectHeight;

        XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
        info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
        info.format = colorFormat;
        info.sampleCount = 1;
        info.width = eye.width;
        info.height = eye.height;
        info.faceCount = 1;
        info.arraySize = 1;
        info.mipCount = 1;
        XR_CHECK(xrCreateSwapchain(session_, &info, &eye.swapchain), "xrCreateSwapchain");

        uint32_t imageCount = 0;
        XR_CHECK(xrEnumerateSwapchainImages(eye.swapchain, 0, &imageCount, nullptr), "xrEnumerateSwapchainImages(count)");
        eye.images.assign(imageCount, {XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});
        XR_CHECK(xrEnumerateSwapchainImages(eye.swapchain, imageCount, &imageCount,
                                            reinterpret_cast<XrSwapchainImageBaseHeader*>(eye.images.data())),
                 "xrEnumerateSwapchainImages");
    }
    return true;
}

void XrApp::shutdown() {
    audio_.stop();
    renderer_.shutdown();
    for (Eye& eye : eyes_) {
        if (eye.swapchain != XR_NULL_HANDLE) xrDestroySwapchain(eye.swapchain);
    }
    for (XrSpace space : handSpaces_) {
        if (space != XR_NULL_HANDLE) xrDestroySpace(space);
    }
    if (stageSpace_ != XR_NULL_HANDLE) xrDestroySpace(stageSpace_);
    if (session_ != XR_NULL_HANDLE) xrDestroySession(session_);
    if (actionSet_ != XR_NULL_HANDLE) xrDestroyActionSet(actionSet_);
    if (instance_ != XR_NULL_HANDLE) xrDestroyInstance(instance_);

    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (pbuffer_ != EGL_NO_SURFACE) eglDestroySurface(display_, pbuffer_);
        if (context_ != EGL_NO_CONTEXT) eglDestroyContext(display_, context_);
        eglTerminate(display_);
    }
}

void XrApp::pollEvents() {
    XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
    while (xrPollEvent(instance_, &event) == XR_SUCCESS) {
        if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            const auto* changed = reinterpret_cast<const XrEventDataSessionStateChanged*>(&event);
            onSessionStateChanged(changed->state);
        } else if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            exitRequested_ = true;
        }
        event = {XR_TYPE_EVENT_DATA_BUFFER};
    }
}

void XrApp::onSessionStateChanged(XrSessionState state) {
    switch (state) {
        case XR_SESSION_STATE_READY: {
            XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
            begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
            if (XR_SUCCEEDED(xrBeginSession(session_, &begin))) sessionRunning_ = true;
            break;
        }
        case XR_SESSION_STATE_STOPPING:
            xrEndSession(session_);
            sessionRunning_ = false;
            break;
        case XR_SESSION_STATE_EXITING:
        case XR_SESSION_STATE_LOSS_PENDING:
            exitRequested_ = true;
            break;
        default:
            break;
    }
}

void XrApp::pulseHaptics(int side, float strength) {
    if (!sessionRunning_) return;
    XrHapticVibration vibration{XR_TYPE_HAPTIC_VIBRATION};
    vibration.amplitude = std::clamp(strength, 0.0f, 1.0f);
    vibration.duration = 150000000;  // 150 мс в наносекундах
    vibration.frequency = XR_FREQUENCY_UNSPECIFIED;

    XrHapticActionInfo info{XR_TYPE_HAPTIC_ACTION_INFO};
    info.action = hapticAction_;
    info.subactionPath = handPaths_[side];
    xrApplyHapticFeedback(session_, &info, reinterpret_cast<const XrHapticBaseHeader*>(&vibration));
}

bool XrApp::readButtonPressed(int actionIndex) {
    XrActionStateGetInfo getInfo{XR_TYPE_ACTION_STATE_GET_INFO};
    getInfo.action = actions_[actionIndex];
    getInfo.subactionPath = handPaths_[0];
    XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
    if (XR_FAILED(xrGetActionStateBoolean(session_, &getInfo, &state))) return false;

    return state.currentState == XR_TRUE && state.changedSinceLastSync == XR_TRUE;
}

HandInput XrApp::readHand(int side, XrTime time, float dt) {
    HandInput input;
    XrActionStateGetInfo getInfo{XR_TYPE_ACTION_STATE_GET_INFO};
    getInfo.subactionPath = handPaths_[side];

    XrActionStateFloat trigger{XR_TYPE_ACTION_STATE_FLOAT};
    getInfo.action = actions_[kTrigger];
    if (XR_SUCCEEDED(xrGetActionStateFloat(session_, &getInfo, &trigger))) {
        input.triggerPressed = trigger.currentState > 0.5f;
    }

    XrActionStateBoolean grip{XR_TYPE_ACTION_STATE_BOOLEAN};
    getInfo.action = actions_[kGrip];
    if (XR_SUCCEEDED(xrGetActionStateBoolean(session_, &getInfo, &grip))) {
        input.gripPressed = grip.currentState == XR_TRUE;
    }

    XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};
    if (XR_SUCCEEDED(xrLocateSpace(handSpaces_[side], stageSpace_, time, &location)) &&
        (location.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) {
        const Vec3 current = toVec3(location.pose.position);
        input.position = current;
        const bool hasPrevious = handTracked_[side];
        input.velocity = hasPrevious && dt > 0.0f ? (current - lastHandPosition_[side]) / dt : Vec3{};
        lastHandPosition_[side] = current;
        handTracked_[side] = true;
    }
    return input;
}

void XrApp::frame() {
    XrFrameWaitInfo waitInfo{XR_TYPE_FRAME_WAIT_INFO};
    XrFrameState frameState{XR_TYPE_FRAME_STATE};
    if (!sessionRunning_ || XR_FAILED(xrWaitFrame(session_, &waitInfo, &frameState))) return;

    XrFrameBeginInfo beginInfo{XR_TYPE_FRAME_BEGIN_INFO};
    xrBeginFrame(session_, &beginInfo);

    std::vector<XrCompositionLayerProjectionView> layerViews(views_.size(),
                                                             {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW});
    XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    const XrCompositionLayerBaseHeader* layers[] = {
        reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer)};
    layer.space = stageSpace_;

    if (frameState.shouldRender) {
        XrViewLocateInfo locateInfo{XR_TYPE_VIEW_LOCATE_INFO};
        locateInfo.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        locateInfo.displayTime = frameState.predictedDisplayTime;
        locateInfo.space = stageSpace_;
        XrViewState viewState{XR_TYPE_VIEW_STATE};
        uint32_t viewCount = static_cast<uint32_t>(views_.size());
        xrLocateViews(session_, &locateInfo, &viewState, viewCount, &viewCount, views_.data());

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - lastFrameTime_).count();
        lastFrameTime_ = now;

        XrActiveActionSet activeSet{actionSet_, XR_NULL_PATH};
        XrActionsSyncInfo syncInfo{XR_TYPE_ACTIONS_SYNC_INFO};
        syncInfo.countActiveActionSets = 1;
        syncInfo.activeActionSets = &activeSet;
        xrSyncActions(session_, &syncInfo);

        const HandInput left = readHand(0, frameState.predictedDisplayTime, dt);
        const HandInput right = readHand(1, frameState.predictedDisplayTime, dt);
        if (readButtonPressed(kSwitchMap)) game_.switchMap();
        if (readButtonPressed(kToggleShop)) game_.toggleShop();
        const Vec3 head = (toVec3(views_[0].pose.position) + toVec3(views_[views_.size() - 1].pose.position)) * 0.5f;
        game_.update(dt > 0.0f && dt < 0.1f ? dt : 0.016f, head, left, right);
        audio_.setDanger(game_.dangerLevel());
        if (game_.lastImpactStrength() > 0.0f) {
            audio_.playImpact(std::min(1.0f, game_.lastImpactStrength() / 6.0f));
        }
        if (game_.jumpscareJustStarted()) {
            audio_.playScream();
            pulseHaptics(0, 1.0f);
            pulseHaptics(1, 1.0f);
        }
        const Vec3 origin = game_.viewOrigin();

        for (size_t i = 0; i < views_.size(); ++i) {
            Eye& eye = eyes_[i];
            uint32_t index = 0;
            xrAcquireSwapchainImage(eye.swapchain, nullptr, &index);
            XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            wait.timeout = XR_INFINITE_DURATION;
            xrWaitSwapchainImage(eye.swapchain, &wait);

            const Vec3 headOffset = game_.rotateTracking(toVec3(views_[i].pose.position));
            XrPosef worldPose{};
            worldPose.position = {origin.x + headOffset.x, origin.y + headOffset.y, origin.z + headOffset.z};
            worldPose.orientation = rotateYaw(views_[i].pose.orientation, game_.trackingYaw());
            const Mat4 proj = projectionFromFov(views_[i].fov, 0.05f, 500.0f);
            const Mat4 view = viewFromPose(worldPose);
            const Mat4 viewProj = multiply(proj, view);
            renderer_.renderEye(eye.images[index].image, static_cast<int>(eye.width),
                                static_cast<int>(eye.height), viewProj.m, toVec3(worldPose.position),
                                headYaw(worldPose.orientation), game_);

            XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
            xrReleaseSwapchainImage(eye.swapchain, &release);

            layerViews[i].pose = views_[i].pose;
            layerViews[i].fov = views_[i].fov;
            layerViews[i].subImage.swapchain = eye.swapchain;
            layerViews[i].subImage.imageRect.extent = {static_cast<int32_t>(eye.width), static_cast<int32_t>(eye.height)};
        }
        layer.viewCount = static_cast<uint32_t>(layerViews.size());
        layer.views = layerViews.data();
    }

    XrFrameEndInfo endInfo{XR_TYPE_FRAME_END_INFO};
    endInfo.displayTime = frameState.predictedDisplayTime;
    endInfo.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    endInfo.layerCount = frameState.shouldRender ? 1 : 0;
    endInfo.layers = layers;
    xrEndFrame(session_, &endInfo);
}
