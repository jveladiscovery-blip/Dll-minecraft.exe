#pragma once
#include <string>
#include "Java.h"

// Minecraft / Fabric detection via JNI.
// Call Init() once you have a valid JNIEnv (inside the first wglSwapBuffers frame).
namespace Minecraft {
    extern bool        fabricDetected;
    extern bool        minecraftClientFound;
    extern std::string gameVersion;          // e.g. "1.20.1"
    extern std::string fabricLoaderVersion;  // e.g. "0.15.11"
    extern std::string javaRuntimeVersion;   // e.g. "21.0.3"

    bool Init(JNIEnv* env);

    // Returns MinecraftClient instance (class_310), or nullptr.
    jobject GetClient(JNIEnv* env);
    // Returns the local player (class_746 / ClientPlayerEntity), or nullptr.
    jobject GetPlayer(JNIEnv* env);
}
