/*
 * ImgWindow.cpp
 *
 * Integration for dear imgui into X-Plane.
 *
 * Copyright (C) 2018,2020, Christopher Collins
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
*/

#include "ImgWindow.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <XPLMUtilities.h>
#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>
#include <XPLMPlugin.h>
#include "contrib/DynaXPLM/dyna_XPLMDisplay.h"

#include "imgui_internal.h"
#include <sys/stat.h>
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#include <map>
#include <unordered_set>
#if defined(__APPLE__) || defined(__MACH__)
#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

// Returns false when X-Plane is running unfocused in the background (e.g. user
// Cmd-Tabbed / Alt-Tabbed to another desktop application). Software cursors are
// always suppressed while unfocused to avoid drawing ImGui's cursor underneath the
// foreground app's OS hardware cursor; hover coordinates are also suppressed by
// default unless opted in via SetAllowBackgroundHover(true). Uses runtime symbol
// lookup so downstream plugins require zero extra linker flags (-lobjc / AppKit / user32).
static bool IsHostAppForeground()
{
#if defined(__APPLE__) || defined(__MACH__)
#if defined(__arm64__) || defined(__aarch64__)
    typedef bool ObjCBool;
#else
    typedef signed char ObjCBool;
#endif
    typedef void* (*SelRegisterNameFn)(const char*);
    typedef ObjCBool (*MsgSendBoolFn)(void*, void*);

    static bool          s_Resolved    = false;
    static void**        s_NSAppPtr    = nullptr;
    static void*         s_IsActiveSel = nullptr;
    static MsgSendBoolFn s_MsgSend     = nullptr;

    if (!s_Resolved) {
        s_NSAppPtr = reinterpret_cast<void**>(dlsym(RTLD_DEFAULT, "NSApp"));
        SelRegisterNameFn selFn = reinterpret_cast<SelRegisterNameFn>(dlsym(RTLD_DEFAULT, "sel_registerName"));
        s_MsgSend = reinterpret_cast<MsgSendBoolFn>(dlsym(RTLD_DEFAULT, "objc_msgSend"));
        if (selFn) {
            s_IsActiveSel = selFn("isActive");
        }
        s_Resolved = true;
    }
    if (s_NSAppPtr && *s_NSAppPtr && s_IsActiveSel && s_MsgSend) {
        return s_MsgSend(*s_NSAppPtr, s_IsActiveSel) != 0;
    }
    return true;
#elif defined(_WIN32)
    typedef HWND  (WINAPI *GetForegroundWindowFn)();
    typedef DWORD (WINAPI *GetWindowThreadProcessIdFn)(HWND, LPDWORD);

    static bool                       s_Resolved  = false;
    static GetForegroundWindowFn      s_GetFgWnd  = nullptr;
    static GetWindowThreadProcessIdFn s_GetWndPid = nullptr;

    if (!s_Resolved) {
        HMODULE user32 = GetModuleHandleA("user32.dll");
        if (user32) {
            s_GetFgWnd  = reinterpret_cast<GetForegroundWindowFn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetForegroundWindow")));
            s_GetWndPid = reinterpret_cast<GetWindowThreadProcessIdFn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetWindowThreadProcessId")));
        }
        s_Resolved = true;
    }
    if (s_GetFgWnd && s_GetWndPid) {
        HWND fgWnd = s_GetFgWnd();
        if (!fgWnd) return false;
        DWORD fgPid = 0;
        s_GetWndPid(fgWnd, &fgPid);
        return (fgPid == GetCurrentProcessId());
    }
    return true;
#else
    return true;
#endif
}

XPLMKeyFlags
ImgWindow::GetModifierKeys(bool* outIsLive)
{
    if (dyna::Has_XPLMGetModifierKeys()) {
        if (outIsLive) *outIsLive = true;
        return dyna::XPLMGetModifierKeys();
    }

    // XPLM 440 xplm_CapsLockFlag bit (32) for consistent return semantics on older SDK headers
    constexpr XPLMKeyFlags kCapsLockFlag = dyna::xplm_CapsLockFlag;
    XPLMKeyFlags flags = 0;

#if defined(__APPLE__) || defined(__MACH__)
    const CGEventFlags modFlags = CGEventSourceFlagsState(kCGEventSourceStateCombinedSessionState);
    if (modFlags & kCGEventFlagMaskShift)      flags |= xplm_ShiftFlag;
    if (modFlags & kCGEventFlagMaskAlternate)  flags |= xplm_OptionAltFlag;
    if (modFlags & (kCGEventFlagMaskControl | kCGEventFlagMaskCommand)) flags |= xplm_ControlFlag;
    if (modFlags & kCGEventFlagMaskAlphaShift) flags |= kCapsLockFlag;
    if (outIsLive) *outIsLive = true;
#elif defined(_WIN32)
    if ((GetKeyState(VK_SHIFT)   & 0x8000) != 0) flags |= xplm_ShiftFlag;
    if ((GetKeyState(VK_MENU)    & 0x8000) != 0) flags |= xplm_OptionAltFlag;
    if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) flags |= xplm_ControlFlag;
    if ((GetKeyState(VK_CAPITAL) & 0x0001) != 0) flags |= kCapsLockFlag;
    if (outIsLive) *outIsLive = true;
#else
    if (outIsLive) *outIsLive = false;
#endif

    return flags;
}

/* ImGui version checks and refactor macros.
 * IMGUI_V190_REFACTOR defined for ImGui v1.90.0 and above (keyboard API refactor).
 * IMGUI_V192_REFACTOR defined for ImGui v1.92.0 and above (font atlas refactor).
 */
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
#define IMGUI_V190_REFACTOR

#if IMGUI_VERSION_NUM >= 19200
#define IMGUI_V192_REFACTOR
#endif

#endif
/* End ImGui version checks and refactor macros. */

/* Fallback for ImDrawCallback_ResetRenderState if not defined by the user's ImGui version */
#ifndef ImDrawCallback_ResetRenderState
#define ImDrawCallback_ResetRenderState (ImDrawCallback)(-8)
#endif

#ifdef IMGUI_V190_REFACTOR
static ImGuiKey vpXPLMKeyToImGuiKey(int inVirtualKey) {
    switch (inVirtualKey) {
        case XPLM_VK_TAB: return ImGuiKey_Tab;
        case XPLM_VK_LEFT: return ImGuiKey_LeftArrow;
        case XPLM_VK_RIGHT: return ImGuiKey_RightArrow;
        case XPLM_VK_UP: return ImGuiKey_UpArrow;
        case XPLM_VK_DOWN: return ImGuiKey_DownArrow;
        case XPLM_VK_PRIOR: return ImGuiKey_PageUp;
        case XPLM_VK_NEXT: return ImGuiKey_PageDown;
        case XPLM_VK_HOME: return ImGuiKey_Home;
        case XPLM_VK_END: return ImGuiKey_End;
        case XPLM_VK_INSERT: return ImGuiKey_Insert;
        case XPLM_VK_DELETE: return ImGuiKey_Delete;
        case XPLM_VK_BACK: return ImGuiKey_Backspace;
        case XPLM_VK_SPACE: return ImGuiKey_Space;
        case XPLM_VK_RETURN: return ImGuiKey_Enter;
        case XPLM_VK_ESCAPE: return ImGuiKey_Escape;
        case XPLM_VK_ENTER: return ImGuiKey_KeypadEnter;
        case XPLM_VK_NUMPAD0: return ImGuiKey_Keypad0;
        case XPLM_VK_NUMPAD1: return ImGuiKey_Keypad1;
        case XPLM_VK_NUMPAD2: return ImGuiKey_Keypad2;
        case XPLM_VK_NUMPAD3: return ImGuiKey_Keypad3;
        case XPLM_VK_NUMPAD4: return ImGuiKey_Keypad4;
        case XPLM_VK_NUMPAD5: return ImGuiKey_Keypad5;
        case XPLM_VK_NUMPAD6: return ImGuiKey_Keypad6;
        case XPLM_VK_NUMPAD7: return ImGuiKey_Keypad7;
        case XPLM_VK_NUMPAD8: return ImGuiKey_Keypad8;
        case XPLM_VK_NUMPAD9: return ImGuiKey_Keypad9;
        case XPLM_VK_MULTIPLY: return ImGuiKey_KeypadMultiply;
        case XPLM_VK_ADD: return ImGuiKey_KeypadAdd;
        case XPLM_VK_SEPARATOR: return ImGuiKey_KeypadDecimal;
        case XPLM_VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
        case XPLM_VK_DECIMAL: return ImGuiKey_KeypadDecimal;
        case XPLM_VK_DIVIDE: return ImGuiKey_KeypadDivide;
        case XPLM_VK_NUMPAD_ENT: return ImGuiKey_KeypadEnter;

        // Letters A-Z
        case XPLM_VK_A: return ImGuiKey_A;
        case XPLM_VK_B: return ImGuiKey_B;
        case XPLM_VK_C: return ImGuiKey_C;
        case XPLM_VK_D: return ImGuiKey_D;
        case XPLM_VK_E: return ImGuiKey_E;
        case XPLM_VK_F: return ImGuiKey_F;
        case XPLM_VK_G: return ImGuiKey_G;
        case XPLM_VK_H: return ImGuiKey_H;
        case XPLM_VK_I: return ImGuiKey_I;
        case XPLM_VK_J: return ImGuiKey_J;
        case XPLM_VK_K: return ImGuiKey_K;
        case XPLM_VK_L: return ImGuiKey_L;
        case XPLM_VK_M: return ImGuiKey_M;
        case XPLM_VK_N: return ImGuiKey_N;
        case XPLM_VK_O: return ImGuiKey_O;
        case XPLM_VK_P: return ImGuiKey_P;
        case XPLM_VK_Q: return ImGuiKey_Q;
        case XPLM_VK_R: return ImGuiKey_R;
        case XPLM_VK_S: return ImGuiKey_S;
        case XPLM_VK_T: return ImGuiKey_T;
        case XPLM_VK_U: return ImGuiKey_U;
        case XPLM_VK_V: return ImGuiKey_V;
        case XPLM_VK_W: return ImGuiKey_W;
        case XPLM_VK_X: return ImGuiKey_X;
        case XPLM_VK_Y: return ImGuiKey_Y;
        case XPLM_VK_Z: return ImGuiKey_Z;

        // Numbers 0-9
        case XPLM_VK_0: return ImGuiKey_0;
        case XPLM_VK_1: return ImGuiKey_1;
        case XPLM_VK_2: return ImGuiKey_2;
        case XPLM_VK_3: return ImGuiKey_3;
        case XPLM_VK_4: return ImGuiKey_4;
        case XPLM_VK_5: return ImGuiKey_5;
        case XPLM_VK_6: return ImGuiKey_6;
        case XPLM_VK_7: return ImGuiKey_7;
        case XPLM_VK_8: return ImGuiKey_8;
        case XPLM_VK_9: return ImGuiKey_9;

        // Punctuation and Symbols
        case XPLM_VK_EQUAL: return ImGuiKey_Equal;
        case XPLM_VK_MINUS: return ImGuiKey_Minus;
        case XPLM_VK_PERIOD: return ImGuiKey_Period;
        case XPLM_VK_COMMA: return ImGuiKey_Comma;
        case XPLM_VK_SLASH: return ImGuiKey_Slash;
        case XPLM_VK_SEMICOLON: return ImGuiKey_Semicolon;
        case XPLM_VK_QUOTE: return ImGuiKey_Apostrophe;
        case XPLM_VK_BACKSLASH: return ImGuiKey_Backslash;
        case XPLM_VK_LBRACE: return ImGuiKey_LeftBracket;
        case XPLM_VK_RBRACE: return ImGuiKey_RightBracket;
        case XPLM_VK_BACKQUOTE: return ImGuiKey_GraveAccent;

        // Function Keys F1-F12
        case XPLM_VK_F1: return ImGuiKey_F1;
        case XPLM_VK_F2: return ImGuiKey_F2;
        case XPLM_VK_F3: return ImGuiKey_F3;
        case XPLM_VK_F4: return ImGuiKey_F4;
        case XPLM_VK_F5: return ImGuiKey_F5;
        case XPLM_VK_F6: return ImGuiKey_F6;
        case XPLM_VK_F7: return ImGuiKey_F7;
        case XPLM_VK_F8: return ImGuiKey_F8;
        case XPLM_VK_F9: return ImGuiKey_F9;
        case XPLM_VK_F10: return ImGuiKey_F10;
        case XPLM_VK_F11: return ImGuiKey_F11;
        case XPLM_VK_F12: return ImGuiKey_F12;
    }
    return ImGuiKey_None;
}
#endif /* IMGUI_V190_REFACTOR */

// size of "frame" around a resizable window, by which its size can be changed
constexpr int WND_RESIZE_LEFT_WIDTH     = 15;
constexpr int WND_RESIZE_TOP_WIDTH      =  5;
constexpr int WND_RESIZE_RIGHT_WIDTH    = 15;
constexpr int WND_RESIZE_BOTTOM_WIDTH   = 15;

static XPLMDataRef gVrEnabledRef          = nullptr;
static XPLMDataRef gVrUsing3dMouseRef     = nullptr;
static XPLMDataRef gVrTeleportOnGroundRef = nullptr;
static XPLMDataRef gViewIsExternalRef     = nullptr;
static XPLMDataRef gPilotsHeadXRef        = nullptr;
static XPLMDataRef gPilotsHeadYRef        = nullptr;
static XPLMDataRef gPilotsHeadZRef        = nullptr;
static XPLMDataRef gViewXRef              = nullptr;
static XPLMDataRef gViewYRef              = nullptr;
static XPLMDataRef gViewZRef              = nullptr;
static XPLMDataRef gLocalXRef             = nullptr;
static XPLMDataRef gLocalYRef             = nullptr;
static XPLMDataRef gLocalZRef             = nullptr;
static XPLMDataRef gModelviewMatrixRef    = nullptr;
static XPLMDataRef gViewportRef         = nullptr;
static XPLMDataRef gProjectionMatrixRef = nullptr;
static XPLMDataRef gFrameRatePeriodRef  = nullptr;

std::shared_ptr<ImgFontAtlas> ImgWindow::sFontAtlas;
ImgWindow* ImgWindow::s_CurrentBuildingWindow = nullptr;
int ImgWindow::sBlankoutUntilCycle = 0;
int ImgWindow::sTopMenuBarMargin = ImgWindow::kDefaultTopMenuBarMargin;
int ImgWindow::sSystemTitleBarHeight = ImgWindow::kDefaultSystemTitleBarHeight;
bool ImgWindow::sSpanMonitorsForCentering = false;
float ImgWindow::sDefaultVrWheelRepeatInterval = ImgWindow::kDefaultVrWheelRepeatInterval;

// Tracks textures pending destruction and the cycle they were queued
static std::vector<std::pair<ImTextureID, int>> s_TexturesPendingDestruction;

#ifdef IMGUI_V192_REFACTOR
// Synchronizes a single ImGui v1.92+ ImTextureData with the active GPU backend (Panel Graphics
// or OpenGL). Ownership of each GPU handle lives 1-to-1 on ImTextureData::TexID (NEVER on
// per-window mFontTexture copies), so multiple ImgWindow instances sharing sFontAtlas can
// never double-destroy a retired XPLMTextureResource or draw a destroyed handle.
static void SyncImTextureData(ImTextureData* tex)
{
    if (!tex) {
        return;
    }

    if (tex->Status == ImTextureStatus_WantDestroy) {
        if (tex->TexID != ImTextureID_Invalid) {
            ImgWindow::DeleteTexture(tex->TexID);
            tex->SetTexID(ImTextureID_Invalid);
        }
        tex->SetStatus(ImTextureStatus_Destroyed);
        return;
    }

    const bool needsCreate = (tex->Status == ImTextureStatus_WantCreate) ||
                             (tex->Status == ImTextureStatus_OK && tex->TexID == ImTextureID_Invalid);
    const bool needsUpdate = (tex->Status == ImTextureStatus_WantUpdates);
    if (!needsCreate && !needsUpdate) {
        return;
    }

    if (!tex->Pixels || tex->Width <= 0 || tex->Height <= 0) {
        return;
    }

    const size_t pixelCount = static_cast<size_t>(tex->Width) * static_cast<size_t>(tex->Height);
#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
    if (ImgPanelGraphics::IsAvailable()) {
        // Reuse a static scratch buffer to avoid 4-16 MB heap churn while dragging zoom sliders.
        // Force RGB to pure white (255) so Panel Graphics straight-alpha blending treats the font
        // atlas strictly as a pure opacity mask (preventing black edge halos).
        static std::vector<unsigned char> s_UploadScratch;
        s_UploadScratch.resize(pixelCount * 4);
        if (tex->Format == ImTextureFormat_RGBA32) {
            const unsigned char* src = tex->Pixels;
            unsigned char* dst = s_UploadScratch.data();
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = 255;
                dst[i * 4 + 1] = 255;
                dst[i * 4 + 2] = 255;
                dst[i * 4 + 3] = src[i * 4 + 3];
            }
        } else {
            const unsigned char* src = tex->Pixels;
            unsigned char* dst = s_UploadScratch.data();
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = 255;
                dst[i * 4 + 1] = 255;
                dst[i * 4 + 2] = 255;
                dst[i * 4 + 3] = src[i];
            }
        }

        const ImTextureID oldID = tex->TexID;
        const ImTextureID newID = (ImTextureID)(intptr_t)ImgPanelGraphics::CreateTexture(
            s_UploadScratch.data(), tex->Width, tex->Height);
        if (newID != ImTextureID_Invalid) {
            if (oldID != ImTextureID_Invalid) {
                ImgWindow::DeleteTexture(oldID);
            }
            tex->SetTexID(newID);
            tex->SetStatus(ImTextureStatus_OK);
        }
        return;
    }
#endif

    // Legacy OpenGL backend: reuse GLuint in-place on updates, allocate on create.
    GLuint glTextureID = (GLuint)(intptr_t)tex->TexID;
    if (glTextureID == 0 || !glIsTexture(glTextureID)) {
        int texNum = 0;
        XPLMGenerateTextureNumbers(&texNum, 1);
        glTextureID = static_cast<GLuint>(texNum);
    }

    XPLMBindTexture2d(static_cast<int>(glTextureID), 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    if (tex->Format == ImTextureFormat_RGBA32) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tex->Width, tex->Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex->Pixels);
    } else {
        static std::vector<unsigned char> s_GlUploadScratch;
        s_GlUploadScratch.resize(pixelCount * 4);
        const unsigned char* src = tex->Pixels;
        unsigned char* dst = s_GlUploadScratch.data();
        for (size_t i = 0; i < pixelCount; ++i) {
            dst[i * 4 + 0] = 255;
            dst[i * 4 + 1] = 255;
            dst[i * 4 + 2] = 255;
            dst[i * 4 + 3] = src[i];
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tex->Width, tex->Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_GlUploadScratch.data());
    }

    tex->SetTexID((ImTextureID)(intptr_t)glTextureID);
    tex->SetStatus(ImTextureStatus_OK);
}

static void SyncAtlasTextures(ImFontAtlas* atlas, ImTextureID& outActiveTexID)
{
    if (!atlas) {
        return;
    }
    for (int i = 0; i < atlas->TexList.Size; ++i) {
        SyncImTextureData(atlas->TexList[i]);
    }
    if (atlas->TexData) {
        // Defensive: sync TexData if it isn't in TexList for any reason
        SyncImTextureData(atlas->TexData);
        outActiveTexID = atlas->TexData->TexID;
    } else {
        outActiveTexID = (ImTextureID)0;
    }
    if (ImgWindow::sFontAtlas && ImgWindow::sFontAtlas->getAtlas() == atlas) {
        ImgWindow::sFontAtlas->updateTextureTracking(outActiveTexID);
    }
}

// Helper to safely rebuild/advance a stealth-mode ImGui v1.92+ font atlas once per cycle.
// Preserves ImgWindow's shared-atlas semantics across all XPLM windows while honoring
// ImGui v1.92+'s ImTextureData WantCreate/WantUpdates/WantDestroy lifecycle cleanly.
void CheckAndRebuildAtlas(ImFontAtlas* atlas, ImTextureID& textureID)
{
    if (!atlas) {
        return;
    }

    // Honor "blankout" period, if any. (If so, skip rebuilding the atlas this frame.)
    if (XPLMGetCycleNumber() < ImgWindow::sBlankoutUntilCycle) {
        return;  // Skip checking/rebuilding this frame for now.
    }

    // --- V1.92 STEALTH MODE LIFECYCLE FIX ---
    // Because we are using a SHARED or per-window stealth atlas hidden from ImGui's automatic
    // NewFrame() list, we manually trigger the initial CPU build and advance per-atlas frame
    // state via atlas->Builder->FrameCount so ImGui garbage-collects retired BakedPool entries
    // and transitions WantDestroyNextFrame -> WantDestroy -> Destroyed cleanly.
    int currentFrame = XPLMGetCycleNumber();
    int lastAtlasFrame = (atlas->Builder != nullptr) ? atlas->Builder->FrameCount : -1;
    if (!atlas->TexIsBuilt || lastAtlasFrame < currentFrame) {
        if (!atlas->TexIsBuilt) {
            // Force ImGui to synchronously build the CPU texture buffers right now.
            // Strip RendererHasTextures across all contexts bound to this atlas (since ImGui
            // checks DrawListSharedDatas[0]->Context) so it preloads all glyph ranges, then restore.
            ImGuiIO& curIo = ImGui::GetIO();
            curIo.BackendFlags &= ~ImGuiBackendFlags_RendererHasTextures;
            for (int i = 0; i < atlas->DrawListSharedDatas.Size; ++i) {
                if (ImGuiContext* ctx = atlas->DrawListSharedDatas[i]->Context) {
                    ctx->IO.BackendFlags &= ~ImGuiBackendFlags_RendererHasTextures;
                }
            }
            extern void ImFontAtlasBuildMain(ImFontAtlas* atlas);
            ImFontAtlasBuildMain(atlas);
            for (int i = 0; i < atlas->DrawListSharedDatas.Size; ++i) {
                if (ImGuiContext* ctx = atlas->DrawListSharedDatas[i]->Context) {
                    ctx->IO.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
                }
            }
            curIo.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        }

        int nextAtlasFrame = (currentFrame > lastAtlasFrame) ? currentFrame : (lastAtlasFrame + 1);
        ImFontAtlasUpdateNewFrame(atlas, nextAtlasFrame, false);
    }

    // Sync all pending WantCreate / WantUpdates / WantDestroy textures owned by this atlas.
    SyncAtlasTextures(atlas, textureID);
    if (atlas->TexData && atlas->TexData->Pixels) {
        atlas->TexIsBuilt = true;
    }
}
#endif /* IMGUI_V192_REFACTOR */

ImgWindow::ImgWindow(
    int left,
    int top,
    int right,
    int bottom,
    XPLMWindowDecoration decoration,
    XPLMWindowLayer layer,
    bool cursors) :
    mFirstRender(true),
    mFontAtlas(sFontAtlas),
    mTop(top),
    mBottom(bottom),
    mLeft(left),
    mRight(right),
    bCanMove(layer != xplm_WindowLayerFlightOverlay || decoration != xplm_WindowDecorationNone),
    bHandleWndResize(xplm_WindowDecorationSelfDecoratedResizable == decoration),
    mDecoration(decoration),
    mPreferredLayer(layer),
    bUseImgCursors(cursors)
{
#if _DEBUG
    // Recommended by ImGui in imconfig.h:
    // Check to make sure the current data structures this file is using are matching the ones imgui.cpp is using.
    IMGUI_CHECKVERSION();
#endif

    // Note: GPU font texture binding is intentionally deferred until updateImgui() on the first
    // draw callback so constructing an ImgWindow during XPluginStart / XPluginEnable never touches
    // OpenGL or Panel Graphics before X-Plane enters an active drawing phase.
    ImGuiContext* prevCtx = ImGui::GetCurrentContext();
    ImFontAtlas *iFontAtlas = mFontAtlas ? mFontAtlas->getAtlas() : nullptr;
    mImGuiContext = ImGui::CreateContext(iFontAtlas);
    ImGui::SetCurrentContext(mImGuiContext);
    auto &io = ImGui::GetIO();

#ifdef IMGUI_V192_REFACTOR
    // Use "modern" self-managed font atlas to provide the same atlas semantics as the legacy code below, but in a way that is compatible with ImGui v1.92+.
    // (IMPORTANT: the font atlas is shared across all XPLM windows created from ImgWindow or ImgWindow-derived classes.)
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    // "Stealth Mode":
    // Remove io.Fonts (both when using the shared sFontAtlas AND when sFontAtlas is nullptr and
    // CreateContext allocated a per-window fallback atlas!) from the context's automatic update list.
    // Leaving a fallback io.Fonts in mImGuiContext->FontAtlases caused ImGui::NewFrame() to run
    // ImFontAtlasUpdateNewFrame(..., true) against our preloaded atlas, tripping assertions in
    // imgui_draw.cpp (lines 2774 & 2788) in Debug builds.
    if (io.Fonts) {
        for (int i = 0; i < mImGuiContext->FontAtlases.Size; i++) {
            if (mImGuiContext->FontAtlases[i] == io.Fonts) {
                mImGuiContext->FontAtlases.erase(mImGuiContext->FontAtlases.Data + i);
                break;
            }
        }
    }
#endif /* IMGUI_V192_REFACTOR */

    static bool first_init=false;
    if (!first_init) {
        gVrEnabledRef = XPLMFindDataRef("sim/graphics/VR/enabled");
        gVrUsing3dMouseRef = XPLMFindDataRef("sim/graphics/VR/using_3d_mouse");
        gModelviewMatrixRef = XPLMFindDataRef("sim/graphics/view/modelview_matrix");
        gViewportRef = XPLMFindDataRef("sim/graphics/view/viewport");
        gProjectionMatrixRef = XPLMFindDataRef("sim/graphics/view/projection_matrix");
        gFrameRatePeriodRef = XPLMFindDataRef("sim/operation/misc/frame_rate_period");
        first_init=true;
    }

#ifndef IMGUI_V192_REFACTOR
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM < 18000)
#ifndef IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    // we render ourselves, we don't use the DrawListsFunc
    io.RenderDrawListsFn = nullptr;
#endif
#endif
#endif /* IMGUI_V192_REFACTOR */

#ifndef IMGUI_V190_REFACTOR
    // set up the Keymap
    io.KeyMap[ImGuiKey_Tab] = XPLM_VK_TAB;
    io.KeyMap[ImGuiKey_LeftArrow] = XPLM_VK_LEFT;
    io.KeyMap[ImGuiKey_RightArrow] = XPLM_VK_RIGHT;
    io.KeyMap[ImGuiKey_UpArrow] = XPLM_VK_UP;
    io.KeyMap[ImGuiKey_DownArrow] = XPLM_VK_DOWN;
    io.KeyMap[ImGuiKey_PageUp] = XPLM_VK_PRIOR;
    io.KeyMap[ImGuiKey_PageDown] = XPLM_VK_NEXT;
    io.KeyMap[ImGuiKey_Home] = XPLM_VK_HOME;
    io.KeyMap[ImGuiKey_End] = XPLM_VK_END;
    io.KeyMap[ImGuiKey_Insert] = XPLM_VK_INSERT;
    io.KeyMap[ImGuiKey_Delete] = XPLM_VK_DELETE;
    io.KeyMap[ImGuiKey_Backspace] = XPLM_VK_BACK;
    io.KeyMap[ImGuiKey_Space] = XPLM_VK_SPACE;
    io.KeyMap[ImGuiKey_Enter] = XPLM_VK_RETURN;
    io.KeyMap[ImGuiKey_Escape] = XPLM_VK_ESCAPE;
    io.KeyMap[ImGuiKey_KeyPadEnter] = XPLM_VK_ENTER;
    io.KeyMap[ImGuiKey_A] = XPLM_VK_A;
    io.KeyMap[ImGuiKey_C] = XPLM_VK_C;
    io.KeyMap[ImGuiKey_V] = XPLM_VK_V;
    io.KeyMap[ImGuiKey_X] = XPLM_VK_X;
    io.KeyMap[ImGuiKey_Y] = XPLM_VK_Y;
    io.KeyMap[ImGuiKey_Z] = XPLM_VK_Z;
#endif /* IMGUI_V190_REFACTOR */

    // disable window rounding since we're not rendering the frame anyway.
    auto &style = ImGui::GetStyle();
    style.WindowRounding = 0;

    // Note: Font atlas GPU texture upload (both for ImGui <= 1.91 and v1.92+, and both for shared
    // sFontAtlas and fallback default io.Fonts) is handled lazily in updateImgui() on the first
    // actual draw callback so early window construction never makes premature GPU calls.

    // disable OSX-like keyboard behaviours always - we don't have the keymapping for it.
    io.ConfigMacOSXBehaviors = false;

#ifdef IMGUI_V190_REFACTOR
    // override to enable the required OSX behaviors specifically for macOS only.
#if defined(__APPLE__) || defined(__MACH__)
    io.ConfigMacOSXBehaviors = true;
#endif
#endif /* IMGUI_V190_REFACTOR */

    // try to inhibit a few resize/move behaviours that won't play nice with our window control.
    io.ConfigWindowsResizeFromEdges = false;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
    if (ImgPanelGraphics::IsAvailable()) {
        dyna::XPLMCreateWindow_t_440 windowParams = {};
        windowParams.structSize = static_cast<int>(sizeof(dyna::XPLMCreateWindow_t_440));
        windowParams.left = left;
        windowParams.top = top;
        windowParams.right = right;
        windowParams.bottom = bottom;
        windowParams.visible = 0;
        windowParams.drawWindowFunc = DrawWindowCB;
        windowParams.handleMouseClickFunc = HandleMouseClickCB;
        windowParams.handleKeyFunc = HandleKeyFuncCB;
        windowParams.handleCursorFunc = HandleCursorFuncCB;
        windowParams.handleMouseWheelFunc = HandleMouseWheelFuncCB;
        windowParams.refcon = reinterpret_cast<void*>(this);
        windowParams.decorateAsFloatingWindow = decoration;
        windowParams.layer = layer;
        windowParams.handleRightClickFunc = HandleRightClickFuncCB;
        windowParams.contentType = dyna::xplm_WindowContentTypePanelGraphics;

        mWindowID = dyna::XPLMCreateWindowEx(&windowParams);
    } else 
#endif
    {
        // Always pass the exact XPLM301 struct layout on the OpenGL fallback path so
        // hosts that define -DXPLM440=1 for unrelated APIs never pass an oversized
        // 440 structSize to XP 11.20 - 12.4.3 (which would reject it and return NULL).
        dyna::XPLMCreateWindow_t_301 windowParams = {};
        windowParams.structSize = static_cast<int>(sizeof(dyna::XPLMCreateWindow_t_301));
        windowParams.left = left;
        windowParams.top = top;
        windowParams.right = right;
        windowParams.bottom = bottom;
        windowParams.visible = 0;
        windowParams.drawWindowFunc = DrawWindowCB;
        windowParams.handleMouseClickFunc = HandleMouseClickCB;
        windowParams.handleKeyFunc = HandleKeyFuncCB;
        windowParams.handleCursorFunc = HandleCursorFuncCB;
        windowParams.handleMouseWheelFunc = HandleMouseWheelFuncCB;
        windowParams.refcon = reinterpret_cast<void*>(this);
        windowParams.decorateAsFloatingWindow = decoration;
        windowParams.layer = layer;
        windowParams.handleRightClickFunc = HandleRightClickFuncCB;
        mWindowID = dyna::XPLMCreateWindowEx(&windowParams);
    }

    mBaselineWidth    = right - left;
    mBaselineHeight   = top - bottom;
    mOriginalContentW = (std::max)(1, mBaselineWidth - mChromeWidth);
    mOriginalContentH = (std::max)(1, mBaselineHeight - mChromeHeight);
    mLogicalContentW  = mOriginalContentW;
    mLogicalContentH  = mOriginalContentH;
    mLastAppliedW     = mBaselineWidth;
    mLastAppliedH     = mBaselineHeight;

#if defined(XPLM301)
    // Initialize VR window geometry with the window's initial aspect ratio:
    int winW = right - left;
    int winH = top - bottom;
    if (mWindowID && winW > 0 && winH > 0) {
        XPLMSetWindowGeometryVR(mWindowID, winW, winH);
    }
#endif

    // Frame-aware context seatbelt:
    // - Outside a draw callback (normal startup / flight-loop / DeferAction construction),
    //   leave mImGuiContext active for 100% backward compatibility with legacy subclasses
    //   that call ImGui::GetIO() / ImGui::GetStyle() inside their constructor bodies.
    // - Inside an active draw callback (s_CurrentBuildingWindow != nullptr), warn once and
    //   restore prevCtx so the parent window does not immediately CTD on its next ImGui call.
    if (s_CurrentBuildingWindow != nullptr) {
        static bool sWarnedMidFrameCtor = false;
        if (!sWarnedMidFrameCtor) {
            sWarnedMidFrameCtor = true;
            XPLMDebugString(
                "[ImgWindow] WARNING: Constructing an ImgWindow inside buildInterface()/DrawWindowCB "
                "is unsafe; defer window creation via ImgWindow::DeferAction() or DeferSafeAction().\n");
        }
        ImGui::SetCurrentContext(prevCtx);
    }
}

ImgWindow::~ImgWindow()
{
    mMoveDragActive = false;
    SetVrFollowOnTeleport(false);
    // Unregister any pending deferred positioning-mode change so SelfDestructCallback
    // can never dereference a destroyed ImgWindow.
    for (auto it = sPendingPositioningModes.begin(); it != sPendingPositioningModes.end(); ) {
        if (it->window == this) {
            it = sPendingPositioningModes.erase(it);
        } else {
            ++it;
        }
    }

    ImGuiContext* prevContext = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(mImGuiContext);
#ifdef IMGUI_V192_REFACTOR
    ImGuiIO& io = ImGui::GetIO();
    if (io.Fonts)
    {
        if (mFontAtlas) {
            // Shared ImgFontAtlas: detach THIS context's DrawListSharedData and sever io.Fonts
            // so ImGui::DestroyContext does not destroy the shared atlas.
            ImDrawListSharedData* data = ImGui::GetDrawListSharedData();
            for (int i = 0; i < io.Fonts->DrawListSharedDatas.Size; i++)
            {
                if (io.Fonts->DrawListSharedDatas[i] == data) {
                    io.Fonts->DrawListSharedDatas.erase(io.Fonts->DrawListSharedDatas.Data + i);
                    break;
                }
            }
            if (io.Fonts->RefCount > 0) {
                io.Fonts->RefCount--;
            }
            io.Fonts = NULL;
        } else {
            // Private per-window fallback atlas (allocated by CreateContext(nullptr) when sFontAtlas
            // was null): restore to FontAtlases so ImGui::DestroyContext -> ImGui::Shutdown() cleanly
            // unregisters, unlocks, and deletes it with zero heap leaks or Locked assertions.
            bool alreadyListed = false;
            for (int i = 0; i < mImGuiContext->FontAtlases.Size; i++) {
                if (mImGuiContext->FontAtlases[i] == io.Fonts) {
                    alreadyListed = true;
                    break;
                }
            }
            if (!alreadyListed) {
                mImGuiContext->FontAtlases.push_back(io.Fonts);
            }
        }
    }
#endif /* IMGUI_V192_REFACTOR */
    if (!mFontAtlas) {
        // Destroy private per-window fallback atlas textures safely via our deferred queue.
#ifdef IMGUI_V192_REFACTOR
        if (io.Fonts) {
            for (int i = 0; i < io.Fonts->TexList.Size; ++i) {
                ImTextureData* tex = io.Fonts->TexList[i];
                if (tex && tex->TexID != ImTextureID_Invalid) {
                    ImgWindow::DeleteTexture(tex->TexID);
                    tex->SetTexID(ImTextureID_Invalid);
                    tex->SetStatus(ImTextureStatus_Destroyed);
                }
            }
        }
        mFontTexture = (ImTextureID)0;
#else
        if (mFontTexture) {
            ImgWindow::DeleteTexture(mFontTexture);
            mFontTexture = (ImTextureID)0;
        }
#endif
    }
    if (mAliveToken) {
        *mAliveToken = false;
    }
    ImGui::DestroyContext(mImGuiContext);
    if (prevContext && prevContext != mImGuiContext) {
        ImGui::SetCurrentContext(prevContext);
    }
    XPLMDestroyWindow(mWindowID);
}

namespace {
struct GlobalMonitorInfo {
    int index = 0;
    int l = 0, t = 0, r = 0, b = 0;
    bool containsOrigin = false;
    bool isMain = false;
};

static std::vector<GlobalMonitorInfo> QueryGlobalMonitors()
{
    std::vector<GlobalMonitorInfo> monitors;
#if defined(XPLM300)
    XPLMGetAllMonitorBoundsGlobal([](int inMonitorIndex, int inLeftBx, int inTopBx, int inRightBx, int inBottomBx, void* inRefcon) {
        auto* vec = static_cast<std::vector<GlobalMonitorInfo>*>(inRefcon);
        if (!vec) return;
        GlobalMonitorInfo info;
        info.index = inMonitorIndex;
        info.l = inLeftBx;
        info.t = inTopBx;
        info.r = inRightBx;
        info.b = inBottomBx;
        info.containsOrigin = (inLeftBx <= 0 && inRightBx > 0 && inBottomBx <= 0 && inTopBx > 0);
        vec->push_back(info);
    }, &monitors);

    if (!monitors.empty()) {
        size_t mainIdx = 0;
        bool foundOrigin = false;
        for (size_t i = 0; i < monitors.size(); ++i) {
            if (monitors[i].containsOrigin) {
                mainIdx = i;
                foundOrigin = true;
                break;
            }
            if (monitors[i].index < monitors[mainIdx].index) {
                mainIdx = i;
            }
        }
        (void)foundOrigin;
        monitors[mainIdx].isMain = true;
    }
#endif
    return monitors;
}

// Finds the monitor that best overlaps (winL, winT, winR, winB).
// Returns true if the window overlaps the chosen monitor (overlap > 0), or false if completely off-screen
// (in which case outMonL..B are populated with the closest monitor for ClampGeometryToScreen, and the caller
// can choose whether to snap to Main Monitor center in Sanitize).
static bool FindTargetGlobalMonitor(
    int winL, int winT, int winR, int winB,
    int& outMonL, int& outMonT, int& outMonR, int& outMonB,
    bool& outIsMainMonitor)
{
    if (!ImgWindow::GetSpanMonitorsForCentering()) {
        std::vector<GlobalMonitorInfo> monitors = QueryGlobalMonitors();
        if (!monitors.empty()) {
            const int winMinX = (std::min)(winL, winR);
            const int winMaxX = (std::max)(winL, winR);
            const int winMinY = (std::min)(winB, winT);
            const int winMaxY = (std::max)(winB, winT);
            const int cx = (winMinX + winMaxX) / 2;
            const int cy = (winMinY + winMaxY) / 2;

            size_t bestIdx = 0;
            long long bestOverlap = -1;
            long long bestDistSq = 0;
            for (size_t i = 0; i < monitors.size(); ++i) {
                const auto& m = monitors[i];
                const int ix0 = (std::max)(winMinX, m.l);
                const int iy0 = (std::max)(winMinY, m.b);
                const int ix1 = (std::min)(winMaxX, m.r);
                const int iy1 = (std::min)(winMaxY, m.t);
                const long long overlap = (ix1 > ix0 && iy1 > iy0)
                    ? static_cast<long long>(ix1 - ix0) * static_cast<long long>(iy1 - iy0)
                    : 0;
                const long long dx = (cx < m.l) ? (m.l - cx) : ((cx > m.r) ? (cx - m.r) : 0);
                const long long dy = (cy < m.b) ? (m.b - cy) : ((cy > m.t) ? (cy - m.t) : 0);
                const long long distSq = dx * dx + dy * dy;

                if (i == 0 ||
                    overlap > bestOverlap ||
                    (overlap == bestOverlap && distSq < bestDistSq) ||
                    (overlap == bestOverlap && distSq == bestDistSq && m.isMain)) {
                    bestIdx = i;
                    bestOverlap = overlap;
                    bestDistSq = distSq;
                }
            }

            const auto& chosen = monitors[bestIdx];
            outMonL = chosen.l;
            outMonT = chosen.t;
            outMonR = chosen.r;
            outMonB = chosen.b;
            outIsMainMonitor = chosen.isMain;
            return (bestOverlap > 0);
        }
    }

    int sLeft = 0, sTop = 0, sRight = 0, sBottom = 0;
    XPLMGetScreenBoundsGlobal(&sLeft, &sTop, &sRight, &sBottom);
    outMonL = sLeft;
    outMonT = sTop;
    outMonR = sRight;
    outMonB = sBottom;
    outIsMainMonitor = true;

    const int ix0 = (std::max)((std::min)(winL, winR), sLeft);
    const int iy0 = (std::max)((std::min)(winB, winT), sBottom);
    const int ix1 = (std::min)((std::max)(winL, winR), sRight);
    const int iy1 = (std::min)((std::max)(winB, winT), sTop);
    return (ix1 > ix0 && iy1 > iy0);
}
} // namespace

void
ImgWindow::GetMainMonitorBoundsGlobal(int* outLeft, int* outTop, int* outRight, int* outBottom)
{
    int l = 0, t = 0, r = 0, b = 0;
    std::vector<GlobalMonitorInfo> monitors = QueryGlobalMonitors();
    bool found = false;
    for (size_t i = 0; i < monitors.size(); ++i) {
        if (monitors[i].isMain) {
            l = monitors[i].l;
            t = monitors[i].t;
            r = monitors[i].r;
            b = monitors[i].b;
            found = true;
            break;
        }
    }
    if (!found) {
        XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    }
    if (outLeft)   *outLeft   = l;
    if (outTop)    *outTop    = t;
    if (outRight)  *outRight  = r;
    if (outBottom) *outBottom = b;
}

WindowGeometry
WindowGeometry::FromMainMonitorTopLeft(int offsetX, int offsetY, int width, int height, XPLMWindowDecoration decoration)
{
    int sLeft = 0, sTop = 0, sRight = 0, sBottom = 0;
    ImgWindow::GetMainMonitorBoundsGlobal(&sLeft, &sTop, &sRight, &sBottom);
    int effective_sTop = sTop - ImgWindow::GetTopMargin(decoration);
    int x = sLeft + offsetX;
    int y = effective_sTop - offsetY;
    return WindowGeometry(x, y, x + width, y - height);
}

WindowGeometry
WindowGeometry::Centered(int width, int height, XPLMWindowDecoration decoration)
{
    int sLeft = 0, sTop = 0, sRight = 0, sBottom = 0;
    if (ImgWindow::GetSpanMonitorsForCentering()) {
        XPLMGetScreenBoundsGlobal(&sLeft, &sTop, &sRight, &sBottom);
    } else {
        ImgWindow::GetMainMonitorBoundsGlobal(&sLeft, &sTop, &sRight, &sBottom);
    }
    int sWidth  = sRight - sLeft;
    int effective_sTop = sTop - ImgWindow::GetTopMargin(decoration);
    int sHeight = effective_sTop - sBottom;

    int l = sLeft + (sWidth - width) / 2;
    int b = sBottom + (sHeight - height) / 2;
    return WindowGeometry(l, b + height, l + width, b);
}

WindowGeometry
WindowGeometry::Sanitize(
    int l, int t, int r, int b,
    int defaultW, int defaultH,
    int minVisibleMargin,
    WindowSanitizeMode mode,
    XPLMWindowDecoration decoration)
{
    if (mode == WindowSanitizeMode::None) {
        return WindowGeometry(l, t, r, b);
    }

    XPLMDataRef vrRef = XPLMFindDataRef("sim/graphics/VR/enabled");
    if (vrRef && XPLMGetDatai(vrRef)) {
        int w = r - l;
        int h = t - b;
        if (w <= 0) w = defaultW;
        if (h <= 0) h = defaultH;
        return WindowGeometry(0, h, w, 0);
    }

    int w = r - l;
    int h = t - b;
    if (w <= 0 || h <= 0) {
        return Centered(defaultW > 0 ? defaultW : 640, defaultH > 0 ? defaultH : 480, decoration);
    }

    int sLeft = 0, sTop = 0, sRight = 0, sBottom = 0;
    bool isMainMonitor = true;
    const bool hasMonitorOverlap = FindTargetGlobalMonitor(l, t, r, b, sLeft, sTop, sRight, sBottom, isMainMonitor);
    if (!hasMonitorOverlap) {
        return Centered(w > 0 ? w : defaultW, h > 0 ? h : defaultH, decoration);
    }

    // Only the Main Monitor has X-Plane's top menu bar trigger zone
    const int effective_sTop = isMainMonitor ? (sTop - ImgWindow::GetTopMargin(decoration)) : sTop;

    int interLeft   = (std::max)(l, sLeft);
    int interRight  = (std::min)(r, sRight);
    int interBottom = (std::max)(b, sBottom);
    int interTop    = (std::min)(t, effective_sTop);

    int interW = interRight - interLeft;
    int interH = interTop - interBottom;

    if (interW <= 0 || interH <= 0) {
        return Centered(w > 0 ? w : defaultW, h > 0 ? h : defaultH, decoration);
    }

    if (mode == WindowSanitizeMode::SnapToCenter) {
        if (interW < w || interH < h) {
            return Centered(w, h, decoration);
        }
        return WindowGeometry(l, t, r, b);
    }

    if (interW >= minVisibleMargin && interH >= minVisibleMargin && t <= effective_sTop) {
        return WindowGeometry(l, t, r, b);
    }

    int newL = l, newT = t, newR = r, newB = b;
    if (newR < sLeft + minVisibleMargin) {
        newL = sLeft + minVisibleMargin - w;
        newR = sLeft + minVisibleMargin;
    }
    if (newL > sRight - minVisibleMargin) {
        newL = sRight - minVisibleMargin;
        newR = newL + w;
    }
    if (newT < sBottom + minVisibleMargin) {
        newB = sBottom + minVisibleMargin - h;
        newT = sBottom + minVisibleMargin;
    }
    if (newB > effective_sTop - minVisibleMargin) {
        newB = effective_sTop - minVisibleMargin;
        newT = newB + h;
    }
    if (newT > effective_sTop) {
        newT = effective_sTop;
        newB = newT - h;
    }

    return WindowGeometry(newL, newT, newR, newB);
}

void
ImgWindow::GetCurrentWindowGeometry (int& left, int& top, int& right, int& bottom) const
{
    if (IsPoppedOut())
        GetWindowGeometryOS(left, top, right, bottom);
    else if (IsInVR()) {
        left = bottom = 0;
        GetWindowGeometryVR(right, top);
    } else {
        GetWindowGeometry(left, top, right, bottom);
    }
}

void
ImgWindow::SetWindowResizingLimits (int minW, int minH, int maxW, int maxH)
{
    const bool preserveAnchor = mWindowID && IsInsideSim() && !mCanvasExpanded && (mDockState == WindowDockState::Floating);
    int curL = 0, curT = 0, curR = 0, curB = 0;
    if (preserveAnchor) {
        GetWindowGeometry(curL, curT, curR, curB);

        // Cap dynamic 2D in-sim min-size floors to the active monitor's usable work area
        // so high-zoom resizing limits never override ComputeScaledWindowSize() screen-fit
        // morphing or push a 2D window off-screen.
        int sL = 0, sT = 0, sR = 0, sB = 0;
        bool isMain = true;
        FindTargetGlobalMonitor(curL, curT, curR, curB, sL, sT, sR, sB, isMain);
        const int topMargin = isMain ? GetEffectiveTopMargin() : 0;
        const int availW = sR - sL;
        const int availH = (sT - topMargin) - sB;
        if (availW >= 100 && minW > availW) {
            minW = availW;
        }
        if (availH >= 100 && minH > availH) {
            minH = availH;
        }
        if (maxW < minW) maxW = minW;
        if (maxH < minH) maxH = minH;
    }

    minWidth  = minW;
    minHeight = minH;
    maxWidth  = maxW;
    maxHeight = maxH;
    if (!mWindowID) {
        return;
    }

    // XPLMSetWindowResizingLimits() immediately clamps the live window geometry in
    // X-Plane's Y-up coordinate space by growing `top = bottom + minH` (bottom-anchored),
    // which shoves TopLeft-anchored windows upward above the cursor whenever minH grows
    // (e.g. dynamic zoom-scaled min limits right before ScaleWindowGeometry()).
    // Re-apply any clamp through mWindowAnchor using the pre-call snapshot above.
    XPLMSetWindowResizingLimits(mWindowID, minW, minH, maxW, maxH);

    if (preserveAnchor && curR > curL && curT > curB) {
        const int curW = curR - curL;
        const int curH = curT - curB;
        const int effMinW = (minW > 0) ? minW : 1;
        const int effMinH = (minH > 0) ? minH : 1;
        const int effMaxW = (maxW >= effMinW) ? maxW : effMinW;
        const int effMaxH = (maxH >= effMinH) ? maxH : effMinH;
        const int clampedW = ImClamp(curW, effMinW, effMaxW);
        const int clampedH = ImClamp(curH, effMinH, effMaxH);

        int afterL = curL, afterT = curT, afterR = curR, afterB = curB;
        GetWindowGeometry(afterL, afterT, afterR, afterB);
        if (clampedW != curW || clampedH != curH ||
            afterL != curL || afterT != curT || afterR != curR || afterB != curB)
        {
            const WindowAnchor a{ImClamp(mWindowAnchor.x, 0.0f, 1.0f),
                                 ImClamp(mWindowAnchor.y, 0.0f, 1.0f)};
            const int px = curL + static_cast<int>(std::round(static_cast<float>(curW) * a.x));
            const int py = curT - static_cast<int>(std::round(static_cast<float>(curH) * a.y));
            int newL = px - static_cast<int>(std::round(static_cast<float>(clampedW) * a.x));
            int newT = py + static_cast<int>(std::round(static_cast<float>(clampedH) * a.y));
            int newR = newL + clampedW;
            int newB = newT - clampedH;
            ClampGeometryToScreen(newL, newT, newR, newB, effMinW, effMinH, effMaxW, effMaxH, GetEffectiveTopMargin());
            SetWindowGeometry(newL, newT, newR, newB);
            mLeft                  = newL;
            mTop                   = newT;
            mRight                 = newR;
            mBottom                = newB;
            mLastAppliedW          = newR - newL;
            mLastAppliedH          = newT - newB;
            mSettleFramesRemaining = 2;
        }
    }
}

void
ImgWindow::SetBaselineMinContentSize (int min_content_w, int min_content_h,
                                      int max_w, int max_h)
{
    mBaselineMinContentW = (min_content_w > 0) ? min_content_w : 0;
    mBaselineMinContentH = (min_content_h > 0) ? min_content_h : 0;
    mBaselineMaxWidth    = (max_w > 0) ? max_w : INT_MAX;
    mBaselineMaxHeight   = (max_h > 0) ? max_h : INT_MAX;
    if (HasBaselineMinContentSize()) {
        ApplyZoomScaledResizingLimits(mCurrentZoomScale);
    }
}

void
ImgWindow::ClearBaselineMinContentSize ()
{
    mBaselineMinContentW = 0;
    mBaselineMinContentH = 0;
    mBaselineMaxWidth    = INT_MAX;
    mBaselineMaxHeight   = INT_MAX;
}

void
ImgWindow::ApplyZoomScaledResizingLimits (float scale)
{
    if (!HasBaselineMinContentSize()) {
        return;
    }
    const float z = (scale > 0.001f) ? scale : 1.0f;
    const int effMinW = (mBaselineMinContentW > 0)
        ? (mChromeWidth + (std::max)(1, static_cast<int>(std::round(static_cast<float>(mBaselineMinContentW) * z))))
        : minWidth;
    const int effMinH = (mBaselineMinContentH > 0)
        ? (mChromeHeight + (std::max)(1, static_cast<int>(std::round(static_cast<float>(mBaselineMinContentH) * z))))
        : minHeight;
    const int effMaxW = (mBaselineMaxWidth  >= effMinW) ? mBaselineMaxWidth  : effMinW;
    const int effMaxH = (mBaselineMaxHeight >= effMinH) ? mBaselineMaxHeight : effMinH;
    SetWindowResizingLimits(effMinW, effMinH, effMaxW, effMaxH);
}

void
ImgWindow::ConvertSizeForScale (int cur_w, int cur_h, float from_scale, float to_scale, int& out_w, int& out_h,
                                int chrome_w, int chrome_h)
{
    if (from_scale <= 0.001f || to_scale <= 0.001f) {
        out_w = cur_w;
        out_h = cur_h;
        return;
    }
    float ratio = to_scale / from_scale;
    int scalable_w = (std::max)(0, cur_w - chrome_w);
    int scalable_h = (std::max)(0, cur_h - chrome_h);
    out_w = chrome_w + (int)std::round((float)scalable_w * ratio);
    out_h = chrome_h + (int)std::round((float)scalable_h * ratio);
}

bool
ImgWindow::IsSimulatorFullScreen()
{
#if defined(XPLM300)
    int fullScreenMonitors = 0;
    XPLMGetAllMonitorBoundsGlobal([](int /*inMonitorIndex*/, int /*inLeftBx*/, int /*inTopBx*/, int /*inRightBx*/, int /*inBottomBx*/, void* inRefcon) {
        if (inRefcon) (*static_cast<int*>(inRefcon))++;
    }, &fullScreenMonitors);
    return fullScreenMonitors > 0;
#else
    return true;
#endif
}

void
ImgWindow::ClampGeometryToScreen(
    int& in_out_l, int& in_out_t, int& in_out_r, int& in_out_b,
    int min_w, int min_h, int max_w, int max_h,
    int top_margin)
{
    int sLeft = 0, sTop = 0, sRight = 0, sBottom = 0;
    bool isMainMonitor = true;
    FindTargetGlobalMonitor(in_out_l, in_out_t, in_out_r, in_out_b, sLeft, sTop, sRight, sBottom, isMainMonitor);

    const int topMargin = isMainMonitor
        ? ((top_margin >= 0) ? top_margin : GetTopMargin(xplm_WindowDecorationRoundRectangle))
        : 0;
    const int effective_sTop = sTop - topMargin;

    int req_w = std::abs(in_out_r - in_out_l);
    int req_h = std::abs(in_out_t - in_out_b);

    int avail_w = sRight - sLeft;
    int avail_h = effective_sTop - sBottom;

    if (avail_w > 0 && req_w > avail_w) req_w = avail_w;
    if (avail_h > 0 && req_h > avail_h) req_h = avail_h;

    if (min_w > 0 && req_w < min_w) req_w = (std::min)(min_w, avail_w);
    if (max_w > 0 && req_w > max_w) req_w = max_w;
    if (min_h > 0 && req_h < min_h) req_h = (std::min)(min_h, avail_h);
    if (max_h > 0 && req_h > max_h) req_h = max_h;

    int new_l = in_out_l;
    int new_t = in_out_t;

    // 1. Clamp top bound below system menu bar
    if (new_t > effective_sTop) {
        new_t = effective_sTop;
    }
    int new_b = new_t - req_h;

    // 2. If bottom overflows below screen, push window up
    if (new_b < sBottom) {
        int overflow = sBottom - new_b;
        new_t = (std::min)(new_t + overflow, effective_sTop);
        new_b = new_t - req_h;
        if (new_b < sBottom) {
            new_b = sBottom;
            req_h = new_t - new_b;
        }
    }

    // 3. Clamp left bound
    if (new_l < sLeft) {
        new_l = sLeft;
    }
    int new_r = new_l + req_w;

    // 4. If right overflows past screen right, push window left
    if (new_r > sRight) {
        int overflow = new_r - sRight;
        new_l = (std::max)(new_l - overflow, sLeft);
        new_r = new_l + req_w;
        if (new_r > sRight) {
            new_r = sRight;
            req_w = new_r - new_l;
        }
    }

    in_out_l = new_l;
    in_out_t = new_t;
    in_out_r = new_r;
    in_out_b = new_b;
}

namespace {
struct OSMonitorRect {
    int l = 0, t = 0, r = 0, b = 0;
    int minX() const { return (std::min)(l, r); }
    int maxX() const { return (std::max)(l, r); }
    int minY() const { return (std::min)(t, b); }
    int maxY() const { return (std::max)(t, b); }
};

struct FindBestOSMonitorCtx {
    int winMinX, winMinY, winMaxX, winMaxY;
    long long bestOverlap = -1;
    long long bestDistSq = 0;
    long long bestArea = -1;
    OSMonitorRect bestMon{};
    bool found = false;
};

static bool FindBestOSMonitorForRect(int ol, int ot, int or_, int ob, OSMonitorRect& outMon)
{
#if defined(XPLM300)
    FindBestOSMonitorCtx ctx{
        (std::min)(ol, or_), (std::min)(ot, ob),
        (std::max)(ol, or_), (std::max)(ot, ob)
    };
    XPLMGetAllMonitorBoundsOS([](int /*idx*/, int inL, int inT, int inR, int inB, void* refcon) {
        auto* c = static_cast<FindBestOSMonitorCtx*>(refcon);
        OSMonitorRect mon{inL, inT, inR, inB};
        const int ix0 = (std::max)(c->winMinX, mon.minX());
        const int iy0 = (std::max)(c->winMinY, mon.minY());
        const int ix1 = (std::min)(c->winMaxX, mon.maxX());
        const int iy1 = (std::min)(c->winMaxY, mon.maxY());
        const long long overlap = (ix1 > ix0 && iy1 > iy0)
            ? static_cast<long long>(ix1 - ix0) * static_cast<long long>(iy1 - iy0)
            : 0;
        const int cx = (c->winMinX + c->winMaxX) / 2;
        const int cy = (c->winMinY + c->winMaxY) / 2;
        const long long dx = (cx < mon.minX()) ? (mon.minX() - cx) : ((cx > mon.maxX()) ? (cx - mon.maxX()) : 0);
        const long long dy = (cy < mon.minY()) ? (mon.minY() - cy) : ((cy > mon.maxY()) ? (cy - mon.maxY()) : 0);
        const long long distSq = dx * dx + dy * dy;
        const long long area = static_cast<long long>(mon.maxX() - mon.minX())
                             * static_cast<long long>(mon.maxY() - mon.minY());
        if (!c->found ||
            overlap > c->bestOverlap ||
            (overlap == c->bestOverlap && distSq < c->bestDistSq) ||
            (overlap == c->bestOverlap && distSq == c->bestDistSq && area > c->bestArea)) {
            c->found = true;
            c->bestOverlap = overlap;
            c->bestDistSq = distSq;
            c->bestArea = area;
            c->bestMon = mon;
        }
    }, &ctx);
    if (ctx.found) {
        outMon = ctx.bestMon;
        return true;
    }
#else
    (void)ol; (void)ot; (void)or_; (void)ob; (void)outMon;
#endif
    return false;
}

static WindowAnchor ClampAnchorNormalized(WindowAnchor a)
{
    a.x = ImClamp(a.x, 0.0f, 1.0f);
    a.y = ImClamp(a.y, 0.0f, 1.0f);
    return a;
}
} // namespace

ImgWindow::WindowMode
ImgWindow::GetWindowModeInternal() const
{
    if (!mWindowID) return WindowMode::InSim;
    if (IsInVR()) return WindowMode::VR;
    if (IsPoppedOut()) return WindowMode::PoppedOut;
    return WindowMode::InSim;
}

void
ImgWindow::SetWindowAnchor (WindowAnchor anchor)
{
    const WindowAnchor clamped = ClampAnchorNormalized(anchor);
    if (clamped != mWindowAnchor) {
        mWindowAnchor = clamped;
        MarkUserStateDirty();
    }
}

void
ImgWindow::SetBaselineWindowSize (int width, int height)
{
    mBaselineWidth  = width;
    mBaselineHeight = height;
    if (width > 0 && height > 0) {
        mOriginalContentW = (std::max)(1, width  - mChromeWidth);
        mOriginalContentH = (std::max)(1, height - mChromeHeight);
        mLogicalContentW  = mOriginalContentW;
        mLogicalContentH  = mOriginalContentH;
        // If chrome has already been configured, lock immediately; otherwise allow the
        // first non-zero SetUnscaledChrome() (e.g. Frame-1 WindowChrome) to subtract
        // initial chrome cleanly without forcing strict ctor call order.
        const bool hasChrome = (mChromeWidth > 0 || mChromeHeight > 0);
        mHasLockedOriginalBaseline = hasChrome;
        mHasLockedLogicalSize      = hasChrome;
    }
    ClearFitUndo();
}

void
ImgWindow::SetBaselineContentSize (int content_width, int content_height)
{
    mOriginalContentW = (std::max)(1, content_width);
    mOriginalContentH = (std::max)(1, content_height);
    mLogicalContentW  = mOriginalContentW;
    mLogicalContentH  = mOriginalContentH;
    mBaselineWidth    = mOriginalContentW + mChromeWidth;
    mBaselineHeight   = mOriginalContentH + mChromeHeight;
    mHasLockedOriginalBaseline = true;
    mHasLockedLogicalSize      = true;
    ClearFitUndo();
}

void
ImgWindow::SetCurrentZoomScale (float scale)
{
    if (scale > 0.001f) {
        mCurrentZoomScale = scale;
    }
}

bool
ImgWindow::ShouldDebounceZoomResize (WindowAnchor controlsCorner) const
{
    if (IsInVR()) {
        return true;
    }
    return mWindowAnchor != ClampAnchorNormalized(controlsCorner);
}

void
ImgWindow::SetUnscaledChrome (int fixed_width, int fixed_height)
{
    mChromeWidth  = (fixed_width > 0) ? fixed_width : 0;
    mChromeHeight = (fixed_height > 0) ? fixed_height : 0;
    // Before the original content baseline locks (e.g. constructor setup OR Frame-1
    // WindowChrome after constructor prefs.Bind()), subtract initial chrome from
    // construction dimensions to derive the authoritative 1.0x [Fit] target.
    // Once locked, dynamic chrome changes (e.g. collapsing/expanding Row 2) NEVER
    // mutate mOriginalContentW/H or mLogicalContentW/H.
    if (!mHasLockedOriginalBaseline && mBaselineWidth > 0 && mBaselineHeight > 0) {
        mOriginalContentW = (std::max)(1, mBaselineWidth  - mChromeWidth);
        mOriginalContentH = (std::max)(1, mBaselineHeight - mChromeHeight);
        if (!mHasLockedLogicalSize) {
            mLogicalContentW = mOriginalContentW;
            mLogicalContentH = mOriginalContentH;
        }
        if (mChromeWidth > 0 || mChromeHeight > 0) {
            mHasLockedOriginalBaseline = true;
            mHasLockedLogicalSize      = true;
        }
    }
    if (HasBaselineMinContentSize()) {
        ApplyZoomScaledResizingLimits(mCurrentZoomScale);
    }
}

void
ImgWindow::SyncLastAppliedGeometry (int settleFrames)
{
    if (!mWindowID) return;
    if (settleFrames > mSettleFramesRemaining) {
        mSettleFramesRemaining = settleFrames;
    }
    if (IsInVR()) {
        int w = 0, h = 0;
        GetWindowGeometryVR(w, h);
        if (w > 0 && h > 0) {
            mLastAppliedW = w;
            mLastAppliedH = h;
        }
        return;
    }
    int l = 0, t = 0, r = 0, b = 0;
    GetWindowGeometry(l, t, r, b);
    const int bx_w = r - l;
    const int bx_h = t - b;
    if (bx_w > 0 && bx_h > 0) {
        mLastAppliedW = bx_w;
        mLastAppliedH = bx_h;
    }
    if (IsPoppedOut()) {
        int ol = 0, ot = 0, or_ = 0, ob = 0;
        GetWindowGeometryOS(ol, ot, or_, ob);
        const int os_w = std::abs(or_ - ol);
        const int os_h = std::abs(ot - ob);
        if (os_w > 0 && os_h > 0) {
            mLastAppliedOsW = os_w;
            mLastAppliedOsH = os_h;
            if (bx_w > 0 && bx_h > 0) {
                mLastOsScaleX = static_cast<double>(os_w) / static_cast<double>(bx_w);
                mLastOsScaleY = static_cast<double>(os_h) / static_cast<double>(bx_h);
            }
        }
    }
}

bool
ImgWindow::GetMonitorBoundsForWindow (int& outL, int& outT, int& outR, int& outB) const
{
    if (!mWindowID || IsInVR()) {
        return false;
    }
    if (IsPoppedOut()) {
        int ol = 0, ot = 0, or_ = 0, ob = 0;
        GetWindowGeometryOS(ol, ot, or_, ob);
        OSMonitorRect mon{};
        if (!FindBestOSMonitorForRect(ol, ot, or_, ob, mon)) {
            return false;
        }
        outL = mon.l;
        outT = mon.t;
        outR = mon.r;
        outB = mon.b;
        return true;
    }
    int l = 0, t = 0, r = 0, b = 0;
    GetWindowGeometry(l, t, r, b);
    bool isMain = true;
    FindTargetGlobalMonitor(l, t, r, b, outL, outT, outR, outB, isMain);
    return (outR > outL && outT > outB);
}

bool
ImgWindow::GetAnchorMonitorFraction (WindowAnchor anchor, float& outFracX, float& outFracY) const
{
    if (!mWindowID || IsInVR()) {
        return false;
    }
    const WindowAnchor a = ClampAnchorNormalized(anchor);

    if (IsPoppedOut()) {
        int ol = 0, ot = 0, or_ = 0, ob = 0;
        GetWindowGeometryOS(ol, ot, or_, ob);
        OSMonitorRect mon{};
        if (!FindBestOSMonitorForRect(ol, ot, or_, ob, mon)) {
            return false;
        }
        const int monMinX = mon.minX();
        const int monMaxX = mon.maxX();
        const int monMinY = mon.minY();
        const int monMaxY = mon.maxY();
        const float monW = static_cast<float>(monMaxX - monMinX);
        const float monH = static_cast<float>(monMaxY - monMinY);
        if (monW <= 0.0f || monH <= 0.0f) return false;

        const bool y_down = (ob > ot);
        const float winMinX = static_cast<float>((std::min)(ol, or_));
        const float osW = static_cast<float>(std::abs(or_ - ol));
        const float osH = static_cast<float>(std::abs(ot - ob));
        const float px = winMinX + osW * a.x;
        outFracX = ImClamp((px - static_cast<float>(monMinX)) / monW, 0.0f, 1.0f);
        if (y_down) {
            const float py = static_cast<float>(ot) + osH * a.y;
            outFracY = ImClamp((py - static_cast<float>(monMinY)) / monH, 0.0f, 1.0f);
        } else {
            const float py = static_cast<float>(ot) - osH * a.y;
            outFracY = ImClamp((static_cast<float>(monMaxY) - py) / monH, 0.0f, 1.0f);
        }
        return true;
    }

    int l = 0, t = 0, r = 0, b = 0;
    GetWindowGeometry(l, t, r, b);
    int monL = 0, monT = 0, monR = 0, monB = 0;
    bool isMain = true;
    FindTargetGlobalMonitor(l, t, r, b, monL, monT, monR, monB, isMain);
    const float monW = static_cast<float>(monR - monL);
    const float monH = static_cast<float>(monT - monB);
    if (monW <= 0.0f || monH <= 0.0f) return false;

    const float px = static_cast<float>(l) + static_cast<float>(r - l) * a.x;
    const float py = static_cast<float>(t) - static_cast<float>(t - b) * a.y;
    outFracX = ImClamp((px - static_cast<float>(monL)) / monW, 0.0f, 1.0f);
    outFracY = ImClamp((static_cast<float>(monT) - py) / monH, 0.0f, 1.0f);
    return true;
}

bool
ImgWindow::ApplyBoxelSizeToPoppedOutOS (int target_boxel_w, int target_boxel_h,
                                        const WindowAnchor* anchorOverride)
{
    if (!mWindowID || !IsPoppedOut())
        return false;

    int bl = 0, bt = 0, br = 0, bb = 0;
    GetWindowGeometry(bl, bt, br, bb);
    const int bx_w = br - bl;
    const int bx_h = bt - bb;

    int ol = 0, ot = 0, or_ = 0, ob = 0;
    GetWindowGeometryOS(ol, ot, or_, ob);
    const int os_w = std::abs(or_ - ol);
    const int os_h = std::abs(ot - ob);
    if (bx_w <= 0 || bx_h <= 0 || os_w <= 0 || os_h <= 0)
        return false;

    const double px_per_bx_x = static_cast<double>(os_w) / static_cast<double>(bx_w);
    const double px_per_bx_y = static_cast<double>(os_h) / static_cast<double>(bx_h);

    const int clamped_bx_w = ImClamp(target_boxel_w, minWidth, maxWidth);
    const int clamped_bx_h = ImClamp(target_boxel_h, minHeight, maxHeight);

    int new_os_w = (std::max)(1, static_cast<int>(std::round(static_cast<double>(clamped_bx_w) * px_per_bx_x)));
    int new_os_h = (std::max)(1, static_cast<int>(std::round(static_cast<double>(clamped_bx_h) * px_per_bx_y)));

    // Windows / Linux OS coordinates are +Y DOWN (ob > ot); macOS Cocoa is +Y UP (ot > ob).
    const bool y_down = (ob > ot);
    const WindowAnchor a = ClampAnchorNormalized(anchorOverride ? *anchorOverride : mWindowAnchor);

    const int winMinX = (std::min)(ol, or_);
    const int px = winMinX + static_cast<int>(std::round(static_cast<double>(os_w) * static_cast<double>(a.x)));
    int new_l = px - static_cast<int>(std::round(static_cast<double>(new_os_w) * static_cast<double>(a.x)));
    int new_t = ot;
    if (y_down) {
        const int py = ot + static_cast<int>(std::round(static_cast<double>(os_h) * static_cast<double>(a.y)));
        new_t = py - static_cast<int>(std::round(static_cast<double>(new_os_h) * static_cast<double>(a.y)));
    } else {
        const int py = ot - static_cast<int>(std::round(static_cast<double>(os_h) * static_cast<double>(a.y)));
        new_t = py + static_cast<int>(std::round(static_cast<double>(new_os_h) * static_cast<double>(a.y)));
    }

    OSMonitorRect bestMon{};
    if (FindBestOSMonitorForRect(ol, ot, or_, ob, bestMon)) {
        const int monMinX = bestMon.minX();
        const int monMaxX = bestMon.maxX();
        const int monMinY = bestMon.minY();
        const int monMaxY = bestMon.maxY();
        const int avail_w = monMaxX - monMinX;
        const int avail_h = monMaxY - monMinY;
        if (avail_w > 0 && new_os_w > avail_w) new_os_w = avail_w;
        if (avail_h > 0 && new_os_h > avail_h) new_os_h = avail_h;

        if (new_l < monMinX) new_l = monMinX;
        if (new_l + new_os_w > monMaxX) new_l = (std::max)(monMinX, monMaxX - new_os_w);

        if (y_down) {
            if (new_t < monMinY) new_t = monMinY;
            if (new_t + new_os_h > monMaxY) new_t = (std::max)(monMinY, monMaxY - new_os_h);
        } else {
            if (new_t > monMaxY) new_t = monMaxY;
            if (new_t - new_os_h < monMinY) new_t = (std::min)(monMaxY, monMinY + new_os_h);
        }
    }

    const int new_r = new_l + new_os_w;
    const int new_b = y_down ? (new_t + new_os_h) : (new_t - new_os_h);
    SetWindowGeometryOS(new_l, new_t, new_r, new_b);

    mLastAppliedW          = (px_per_bx_x > 0.0) ? static_cast<int>(std::round(static_cast<double>(new_os_w) / px_per_bx_x)) : clamped_bx_w;
    mLastAppliedH          = (px_per_bx_y > 0.0) ? static_cast<int>(std::round(static_cast<double>(new_os_h) / px_per_bx_y)) : clamped_bx_h;
    mLastAppliedOsW        = new_os_w;
    mLastAppliedOsH        = new_os_h;
    mLastOsScaleX          = px_per_bx_x;
    mLastOsScaleY          = px_per_bx_y;
    mSettleFramesRemaining = 2;
    return true;
}

bool
ImgWindow::ResizeAnchored (int new_w, int new_h,
                           bool avoidMenuBarConflict,
                           const WindowAnchor* anchorOverride)
{
    if (!mWindowID || new_w <= 0 || new_h <= 0)
        return false;

    if (IsInVR()) {
        const int clamped_w = ImClamp(new_w, minWidth, maxWidth);
        const int clamped_h = ImClamp(new_h, minHeight, maxHeight);
        SetWindowGeometryVR(clamped_w, clamped_h);
        mLastAppliedW          = clamped_w;
        mLastAppliedH          = clamped_h;
        mSettleFramesRemaining = 2;
        return true;
    }

    if (IsPoppedOut()) {
        return ApplyBoxelSizeToPoppedOutOS(new_w, new_h, anchorOverride);
    }

    int l = 0, t = 0, r = 0, b = 0;
    GetWindowGeometry(l, t, r, b);
    const int cur_w = r - l;
    const int cur_h = t - b;
    if (cur_w <= 0 || cur_h <= 0)
        return false;

    int effMinW = minWidth;
    int effMinH = minHeight;
    int effMaxW = maxWidth;
    int effMaxH = maxHeight;
    {
        int sL = 0, sT = 0, sR = 0, sB = 0;
        bool isMain = true;
        FindTargetGlobalMonitor(l, t, r, b, sL, sT, sR, sB, isMain);
        const int monTopMargin = isMain ? (avoidMenuBarConflict ? GetEffectiveTopMargin() : 0) : 0;
        const int availW = sR - sL;
        const int availH = (sT - monTopMargin) - sB;
        if (availW >= 100 && effMinW > availW) effMinW = availW;
        if (availH >= 100 && effMinH > availH) effMinH = availH;
        if (effMaxW < effMinW) effMaxW = effMinW;
        if (effMaxH < effMinH) effMaxH = effMinH;
    }

    const int clamped_w = ImClamp(new_w, effMinW, effMaxW);
    const int clamped_h = ImClamp(new_h, effMinH, effMaxH);
    const WindowAnchor a = ClampAnchorNormalized(anchorOverride ? *anchorOverride : mWindowAnchor);

    // In-Sim 2D boxels: +X right, +Y UP (t > b)
    const int px = l + static_cast<int>(std::round(static_cast<float>(cur_w) * a.x));
    const int py = t - static_cast<int>(std::round(static_cast<float>(cur_h) * a.y));
    int new_l = px - static_cast<int>(std::round(static_cast<float>(clamped_w) * a.x));
    int new_t = py + static_cast<int>(std::round(static_cast<float>(clamped_h) * a.y));
    int new_r = new_l + clamped_w;
    int new_b = new_t - clamped_h;

    const int top_margin = avoidMenuBarConflict ? GetEffectiveTopMargin() : 0;
    ClampGeometryToScreen(new_l, new_t, new_r, new_b, effMinW, effMinH, effMaxW, effMaxH, top_margin);

    SetWindowGeometry(new_l, new_t, new_r, new_b);
    mLeft                  = new_l;
    mTop                   = new_t;
    mRight                 = new_r;
    mBottom                = new_b;
    mLastAppliedW          = new_r - new_l;
    mLastAppliedH          = new_t - new_b;
    mSettleFramesRemaining = 2;
    return true;
}

bool
ImgWindow::ComputeScaledWindowSize (int logicalW, int logicalH, float targetScale,
                                    bool avoidMenuBarConflict, int& outW, int& outH) const
{
    if (logicalW <= 0 || logicalH <= 0 || targetScale <= 0.001f || !mWindowID)
        return false;

    // Determine upper-bound total window ceiling (in boxels) for the active mode/monitor.
    int ceilW = maxWidth;
    int ceilH = maxHeight;

    if (IsPoppedOut()) {
        int bl = 0, bt = 0, br = 0, bb = 0;
        GetWindowGeometry(bl, bt, br, bb);
        const int bx_w = br - bl;
        const int bx_h = bt - bb;
        int ol = 0, ot = 0, or_ = 0, ob = 0;
        GetWindowGeometryOS(ol, ot, or_, ob);
        const int os_w = std::abs(or_ - ol);
        const int os_h = std::abs(ot - ob);
        OSMonitorRect bestMon{};
        if (bx_w > 0 && bx_h > 0 && os_w > 0 && os_h > 0 &&
            FindBestOSMonitorForRect(ol, ot, or_, ob, bestMon)) {
            const double px_per_bx_x = static_cast<double>(os_w) / static_cast<double>(bx_w);
            const double px_per_bx_y = static_cast<double>(os_h) / static_cast<double>(bx_h);
            const int monBxW = static_cast<int>(std::floor(static_cast<double>(bestMon.maxX() - bestMon.minX()) / px_per_bx_x));
            const int monBxH = static_cast<int>(std::floor(static_cast<double>(bestMon.maxY() - bestMon.minY()) / px_per_bx_y));
            if (monBxW > 0) ceilW = (std::min)(ceilW, monBxW);
            if (monBxH > 0) ceilH = (std::min)(ceilH, monBxH);
        }
    } else if (!IsInVR()) {
        int l = 0, t = 0, r = 0, b = 0;
        GetWindowGeometry(l, t, r, b);
        int sL = 0, sT = 0, sR = 0, sB = 0;
        bool isMain = true;
        FindTargetGlobalMonitor(l, t, r, b, sL, sT, sR, sB, isMain);
        const int topMargin = isMain
            ? (avoidMenuBarConflict ? GetEffectiveTopMargin() : 0)
            : 0;
        const int availW = sR - sL;
        const int availH = (sT - topMargin) - sB;
        if (availW > 0) ceilW = (std::min)(ceilW, availW);
        if (availH > 0) ceilH = (std::min)(ceilH, availH);
    }

    // Resizable windows clamp each axis independently against its own monitor/max ceiling so
    // hitting vertical height on tall scrollable windows (DocViewer, Console, Macros Browser)
    // still lets width expand cleanly up to ceilW (and vice versa). Because mLogicalContentW/H
    // stay untouched, zooming back down restores the exact aspect ratio with zero drift.
    // Non-resizable / fixed-size windows retain content-budget uniform proportional clamping
    // so hitting one monitor edge preserves their exact W:H aspect ratio.
    const bool isFixedSize = (maxWidth < INT_MAX && minWidth == maxWidth) &&
                             (maxHeight < INT_MAX && minHeight == maxHeight);
    if (IsResizableDecoration() && !isFixedSize) {
        int desiredW = mChromeWidth  + (std::max)(1, static_cast<int>(std::round(static_cast<float>(logicalW) * targetScale)));
        int desiredH = mChromeHeight + (std::max)(1, static_cast<int>(std::round(static_cast<float>(logicalH) * targetScale)));
        if (ceilW < INT_MAX && desiredW > ceilW) desiredW = ceilW;
        if (ceilH < INT_MAX && desiredH > ceilH) desiredH = ceilH;
        outW = (std::max)(1, desiredW);
        outH = (std::max)(1, desiredH);
        return true;
    }

    // Content-budget upper-bound uniform proportional clamping (non-resizable / fixed-size):
    // Subtract fixed 1.0x chrome from upper ceiling FIRST, then cap eff_scale uniformly
    // across both axes so hitting a monitor edge or maxWidth/maxHeight preserves exact W:H.
    // Lower bounds (minWidth/minHeight) are NOT coupled across axes (handled per-axis in ResizeAnchored).
    float eff_scale = targetScale;
    if (ceilW < INT_MAX) {
        const int maxContentW = (std::max)(1, ceilW - mChromeWidth);
        const float maxScaleX = static_cast<float>(maxContentW) / static_cast<float>(logicalW);
        if (maxScaleX < eff_scale) eff_scale = maxScaleX;
    }
    if (ceilH < INT_MAX) {
        const int maxContentH = (std::max)(1, ceilH - mChromeHeight);
        const float maxScaleY = static_cast<float>(maxContentH) / static_cast<float>(logicalH);
        if (maxScaleY < eff_scale) eff_scale = maxScaleY;
    }
    if (eff_scale < 0.001f) eff_scale = 0.001f;

    outW = mChromeWidth  + (std::max)(1, static_cast<int>(std::round(static_cast<float>(logicalW) * eff_scale)));
    outH = mChromeHeight + (std::max)(1, static_cast<int>(std::round(static_cast<float>(logicalH) * eff_scale)));
    return true;
}

bool
ImgWindow::ScaleWindowGeometry (float from_scale, float to_scale,
                                bool avoidMenuBarConflict,
                                const WindowAnchor* anchorOverride)
{
    if (from_scale <= 0.001f || to_scale <= 0.001f || !mWindowID)
        return false;

    // Lazy initialization for legacy callers that never called SetBaselineWindowSize/ContentSize:
    if (mLogicalContentW <= 0 || mLogicalContentH <= 0) {
        int cur_w = 0, cur_h = 0;
        if (IsInVR()) {
            GetWindowGeometryVR(cur_w, cur_h);
        } else {
            int l = 0, t = 0, r = 0, b = 0;
            GetWindowGeometry(l, t, r, b);
            cur_w = r - l;
            cur_h = t - b;
        }
        if (cur_w <= 0 || cur_h <= 0) return false;
        mLogicalContentW = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, cur_w - mChromeWidth)) / from_scale)));
        mLogicalContentH = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, cur_h - mChromeHeight)) / from_scale)));
        if (mOriginalContentW <= 0 || mOriginalContentH <= 0) {
            mOriginalContentW = mLogicalContentW;
            mOriginalContentH = mLogicalContentH;
        }
    }
    mHasLockedOriginalBaseline = true;
    mHasLockedLogicalSize      = true;

    const float ratio = to_scale / from_scale;
    if (std::abs(ratio - 1.0f) < 0.0001f) {
        mCurrentZoomScale = to_scale;
        if (HasBaselineMinContentSize()) {
            ApplyZoomScaledResizingLimits(to_scale);
        }
        return true;
    }

    mCurrentZoomScale = to_scale;
    ClearFitUndo();

    if (HasBaselineMinContentSize()) {
        ApplyZoomScaledResizingLimits(to_scale);
    }

    int target_w = 0, target_h = 0;
    if (!ComputeScaledWindowSize(mLogicalContentW, mLogicalContentH, to_scale, avoidMenuBarConflict, target_w, target_h))
        return false;

    return ResizeAnchored(target_w, target_h, avoidMenuBarConflict, anchorOverride);
}

bool
ImgWindow::ResizeToScale (float target_scale, float baseline_scale,
                          bool avoidMenuBarConflict,
                          const WindowAnchor* anchorOverride)
{
    if (target_scale <= 0.001f || baseline_scale <= 0.001f || !mWindowID)
        return false;

    const float effective_scale = target_scale / baseline_scale;
    if (mLogicalContentW > 0 && mLogicalContentH > 0) {
        mHasLockedOriginalBaseline = true;
        mHasLockedLogicalSize      = true;
        mCurrentZoomScale = effective_scale;
        ClearFitUndo();

        if (HasBaselineMinContentSize()) {
            ApplyZoomScaledResizingLimits(effective_scale);
        }

        int target_w = 0, target_h = 0;
        if (!ComputeScaledWindowSize(mLogicalContentW, mLogicalContentH, effective_scale, avoidMenuBarConflict, target_w, target_h))
            return false;

        return ResizeAnchored(target_w, target_h, avoidMenuBarConflict, anchorOverride);
    }

    return ScaleWindowGeometry(baseline_scale, target_scale, avoidMenuBarConflict, anchorOverride);
}

bool
ImgWindow::CanFitToBaseline () const
{
    if (mHasFitUndo) {
        return true;
    }
    if (mOriginalContentW <= 0 || mOriginalContentH <= 0) {
        return false;
    }
    return (std::abs(mLogicalContentW - mOriginalContentW) > 2) ||
           (std::abs(mLogicalContentH - mOriginalContentH) > 2);
}

bool
ImgWindow::FitToBaselineOrUndo (bool avoidMenuBarConflict,
                                const WindowAnchor* anchorOverride)
{
    if (!mWindowID || mOriginalContentW <= 0 || mOriginalContentH <= 0)
        return false;

    const WindowMode curMode = GetWindowModeInternal();

    if (mHasFitUndo) {
        // Guard: never replay an in-sim boxel rect into SetWindowGeometryOS or vice versa.
        if (mFitUndoMode != curMode) {
            mHasFitUndo = false;
            return false;
        }
        mLogicalContentW = mFitUndoLogicalW;
        mLogicalContentH = mFitUndoLogicalH;
        mHasFitUndo      = false;

        if (curMode == WindowMode::VR) {
            SetWindowGeometryVR(mFitUndoR, mFitUndoT);
            mLastAppliedW          = mFitUndoR;
            mLastAppliedH          = mFitUndoT;
            mSettleFramesRemaining = 2;
        } else if (curMode == WindowMode::PoppedOut) {
            SetWindowGeometryOS(mFitUndoL, mFitUndoT, mFitUndoR, mFitUndoB);
            SyncLastAppliedGeometry(2);
        } else {
            int l = mFitUndoL, t = mFitUndoT, r = mFitUndoR, b = mFitUndoB;
            const int top_margin = avoidMenuBarConflict ? GetEffectiveTopMargin() : 0;
            ClampGeometryToScreen(l, t, r, b, minWidth, minHeight, maxWidth, maxHeight, top_margin);
            SetWindowGeometry(l, t, r, b);
            mLeft                  = l;
            mTop                   = t;
            mRight                 = r;
            mBottom                = b;
            mLastAppliedW          = r - l;
            mLastAppliedH          = t - b;
            mSettleFramesRemaining = 2;
        }
        return true;
    }

    // Save 1-slot pre-Fit snapshot before snapping mLogicalContentW/H to mOriginalContentW/H.
    mFitUndoMode     = curMode;
    mFitUndoLogicalW = mLogicalContentW;
    mFitUndoLogicalH = mLogicalContentH;
    if (curMode == WindowMode::VR) {
        int vrW = 0, vrH = 0;
        GetWindowGeometryVR(vrW, vrH);
        mFitUndoL = 0;
        mFitUndoB = 0;
        mFitUndoR = vrW;
        mFitUndoT = vrH;
    } else if (curMode == WindowMode::PoppedOut) {
        GetWindowGeometryOS(mFitUndoL, mFitUndoT, mFitUndoR, mFitUndoB);
    } else {
        GetWindowGeometry(mFitUndoL, mFitUndoT, mFitUndoR, mFitUndoB);
    }

    mHasLockedOriginalBaseline = true;
    mHasLockedLogicalSize      = true;
    mLogicalContentW = mOriginalContentW;
    mLogicalContentH = mOriginalContentH;

    int target_w = 0, target_h = 0;
    if (!ComputeScaledWindowSize(mLogicalContentW, mLogicalContentH, mCurrentZoomScale, avoidMenuBarConflict, target_w, target_h)) {
        return false;
    }
    const bool ok = ResizeAnchored(target_w, target_h, avoidMenuBarConflict, anchorOverride);
    mHasFitUndo = ok;
    return ok;
}

void
ImgWindow::FinishActiveMoveDrag (bool committed)
{
    if (!mMoveDragActive) {
        ResetDockDragDwell();
        mHasDragStartGeom = false;
        return;
    }
    const bool commitDock = committed && mDockDragPreviewActive && mDockDragPreviewTarget.valid &&
                            mDockConfig.dockable && IsInsideSim() &&
                            mDockState == WindowDockState::Floating;
    const DockTarget dockTarget = mDockDragPreviewTarget;
    const bool hasStartGeom = mHasDragStartGeom;
    const WindowGeometry startGeom = mDragStartGeom;

    mMoveDragActive = false;
    ResetDockDragDwell();
    mHasDragStartGeom = false;

    onMoveEnd(committed);

    if (commitDock) {
        if (hasStartGeom && startGeom.Width() > 0 && startGeom.Height() > 0) {
            mPreDockGeom    = startGeom;
            mHasPreDockGeom = true;
        }
        DockToEdge(dockTarget.edge, dockTarget.edgeFraction, dockTarget.monitorIndex);
    } else if (committed) {
        MarkUserStateDirty();
    }
}

void
ImgWindow::TrackGeometryAndModeTransitions ()
{
    if (!mWindowID) return;

    const WindowMode curMode = GetWindowModeInternal();
    if (mCanvasExpanded) {
        if (curMode != WindowMode::InSim) {
            // Leaving in-sim 2D mode while transiently expanded: restore state cleanly first.
            CollapseTransientCanvas();
        } else {
            // Never let transient canvas expansion mutate locked content baselines or [Fit].
            return;
        }
    }
    if (!mHasLastObservedMode) {
        // Defer locking mHasLockedOriginalBaseline until Frame 2+ so Frame 1's buildInterface()
        // (e.g. ImgWindowChrome::ApplyActions() -> SetUnscaledChrome()) can still subtract
        // initial unscaled chrome from construction dimensions before the baseline freezes.
        mHasLastObservedMode = true;
        mLastObservedMode    = curMode;
        SyncLastAppliedGeometry(0);
        return;
    }

    mHasLockedOriginalBaseline = true;
    mHasLockedLogicalSize      = true;

    if (curMode != mLastObservedMode) {
        const WindowMode prevMode = mLastObservedMode;
        mLastObservedMode = curMode;
        ClearFitUndo();
        FinishActiveMoveDrag(false);

        if (curMode != WindowMode::InSim && mDockState != WindowDockState::Floating) {
            ExitDockForNonInSimMode();
        } else if (prevMode != WindowMode::InSim && curMode == WindowMode::InSim && mHasSavedDockIntent) {
            RestoreDockIntentIfSaved();
            SyncLastAppliedGeometry(2);
            return;
        }

        // Pop-Out -> Pop-In zoom continuity: if zoomed while popped out, recompute the
        // restored in-sim rect from mLogicalContentW/H * mCurrentZoomScale instead of
        // letting X-Plane snap back to a stale pre-pop-out 100% boxel size.
        if (prevMode == WindowMode::PoppedOut && curMode == WindowMode::InSim &&
            mLogicalContentW > 0 && mLogicalContentH > 0 &&
            std::fabs(mCurrentZoomScale - 1.0f) > 0.001f)
        {
            int target_w = 0, target_h = 0;
            if (ComputeScaledWindowSize(mLogicalContentW, mLogicalContentH, mCurrentZoomScale, true, target_w, target_h)) {
                const int live_w = mRight - mLeft;
                const int live_h = mTop - mBottom;
                if (std::abs(live_w - target_w) > 2 || std::abs(live_h - target_h) > 2) {
                    ResizeAnchored(target_w, target_h, true, nullptr);
                    return;
                }
            }
        }

        // Re-sync last-applied dimensions and arm 2-frame settle suppression so X-Plane's
        // mode-switch geometry never overwrites mLogicalContentW/H.
        SyncLastAppliedGeometry(2);
        return;
    }

    if (mSettleFramesRemaining > 0) {
        --mSettleFramesRemaining;
        SyncLastAppliedGeometry(0);
        return;
    }

    // Do not latch logical baseline mid-drag while the user is actively dragging a self-resize border,
    // or while collapsed to a docked edge tab / sensor strip.
    if (dragWhat.isResize() || mDockState == WindowDockState::Docked) {
        return;
    }

    if (curMode == WindowMode::PoppedOut) {
        int ol = 0, ot = 0, or_ = 0, ob = 0;
        GetWindowGeometryOS(ol, ot, or_, ob);
        const int os_w = std::abs(or_ - ol);
        const int os_h = std::abs(ot - ob);
        const int bx_w = mRight - mLeft;
        const int bx_h = mTop - mBottom;
        if (os_w > 0 && os_h > 0 && bx_w > 0 && bx_h > 0) {
            const double scaleX = static_cast<double>(os_w) / static_cast<double>(bx_w);
            const double scaleY = static_cast<double>(os_h) / static_cast<double>(bx_h);
            // If OS DPI scaling ratio changed (e.g. window dragged onto a Retina/4K monitor),
            // re-sync without corrupting mLogicalContentW/H.
            if (mLastOsScaleX > 0.0 && mLastOsScaleY > 0.0 &&
                (std::fabs(scaleX - mLastOsScaleX) > 0.02 || std::fabs(scaleY - mLastOsScaleY) > 0.02)) {
                SyncLastAppliedGeometry(2);
                return;
            }
            if (mLastAppliedOsW > 0 && mLastAppliedOsH > 0) {
                const bool wChanged = std::abs(os_w - mLastAppliedOsW) > 2;
                const bool hChanged = std::abs(os_h - mLastAppliedOsH) > 2;
                if (wChanged || hChanged) {
                    const float z = (mCurrentZoomScale > 0.001f) ? mCurrentZoomScale : 1.0f;
                    if (wChanged) {
                        mLogicalContentW = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, bx_w - mChromeWidth)) / z)));
                    }
                    if (hChanged) {
                        mLogicalContentH = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, bx_h - mChromeHeight)) / z)));
                    }
                    ClearFitUndo();
                    SyncLastAppliedGeometry(0);
                    MarkUserStateDirty();
                }
            }
        }
    } else if (curMode == WindowMode::InSim) {
        const int cur_w = mRight - mLeft;
        const int cur_h = mTop - mBottom;
        if (cur_w > 0 && cur_h > 0 && mLastAppliedW > 0 && mLastAppliedH > 0) {
            const bool wChanged = std::abs(cur_w - mLastAppliedW) > 2;
            const bool hChanged = std::abs(cur_h - mLastAppliedH) > 2;
            if (wChanged || hChanged) {
                const float z = (mCurrentZoomScale > 0.001f) ? mCurrentZoomScale : 1.0f;
                if (wChanged) {
                    mLogicalContentW = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, cur_w - mChromeWidth)) / z)));
                }
                if (hChanged) {
                    mLogicalContentH = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, cur_h - mChromeHeight)) / z)));
                }
                ClearFitUndo();
                mLastAppliedW = cur_w;
                mLastAppliedH = cur_h;
                MarkUserStateDirty();
            }
        }
    } else if (curMode == WindowMode::VR) {
        int vrW = 0, vrH = 0;
        GetWindowGeometryVR(vrW, vrH);
        if (vrW > 0 && vrH > 0 && mLastAppliedW > 0 && mLastAppliedH > 0) {
            const bool wChanged = std::abs(vrW - mLastAppliedW) > 2;
            const bool hChanged = std::abs(vrH - mLastAppliedH) > 2;
            if (wChanged || hChanged) {
                const float z = (mCurrentZoomScale > 0.001f) ? mCurrentZoomScale : 1.0f;
                if (wChanged) {
                    mLogicalContentW = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, vrW - mChromeWidth)) / z)));
                }
                if (hChanged) {
                    mLogicalContentH = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, vrH - mChromeHeight)) / z)));
                }
                ClearFitUndo();
                mLastAppliedW = vrW;
                mLastAppliedH = vrH;
                MarkUserStateDirty();
            }
        }
    }
}

void
ImgWindow::updateMatrices()
{
    // Get the current modelview matrix, viewport, and projection matrix from X-Plane
    XPLMGetDatavf(gModelviewMatrixRef, mModelView, 0, 16);
    XPLMGetDatavf(gProjectionMatrixRef, mProjection, 0, 16);
    XPLMGetDatavi(gViewportRef, mViewport, 0, 4);
}

static void multMatrixVec4f(GLfloat dst[4], const GLfloat m[16], const GLfloat v[4])
{
    dst[0] = v[0] * m[0] + v[1] * m[4] + v[2] * m[8] + v[3] * m[12];
    dst[1] = v[0] * m[1] + v[1] * m[5] + v[2] * m[9] + v[3] * m[13];
    dst[2] = v[0] * m[2] + v[1] * m[6] + v[2] * m[10] + v[3] * m[14];
    dst[3] = v[0] * m[3] + v[1] * m[7] + v[2] * m[11] + v[3] * m[15];
}

void
ImgWindow::boxelsToNative(int x, int y, int &outX, int &outY)
{
    GLfloat boxelPos[4] = { (GLfloat)x, (GLfloat)y, 0, 1 };
    GLfloat eye[4], ndc[4];

    multMatrixVec4f(eye, mModelView, boxelPos);
    multMatrixVec4f(ndc, mProjection, eye);
    ndc[3] = 1.0f / ndc[3];
    ndc[0] *= ndc[3];
    ndc[1] *= ndc[3];

    outX = static_cast<int>((ndc[0] * 0.5f + 0.5f) * mViewport[2] + mViewport[0]);
    outY = static_cast<int>((ndc[1] * 0.5f + 0.5f) * mViewport[3] + mViewport[1]);
}

static void LogBackendOnce(bool isPanelGraphics, const char* reason = nullptr)
{
    static bool s_logged = false;
    if (s_logged) return;
    s_logged = true;

    char pluginName[256] = {0};
    XPLMPluginID myID = XPLMGetMyID();
    if (myID != XPLM_NO_PLUGIN_ID) {
        XPLMGetPluginInfo(myID, pluginName, nullptr, nullptr, nullptr);
    }

    char buf[512];
    const char* namePrefix = (pluginName[0] != '\0') ? pluginName : "Unknown Plugin";

    if (isPanelGraphics) {
        snprintf(buf, sizeof(buf), "ImgWindow v%s: [%s] using Panel Graphics for ImGui rendering.\n",
                 IMGWINDOW_VERSION, namePrefix);
    } else if (reason && reason[0] != '\0') {
        snprintf(buf, sizeof(buf), "ImgWindow v%s: [%s] using OpenGL for ImGui rendering (%s).\n",
                 IMGWINDOW_VERSION, namePrefix, reason);
    } else {
        snprintf(buf, sizeof(buf), "ImgWindow v%s: [%s] using OpenGL for ImGui rendering.\n",
                 IMGWINDOW_VERSION, namePrefix);
    }
    XPLMDebugString(buf);
}

void
ImgWindow::RenderImGui(ImDrawData *draw_data)
{
    // Implement a mechanism to hold off on rendering any frames (across all windows) when sBlankoutUntilCycle is set to a future cycle number.
    // (This can be very useful to avoid flicker during a reload of one or more windows that have lots of fonts that need to be loaded.  Setting this to XPLMCycleNumber() + 4 is a nice middle ground to ensure smooth, flicker-free reloads.)
    if (XPLMGetCycleNumber() < ImgWindow::sBlankoutUntilCycle) {
        return;  // Skip rendering this frame.
    }

    // Avoid rendering when minimized, scale coordinates for retina displays (screen coordinates != framebuffer coordinates)
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplayFramebufferScale.x != 1.0 ||
        io.DisplayFramebufferScale.y != 1.0)
        draw_data->ScaleClipRects(io.DisplayFramebufferScale);

#ifdef IMGUI_V192_REFACTOR
    // Synchronize any ImTextureData created/updated mid-frame during buildInterface()
    // (e.g. ImGui v1.92+ dynamic font scaling or atlas growth while dragging a Zoom slider)
    // BEFORE submitting DrawCalls / OpenGL commands so every TexID is live and up-to-date.
    ImFontAtlas* renderAtlas = (mFontAtlas && mFontAtlas->getAtlas()) ? mFontAtlas->getAtlas() : io.Fonts;
    if (renderAtlas) {
        SyncAtlasTextures(renderAtlas, mFontTexture);
    }
    if (draw_data && draw_data->Textures != nullptr) {
        for (ImTextureData* tex : *draw_data->Textures) {
            if (tex && tex->Status != ImTextureStatus_OK) {
                SyncImTextureData(tex);
            }
        }
    }
#endif

    // ImDrawData::CmdLists became ImVector<ImDrawList*> in Dear ImGui v1.89.8+,
    // and CmdListsCount was obsoleted in Dear ImGui v1.93.0.
#ifdef IMGUI_V190_REFACTOR
    const int cmdListsCount = draw_data->CmdLists.Size;
#else
    const int cmdListsCount = draw_data->CmdListsCount;
#endif

#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
    if (ImgPanelGraphics::IsAvailable()) {
        LogBackendOnce(true);

        if (mFontTexture == (ImTextureID)0 || cmdListsCount == 0)
            return;

        int left, top, right, bottom;
        XPLMGetWindowGeometry(mWindowID, &left, &top, &right, &bottom);

        // Flip the coordinate system vertically to match ImGui's origin at the top-left corner.
        ImgPanelGraphics::TransformPush();
        ImgPanelGraphics::TransformTranslate((float)left, (float)top);
        ImgPanelGraphics::TransformScale(1.0f, -1.0f);

        // Render command lists
        for (int n = 0; n < cmdListsCount; n++)
        {
            const ImDrawList* cmd_list = draw_data->CmdLists[n];

            dyna::XPLMMesh_t mesh;
            mesh.vertex_count = cmd_list->VtxBuffer.Size;
            mesh.vertices = (const float*)cmd_list->VtxBuffer.Data;
            mesh.index_count = cmd_list->IdxBuffer.Size;
            static_assert(sizeof(ImDrawIdx) == 2, "X-Plane 12 Panel Graphics API strictly requires 16-bit ImGui indices.");
            mesh.indices = (const uint16_t*)cmd_list->IdxBuffer.Data;
            
            std::vector<dyna::XPLMDrawCall_t> draw_calls;
            draw_calls.reserve(static_cast<size_t>(cmd_list->CmdBuffer.Size));

            for (int cmd_i = 0; cmd_i < cmd_list->CmdBuffer.Size; cmd_i++)
            {
                const ImDrawCmd* pcmd = &cmd_list->CmdBuffer[cmd_i];
                if (pcmd->UserCallback != nullptr) {
                    if (pcmd->UserCallback == ImDrawCallback_ResetRenderState) {
                        // Safely ignore ImGui's internal render state reset request
                        continue; 
                    }
                    if (!draw_calls.empty()) {
                        ImgPanelGraphics::DrawCalls(&mesh, static_cast<int>(draw_calls.size()), draw_calls.data());
                        draw_calls.clear();
                    }
                    pcmd->UserCallback(cmd_list, pcmd);
                } else {
                    dyna::XPLMDrawCall_t dc;
#ifndef IMGUI_V192_REFACTOR
                    dc.tex_ref = (void*)(intptr_t)pcmd->TextureId;
#else
                    dc.tex_ref = (void*)(intptr_t)(pcmd->TexRef._TexData ? pcmd->TexRef._TexData->TexID : pcmd->TexRef._TexID);
#endif
                    
                    // CRITICAL GUARD: Vulkan will segfault if tex_ref is null.
                    if (dc.tex_ref == nullptr) {
                        continue;
                    }

                    dc.scissors[0] = pcmd->ClipRect.x;
                    dc.scissors[1] = pcmd->ClipRect.y;
                    dc.scissors[2] = pcmd->ClipRect.z;
                    dc.scissors[3] = pcmd->ClipRect.w;
                    dc.idx_offset = static_cast<int>(pcmd->IdxOffset);
                    dc.element_count = static_cast<int>(pcmd->ElemCount);
                    dc.vtx_offset = static_cast<int>(pcmd->VtxOffset);
                    draw_calls.push_back(dc);
                }
            }
            
            if (!draw_calls.empty()) {
                ImgPanelGraphics::DrawCalls(&mesh, static_cast<int>(draw_calls.size()), draw_calls.data());
            }
        }
        
        ImgPanelGraphics::TransformPop();
    } else {
        LogBackendOnce(false, ImgPanelGraphics::GetFallbackReason());
#else
    {
        LogBackendOnce(false);
#endif
    updateMatrices();

    // We are using the OpenGL fixed pipeline because messing with the
    // shader-state in X-Plane is not very well documented, but using the fixed
    // function pipeline is.

    // 1TU + Alpha settings, no depth, no fog.
    XPLMSetGraphicsState(0, 1, 0, 1, 1, 0, 0);
    glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TRANSFORM_BIT);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glScalef(1.0f, -1.0f, 1.0f);
    glTranslatef(static_cast<GLfloat>(mLeft), static_cast<GLfloat>(-mTop), 0.0f);

    // Render command lists
    for (int n = 0; n < cmdListsCount; n++)
    {
        const ImDrawList* cmd_list = draw_data->CmdLists[n];
        const ImDrawVert* vtx_buffer = cmd_list->VtxBuffer.Data;
        const ImDrawIdx* idx_buffer = cmd_list->IdxBuffer.Data;
#ifndef IMGUI_V192_REFACTOR
        glVertexPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtx_buffer + IM_OFFSETOF(ImDrawVert, pos)));
        glTexCoordPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtx_buffer + IM_OFFSETOF(ImDrawVert, uv)));
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtx_buffer + IM_OFFSETOF(ImDrawVert, col)));
#else /* IMGUI_V192_REFACTOR: */
        glVertexPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtx_buffer + offsetof(ImDrawVert, pos)));
        glTexCoordPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtx_buffer + offsetof(ImDrawVert, uv)));
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtx_buffer + offsetof(ImDrawVert, col)));
#endif /* IMGUI_V192_REFACTOR */

        for (int cmd_i = 0; cmd_i < cmd_list->CmdBuffer.Size; cmd_i++)
        {
            const ImDrawCmd* pcmd = &cmd_list->CmdBuffer[cmd_i];
            if (pcmd->UserCallback != nullptr) {
                if (pcmd->UserCallback == ImDrawCallback_ResetRenderState) {
                    // Safely ignore ImGui's internal render state reset request
                    continue; 
                }
                pcmd->UserCallback(cmd_list, pcmd);
            } else {
#ifndef IMGUI_V192_REFACTOR
                XPLMBindTexture2d((int)(intptr_t)pcmd->TextureId, 0);
#else
                XPLMBindTexture2d((int)(intptr_t)(pcmd->TexRef._TexData ? pcmd->TexRef._TexData->TexID : pcmd->TexRef._TexID), 0);
#endif

                // Scissors work in viewport space - must translate the coordinates from ImGui -> Boxels, then Boxels -> Native.
                //FIXME: it must be possible to apply the scale+transform manually to the projection matrix so we don't need to doublestep.
                int bTop, bLeft, bRight, bBottom;
                translateImguiToBoxel(pcmd->ClipRect.x, pcmd->ClipRect.y, bLeft, bTop);
                translateImguiToBoxel(pcmd->ClipRect.z, pcmd->ClipRect.w, bRight, bBottom);
                int nTop, nLeft, nRight, nBottom;
                boxelsToNative(bLeft, bTop, nLeft, nTop);
                boxelsToNative(bRight, bBottom, nRight, nBottom);
                glScissor(nLeft, nBottom, nRight-nLeft, nTop-nBottom);
                glDrawElements(GL_TRIANGLES, (GLsizei)pcmd->ElemCount, sizeof(ImDrawIdx) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, idx_buffer + pcmd->IdxOffset);
            }
        }
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    // Restore modified state
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindTexture(GL_TEXTURE_2D, 0);    // fix from Mark Parker 2026
    glPopAttrib();
    glPopClientAttrib();
    }
}

void
ImgWindow::translateToImguiSpace(int inX, int inY, float &outX, float &outY)
{
    outX = static_cast<float>(inX - mLeft);
    if (outX < 0.0f || outX > (float)(mRight - mLeft)) {
        outX = -FLT_MAX;
        outY = -FLT_MAX;
        return;
    }
    outY = static_cast<float>(mTop-inY);
    if (outY < 0.0f || outY > (float)(mTop - mBottom)) {
        outX = -FLT_MAX;
        outY = -FLT_MAX;
        return;
    }
}

void
ImgWindow::translateImguiToBoxel(float inX, float inY, int &outX, int &outY)
{
    outX = (int)(mLeft + inX);
    outY = (int)(mTop - inY);
}

bool
ImgWindow::IsInSelfResizeBorder(int globalX, int globalY) const
{
    if (!IsInsideSim() || !bHandleWndResize || mCanvasExpanded || mDockState == WindowDockState::Docked) {
        return false;
    }
    return (globalX <= (mLeft + WND_RESIZE_LEFT_WIDTH) ||
            globalX >= (mRight - WND_RESIZE_RIGHT_WIDTH) ||
            globalY >= (mTop - WND_RESIZE_TOP_WIDTH) ||
            globalY <= (mBottom + WND_RESIZE_BOTTOM_WIDTH));
}


void
ImgWindow::updateImgui()
{
    ImGui::SetCurrentContext(mImGuiContext);
    auto &io = ImGui::GetIO();

    // transfer the window geometry to ImGui
    XPLMGetWindowGeometry(mWindowID, &mLeft, &mTop, &mRight, &mBottom);
    TrackGeometryAndModeTransitions();

    float win_width = static_cast<float>(mRight - mLeft);
    float win_height = static_cast<float>(mTop - mBottom);

    // Needed to add this to prevent io.DeltaTime causing a CTD because when X-Plane starts FrameRatePeriod is equal to 0.0f
    float FrameRatePeriod = XPLMGetDataf(gFrameRatePeriodRef);
    if (FrameRatePeriod > 0.0f) {
        io.DeltaTime = XPLMGetDataf(gFrameRatePeriodRef);
    }
    if (io.DeltaTime <= 0.0f) {
        io.DeltaTime = 1.0f / 60.0f;  // ensure cursors blink and stuff
    }
    io.DisplaySize = ImVec2(win_width, win_height);
    // in boxels, we're always scale 1, 1.
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    // Audit mouse cursor position and invalidate if cursor has left the window content area.
    // This prevents "phantom stuck cursors" when the mouse exits into the sim, and cleanly
    // invalidates hover states on blur or Alt-Tab.
    const bool inVR = IsInVR();
    if (!inVR && !IsPoppedOut() && mRight > mLeft && mTop > mBottom) {
        mHasSavedPreVrGeom = true;
        if (mDockState != WindowDockState::Floating && mHasPreDockGeom &&
            mPreDockGeom.Width() > 0 && mPreDockGeom.Height() > 0) {
            mSavedPreVrLeft   = mPreDockGeom.left;
            mSavedPreVrTop    = mPreDockGeom.top;
            mSavedPreVrRight  = mPreDockGeom.right;
            mSavedPreVrBottom = mPreDockGeom.bottom;
        } else if (mCanvasExpanded && mRestR > mRestL && mRestT > mRestB) {
            mSavedPreVrLeft   = mRestL;
            mSavedPreVrTop    = mRestT;
            mSavedPreVrRight  = mRestR;
            mSavedPreVrBottom = mRestB;
        } else {
            mSavedPreVrLeft   = mLeft;
            mSavedPreVrTop    = mTop;
            mSavedPreVrRight  = mRight;
            mSavedPreVrBottom = mBottom;
        }
    }
    if (inVR != mWasInVR) {
        mWasInVR = inVR;
        mMouseBtnDown[0] = mMouseBtnDown[1] = false;
        ResetVrCursorWatchdog(false);
        ResetVrWheelGate();
        if (inVR) {
            if (bUseImgCursors) {
                io.MouseDrawCursor = false;
            }
#ifdef IMGUI_V190_REFACTOR
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
            io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
        }
    }

    // Apply oblique 18px laser tremor tolerance strictly to VR wands; keep crisp desktop
    // drag threshold (6px or host custom) in 2D desktop AND when VR 3D Mouse Cursor is active.
    const bool inVrWand = IsUsingVrWand();
    if (inVrWand != mWasVrWand) {
        mWasVrWand = inVrWand;
        if (inVrWand) {
            mSavedDesktopDragThreshold = (io.MouseDragThreshold > 0.0f) ? io.MouseDragThreshold : 6.0f;
            io.MouseDragThreshold = 18.0f;
        } else {
            io.MouseDragThreshold = mSavedDesktopDragThreshold;
        }
    }

    if (!inVR) {
        int mouseX = 0, mouseY = 0;
#if defined(XPLM300)
        XPLMGetMouseLocationGlobal(&mouseX, &mouseY);
#else
        XPLMGetMouseLocation(&mouseX, &mouseY);
#endif

        const bool isAppForeground = IsHostAppForeground();
        const bool isImmovableOverlay = (mPreferredLayer == xplm_WindowLayerFlightOverlay && !bCanMove);
        bool isMouseInside = false;
        bool isInsideContent = false;
        if (isImmovableOverlay) {
            if (!mOverlayHitRects.empty()) {
                if (mOverlayCursorSeenFrame) {
                    mOverlayCursorSeenFrame  = false;
                    mOverlayCursorMissFrames = 0;
                } else if (mOverlayHoverWasInside) {
                    if (++mOverlayCursorMissFrames >= 2) {
                        // Another floating window likely occluded this overlay rect so X-Plane
                        // stopped routing HandleCursorFuncCB here; release stale hover.
                        mOverlayHoverWasInside   = false;
                        mOverlayCursorMissFrames = 0;
                    }
                }
                float localX = -FLT_MAX, localY = -FLT_MAX;
                translateToImguiSpace(mouseX, mouseY, localX, localY);
                const bool inRect = IsPointInOverlayHitRects(localX, localY);
                isMouseInside = (isAppForeground || bAllowBackgroundHover) && mOverlayHoverWasInside && inRect;
                isInsideContent = isMouseInside;
            } else {
                mOverlayHoverWasInside   = false;
                mOverlayCursorSeenFrame  = false;
                mOverlayCursorMissFrames = 0;
            }
        } else {
            const bool inFront = IsWindowInFront();
            if (mUnfocusedCursorSeenFrame) {
                mUnfocusedCursorSeenFrame  = false;
                mUnfocusedCursorMissFrames = 0;
            } else if (mUnfocusedHoverActive) {
                if (++mUnfocusedCursorMissFrames >= 2) {
                    mUnfocusedHoverActive      = false;
                    mUnfocusedCursorMissFrames = 0;
                }
            }
            const bool hoverAllowed = (isAppForeground || bAllowBackgroundHover) &&
                                      (inFront || (bAllowUnfocusedHover && mUnfocusedHoverActive));
            isMouseInside = hoverAllowed && (mouseX >= mLeft && mouseX <= mRight &&
                                             mouseY >= mBottom && mouseY <= mTop);
            isInsideContent = isMouseInside && !IsInSelfResizeBorder(mouseX, mouseY);
        }

        const bool effectiveImgCursors = IsEffectiveImgCursorEnabled();
        if ((!isAppForeground || !effectiveImgCursors) && bUseImgCursors) {
            io.MouseDrawCursor = false;
        }

        // If the simulator lost OS focus mid-drag (e.g. Alt-Tab), cleanly release any
        // tracked mouse buttons so drags can never remain stuck on return.
        if (!isAppForeground && (mMouseBtnDown[0] || mMouseBtnDown[1])) {
            for (int b = 0; b < 2; ++b) {
                if (mMouseBtnDown[b]) {
                    mMouseBtnDown[b] = false;
                    mOverlayPointerCaptured[b] = false;
#ifdef IMGUI_V190_REFACTOR
                    io.AddMouseButtonEvent(b, false);
#else
                    io.MouseDown[b] = false;
#endif
                }
            }
        }

        const bool isActiveDrag = IsActiveImGuiMouseDrag();
        if (!isInsideContent) {
            if (bUseImgCursors && (!isActiveDrag || !isMouseInside)) {
                io.MouseDrawCursor = false;
            }
            // Never wipe MousePos to (-FLT_MAX, -FLT_MAX) while an ImGui widget drag
            // (scrollbar, slider, drag box, text selection) is actively held -- doing so
            // makes scrollbars jump to 0 and sliders slam to v_min as soon as the cursor
            // crosses the window border or self-resize margin.
            if (!isActiveDrag) {
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
                io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
            }
        }

        // Advance Monitor-Edge Docking drag-dwell preview and hover-to-peek lifecycle (2D in-sim)
        if (IsInsideSim()) {
            if (dragWhat.wnd && mMoveDragActive && mDockConfig.dockable && mDockState == WindowDockState::Floating) {
                UpdateDockDragDwell(mouseX, mouseY);
            }
            if (mDockState == WindowDockState::Docked || mDockState == WindowDockState::PeekExpanded) {
                UpdateDockedHoverState(isMouseInside, io.DeltaTime);
            }
        }
    } else {
        // In VR, XPLMGetMouseLocationGlobal() only reports 2D desktop coordinates; X-Plane
        // polls HandleCursorFuncCB while the 3D controller ray intersects this window and
        // stops calling it as soon as the laser leaves. Expire stale VR hover coordinates
        // after a short dual grace window (frames + seconds) while no trigger/button is held
        // and no trickled input events are pending.
        if (!IsEffectiveImgCursorEnabled() && bUseImgCursors) {
            io.MouseDrawCursor = false;
        }
        bool hasPendingInputEvents = false;
#ifdef IMGUI_V190_REFACTOR
        if (ImGuiContext* ctx = ImGui::GetCurrentContext()) {
            hasPendingInputEvents = !ctx->InputEventsQueue.empty();
        }
#endif
        const bool anyButtonDown = io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2];
        if (anyButtonDown || hasPendingInputEvents) {
            mVrCursorIdleFrames = 0;
            mVrCursorIdleSec    = 0.0f;
        } else if (mVrCursorActive) {
            ++mVrCursorIdleFrames;
            mVrCursorIdleSec += io.DeltaTime;
            // Uniform 0.08s (>= 3 frames) clear:
            // - VR Mouse Cursor ON: HandleCursorFuncCB streams continuously while hovering, keeping idle == 0.
            // - VR Laser Wand: XPLM sends no hover stream, so post-click io.MousePos clears cleanly 0.08s after MouseUp.
            if (mVrCursorIdleFrames >= 3 && mVrCursorIdleSec >= 0.08f) {
                ResetVrCursorWatchdog(false);
                if (bUseImgCursors) {
                    io.MouseDrawCursor = false;
                }
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
                io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
            }
        }
    }

    // Sync modifier key state with physical hardware state every frame via the unified
    // ImgWindow::GetModifierKeys() proxy (XPLM 440 XPLMGetModifierKeys() on XP 12.4.4+ across
    // macOS/Windows/Linux, with transparent OS fallback on older X-Plane builds).
    // In X-Plane SDK, handleKeyFunc is only called when a virtual key is pressed or released,
    // NEVER when a modifier key (Shift, Ctrl, Alt, Command) is pressed or released alone.
    // Syncing with live state prevents "sticky Shift" / "sticky Ctrl" from corrupting mouse
    // clicks into text edit fields and enables modifier-aware wheel/drag interactions.
    bool hasLiveMods = false;
    const XPLMKeyFlags liveMods = ImgWindow::GetModifierKeys(&hasLiveMods);
    if (hasLiveMods) {
        const bool realShift = (liveMods & xplm_ShiftFlag)     != 0;
        const bool realAlt   = (liveMods & xplm_OptionAltFlag) != 0;
        const bool realCtrl  = (liveMods & xplm_ControlFlag)   != 0;
#if defined(__APPLE__) || defined(__MACH__)
        // Preserve macOS mapping: Command/Control -> Super (ConfigMacOSXBehaviors), KeyCtrl = false
#ifdef IMGUI_V190_REFACTOR
        io.AddKeyEvent(ImGuiMod_Shift, realShift);
        io.AddKeyEvent(ImGuiMod_Alt,   realAlt);
        io.AddKeyEvent(ImGuiMod_Super, realCtrl);
        io.AddKeyEvent(ImGuiMod_Ctrl,  false);
#endif
        io.KeyShift = realShift;
        io.KeyAlt   = realAlt;
        io.KeySuper = realCtrl;
        io.KeyCtrl  = false;
#else
#ifdef IMGUI_V190_REFACTOR
        io.AddKeyEvent(ImGuiMod_Shift, realShift);
        io.AddKeyEvent(ImGuiMod_Ctrl,  realCtrl);
        io.AddKeyEvent(ImGuiMod_Alt,   realAlt);
#endif
        io.KeyShift = realShift;
        io.KeyCtrl  = realCtrl;
        io.KeyAlt   = realAlt;
#endif
    }

#ifdef IMGUI_V192_REFACTOR
    // Just-in-time build & GPU upload (both for shared sFontAtlas and per-window fallback io.Fonts):
    // If the ImGui client code added a font or scaled text since the last frame, or if this is the
    // window's very first draw frame, build/upload synchronously before ImGui::NewFrame() runs.
    ImFontAtlas* activeAtlas = (mFontAtlas && mFontAtlas->getAtlas()) ? mFontAtlas->getAtlas() : io.Fonts;
    if (activeAtlas) {
        CheckAndRebuildAtlas(activeAtlas, mFontTexture);
    }
#else
    if (mFontAtlas) {
        mFontAtlas->bindTexture();
        if (io.Fonts && io.Fonts->TexID != (ImTextureID)0) {
            mFontTexture = (ImTextureID)(intptr_t)io.Fonts->TexID;
        }
    } else if (io.Fonts && io.Fonts->TexID == (ImTextureID)0) {
        // Lazily bind fallback per-window default font on first draw frame:
#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
        if (ImgPanelGraphics::IsAvailable()) {
            unsigned char *pixels = nullptr;
            int width = 0, height = 0;
            io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
            if (pixels && width > 0 && height > 0) {
                std::vector<unsigned char> lin_pixels(pixels, pixels + (static_cast<size_t>(width) * static_cast<size_t>(height) * 4));
                // Force RGB to pure white (255) so the texture acts strictly as a pure opacity mask:
                for (int i = 0; i < width * height; i++) {
                    unsigned char* p = &lin_pixels[static_cast<size_t>(i) * 4];
                    p[0] = 255;
                    p[1] = 255;
                    p[2] = 255;
                }
                mFontTexture = (ImTextureID)(intptr_t)ImgPanelGraphics::CreateTexture(lin_pixels.data(), width, height);
                io.Fonts->SetTexID(mFontTexture);
            }
        } else
#endif
        {
            unsigned char *pixels = nullptr;
            int width = 0, height = 0;
            io.Fonts->GetTexDataAsAlpha8(&pixels, &width, &height);
            if (pixels && width > 0 && height > 0) {
                int texNum = 0;
                XPLMGenerateTextureNumbers(&texNum, 1);
                mFontTexture = (ImTextureID)(intptr_t)texNum;

                XPLMBindTexture2d((int)(intptr_t)mFontTexture, 0);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
                glTexImage2D(GL_TEXTURE_2D,
                             0,
                             GL_ALPHA,
                             width,
                             height,
                             0,
                             GL_ALPHA,
                             GL_UNSIGNED_BYTE,
                             pixels);
                io.Fonts->SetTexID(mFontTexture);
            }
        }
    }
#endif /* IMGUI_V192_REFACTOR */

    // 1. Process deferred texture destruction safely at the start of a new frame
    if (!s_TexturesPendingDestruction.empty()) {
        int currentCycle = XPLMGetCycleNumber();
        
        s_TexturesPendingDestruction.erase(std::remove_if(s_TexturesPendingDestruction.begin(), s_TexturesPendingDestruction.end(), [currentCycle](const std::pair<ImTextureID, int>& item) {
            // Wait at least 2 full X-Plane cycles before destroying so all sibling windows
            // and VR stereo draws referencing the previous handle have completely finished.
            if ((currentCycle - item.second) >= 2 || currentCycle < item.second) {
#ifdef IMGWINDOW_USE_PANEL_GRAPHICS
                if (ImgPanelGraphics::IsAvailable()) {
                    ImgPanelGraphics::DestroyTexture((void*)(intptr_t)item.first);
                } else
#endif
                {
                    GLuint glTextureId = (GLuint)(intptr_t)item.first;
                    glDeleteTextures(1, &glTextureId);
                }
                return true; // Delete from queue
            }
            return false; // Keep in queue for now
        }), s_TexturesPendingDestruction.end());
    }

    // Hold io.MouseWheel across ImGui::NewFrame() when Cmd/Ctrl or Option/Alt is
    // held exclusively in 2D so ImGui's native UpdateMouseWheel() does not scroll
    // vertically on macOS Cmd+Wheel / Option+Wheel (or Win/Linux Alt+Wheel) while
    // Tier-2 widgets and Tier-3 window shortcuts process the gesture. Bare wheel
    // and Shift+Wheel pass straight into NewFrame() so Tier-1 scrollbars stay native.
    const bool modPrimaryDown = io.KeyCtrl || io.KeySuper;
    const bool modAltDown     = io.KeyAlt;
    const bool holdWheelAcrossNewFrame =
        !inVR &&
        !IsWindowMoving() &&
        (io.MouseWheel != 0.0f) &&
        ((modPrimaryDown && !modAltDown) || (modAltDown && !modPrimaryDown));
    const float heldModWheelY = holdWheelAcrossNewFrame ? io.MouseWheel : 0.0f;
    if (holdWheelAcrossNewFrame) {
        io.MouseWheel = 0.0f;
    }

    ImGui::NewFrame();

    if (holdWheelAcrossNewFrame) {
        io.MouseWheel += heldModWheelY;
    }

    // 1-Click Toolbar Buttons over Active InputText:
    // If an InputText currently holds g.ActiveId and the user clicked outside its bounding rect,
    // clear ActiveId early. In Dear ImGui, toolbars rendered before multiline text inputs in the
    // frame sequence are blocked on the first click because ItemHoverable() rejects clicks while
    // g.ActiveId belongs to the InputText. Clearing ActiveId early allows toolbar buttons (H1, B,
    // tags, etc.) to trigger on the very first click without requiring a double-click.
    ClearActiveInputTextIfClickedOutside();

    // If mouse was clicked outside this window, release active mouse focus
    if ((io.MouseClicked[0] || io.MouseClicked[1]) && bHasMouseFocus) {
        if (io.MousePos.x < 0.0f || io.MousePos.x > win_width || io.MousePos.y < 0.0f || io.MousePos.y > win_height) {
            bHasMouseFocus = false;
        }
    }

    if (mCanvasExpanded && mRestR > mRestL && mRestT > mRestB) {
        const float restW = static_cast<float>(mRestR - mRestL);
        const float restH = static_cast<float>(mRestT - mRestB);
        ImGui::SetNextWindowPos(ImVec2(static_cast<float>(mCanvasPadLeft), static_cast<float>(mCanvasPadTop)), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(restW, restH), ImGuiCond_Always);
    } else {
        ImGui::SetNextWindowPos(ImVec2((float) 0.0, (float) 0.0), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(win_width, win_height), ImGuiCond_Always);
    }

    // ...and construct the window, detecting whether the window flags allow moving via right-drag.
    ImGuiWindowFlags_ userFlags = beforeBegin();
    bCanMove = !(userFlags & ImGuiWindowFlags_NoMove);
    ImGui::Begin(mWindowTitle.c_str(), nullptr, userFlags | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    
    // Set the static context hook before building so extensions can query this window
    s_CurrentBuildingWindow = this;
    mPostBuildWheelHandler = nullptr;
    buildInterface();
    if (mPostBuildWheelHandler) {
        auto wheelHandler = std::move(mPostBuildWheelHandler);
        mPostBuildWheelHandler = nullptr;
        wheelHandler();
    }
    s_CurrentBuildingWindow = nullptr;

    // Belt-and-suspenders guard: ensure this window's context is active before ImGui::End()
    if (ImGui::GetCurrentContext() != mImGuiContext) {
        ImGui::SetCurrentContext(mImGuiContext);
    }

    ImGui::End();

    // Show the 4-way crossing-arrows cursor dynamically whenever the user is actively
    // dragging to reposition the window (left-drag or right-drag).
    if (mMoveDragActive && IsEffectiveImgCursorEnabled()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }

    // finally, handle window focus.
    int hasKeyboardFocus = XPLMHasKeyboardFocus(mWindowID);

#ifdef IMGUI_V190_REFACTOR
    if (hasKeyboardFocus != bLastKeyboardFocused) {
        bLastKeyboardFocused = hasKeyboardFocus;
        io.AddFocusEvent(bLastKeyboardFocused != 0);
    }
#endif /* IMGUI_V190_REFACTOR */

    bool wantFocus = io.WantTextInput || bExplicitKeyboardFocus || (bCaptureKeyboardOnMouseFocus && bHasMouseFocus);
    bool hasPendingInput = false;
#ifdef IMGUI_V190_REFACTOR
    if (ImGuiContext* ctx = ImGui::GetCurrentContext()) {
        hasPendingInput = !ctx->InputEventsQueue.empty();
    }
#endif
    const bool anyMouseDown = io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2] || hasPendingInput;
    if (wantFocus && !hasKeyboardFocus) {
        XPLMTakeKeyboardFocus(mWindowID);
    }
    else if (!wantFocus && hasKeyboardFocus && !anyMouseDown) {
        // Voluntary self-release (e.g. InputText finished while user stays inside this window).
        // Defer while any mouse button is held so an in-progress click completes cleanly, and
        // guard HandleKeyFuncCB(blosingFocus=1) so we don't nuke ActiveId/MousePos or emit a
        // bogus AppFocusLost (ClearInputMouse) event.
        mSelfReleasingKeyboardFocus = true;
        XPLMTakeKeyboardFocus(nullptr);
        mSelfReleasingKeyboardFocus = false;
#ifdef IMGUI_V190_REFACTOR
        bLastKeyboardFocused = 0;
        io.ClearInputKeys(); // clear only keyboard keys (e.g. Enter/Esc), preserving mouse state
#else
        // reset keysdown otherwise we'll think any keys used to defocus the keyboard are still down!
        for (auto &key : io.KeysDown) {
            key = false;
        }
#endif /* IMGUI_V190_REFACTOR */
    }
    mFirstRender = false;
}

void
ImgWindow::DrawWindowCB(XPLMWindowID /* inWindowID */, void *inRefcon)
{
    auto *thisWindow = reinterpret_cast<ImgWindow *>(inRefcon);

    // CRITICAL GUARD: Do not draw zombie windows that are queued for deletion!
    if (thisWindow->mIsPendingDestruction) {
        return;
    }

    thisWindow->updateImgui();

    ImGui::SetCurrentContext(thisWindow->mImGuiContext);
    ImGui::Render();

    thisWindow->RenderImGui(ImGui::GetDrawData());

    // Give subclasses a chance to do something after all rendering
    thisWindow->afterRendering();

    // Hack: Reset the Backspace key if in VR (see HandleKeyFuncCB for details)
    if (thisWindow->bResetBackspace) {
        ImGuiIO& io = ImGui::GetIO();
#ifndef IMGUI_V190_REFACTOR
        io.KeysDown[XPLM_VK_BACK] = false;
#else
        io.AddKeyEvent(ImGuiKey_Backspace, false);
#endif /* IMGUI_V190_REFACTOR */
        thisWindow->bResetBackspace = false;
    }
}

int
ImgWindow::HandleMouseClickCB(XPLMWindowID /* inWindowID */, int x, int y, XPLMMouseStatus inMouse, void *inRefcon)
{
    auto *thisWindow = reinterpret_cast<ImgWindow *>(inRefcon);

    // Immovable FlightOverlay windows pass clicks straight through unless the caller
    // registered selective interactive hit rects (or a prior down-click was captured).
    if (thisWindow->mPreferredLayer == xplm_WindowLayerFlightOverlay &&
        !thisWindow->bCanMove)
    {
        if (inMouse == xplm_MouseDown) {
            if (thisWindow->mOverlayHitRects.empty()) {
                return 0;
            }
            float localX = -FLT_MAX, localY = -FLT_MAX;
            thisWindow->translateToImguiSpace(x, y, localX, localY);
            if (!thisWindow->IsPointInOverlayHitRects(localX, localY)) {
                return 0;
            }
            thisWindow->mOverlayPointerCaptured[0] = true;
        } else {
            if (!thisWindow->mOverlayPointerCaptured[0]) {
                return 0;
            }
            if (inMouse == xplm_MouseUp) {
                thisWindow->mOverlayPointerCaptured[0] = false;
            }
        }
    }

    return thisWindow->HandleMouseClickGeneric(x, y, inMouse, 0);
}

int
ImgWindow::HandleMouseClickGeneric(int x, int y, XPLMMouseStatus inMouse, int button)
{
    ImGui::SetCurrentContext(mImGuiContext);
    ImGuiIO& io = ImGui::GetIO();

    // Refresh cached in-sim 2D bounds on MouseDown BEFORE translateToImguiSpace() so a press
    // arriving right after ShrinkWrapToMeasured() / XPLMSetWindowGeometry() expands an edge
    // never misses hit-testing due to stale mLeft/mTop/mRight/mBottom.
    if (inMouse == xplm_MouseDown && mWindowID && IsInsideSim() && !IsInVR()) {
        XPLMGetWindowGeometry(mWindowID, &mLeft, &mTop, &mRight, &mBottom);
    }

    // Compute both bounded local coords (for hit tests / hover bounds) and true unclamped
    // local coords (for active widget drags that wander outside the window rectangle).
    float localPosX = -FLT_MAX, localPosY = -FLT_MAX;
    translateToImguiSpace(x, y, localPosX, localPosY);
    const float unclampedX = static_cast<float>(x - mLeft);
    const float unclampedY = static_cast<float>(mTop - y);
    const int loc_x = (localPosX == -FLT_MAX) ? -1 : int(localPosX);
    const int loc_y = (localPosY == -FLT_MAX) ? -1 : int(localPosY);
    const int dx = x - lastMouseDragX;          // dragged how far since last down/drag event?
    const int dy = y - lastMouseDragY;

    switch (inMouse) {

        case xplm_MouseDrag:
            // Track right-button motion unconditionally (even if dragWhat.wnd was not armed)
            // so any nonzero right-drag or stray right-drag without prior MouseDown is NEVER
            // misinterpreted as a right-click on release.
            if (button == 1 && (!mRightPressActive || x != mRightPressX || y != mRightPressY)) {
                mRightDragOccurred = true;
            }
            if (!(button == 0 && dragWhat.isResize())) {
                if (IsInVR() && localPosX != -FLT_MAX && localPosY != -FLT_MAX) {
                    ResetVrCursorWatchdog(true);
                }
                // Feed true unclamped local coordinates during active drags (matching desktop
                // GLFW/SDL/Win32/Cocoa ImGui backends) so scrollbars, sliders, drag boxes,
                // and text selections keep tracking smoothly even when the pointer drifts
                // outside the window bounds instead of jumping to -FLT_MAX.
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(unclampedX, unclampedY);
#else
                io.MousePos = ImVec2(unclampedX, unclampedY);
                io.MouseDown[button] = true;
#endif
            } else {
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
                io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
            }

            // Any kind of self-dragging/resizing only happens with a floating window in the sim
            if ((button == 0 || bCanMove) &&  // left button OR right-drag (if move allowed)
                IsInsideSim() &&            // floating window in sim
                dragWhat &&                 // and if there actually _is_ dragging
                (dx != 0 || dy != 0))
            {
                // shall we drag the entire window?
                if (dragWhat.wnd)
                {
                    if (button == 1) {
                        // Any nonzero motion on right-button drag is ALWAYS a drag, never a right-click.
                        mRightDragOccurred = true;
                    }
                    if (!mMoveDragActive) {
                        // Threshold applies strictly to left-button click-vs-drag; right-drag is immediate.
                        if (button == 0 && mMoveDragThreshold > 0 &&
                            std::abs(dx) <= mMoveDragThreshold &&
                            std::abs(dy) <= mMoveDragThreshold)
                        {
                            // Below click-vs-drag threshold: keep lastMouseDragX/Y anchored
                            // at the press origin and let crisp left-clicks reach ImGui normally.
                            break;
                        }
                        if (mDockState == WindowDockState::PeekExpanded) {
                            // Dragging a peeked drawer tears it smoothly back into Floating mode
                            const WindowDockState oldSt = mDockState;
                            mDockState = WindowDockState::Floating;
                            mWindowAnchor = mPreDockAnchor;
                            bAllowUnfocusedHover = mPreDockAllowUnfocusedHover;
                            mHasSavedDockIntent = false;
                            onDockStateChanged(oldSt, WindowDockState::Floating);
                        }
                        mDragStartGeom = WindowGeometry(mLeft, mTop, mRight, mBottom);
                        mHasDragStartGeom = true;
                        mMoveDragActive = true;
                        // Cancel any active ImGui widget press so releasing this drag never fires a click.
                        ImGui::ClearActiveID();
                        // Raise 2D floating window on drag start (X-Plane does not auto-raise on right-drag).
                        if (!IsInVR() && IsInsideSim()) {
                            BringWindowToFront();
                        }
                        onMoveStart();
                    }
                    mLeft   += dx;                      // move the window
                    mRight  += dx;
                    mTop    += dy;
                    mBottom += dy;
                } else {
                    // do we need to handle window resize?
                    if (dragWhat.left)   mLeft   += dx;
                    if (dragWhat.top)    mTop    += dy;
                    if (dragWhat.right)  mRight  += dx;
                    if (dragWhat.bottom) mBottom += dy;

                    // Make sure resizing limits are honored
                    if (mRight-mLeft < minWidth)
                    {
                        if (dragWhat.left) mLeft = mRight - minWidth;
                        else mRight = mLeft + minWidth;
                    }
                    if (mRight-mLeft > maxWidth)
                    {
                        if (dragWhat.left) mLeft = mRight - maxWidth;
                        else mRight = mLeft + maxWidth;
                    }
                    if (mTop-mBottom < minHeight) {
                        if (dragWhat.top) mTop = mBottom + minHeight;
                        else mBottom = mTop - minHeight;
                    }
                    if (mTop-mBottom > maxHeight) {
                        if (dragWhat.top) mTop = mBottom + maxHeight;
                        else mBottom = mTop - maxHeight;
                    }
                    // FIXME: If we had to apply resizing restricitons, then mouse and window frame will now be out of synch
                }

                // Change window geometry
                SetWindowGeometry(mLeft, mTop, mRight, mBottom);
                // now that the window has moved under the mouse we need to update relative mouse pos
                if (!(button == 0 && dragWhat.isResize())) {
                    float updatedX = -FLT_MAX, updatedY = -FLT_MAX;
                    translateToImguiSpace(x, y, updatedX, updatedY);
#ifdef IMGUI_V190_REFACTOR
                    io.AddMousePosEvent(updatedX, updatedY);
#else
                    io.MousePos = ImVec2(updatedX, updatedY);
#endif
                }
                // Update the last handled position
                lastMouseDragX = x;
                lastMouseDragY = y;
                if (dragWhat.wnd && mMoveDragActive) {
                    if (mDockConfig.dockable && mDockState == WindowDockState::Floating) {
                        UpdateDockDragDwell(x, y);
                    }
                    onMoveDrag();
                }
            }
            break;

        case xplm_MouseDown:
            // Phase-2 Transient Canvas Outer-Margin Dismissal (RFC Section 3.7):
            // A click in the invisible outer margin (outside both the resting widget
            // and any open ImGui popup/tooltip) dismisses open popups, collapses back
            // to the resting rect, and passes the click straight through to the sim.
            if (mCanvasExpanded && IsInsideSim() &&
                !IsPointInRestingCanvasRect(localPosX, localPosY) &&
                !IsPointOverAnyTransientPopup(localPosX, localPosY))
            {
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(localPosX, localPosY);
                io.AddMouseButtonEvent(button, true);
                io.AddMouseButtonEvent(button, false);
#else
                io.MousePos = ImVec2(localPosX, localPosY);
                io.MouseDown[button] = true;
#endif
                onTransientCanvasOuterClick();
                CollapseTransientCanvas();
                return 0;
            }

            bHasMouseFocus = true;
            if (button == 1) {
                mRightDragOccurred = false;
                mRightPressActive  = true;
                mRightPressX       = x;
                mRightPressY       = y;
            }

            // Abort any previously stranded move drag before starting a new gesture
            FinishActiveMoveDrag(false);
            // Which part of the window would we drag, if any?
            dragWhat.clear();
            if ((button == 0 || bCanMove) &&  // left button OR right-drag (if move allowed)
                IsInsideSim() &&            // floating window in simulator
                mDockState != WindowDockState::Docked && // never drag a collapsed dock tab off its bezel
                loc_x >= 0 && loc_y >= 0)   // valid local position
            {
                // Shall we drag the entire window?
                // (We allow right-dragging to move the entire window if bCanMove is true, which is set based on the ImGuiWindowFlags_NoMove flag.)
                if (IsInsideWindowDragArea(loc_x, loc_y) || (button == 1 && bCanMove))
                {
                    if (mCanvasExpanded) {
                        CollapseTransientCanvas();
                        // Refresh cached mLeft/mTop/mRight/mBottom to resting geometry
                        // so subsequent drag deltas move the resting strip cleanly.
                        XPLMGetWindowGeometry(mWindowID, &mLeft, &mTop, &mRight, &mBottom);
                    }
                    dragWhat.wnd = true;
                }
                // Do we need to handle window resize?
                else if (bHandleWndResize && button == 0) // left button ONLY for resizing
                {
                    dragWhat.left   = loc_x <= WND_RESIZE_LEFT_WIDTH;
                    dragWhat.top    = loc_y <= WND_RESIZE_TOP_WIDTH;
                    dragWhat.right  = loc_x >= (mRight - mLeft) - WND_RESIZE_RIGHT_WIDTH;
                    dragWhat.bottom = loc_y >= (mTop - mBottom) - WND_RESIZE_BOTTOM_WIDTH;
                }
                // Anything to drag?
                if (dragWhat) {
                    // Remember pos in case of dragging
                    lastMouseDragX = x;
                    lastMouseDragY = y;
                }
            }

            // Only dispatch mouse-down to ImGui if the outer self-resize border did NOT claim it.
            // (We intentionally still pass dragWhat.wnd through so right-click context menus and
            // interactive buttons inside SetWindowDragArea header bars continue working normally.)
            if (!(button == 0 && dragWhat.isResize())) {
                if (button >= 0 && button < 2) {
                    mMouseBtnDown[button] = true;
                }
                if (IsInVR() && localPosX != -FLT_MAX && localPosY != -FLT_MAX) {
                    ResetVrCursorWatchdog(true);
                }
#ifdef IMGUI_V190_REFACTOR
                // In VR, hand-controller (wand) clicks often arrive without prior frame hover on the
                // target item. Marking unhovered VR clicks as TouchScreen activates ImGui's built-in
                // #2702 input-queue trickling (Frame N hovers -> latches HoveredIdPreviousFrame;
                // Frame N+1 fires MouseDown) so AllowOverlap|PressedOnClick widgets (e.g. Tabs)
                // respond on Click #1.
                const bool vrNoPriorHover = IsInVR() && (
                    io.MousePos.x <= -FLT_MAX * 0.5f ||
                    std::fabs(io.MousePos.x - localPosX) > 2.0f ||
                    std::fabs(io.MousePos.y - localPosY) > 2.0f);
                io.AddMouseSourceEvent(vrNoPriorHover ? ImGuiMouseSource_TouchScreen : ImGuiMouseSource_Mouse);
                io.AddMousePosEvent(localPosX, localPosY);
                io.AddMouseButtonEvent(button, true);
#else
                io.MousePos = ImVec2(localPosX, localPosY);
                io.MouseDown[button] = true;
#endif
            } else {
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
                io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
            }
            break;

        case xplm_MouseUp:
        {
            if (button == 1) {
                if (!mRightPressActive || x != mRightPressX || y != mRightPressY ||
                    (lastMouseDragX >= 0 && lastMouseDragY >= 0 && (x != lastMouseDragX || y != lastMouseDragY)))
                {
                    // Catch any nonzero right-button motion (including 1-frame flicks without
                    // an intervening MouseDrag or drags where dragWhat.wnd was not armed).
                    mRightDragOccurred = true;
                }
                mRightPressActive = false;
            }
            const bool wasResize       = (button == 0 && dragWhat.isResize());
            const bool finishMove      = dragWhat.wnd && mMoveDragActive;
            const bool cancelRightDrag = (button == 1 && mRightDragOccurred);
            if (button >= 0 && button < 2) {
                mMouseBtnDown[button] = false;
            }
            if (!wasResize && !finishMove && !cancelRightDrag) {
                if (IsInVR() && localPosX != -FLT_MAX && localPosY != -FLT_MAX) {
                    ResetVrCursorWatchdog(true);
                }
                // Release at the true unclamped local position so scrollbars/sliders finish
                // cleanly at the release coordinate (while buttons released outside their
                // rect still cancel normally); idle hover wipe runs on the next frame.
#ifdef IMGUI_V190_REFACTOR
                io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                io.AddMousePosEvent(unclampedX, unclampedY);
                io.AddMouseButtonEvent(button, false);
#else
                io.MousePos = ImVec2(unclampedX, unclampedY);
                io.MouseDown[button] = false;
#endif
            } else {
                // Resize, committed window move-drag, or right-drag/flick: release outside all
                // rects so ImGui cancels any in-flight click (never firing right-click/Consume/buttons).
#ifdef IMGUI_V190_REFACTOR
                io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                if (finishMove || cancelRightDrag) {
                    io.AddMouseButtonEvent(button, false);
                }
#else
                io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
                io.MouseDown[button] = false;
#endif
            }
            if (button == 0 || !dragWhat.isResize()) {
                lastMouseDragX = lastMouseDragY = -1;
                const bool resizedW   = dragWhat.left || dragWhat.right;
                const bool resizedH   = dragWhat.top  || dragWhat.bottom;
                dragWhat.clear();
                if (finishMove) {
                    FinishActiveMoveDrag(true);
                }
                if (wasResize) {
                    const int new_w = mRight - mLeft;
                    const int new_h = mTop - mBottom;
                    if (new_w > 0 && new_h > 0) {
                        const float z = (mCurrentZoomScale > 0.001f) ? mCurrentZoomScale : 1.0f;
                        mHasLockedOriginalBaseline = true;
                        mHasLockedLogicalSize      = true;
                        if (resizedW) {
                            mLogicalContentW = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, new_w - mChromeWidth)) / z)));
                        }
                        if (resizedH) {
                            mLogicalContentH = (std::max)(1, static_cast<int>(std::round(static_cast<float>((std::max)(1, new_h - mChromeHeight)) / z)));
                        }
                        ClearFitUndo();
                        mLastAppliedW = new_w;
                        mLastAppliedH = new_h;
                        mSettleFramesRemaining = 2;
                        MarkUserStateDirty();
                    }
                }
            }
            break;
        }
        default:
            // dunno!
            break;
    }

    return 1;
}


void
ImgWindow::HandleKeyFuncCB(
    XPLMWindowID         /*inWindowID*/,
    char                 inKey,
    XPLMKeyFlags         inFlags,
    char                 inVirtualKey,
    void *               inRefcon,
    int                  blosingFocus)
{
    auto *thisWindow = reinterpret_cast<ImgWindow *>(inRefcon);
    ImGui::SetCurrentContext(thisWindow->mImGuiContext);
    ImGuiIO& io = ImGui::GetIO();

    // Loosing focus? That's not exactly something ImGui allows us to do...
    // we try convincing ImGui to let it go by sending an [Esc] key for the legacy version, or by sending a focus-lost event for the modern version.
    if (blosingFocus) {
        if (thisWindow->mSelfReleasingKeyboardFocus) {
            // Voluntary release after InputText finished -- user is still interacting inside this window.
            // Preserve MousePos, ActiveId, bHasMouseFocus, and VR hover state; do not queue AppFocusLost.
            return;
        }
        thisWindow->bHasMouseFocus = false;
        thisWindow->bExplicitKeyboardFocus = false;
        thisWindow->ResetVrCursorWatchdog(false);
        thisWindow->ResetVrWheelGate();
        if (thisWindow->bUseImgCursors) {
            io.MouseDrawCursor = false;
        }
#ifdef IMGUI_V190_REFACTOR
        thisWindow->bLastKeyboardFocused = 0;
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        io.AddFocusEvent(false); // tell ImGui it lost focus
#else
        io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif /* IMGUI_V190_REFACTOR */
        if (ImGui::GetCurrentContext()) {
            // Clear any active ID, to prevent ImGui from thinking it still has focus:
            ImGui::ClearActiveID();
        }

        return;  // don't process any further key events if we're losing focus
    }

    int hasKeyboardFocus = XPLMHasKeyboardFocus(thisWindow->mWindowID);
    if (io.WantCaptureKeyboard || hasKeyboardFocus || thisWindow->bExplicitKeyboardFocus || (thisWindow->bCaptureKeyboardOnMouseFocus && thisWindow->bHasMouseFocus)) {
        // Hack for the Backspace key in VR:
        // Apparently, the virtual VR keyboard sends both the Up and the Down
        // event within the same drawing cycle, which would overwrite
        // io.KeyDown[XPLM_VK_BACK] with false again before we could pass on true.
        // Also see https://forums.x-plane.org/index.php?/forums/topic/147139-dear-imgui-x-plane/&do=findComment&comment=2032062
        // though I am following a different solution:
        // So we ignore the "up" event (release key) here, and do the actual
        // release only after the next drawing cycle (flag bResetBackspace).
        // (And this little delay doesn't hurt in non-VR either, so we don't even test for VR.)

#ifndef IMGUI_V190_REFACTOR
        // If Backspace is _released_ ...
        if (inVirtualKey == XPLM_VK_BACK && !(inFlags & xplm_DownFlag)) {
            thisWindow->bResetBackspace = true; // have it reset only later in DrawWindowCB
        }
        else {
            // in all normal cases: save the up/down flag as it comes from XP
            io.KeysDown[int(inVirtualKey)] = (inFlags & xplm_DownFlag) == xplm_DownFlag;
        }
        
        io.KeyShift = (inFlags & xplm_ShiftFlag) == xplm_ShiftFlag;
        io.KeyAlt = (inFlags & xplm_OptionAltFlag) == xplm_OptionAltFlag;
        io.KeyCtrl = (inFlags & xplm_ControlFlag) == xplm_ControlFlag;

        // inKey will only includes printable characters,
        // but also those created with key combinations like @ or {}
        if ((inFlags & xplm_DownFlag) == xplm_DownFlag &&
            inKey > '\0')
        {
            char smallStr[2] = { inKey, 0 };
            io.AddInputCharactersUTF8(smallStr);
        }
#else /* IMGUI_V190_REFACTOR */
        bool isDown = (inFlags & xplm_DownFlag) == xplm_DownFlag;
        ImGuiKey key = vpXPLMKeyToImGuiKey(inVirtualKey);

        // Sync modifiers *first*.
        // (We send these regardless of whether it's a key down or up, to ensure ImGui's internal modifier bitmask is current.)
        bool shift = (inFlags & xplm_ShiftFlag) != 0;
        bool alt = (inFlags & xplm_OptionAltFlag) != 0; // 'Option' on macOS (though no special handling needed).
        bool ctrl = (inFlags & xplm_ControlFlag) != 0; // 'Super' on macOS (see below).

        // Sync platform-common basic modifiers via the Event System (modern way).
        io.AddKeyEvent(ImGuiMod_Shift, shift);
        io.AddKeyEvent(ImGuiMod_Alt,   alt);
        
        // Sync legacy structural booleans to avoid known Windows race condition single-frame sync lag with stb_textedit.)
        io.KeyShift = shift;
        io.KeyAlt = alt;
        
#if defined(__APPLE__) || defined(__MACH__)
        // On macOS: re-map both 'Ctrl' and 'Cmd' to 'Super'.
        // (X-Plane's 'Ctrl' and 'Cmd' are indistinguishable, and both need to appear as 'Super' here instead.)
        io.AddKeyEvent(ImGuiMod_Super, ctrl);
        io.AddKeyEvent(ImGuiMod_Ctrl,  false); // 'Super' subsumes and thus cancels 'Ctrl' in X-Plane!
        
        // Match legacy structural mappings for macOS:
        io.KeySuper = ctrl;
        io.KeyCtrl =  false;  // 'Super' subsumes and thus cancels 'Ctrl' in X-Plane!

#else
        io.AddKeyEvent(ImGuiMod_Ctrl,  ctrl);
        io.AddKeyEvent(ImGuiMod_Super, false); // 'Super' is not used on non-macOS platforms (so don't let it somehow leak through).
        
        // Match legacy structural mappings for Windows/Linux:
        io.KeyCtrl = ctrl;
        io.KeySuper = false;
#endif

        // If backspace is _released_ ...
        if (inVirtualKey == XPLM_VK_BACK && !isDown) {
            thisWindow->bResetBackspace = true; // have it reset only later in DrawWindowCB
        }
        else if (key != ImGuiKey_None) {
            io.AddKeyEvent(key, isDown); // send the actual key
        }

        // Escape outside an active text input releases keyboard focus back to the sim
        if (inVirtualKey == XPLM_VK_ESCAPE && !io.WantTextInput && isDown) {
            thisWindow->bHasMouseFocus = false;
            thisWindow->bExplicitKeyboardFocus = false;
            XPLMTakeKeyboardFocus(nullptr);
        }

        // Filter out and only show any true input characters after the key events (i.e., don't send 'v' with "ctrl+v" since we added the shortcut event above instead).
        bool isAnyModifierActive = ctrl || alt || io.KeySuper || io.KeyCtrl;  // (don't check Shift!)
        if (isDown && (unsigned char)inKey >= 32 && !isAnyModifierActive)
        {
            io.AddInputCharacter((unsigned char)inKey);
        }
#endif /* IMGUI_V190_REFACTOR */
    }
}

XPLMCursorStatus
ImgWindow::HandleCursorFuncCB(
    XPLMWindowID         /*inWindowID*/,
    int                  x,
    int                  y,
    void *               inRefcon)
{
    auto *thisWindow = reinterpret_cast<ImgWindow *>(inRefcon);

    // Immovable FlightOverlay windows pass cursor events through unless the pointer
    // falls inside a registered interactive hit rect (or an active drag is captured).
    const bool isImmovableOverlay = (thisWindow->mPreferredLayer == xplm_WindowLayerFlightOverlay &&
                                     !thisWindow->bCanMove);
    if (isImmovableOverlay && thisWindow->mOverlayHitRects.empty() &&
        !thisWindow->mOverlayPointerCaptured[0] && !thisWindow->mOverlayPointerCaptured[1])
    {
        return xplm_CursorDefault;  // (fast-path ignore for passive immovable overlays)
    }

    ImGui::SetCurrentContext(thisWindow->mImGuiContext);
    ImGuiIO& io = ImGui::GetIO();

    // When X-Plane itself is unfocused in the background, another OS application owns
    // the hardware cursor (so xplm_CursorHidden has no effect on the OS pointer).
    // Always suppress ImGui's software cursor when unfocused to prevent double cursors;
    // also invalidate hover coordinates unless the window opted in via SetAllowBackgroundHover(true).
    const bool isAppForeground = IsHostAppForeground();
    if (!isAppForeground && !thisWindow->bAllowBackgroundHover) {
        thisWindow->ResetVrCursorWatchdog(false);
        thisWindow->mOverlayHoverWasInside     = false;
        thisWindow->mOverlayCursorSeenFrame    = false;
        thisWindow->mOverlayCursorMissFrames   = 0;
        thisWindow->mUnfocusedHoverActive      = false;
        thisWindow->mUnfocusedCursorSeenFrame  = false;
        thisWindow->mUnfocusedCursorMissFrames = 0;
        if (thisWindow->bUseImgCursors) {
            io.MouseDrawCursor = false;
        }
#ifdef IMGUI_V190_REFACTOR
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
        io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
        return xplm_CursorDefault;
    }

    float outX, outY;
    thisWindow->translateToImguiSpace(x, y, outX, outY);

    const bool isActiveDrag = thisWindow->IsActiveImGuiMouseDrag();

    if (isImmovableOverlay) {
        const bool inHitRect = thisWindow->IsPointInOverlayHitRects(outX, outY);
        const bool captured  = isActiveDrag || thisWindow->mOverlayPointerCaptured[0] || thisWindow->mOverlayPointerCaptured[1];
        if (!inHitRect && !captured) {
            if (thisWindow->mOverlayHoverWasInside) {
                thisWindow->mOverlayHoverWasInside   = false;
                thisWindow->mOverlayCursorSeenFrame  = false;
                thisWindow->mOverlayCursorMissFrames = 0;
                if (thisWindow->bUseImgCursors) {
                    io.MouseDrawCursor = false;
                }
#ifdef IMGUI_V190_REFACTOR
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
                io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
            }
            return xplm_CursorDefault;
        }
        thisWindow->mOverlayHoverWasInside   = true;
        thisWindow->mOverlayCursorSeenFrame  = true;
        thisWindow->mOverlayCursorMissFrames = 0;
    }

    // If coordinates fall outside the window's client bounds, release cursor (and invalidate
    // hover unless an ImGui widget drag is actively held outside the window).
    if (outX == -FLT_MAX || outY == -FLT_MAX) {
        thisWindow->ResetVrCursorWatchdog(false);
        thisWindow->mUnfocusedHoverActive      = false;
        thisWindow->mUnfocusedCursorSeenFrame  = false;
        thisWindow->mUnfocusedCursorMissFrames = 0;
        if (thisWindow->bUseImgCursors) {
            io.MouseDrawCursor = false;
        }
        if (!isActiveDrag) {
#ifdef IMGUI_V190_REFACTOR
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
            io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
        }
        return xplm_CursorDefault;
    }

    // Don't use ImGui mouse cursor handling if cursor is within special XPLM
    // self-styled resize handling regions (evaluated BEFORE AddMousePosEvent so
    // hovering the border never queues inside-window coordinates onto edge scrollbars).
    // Exception: while an ImGui widget drag is already active (e.g. dragging the right-edge
    // vertical scrollbar), never clobber MousePos with (-FLT_MAX, -FLT_MAX).
    if (!isActiveDrag && thisWindow->IsInSelfResizeBorder(x, y))
    {
        thisWindow->ResetVrCursorWatchdog(false);
        thisWindow->mUnfocusedHoverActive      = false;
        thisWindow->mUnfocusedCursorSeenFrame  = false;
        thisWindow->mUnfocusedCursorMissFrames = 0;
        // Defer to XPLM's resize cursor when inside the XPLM-managed resize grab regions:
        io.MouseDrawCursor = false;
#ifdef IMGUI_V190_REFACTOR
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
        io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
        return xplm_CursorDefault;
    }

    if (thisWindow->IsInVR()) {
        thisWindow->ResetVrCursorWatchdog(true);
    } else {
        thisWindow->mUnfocusedHoverActive      = true;
        thisWindow->mUnfocusedCursorSeenFrame  = true;
        thisWindow->mUnfocusedCursorMissFrames = 0;
    }
#ifdef IMGUI_V190_REFACTOR
    io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
    io.AddMousePosEvent(outX, outY);
#else
    io.MousePos = ImVec2(outX, outY);
#endif

    if (!thisWindow->IsEffectiveImgCursorEnabled() || !isAppForeground) {
        // Defer to XPLM's default hardware cursor when dynamic ImGui cursors are disabled
        // or when X-Plane is unfocused in the background (preventing double cursors):
        io.MouseDrawCursor = false;
        return xplm_CursorDefault;
    }
    
    // Have ImGui take over the mouse cursor for the rest:
    io.MouseDrawCursor = true;
    return xplm_CursorHidden;
}

int
ImgWindow::HandleMouseWheelFuncCB(
    XPLMWindowID         /*inWindowID*/,
    int                  x,
    int                  y,
    int                  wheel,
    int                  clicks,
    void *               inRefcon)
{
    auto *thisWindow = reinterpret_cast<ImgWindow *>(inRefcon);

    // Immovable FlightOverlay windows pass mouse-wheel events straight through unless
    // the pointer is inside a registered interactive hit rect (or actively captured).
    if (thisWindow->mPreferredLayer == xplm_WindowLayerFlightOverlay &&
        !thisWindow->bCanMove)
    {
        if (thisWindow->mOverlayHitRects.empty() &&
            !thisWindow->mOverlayPointerCaptured[0] &&
            !thisWindow->mOverlayPointerCaptured[1])
        {
            return 0;  // (fast-path ignore for passive immovable overlays)
        }
        float localX = -FLT_MAX, localY = -FLT_MAX;
        thisWindow->translateToImguiSpace(x, y, localX, localY);
        if (!thisWindow->IsPointInOverlayHitRects(localX, localY) &&
            !thisWindow->mOverlayPointerCaptured[0] &&
            !thisWindow->mOverlayPointerCaptured[1])
        {
            return 0;
        }
    }
    
    ImGui::SetCurrentContext(thisWindow->mImGuiContext);
    ImGuiIO& io = ImGui::GetIO();

    float outX, outY;
    thisWindow->translateToImguiSpace(x, y, outX, outY);
    const bool inVR = thisWindow->IsInVR();
    if (inVR && outX != -FLT_MAX && outY != -FLT_MAX) {
        thisWindow->ResetVrCursorWatchdog(true);
    }
#ifdef IMGUI_V190_REFACTOR
    io.AddMousePosEvent(outX, outY);
#else
    io.MousePos = ImVec2(outX, outY);
#endif

    if (wheel != 0 && wheel != 1) {
        return 1;
    }

    float delta = static_cast<float>(clicks);
    if (thisWindow->IsUsingVrWand()) {
        const float interval = (thisWindow->mVrWheelRepeatInterval >= 0.0f)
            ? thisWindow->mVrWheelRepeatInterval
            : sDefaultVrWheelRepeatInterval;
        if (interval > 0.0f) {
            if (clicks == 0) {
                return 1;
            }
            const int dir = (clicks > 0) ? 1 : -1;
            const float now = XPLMGetElapsedTime();
            const float lastTime = thisWindow->mLastVrWheelTime;
            // Allow 0ms instant direction reversal on the SAME axis (overshoot recovery), while
            // enforcing the shared interval across diagonal X/Y callbacks so slight diagonal
            // thumbstick pushes can never ping-pong between axes at 2x+ rate.
            const bool sameAxisReversal = (wheel == thisWindow->mLastVrWheelAxis) && (dir != thisWindow->mLastVrWheelDir);
            const bool elapsedOk        = (lastTime < 0.0f) || (now < lastTime) || ((now - lastTime) >= interval);
            if (!sameAxisReversal && !elapsedOk) {
                // Consume intermediate VR thumbstick repeat frame without leaking to cockpit
                return 1;
            }
            thisWindow->mLastVrWheelTime = now;
            thisWindow->mLastVrWheelAxis = wheel;
            thisWindow->mLastVrWheelDir  = dir;
            delta = static_cast<float>(dir);
        }
    }

    if (wheel == 0) {
        io.MouseWheel += delta;
    } else {
        io.MouseWheelH += delta;
    }
    return 1;
}

int
ImgWindow::HandleRightClickFuncCB(XPLMWindowID /* inWindowID */, int x, int y, XPLMMouseStatus inMouse, void *inRefcon)
{
    auto *thisWindow = reinterpret_cast<ImgWindow *>(inRefcon);
    
    // Immovable FlightOverlay windows pass right-clicks straight through unless the
    // pointer is inside a registered interactive hit rect (or a right-click was captured).
    if (thisWindow->mPreferredLayer == xplm_WindowLayerFlightOverlay &&
        !thisWindow->bCanMove)
    {
        if (inMouse == xplm_MouseDown) {
            if (thisWindow->mOverlayHitRects.empty()) {
                return 0;
            }
            float localX = -FLT_MAX, localY = -FLT_MAX;
            thisWindow->translateToImguiSpace(x, y, localX, localY);
            if (!thisWindow->IsPointInOverlayHitRects(localX, localY)) {
                return 0;
            }
            thisWindow->mOverlayPointerCaptured[1] = true;
        } else {
            if (!thisWindow->mOverlayPointerCaptured[1]) {
                return 0;
            }
            if (inMouse == xplm_MouseUp) {
                thisWindow->mOverlayPointerCaptured[1] = false;
            }
        }
    }
    
    return thisWindow->HandleMouseClickGeneric(x, y, inMouse, 1);
}


void
ImgWindow::BringWindowToFront ()
{
    if (!mWindowID) {
        return;
    }
    if (s_CurrentBuildingWindow != nullptr) {
        DeferSafeAction([this]() {
            if (mWindowID) {
                XPLMBringWindowToFront(mWindowID);
            }
        });
        return;
    }
    XPLMBringWindowToFront(mWindowID);
}

void
ImgWindow::NotifyHostWheelGesture (bool trackCtrl, bool trackAlt, double settleSec)
{
    const double now        = static_cast<double>(XPLMGetElapsedTime());
    const double safeSettle = (settleSec > 0.0) ? settleSec : 0.45;
    mHostWheelGestureSettleSec = safeSettle;
    mHostWheelTrackCtrl        = mHostWheelTrackCtrl || trackCtrl;
    mHostWheelTrackAlt         = mHostWheelTrackAlt  || trackAlt;
    mHostWheelGestureUntil     = now + safeSettle;
}

void
ImgWindow::SetPostBuildWheelHandler (std::function<void()> handler)
{
    if (s_CurrentBuildingWindow == this) {
        mPostBuildWheelHandler = std::move(handler);
    } else if (handler) {
        handler();
    }
}

bool
ImgWindow::IsHostGestureSuppressingTooltips () const
{
    if (mHostWheelGestureUntil <= 0.0) {
        return false;
    }
    const double now = static_cast<double>(XPLMGetElapsedTime());
    bool isLive = false;
    const XPLMKeyFlags mods = GetModifierKeys(&isLive);
    bool modHeld = false;
    if (isLive) {
        if (mHostWheelTrackCtrl && ((mods & xplm_ControlFlag) != 0))   modHeld = true;
        if (mHostWheelTrackAlt  && ((mods & xplm_OptionAltFlag) != 0)) modHeld = true;
    } else if (ImGui::GetCurrentContext() != nullptr) {
        const ImGuiIO& io = ImGui::GetIO();
        if (mHostWheelTrackCtrl && (io.KeyCtrl || io.KeySuper)) modHeld = true;
        if (mHostWheelTrackAlt  && io.KeyAlt)                   modHeld = true;
    }
    if (modHeld) {
        const double extended = now + mHostWheelGestureSettleSec;
        if (extended > mHostWheelGestureUntil) {
            mHostWheelGestureUntil = extended;
        }
        return true;
    }
    if (now < mHostWheelGestureUntil) {
        return true;
    }
    mHostWheelGestureUntil = 0.0;
    mHostWheelTrackCtrl    = false;
    mHostWheelTrackAlt     = false;
    return false;
}

void
ImgWindow::SetWindowTitle(const std::string &title)
{
    mWindowTitle = title;
    XPLMSetWindowTitle(mWindowID, mWindowTitle.c_str());
}

void
ImgWindow::SetWindowGeometryVR(int width, int height)
{
    if (!mWindowID) {
        return;
    }
    if (s_CurrentBuildingWindow != nullptr) {
        mPendingVrGeomW = width;
        mPendingVrGeomH = height;
        if (!mHasPendingVrGeom) {
            mHasPendingVrGeom = true;
            DeferSafeAction([this]() {
                if (!mHasPendingVrGeom || !mWindowID) {
                    return;
                }
                mHasPendingVrGeom = false;
                XPLMSetWindowGeometryVR(mWindowID, mPendingVrGeomW, mPendingVrGeomH);
            });
        }
        return;
    }
    mHasPendingVrGeom = false;
    XPLMSetWindowGeometryVR(mWindowID, width, height);
}

void
ImgWindow::SetVisible(bool inIsVisible)
{
    if (!mWindowID) {
        return;
    }

    // Never mutate X-Plane VR window visibility or VR positioning mode
    // synchronously inside DrawWindowCB (can crash X-Plane 12.4.x VR / Panel Graphics).
    if (s_CurrentBuildingWindow != nullptr) {
        const bool vrModeEnabled = (gVrEnabledRef != nullptr && XPLMGetDatai(gVrEnabledRef) != 0);
        if (inIsVisible ? (vrModeEnabled || IsInVR()) : IsInVR()) {
            if (!inIsVisible) {
                if (mCanvasExpanded) {
                    CollapseTransientCanvas();
                }
                mMouseBtnDown[0] = mMouseBtnDown[1] = false;
                mOverlayPointerCaptured[0] = mOverlayPointerCaptured[1] = false;
                mOverlayHoverWasInside     = false;
                mOverlayCursorSeenFrame    = false;
                mOverlayCursorMissFrames   = 0;
                mUnfocusedHoverActive      = false;
                mUnfocusedCursorSeenFrame  = false;
                mUnfocusedCursorMissFrames = 0;
                ResetVrCursorWatchdog(false);
                ResetVrWheelGate();
            }
            const bool alreadyScheduled = (mPendingVrVisible >= 0);
            mPendingVrVisible = inIsVisible ? 1 : 0;
            if (!alreadyScheduled) {
                DeferSafeAction([this]() {
                    const int desired = mPendingVrVisible;
                    mPendingVrVisible = -1;
                    if (desired >= 0 && mWindowID) {
                        SetVisible(desired != 0);
                    }
                });
            }
            return;
        }
    }

    // Synchronous path (outside DrawWindowCB, or 2D): cancel any stale deferred VR visibility.
    mPendingVrVisible = -1;

    if (inIsVisible)
        moveForVR();
    if (GetVisible() == inIsVisible) {
        // if the state is already correct, no-op.
        return;
    }
    if (inIsVisible) {
        if (!onShow()) {
            // chance to early abort.
            return;
        }
    } else {
        if (mCanvasExpanded) {
            CollapseTransientCanvas();
        }
        // Invalidate mouse cursor and position when hiding window
        mMouseBtnDown[0] = mMouseBtnDown[1] = false;
        mOverlayPointerCaptured[0] = mOverlayPointerCaptured[1] = false;
        mOverlayHoverWasInside     = false;
        mOverlayCursorSeenFrame    = false;
        mOverlayCursorMissFrames   = 0;
        mUnfocusedHoverActive      = false;
        mUnfocusedCursorSeenFrame  = false;
        mUnfocusedCursorMissFrames = 0;
        ResetVrCursorWatchdog(false);
        ResetVrWheelGate();
        ImGuiContext* prevContext = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(mImGuiContext);
        ImGuiIO& io = ImGui::GetIO();
        if (bUseImgCursors) {
            io.MouseDrawCursor = false;
        }
#ifdef IMGUI_V190_REFACTOR
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
        io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
        if (prevContext && prevContext != mImGuiContext) {
            ImGui::SetCurrentContext(prevContext);
        }
    }
    XPLMSetWindowIsVisible(mWindowID, inIsVisible);
}

void
ImgWindow::moveForVR()
{
    if (!mWindowID) {
        return;
    }
    // Never invoke XPLMSetWindowPositioningMode() synchronously inside DrawWindowCB.
    if (s_CurrentBuildingWindow != nullptr) {
        DeferSafeAction([this]() { moveForVR(); });
        return;
    }
    // if we're trying to display the window, check the state of the VR flag
    // - if we're VR enabled, explicitly move the window to the VR world.
    if (gVrEnabledRef != nullptr && XPLMGetDatai(gVrEnabledRef)) {
        if (!IsInVR()) {
            if (IsInsideSim()) {
                if (mDockState != WindowDockState::Floating) {
                    ExitDockForNonInSimMode();
                }
                int l = 0, t = 0, r = 0, b = 0;
                GetRestingWindowGeometry(l, t, r, b);
                if (r > l && t > b) {
                    mHasSavedPreVrGeom = true;
                    mSavedPreVrLeft    = l;
                    mSavedPreVrTop     = t;
                    mSavedPreVrRight   = r;
                    mSavedPreVrBottom  = b;
                }
            }
            XPLMSetWindowPositioningMode(mWindowID, xplm_WindowVR, 0);
        }
    } else {
        if (IsInVR()) {
            // 1. Capture current VR dimensions BEFORE leaving VR.
            int vrW = 0, vrH = 0;
            GetWindowGeometryVR(vrW, vrH);

            // 2. Return to free 2D floating positioning (never pass mPreferredLayer,
            //    which is an XPLMWindowLayer and collides with xplm_WindowCenterOnMonitor).
            XPLMSetWindowPositioningMode(mWindowID, xplm_WindowPositionFree, -1);

            // 3. Re-apply a guaranteed on-screen 2D geometry so X-Plane's stale/invalid
            //    2D boxel coordinates never leave the window off-screen.
            const int topMargin = GetEffectiveTopMargin();
            int l = 0, t = 0, r = 0, b = 0;
            if (mHasSavedPreVrGeom) {
                const int w = (vrW > 0) ? vrW : (mSavedPreVrRight - mSavedPreVrLeft);
                const int h = (vrH > 0) ? vrH : (mSavedPreVrTop - mSavedPreVrBottom);
                l = mSavedPreVrLeft;
                t = mSavedPreVrTop;
                r = l + w;
                b = t - h;
            } else {
                const int w = (vrW > 0) ? vrW : (std::max)(minWidth, 400);
                const int h = (vrH > 0) ? vrH : (std::max)(minHeight, 300);
                int mL = 0, mT = 0, mR = 0, mB = 0;
                GetMainMonitorBoundsGlobal(&mL, &mT, &mR, &mB);
                const int effTop = mT - topMargin;
                l = mL + ((mR - mL) - w) / 2;
                t = mB + ((effTop - mB) + h) / 2;
                r = l + w;
                b = t - h;
            }

            ClampGeometryToScreen(l, t, r, b, minWidth, minHeight, maxWidth, maxHeight, topMargin);
            SetWindowGeometry(l, t, r, b);
            if (mHasSavedDockIntent) {
                RestoreDockIntentIfSaved();
            }
        }
    }
}

bool
ImgWindow::IsUsingVrMouse() const
{
    return IsInVR() && (gVrUsing3dMouseRef != nullptr) && (XPLMGetDatai(gVrUsing3dMouseRef) != 0);
}

bool
ImgWindow::IsUsingVrWand() const
{
    return IsInVR() && !IsUsingVrMouse();
}

bool
ImgWindow::GetVisible() const
{
    return XPLMGetWindowIsVisible(mWindowID) != 0;
}

bool
ImgWindow::IsUsingPanelGraphics () const
{
#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
    return ImgPanelGraphics::IsAvailable();
#else
    return false;
#endif
}

bool
ImgWindow::onShow()
{
    return true;
}

void
ImgWindow::SetWindowDragArea (int left, int top, int right, int bottom)
{
    dragLeft    = left;
    dragTop     = top;
    dragRight   = right;
    dragBottom  = bottom;
}

void
ImgWindow::ClearWindowDragArea ()
{
    dragLeft = dragTop = dragRight = dragBottom = -1;
}

void
ImgWindow::SetOverlayInteractiveHitRects(const std::vector<OverlayHitRect>& rects)
{
    mOverlayHitRects = rects;
    if (mOverlayHitRects.empty() && mOverlayHoverWasInside) {
        mOverlayHoverWasInside   = false;
        mOverlayCursorSeenFrame  = false;
        mOverlayCursorMissFrames = 0;
        if (mImGuiContext) {
            ImGuiContext* prevCtx = ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(mImGuiContext);
            ImGuiIO& io = ImGui::GetIO();
            if (bUseImgCursors) {
                io.MouseDrawCursor = false;
            }
#ifdef IMGUI_V190_REFACTOR
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
#else
            io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
#endif
            ImGui::SetCurrentContext(prevCtx);
        }
    }
}

void
ImgWindow::ClearOverlayInteractiveHitRects()
{
    if (!mOverlayHitRects.empty() || mOverlayHoverWasInside) {
        SetOverlayInteractiveHitRects(std::vector<OverlayHitRect>{});
    }
}

bool
ImgWindow::IsPointInOverlayHitRects(float localX, float localY) const
{
    if (localX == -FLT_MAX || localY == -FLT_MAX) {
        return false;
    }
    for (const OverlayHitRect& r : mOverlayHitRects) {
        if (r.x1 > r.x0 && r.y1 > r.y0 &&
            localX >= r.x0 && localX <= r.x1 &&
            localY >= r.y0 && localY <= r.y1)
        {
            return true;
        }
    }
    return false;
}

bool
ImgWindow::HasWindowDragArea (int* pL, int* pT,
                              int* pR, int* pB) const
{
    // return definition if requested
    if (pL) *pL = dragLeft;
    if (pT) *pT = dragTop;
    if (pR) *pR = dragRight;
    if (pB) *pB = dragBottom;
    
    // is a valid drag area defined?
    return
        dragLeft  >= 0          && dragTop    >= 0 &&
        dragRight >  dragLeft   && dragBottom >= dragTop;
}

bool
ImgWindow::IsInsideWindowDragArea (int x, int y) const
{
    // values outside the window aren't valid
    if (x == -FLT_MAX || y == -FLT_MAX)
        return false;
    
    // is a drag area defined in the first place?
    if (!HasWindowDragArea())
        return false;

    // Phase-2 RFC Section 3.7 Invariant: map drag area to the resting strip's
    // local offset inside a transiently expanded canvas (never (0, 0) of outer margin).
    const int effX = mCanvasExpanded ? (x - mCanvasPadLeft) : x;
    const int effY = mCanvasExpanded ? (y - mCanvasPadTop)  : y;

    // inside the defined drag area?
    return
        dragLeft <= effX && effX <= dragRight &&
        dragTop  <= effY && effY <= dragBottom;
}

bool
ImgWindow::RequestTransientCanvasExpansion(int padLeft, int padTop, int padRight, int padBottom)
{
    if (!mWindowID || !IsInsideSim() || mPreferredLayer == xplm_WindowLayerFlightOverlay) {
        return false;
    }

    const int reqL = (padLeft   > 0) ? padLeft   : 0;
    const int reqT = (padTop    > 0) ? padTop    : 0;
    const int reqR = (padRight  > 0) ? padRight  : 0;
    const int reqB = (padBottom > 0) ? padBottom : 0;

    if (reqL == 0 && reqT == 0 && reqR == 0 && reqB == 0) {
        CollapseTransientCanvas();
        return false;
    }

    // Capture resting geometry once on initial expansion; subsequent pad updates
    // re-anchor around the exact saved resting rect with zero cumulative drift.
    if (!mCanvasExpanded) {
        XPLMGetWindowGeometry(mWindowID, &mRestL, &mRestT, &mRestR, &mRestB);
        if (mRestR <= mRestL || mRestT <= mRestB) {
            return false;
        }
    }

    // Clamp expansion cleanly to global screen bounds so XPLM never clips or shoves us.
    int scrL = 0, scrT = 0, scrR = 0, scrB = 0;
    XPLMGetScreenBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    int effL = reqL, effT = reqT, effR = reqR, effB = reqB;
    if (scrR > scrL && scrT > scrB) {
        int maxTopBound = scrT;
        int monL = 0, monT = 0, monR = 0, monB = 0;
        GetMainMonitorBoundsGlobal(&monL, &monT, &monR, &monB);
        if (monR > monL && monT > monB &&
            mRestL >= monL && mRestR <= monR && mRestB >= monB && mRestT <= monT)
        {
            const int barH = GetTopMenuBarMargin();
            if (barH > 0) {
                maxTopBound = (std::min)(maxTopBound, monT - barH);
            }
        }
        effL = (std::min)(effL, (std::max)(0, mRestL - scrL));
        effR = (std::min)(effR, (std::max)(0, scrR - mRestR));
        effT = (std::min)(effT, (std::max)(0, maxTopBound - mRestT));
        effB = (std::min)(effB, (std::max)(0, mRestB - scrB));
    }

    if (effL == 0 && effT == 0 && effR == 0 && effB == 0) {
        CollapseTransientCanvas();
        return false;
    }

    if (mCanvasExpanded &&
        effL == mCanvasPadLeft && effT == mCanvasPadTop &&
        effR == mCanvasPadRight && effB == mCanvasPadBottom)
    {
        return true;
    }

    const int expL = mRestL - effL;
    const int expT = mRestT + effT;
    const int expR = mRestR + effR;
    const int expB = mRestB - effB;
    const int expW = expR - expL;
    const int expH = expT - expB;

    mCanvasExpanded  = true;
    mCanvasPadLeft   = effL;
    mCanvasPadTop    = effT;
    mCanvasPadRight  = effR;
    mCanvasPadBottom = effB;

    // Temporarily widen XPLM resizing limits (without mutating ImgWindow::maxWidth/maxHeight)
    // so fixed-size widgets / 1-line strips can expand transiently without XPLM clamping.
    const int tempMaxW = (maxWidth  > 0 && maxWidth  < expW) ? expW : maxWidth;
    const int tempMaxH = (maxHeight > 0 && maxHeight < expH) ? expH : maxHeight;
    XPLMSetWindowResizingLimits(mWindowID, minWidth, minHeight, tempMaxW, tempMaxH);
    XPLMSetWindowGeometry(mWindowID, expL, expT, expR, expB);
    return true;
}

void
ImgWindow::CollapseTransientCanvas()
{
    if (!mCanvasExpanded) {
        return;
    }
    const int restL = mRestL;
    const int restT = mRestT;
    const int restR = mRestR;
    const int restB = mRestB;

    mCanvasExpanded  = false;
    mCanvasPadLeft   = 0;
    mCanvasPadTop    = 0;
    mCanvasPadRight  = 0;
    mCanvasPadBottom = 0;

    if (mWindowID) {
        XPLMSetWindowResizingLimits(mWindowID, minWidth, minHeight, maxWidth, maxHeight);
        if (IsInsideSim() && restR > restL && restT > restB) {
            XPLMSetWindowGeometry(mWindowID, restL, restT, restR, restB);
            SyncLastAppliedGeometry(2);
        }
    }
}

void
ImgWindow::GetRestingWindowGeometry(int& left, int& top, int& right, int& bottom) const
{
    if (mDockState != WindowDockState::Floating && mHasPreDockGeom &&
        mPreDockGeom.Width() > 0 && mPreDockGeom.Height() > 0)
    {
        left   = mPreDockGeom.left;
        top    = mPreDockGeom.top;
        right  = mPreDockGeom.right;
        bottom = mPreDockGeom.bottom;
        return;
    }
    if (mCanvasExpanded && mRestR > mRestL && mRestT > mRestB) {
        left   = mRestL;
        top    = mRestT;
        right  = mRestR;
        bottom = mRestB;
        return;
    }
    GetWindowGeometry(left, top, right, bottom);
}

// ============================================================================
// Monitor-Edge Docking Implementation (Edge-Docking-RFC.md)
// ============================================================================

std::vector<MonitorBounds>
ImgWindow::GetAllMonitorsGlobal()
{
    std::vector<MonitorBounds> out;
    const std::vector<GlobalMonitorInfo> raw = QueryGlobalMonitors();
    out.reserve(raw.size());
    for (const auto& m : raw) {
        MonitorBounds mb;
        mb.index  = m.index;
        mb.left   = m.l;
        mb.top    = m.t;
        mb.right  = m.r;
        mb.bottom = m.b;
        mb.isMain = m.isMain;
        out.push_back(mb);
    }
    if (out.empty()) {
        int l = 0, t = 0, r = 0, b = 0;
        XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
        if (r > l && t > b) {
            MonitorBounds mb;
            mb.index  = 0;
            mb.left   = l;
            mb.top    = t;
            mb.right  = r;
            mb.bottom = b;
            mb.isMain = true;
            out.push_back(mb);
        }
    }
    return out;
}

bool
ImgWindow::IsTrueOuterEdge(
    const std::vector<MonitorBounds>& monitors,
    int monitorIndex,
    DockEdge edge,
    int coordAlongEdge,
    int seamTol)
{
    if (edge == DockEdge::None || monitors.empty()) {
        return false;
    }
    const MonitorBounds* target = nullptr;
    for (const auto& m : monitors) {
        if (m.index == monitorIndex) {
            target = &m;
            break;
        }
    }
    if (!target) {
        return false;
    }

    for (const auto& other : monitors) {
        if (&other == target) {
            continue;
        }
        switch (edge) {
            case DockEdge::Right:
                if (other.left <= target->right + seamTol &&
                    other.right > target->right &&
                    coordAlongEdge >= other.bottom &&
                    coordAlongEdge <= other.top)
                {
                    return false;
                }
                break;
            case DockEdge::Left:
                if (other.right >= target->left - seamTol &&
                    other.left < target->left &&
                    coordAlongEdge >= other.bottom &&
                    coordAlongEdge <= other.top)
                {
                    return false;
                }
                break;
            case DockEdge::Top:
                if (other.bottom <= target->top + seamTol &&
                    other.top > target->top &&
                    coordAlongEdge >= other.left &&
                    coordAlongEdge <= other.right)
                {
                    return false;
                }
                break;
            case DockEdge::Bottom:
                if (other.top >= target->bottom - seamTol &&
                    other.bottom < target->bottom &&
                    coordAlongEdge >= other.left &&
                    coordAlongEdge <= other.right)
                {
                    return false;
                }
                break;
            case DockEdge::None:
                return false;
        }
    }
    return true;
}

namespace {
static WindowGeometry BuildDockEdgeRect(
    const MonitorBounds& mon,
    DockEdge edge,
    float edgeFraction,
    int thickness,
    int length,
    int mainTopMargin)
{
    const float frac = ImClamp(edgeFraction, 0.0f, 1.0f);
    const int effTop = mon.isMain ? (mon.top - (std::max)(0, mainTopMargin)) : mon.top;
    const int effH   = (std::max)(1, effTop - mon.bottom);
    const int effW   = (std::max)(1, mon.right - mon.left);
    const int thick  = (std::max)(4, thickness);

    if (edge == DockEdge::Left || edge == DockEdge::Right) {
        const int len = (std::min)(effH, (std::max)(24, length));
        // frac 0.0 = top, 1.0 = bottom
        const int centerY = effTop - static_cast<int>(std::round(frac * static_cast<float>(effH)));
        int t = centerY + len / 2;
        int b = t - len;
        if (t > effTop)     { t = effTop;     b = t - len; }
        if (b < mon.bottom) { b = mon.bottom; t = b + len; }
        if (edge == DockEdge::Left) {
            return WindowGeometry(mon.left, t, (std::min)(mon.right, mon.left + thick), b);
        }
        return WindowGeometry((std::max)(mon.left, mon.right - thick), t, mon.right, b);
    } else {
        const int len = (std::min)(effW, (std::max)(24, length));
        // frac 0.0 = left, 1.0 = right
        const int centerX = mon.left + static_cast<int>(std::round(frac * static_cast<float>(effW)));
        int l = centerX - len / 2;
        int r = l + len;
        if (l < mon.left)  { l = mon.left;  r = l + len; }
        if (r > mon.right) { r = mon.right; l = r - len; }
        if (edge == DockEdge::Top) {
            return WindowGeometry(l, effTop, r, (std::max)(mon.bottom, effTop - thick));
        }
        return WindowGeometry(l, (std::min)(effTop, mon.bottom + thick), r, mon.bottom);
    }
}
} // namespace

DockTarget
ImgWindow::FindNearestOuterDockEdge(
    const std::vector<MonitorBounds>& monitors,
    int globalX, int globalY,
    int snapMargin,
    bool allowMainTopAutoHide,
    int tabThickness,
    int tabLength,
    int mainTopMargin)
{
    DockTarget best{};
    if (monitors.empty()) {
        return best;
    }
    const int margin = (std::max)(1, snapMargin);
    const int topMar = (mainTopMargin >= 0) ? mainTopMargin : (IsSimulatorFullScreen() ? GetTopMenuBarMargin() : 0);

    // Find monitor containing (or closest to) globalX, globalY
    const MonitorBounds* mon = nullptr;
    long long bestDistSq = -1;
    for (const auto& m : monitors) {
        const long long dx = (globalX < m.left)   ? (m.left - globalX)   : ((globalX > m.right) ? (globalX - m.right) : 0);
        const long long dy = (globalY < m.bottom) ? (m.bottom - globalY) : ((globalY > m.top)   ? (globalY - m.top)   : 0);
        const long long d2 = dx * dx + dy * dy;
        if (!mon || d2 < bestDistSq) {
            mon = &m;
            bestDistSq = d2;
        }
    }
    if (!mon || bestDistSq > static_cast<long long>(margin) * static_cast<long long>(margin)) {
        return best;
    }

    const int effTop = mon->isMain ? (mon->top - topMar) : mon->top;
    const int effH   = (std::max)(1, effTop - mon->bottom);
    const int effW   = (std::max)(1, mon->right - mon->left);

    struct Cand { DockEdge edge; int dist; int coordAlong; float frac; };
    const int clampedY = ImClamp(globalY, mon->bottom, effTop);
    const int clampedX = ImClamp(globalX, mon->left, mon->right);
    const float fracY  = ImClamp(static_cast<float>(effTop - clampedY) / static_cast<float>(effH), 0.0f, 1.0f);
    const float fracX  = ImClamp(static_cast<float>(clampedX - mon->left) / static_cast<float>(effW), 0.0f, 1.0f);

    const Cand cands[4] = {
        { DockEdge::Left,   std::abs(globalX - mon->left),   clampedY, fracY },
        { DockEdge::Right,  std::abs(mon->right - globalX),  clampedY, fracY },
        { DockEdge::Top,    std::abs(effTop - globalY),      clampedX, fracX },
        { DockEdge::Bottom, std::abs(globalY - mon->bottom), clampedX, fracX }
    };

    int bestDist = margin + 1;
    for (int i = 0; i < 4; ++i) {
        const Cand& c = cands[i];
        if (c.dist > margin || c.dist >= bestDist) {
            continue;
        }
        // Main-Monitor top menu-bar protection for AutoHideUntilHover
        if (c.edge == DockEdge::Top && mon->isMain && topMar > 0 && !allowMainTopAutoHide) {
            continue;
        }
        if (!IsTrueOuterEdge(monitors, mon->index, c.edge, c.coordAlong)) {
            continue;
        }
        bestDist          = c.dist;
        best.valid        = true;
        best.edge         = c.edge;
        best.monitorIndex = mon->index;
        best.edgeFraction = c.frac;
        best.previewRect  = BuildDockEdgeRect(*mon, c.edge, c.frac, tabThickness, tabLength, topMar);
    }

    return best;
}

DockTarget
ImgWindow::FindNearestOuterDockEdge(
    int globalX, int globalY,
    int snapMargin,
    bool allowMainTopAutoHide,
    int tabThickness,
    int tabLength)
{
    return FindNearestOuterDockEdge(
        GetAllMonitorsGlobal(),
        globalX, globalY,
        snapMargin,
        allowMainTopAutoHide,
        tabThickness, tabLength,
        IsSimulatorFullScreen() ? GetTopMenuBarMargin() : 0);
}

void
ImgWindow::SetDockConfig(const DockConfig& cfg)
{
    const bool wasDocked = (mDockState != WindowDockState::Floating);
    const bool prefsChanged =
        (cfg.visibility != mDockConfig.visibility) ||
        (cfg.expand_mode != mDockConfig.expand_mode) ||
        (cfg.dockable != mDockConfig.dockable);
    mDockConfig = cfg;
    if (!mDockConfig.dockable && wasDocked) {
        UndockToFloating();
        return;
    }
    if (mDockState == WindowDockState::Docked && mDockedEdge != DockEdge::None) {
        // Re-apply tab/sensor strip geometry for updated visibility/dimensions
        const std::vector<MonitorBounds> mons = GetAllMonitorsGlobal();
        const MonitorBounds* mon = nullptr;
        for (const auto& m : mons) {
            if (m.index == mDockedMonitorIndex) { mon = &m; break; }
        }
        if (!mon && !mons.empty()) mon = &mons[0];
        if (mon && mWindowID) {
            bool useSensor = false;
            const WindowGeometry rect = ComputeDockedTabRect(*mon, mDockedEdge, mDockedEdgeFraction, useSensor);
            const int tw = rect.Width();
            const int th = rect.Height();
            const int tmpMinW = (std::min)(minWidth, tw);
            const int tmpMinH = (std::min)(minHeight, th);
            const int tmpMaxW = (maxWidth > 0 && maxWidth < tw) ? tw : maxWidth;
            const int tmpMaxH = (maxHeight > 0 && maxHeight < th) ? th : maxHeight;
            XPLMSetWindowResizingLimits(mWindowID, tmpMinW, tmpMinH, tmpMaxW, tmpMaxH);
            SetWindowGeometry(rect.left, rect.top, rect.right, rect.bottom);
            SyncLastAppliedGeometry(2);
        }
    }
    if (prefsChanged && mDockConfig.dockable) {
        MarkUserStateDirty();
    }
}

WindowGeometry
ImgWindow::ComputeDockedTabRect(
    const MonitorBounds& mon,
    DockEdge edge,
    float edgeFraction,
    bool& outUseSensorStrip) const
{
    const int topMar = IsSimulatorFullScreen() ? GetTopMenuBarMargin() : 0;
    // Main-Monitor top menu-bar protection: never place an invisible AutoHide sensor
    // inside X-Plane's top menu bar trigger zone (fall back to AlwaysShowTab below bar).
    const bool blockAutoHideTop = (edge == DockEdge::Top && mon.isMain && topMar > 0);
    outUseSensorStrip = (mDockConfig.visibility == DockVisibility::AutoHideUntilHover) && !blockAutoHideTop;
    const int thickness = outUseSensorStrip ? (std::max)(4, mDockConfig.sensor_thickness)
                                            : (std::max)(16, mDockConfig.tab_thickness);
    const int length    = (std::max)(32, mDockConfig.tab_length);
    return BuildDockEdgeRect(mon, edge, edgeFraction, thickness, length, topMar);
}

WindowGeometry
ImgWindow::ComputePeekExpandedRect(
    const MonitorBounds& mon,
    DockEdge edge,
    float edgeFraction,
    int targetW,
    int targetH) const
{
    const int topMar = IsSimulatorFullScreen() ? GetTopMenuBarMargin() : 0;
    const int effTop = mon.isMain ? (mon.top - topMar) : mon.top;
    const int effH   = (std::max)(1, effTop - mon.bottom);
    const int effW   = (std::max)(1, mon.right - mon.left);
    const int w      = (std::min)(effW, (std::max)(64, targetW));
    const int h      = (std::min)(effH, (std::max)(48, targetH));
    const float frac = ImClamp(edgeFraction, 0.0f, 1.0f);

    if (edge == DockEdge::Left || edge == DockEdge::Right) {
        const int centerY = effTop - static_cast<int>(std::round(frac * static_cast<float>(effH)));
        int t = centerY + h / 2;
        int b = t - h;
        if (t > effTop)     { t = effTop;     b = t - h; }
        if (b < mon.bottom) { b = mon.bottom; t = b + h; }
        if (edge == DockEdge::Left) {
            return WindowGeometry(mon.left, t, mon.left + w, b);
        }
        return WindowGeometry(mon.right - w, t, mon.right, b);
    } else {
        const int centerX = mon.left + static_cast<int>(std::round(frac * static_cast<float>(effW)));
        int l = centerX - w / 2;
        int r = l + w;
        if (l < mon.left)  { l = mon.left;  r = l + w; }
        if (r > mon.right) { r = mon.right; l = r - w; }
        if (edge == DockEdge::Top) {
            return WindowGeometry(l, effTop, r, effTop - h);
        }
        return WindowGeometry(l, mon.bottom + h, r, mon.bottom);
    }
}

bool
ImgWindow::DockToEdge(DockEdge edge, float edgeFraction, int monitorIndex)
{
    if (!mWindowID || !IsInsideSim() || mPreferredLayer == xplm_WindowLayerFlightOverlay ||
        edge == DockEdge::None)
    {
        return false;
    }

    const std::vector<MonitorBounds> mons = GetAllMonitorsGlobal();
    if (mons.empty()) {
        return false;
    }

    // Resolve target monitor
    const MonitorBounds* mon = nullptr;
    if (monitorIndex >= 0) {
        for (const auto& m : mons) {
            if (m.index == monitorIndex) { mon = &m; break; }
        }
    }
    if (!mon) {
        int wl = 0, wt = 0, wr = 0, wb = 0;
        GetRestingWindowGeometry(wl, wt, wr, wb);
        const int cx = (wl + wr) / 2;
        const int cy = (wb + wt) / 2;
        long long bestD2 = -1;
        for (const auto& m : mons) {
            const long long dx = (cx < m.left)   ? (m.left - cx)   : ((cx > m.right) ? (cx - m.right) : 0);
            const long long dy = (cy < m.bottom) ? (m.bottom - cy) : ((cy > m.top)   ? (cy - m.top)   : 0);
            const long long d2 = dx * dx + dy * dy;
            if (!mon || d2 < bestD2) {
                mon = &m;
                bestD2 = d2;
            }
        }
    }
    if (!mon) {
        return false;
    }

    if (mCanvasExpanded) {
        CollapseTransientCanvas();
    }

    const WindowDockState oldState = mDockState;
    if (oldState == WindowDockState::Floating) {
        if (!mHasPreDockGeom) {
            int rl = 0, rt = 0, rr = 0, rb = 0;
            GetRestingWindowGeometry(rl, rt, rr, rb);
            if (rr > rl && rt > rb) {
                mPreDockGeom    = WindowGeometry(rl, rt, rr, rb);
                mHasPreDockGeom = true;
            }
        }
        mPreDockAnchor              = mWindowAnchor;
        mPreDockAllowUnfocusedHover = bAllowUnfocusedHover;
    }

    mDockedEdge         = edge;
    mDockedMonitorIndex = mon->index;
    mDockedEdgeFraction = ImClamp(edgeFraction, 0.0f, 1.0f);
    mDockState              = WindowDockState::Docked;
    mDockUnhoverTimer       = 0.0f;
    mDockWaitForHoverLeave  = true;
    mHasSavedDockIntent     = false;

    // Enable occlusion-safe unfocused hover while docked so hover-to-peek wakes reliably
    bAllowUnfocusedHover = true;

    bool useSensor = false;
    const WindowGeometry rect = ComputeDockedTabRect(*mon, mDockedEdge, mDockedEdgeFraction, useSensor);
    const int tw = rect.Width();
    const int th = rect.Height();
    const int tmpMinW = (std::min)(minWidth, tw);
    const int tmpMinH = (std::min)(minHeight, th);
    const int tmpMaxW = (maxWidth > 0 && maxWidth < tw) ? tw : maxWidth;
    const int tmpMaxH = (maxHeight > 0 && maxHeight < th) ? th : maxHeight;
    XPLMSetWindowResizingLimits(mWindowID, tmpMinW, tmpMinH, tmpMaxW, tmpMaxH);
    SetWindowGeometry(rect.left, rect.top, rect.right, rect.bottom);
    SyncLastAppliedGeometry(2);

    if (oldState != WindowDockState::Docked) {
        onDockStateChanged(oldState, WindowDockState::Docked);
    }
    MarkUserStateDirty();
    return true;
}

bool
ImgWindow::ExpandDockedPeek()
{
    if (!mWindowID || !IsInsideSim() || mDockState != WindowDockState::Docked ||
        mDockedEdge == DockEdge::None)
    {
        return false;
    }

    const std::vector<MonitorBounds> mons = GetAllMonitorsGlobal();
    const MonitorBounds* mon = nullptr;
    for (const auto& m : mons) {
        if (m.index == mDockedMonitorIndex) { mon = &m; break; }
    }
    if (!mon && !mons.empty()) mon = &mons[0];
    if (!mon) return false;

    const int targetW = (mHasPreDockGeom && mPreDockGeom.Width()  > 0) ? mPreDockGeom.Width()  : (std::max)(minWidth, 360);
    const int targetH = (mHasPreDockGeom && mPreDockGeom.Height() > 0) ? mPreDockGeom.Height() : (std::max)(minHeight, 260);
    const WindowGeometry peekRect = ComputePeekExpandedRect(*mon, mDockedEdge, mDockedEdgeFraction, targetW, targetH);

    // Set edge-aligned anchor while peeked so in-drawer zoom/resize stays flush to the bezel
    switch (mDockedEdge) {
        case DockEdge::Left:   mWindowAnchor = WindowAnchor::CenterLeft();   break;
        case DockEdge::Right:  mWindowAnchor = WindowAnchor::CenterRight();  break;
        case DockEdge::Top:    mWindowAnchor = WindowAnchor::TopCenter();    break;
        case DockEdge::Bottom: mWindowAnchor = WindowAnchor::BottomCenter(); break;
        case DockEdge::None:   break;
    }

    mDockState        = WindowDockState::PeekExpanded;
    mDockUnhoverTimer = 0.0f;

    XPLMSetWindowResizingLimits(mWindowID, minWidth, minHeight, maxWidth, maxHeight);
    SetWindowGeometry(peekRect.left, peekRect.top, peekRect.right, peekRect.bottom);
    SyncLastAppliedGeometry(2);
    BringWindowToFront();

    onDockStateChanged(WindowDockState::Docked, WindowDockState::PeekExpanded);
    return true;
}

bool
ImgWindow::CollapseDockedPeek()
{
    if (!mWindowID || mDockState != WindowDockState::PeekExpanded) {
        return false;
    }
    if (mCanvasExpanded) {
        CollapseTransientCanvas();
    }
    const std::vector<MonitorBounds> mons = GetAllMonitorsGlobal();
    const MonitorBounds* mon = nullptr;
    for (const auto& m : mons) {
        if (m.index == mDockedMonitorIndex) { mon = &m; break; }
    }
    if (!mon && !mons.empty()) mon = &mons[0];
    if (!mon) {
        return UndockToFloating();
    }

    mDockState             = WindowDockState::Docked;
    mDockUnhoverTimer      = 0.0f;
    mDockWaitForHoverLeave = false;

    bool useSensor = false;
    const WindowGeometry rect = ComputeDockedTabRect(*mon, mDockedEdge, mDockedEdgeFraction, useSensor);
    const int tw = rect.Width();
    const int th = rect.Height();
    const int tmpMinW = (std::min)(minWidth, tw);
    const int tmpMinH = (std::min)(minHeight, th);
    const int tmpMaxW = (maxWidth > 0 && maxWidth < tw) ? tw : maxWidth;
    const int tmpMaxH = (maxHeight > 0 && maxHeight < th) ? th : maxHeight;
    XPLMSetWindowResizingLimits(mWindowID, tmpMinW, tmpMinH, tmpMaxW, tmpMaxH);
    SetWindowGeometry(rect.left, rect.top, rect.right, rect.bottom);
    SyncLastAppliedGeometry(2);

    onDockStateChanged(WindowDockState::PeekExpanded, WindowDockState::Docked);
    return true;
}

bool
ImgWindow::UndockToFloating()
{
    if (mDockState == WindowDockState::Floating) {
        return false;
    }
    if (mCanvasExpanded) {
        CollapseTransientCanvas();
    }

    const WindowDockState oldState = mDockState;
    mDockState           = WindowDockState::Floating;
    mDockedEdge          = DockEdge::None;
    mDockedMonitorIndex  = -1;
    mDockUnhoverTimer    = 0.0f;
    mHasSavedDockIntent  = false;
    mWindowAnchor        = mPreDockAnchor;
    bAllowUnfocusedHover = mPreDockAllowUnfocusedHover;

    if (mWindowID) {
        XPLMSetWindowResizingLimits(mWindowID, minWidth, minHeight, maxWidth, maxHeight);
        if (IsInsideSim() && mHasPreDockGeom && mPreDockGeom.Width() > 0 && mPreDockGeom.Height() > 0) {
            const WindowGeometry safe = WindowGeometry::Sanitize(
                mPreDockGeom.left, mPreDockGeom.top, mPreDockGeom.right, mPreDockGeom.bottom,
                mPreDockGeom.Width(), mPreDockGeom.Height(),
                40, WindowSanitizeMode::KeepVisibleMargin, mDecoration);
            SetWindowGeometry(safe.left, safe.top, safe.right, safe.bottom);
            SyncLastAppliedGeometry(2);
        }
    }
    mHasPreDockGeom = false;

    onDockStateChanged(oldState, WindowDockState::Floating);
    MarkUserStateDirty();
    return true;
}

void
ImgWindow::UpdateDockDragDwell(int globalMouseX, int globalMouseY)
{
    const bool allowMainTop = (mDockConfig.visibility != DockVisibility::AutoHideUntilHover);
    const DockTarget cand = FindNearestOuterDockEdge(
        globalMouseX, globalMouseY,
        mDockConfig.drag_snap_margin,
        allowMainTop,
        mDockConfig.tab_thickness,
        mDockConfig.tab_length);

    if (!cand.valid) {
        ResetDockDragDwell();
        return;
    }

    const float now = XPLMGetElapsedTime();
    const bool sameEdge = (cand.edge == mDockDragDwellEdge && cand.monitorIndex == mDockDragDwellMonIdx);
    const bool lowVel   = (std::abs(globalMouseX - mDockDragDwellX) <= 3 &&
                           std::abs(globalMouseY - mDockDragDwellY) <= 3);

    if (!sameEdge || mDockDragDwellStart < 0.0f) {
        mDockDragDwellStart    = now;
        mDockDragDwellX        = globalMouseX;
        mDockDragDwellY        = globalMouseY;
        mDockDragDwellEdge     = cand.edge;
        mDockDragDwellMonIdx   = cand.monitorIndex;
        mDockDragPreviewActive = false;
        mDockDragPreviewTarget = DockTarget{};
        return;
    }

    if (!lowVel) {
        // Still along the same edge, moving rapidly: reset dwell start unless already armed
        mDockDragDwellX = globalMouseX;
        mDockDragDwellY = globalMouseY;
        if (mDockDragPreviewActive) {
            mDockDragPreviewTarget = cand;
        } else {
            mDockDragDwellStart = now;
        }
        return;
    }

    if ((now - mDockDragDwellStart) >= mDockConfig.drag_dwell_sec) {
        mDockDragPreviewActive = true;
        mDockDragPreviewTarget = cand;
    }
}

void
ImgWindow::ResetDockDragDwell()
{
    mDockDragPreviewActive = false;
    mDockDragPreviewTarget = DockTarget{};
    mDockDragDwellStart    = -1.0f;
    mDockDragDwellEdge     = DockEdge::None;
    mDockDragDwellMonIdx   = -1;
}

void
ImgWindow::UpdateDockedHoverState(bool isMouseInside, float deltaTime)
{
    if (mDockConfig.expand_mode != DockExpandMode::EdgeDrawerHoverPeek) {
        mDockUnhoverTimer = 0.0f;
        return;
    }

    if (mDockState == WindowDockState::Docked) {
        if (mDockWaitForHoverLeave) {
            if (!isMouseInside) {
                mDockWaitForHoverLeave = false;
            }
            return;
        }
        if (isMouseInside) {
            ExpandDockedPeek();
        }
        return;
    }

    if (mDockState == WindowDockState::PeekExpanded) {
        const bool popupOpen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        const bool collapseLocked = mDockPeekCollapseLocked || popupOpen ||
                                    IsActiveImGuiMouseDrag() || (bool)dragWhat || mCanvasExpanded;
        if (isMouseInside || collapseLocked) {
            mDockUnhoverTimer = 0.0f;
        } else {
            mDockUnhoverTimer += (deltaTime > 0.0f) ? deltaTime : (1.0f / 60.0f);
            if (mDockUnhoverTimer >= mDockConfig.hover_collapse_delay_sec) {
                CollapseDockedPeek();
            }
        }
    }
}

void
ImgWindow::ExitDockForNonInSimMode()
{
    if (mDockState == WindowDockState::Floating) {
        return;
    }
    const WindowDockState oldState = mDockState;
    mHasSavedDockIntent      = true;
    mSavedDockIntentEdge     = mDockedEdge;
    mSavedDockIntentMonIdx   = mDockedMonitorIndex;
    mSavedDockIntentFraction = mDockedEdgeFraction;

    mDockState           = WindowDockState::Floating;
    mDockUnhoverTimer    = 0.0f;
    mWindowAnchor        = mPreDockAnchor;
    bAllowUnfocusedHover = mPreDockAllowUnfocusedHover;

    if (mWindowID) {
        XPLMSetWindowResizingLimits(mWindowID, minWidth, minHeight, maxWidth, maxHeight);
    }
    onDockStateChanged(oldState, WindowDockState::Floating);
}

void
ImgWindow::RestoreDockIntentIfSaved()
{
    if (!mHasSavedDockIntent || !mDockConfig.dockable || !IsInsideSim()) {
        return;
    }
    const DockEdge edge = mSavedDockIntentEdge;
    const int monIdx    = mSavedDockIntentMonIdx;
    const float frac    = mSavedDockIntentFraction;
    mHasSavedDockIntent = false;
    if (edge != DockEdge::None) {
        const bool prevSuppress = mSuppressDirtyNotify;
        mSuppressDirtyNotify = true;
        DockToEdge(edge, frac, monIdx);
        mSuppressDirtyNotify = prevSuppress;
    }
}

// ============================================================================
// Canonical Window Persistence Snapshot, Single-Line Codec & Dirty Signal
// ============================================================================

void
ImgWindow::MarkUserStateDirty()
{
    if (mSuppressDirtyNotify) {
        return;
    }
    mUserStateDirty = true;
    onUserStateChanged();
    if (mOnUserStateChangedCb) {
        mOnUserStateChangedCb();
    }
}

WindowPersistenceState
ImgWindow::ExportWindowState() const
{
    WindowPersistenceState st;
    st.version = 1;

    if (IsInVR()) {
        GetWindowGeometryVR(st.vrWidth, st.vrHeight);
        if (mHasSavedPreVrGeom && mSavedPreVrRight > mSavedPreVrLeft && mSavedPreVrTop > mSavedPreVrBottom) {
            st.geom    = WindowGeometry(mSavedPreVrLeft, mSavedPreVrTop, mSavedPreVrRight, mSavedPreVrBottom);
            st.hasGeom = true;
        }
    } else if (IsInsideSim()) {
        int l = 0, t = 0, r = 0, b = 0;
        GetRestingWindowGeometry(l, t, r, b);
        if (r > l && t > b) {
            st.geom    = WindowGeometry(l, t, r, b);
            st.hasGeom = true;
        }
    } else if (mHasSavedPreVrGeom && mSavedPreVrRight > mSavedPreVrLeft && mSavedPreVrTop > mSavedPreVrBottom) {
        st.geom    = WindowGeometry(mSavedPreVrLeft, mSavedPreVrTop, mSavedPreVrRight, mSavedPreVrBottom);
        st.hasGeom = true;
    }

    st.logicalContentW = mLogicalContentW;
    st.logicalContentH = mLogicalContentH;
    st.anchor          = (mDockState != WindowDockState::Floating) ? mPreDockAnchor : mWindowAnchor;
    st.zoomScale       = mCurrentZoomScale;

    st.dock.visibility = mDockConfig.visibility;
    st.dock.expandMode = mDockConfig.expand_mode;
    if (mDockState != WindowDockState::Floating) {
        st.dock.state        = WindowDockState::Docked; // PeekExpanded always restores as Docked
        st.dock.edge         = mDockedEdge;
        st.dock.monitorIndex = mDockedMonitorIndex;
        st.dock.edgeFraction = mDockedEdgeFraction;
    } else if (mHasSavedDockIntent) {
        st.dock.state        = WindowDockState::Docked;
        st.dock.edge         = mSavedDockIntentEdge;
        st.dock.monitorIndex = mSavedDockIntentMonIdx;
        st.dock.edgeFraction = mSavedDockIntentFraction;
    } else {
        st.dock.state        = WindowDockState::Floating;
        st.dock.edge         = DockEdge::None;
        st.dock.monitorIndex = -1;
        st.dock.edgeFraction = 0.5f;
    }
    st.vrFollowOnTeleport = mVrFollowOnTeleport;
    return st;
}

bool
ImgWindow::ImportWindowState(const WindowPersistenceState& state, WindowSanitizeMode sanitizeMode)
{
    const bool prevSuppress = mSuppressDirtyNotify;
    mSuppressDirtyNotify = true;

    if (mDockState != WindowDockState::Floating) {
        UndockToFloating();
    }
    if (mCanvasExpanded) {
        CollapseTransientCanvas();
    }

    mWindowAnchor = ClampAnchorNormalized(state.anchor);
    if (state.zoomScale > 0.05f && state.zoomScale <= 8.0f) {
        mCurrentZoomScale = state.zoomScale;
    }
    if (state.logicalContentW > 0 && state.logicalContentH > 0) {
        mLogicalContentW      = state.logicalContentW;
        mLogicalContentH      = state.logicalContentH;
        // Lock ONLY mLogicalContentW/H (not mOriginalContentW/H) so a subsequent Frame-1
        // SetUnscaledChrome() still subtracts initial chrome from mOriginalContentW/H when
        // prefs.Bind() ran in the constructor before chrome height was known.
        mHasLockedLogicalSize = true;
    }
    if (HasBaselineMinContentSize()) {
        ApplyZoomScaledResizingLimits(mCurrentZoomScale);
    }

    if (state.hasGeom && state.geom.Width() > 0 && state.geom.Height() > 0) {
        const WindowGeometry safe = WindowGeometry::Sanitize(
            state.geom.left, state.geom.top, state.geom.right, state.geom.bottom,
            state.geom.Width(), state.geom.Height(),
            40, sanitizeMode, mDecoration);
        mHasSavedPreVrGeom = true;
        mSavedPreVrLeft    = safe.left;
        mSavedPreVrTop     = safe.top;
        mSavedPreVrRight   = safe.right;
        mSavedPreVrBottom  = safe.bottom;
        if (IsInsideSim() && mWindowID) {
            SetWindowGeometry(safe.left, safe.top, safe.right, safe.bottom);
            SyncLastAppliedGeometry(2);
        }
    }

    if (IsInVR() && mWindowID && state.vrWidth > 0 && state.vrHeight > 0) {
        SetWindowGeometryVR(state.vrWidth, state.vrHeight);
        SyncLastAppliedGeometry(2);
    }

    mDockConfig.visibility  = state.dock.visibility;
    mDockConfig.expand_mode = state.dock.expandMode;

    if (state.dock.state == WindowDockState::Docked && state.dock.edge != DockEdge::None) {
        if (mDockConfig.dockable && IsInsideSim()) {
            DockToEdge(state.dock.edge, state.dock.edgeFraction, state.dock.monitorIndex);
        } else if (mDockConfig.dockable) {
            mHasSavedDockIntent      = true;
            mSavedDockIntentEdge     = state.dock.edge;
            mSavedDockIntentMonIdx   = state.dock.monitorIndex;
            mSavedDockIntentFraction = ImClamp(state.dock.edgeFraction, 0.0f, 1.0f);
        }
    }

    SetVrFollowOnTeleport(state.vrFollowOnTeleport);

    mSuppressDirtyNotify = prevSuppress;
    return true;
}

namespace {
static char DockEdgeToChar(DockEdge e)
{
    switch (e) {
        case DockEdge::Left:   return 'L';
        case DockEdge::Right:  return 'R';
        case DockEdge::Top:    return 'T';
        case DockEdge::Bottom: return 'B';
        case DockEdge::None:   default: return 'N';
    }
}

static DockEdge CharToDockEdge(char c)
{
    switch (c) {
        case 'L': case 'l': return DockEdge::Left;
        case 'R': case 'r': return DockEdge::Right;
        case 'T': case 't': return DockEdge::Top;
        case 'B': case 'b': return DockEdge::Bottom;
        default:            return DockEdge::None;
    }
}

static const char* DockVisibilityToStr(DockVisibility v)
{
    return (v == DockVisibility::AutoHideUntilHover) ? "hide" : "tab";
}

static DockVisibility StrToDockVisibility(const char* s, size_t len)
{
    if (len == 4 && std::strncmp(s, "hide", 4) == 0) return DockVisibility::AutoHideUntilHover;
    return DockVisibility::AlwaysShowTab;
}

static const char* DockExpandModeToStr(DockExpandMode m)
{
    switch (m) {
        case DockExpandMode::ClickToRestoreFloating: return "float";
        case DockExpandMode::EdgeDrawerClickToggle:  return "click";
        case DockExpandMode::EdgeDrawerHoverPeek:    default: return "peek";
    }
}

static DockExpandMode StrToDockExpandMode(const char* s, size_t len)
{
    if (len == 5 && std::strncmp(s, "float", 5) == 0) return DockExpandMode::ClickToRestoreFloating;
    if (len == 5 && std::strncmp(s, "click", 5) == 0) return DockExpandMode::EdgeDrawerClickToggle;
    return DockExpandMode::EdgeDrawerHoverPeek;
}
} // namespace

size_t
ImgWindow::ExportWindowStateString(char* outBuf, size_t cap) const
{
    if (!outBuf || cap == 0) {
        return 0;
    }
    const WindowPersistenceState st = ExportWindowState();
    size_t pos = 0;

    auto appendFmt = [&](const char* fmt, ...) {
        if (pos >= cap - 1) return;
        va_list ap;
        va_start(ap, fmt);
        int n = std::vsnprintf(outBuf + pos, cap - pos, fmt, ap);
        va_end(ap);
        if (n > 0) {
            const size_t avail = (cap - 1) - pos;
            pos += (static_cast<size_t>(n) < avail) ? static_cast<size_t>(n) : avail;
        }
    };

    appendFmt("v=%d", st.version);
    if (st.hasGeom) {
        appendFmt(";geom=%d,%d,%d,%d", st.geom.left, st.geom.top, st.geom.right, st.geom.bottom);
    }
    if (st.vrWidth > 0 && st.vrHeight > 0) {
        appendFmt(";vr=%d,%d", st.vrWidth, st.vrHeight);
    }
    if (st.logicalContentW > 0 && st.logicalContentH > 0) {
        appendFmt(";base=%d,%d", st.logicalContentW, st.logicalContentH);
    }
    appendFmt(";anc=%.2f,%.2f;zoom=%.2f",
              static_cast<double>(st.anchor.x),
              static_cast<double>(st.anchor.y),
              static_cast<double>(st.zoomScale));
    if (st.dock.state == WindowDockState::Docked && st.dock.edge != DockEdge::None) {
        appendFmt(";dock=%c,%d,%.3f,%s,%s",
                  DockEdgeToChar(st.dock.edge),
                  st.dock.monitorIndex,
                  static_cast<double>(st.dock.edgeFraction),
                  DockVisibilityToStr(st.dock.visibility),
                  DockExpandModeToStr(st.dock.expandMode));
    } else if (mDockConfig.dockable) {
        appendFmt(";dockp=%s,%s",
                  DockVisibilityToStr(st.dock.visibility),
                  DockExpandModeToStr(st.dock.expandMode));
    }
    if (st.vrFollowOnTeleport) {
        appendFmt(";vrf=1");
    }

    outBuf[pos] = '\0';
    return pos;
}

std::string
ImgWindow::ExportWindowStateString() const
{
    char buf[384];
    const size_t n = ExportWindowStateString(buf, sizeof(buf));
    return std::string(buf, n);
}

bool
ImgWindow::ImportWindowStateString(const char* str, WindowSanitizeMode sanitizeMode)
{
    if (!str || !*str) {
        return false;
    }

    WindowPersistenceState st = ExportWindowState();
    st.dock.state         = WindowDockState::Floating;
    st.dock.edge          = DockEdge::None;
    st.vrFollowOnTeleport = false;
    bool parsedAny = false;

    const char* p = str;
    while (*p) {
        while (*p == ';' || *p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        const char* tokStart = p;
        while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
        const char* tokEnd = p;

        const char* eq = tokStart;
        while (eq < tokEnd && *eq != '=') ++eq;
        if (eq == tokEnd || eq == tokStart) continue;

        const size_t keyLen = static_cast<size_t>(eq - tokStart);
        const char* val     = eq + 1;
        const size_t valLen = static_cast<size_t>(tokEnd - val);
        if (valLen == 0 || valLen >= 128) continue;

        char vbuf[128];
        std::memcpy(vbuf, val, valLen);
        vbuf[valLen] = '\0';

        if (keyLen == 1 && tokStart[0] == 'v') {
            int ver = 1;
            if (std::sscanf(vbuf, "%d", &ver) == 1 && ver >= 1) {
                st.version = ver;
                parsedAny = true;
            }
        } else if (keyLen == 4 && std::strncmp(tokStart, "geom", 4) == 0) {
            int l = 0, t = 0, r = 0, b = 0;
            if (std::sscanf(vbuf, "%d,%d,%d,%d", &l, &t, &r, &b) == 4 && r > l && t > b) {
                st.geom    = WindowGeometry(l, t, r, b);
                st.hasGeom = true;
                parsedAny  = true;
            }
        } else if (keyLen == 2 && std::strncmp(tokStart, "vr", 2) == 0) {
            int vw = 0, vh = 0;
            if (std::sscanf(vbuf, "%d,%d", &vw, &vh) == 2 && vw > 0 && vh > 0) {
                st.vrWidth  = vw;
                st.vrHeight = vh;
                parsedAny   = true;
            }
        } else if (keyLen == 4 && std::strncmp(tokStart, "base", 4) == 0) {
            int bw = 0, bh = 0;
            if (std::sscanf(vbuf, "%d,%d", &bw, &bh) == 2 && bw > 0 && bh > 0) {
                st.logicalContentW = bw;
                st.logicalContentH = bh;
                parsedAny          = true;
            }
        } else if (keyLen == 3 && std::strncmp(tokStart, "anc", 3) == 0) {
            float ax = 0.0f, ay = 0.0f;
            if (std::sscanf(vbuf, "%f,%f", &ax, &ay) == 2) {
                st.anchor = ClampAnchorNormalized(WindowAnchor{ ax, ay });
                parsedAny = true;
            }
        } else if (keyLen == 4 && std::strncmp(tokStart, "zoom", 4) == 0) {
            float z = 1.0f;
            if (std::sscanf(vbuf, "%f", &z) == 1 && z > 0.05f && z <= 8.0f) {
                st.zoomScale = z;
                parsedAny    = true;
            }
        } else if (keyLen == 4 && std::strncmp(tokStart, "dock", 4) == 0) {
            char edgeC = 'N';
            int monIdx = -1;
            float frac = 0.5f;
            char visStr[16] = {0};
            char expStr[16] = {0};
            const int n = std::sscanf(vbuf, "%c,%d,%f,%15[^,],%15s", &edgeC, &monIdx, &frac, visStr, expStr);
            if (n >= 3) {
                const DockEdge edge = CharToDockEdge(edgeC);
                if (edge != DockEdge::None) {
                    st.dock.state        = WindowDockState::Docked;
                    st.dock.edge         = edge;
                    st.dock.monitorIndex = monIdx;
                    st.dock.edgeFraction = ImClamp(frac, 0.0f, 1.0f);
                    if (n >= 4) st.dock.visibility = StrToDockVisibility(visStr, std::strlen(visStr));
                    if (n >= 5) st.dock.expandMode = StrToDockExpandMode(expStr, std::strlen(expStr));
                    parsedAny = true;
                }
            }
        } else if (keyLen == 5 && std::strncmp(tokStart, "dockp", 5) == 0) {
            char visStr[16] = {0};
            char expStr[16] = {0};
            const int n = std::sscanf(vbuf, "%15[^,],%15s", visStr, expStr);
            if (n >= 1) {
                st.dock.visibility = StrToDockVisibility(visStr, std::strlen(visStr));
                if (n >= 2) st.dock.expandMode = StrToDockExpandMode(expStr, std::strlen(expStr));
                parsedAny = true;
            }
        } else if (keyLen == 3 && std::strncmp(tokStart, "vrf", 3) == 0) {
            int vrf = 0;
            if (std::sscanf(vbuf, "%d", &vrf) == 1) {
                st.vrFollowOnTeleport = (vrf != 0);
                parsedAny = true;
            }
        }
        // Unknown keys are silently ignored for forward compatibility & Layer-3 chrome keys.
    }

    if (!parsedAny) {
        return false;
    }
    return ImportWindowState(st, sanitizeMode);
}

bool
ImgWindow::IsPointInRestingCanvasRect(float localX, float localY) const
{
    if (localX == -FLT_MAX || localY == -FLT_MAX) {
        return false;
    }
    if (!mCanvasExpanded) {
        return true;
    }
    const float restW = static_cast<float>((std::max)(0, mRestR - mRestL));
    const float restH = static_cast<float>((std::max)(0, mRestT - mRestB));
    const float x0 = static_cast<float>(mCanvasPadLeft);
    const float y0 = static_cast<float>(mCanvasPadTop);
    return (localX >= x0 && localX <= x0 + restW &&
            localY >= y0 && localY <= y0 + restH);
}

bool
ImgWindow::IsPointOverAnyTransientPopup(float localX, float localY) const
{
    if (localX == -FLT_MAX || localY == -FLT_MAX || !mImGuiContext) {
        return false;
    }
#ifdef IMGUI_V190_REFACTOR
    const ImVec2 pt(localX, localY);
    for (int i = 0; i < mImGuiContext->Windows.Size; ++i) {
        const ImGuiWindow* w = mImGuiContext->Windows[i];
        if (!w || !w->Active || w->Hidden) {
            continue;
        }
        // Skip the root host window itself (checked separately via IsPointInRestingCanvasRect)
        if (w->Name && mWindowTitle == w->Name) {
            continue;
        }
        if (w->Rect().Contains(pt)) {
            return true;
        }
    }
    return false;
#else
    return ImGui::GetIO().WantCaptureMouse;
#endif
}



void
ImgWindow::ScheduleDeferredFlightLoop()
{
    if (sSelfDestructHandler == nullptr) {
        XPLMCreateFlightLoop_t flParams{
            sizeof(flParams),
            xplm_FlightLoop_Phase_BeforeFlightModel,
            &ImgWindow::SelfDestructCallback,
            nullptr,
        };
        sSelfDestructHandler = XPLMCreateFlightLoop(&flParams);
    }
    if (sSelfDestructHandler != nullptr) {
        XPLMScheduleFlightLoop(sSelfDestructHandler, -1, 1);
    }
}

void
ImgWindow::SafeDelete()
{
    mIsPendingDestruction = true;
    sPendingDestruction.push(this);
    ScheduleDeferredFlightLoop();
}

void
ImgWindow::DeferCommand(XPLMCommandRef inCmd)
{
    if (inCmd == nullptr) {
        return;
    }
    sPendingCommands.push(inCmd);
    ScheduleDeferredFlightLoop();
}

void
ImgWindow::DeferAction(std::function<void()> inAction)
{
    if (!inAction) {
        return;
    }
    sPendingActions.push(std::move(inAction));
    ScheduleDeferredFlightLoop();
}

void
ImgWindow::DeferSafeAction(std::function<void()> inAction)
{
    if (!inAction) {
        return;
    }
    std::shared_ptr<bool> alive = GetAliveToken();
    DeferAction([alive, fn = std::move(inAction)]() mutable {
        if (alive && *alive) {
            fn();
        }
    });
}

void
ImgWindow::DeferPositioningMode(XPLMWindowPositioningMode inPosMode, int inMonitorIdx)
{
    if (!mWindowID) {
        return;
    }
    if (mCanvasExpanded) {
        CollapseTransientCanvas();
    }

    // No-op if already in the requested positioning mode (and cancel any earlier
    // queued mode change for this window).
    const bool alreadyInMode =
        (inPosMode == xplm_WindowPopOut && IsPoppedOut()) ||
        (inPosMode == xplm_WindowVR && IsInVR()) ||
        (inPosMode == xplm_WindowPositionFree && IsInsideSim());

    for (auto it = sPendingPositioningModes.begin(); it != sPendingPositioningModes.end(); ++it) {
        if (it->window == this) {
            if (alreadyInMode) {
                sPendingPositioningModes.erase(it);
                return;
            }
            it->mode         = inPosMode;
            it->monitorIndex = inMonitorIdx;
            ScheduleDeferredFlightLoop();
            return;
        }
    }

    if (alreadyInMode) {
        return;
    }

    sPendingPositioningModes.push_back(PendingPositioningMode{this, inPosMode, inMonitorIdx});
    ScheduleDeferredFlightLoop();
}

namespace {
struct VrTeleportMonitorState {
    bool   dataRefsResolved = false;
    bool   hasSample        = false;
    double lastX            = 0.0;
    double lastY            = 0.0;
    double lastZ            = 0.0;
    bool   lastOnGround     = false;
    bool   lastIsExternal   = false;
    bool   recenterPending  = false;
    float  settleElapsed    = 0.0f;
};

std::vector<ImgWindow*>& GetVrFollowWindows() {
    static std::vector<ImgWindow*> s_Windows;
    return s_Windows;
}

VrTeleportMonitorState& GetVrTeleportMonitorState() {
    static VrTeleportMonitorState s_State;
    return s_State;
}

float s_VrTeleportDistanceThreshold = 0.75f;
float s_VrTeleportSettleDelay       = 0.20f;

void EnsureVrTeleportDataRefs() {
    VrTeleportMonitorState& st = GetVrTeleportMonitorState();
    if (st.dataRefsResolved) {
        return;
    }
    if (!gVrEnabledRef) {
        gVrEnabledRef = XPLMFindDataRef("sim/graphics/VR/enabled");
    }
    gVrTeleportOnGroundRef = XPLMFindDataRef("sim/graphics/VR/teleport_on_ground");
    gViewIsExternalRef     = XPLMFindDataRef("sim/graphics/view/view_is_external");
    gPilotsHeadXRef        = XPLMFindDataRef("sim/graphics/view/pilots_head_x");
    gPilotsHeadYRef        = XPLMFindDataRef("sim/graphics/view/pilots_head_y");
    gPilotsHeadZRef        = XPLMFindDataRef("sim/graphics/view/pilots_head_z");
    gViewXRef              = XPLMFindDataRef("sim/graphics/view/view_x");
    gViewYRef              = XPLMFindDataRef("sim/graphics/view/view_y");
    gViewZRef              = XPLMFindDataRef("sim/graphics/view/view_z");
    gLocalXRef             = XPLMFindDataRef("sim/flightmodel/position/local_x");
    gLocalYRef             = XPLMFindDataRef("sim/flightmodel/position/local_y");
    gLocalZRef             = XPLMFindDataRef("sim/flightmodel/position/local_z");
    st.dataRefsResolved    = true;
}

void ResetVrTeleportMonitorTracking() {
    VrTeleportMonitorState& st = GetVrTeleportMonitorState();
    st.hasSample       = false;
    st.recenterPending = false;
    st.settleElapsed   = 0.0f;
}

void ResetVrTeleportMonitorOnShutdown() {
    GetVrFollowWindows().clear();
    GetVrTeleportMonitorState() = VrTeleportMonitorState{};
}
} // anonymous namespace

void
ImgWindow::RecenterInVR()
{
    if (!mWindowID || !IsInVR() || !GetVisible()) {
        mPendingVrRecenter = false;
        return;
    }

    // Never invoke XPLMSetWindowPositioningMode() synchronously inside DrawWindowCB.
    if (s_CurrentBuildingWindow != nullptr) {
        if (!mPendingVrRecenter) {
            mPendingVrRecenter = true;
            DeferSafeAction([this]() {
                if (!mPendingVrRecenter) {
                    return;
                }
                mPendingVrRecenter = false;
                RecenterInVR();
            });
        }
        return;
    }

    mPendingVrRecenter = false;

    int vrW = 0, vrH = 0;
    if (mHasPendingVrGeom && mPendingVrGeomW > 0 && mPendingVrGeomH > 0) {
        vrW = mPendingVrGeomW;
        vrH = mPendingVrGeomH;
        mHasPendingVrGeom = false;
    } else {
        GetWindowGeometryVR(vrW, vrH);
    }

    // Bounce xplm_WindowPositionFree -> xplm_WindowVR so X-Plane's VR compositor
    // respawns the window directly in front of the pilot's current headset pose,
    // without touching mSavedPreVr* 2D geometry.
    XPLMSetWindowPositioningMode(mWindowID, xplm_WindowPositionFree, -1);
    XPLMSetWindowPositioningMode(mWindowID, xplm_WindowVR, 0);

    if (vrW > 0 && vrH > 0) {
        XPLMSetWindowGeometryVR(mWindowID, vrW, vrH);
    }
}

void
ImgWindow::SetVrFollowOnTeleport(bool enable)
{
    mVrFollowOnTeleport = enable;
    auto& list = GetVrFollowWindows();
    auto it = std::find(list.begin(), list.end(), this);
    if (enable) {
        if (it == list.end()) {
            list.push_back(this);
        }
        if (sVrTeleportHandler == nullptr) {
            XPLMCreateFlightLoop_t flParams{
                sizeof(flParams),
                xplm_FlightLoop_Phase_BeforeFlightModel,
                &ImgWindow::VrTeleportMonitorCallback,
                nullptr,
            };
            sVrTeleportHandler = XPLMCreateFlightLoop(&flParams);
        }
        if (sVrTeleportHandler != nullptr) {
            XPLMScheduleFlightLoop(sVrTeleportHandler, 0.10f, 1);
        }
    } else {
        if (it != list.end()) {
            list.erase(it);
        }
        if (list.empty()) {
            ResetVrTeleportMonitorTracking();
            if (sVrTeleportHandler != nullptr) {
                XPLMScheduleFlightLoop(sVrTeleportHandler, 0.0f, 1);
            }
        }
    }
}

void
ImgWindow::SetVrTeleportDistanceThreshold(float meters)
{
    s_VrTeleportDistanceThreshold = (std::max)(0.25f, (std::min)(10.0f, meters));
}

float
ImgWindow::GetVrTeleportDistanceThreshold()
{
    return s_VrTeleportDistanceThreshold;
}

void
ImgWindow::SetVrTeleportSettleDelay(float seconds)
{
    s_VrTeleportSettleDelay = (std::max)(0.0f, (std::min)(2.0f, seconds));
}

float
ImgWindow::GetVrTeleportSettleDelay()
{
    return s_VrTeleportSettleDelay;
}

float
ImgWindow::VrTeleportMonitorCallback(float inElapsedSinceLastCall,
                                     float /*inElapsedTimeSinceLastFlightLoop*/,
                                     int   /*inCounter*/,
                                     void * /*inRefcon*/)
{
    auto& list = GetVrFollowWindows();
    if (list.empty()) {
        ResetVrTeleportMonitorTracking();
        return 0.0f; // Dormant until a window opts in
    }

    EnsureVrTeleportDataRefs();

    const bool vrEnabled = (gVrEnabledRef != nullptr && XPLMGetDatai(gVrEnabledRef) != 0);
    if (!vrEnabled) {
        ResetVrTeleportMonitorTracking();
        return 0.50f;
    }

    bool anyVisibleInVr = false;
    for (ImgWindow* w : list) {
        if (w && w->mWindowID && w->GetVisible() && w->IsInVR()) {
            anyVisibleInVr = true;
            break;
        }
    }
    if (!anyVisibleInVr) {
        ResetVrTeleportMonitorTracking();
        return 0.25f;
    }

    const bool onGround   = (gVrTeleportOnGroundRef != nullptr && XPLMGetDatai(gVrTeleportOnGroundRef) != 0);
    const bool isExternal = (gViewIsExternalRef != nullptr && XPLMGetDatai(gViewIsExternalRef) != 0);
    const bool useWorldCam = (onGround || isExternal);

    double curX = 0.0, curY = 0.0, curZ = 0.0;
    bool haveCoords = false;
    if (useWorldCam && gViewXRef && gViewYRef && gViewZRef) {
        // Laminar DataRef contract: during external VR walkaround (teleport_on_ground == 1),
        // pilots_head_* is unreliable; use camera view_x/y/z minus aircraft local_x/y/z so
        // external chase cameras in flight never false-trigger while ramp walkaround hops do.
        const double refX = gLocalXRef ? XPLMGetDatad(gLocalXRef) : 0.0;
        const double refY = gLocalYRef ? XPLMGetDatad(gLocalYRef) : 0.0;
        const double refZ = gLocalZRef ? XPLMGetDatad(gLocalZRef) : 0.0;
        curX = static_cast<double>(XPLMGetDataf(gViewXRef)) - refX;
        curY = static_cast<double>(XPLMGetDataf(gViewYRef)) - refY;
        curZ = static_cast<double>(XPLMGetDataf(gViewZRef)) - refZ;
        haveCoords = true;
    } else if (gPilotsHeadXRef && gPilotsHeadYRef && gPilotsHeadZRef) {
        curX = static_cast<double>(XPLMGetDataf(gPilotsHeadXRef));
        curY = static_cast<double>(XPLMGetDataf(gPilotsHeadYRef));
        curZ = static_cast<double>(XPLMGetDataf(gPilotsHeadZRef));
        haveCoords = true;
    }

    if (!haveCoords) {
        return 0.25f;
    }

    VrTeleportMonitorState& st = GetVrTeleportMonitorState();
    if (!st.hasSample) {
        st.hasSample      = true;
        st.lastX          = curX;
        st.lastY          = curY;
        st.lastZ          = curZ;
        st.lastOnGround   = onGround;
        st.lastIsExternal = isExternal;
        return 0.10f;
    }

    const bool modeFlipped = (onGround != st.lastOnGround) || (isExternal != st.lastIsExternal);
    bool stepDetected = modeFlipped;
    if (!modeFlipped) {
        const double dx = curX - st.lastX;
        const double dy = curY - st.lastY;
        const double dz = curZ - st.lastZ;
        const double distSq = dx * dx + dy * dy + dz * dz;
        const double thresh = static_cast<double>(s_VrTeleportDistanceThreshold);
        if (distSq >= thresh * thresh) {
            stepDetected = true;
        }
    }

    st.lastX          = curX;
    st.lastY          = curY;
    st.lastZ          = curZ;
    st.lastOnGround   = onGround;
    st.lastIsExternal = isExternal;

    if (stepDetected) {
        st.recenterPending = true;
        st.settleElapsed   = 0.0f;
    } else if (st.recenterPending) {
        st.settleElapsed += (inElapsedSinceLastCall > 0.0f) ? inElapsedSinceLastCall : 0.05f;
        if (st.settleElapsed >= s_VrTeleportSettleDelay) {
            st.recenterPending = false;
            st.settleElapsed   = 0.0f;

            // Snapshot list in case any subclass hook mutates registration during recenter.
            std::vector<ImgWindow*> snapshot = list;
            for (ImgWindow* w : snapshot) {
                if (w && w->mWindowID && w->GetVisible() && w->IsInVR() &&
                    !w->IsWindowMoving() && !w->mMouseBtnDown[0] && !w->mMouseBtnDown[1]) {
                    w->RecenterInVR();
                }
            }
        }
    }

    return st.recenterPending ? 0.05f : 0.10f;
}

void
ImgWindow::SetDynamicCursorQueryCallback(DynamicCursorQueryFn fn)
{
    sDynamicCursorQueryFn = fn;
}

ImgWindow::DynamicCursorQueryFn
ImgWindow::GetDynamicCursorQueryCallback()
{
    return sDynamicCursorQueryFn;
}

bool
ImgWindow::IsEffectiveImgCursorEnabled() const
{
    if (!bUseImgCursors) {
        return false;
    }
    if (sDynamicCursorQueryFn != nullptr && !sDynamicCursorQueryFn()) {
        return false;
    }
    return true;
}

void
ImgWindow::SetDefaultVrWheelRepeatInterval(float inSeconds)
{
    sDefaultVrWheelRepeatInterval = (inSeconds > 0.0f) ? inSeconds : 0.0f;
}

float
ImgWindow::GetDefaultVrWheelRepeatInterval()
{
    return sDefaultVrWheelRepeatInterval;
}

void
ImgWindow::SetVrWheelRepeatInterval(float inSeconds)
{
    mVrWheelRepeatInterval = inSeconds;
}

float
ImgWindow::GetVrWheelRepeatInterval() const
{
    return mVrWheelRepeatInterval;
}

void
ImgWindow::ResetVrCursorWatchdog(bool active)
{
    mVrCursorActive     = active;
    mVrCursorIdleFrames = 0;
    mVrCursorIdleSec    = 0.0f;
}

void
ImgWindow::ResetVrWheelGate()
{
    mLastVrWheelTime = -1.0f;
    mLastVrWheelAxis = -1;
    mLastVrWheelDir  = 0;
}

ImTextureID ImgWindow::CreateTexture(const unsigned char* pixels, int width, int height) {
    if (!pixels || width <= 0 || height <= 0) return (ImTextureID)0;
    
#ifdef IMGWINDOW_USE_PANEL_GRAPHICS
    if (ImgPanelGraphics::IsAvailable()) {
        void* tex_ref = ImgPanelGraphics::CreateTexture(pixels, width, height);
        return (ImTextureID)(intptr_t)tex_ref;
    }
#endif
    
    // Legacy OpenGL Fallback
    int gl_tex = 0;
    XPLMGenerateTextureNumbers(&gl_tex, 1);
    XPLMBindTexture2d(gl_tex, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    
    return (ImTextureID)(intptr_t)gl_tex;
}

void ImgWindow::DeleteTexture(ImTextureID textureID) {
    if (!textureID) return;
    
    // Prevent double-queueing the exact same texture (which causes failValidation)
    for (const auto& item : s_TexturesPendingDestruction) {
        if (item.first == textureID) return;
    }

    s_TexturesPendingDestruction.push_back({textureID, XPLMGetCycleNumber()});
}

struct NamedTextureEntry {
    ImTextureID textureID = (ImTextureID)0;
    ImVec2 size = ImVec2(0.0f, 0.0f);
    ImVec2 uv0 = ImVec2(0.0f, 0.0f);
    ImVec2 uv1 = ImVec2(1.0f, 1.0f);
    ImVec4 tint_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    ImVec4 border_col = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    bool owned = false;
};

static std::map<std::string, NamedTextureEntry>& GetNamedTextures() {
    static std::map<std::string, NamedTextureEntry> s_NamedTextures;
    return s_NamedTextures;
}

static ImgWindow::MemoryImageDecodeFn s_MemoryImageDecodeFn = nullptr;
static ImgWindow::MemoryImageFreeFn   s_MemoryImageFreeFn   = nullptr;

static std::vector<ImgWindow::ShutdownHandlerFn>& GetShutdownHandlers() {
    static std::vector<ImgWindow::ShutdownHandlerFn> s_ShutdownHandlers;
    return s_ShutdownHandlers;
}

void ImgWindow::SetMemoryImageDecoder(MemoryImageDecodeFn decodeFn, MemoryImageFreeFn freeFn)
{
    s_MemoryImageDecodeFn = decodeFn;
    s_MemoryImageFreeFn   = freeFn;
}

void ImgWindow::AddShutdownHandler(ShutdownHandlerFn fn)
{
    auto& handlers = GetShutdownHandlers();
    if (fn && std::find(handlers.begin(), handlers.end(), fn) == handlers.end()) {
        handlers.push_back(fn);
    }
}

void ImgWindow::Shutdown() {
    // 0. Invoke registered subsystem shutdown handlers
    for (auto fn : GetShutdownHandlers()) {
        if (fn) fn();
    }

    // 1. Clean up registered named textures (owned textures only)
    auto& namedTextures = GetNamedTextures();
    for (auto& pair : namedTextures) {
        if (pair.second.owned && pair.second.textureID) {
            ImgWindow::DeleteTexture(pair.second.textureID);
        }
    }
    namedTextures.clear();

    for (const auto& item : s_TexturesPendingDestruction) {
#ifdef IMGWINDOW_USE_PANEL_GRAPHICS
        if (ImgPanelGraphics::IsAvailable()) {
            ImgPanelGraphics::DestroyTexture((void*)(intptr_t)item.first);
        } else
#endif
        {
            GLuint glTextureId = (GLuint)(intptr_t)item.first;
            glDeleteTextures(1, &glTextureId);
        }
    }
    s_TexturesPendingDestruction.clear();

    // 2. Drain/clear deferred flight loop and queued commands cleanly on plugin unload
    while (!sPendingCommands.empty()) {
        sPendingCommands.pop();
    }
    while (!sPendingActions.empty()) {
        sPendingActions.pop();
    }
    if (sSelfDestructHandler != nullptr) {
        XPLMDestroyFlightLoop(sSelfDestructHandler);
        sSelfDestructHandler = nullptr;
    }
    if (sVrTeleportHandler != nullptr) {
        XPLMDestroyFlightLoop(sVrTeleportHandler);
        sVrTeleportHandler = nullptr;
    }
    ResetVrTeleportMonitorOnShutdown();
}

ImTextureID ImgWindow::RegisterNamedTexture(const std::string& name, const unsigned char* rgba_pixels, int width, int height)
{
    if (name.empty() || !rgba_pixels || width <= 0 || height <= 0) return (ImTextureID)0;

    UnregisterNamedTexture(name);

    ImTextureID texID = ImgWindow::CreateTexture(rgba_pixels, width, height);
    if (!texID) return (ImTextureID)0;

    NamedTextureEntry entry;
    entry.textureID = texID;
    entry.size = ImVec2(static_cast<float>(width), static_cast<float>(height));
    entry.owned = true;
    GetNamedTextures()[name] = entry;

    return texID;
}

ImTextureID ImgWindow::RegisterNamedTexture(const std::string& name, ImTextureID textureID, ImVec2 size,
                                            ImVec2 uv0, ImVec2 uv1, ImVec4 tint_col, ImVec4 border_col)
{
    if (name.empty() || !textureID) return (ImTextureID)0;

    UnregisterNamedTexture(name);

    NamedTextureEntry entry;
    entry.textureID = textureID;
    entry.size = size;
    entry.uv0 = uv0;
    entry.uv1 = uv1;
    entry.tint_col = tint_col;
    entry.border_col = border_col;
    entry.owned = false;
    GetNamedTextures()[name] = entry;

    return textureID;
}

void ImgWindow::UnregisterNamedTexture(const std::string& name)
{
    auto& map = GetNamedTextures();
    auto it = map.find(name);
    if (it != map.end()) {
        if (it->second.owned && it->second.textureID) {
            ImgWindow::DeleteTexture(it->second.textureID);
        }
        map.erase(it);
    }
}

ImTextureID ImgWindow::RegisterMemoryImage(const std::string& name, const void* data, size_t lengthBytes, int* outWidth, int* outHeight)
{
    if (outWidth) *outWidth = 0;
    if (outHeight) *outHeight = 0;
    if (name.empty() || !data || lengthBytes == 0) return (ImTextureID)0;

    if (!s_MemoryImageDecodeFn) {
        return (ImTextureID)0;
    }

    int w = 0, h = 0;
    unsigned char* pixels = s_MemoryImageDecodeFn(data, lengthBytes, &w, &h);
    if (!pixels || w <= 0 || h <= 0) return (ImTextureID)0;

    ImTextureID texID = RegisterNamedTexture(name, pixels, w, h);
    if (s_MemoryImageFreeFn) {
        s_MemoryImageFreeFn(pixels);
    }

    if (outWidth) *outWidth = w;
    if (outHeight) *outHeight = h;
    return texID;
}

ImTextureID ImgWindow::GetNamedTexture(const std::string& name, ImVec2* outSize)
{
    return GetNamedTexture(name, outSize, nullptr, nullptr, nullptr, nullptr);
}

ImTextureID ImgWindow::GetNamedTexture(const std::string& name, ImVec2* outSize, ImVec2* outUv0, ImVec2* outUv1,
                                       ImVec4* outTintCol, ImVec4* outBorderCol)
{
    if (outSize) *outSize = ImVec2(0.0f, 0.0f);
    if (outUv0) *outUv0 = ImVec2(0.0f, 0.0f);
    if (outUv1) *outUv1 = ImVec2(1.0f, 1.0f);
    if (outTintCol) *outTintCol = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    if (outBorderCol) *outBorderCol = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    if (name.empty()) return (ImTextureID)0;

    auto& map = GetNamedTextures();
    auto it = map.find(name);
    if (it != map.end()) {
        if (outSize) *outSize = it->second.size;
        if (outUv0) *outUv0 = it->second.uv0;
        if (outUv1) *outUv1 = it->second.uv1;
        if (outTintCol) *outTintCol = it->second.tint_col;
        if (outBorderCol) *outBorderCol = it->second.border_col;
        return it->second.textureID;
    }

    return (ImTextureID)0;
}

void ImGui::ImageNamed(const char* name, const ImVec2& size, const ImVec2& uv0, const ImVec2& uv1, const ImVec4& tint_col, const ImVec4& border_col)
{
    if (!name || !*name) return;
    ImVec2 nativeSize;
    ImVec2 storedUv0(0.0f, 0.0f), storedUv1(1.0f, 1.0f);
    ImTextureID tex = ImgWindow::GetNamedTexture(name, &nativeSize, &storedUv0, &storedUv1, nullptr, nullptr);
    if (!tex && Detail::GetNamedTextureResolver()) {
        tex = Detail::GetNamedTextureResolver()(name, &nativeSize);
    }
    if (!tex) return;

    ImVec2 renderSize = size;
    if (renderSize.x <= 0.0f && renderSize.y <= 0.0f) {
        renderSize = nativeSize;
    } else if (renderSize.x <= 0.0f && nativeSize.y > 0.0f) {
        renderSize.x = std::round(renderSize.y * (nativeSize.x / nativeSize.y));
    } else if (renderSize.y <= 0.0f && nativeSize.x > 0.0f) {
        renderSize.y = std::round(renderSize.x * (nativeSize.y / nativeSize.x));
    }

    ImVec2 effUv0 = (uv0.x == 0.0f && uv0.y == 0.0f && uv1.x == 1.0f && uv1.y == 1.0f) ? storedUv0 : uv0;
    ImVec2 effUv1 = (uv0.x == 0.0f && uv0.y == 0.0f && uv1.x == 1.0f && uv1.y == 1.0f) ? storedUv1 : uv1;

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
    if (border_col.w > 0.0f) {
        const float border_size = ImGui::GetStyle().ImageBorderSize;
        ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, border_size > 1.0f ? border_size : 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Border, border_col);
        ImGui::ImageWithBg(tex, renderSize, effUv0, effUv1, ImVec4(0, 0, 0, 0), tint_col);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, 0.0f);
        ImGui::ImageWithBg(tex, renderSize, effUv0, effUv1, ImVec4(0, 0, 0, 0), tint_col);
        ImGui::PopStyleVar();
    }
#else
    ImGui::Image(tex, renderSize, effUv0, effUv1, tint_col, border_col);
#endif
}


bool
ImgWindow::ClearActiveInputTextIfClickedOutside()
{
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx)
        return false;
    ImGuiContext& g = *ctx;
    ImGuiIO& io = ImGui::GetIO();

    if (g.ActiveId != 0 && g.InputTextState.ID != 0 && g.ActiveId == g.InputTextState.ID)
    {
        if (io.MouseClicked[0] || io.MouseClicked[1])
        {
            ImGuiWindow* activeWindow = g.ActiveIdWindow ? g.ActiveIdWindow : g.NavWindow;
            if (activeWindow != nullptr)
            {
                int layer = (g.NavLayer >= 0 && g.NavLayer < ImGuiNavLayer_COUNT) ? g.NavLayer : 0;
                const ImRect& relRect = activeWindow->NavRectRel[layer];
                if (!relRect.IsInverted())
                {
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM >= 18900
                    ImRect absRect = ImGui::WindowRectRelToAbs(activeWindow, relRect);
#else
                    ImRect absRect(relRect.Min.x + activeWindow->Pos.x, relRect.Min.y + activeWindow->Pos.y, relRect.Max.x + activeWindow->Pos.x, relRect.Max.y + activeWindow->Pos.y);
#endif
                    absRect.ClipWith(activeWindow->ClipRect);
                    if (!absRect.Contains(io.MousePos))
                    {
                        ImGui::ClearActiveID();
#ifdef IMGUI_V190_REFACTOR
                        ImGui::SetKeyOwner(ImGuiKey_MouseLeft, ImGuiKeyOwner_NoOwner);
#endif
                        return true;
                    }
                }
                else
                {
                    ImGui::ClearActiveID();
#ifdef IMGUI_V190_REFACTOR
                    ImGui::SetKeyOwner(ImGuiKey_MouseLeft, ImGuiKeyOwner_NoOwner);
#endif
                    return true;
                }
            }
            else
            {
                ImGui::ClearActiveID();
#ifdef IMGUI_V190_REFACTOR
                ImGui::SetKeyOwner(ImGuiKey_MouseLeft, ImGuiKeyOwner_NoOwner);
#endif
                return true;
            }
        }
    }
    return false;
}

std::queue<ImgWindow *>                         ImgWindow::sPendingDestruction;
std::queue<XPLMCommandRef>                      ImgWindow::sPendingCommands;
std::queue<std::function<void()>>               ImgWindow::sPendingActions;
std::vector<ImgWindow::PendingPositioningMode>  ImgWindow::sPendingPositioningModes;
XPLMFlightLoopID                                ImgWindow::sSelfDestructHandler = nullptr;
XPLMFlightLoopID                                ImgWindow::sVrTeleportHandler   = nullptr;
ImgWindow::DynamicCursorQueryFn                 ImgWindow::sDynamicCursorQueryFn = nullptr;

float
ImgWindow::SelfDestructCallback(float /*inElapsedSinceLastCall*/,
                                float /*inElapsedTimeSinceLastFlightLoop*/,
                                int   /*inCounter*/,
                                void* /*inRefcon*/)
{
    while (!sPendingDestruction.empty()) {
        auto *thisObj = sPendingDestruction.front();
        sPendingDestruction.pop();
        delete thisObj;
    }

    // Drain deferred positioning mode transitions (last-write-wins per window;
    // any destroyed windows were already unregistered by ~ImgWindow() above).
    std::vector<PendingPositioningMode> posModesToApply;
    posModesToApply.swap(sPendingPositioningModes);
    for (const auto& req : posModesToApply) {
        if (req.window != nullptr && req.window->mWindowID != nullptr) {
            XPLMSetWindowPositioningMode(req.window->mWindowID, req.mode, req.monitorIndex);
        }
    }

    // Swap into a local queue before dispatching so any re-entrant DeferCommand()
    // called by a command handler cleanly schedules for the next flight loop tick.
    std::queue<XPLMCommandRef> commandsToRun;
    commandsToRun.swap(sPendingCommands);
    while (!commandsToRun.empty()) {
        XPLMCommandRef cmd = commandsToRun.front();
        commandsToRun.pop();
        if (cmd != nullptr) {
            XPLMCommandOnce(cmd);
        }
    }

    // Drain arbitrary deferred actions (e.g. creating/showing a window with parameters)
    std::queue<std::function<void()>> actionsToRun;
    actionsToRun.swap(sPendingActions);
    while (!actionsToRun.empty()) {
        std::function<void()> fn = std::move(actionsToRun.front());
        actionsToRun.pop();
        if (fn) {
            fn();
        }
    }

    if (!sPendingDestruction.empty() || !sPendingPositioningModes.empty() ||
        !sPendingCommands.empty() || !sPendingActions.empty()) {
        return -1.0f;
    }
    return 0;
}

#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
/** Support dynamic binding to the panel graphics library.
 *  This allows us to use the panel graphics library if requested when it
 *  is available, or to fall back to the standard OpenGL rendering if
 *  not -- but only if the plugin has defined IMGWINDOW_USE_PANEL_GRAPHICS
 *  in its build configuration.
 */
namespace ImgPanelGraphics {

    static bool s_initialized = false;
    static bool s_available = false;
    static const char* s_fallbackReason = nullptr;
    static std::unordered_set<void*> s_liveTextures;

    static void InitDynamic() {
        if (s_initialized) return;
        s_initialized = true;

        const bool hasAllSymbols =
            dyna::Has_XPLMCreateTexture() &&
            dyna::Has_XPLMDestroyTexture() &&
            dyna::Has_XPLMDrawCalls() &&
            dyna::Has_XPLMTransformPush() &&
            dyna::Has_XPLMTransformPop() &&
            dyna::Has_XPLMTransformTranslate() &&
            dyna::Has_XPLMTransformScale();

        if (hasAllSymbols) {
            // Verify that we're running within the latest v4.4 (b3+) SDK, or else fall back to legacy OpenGL.
            // (Breaking Panel Graphics API changes happened after v12.4.4b2, internal version 124412.)
            if (dyna::HasSafePanelGraphics()) {
                s_available = true;
                s_fallbackReason = nullptr;
            } else {
                s_available = false;
                s_fallbackReason = "requires X-Plane 12.4.4b3+ for Panel Graphics";
            }
        } else {
            s_available = false;
            s_fallbackReason = "would need XPLM v4.4 for Panel Graphics rendering";
        }
    }

    bool IsAvailable() {
        InitDynamic();
        return s_available;
    }

    const char* GetFallbackReason() {
        InitDynamic();
        return s_fallbackReason;
    }

    void* CreateTexture(const unsigned char* rgba_image, int width, int height) {
        if (!dyna::Has_XPLMCreateTexture()) return nullptr;
        void* tex_ref = dyna::XPLMCreateTexture(rgba_image, width, height);
        if (tex_ref != nullptr) {
            s_liveTextures.insert(tex_ref);
        }
        return tex_ref;
    }

    void DestroyTexture(void* tex_ref) {
        if (!dyna::Has_XPLMDestroyTexture() || tex_ref == nullptr) return;
        auto it = s_liveTextures.find(tex_ref);
        if (it == s_liveTextures.end()) {
            // Already destroyed or not owned by ImgPanelGraphics -- skip to prevent XPLM validation crash.
            return;
        }
        s_liveTextures.erase(it);
        dyna::XPLMDestroyTexture(tex_ref);
    }

    void DrawCalls(const dyna::XPLMMesh_t* inMesh, int inCount, const dyna::XPLMDrawCall_t inDrawCalls[]) {
        dyna::XPLMDrawCalls(inMesh, inCount, inDrawCalls);
    }

    void TransformPush() {
        dyna::XPLMTransformPush();
    }

    void TransformPop() {
        dyna::XPLMTransformPop();
    }

    void TransformTranslate(float x, float y) {
        dyna::XPLMTransformTranslate(x, y);
    }

    void TransformScale(float x, float y) {
        dyna::XPLMTransformScale(x, y);
    }
}

#endif /* IMGWINDOW_USE_PANEL_GRAPHICS */
