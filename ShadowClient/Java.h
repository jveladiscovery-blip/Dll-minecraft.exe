#pragma once

#include <string>
#include "jni_mini.h"

namespace Java {
    extern JavaVM* jvm;

    JNIEnv* GetEnv();
    bool Init();
    void Shutdown();

    // Helpers
    std::string JStringToString(JNIEnv* env, jstring str);
    jstring StringToJString(JNIEnv* env, const std::string& str);
}
