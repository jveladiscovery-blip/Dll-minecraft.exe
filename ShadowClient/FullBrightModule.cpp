#include "FullBrightModule.h"
#include "Java.h"
#include "Minecraft.h"
#include "Logger.h"
#include "imgui.h"
#include <string>

FullBrightModule::FullBrightModule()
    : Module("FullBright", "Vision nocturna", Category::RENDER)
{}

// ── Cached JNI IDs (discovered via Java reflection at runtime) ───────────────
// We use reflection because intermediary class numbers (e.g. class_1160)
// may differ between Minecraft versions. Reflection finds the real names.

static struct {
    jclass    seiClass    = nullptr; // StatusEffectInstance (global ref)
    jclass    seRegClass  = nullptr; // StatusEffects registry class (global ref)
    jmethodID seiCtor     = nullptr; // Best constructor found
    int       ctorType    = 0;       // Param count of the constructor
    jmethodID addEffect   = nullptr; // LivingEntity.addStatusEffect
    jfieldID  nvFieldID   = nullptr; // StatusEffects.NIGHT_VISION
    std::string nvTypeSig;           // JNI type signature for NV field, e.g. "Lnet/minecraft/class_1291;"
    bool      attempted   = false;
    bool      ok          = false;
} s_fx;

static bool discoverEffectSystem(JNIEnv* env, jobject player) {
    if (s_fx.attempted) return s_fx.ok;
    s_fx.attempted = true;

    Logger::info("FullBright: Discovering effect system via reflection...");
    if (env->PushLocalFrame(128) < 0) return false;

    // ── Reflection handles ───────────────────────────────────────────────
    jclass classClass     = env->FindClass("java/lang/Class");
    jclass methodClass    = env->FindClass("java/lang/reflect/Method");
    jclass fieldRefClass  = env->FindClass("java/lang/reflect/Field");
    jclass ctorRefClass   = env->FindClass("java/lang/reflect/Constructor");
    if (!classClass || !methodClass || !fieldRefClass || !ctorRefClass) {
        Logger::warn("FullBright: reflection classes not found");
        env->PopLocalFrame(nullptr); return false;
    }

    jmethodID getMethods    = env->GetMethodID(classClass,  "getMethods",              "()[Ljava/lang/reflect/Method;");
    jmethodID getMethodName = env->GetMethodID(methodClass, "getName",                 "()Ljava/lang/String;");
    jmethodID getParamTypes = env->GetMethodID(methodClass, "getParameterTypes",       "()[Ljava/lang/Class;");
    jmethodID getClassName  = env->GetMethodID(classClass,  "getName",                 "()Ljava/lang/String;");
    jmethodID getDeclFields = env->GetMethodID(classClass,  "getDeclaredFields",       "()[Ljava/lang/reflect/Field;");
    jmethodID fieldGetName  = env->GetMethodID(fieldRefClass, "getName",               "()Ljava/lang/String;");
    jmethodID fieldGetType  = env->GetMethodID(fieldRefClass, "getType",               "()Ljava/lang/Class;");
    jmethodID getDeclCtors  = env->GetMethodID(classClass,  "getDeclaredConstructors", "()[Ljava/lang/reflect/Constructor;");
    jmethodID ctorToStr     = env->GetMethodID(ctorRefClass, "toString",               "()Ljava/lang/String;");

    // ── Step 1: Find method_6092 (addStatusEffect) → discover SEI class ─
    jclass playerClass = env->GetObjectClass(player);
    jobjectArray methods = (jobjectArray)env->CallObjectMethod(playerClass, getMethods);
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return false; }

    int mCount = env->GetArrayLength(methods);
    jclass seiLocal = nullptr;

    for (int i = 0; i < mCount; i++) {
        jobject m = env->GetObjectArrayElement(methods, i);
        jstring name = (jstring)env->CallObjectMethod(m, getMethodName);
        const char* s = env->GetStringUTFChars(name, nullptr);
        bool hit = (strcmp(s, "method_6092") == 0);
        env->ReleaseStringUTFChars(name, s);
        if (hit) {
            jobjectArray params = (jobjectArray)env->CallObjectMethod(m, getParamTypes);
            if (env->GetArrayLength(params) >= 1) {
                seiLocal = (jclass)env->GetObjectArrayElement(params, 0);
                jstring cn = (jstring)env->CallObjectMethod(seiLocal, getClassName);
                Logger::info("FullBright: SEI class = " + Java::JStringToString(env, cn));
            }
            break;
        }
    }

    if (!seiLocal) {
        Logger::warn("FullBright: method_6092 (addStatusEffect) NOT found on player");
        env->PopLocalFrame(nullptr); return false;
    }

    s_fx.seiClass = (jclass)env->NewGlobalRef(seiLocal);

    // Build JNI class path for SEI (dots → slashes)
    jstring seiNameJ = (jstring)env->CallObjectMethod(seiLocal, getClassName);
    std::string seiJni = Java::JStringToString(env, seiNameJ);
    for (auto& c : seiJni) if (c == '.') c = '/';

    // Get addStatusEffect method ID with discovered signature
    std::string addSig = "(L" + seiJni + ";)Z";
    s_fx.addEffect = env->GetMethodID(playerClass, "method_6092", addSig.c_str());
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_fx.addEffect = nullptr; }
    if (!s_fx.addEffect) {
        Logger::warn("FullBright: addStatusEffect sig mismatch: " + addSig);
        env->PopLocalFrame(nullptr); return false;
    }
    Logger::info("FullBright: addStatusEffect OK");

    // ── Step 2: Find NIGHT_VISION field + its type ───────────────────────
    jclass seClass = env->FindClass("net/minecraft/class_1294");
    if (!seClass || env->ExceptionCheck()) {
        env->ExceptionClear();
        Logger::warn("FullBright: StatusEffects class not found");
        env->PopLocalFrame(nullptr); return false;
    }
    s_fx.seRegClass = (jclass)env->NewGlobalRef(seClass);

    // Discover field_5925 type via reflection
    jobjectArray fields = (jobjectArray)env->CallObjectMethod(seClass, getDeclFields);
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return false; }

    std::string nvTypeJni; // e.g. "net/minecraft/class_1291"
    int fCount = env->GetArrayLength(fields);
    for (int i = 0; i < fCount; i++) {
        jobject f = env->GetObjectArrayElement(fields, i);
        jstring fn = (jstring)env->CallObjectMethod(f, fieldGetName);
        const char* fs = env->GetStringUTFChars(fn, nullptr);
        bool hit = (strcmp(fs, "field_5925") == 0);
        env->ReleaseStringUTFChars(fn, fs);
        if (hit) {
            jclass fType = (jclass)env->CallObjectMethod(f, fieldGetType);
            jstring tn = (jstring)env->CallObjectMethod(fType, getClassName);
            nvTypeJni = Java::JStringToString(env, tn);
            Logger::info("FullBright: NV field type = " + nvTypeJni);
            for (auto& c : nvTypeJni) if (c == '.') c = '/';
            break;
        }
    }

    if (nvTypeJni.empty()) {
        Logger::warn("FullBright: field_5925 (NIGHT_VISION) not found");
        env->PopLocalFrame(nullptr); return false;
    }

    s_fx.nvTypeSig = "L" + nvTypeJni + ";";
    s_fx.nvFieldID = env->GetStaticFieldID(seClass, "field_5925", s_fx.nvTypeSig.c_str());
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_fx.nvFieldID = nullptr; }
    if (!s_fx.nvFieldID) {
        Logger::warn("FullBright: NV field ID lookup failed with sig " + s_fx.nvTypeSig);
        env->PopLocalFrame(nullptr); return false;
    }
    Logger::info("FullBright: NIGHT_VISION field OK");

    // ── Step 3: Find best SEI constructor ────────────────────────────────
    // Try common signatures with the discovered NV type
    char buf[256];
    struct { const char* fmt; int params; } ctors[] = {
        { "(L%s;IIZZZ)V", 6 },   // effect, dur, amp, ambient, particles, icon
        { "(L%s;IIZZ)V",  5 },   // effect, dur, amp, ambient, particles
        { "(L%s;II)V",    3 },   // effect, dur, amp
        { "(L%s;I)V",     2 },   // effect, dur
    };

    for (auto& ct : ctors) {
        snprintf(buf, sizeof(buf), ct.fmt, nvTypeJni.c_str());
        s_fx.seiCtor = env->GetMethodID(s_fx.seiClass, "<init>", buf);
        if (env->ExceptionCheck()) { env->ExceptionClear(); s_fx.seiCtor = nullptr; }
        if (s_fx.seiCtor) {
            s_fx.ctorType = ct.params;
            Logger::info("FullBright: Constructor OK (" + std::to_string(ct.params) + "p): " + buf);
            break;
        }
    }

    if (!s_fx.seiCtor) {
        Logger::warn("FullBright: No constructor matched! Available:");
        jobjectArray ca = (jobjectArray)env->CallObjectMethod(s_fx.seiClass, getDeclCtors);
        if (!env->ExceptionCheck() && ca) {
            for (int i = 0; i < env->GetArrayLength(ca); i++) {
                jobject c = env->GetObjectArrayElement(ca, i);
                jstring cs = (jstring)env->CallObjectMethod(c, ctorToStr);
                Logger::info("  " + Java::JStringToString(env, cs));
            }
        }
        env->PopLocalFrame(nullptr); return false;
    }

    s_fx.ok = true;
    Logger::info("FullBright: Effect system ready!");
    env->PopLocalFrame(nullptr);
    return true;
}

// ── Apply / Remove ───────────────────────────────────────────────────────────

static void applyNightVision(JNIEnv* env, jobject player) {
    if (!s_fx.ok) return;
    if (env->PushLocalFrame(16) < 0) return;

    jobject nv = env->GetStaticObjectField(s_fx.seRegClass, s_fx.nvFieldID);
    if (!nv) { env->PopLocalFrame(nullptr); return; }

    jobject inst = nullptr;
    switch (s_fx.ctorType) {
    case 6: inst = env->NewObject(s_fx.seiClass, s_fx.seiCtor, nv,
                (jint)999999, (jint)0, (jboolean)0, (jboolean)0, (jboolean)0); break;
    case 5: inst = env->NewObject(s_fx.seiClass, s_fx.seiCtor, nv,
                (jint)999999, (jint)0, (jboolean)0, (jboolean)0); break;
    case 3: inst = env->NewObject(s_fx.seiClass, s_fx.seiCtor, nv,
                (jint)999999, (jint)0); break;
    case 2: inst = env->NewObject(s_fx.seiClass, s_fx.seiCtor, nv,
                (jint)999999); break;
    }
    if (env->ExceptionCheck()) { env->ExceptionClear(); inst = nullptr; }
    if (!inst) { env->PopLocalFrame(nullptr); return; }

    env->CallBooleanMethod(player, s_fx.addEffect, inst);
    if (env->ExceptionCheck()) env->ExceptionClear();

    env->PopLocalFrame(nullptr);
}

static void removeNightVision(JNIEnv* env, jobject player) {
    if (!s_fx.ok) return;
    if (env->PushLocalFrame(16) < 0) return;

    jobject nv = env->GetStaticObjectField(s_fx.seRegClass, s_fx.nvFieldID);
    if (!nv) { env->PopLocalFrame(nullptr); return; }

    // Discover removeStatusEffect signature from NV object type
    jclass nvClass = env->GetObjectClass(nv);
    jclass classClass = env->FindClass("java/lang/Class");
    jmethodID getName = env->GetMethodID(classClass, "getName", "()Ljava/lang/String;");
    jstring cn = (jstring)env->CallObjectMethod(nvClass, getName);
    std::string cnStr = Java::JStringToString(env, cn);
    for (auto& c : cnStr) if (c == '.') c = '/';

    std::string sig = "(L" + cnStr + ";)Z";
    jclass playerClass = env->GetObjectClass(player);
    jmethodID rm = env->GetMethodID(playerClass, "method_6016", sig.c_str());
    if (env->ExceptionCheck()) { env->ExceptionClear(); rm = nullptr; }

    if (rm) {
        env->CallBooleanMethod(player, rm, nv);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }

    env->PopLocalFrame(nullptr);
}

// ── Module callbacks ─────────────────────────────────────────────────────────

void FullBrightModule::onEnable() {
    m_reapplyTimer = 119; // trigger on first onRender frame
    Logger::info("FullBright activado (vision nocturna)");
}

void FullBrightModule::onDisable() {
    JNIEnv* env = Java::GetEnv();
    if (!env) return;
    if (env->PushLocalFrame(16) < 0) return;
    jobject player = Minecraft::GetPlayer(env);
    if (player) removeNightVision(env, player);
    env->PopLocalFrame(nullptr);
    Logger::info("FullBright desactivado");
}

void FullBrightModule::onRender() {
    m_reapplyTimer++;
    if (m_reapplyTimer < 120) return;
    m_reapplyTimer = 0;

    JNIEnv* env = Java::GetEnv();
    if (!env) return;
    if (env->PushLocalFrame(16) < 0) return;

    jobject player = Minecraft::GetPlayer(env);
    if (!player) { env->PopLocalFrame(nullptr); return; }

    if (!s_fx.attempted)
        discoverEffectSystem(env, player);

    if (s_fx.ok)
        applyNightVision(env, player);

    env->PopLocalFrame(nullptr);
}

void FullBrightModule::onRenderImGui() {
    if (s_fx.ok)
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.f), "Vision nocturna activa");
    else if (s_fx.attempted)
        ImGui::TextColored(ImVec4(0.9f, 0.3f, 0.3f, 1.f), "Error: ver log de debug");
    else
        ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.3f, 1.f), "Descubriendo...");
}
