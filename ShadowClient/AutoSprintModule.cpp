#include "AutoSprintModule.h"
#include "Java.h"
#include "Minecraft.h"
#include "Logger.h"
#include "imgui.h"
#include <string>
#include <vector>

AutoSprintModule::AutoSprintModule()
    : Module("AutoSprint", "Sprinta automaticamente", Category::MOVEMENT)
{}

// ── Cached JNI state (discovered via reflection) ─────────────────────────────
static struct {
    jmethodID setSprinting = nullptr;
    bool attempted = false;
    bool ok = false;
} s_sprint;

static bool discoverSprint(JNIEnv* env, jobject player) {
    if (s_sprint.attempted) return s_sprint.ok;
    s_sprint.attempted = true;

    Logger::info("AutoSprint: Discovering setSprinting...");
    if (env->PushLocalFrame(128) < 0) return false;

    // ── Step 1: Try known intermediary names on Entity class directly ────
    jclass entityClass = env->FindClass("net/minecraft/class_1297");
    if (env->ExceptionCheck()) { env->ExceptionClear(); entityClass = nullptr; }

    jclass playerClass = env->GetObjectClass(player);
    jclass searchClass = entityClass ? entityClass : playerClass;

    const char* knownNames[] = {
        "method_6010", "method_5765", "method_6095", "method_5970",
        "setSprinting"  // Yarn/Mojang mapped environments
    };
    for (const char* nm : knownNames) {
        s_sprint.setSprinting = env->GetMethodID(searchClass, nm, "(Z)V");
        if (env->ExceptionCheck()) { env->ExceptionClear(); s_sprint.setSprinting = nullptr; }
        if (s_sprint.setSprinting) {
            Logger::info(std::string("AutoSprint: ") + nm + " found directly");
            s_sprint.ok = true;
            env->PopLocalFrame(nullptr);
            return true;
        }
    }

    Logger::warn("AutoSprint: Known names failed, searching Entity class via reflection...");

    // ── Step 2: Reflection on Entity class (getDeclaredMethods) ─────────
    //   Search ALL (boolean)->void methods. getDeclaredMethods returns only
    //   methods declared on the class itself (not inherited), keeping the
    //   candidate list small.
    jclass classClass = env->FindClass("java/lang/Class");
    jclass methodClass = env->FindClass("java/lang/reflect/Method");
    jmethodID getDeclMethods = env->GetMethodID(classClass, "getDeclaredMethods",
                                                "()[Ljava/lang/reflect/Method;");
    jmethodID getMethodName = env->GetMethodID(methodClass, "getName", "()Ljava/lang/String;");
    jmethodID getParamTypes = env->GetMethodID(methodClass, "getParameterTypes",
                                               "()[Ljava/lang/Class;");
    jmethodID getReturnType = env->GetMethodID(methodClass, "getReturnType",
                                               "()Ljava/lang/Class;");
    jmethodID getClassName = env->GetMethodID(classClass, "getName", "()Ljava/lang/String;");

    // Search Entity class and walk up to 3 parent classes
    jmethodID getSuperclass = env->GetMethodID(classClass, "getSuperclass",
                                               "()Ljava/lang/Class;");

    struct SprintCandidate { std::string name; jmethodID mid; };
    std::vector<SprintCandidate> candidates;

    jclass curClass = searchClass;
    for (int depth = 0; depth < 4 && curClass; depth++) {
        jobjectArray methods = (jobjectArray)env->CallObjectMethod(curClass, getDeclMethods);
        if (env->ExceptionCheck()) { env->ExceptionClear(); break; }

        int count = env->GetArrayLength(methods);
        for (int i = 0; i < count; i++) {
            jobject m = env->GetObjectArrayElement(methods, i);
            jstring name = (jstring)env->CallObjectMethod(m, getMethodName);
            const char* nameStr = env->GetStringUTFChars(name, nullptr);

            // Check for named "setSprinting" first
            if (strcmp(nameStr, "setSprinting") == 0) {
                Logger::info("AutoSprint: Found named 'setSprinting'");
                s_sprint.setSprinting = env->GetMethodID(searchClass, "setSprinting", "(Z)V");
                if (env->ExceptionCheck()) { env->ExceptionClear(); s_sprint.setSprinting = nullptr; }
                if (s_sprint.setSprinting) {
                    s_sprint.ok = true;
                    env->ReleaseStringUTFChars(name, nameStr);
                    env->PopLocalFrame(nullptr);
                    return true;
                }
            }

            // Check ALL (boolean)->void methods (not just method_60XX)
            if (strncmp(nameStr, "method_", 7) == 0) {
                jobjectArray params = (jobjectArray)env->CallObjectMethod(m, getParamTypes);
                int pCount = env->GetArrayLength(params);
                if (pCount == 1) {
                    jclass pType = (jclass)env->GetObjectArrayElement(params, 0);
                    jstring pName = (jstring)env->CallObjectMethod(pType, getClassName);
                    std::string pStr = Java::JStringToString(env, pName);
                    if (pStr == "boolean") {
                        jclass retType = (jclass)env->CallObjectMethod(m, getReturnType);
                        jstring retName = (jstring)env->CallObjectMethod(retType, getClassName);
                        std::string retStr = Java::JStringToString(env, retName);
                        if (retStr == "void") {
                            // Try GetMethodID on player class (so inherited methods work)
                            jmethodID mid = env->GetMethodID(playerClass, nameStr, "(Z)V");
                            if (env->ExceptionCheck()) { env->ExceptionClear(); mid = nullptr; }
                            if (mid) {
                                candidates.push_back({nameStr, mid});
                                Logger::info("AutoSprint: Candidate: " + std::string(nameStr) +
                                             "(Z)V [depth=" + std::to_string(depth) + "]");
                            }
                        }
                    }
                }
            }

            env->ReleaseStringUTFChars(name, nameStr);
        }

        // Move to parent class
        jclass parent = (jclass)env->CallObjectMethod(curClass, getSuperclass);
        if (env->ExceptionCheck()) { env->ExceptionClear(); parent = nullptr; }
        curClass = parent;
    }

    // ── Step 3: Try candidates ──────────────────────────────────────────
    //   setSprinting is safe to call (just sets a flag). Try each candidate
    //   with true, then immediately false, to avoid side effects.
    if (!candidates.empty()) {
        Logger::info("AutoSprint: " + std::to_string(candidates.size()) +
                     " candidates found. Trying first one: " + candidates[0].name);
        s_sprint.setSprinting = candidates[0].mid;

        // Quick test: call with true then false
        env->CallVoidMethod(player, s_sprint.setSprinting, (jboolean)1);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            Logger::warn("AutoSprint: " + candidates[0].name + " threw exception, skipping");
            s_sprint.setSprinting = nullptr;

            // Try remaining candidates
            for (size_t i = 1; i < candidates.size(); i++) {
                env->CallVoidMethod(player, candidates[i].mid, (jboolean)1);
                if (env->ExceptionCheck()) {
                    env->ExceptionClear();
                    continue;
                }
                env->CallVoidMethod(player, candidates[i].mid, (jboolean)0);
                if (env->ExceptionCheck()) env->ExceptionClear();
                Logger::info("AutoSprint: Using " + candidates[i].name);
                s_sprint.setSprinting = candidates[i].mid;
                break;
            }
        } else {
            env->CallVoidMethod(player, s_sprint.setSprinting, (jboolean)0);
            if (env->ExceptionCheck()) env->ExceptionClear();
            Logger::info("AutoSprint: Using " + candidates[0].name + " (no exception)");
        }

        if (s_sprint.setSprinting) s_sprint.ok = true;
    }

    if (!s_sprint.ok)
        Logger::warn("AutoSprint: Could not find setSprinting method");

    env->PopLocalFrame(nullptr);
    return s_sprint.ok;
}

void AutoSprintModule::onRender() {
    JNIEnv* env = Java::GetEnv();
    if (!env) return;
    if (env->PushLocalFrame(16) < 0) return;

    jobject player = Minecraft::GetPlayer(env);
    if (!player) { env->PopLocalFrame(nullptr); return; }

    if (!s_sprint.attempted)
        discoverSprint(env, player);

    if (s_sprint.ok) {
        env->CallVoidMethod(player, s_sprint.setSprinting, (jboolean)1);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }

    env->PopLocalFrame(nullptr);
}

void AutoSprintModule::onRenderImGui() {
    if (s_sprint.ok)
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.f), "Sprint activo");
    else if (s_sprint.attempted)
        ImGui::TextColored(ImVec4(0.9f, 0.3f, 0.3f, 1.f), "Error: ver log");
}
