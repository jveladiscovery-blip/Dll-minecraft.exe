#pragma once
#include "Module.h"

class FullBrightModule : public Module {
public:
    FullBrightModule();
    void onEnable() override;
    void onDisable() override;
    void onRender() override;
    void onRenderImGui() override;

private:
    int m_reapplyTimer = 0;
};
