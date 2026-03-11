#pragma once
#include "Module.h"

class AutoSprintModule : public Module {
public:
    AutoSprintModule();
    void onRender() override;
    void onRenderImGui() override;
};
