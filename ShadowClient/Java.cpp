#include <windows.h>
#include <string>
#include "Java.h"
#include "Logger.h"

namespace Java {

    JavaVM* jvm = nullptr;

    // --- Init implementation (uses C++ freely) ---
    static bool InitImpl() {
        HMODULE hJvm = GetModuleHandleA("jvm.dll");
        if (!hJvm) {
            Logger::error("Java: jvm.dll no encontrado en el proceso.");
            return false;
        }
        Logger::info("Java: jvm.dll encontrado.");

        auto pGetCreatedJavaVMs = reinterpret_cast<JNI_GetCreatedJavaVMs_t>(
            GetProcAddress(hJvm, "JNI_GetCreatedJavaVMs"));
        if (!pGetCreatedJavaVMs) {
            Logger::error("Java: JNI_GetCreatedJavaVMs no encontrado.");
            return false;
        }

        jsize count  = 0;
        jint  result = pGetCreatedJavaVMs(&jvm, 1, &count);
        if (result != JNI_OK || count == 0 || !jvm) {
            Logger::error("Java: JavaVM no encontrada. result=" + std::to_string(result)
                          + " count=" + std::to_string(count));
            jvm = nullptr;
            return false;
        }
        Logger::info("Java: JavaVM encontrada OK.");

        JNIEnv* env = GetEnv();
        if (env) {
            char buf[16];
            sprintf_s(buf, "%.8X", env->GetVersion());
            Logger::info(std::string("Java: JNIEnv adjuntado. Version=0x") + buf);
        } else {
            Logger::warn("Java: No se pudo obtener JNIEnv.");
        }

        return true;
    }

    // --- GetEnv implementation (uses C++ freely) ---
    static JNIEnv* GetEnvImpl() {
        if (!jvm) return nullptr;

        JNIEnv* env = nullptr;
        jint result = jvm->GetEnv(&env);

        if (result == JNI_OK && env)
            return env;

        if (result == JNI_EDETACHED) {
            result = jvm->AttachCurrentThread(&env);
            if (result == JNI_OK && env)
                return env;
            Logger::error("Java: AttachCurrentThread fallo. result=" + std::to_string(result));
        }

        return nullptr;
    }

    // --- Public API (SEH wrappers — no C++ objects) ---

    bool Init() {
        __try {
            return InitImpl();
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            Logger::crashNote("CRASH in Java::Init");
            jvm = nullptr;
            return false;
        }
    }

    JNIEnv* GetEnv() {
        __try {
            return GetEnvImpl();
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            return nullptr;
        }
    }

    void Shutdown() {
        __try {
            if (jvm) {
                jvm->DetachCurrentThread();
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            Logger::crashNote("Crash in Java::Shutdown (ignored)");
        }
    }

    std::string JStringToString(JNIEnv* env, jstring str) {
        if (!env || !str) return "";
        const char* chars = env->GetStringUTFChars(str, nullptr);
        if (!chars) return "";
        std::string result(chars);
        env->ReleaseStringUTFChars(str, chars);
        return result;
    }

    jstring StringToJString(JNIEnv* env, const std::string& str) {
        if (!env) return nullptr;
        return env->NewStringUTF(str.c_str());
    }

}
