#include "ESPModule.h"
#include "Java.h"
#include "Minecraft.h"
#include "Logger.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

ESPModule::ESPModule()
    : Module("ESP", "Resaltar entidades y bloques", Category::RENDER)
{}

// ── Cached JNI IDs (discovered once via reflection) ──────────────────────────

static struct {
    // Entity position methods (getX/Y/Z returning double)
    jmethodID getX = nullptr;
    jmethodID getY = nullptr;
    jmethodID getZ = nullptr;

    // Entity.getName() → Text
    jmethodID getName = nullptr;
    // Text.getString() → String
    jmethodID getString = nullptr;
    // Text class (for getString lookup)
    jclass textClass = nullptr; // global ref

    // Entity yaw/pitch fields
    jfieldID yawFid   = nullptr;
    jfieldID pitchFid = nullptr;

    // World field on MinecraftClient
    jfieldID worldFid = nullptr;

    // World.getEntities() → Iterable
    jmethodID getEntities = nullptr;

    // Player / LivingEntity classes for instanceof
    jclass playerClass = nullptr; // global ref
    jclass livingClass = nullptr; // global ref

    bool attempted = false;
    bool ok = false;
    std::string status;
} s_esp;

// Discover method/field IDs by trying known intermediary names,
// then falling back to reflection if needed.
static bool discoverESP(JNIEnv* env, jobject player) {
    if (s_esp.attempted) return s_esp.ok;
    s_esp.attempted = true;

    Logger::info("ESP: Discovering JNI mappings...");
    if (env->PushLocalFrame(128) < 0) return false;

    jclass classClass = env->FindClass("java/lang/Class");
    jclass methodClass = env->FindClass("java/lang/reflect/Method");
    jmethodID getMethods = env->GetMethodID(classClass, "getMethods", "()[Ljava/lang/reflect/Method;");
    jmethodID getMethodName = env->GetMethodID(methodClass, "getName", "()Ljava/lang/String;");
    jmethodID getParamTypes = env->GetMethodID(methodClass, "getParameterTypes", "()[Ljava/lang/Class;");
    jmethodID getReturnType = env->GetMethodID(methodClass, "getReturnType", "()Ljava/lang/Class;");
    jmethodID getClassName = env->GetMethodID(classClass, "getName", "()Ljava/lang/String;");

    jclass playerClass = env->GetObjectClass(player);

    // ── getX/Y/Z (Entity methods returning double, no params) ────────────
    // Try known intermediary names first
    const char* posNames[][2] = {
        {"method_23321", "getX"}, {"method_23322", "getY"}, {"method_23325", "getZ"}
    };
    jmethodID* posDst[] = { &s_esp.getX, &s_esp.getY, &s_esp.getZ };

    for (int i = 0; i < 3; i++) {
        *posDst[i] = env->GetMethodID(playerClass, posNames[i][0], "()D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); *posDst[i] = nullptr; }
        if (*posDst[i]) {
            Logger::info(std::string("ESP: ") + posNames[i][1] + " = " + posNames[i][0] + " OK");
        }
    }

    // Also try named getX/getY/getZ (Yarn/Mojang mapped environments)
    if (!s_esp.getX) { s_esp.getX = env->GetMethodID(playerClass, "getX", "()D"); if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getX = nullptr; } }
    if (!s_esp.getY) { s_esp.getY = env->GetMethodID(playerClass, "getY", "()D"); if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getY = nullptr; } }
    if (!s_esp.getZ) { s_esp.getZ = env->GetMethodID(playerClass, "getZ", "()D"); if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getZ = nullptr; } }

    // If any failed, search via reflection and try to assign heuristically
    if (!s_esp.getX || !s_esp.getY || !s_esp.getZ) {
        Logger::info("ESP: Some pos methods failed, searching via reflection...");
        jobjectArray methods = (jobjectArray)env->CallObjectMethod(playerClass, getMethods);
        int mCount = env->GetArrayLength(methods);

        // Collect ALL no-arg double-returning candidates
        struct PosCandidate { std::string name; jmethodID mid; double value; };
        std::vector<PosCandidate> candidates;

        for (int i = 0; i < mCount; i++) {
            jobject m = env->GetObjectArrayElement(methods, i);
            jstring name = (jstring)env->CallObjectMethod(m, getMethodName);
            const char* ns = env->GetStringUTFChars(name, nullptr);

            if (strncmp(ns, "method_", 7) == 0) {
                jobjectArray params = (jobjectArray)env->CallObjectMethod(m, getParamTypes);
                if (env->GetArrayLength(params) == 0) {
                    jclass ret = (jclass)env->CallObjectMethod(m, getReturnType);
                    jstring rn = (jstring)env->CallObjectMethod(ret, getClassName);
                    std::string retStr = Java::JStringToString(env, rn);
                    if (retStr == "double") {
                        jmethodID mid = env->GetMethodID(playerClass, ns, "()D");
                        if (env->ExceptionCheck()) { env->ExceptionClear(); mid = nullptr; }
                        if (mid) {
                            double val = env->CallDoubleMethod(player, mid);
                            if (env->ExceptionCheck()) { env->ExceptionClear(); val = 0.0; }
                            candidates.push_back({ns, mid, val});
                            char buf[128];
                            snprintf(buf, sizeof(buf), "ESP: Candidate: %s()D = %.2f", ns, val);
                            Logger::info(buf);
                        }
                    }
                }
            }

            env->ReleaseStringUTFChars(name, ns);
        }

        // ── Heuristic assignment ────────────────────────────────────────
        // If getX is already found, skip candidates that match it.
        // Find the getY/getEyeY pair: two candidates whose values differ by ~1.62.
        // The smaller value is getY. Among the rest, assign getZ.

        // Mark which candidates are already assigned
        auto isAssigned = [&](jmethodID mid) {
            return (s_esp.getX && mid == s_esp.getX) ||
                   (s_esp.getY && mid == s_esp.getY) ||
                   (s_esp.getZ && mid == s_esp.getZ);
        };

        // If getX is known, find its value to help identify others
        double knownX = 0.0;
        if (s_esp.getX) {
            knownX = env->CallDoubleMethod(player, s_esp.getX);
            if (env->ExceptionCheck()) { env->ExceptionClear(); knownX = 0.0; }
        }

        // Try to find getY by detecting the Y/eyeY pair (differ by ~1.5-1.7)
        jmethodID eyeYCandidate = nullptr;
        for (size_t i = 0; i < candidates.size() && !s_esp.getY; i++) {
            if (isAssigned(candidates[i].mid)) continue;
            for (size_t j = i + 1; j < candidates.size(); j++) {
                if (isAssigned(candidates[j].mid)) continue;
                double diff = fabs(candidates[i].value - candidates[j].value);
                if (diff > 1.4 && diff < 1.8) {
                    // Found the Y / eyeY pair
                    if (candidates[i].value < candidates[j].value) {
                        s_esp.getY = candidates[i].mid;
                        eyeYCandidate = candidates[j].mid;
                    } else {
                        s_esp.getY = candidates[j].mid;
                        eyeYCandidate = candidates[i].mid;
                    }
                    Logger::info("ESP: getY assigned via eye-height heuristic");
                    break;
                }
            }
        }

        // Find getZ: first unassigned candidate that's not eyeY and not getX
        if (!s_esp.getZ) {
            for (auto& c : candidates) {
                if (isAssigned(c.mid) || c.mid == eyeYCandidate) continue;
                s_esp.getZ = c.mid;
                Logger::info("ESP: getZ assigned to " + c.name);
                break;
            }
        }

        // If getX wasn't found, try to assign it too
        if (!s_esp.getX) {
            for (auto& c : candidates) {
                if (isAssigned(c.mid) || c.mid == eyeYCandidate) continue;
                s_esp.getX = c.mid;
                Logger::info("ESP: getX assigned to " + c.name);
                break;
            }
        }
    }

    if (!s_esp.getX || !s_esp.getY || !s_esp.getZ) {
        Logger::warn("ESP: getX/Y/Z not all found - ESP disabled");
        s_esp.status = "getX/Y/Z not found";
        env->PopLocalFrame(nullptr); return false;
    }
    Logger::info("ESP: getX/Y/Z all assigned OK");

    // ── Yaw / Pitch fields ───────────────────────────────────────────────
    s_esp.yawFid = env->GetFieldID(playerClass, "field_6004", "F");
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.yawFid = nullptr; }
    s_esp.pitchFid = env->GetFieldID(playerClass, "field_6005", "F");
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.pitchFid = nullptr; }

    if (s_esp.yawFid) Logger::info("ESP: yaw field OK");
    else Logger::warn("ESP: yaw field_6004 not found");
    if (s_esp.pitchFid) Logger::info("ESP: pitch field OK");
    else Logger::warn("ESP: pitch field_6005 not found");

    if (!s_esp.yawFid || !s_esp.pitchFid) {
        s_esp.status = "yaw/pitch fields not found";
        env->PopLocalFrame(nullptr); return false;
    }

    // ── World field on MinecraftClient ───────────────────────────────────
    jobject client = Minecraft::GetClient(env);
    if (!client) {
        Logger::warn("ESP: GetClient returned null");
        s_esp.status = "no client";
        env->PopLocalFrame(nullptr); return false;
    }

    jclass mcClass = env->GetObjectClass(client);
    s_esp.worldFid = env->GetFieldID(mcClass, "field_1687", "Lnet/minecraft/class_638;");
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.worldFid = nullptr; }

    if (s_esp.worldFid) {
        Logger::info("ESP: world field OK");
    } else {
        Logger::warn("ESP: world field_1687 not found");
        s_esp.status = "world field not found";
        env->PopLocalFrame(nullptr); return false;
    }

    // ── World.getEntities() ──────────────────────────────────────────────
    jobject world = env->GetObjectField(client, s_esp.worldFid);
    if (!world) {
        Logger::warn("ESP: world object is null (not in game yet?)");
        s_esp.attempted = false; // retry later
        env->PopLocalFrame(nullptr); return false;
    }

    jclass worldClass = env->GetObjectClass(world);
    s_esp.getEntities = env->GetMethodID(worldClass, "method_18112", "()Ljava/lang/Iterable;");
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getEntities = nullptr; }

    if (s_esp.getEntities) {
        Logger::info("ESP: getEntities OK");
    } else {
        Logger::warn("ESP: method_18112 (getEntities) not found");
        s_esp.status = "getEntities not found";
        env->PopLocalFrame(nullptr); return false;
    }

    // ── Entity.getName() / Text.getString() ──────────────────────────────
    s_esp.getName = env->GetMethodID(playerClass, "method_5477", "()Lnet/minecraft/class_2561;");
    if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getName = nullptr; }
    if (s_esp.getName) Logger::info("ESP: getName OK");
    else Logger::warn("ESP: method_5477 (getName) not found");

    // We'll look up getString lazily when we have a Text object

    // ── Player / LivingEntity classes for instanceof ─────────────────────
    jclass plCls = env->FindClass("net/minecraft/class_746");
    if (env->ExceptionCheck()) { env->ExceptionClear(); plCls = nullptr; }
    if (plCls) s_esp.playerClass = (jclass)env->NewGlobalRef(plCls);

    jclass livCls = env->FindClass("net/minecraft/class_1309");
    if (env->ExceptionCheck()) { env->ExceptionClear(); livCls = nullptr; }
    if (livCls) s_esp.livingClass = (jclass)env->NewGlobalRef(livCls);

    if (s_esp.playerClass) Logger::info("ESP: PlayerEntity class OK");
    else Logger::warn("ESP: class_746 (PlayerEntity) not found");
    if (s_esp.livingClass) Logger::info("ESP: LivingEntity class OK");
    else Logger::warn("ESP: class_1309 (LivingEntity) not found");

    s_esp.ok = true;
    s_esp.status = "OK";
    Logger::info("ESP: Discovery complete!");
    env->PopLocalFrame(nullptr);
    return true;
}

// ── JNI helpers ──────────────────────────────────────────────────────────────

float ESPModule::getEntityFloat(JNIEnv* env, jobject entity, const char* method) {
    // Use cached method IDs instead of looking up each frame
    jmethodID mid = nullptr;
    if (strcmp(method, "getX") == 0) mid = s_esp.getX;
    else if (strcmp(method, "getY") == 0) mid = s_esp.getY;
    else if (strcmp(method, "getZ") == 0) mid = s_esp.getZ;

    if (!mid) return 0.f;
    double val = env->CallDoubleMethod(entity, mid);
    if (env->ExceptionCheck()) { env->ExceptionClear(); return 0.f; }
    return (float)val;
}

std::string ESPModule::getEntityName(JNIEnv* env, jobject entity) {
    if (!s_esp.getName) return "";

    jobject textObj = env->CallObjectMethod(entity, s_esp.getName);
    if (env->ExceptionCheck()) { env->ExceptionClear(); return ""; }
    if (!textObj) return "";

    // Lazy lookup for Text.getString
    if (!s_esp.getString) {
        jclass textCls = env->GetObjectClass(textObj);
        s_esp.getString = env->GetMethodID(textCls, "method_10851", "()Ljava/lang/String;");
        if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getString = nullptr; }
        if (!s_esp.getString) {
            // Try named version
            s_esp.getString = env->GetMethodID(textCls, "getString", "()Ljava/lang/String;");
            if (env->ExceptionCheck()) { env->ExceptionClear(); s_esp.getString = nullptr; }
        }
        if (s_esp.getString) {
            s_esp.textClass = (jclass)env->NewGlobalRef(textCls);
        } else {
            env->DeleteLocalRef(textObj);
            return "";
        }
    }

    jstring jstr = (jstring)env->CallObjectMethod(textObj, s_esp.getString);
    env->DeleteLocalRef(textObj);
    if (env->ExceptionCheck()) { env->ExceptionClear(); return ""; }
    if (!jstr) return "";

    std::string result = Java::JStringToString(env, jstr);
    env->DeleteLocalRef(jstr);
    return result;
}

// ── Camera update ────────────────────────────────────────────────────────────

void ESPModule::updateCamera(JNIEnv* env, jobject player) {
    m_camX = getEntityFloat(env, player, "getX");
    m_camY = getEntityFloat(env, player, "getY");
    m_camZ = getEntityFloat(env, player, "getZ");
    m_camY += 1.62f; // eye height

    if (s_esp.yawFid)
        m_yaw = env->GetFloatField(player, s_esp.yawFid);
    if (s_esp.pitchFid)
        m_pitch = env->GetFloatField(player, s_esp.pitchFid);

    ImGuiIO& io = ImGui::GetIO();
    m_screenW = (int)io.DisplaySize.x;
    m_screenH = (int)io.DisplaySize.y;
}

// ── 3D → 2D projection ──────────────────────────────────────────────────────

bool ESPModule::worldToScreen(float wx, float wy, float wz, float& sx, float& sy) {
    if (m_screenW <= 0 || m_screenH <= 0) return false;

    float dx = wx - m_camX;
    float dy = wy - m_camY;
    float dz = wz - m_camZ;

    float yawRad   = m_yaw * (float)(M_PI / 180.0);
    float pitchRad = m_pitch * (float)(M_PI / 180.0);

    float cosYaw = cosf(yawRad), sinYaw = sinf(yawRad);
    float cosPitch = cosf(pitchRad), sinPitch = sinf(pitchRad);

    float rx = -dx * cosYaw - dz * sinYaw;
    float ry = dy;
    float rz = -dx * sinYaw + dz * cosYaw;

    float ry2 = ry * cosPitch + rz * sinPitch;
    float rz2 = -ry * sinPitch + rz * cosPitch;

    if (rz2 <= 0.1f) return false;

    float fovRad = m_fov * (float)(M_PI / 180.0);
    float tanHalf = tanf(fovRad / 2.0f);
    float cx = m_screenW / 2.0f;
    float cy = m_screenH / 2.0f;

    sx = cx + (rx / (rz2 * tanHalf)) * cx;
    sy = cy - (ry2 / (rz2 * tanHalf)) * cy;
    return true;
}

// ── Entity update ────────────────────────────────────────────────────────────

void ESPModule::updateEntities(JNIEnv* env) {
    m_entities.clear();
    if (!s_esp.ok) return;

    if (env->PushLocalFrame(64) < 0) return;

    jobject client = Minecraft::GetClient(env);
    if (!client) { env->PopLocalFrame(nullptr); return; }

    jobject world = env->GetObjectField(client, s_esp.worldFid);
    if (!world) { env->PopLocalFrame(nullptr); return; }

    jobject localPlayer = Minecraft::GetPlayer(env);

    jobject iterable = env->CallObjectMethod(world, s_esp.getEntities);
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return; }
    if (!iterable) { env->PopLocalFrame(nullptr); return; }

    jclass iterableClass = env->FindClass("java/lang/Iterable");
    jmethodID iteratorMethod = env->GetMethodID(iterableClass, "iterator", "()Ljava/util/Iterator;");
    jobject iterator = env->CallObjectMethod(iterable, iteratorMethod);
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return; }
    if (!iterator) { env->PopLocalFrame(nullptr); return; }

    jclass iterClass = env->FindClass("java/util/Iterator");
    jmethodID hasNext = env->GetMethodID(iterClass, "hasNext", "()Z");
    jmethodID next = env->GetMethodID(iterClass, "next", "()Ljava/lang/Object;");

    int count = 0;
    const int maxEntities = 200;

    while (env->CallBooleanMethod(iterator, hasNext) && count < maxEntities) {
        if (env->ExceptionCheck()) { env->ExceptionClear(); break; }
        if (env->PushLocalFrame(32) < 0) break;

        jobject entity = env->CallObjectMethod(iterator, next);
        if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); continue; }
        if (!entity) { env->PopLocalFrame(nullptr); continue; }

        if (localPlayer && env->IsSameObject(entity, localPlayer)) {
            env->PopLocalFrame(nullptr); continue;
        }

        bool isPlayer = s_esp.playerClass && env->IsInstanceOf(entity, s_esp.playerClass);
        bool isLiving = s_esp.livingClass && env->IsInstanceOf(entity, s_esp.livingClass);

        if ((isPlayer && !m_showPlayers) ||
            (!isPlayer && isLiving && !m_showMobs) ||
            (!isPlayer && !isLiving)) {
            env->PopLocalFrame(nullptr); continue;
        }

        ESPEntity e;
        e.x = getEntityFloat(env, entity, "getX");
        e.y = getEntityFloat(env, entity, "getY");
        e.z = getEntityFloat(env, entity, "getZ");
        e.isPlayer = isPlayer;

        float ddx = e.x - m_camX, ddy = e.y - m_camY, ddz = e.z - m_camZ;
        e.distance = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);

        if (e.distance > m_maxDistance) { env->PopLocalFrame(nullptr); continue; }

        e.name = getEntityName(env, entity);
        e.onScreen = worldToScreen(e.x, e.y + 1.0f, e.z, e.screenX, e.screenY);

        m_entities.push_back(e);
        count++;

        env->PopLocalFrame(nullptr);
    }

    env->PopLocalFrame(nullptr);
}

// ── Block scanning (incremental) ─────────────────────────────────────────────

void ESPModule::updateBlocks(JNIEnv* env) {
    if (!m_showBlocks || !s_esp.ok) return;

    const int scanRadius = 16;
    const int layersPerFrame = 2;

    m_scanTimer++;
    if (m_scanTimer > 120) {
        m_scanTimer = 0;
        m_scanLayer = 0;
        m_blocks.clear();
        m_scanCenterX = m_camX;
        m_scanCenterY = m_camY;
        m_scanCenterZ = m_camZ;
    }

    int startY = (int)m_scanCenterY - scanRadius + m_scanLayer;
    if (startY > (int)m_scanCenterY + scanRadius) return;
    int endY = startY + layersPerFrame;
    m_scanLayer += layersPerFrame;

    if (env->PushLocalFrame(32) < 0) return;

    jobject client = Minecraft::GetClient(env);
    if (!client) { env->PopLocalFrame(nullptr); return; }

    jobject world = env->GetObjectField(client, s_esp.worldFid);
    if (!world) { env->PopLocalFrame(nullptr); return; }

    jclass blockPosClass = env->FindClass("net/minecraft/class_2338");
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return; }
    if (!blockPosClass) { env->PopLocalFrame(nullptr); return; }

    jmethodID bpInit = env->GetMethodID(blockPosClass, "<init>", "(III)V");
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return; }
    if (!bpInit) { env->PopLocalFrame(nullptr); return; }

    jclass worldClass = env->GetObjectClass(world);
    jmethodID getBlockState = env->GetMethodID(worldClass, "method_8320",
        "(Lnet/minecraft/class_2338;)Lnet/minecraft/class_2680;");
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); return; }
    if (!getBlockState) { env->PopLocalFrame(nullptr); return; }

    jclass objClass = env->FindClass("java/lang/Object");
    jmethodID toStr = env->GetMethodID(objClass, "toString", "()Ljava/lang/String;");

    int cx = (int)m_scanCenterX;
    int cz = (int)m_scanCenterZ;

    for (int y = startY; y < endY && y <= (int)m_scanCenterY + scanRadius; y++) {
        if (y < -64 || y > 320) continue;
        for (int x = cx - scanRadius; x <= cx + scanRadius; x++) {
            for (int z = cz - scanRadius; z <= cz + scanRadius; z++) {
                if (env->PushLocalFrame(8) < 0) goto done;

                jobject pos = env->NewObject(blockPosClass, bpInit, x, y, z);
                if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); continue; }
                if (!pos) { env->PopLocalFrame(nullptr); continue; }

                jobject state = env->CallObjectMethod(world, getBlockState, pos);
                if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); continue; }
                if (!state) { env->PopLocalFrame(nullptr); continue; }

                jstring str = (jstring)env->CallObjectMethod(state, toStr);
                if (env->ExceptionCheck()) { env->ExceptionClear(); env->PopLocalFrame(nullptr); continue; }
                if (!str) { env->PopLocalFrame(nullptr); continue; }

                std::string blockStr = Java::JStringToString(env, str);
                env->PopLocalFrame(nullptr);

                const char* type = nullptr;
                if (blockStr.find("ender_chest") != std::string::npos) type = "EnderChest";
                else if (blockStr.find("chest") != std::string::npos) type = "Chest";
                else if (blockStr.find("spawner") != std::string::npos) type = "Spawner";
                else if (blockStr.find("diamond_ore") != std::string::npos) type = "Diamond";
                else if (blockStr.find("ancient_debris") != std::string::npos) type = "Debris";

                if (type) {
                    BlockEntry be;
                    be.x = (float)x + 0.5f;
                    be.y = (float)y + 0.5f;
                    be.z = (float)z + 0.5f;
                    be.type = type;
                    m_blocks.push_back(be);
                }
            }
        }
    }
done:
    env->PopLocalFrame(nullptr);
}

// ── Drawing ──────────────────────────────────────────────────────────────────

void ESPModule::drawESP() {
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    for (const auto& e : m_entities) {
        if (!e.onScreen) continue;

        ImU32 color = e.isPlayer
            ? ImGui::ColorConvertFloat4ToU32(m_playerColor)
            : ImGui::ColorConvertFloat4ToU32(m_mobColor);

        float scale = 1.0f / (e.distance * 0.05f + 0.3f);
        float halfW = 14.0f * scale;
        float boxH  = 36.0f * scale;

        float left = e.screenX - halfW, right = e.screenX + halfW;
        float top = e.screenY - boxH, bottom = e.screenY + boxH * 0.3f;

        dl->AddRect(ImVec2(left, top), ImVec2(right, bottom), color, 0.f, 0, 2.f);

        if (!e.name.empty()) {
            ImVec2 ts = ImGui::CalcTextSize(e.name.c_str());
            dl->AddText(ImVec2(e.screenX - ts.x * 0.5f, top - 14.f),
                        IM_COL32(255,255,255,255), e.name.c_str());
        }

        char distBuf[32];
        snprintf(distBuf, sizeof(distBuf), "%.1fm", e.distance);
        ImVec2 ds = ImGui::CalcTextSize(distBuf);
        dl->AddText(ImVec2(e.screenX - ds.x * 0.5f, bottom + 2.f),
                    IM_COL32(200,200,200,255), distBuf);
    }

    if (m_showBlocks) {
        ImU32 blockCol = ImGui::ColorConvertFloat4ToU32(m_blockColor);
        for (const auto& b : m_blocks) {
            float sx, sy;
            if (!worldToScreen(b.x, b.y, b.z, sx, sy)) continue;
            float ddx = b.x - m_camX, ddy = b.y - m_camY, ddz = b.z - m_camZ;
            float dist = sqrtf(ddx*ddx + ddy*ddy + ddz*ddz);
            if (dist > m_maxDistance) continue;

            float size = 6.0f / (dist * 0.05f + 0.3f);
            dl->AddRect(ImVec2(sx-size, sy-size), ImVec2(sx+size, sy+size), blockCol, 0.f, 0, 2.f);

            char label[64];
            snprintf(label, sizeof(label), "%s %.0fm", b.type.c_str(), dist);
            dl->AddText(ImVec2(sx + size + 3.f, sy - 6.f), IM_COL32(255,255,200,255), label);
        }
    }
}

// ── Module callbacks ─────────────────────────────────────────────────────────

void ESPModule::onRender() {
    JNIEnv* env = Java::GetEnv();
    if (!env) return;
    if (env->PushLocalFrame(32) < 0) return;

    jobject player = Minecraft::GetPlayer(env);
    if (!player) { env->PopLocalFrame(nullptr); return; }

    if (!s_esp.attempted)
        discoverESP(env, player);

    if (!s_esp.ok) { env->PopLocalFrame(nullptr); return; }

    updateCamera(env, player);
    env->PopLocalFrame(nullptr);

    m_frameCounter++;
    if (m_frameCounter >= 5) {
        m_frameCounter = 0;
        updateEntities(env);
    } else {
        for (auto& e : m_entities)
            e.onScreen = worldToScreen(e.x, e.y + 1.0f, e.z, e.screenX, e.screenY);
    }

    if (m_showBlocks)
        updateBlocks(env);

    drawESP();
}

void ESPModule::onRenderImGui() {
    if (!s_esp.ok && s_esp.attempted) {
        ImGui::TextColored(ImVec4(0.9f,0.3f,0.3f,1.f), "Error: %s", s_esp.status.c_str());
        return;
    }

    if (ImGui::CollapsingHeader("ESP Settings")) {
        ImGui::Checkbox("Players", &m_showPlayers);
        if (m_showPlayers) {
            ImGui::SameLine();
            ImGui::ColorEdit4("##PlayerCol", &m_playerColor.x,
                ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
        }
        ImGui::Checkbox("Mobs", &m_showMobs);
        if (m_showMobs) {
            ImGui::SameLine();
            ImGui::ColorEdit4("##MobCol", &m_mobColor.x,
                ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
        }
        ImGui::Checkbox("Bloques", &m_showBlocks);
        if (m_showBlocks) {
            ImGui::SameLine();
            ImGui::ColorEdit4("##BlockCol", &m_blockColor.x,
                ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
        }
        ImGui::SliderFloat("Distancia", &m_maxDistance, 8.0f, 128.0f, "%.0f");
        ImGui::TextDisabled("Entidades: %d", (int)m_entities.size());
        if (m_showBlocks)
            ImGui::TextDisabled("Bloques: %d", (int)m_blocks.size());
    }
}
