#pragma once
#include <vector>
#include <string>
#include "Module.h"

namespace ModuleManager {
    // All registered modules (owned pointers)
    const std::vector<Module*>& all();

    void init();      // register built-in modules
    void shutdown();  // free all module memory

    // Called each frame (even when menu is hidden) — for gameplay logic
    void onRender();
    // Called each frame from hkSwapBuffers (inside ImGui context)
    void onRenderImGui();

    void        addModule(Module* m);
    Module*     get(const std::string& name);
}
