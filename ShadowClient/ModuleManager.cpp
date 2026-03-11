#include "ModuleManager.h"
#include "Logger.h"
#include "imgui.h"
#include "AutoSprintModule.h"
#include "FullBrightModule.h"
#include "ESPModule.h"

namespace ModuleManager {

    static std::vector<Module*> s_modules;

    const std::vector<Module*>& all() { return s_modules; }

    void addModule(Module* m) {
        s_modules.push_back(m);
        Logger::info("Modulo registrado: " + m->name);
    }

    Module* get(const std::string& name) {
        for (auto* m : s_modules)
            if (m->name == name) return m;
        return nullptr;
    }

    void init() {
        addModule(new AutoSprintModule());
        addModule(new FullBrightModule());
        addModule(new ESPModule());
        Logger::info("ModuleManager inicializado.");
    }

    void shutdown() {
        for (auto* m : s_modules) {
            if (m->enabled) m->onDisable();
            delete m;
        }
        s_modules.clear();
        Logger::info("ModuleManager apagado.");
    }

    void onRender() {
        for (auto* m : s_modules)
            if (m->enabled) m->onRender();
    }

    void onRenderImGui() {
        // Let each enabled module render its own ImGui elements
        for (auto* m : s_modules)
            if (m->enabled) m->onRenderImGui();
    }
}
