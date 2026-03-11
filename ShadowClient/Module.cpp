#include "Module.h"

Module::Module(const std::string& name,
               const std::string& description,
               Category category,
               int key)
    : name(name), description(description),
      category(category), key(key), enabled(false)
{}

void Module::toggle() {
    setEnabled(!enabled);
}

void Module::setEnabled(bool value) {
    if (value == enabled) return;
    enabled = value;
    if (enabled) onEnable();
    else          onDisable();
}

const char* Module::categoryName() const {
    switch (category) {
        case Category::MOVEMENT: return "Movimiento";
        case Category::COMBAT:   return "Combate";
        case Category::RENDER:   return "Render";
        case Category::MISC:     return "Misc";
        default:                 return "?";
    }
}
