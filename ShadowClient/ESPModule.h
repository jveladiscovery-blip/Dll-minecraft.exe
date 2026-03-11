#pragma once
#include "Module.h"
#include "jni_mini.h"
#include "imgui.h"
#include <vector>
#include <string>
#include <cmath>

struct ESPEntity {
    float x, y, z;         // world position
    float screenX, screenY; // projected screen position
    float distance;
    std::string name;
    bool isPlayer;
    bool onScreen;
};

class ESPModule : public Module {
public:
    ESPModule();
    void onRender() override;
    void onRenderImGui() override;

private:
    // Settings
    bool  m_showPlayers  = true;
    bool  m_showMobs     = true;
    bool  m_showBlocks   = false;
    float m_maxDistance   = 64.0f;
    ImVec4 m_playerColor = ImVec4(1.0f, 0.2f, 0.2f, 1.0f);
    ImVec4 m_mobColor    = ImVec4(0.2f, 1.0f, 0.2f, 1.0f);
    ImVec4 m_blockColor  = ImVec4(1.0f, 1.0f, 0.2f, 1.0f);

    // Cached entity data
    std::vector<ESPEntity> m_entities;
    int m_frameCounter = 0;

    // Block scan state
    struct BlockEntry { float x, y, z; std::string type; };
    std::vector<BlockEntry> m_blocks;
    int m_scanLayer   = 0;
    int m_scanTimer   = 0;
    float m_scanCenterX = 0, m_scanCenterY = 0, m_scanCenterZ = 0;

    // Camera state for projection
    float m_camX = 0, m_camY = 0, m_camZ = 0;
    float m_yaw = 0, m_pitch = 0;
    float m_fov = 70.0f;
    int   m_screenW = 0, m_screenH = 0;

    void updateEntities(JNIEnv* env);
    void updateBlocks(JNIEnv* env);
    void updateCamera(JNIEnv* env, jobject player);
    bool worldToScreen(float wx, float wy, float wz, float& sx, float& sy);
    void drawESP();

    // JNI helpers
    float getEntityFloat(JNIEnv* env, jobject entity, const char* method);
    std::string getEntityName(JNIEnv* env, jobject entity);
};
