#include <android_native_app_glue.h>

#include "xr/XrApp.h"

namespace {

XrApp* gApp = nullptr;

void handleAppCommand(android_app* app, int32_t command) {
    switch (command) {
        case APP_CMD_INIT_WINDOW:
            if (!gApp) {
                gApp = new XrApp();
                if (!gApp->init(app)) {
                    gApp->shutdown();
                    delete gApp;
                    gApp = nullptr;
                    ANativeActivity_finish(app->activity);
                }
            }
            break;
        case APP_CMD_TERM_WINDOW:
            break;
        default:
            break;
    }
}

}  // namespace

void android_main(android_app* app) {
    app->onAppCmd = handleAppCommand;

    while (true) {
        int events;
        android_poll_source* source = nullptr;
        while (ALooper_pollOnce(gApp ? 0 : -1, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) break;
        }
        if (app->destroyRequested) break;

        if (gApp) {
            gApp->pollEvents();
            if (gApp->exitRequested()) {
                ANativeActivity_finish(app->activity);
            } else {
                gApp->frame();
            }
        }
    }

    if (gApp) {
        gApp->shutdown();
        delete gApp;
        gApp = nullptr;
    }
}
