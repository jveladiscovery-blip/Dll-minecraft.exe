#include "Minecraft.h"
#include "Logger.h"
#include <windows.h>
#include <string>

namespace Minecraft {

    bool        fabricDetected       = false;
    bool        minecraftClientFound = false;
    std::string gameVersion;
    std::string fabricLoaderVersion;
    std::string javaRuntimeVersion;

    // -------------------------------------------------------------------------
    // Internal helpers
    // -------------------------------------------------------------------------

    static jclass FindClassSafe(JNIEnv* env, const char* name) {
        jclass c = env->FindClass(name);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return nullptr;
        }
        return c;
    }

    static std::string GetModVersion(JNIEnv* env, jobject loaderInst,
                                     jmethodID getModContainer,
                                     const char* modId)
    {
        jstring id  = env->NewStringUTF(modId);
        jobject opt = env->CallObjectMethod(loaderInst, getModContainer, id);
        env->DeleteLocalRef(id);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return ""; }
        if (!opt) return "";

        jclass  optClass  = FindClassSafe(env, "java/util/Optional");
        if (!optClass) return "";

        jmethodID isPresent = env->GetMethodID(optClass, "isPresent", "()Z");
        if (!isPresent || !env->CallBooleanMethod(opt, isPresent)) return "";

        jmethodID optGet    = env->GetMethodID(optClass, "get", "()Ljava/lang/Object;");
        jobject   container = env->CallObjectMethod(opt, optGet);
        if (!container) return "";

        jclass    contClass = env->GetObjectClass(container);
        jmethodID getMeta   = env->GetMethodID(contClass, "getMetadata",
                                               "()Lnet/fabricmc/loader/api/metadata/ModMetadata;");
        if (!getMeta || env->ExceptionCheck()) { env->ExceptionClear(); return ""; }

        jobject meta = env->CallObjectMethod(container, getMeta);
        if (!meta) return "";

        jclass    metaClass  = env->GetObjectClass(meta);
        jmethodID getVersion = env->GetMethodID(metaClass, "getVersion",
                                                "()Lnet/fabricmc/loader/api/Version;");
        if (!getVersion || env->ExceptionCheck()) { env->ExceptionClear(); return ""; }

        jobject version = env->CallObjectMethod(meta, getVersion);
        if (!version) return "";

        jclass    objClass = FindClassSafe(env, "java/lang/Object");
        if (!objClass) return "";
        jmethodID toStr    = env->GetMethodID(objClass, "toString", "()Ljava/lang/String;");
        auto      vStr     = reinterpret_cast<jstring>(env->CallObjectMethod(version, toStr));
        if (env->ExceptionCheck()) { env->ExceptionClear(); return ""; }
        if (!vStr) return "";

        const char* chars = env->GetStringUTFChars(vStr, nullptr);
        std::string result(chars ? chars : "");
        env->ReleaseStringUTFChars(vStr, chars);
        env->DeleteLocalRef(vStr);
        return result;
    }

    // -------------------------------------------------------------------------
    // Init implementation (uses C++ freely)
    // -------------------------------------------------------------------------
    static bool InitImpl(JNIEnv* env) {
        Logger::info("--- Minecraft::Init ---");

        // ── Java runtime version ─────────────────────────────────────────────
        {
            jclass  sys  = FindClassSafe(env, "java/lang/System");
            if (sys) {
                jmethodID getProp = env->GetStaticMethodID(
                    sys, "getProperty", "(Ljava/lang/String;)Ljava/lang/String;");
                if (getProp && !env->ExceptionCheck()) {
                    jstring key = env->NewStringUTF("java.version");
                    auto val = reinterpret_cast<jstring>(env->CallStaticObjectMethod(sys, getProp, key));
                    env->DeleteLocalRef(key);
                    if (val && !env->ExceptionCheck()) {
                        const char* c = env->GetStringUTFChars(val, nullptr);
                        javaRuntimeVersion = c ? c : "";
                        env->ReleaseStringUTFChars(val, c);
                        env->DeleteLocalRef(val);
                    }
                    env->ExceptionClear();
                }
            }
            Logger::info("Java Runtime: " + (javaRuntimeVersion.empty() ? "desconocida" : javaRuntimeVersion));
        }

        // ── Fabric Loader ────────────────────────────────────────────────────
        {
            jclass fabricClass = FindClassSafe(env, "net/fabricmc/loader/api/FabricLoader");
            if (fabricClass) {
                fabricDetected = true;
                Logger::info("Fabric Loader detectado.");

                jmethodID getInstance = env->GetStaticMethodID(
                    fabricClass, "getInstance",
                    "()Lnet/fabricmc/loader/api/FabricLoader;");
                env->ExceptionClear();

                if (getInstance) {
                    jobject loaderInst = env->CallStaticObjectMethod(fabricClass, getInstance);
                    env->ExceptionClear();

                    if (loaderInst) {
                        jmethodID getModContainer = env->GetMethodID(
                            fabricClass, "getModContainer",
                            "(Ljava/lang/String;)Ljava/util/Optional;");
                        env->ExceptionClear();

                        if (getModContainer) {
                            gameVersion = GetModVersion(env, loaderInst, getModContainer, "minecraft");
                            if (!gameVersion.empty())
                                Logger::info("Minecraft version: " + gameVersion);
                            else
                                Logger::warn("No se pudo obtener version de Minecraft.");

                            fabricLoaderVersion = GetModVersion(env, loaderInst, getModContainer, "fabricloader");
                            if (!fabricLoaderVersion.empty())
                                Logger::info("Fabric Loader version: " + fabricLoaderVersion);
                        }
                    }
                }
            } else {
                Logger::warn("Fabric Loader NO detectado (no es Fabric o no cargo aun).");
            }
        }

        // ── MinecraftClient ──────────────────────────────────────────────────
        {
            jclass mcClass = FindClassSafe(env, "net/minecraft/class_310");
            if (mcClass) {
                minecraftClientFound = true;
                Logger::info("MinecraftClient (class_310) encontrado en JVM.");
            } else {
                mcClass = FindClassSafe(env, "net/minecraft/client/MinecraftClient");
                if (mcClass) {
                    minecraftClientFound = true;
                    Logger::info("MinecraftClient (named) encontrado en JVM.");
                } else {
                    Logger::warn("MinecraftClient NO encontrado aun.");
                }
            }
        }

        bool ok = fabricDetected || minecraftClientFound;
        if (ok)
            Logger::info("Inyeccion en Minecraft " + (gameVersion.empty() ? "version desconocida" : gameVersion) + " confirmada.");
        else
            Logger::warn("No se pudo confirmar Minecraft. Verifica que el juego cargue.");

        return ok;
    }

    // -------------------------------------------------------------------------
    // Public API (SEH wrappers — no C++ objects)
    // -------------------------------------------------------------------------

    bool Init(JNIEnv* env) {
        if (!env) return false;
        __try {
            return InitImpl(env);
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            Logger::crashNote("CRASH in Minecraft::Init");
            return false;
        }
    }

    jobject GetClient(JNIEnv* env) {
        if (!env) return nullptr;

        static const char* classNames[] = {
            "net/minecraft/class_310",
            "net/minecraft/client/MinecraftClient"
        };
        static const char* methodNames[] = { "method_1551", "getInstance" };

        for (const char* className : classNames) {
            jclass cls = FindClassSafe(env, className);
            if (!cls) continue;

            for (const char* methodName : methodNames) {
                std::string sig = std::string("()L") + className + ";";
                jmethodID mid = env->GetStaticMethodID(cls, methodName, sig.c_str());
                if (env->ExceptionCheck()) { env->ExceptionClear(); continue; }
                if (!mid) continue;

                jobject inst = env->CallStaticObjectMethod(cls, mid);
                if (env->ExceptionCheck()) { env->ExceptionClear(); continue; }
                if (inst) return inst;
            }
        }
        return nullptr;
    }

    jobject GetPlayer(JNIEnv* env) {
        jobject client = GetClient(env);
        if (!client) return nullptr;

        static const char* fieldNames[]  = { "field_1724", "player" };
        static const char* playerTypes[] = {
            "net/minecraft/class_746",
            "net/minecraft/client/network/ClientPlayerEntity"
        };

        jclass clientClass = env->GetObjectClass(client);

        for (const char* fieldName : fieldNames) {
            for (const char* playerType : playerTypes) {
                std::string sig = std::string("L") + playerType + ";";
                jfieldID fid = env->GetFieldID(clientClass, fieldName, sig.c_str());
                if (env->ExceptionCheck()) { env->ExceptionClear(); continue; }
                if (!fid) continue;

                jobject player = env->GetObjectField(client, fid);
                if (env->ExceptionCheck()) { env->ExceptionClear(); continue; }
                if (player) return player;
            }
        }
        return nullptr;
    }

} // namespace Minecraft
