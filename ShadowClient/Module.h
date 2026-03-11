#pragma once
#include <string>

enum class Category { MOVEMENT, COMBAT, RENDER, MISC };

class Module {
public:
    std::string name;
    std::string description;
    Category    category;
    int         key;     // VK_* keybind (0 = none)
    bool        enabled;

    Module(const std::string& name,
           const std::string& description,
           Category category,
           int key = 0);

    virtual ~Module() = default;

    virtual void onEnable()      {}  // called when module is turned on
    virtual void onDisable()     {}  // called when module is turned off
    virtual void onRender()      {}  // called every frame (even when menu is hidden)
    virtual void onRenderImGui() {}  // called every frame inside ImGui context

    void toggle();
    void setEnabled(bool value);
    const char* categoryName() const;
};
