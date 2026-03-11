#include <windows.h>
#include <string>
#include <cstdio>

#include "Hooks.h"
#include "Logger.h"
#include "Java.h"
#include "Minecraft.h"
#include "ModuleManager.h"
#include "MinHook.h"
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_win32.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

#pragma warning(disable: 4100)

// ── Minimal GL declarations (from opengl32.lib, no GL headers needed) ────────
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int          GLint;
typedef unsigned char GLboolean;

#define GL_DEPTH_TEST           0x0B71
#define GL_BLEND                0x0BE2
#define GL_SRC_ALPHA            0x0302
#define GL_ONE_MINUS_SRC_ALPHA  0x0303
#define GL_FRAMEBUFFER          0x8D40
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_COLOR_BUFFER_BIT     0x00004000
#define GL_SCISSOR_TEST         0x0C11
#define GL_NO_ERROR             0
#define GL_VERSION              0x1F02
#define GL_RENDERER             0x1F01
#define GL_VIEWPORT             0x0BA2

typedef unsigned char GLubyte;

extern "C" {
    __declspec(dllimport) void            __stdcall glGetIntegerv(GLenum pname, GLint* data);
    __declspec(dllimport) void            __stdcall glEnable(GLenum cap);
    __declspec(dllimport) void            __stdcall glDisable(GLenum cap);
    __declspec(dllimport) GLboolean       __stdcall glIsEnabled(GLenum cap);
    __declspec(dllimport) void            __stdcall glBlendFunc(GLenum sfactor, GLenum dfactor);
    __declspec(dllimport) void            __stdcall glClearColor(float r, float g, float b, float a);
    __declspec(dllimport) void            __stdcall glClear(GLuint mask);
    __declspec(dllimport) void            __stdcall glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a);
    __declspec(dllimport) GLenum          __stdcall glGetError(void);
    __declspec(dllimport) const GLubyte*  __stdcall glGetString(GLenum name);
    __declspec(dllimport) void            __stdcall glPixelStorei(GLenum pname, GLint param);
    __declspec(dllimport) void            __stdcall glReadPixels(GLint x, GLint y, GLint width, GLint height, GLenum format, GLenum type, void* pixels);
}

#define GL_PIXEL_UNPACK_BUFFER          0x88EC
#define GL_PIXEL_UNPACK_BUFFER_BINDING  0x88EF
#define GL_PIXEL_PACK_BUFFER            0x88EB
#define GL_PIXEL_PACK_BUFFER_BINDING    0x88ED
#define GL_UNPACK_ROW_LENGTH            0x0CF2
#define GL_UNPACK_ALIGNMENT             0x0CF5
#define GL_RGBA                         0x1908
#define GL_UNSIGNED_BYTE                0x1401

#define GL_FUNC_ADD 0x8006

// GL 1.5+ extensions — loaded at runtime via wglGetProcAddress
typedef void (__stdcall* PFN_glBindFramebuffer)(GLenum target, GLuint framebuffer);
static PFN_glBindFramebuffer fnBindFramebuffer = nullptr;
typedef void (__stdcall* PFN_glBindBuffer)(GLenum target, GLuint buffer);
static PFN_glBindBuffer fnBindBuffer = nullptr;
typedef void (__stdcall* PFN_glBlendEquation)(GLenum mode);
static PFN_glBlendEquation fnBlendEquation = nullptr;

namespace Hooks {

bool shouldEject = false;

typedef BOOL (WINAPI* tSwapBuffers)(HDC);
static tSwapBuffers s_origSwap    = nullptr;
static bool         s_ready       = false;
static bool         s_showMenu    = true;
static HWND         s_hwnd        = nullptr;   // Valid HWND for ImGui_ImplWin32_Init
static HWND         s_gameHwnd    = nullptr;   // GLFW game window (WndProc + ScreenToClient)
static WNDPROC      s_origWndProc = nullptr;
static bool         s_initFailed  = false;

// ── Style ───────────────────────────────────────────────────────────────────
static void ApplyStyle()
{
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding    = 6.f;
    st.FrameRounding     = 4.f;
    st.GrabRounding      = 4.f;
    st.ScrollbarRounding = 4.f;
    st.WindowBorderSize  = 1.f;
    st.FrameBorderSize   = 0.f;

    ImVec4* c = st.Colors;
    c[ImGuiCol_WindowBg]       = {0.10f, 0.10f, 0.13f, 0.95f};
    c[ImGuiCol_TitleBg]        = {0.08f, 0.08f, 0.12f, 1.00f};
    c[ImGuiCol_TitleBgActive]  = {0.12f, 0.14f, 0.26f, 1.00f};
    c[ImGuiCol_Button]         = {0.18f, 0.20f, 0.38f, 0.80f};
    c[ImGuiCol_ButtonHovered]  = {0.24f, 0.28f, 0.52f, 1.00f};
    c[ImGuiCol_ButtonActive]   = {0.30f, 0.36f, 0.65f, 1.00f};
    c[ImGuiCol_FrameBg]        = {0.16f, 0.16f, 0.22f, 1.00f};
    c[ImGuiCol_CheckMark]      = {0.40f, 0.70f, 1.00f, 1.00f};
    c[ImGuiCol_Tab]            = {0.14f, 0.14f, 0.20f, 1.00f};
    c[ImGuiCol_TabHovered]     = {0.22f, 0.26f, 0.48f, 1.00f};
    c[ImGuiCol_TabSelected]    = {0.20f, 0.24f, 0.45f, 1.00f};
    c[ImGuiCol_Header]         = {0.20f, 0.22f, 0.40f, 0.70f};
    c[ImGuiCol_HeaderHovered]  = {0.26f, 0.30f, 0.55f, 0.90f};
    c[ImGuiCol_Separator]      = {0.28f, 0.28f, 0.40f, 0.80f};
}

// ── WndProc hook ────────────────────────────────────────────────────────────
static LRESULT CALLBACK hkWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // INSERT toggle moved to hkSwapBuffers (GetAsyncKeyState) for reliability.

    if (s_ready && !s_initFailed) {
        ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam);

        // Block ONLY specific input messages when menu is open.
        // MUST NOT block WM_INPUT, WM_MOUSEMOVE, WM_ACTIVATE, etc.
        // or LWJGL/GLFW will hang waiting for events.
        if (s_showMenu) {
            switch (msg) {
            case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
            case WM_MOUSEWHEEL:  case WM_MOUSEHWHEEL:
                if (ImGui::GetIO().WantCaptureMouse) return 1;
                break;
            case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR:
            case WM_SYSKEYDOWN: case WM_SYSKEYUP:
                if (ImGui::GetIO().WantCaptureKeyboard) return 1;
                break;
            }
        }
    }

    return CallWindowProcA(s_origWndProc, hWnd, msg, wParam, lParam);
}

// ── Debug tab ────────────────────────────────────────────────────────────────
static void DrawDebugTab(JNIEnv* env)
{
    auto row = [](bool ok, const char* label, const char* detail)
    {
        ImVec4 col = ok ? ImVec4{0.25f,0.90f,0.30f,1.f}
                        : ImVec4{0.85f,0.25f,0.25f,1.f};
        ImGui::TextColored(col, ok ? "[OK]" : "[--]");
        ImGui::SameLine();
        ImGui::Text("%-24s", label);
        if (detail && detail[0]) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", detail);
        }
    };

    ImGui::SeparatorText("Sistemas");
    row(Java::jvm  != nullptr,  "JVM",              Java::jvm ? "encontrada" : "jvm.dll no cargado");
    row(env        != nullptr,  "JNIEnv",           env ? "render thread OK" : "AttachCurrentThread fallo");
    row(Minecraft::fabricDetected,
        "Fabric Loader",
        Minecraft::fabricDetected
            ? (Minecraft::fabricLoaderVersion.empty() ? "detectado" : Minecraft::fabricLoaderVersion.c_str())
            : "no detectado");
    row(Minecraft::minecraftClientFound,
        "MinecraftClient",
        Minecraft::minecraftClientFound ? "class_310 OK" : "no encontrado");
    row(!Minecraft::gameVersion.empty(),
        "Version Minecraft",
        Minecraft::gameVersion.empty() ? "desconocida" : Minecraft::gameVersion.c_str());
    row(!Minecraft::javaRuntimeVersion.empty(),
        "Java Runtime",
        Minecraft::javaRuntimeVersion.empty() ? "?" : Minecraft::javaRuntimeVersion.c_str());

    ImGui::Spacing();
    ImGui::SeparatorText("Controles");
    ImGui::BulletText("INSERT  ->  mostrar / ocultar menu");
    ImGui::BulletText("END     ->  ejectar DLL");

    ImGui::Spacing();
    ImGui::SeparatorText("Log");

    ImGui::BeginChild("##log", ImVec2(0.f, 190.f), ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_HorizontalScrollbar);

    const ImVec4 cInfo  = {0.80f, 0.85f, 0.95f, 1.f};
    const ImVec4 cWarn  = {1.00f, 0.85f, 0.20f, 1.f};
    const ImVec4 cError = {1.00f, 0.30f, 0.30f, 1.f};

    auto logSnapshot = Logger::snapshot();

    for (const auto& line : logSnapshot) {
        ImVec4 col = cInfo;
        if (line.find("[WARN]")  != std::string::npos) col = cWarn;
        if (line.find("[ERROR]") != std::string::npos) col = cError;
        ImGui::TextColored(col, "%s", line.c_str());
    }

    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.f)
        ImGui::SetScrollHereY(1.f);

    ImGui::EndChild();
}

// ── Modules tab ──────────────────────────────────────────────────────────────
static void DrawModulesTab()
{
    const auto& mods = ModuleManager::all();
    if (mods.empty()) {
        ImGui::TextDisabled("No hay modulos registrados aun.");
        ImGui::TextDisabled("Agrega modulos con ModuleManager::addModule().");
        return;
    }

    static const Category catOrder[]  = { Category::MOVEMENT, Category::COMBAT,
                                           Category::RENDER,   Category::MISC };
    static const char*    catLabel[]  = { "Movimiento", "Combate", "Render", "Misc" };

    for (int ci = 0; ci < 4; ++ci) {
        bool any = false;
        for (const auto* m : mods)
            if (m->category == catOrder[ci]) { any = true; break; }
        if (!any) continue;

        ImGui::SeparatorText(catLabel[ci]);

        for (auto* m : mods) {
            if (m->category != catOrder[ci]) continue;

            ImGui::PushID(m->name.c_str());

            bool en = m->enabled;
            if (ImGui::Checkbox("##toggle", &en))
                m->setEnabled(en);
            ImGui::SameLine();
            ImGui::Text("%s", m->name.c_str());
            if (!m->description.empty()) {
                ImGui::SameLine();
                ImGui::TextDisabled("  %s", m->description.c_str());
            }

            // Show module-specific settings inline (indented)
            if (m->enabled) {
                ImGui::Indent(24.f);
                m->onRenderImGui();
                ImGui::Unindent(24.f);
            }

            ImGui::PopID();
        }
    }
}

// ── First-frame init (uses C++ freely, called from SEH wrapper) ──────────────
static bool DoFirstFrameInit(HDC hDC)
{
    Logger::info("hkSwapBuffers: primer frame, iniciando...");

    // ── Step 1: Find the GLFW game window from the rendering DC ──────────
    s_gameHwnd = WindowFromDC(hDC);
    if (s_gameHwnd) {
        RECT r = {};
        GetClientRect(s_gameHwnd, &r);
        char cls[128] = {};
        GetClassNameA(s_gameHwnd, cls, sizeof(cls));
        Logger::info(std::string("Game HWND: class=\"") + cls + "\" client=" +
                     std::to_string(r.right) + "x" + std::to_string(r.bottom));
    }

    // ── Step 2: Choose a valid HWND for ImGui_ImplWin32_Init ─────────────
    //   The GLFW window often reports 0x0 GetClientRect, which breaks the
    //   Win32 backend. The console window (from AllocConsole) has a valid
    //   client rect. We override display size from GL_VIEWPORT anyway.
    s_hwnd = nullptr;
    if (s_gameHwnd) {
        RECT r = {};
        GetClientRect(s_gameHwnd, &r);
        if (r.right > 0 && r.bottom > 0)
            s_hwnd = s_gameHwnd;   // Game HWND has valid size — use it
    }
    if (!s_hwnd) {
        HWND consoleWnd = GetConsoleWindow();
        if (consoleWnd && IsWindow(consoleWnd)) {
            s_hwnd = consoleWnd;
            Logger::info("Using console HWND for ImGui init (game HWND has 0x0 rect)");
        }
    }
    if (!s_hwnd) {
        if (s_gameHwnd) {
            s_hwnd = s_gameHwnd;   // Last resort: 0x0 GLFW HWND
            Logger::warn("Using 0x0 game HWND for ImGui init (no console)");
        } else {
            Logger::warn("No HWND found, waiting...");
            return false;
        }
    }

    // ── Step 3: Hook WndProc on the game window (scroll + input events) ──
    HWND wndProcTarget = (s_gameHwnd && IsWindow(s_gameHwnd)) ? s_gameHwnd : s_hwnd;
    s_origWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrA(wndProcTarget, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(hkWndProc)));
    Logger::info(std::string("WndProc hooked on ") +
                 (wndProcTarget == s_gameHwnd ? "game" : "fallback") + " HWND");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    Logger::info("hkSwapBuffers: ImGui contexto creado.");

    ImGuiIO& io   = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ApplyStyle();

    // Log GL version for diagnostics
    const char* glVer = (const char*)glGetString(GL_VERSION);
    const char* glRen = (const char*)glGetString(GL_RENDERER);
    Logger::info(std::string("GL Version: ") + (glVer ? glVer : "unknown"));
    Logger::info(std::string("GL Renderer: ") + (glRen ? glRen : "unknown"));

    // Minecraft 1.17+ uses OpenGL 3.2 CORE profile.
    // GLSL #version 130 does NOT compile in core profile (min is 150).
    // Auto-detect: if GL >= 3.3 use 330, else use 150 (safe for GL 3.2 core).
    const char* glslVersion = "#version 150";
    if (glVer) {
        int maj = 0, min = 0;
        if (sscanf_s(glVer, "%d.%d", &maj, &min) == 2 && (maj > 3 || (maj == 3 && min >= 3)))
            glslVersion = "#version 330";
    }
    Logger::info(std::string("GLSL version: ") + glslVersion);

    Logger::info("hkSwapBuffers: Iniciando ImGui_ImplWin32...");
    if (!ImGui_ImplWin32_Init(s_hwnd)) {
        Logger::error("ImGui_ImplWin32_Init FAILED!");
        return false;
    }
    Logger::info("hkSwapBuffers: Iniciando ImGui_ImplOpenGL3...");
    if (!ImGui_ImplOpenGL3_Init(glslVersion)) {
        Logger::error("ImGui_ImplOpenGL3_Init FAILED! GL loader may have failed.");
        return false;
    }

    // Check for GL errors after ImGui init
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        char errBuf[64];
        sprintf_s(errBuf, "GL error after ImGui init: 0x%X", (unsigned)err);
        Logger::warn(errBuf);
    } else {
        Logger::info("ImGui inicializado correctamente (sin errores GL).");
    }

    // Load GL extension functions
    fnBindFramebuffer = reinterpret_cast<PFN_glBindFramebuffer>(
        wglGetProcAddress("glBindFramebuffer"));
    fnBindBuffer = reinterpret_cast<PFN_glBindBuffer>(
        wglGetProcAddress("glBindBuffer"));
    fnBlendEquation = reinterpret_cast<PFN_glBlendEquation>(
        wglGetProcAddress("glBlendEquation"));
    Logger::info(std::string("GL extensions: glBindFramebuffer=") +
                 (fnBindFramebuffer ? "OK" : "MISSING") +
                 " glBindBuffer=" + (fnBindBuffer ? "OK" : "MISSING") +
                 " glBlendEquation=" + (fnBlendEquation ? "OK" : "MISSING"));

    Logger::info("hkSwapBuffers: Iniciando Java...");
    if (Java::Init()) {
        JNIEnv* env = Java::GetEnv();
        if (env)
            Minecraft::Init(env);
        else
            Logger::error("No se pudo obtener JNIEnv en el render thread.");
    }

    ModuleManager::init();
    Logger::info("ShadowClient listo.  INSERT = menu   END = ejectar");
    return true;
}

// ── Render one ImGui frame (uses C++ freely, called from SEH wrapper) ────────
static void RenderFrame()
{
    // ── Save Minecraft's FBO and switch to default framebuffer (FBO 0) ────
    //   Minecraft may leave a non-default FBO bound (post-processing, etc.).
    //   We must render ImGui to FBO 0 because that's what SwapBuffers presents.
    GLint prevFBO = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFBO);
    if (prevFBO != 0 && fnBindFramebuffer) {
        fnBindFramebuffer(GL_FRAMEBUFFER, 0);
        static bool s_loggedFBO = false;
        if (!s_loggedFBO) {
            s_loggedFBO = true;
            char buf[80];
            sprintf_s(buf, "Switched from FBO %d to FBO 0 for ImGui", prevFBO);
            Logger::info(buf);
        }
    }

    // ── Reset ALL GL state that Minecraft may have left dirty ─────────────
    //   Any of these being wrong can cause invisible/transparent ImGui:
    //   - ColorMask: MC may disable RGB or alpha writes
    //   - BlendEquation: MC may use subtract/min/max instead of add
    //   - BlendFunc: MC may use additive or other non-standard blending
    //   - DepthTest: would cause ImGui to be depth-tested against MC's depth buffer
    //   - ScissorTest: would clip ImGui to MC's scissor rect
    GLboolean prevDepthTest = glIsEnabled(GL_DEPTH_TEST);
    GLboolean prevBlend     = glIsEnabled(GL_BLEND);
    GLboolean prevScissor   = glIsEnabled(GL_SCISSOR_TEST);

    glColorMask(1, 1, 1, 1);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    if (fnBlendEquation) fnBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // ── Critical: clean up GL state before ImGui creates its font texture ──
    //   On the first frame, ImGui_ImplOpenGL3_NewFrame() calls CreateDeviceObjects()
    //   which uploads the font atlas via glTexImage2D. If Minecraft left a PBO
    //   (Pixel Buffer Object) bound, glTexImage2D reads from the PBO offset
    //   instead of the system memory pointer → empty font texture → invisible UI.
    {
        static bool s_glCleaned = false;
        if (!s_glCleaned) {
            s_glCleaned = true;
            if (fnBindBuffer) {
                GLint pbo = 0;
                glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
                if (pbo != 0) {
                    fnBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
                    Logger::info("FIXED: Unbound PBO " + std::to_string(pbo) +
                                 " (was interfering with font texture upload!)");
                } else {
                    Logger::info("No PBO bound (GL_PIXEL_UNPACK_BUFFER=0)");
                }
                GLint ppbo = 0;
                glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &ppbo);
                if (ppbo != 0) fnBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            }
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        }
    }

    ImGui_ImplOpenGL3_NewFrame();

    // Check for GL errors after first NewFrame (shader + font texture creation)
    {
        static bool s_checkedNewFrame = false;
        if (!s_checkedNewFrame) {
            s_checkedNewFrame = true;
            GLenum err = glGetError();
            if (err != GL_NO_ERROR) {
                char errBuf[64];
                sprintf_s(errBuf, "GL error after first NewFrame: 0x%X", (unsigned)err);
                Logger::warn(errBuf);
            } else {
                Logger::info("First ImGui_ImplOpenGL3_NewFrame OK");
            }
        }
    }

    ImGui_ImplWin32_NewFrame();

    // ── Override display size + input (handles broken HWND situations) ───
    {
        ImGuiIO& io = ImGui::GetIO();

        // ALWAYS override display size from GL viewport.
        GLint vp[4] = {};
        glGetIntegerv(GL_VIEWPORT, vp);
        if (vp[2] > 0 && vp[3] > 0)
            io.DisplaySize = ImVec2((float)vp[2], (float)vp[3]);

        // Force app focus
        io.AddFocusEvent(true);

        // Draw ImGui software cursor when menu is visible.
        io.MouseDrawCursor = s_showMenu;

        // Mouse position
        POINT pt;
        if (GetCursorPos(&pt)) {
            HWND mouseHwnd = s_gameHwnd ? s_gameHwnd : s_hwnd;
            if (mouseHwnd && IsWindow(mouseHwnd))
                ScreenToClient(mouseHwnd, &pt);
            io.AddMousePosEvent((float)pt.x, (float)pt.y);
        }

        // Mouse buttons via GetAsyncKeyState (always works)
        io.AddMouseButtonEvent(0, (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
        io.AddMouseButtonEvent(1, (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
        io.AddMouseButtonEvent(2, (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0);
    }

    ImGui::NewFrame();

    // Run module logic every frame (ESP drawing, AutoSprint, etc.)
    ModuleManager::onRender();

    if (s_showMenu) {
        static char s_title[64] = "ShadowClient";
        if (!Minecraft::gameVersion.empty() &&
            strcmp(s_title, "ShadowClient") == 0)
        {
            _snprintf_s(s_title, sizeof(s_title), _TRUNCATE,
                        "ShadowClient  |  Minecraft %s",
                        Minecraft::gameVersion.c_str());
        }

        ImGui::SetNextWindowSize(ImVec2(520.f, 480.f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos (ImVec2( 40.f,  40.f), ImGuiCond_FirstUseEver);

        ImGui::Begin(s_title, &s_showMenu, ImGuiWindowFlags_NoCollapse);

        if (ImGui::BeginTabBar("##tabs")) {
            if (ImGui::BeginTabItem("  Debug  ")) {
                DrawDebugTab(Java::GetEnv());
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("  Modulos  ")) {
                DrawModulesTab();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::Spacing();
        ImGui::TextDisabled("INSERT: toggle menu   |   END: ejectar");
        ImGui::End();
    }

    ImGui::Render();
    ImDrawData* drawData = ImGui::GetDrawData();

    // Ensure clean GL state for ImGui's RenderDrawData (belt + suspenders)
    glColorMask(1, 1, 1, 1);
    glDisable(GL_SCISSOR_TEST);
    if (fnBlendEquation) fnBlendEquation(GL_FUNC_ADD);

    ImGui_ImplOpenGL3_RenderDrawData(drawData);

    // One-time diagnostic after first render
    static bool s_loggedFirstRender = false;
    if (!s_loggedFirstRender) {
        s_loggedFirstRender = true;
        ImGuiIO& diagIO = ImGui::GetIO();
        Logger::info("ImGui display: " + std::to_string((int)diagIO.DisplaySize.x) + "x" +
                     std::to_string((int)diagIO.DisplaySize.y));
        Logger::info("ImGui draw: " + std::to_string(drawData->TotalVtxCount) + " verts, " +
                     std::to_string(drawData->CmdListsCount) + " cmd lists");
        char buf[128];
        sprintf_s(buf, "FBO at hook time: %d", prevFBO);
        Logger::info(buf);
        GLenum renderErr = glGetError();
        if (renderErr != GL_NO_ERROR) {
            sprintf_s(buf, "GL error after first render: 0x%X", (unsigned)renderErr);
            Logger::warn(buf);
        } else {
            Logger::info("Primer render OK (sin errores GL).");
        }
    }

    // Force alpha channel to 1.0 — prevents DWM window transparency.
    glDisable(GL_SCISSOR_TEST);
    glColorMask(0, 0, 0, 1);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glColorMask(1, 1, 1, 1);

    // ── Restore Minecraft's GL state ─────────────────────────────────────
    if (prevFBO != 0 && fnBindFramebuffer)
        fnBindFramebuffer(GL_FRAMEBUFFER, prevFBO);
    if (prevDepthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (prevScissor)   glEnable(GL_SCISSOR_TEST);
    if (prevBlend)     glEnable(GL_BLEND);      else glDisable(GL_BLEND);
}

// ── Hooked SwapBuffers (SEH wrapper — NO C++ objects here) ───────────────────
static BOOL WINAPI hkSwapBuffers(HDC hDC)
{
    // --- Verify GL context is current (diagnostic) ---
    {
        static bool s_loggedCtx = false;
        HGLRC ctx = wglGetCurrentContext();
        if (!s_loggedCtx) {
            s_loggedCtx = true;
            char buf[64];
            sprintf_s(buf, "GL context in hook: 0x%p", ctx);
            Logger::info(buf);
            if (!ctx) Logger::warn("NO GL CONTEXT — all GL calls will be no-ops!");
        }
        if (!ctx) return s_origSwap(hDC);
    }

    // --- First-frame init ---
    if (!s_ready) {
        __try {
            if (!DoFirstFrameInit(hDC))
                return s_origSwap(hDC);
            s_ready = true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            Logger::crashNote("CRASH in first-frame init!");
            s_ready = true;
            s_initFailed = true;
            s_showMenu = false;
            return s_origSwap(hDC);
        }
    }

    // --- Hotkeys via GetAsyncKeyState (works regardless of WndProc) ---
    if (GetAsyncKeyState(VK_END) & 1)
        shouldEject = true;

    {
        static bool s_insWasDown = false;
        bool insDown = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (insDown && !s_insWasDown)
            s_showMenu = !s_showMenu;
        s_insWasDown = insDown;
    }

    // --- Module keybind toggling ---
    {
        const auto& mods = ModuleManager::all();
        for (auto* m : mods) {
            if (m->key == 0) continue;
            if (GetAsyncKeyState(m->key) & 1)
                m->toggle();
        }
    }

    // --- ImGui frame ---
    if (!s_initFailed) {
        __try {
            RenderFrame();
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            // Restore critical GL state that RenderFrame may have left dirty.
            // If glColorMask is stuck at (0,0,0,1) the game looks frozen.
            glColorMask(1, 1, 1, 1);
            static int s_crashCount = 0;
            if (s_crashCount++ < 3)
                Logger::crashNote("RenderFrame CRASHED");
        }
    }

    return s_origSwap(hDC);
}

// ── Public ───────────────────────────────────────────────────────────────────
void Init()
{
    Logger::info("Hooks::Init iniciado.");

    MH_STATUS mhStatus = MH_Initialize();
    if (mhStatus != MH_OK) {
        Logger::error("Hooks: MH_Initialize fallo. Status=" + std::to_string(mhStatus));
        return;
    }
    Logger::info("Hooks: MinHook inicializado.");

    // ── Hook gdi32!SwapBuffers (NOT opengl32!wglSwapBuffers) ─────────────
    //   GLFW calls GDI32's SwapBuffers, which is upstream of the NVIDIA ICD.
    //   Hooking opengl32!wglSwapBuffers is too late — the NVIDIA driver's
    //   internal back buffer is no longer writable at that point (all GL
    //   calls, including glReadPixels, return zeros).
    void* pFn = nullptr;
    const char* hookSource = nullptr;

    HMODULE hGDI = GetModuleHandleA("gdi32.dll");
    if (hGDI) {
        pFn = reinterpret_cast<void*>(GetProcAddress(hGDI, "SwapBuffers"));
        if (pFn) hookSource = "gdi32!SwapBuffers";
    }

    // Fallback: opengl32!wglSwapBuffers (in case gdi32 doesn't work)
    if (!pFn) {
        HMODULE hGL = nullptr;
        for (int attempt = 0; attempt < 60; ++attempt) {
            hGL = GetModuleHandleA("opengl32.dll");
            if (hGL) break;
            if (attempt == 0) Logger::info("Hooks: Esperando opengl32.dll...");
            Sleep(500);
        }
        if (hGL) {
            pFn = reinterpret_cast<void*>(GetProcAddress(hGL, "wglSwapBuffers"));
            if (pFn) hookSource = "opengl32!wglSwapBuffers";
        }
    }

    if (!pFn) {
        Logger::error("Hooks: SwapBuffers no encontrado en ninguna DLL.");
        return;
    }
    Logger::info(std::string("Hooks: ") + hookSource + " encontrado.");

    mhStatus = MH_CreateHook(pFn, reinterpret_cast<void*>(&hkSwapBuffers),
                              reinterpret_cast<void**>(&s_origSwap));
    if (mhStatus != MH_OK) {
        Logger::error("Hooks: MH_CreateHook fallo. Status=" + std::to_string(mhStatus));
        return;
    }

    Logger::info("Hooks: Habilitando hook...");
    mhStatus = MH_EnableHook(MH_ALL_HOOKS);
    if (mhStatus != MH_OK) {
        Logger::error("Hooks: MH_EnableHook fallo. Status=" + std::to_string(mhStatus));
        return;
    }
    Logger::info(std::string("Hooks: ") + hookSource + " ACTIVO. Esperando primer frame...");
}

void Restore()
{
    // Signal the render thread to stop using ImGui/modules BEFORE cleanup.
    // Without this, the render thread could be inside RenderFrame() using
    // modules or ImGui while this thread deletes them → crash.
    bool wasReady = s_ready && !s_initFailed;
    s_initFailed = true;
    Sleep(200);  // Allow the current render frame to complete

    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();

    ModuleManager::shutdown();

    // Restore WndProc on whichever window we hooked
    HWND wndProcHwnd = (s_gameHwnd && IsWindow(s_gameHwnd)) ? s_gameHwnd : s_hwnd;
    if (wndProcHwnd && s_origWndProc)
        SetWindowLongPtrA(wndProcHwnd, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(s_origWndProc));

    if (wasReady) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        s_ready = false;
    }

    Java::Shutdown();
    Logger::info("Hooks restaurado.");
}

} // namespace Hooks
