// ============================================================================
// ImgWindow Contrib: Turnkey X-Plane Markdown Manual Window (ImgDocWindow.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Optional header-only X-Plane convenience wrapper subclassing ImgWindow and
// hosting ImGee's unified WindowChrome (Flavor C collapsible OverlayDrawer)
// paired with standalone ImGui::DocumentViewer (contrib/imgee.h).
//
// Automatically wires X-Plane window chrome and lifecycle callbacks:
//   - Unified 2-row header silhouette:
//       * Row 1 (ImGee WindowChrome): [X] [Gear] Title Drag Bar [Pop-Out]
//         (or [Magnet] VR Follow on Teleport in VR; popped-out standalone Row 1
//         with [X] [Gear] left + [Pop-In] far-right + Row-1 HUD readout pill)
//       * [Gear] Flavor C Overlay Drawer: Zoom / [Fit] / Theme / Glass / Opacity
//         or Tint / Dynamic Cursors (3-width cascade, zero window resize)
//       * Row 2 (DocumentViewer): [Contents v] [Reset] [Find] + right-aligned
//         [Reload] / [PDF]
//   - Proportional window resizing on zoom & [Fit] (via ScaleWindowGeometry /
//     FitToBaselineOrUndo with unscaled 1.0x chrome + Row 2 + footer)
//   - 3-tier mouse-wheel ergonomics (bare scroll / widget wheel / Cmd+Wheel
//     zoom & Option+Wheel opacity/tint with ephemeral Row-1 HUD pill)
//   - Deferred flight-loop Pop-Out <-> In-Sim <-> VR transitions
//   - Plugin-relative Markdown & companion PDF path resolution + mtime reload
//
// Core ImgWindow.h remains 100% decoupled from ImGee -- include this header
// only in translation units that want a turnkey X-Plane manual/help window.
// ============================================================================

#pragma once

#ifndef IMGWINDOW_CONTRIB_IMGDOCWINDOW_H
#define IMGWINDOW_CONTRIB_IMGDOCWINDOW_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "../ImgWindow.h"
#include "imgee.h"
#include "ImgWindowChrome.h"

#if defined(IMGUI_DOC_VIEWER_H)

#include <XPLMDisplay.h>
#include <XPLMPlugin.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <sys/stat.h>

#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif

class ImgDocWindow : public ImgWindow {
public:
    static constexpr int kDefaultWidth     = 760;
    static constexpr int kDefaultHeight    = 680;
    static constexpr int kDefaultMinWidth  = 480;
    static constexpr int kDefaultMinHeight = 380;
    static constexpr int kDefaultMaxWidth  = 2560;
    static constexpr int kDefaultMaxHeight = 1600;
    static constexpr int kDefaultChromeH   = 84;

    explicit ImgDocWindow(
        const std::string& windowTitle = "Documentation",
        int width = kDefaultWidth,
        int height = kDefaultHeight,
        XPLMWindowDecoration decoration = xplm_WindowDecorationSelfDecoratedResizable,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = true)
        : ImgWindow(width, height, decoration, layer, cursors)
    {
        initDocWindow(windowTitle, width, height, cursors);
    }

    ImgDocWindow(
        const std::string& windowTitle,
        const WindowGeometry& geometry,
        XPLMWindowDecoration decoration = xplm_WindowDecorationSelfDecoratedResizable,
        XPLMWindowLayer layer = xplm_WindowLayerFloatingWindows,
        bool cursors = true)
        : ImgWindow(geometry, decoration, layer, cursors)
    {
        const int initW = (std::max)(geometry.right - geometry.left, kDefaultMinWidth);
        const int initH = (std::max)(geometry.top - geometry.bottom, kDefaultMinHeight);
        initDocWindow(windowTitle, initW, initH, cursors);
    }

    ~ImgDocWindow() override = default;

    // ------------------------------------------------------------------------
    // Document Content & File Loading
    // ------------------------------------------------------------------------

    /** Sets in-memory Markdown content directly, with an optional base directory
     *  used to resolve relative inline image paths. */
    void SetMarkdownText(const std::string& markdown, const std::string& baseDir = std::string())
    {
        mMarkdownText = markdown;
        mSourceFilePath.clear();
        mBaseDir = baseDir;
        mConfig.showReloadButton = false;
        mState.InvalidateTocCache();
    }

    /** Sets fallback Markdown text shown if LoadMarkdownFile() does not find a file on disk. */
    void SetFallbackMarkdown(const std::string& fallbackMarkdown)
    {
        mFallbackMarkdown = fallbackMarkdown;
        if (mMarkdownText.empty() && mSourceFilePath.empty()) {
            mMarkdownText = mFallbackMarkdown;
            mState.InvalidateTocCache();
        }
    }

    /** Loads a UTF-8 Markdown file from disk. Relative paths are automatically
     *  searched relative to the calling X-Plane plugin's root directory, binary
     *  directory, and the simulator working directory. Automatically configures
     *  baseDir for relative images and mtime disk hot-reloading. */
    bool LoadMarkdownFile(const std::string& pathOrRelPath)
    {
        mRequestedFilePath = pathOrRelPath;
        const std::string resolved = ResolvePluginPath(pathOrRelPath);
        if (!resolved.empty() && readUtf8File(resolved, mMarkdownText)) {
            mSourceFilePath = resolved;
            mBaseDir = extractParentDir(resolved);
            struct stat st;
            mLastMtime = (stat(resolved.c_str(), &st) == 0) ? st.st_mtime : 0;
            mAutoReloadAccum = 0.0f;
            mState.InvalidateTocCache();
            return true;
        }

        mSourceFilePath.clear();
        if (!mFallbackMarkdown.empty()) {
            mMarkdownText = mFallbackMarkdown;
        }
        mState.InvalidateTocCache();
        return false;
    }

    /** Reloads the active Markdown file from disk and clears cached Markdown textures. */
    bool ReloadDocument()
    {
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        ImGui::MarkdownImageService::ClearTextureCache();
#endif
        if (!mRequestedFilePath.empty()) {
            return LoadMarkdownFile(mRequestedFilePath);
        }
        mState.InvalidateTocCache();
        return false;
    }

    /** Configures an optional companion PDF manual path or URL (enables right-aligned [PDF] button).
     *  Local relative paths are resolved against the calling plugin's folder and shown only if found. */
    void SetCompanionPdfPath(const std::string& pdfPathOrUrl)
    {
        if (pdfPathOrUrl.empty()) {
            mPdfPath.clear();
            return;
        }
        if (pdfPathOrUrl.compare(0, 7, "http://") == 0 ||
            pdfPathOrUrl.compare(0, 8, "https://") == 0 ||
            pdfPathOrUrl.compare(0, 7, "file://") == 0)
        {
            mPdfPath = pdfPathOrUrl;
            return;
        }
        mPdfPath = ResolvePluginPath(pdfPathOrUrl);
    }

    const std::string& GetDocumentPath() const { return mSourceFilePath; }
    const std::string& GetBaseDir() const { return mBaseDir; }
    const std::string& GetCompanionPdfPath() const { return mPdfPath; }

#if defined(IMGEE_ATTRIBUTION_BADGE_DEFINED)
    /** Opt-in turnkey helper: defers opening (or focusing) a shared "ImGee User Guide"
     *  ImgDocWindow populated with ImGui::GetImGeeUserGuideMarkdown() (or GetAboutImGeeMarkdown()
     *  fallback; zero external .md files required; destroyed automatically inside ImgWindow::Shutdown()).
     *  Safe to call from inside buildInterface() or ImGeeBadge's on_click / on_open_guide callbacks. */
    static void OpenAboutImGee(const char* customMarkdownPath = nullptr)
    {
        const std::string customPath = (customMarkdownPath && customMarkdownPath[0])
            ? std::string(customMarkdownPath)
            : std::string();
#if defined(IMGEE_USER_GUIDE_LAUNCHER_DEFINED)
        const char* defaultMd    = ImGui::GetImGeeUserGuideMarkdown();
        const char* defaultTitle = "ImGee User Guide";
        static constexpr int kDefaultGuideW = 760;
        static constexpr int kDefaultGuideH = 600;
#else
        const char* defaultMd    = ImGui::GetAboutImGeeMarkdown();
        const char* defaultTitle = "About ImGee";
        static constexpr int kDefaultGuideW = 620;
        static constexpr int kDefaultGuideH = 520;
#endif
        const std::string mdText(defaultMd ? defaultMd : "");
        const std::string winTitle(defaultTitle);
        ImgWindow::DeferAction([customPath, mdText, winTitle]() {
            ImgDocWindow*& win = aboutImGeeWindowSlot();
            if (!win) {
                win = new ImgDocWindow(winTitle, kDefaultGuideW, kDefaultGuideH);
                win->SetFallbackMarkdown(mdText);
                if (!customPath.empty()) {
                    win->LoadMarkdownFile(customPath);
                } else {
                    win->SetMarkdownText(mdText);
                }
                ImgWindow::AddShutdownHandler(&ImgDocWindow::shutdownAboutImGeeWindow);
            } else if (!customPath.empty() && win->GetDocumentPath().empty()) {
                win->LoadMarkdownFile(customPath);
            }
            win->SetVisible(true);
            win->BringWindowToFront();
        });
    }

    /** Direct ImGeeAttributionConfig::on_click callback adapter that launches the
     *  searchable ImGee User Guide ImgDocWindow (optional userData: const char* path
     *  override, or nullptr for the built-in embedded guide). */
    static void OnClickOpenAboutImGee(void* userData)
    {
        OpenAboutImGee(static_cast<const char*>(userData));
    }

#if defined(IMGEE_USER_GUIDE_LAUNCHER_DEFINED)
    /** ImGeeOpenGuideCallback implementation auto-registered with ImGui::SetImGeeUserGuideLauncher()
     *  whenever contrib/ImgDocWindow.h is included. Opens or focuses the singleton searchable
     *  ImGee User Guide ImgDocWindow cleanly deferred out of buildInterface(). */
    static void LaunchImGeeUserGuide(const char* markdownText, const char* title, void* /*userData*/)
    {
        const std::string mdText = (markdownText && markdownText[0])
            ? std::string(markdownText)
            : std::string(ImGui::GetImGeeUserGuideMarkdown() ? ImGui::GetImGeeUserGuideMarkdown() : "");
        const std::string winTitle = (title && title[0]) ? std::string(title) : std::string("ImGee User Guide");
        ImgWindow::DeferAction([mdText, winTitle]() {
            ImgDocWindow*& win = aboutImGeeWindowSlot();
            if (!win) {
                win = new ImgDocWindow(winTitle, 760, 600);
                win->SetFallbackMarkdown(mdText);
                win->SetMarkdownText(mdText);
                ImgWindow::AddShutdownHandler(&ImgDocWindow::shutdownAboutImGeeWindow);
            } else {
                win->mDocTitle = winTitle;
                win->SetWindowTitle(winTitle);
                if (!mdText.empty()) {
                    win->SetMarkdownText(mdText);
                }
            }
            win->SetVisible(true);
            win->BringWindowToFront();
        });
    }
#endif
#endif

    // ------------------------------------------------------------------------
    // Viewer & Chrome State, Theme, Zoom & Navigation Accessors
    // ------------------------------------------------------------------------

    ImGui::DocumentViewerState&       GetViewerState()       { return mState; }
    const ImGui::DocumentViewerState& GetViewerState() const { return mState; }

    ImGui::DocumentViewerConfig&       GetViewerConfig()       { return mConfig; }
    const ImGui::DocumentViewerConfig& GetViewerConfig() const { return mConfig; }

#if defined(IMGUI_WINDOW_CHROME_H)
    ImGui::WindowChromeConfig&       GetChromeConfig()       { return mChromeConfig; }
    const ImGui::WindowChromeConfig& GetChromeConfig() const { return mChromeConfig; }

    ImGui::WindowChromeState&        GetChromeState()        { return mChromeState; }
    const ImGui::WindowChromeState&  GetChromeState() const  { return mChromeState; }
#endif

    void SetScaleWindowOnZoom(bool enable) { mScaleWindowOnZoom = enable; }
    bool GetScaleWindowOnZoom() const { return mScaleWindowOnZoom; }

    void SetEnableTopDragGrip(bool enable) { mEnableTopDragGrip = enable; }
    bool GetEnableTopDragGrip() const { return mEnableTopDragGrip; }

    void SetAutoReloadOnDiskChange(bool enable) { mAutoReloadOnDiskChange = enable; }
    bool GetAutoReloadOnDiskChange() const { return mAutoReloadOnDiskChange; }

    void SetZoom(float zoom, bool resizeWindow = false)
    {
        const float oldZoom = GetZoom();
        const bool changed = mState.viewport.SetZoom(zoom);
#if defined(IMGUI_WINDOW_CHROME_H)
        mChromeState.SetZoom(mState.viewport.zoom);
        mLastSyncedZoom = mState.viewport.zoom;
#endif
        if (changed) {
            SetCurrentZoomScale(mState.viewport.zoom);
            if (resizeWindow && mScaleWindowOnZoom) {
                ScaleWindowGeometry(oldZoom, mState.viewport.zoom);
            }
        }
    }
    float GetZoom() const
    {
#if defined(IMGUI_WINDOW_CHROME_H)
        return mChromeState.GetZoom();
#else
        return mState.viewport.zoom;
#endif
    }

    void SetTheme(int themeIndex)
    {
        mState.theme_index = ImClamp(themeIndex, 0, ImGui::DocumentViewerTheme_COUNT - 1);
#if defined(IMGUI_WINDOW_CHROME_H)
        mChromeState.theme_index = mState.theme_index;
        mLastSyncedTheme         = mState.theme_index;
#endif
        mDocThemeApplied = (mDocImGuiContext != nullptr);
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        if (mDocImGuiContext) ImGui::SetCurrentContext(mDocImGuiContext);
        if (ImGui::GetCurrentContext() != nullptr) {
#if defined(IMGUI_WINDOW_CHROME_H)
            ImGui::ApplyWindowChromeTheme(mChromeState.theme_index);
            const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
                *this, IsResizableDecoration(), mScaleWindowOnZoom, WindowAnchor::TopLeft());
            ImgWindowChrome::ApplyWindowBgAlpha(host, mChromeState);
#else
            ImGui::ApplyDocumentViewerTheme(
                mState.theme_index,
                mState.transparent_hud && IsSelfDecorated(),
                mState.window_opacity);
#endif
        }
        if (prevCtx) ImGui::SetCurrentContext(prevCtx);
    }
    int GetTheme() const { return mState.theme_index; }

    void SetWindowOpacity(float opacity)
    {
        mState.window_opacity = ImClamp(opacity, 0.10f, 1.00f);
#if defined(IMGUI_WINDOW_CHROME_H)
        mChromeState.glass_opacity = mState.window_opacity;
        mLastSyncedOpacity         = mState.window_opacity;
#endif
        SetTheme(mState.theme_index);
    }
    float GetWindowOpacity() const { return mState.window_opacity; }

    void SetTransparentHud(bool enable)
    {
        mState.transparent_hud = enable;
#if defined(IMGUI_WINDOW_CHROME_H)
        mChromeState.glass_on = enable;
        mLastSyncedGlass      = enable;
#endif
        SetTheme(mState.theme_index);
    }
    bool GetTransparentHud() const { return mState.transparent_hud; }

#if defined(IMGUI_WINDOW_CHROME_H)
    void SetOpaqueSaturation(float saturation)
    {
        mChromeState.opaque_saturation = ImClamp(saturation, 0.0f, 1.0f);
        mLastSyncedSat                 = mChromeState.opaque_saturation;
        SetTheme(mState.theme_index);
    }
    float GetOpaqueSaturation() const { return mChromeState.opaque_saturation; }
#endif

    // ------------------------------------------------------------------------
    // Single-Line Persistence Codec (Compatible with ImgWindowPrefs::Bind)
    // ------------------------------------------------------------------------

    static const char* CanonicalDocThemeName(int themeIndex)
    {
        switch (themeIndex) {
            case ImGui::DocumentViewerTheme_Charcoal: return "Charcoal";
            case ImGui::DocumentViewerTheme_Rusty:    return "Rusty";
            case ImGui::DocumentViewerTheme_Dark:     return "Dark";
            case ImGui::DocumentViewerTheme_Classic:  return "Classic";
            case ImGui::DocumentViewerTheme_Light:    return "Light";
            default:                                  return "Charcoal";
        }
    }

    static int CanonicalDocThemeFromName(
        const char* name,
        int fallback = ImGui::DocumentViewerTheme_Charcoal)
    {
        if (!name || !*name) return fallback;
        if (std::strcmp(name, "Charcoal") == 0) return ImGui::DocumentViewerTheme_Charcoal;
        if (std::strcmp(name, "Rusty")    == 0) return ImGui::DocumentViewerTheme_Rusty;
        if (std::strcmp(name, "Dark")     == 0) return ImGui::DocumentViewerTheme_Dark;
        if (std::strcmp(name, "Classic")  == 0) return ImGui::DocumentViewerTheme_Classic;
        if (std::strcmp(name, "Light")    == 0) return ImGui::DocumentViewerTheme_Light;
        return fallback;
    }

    /** Exports combined Layer-1 (geometry + 1.0x baseline + anchor + zoom + dock)
     *  and DocumentViewer / WindowChrome (theme + glass + opacity + saturation + cursors)
     *  state into a caller-supplied single-line ASCII buffer (zero heap allocation). */
    size_t ExportStateString(char* outBuf, size_t cap) const
    {
        if (!outBuf || cap == 0) return 0;
#if defined(IMGUI_WINDOW_CHROME_H)
        return ImgWindowChrome::ExportStateString(*this, mChromeState, outBuf, cap);
#else
        size_t pos = ExportWindowStateString(outBuf, cap);
        if (pos >= cap - 1) {
            outBuf[cap - 1] = '\0';
            return pos;
        }
        const int n = std::snprintf(
            outBuf + pos, cap - pos,
            ";theme=%s;glass=%d;alpha=%.2f;cur=%d",
            CanonicalDocThemeName(mState.theme_index),
            mState.transparent_hud ? 1 : 0,
            static_cast<double>(mState.window_opacity),
            mState.dynamic_cursors_enabled ? 1 : 0);
        if (n > 0) {
            const size_t avail = (cap - 1) - pos;
            pos += (static_cast<size_t>(n) < avail) ? static_cast<size_t>(n) : avail;
        }
        outBuf[pos] = '\0';
        return pos;
#endif
    }

    /** Exports combined Layer-1 + DocumentViewer state as a single newline-free
     *  ASCII string (auto-discovered by ImgWindowPrefs::Bind()). */
    std::string ExportStateString() const
    {
        char buf[512];
        const size_t n = ExportStateString(buf, sizeof(buf));
        return std::string(buf, n);
    }

    /** Restores combined Layer-1 + DocumentViewer / WindowChrome state from a string
     *  produced by ExportStateString(). Unknown keys are silently ignored. */
    bool ImportStateString(
        const char* str,
        WindowSanitizeMode sanitizeMode = WindowSanitizeMode::KeepVisibleMargin)
    {
        if (!str || !*str) return false;
#if defined(IMGUI_WINDOW_CHROME_H)
        const bool ok = ImgWindowChrome::ImportStateString(*this, mChromeState, str, sanitizeMode);
        if (ok) {
            syncViewerFromChrome();
            mDocThemeApplied = false;
        }
        return ok;
#else
        bool ok = ImportWindowStateString(str, sanitizeMode);
        bool docKeyFound = false;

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
            if (valLen == 0 || valLen >= 64) continue;

            char vbuf[64];
            std::memcpy(vbuf, val, valLen);
            vbuf[valLen] = '\0';

            if (keyLen == 5 && std::strncmp(tokStart, "theme", 5) == 0) {
                const int parsed = CanonicalDocThemeFromName(vbuf, -1);
                if (parsed >= 0) {
                    mState.theme_index = parsed;
                    docKeyFound = true;
                }
            } else if (keyLen == 5 && std::strncmp(tokStart, "glass", 5) == 0) {
                int g = 1;
                if (std::sscanf(vbuf, "%d", &g) == 1) {
                    mState.transparent_hud = (g != 0);
                    docKeyFound = true;
                }
            } else if (keyLen == 5 && std::strncmp(tokStart, "alpha", 5) == 0) {
                float a = 0.80f;
                if (std::sscanf(vbuf, "%f", &a) == 1 && a >= 0.10f && a <= 1.0f) {
                    mState.window_opacity = a;
                    docKeyFound = true;
                }
            } else if (keyLen == 3 && std::strncmp(tokStart, "cur", 3) == 0) {
                int c = 1;
                if (std::sscanf(vbuf, "%d", &c) == 1) {
                    mState.dynamic_cursors_enabled = (c != 0);
                    docKeyFound = true;
                }
            } else if (keyLen == 4 && std::strncmp(tokStart, "zoom", 4) == 0) {
                float z = 1.0f;
                if (std::sscanf(vbuf, "%f", &z) == 1 && z >= 0.25f && z <= 4.0f) {
                    mState.viewport.SetZoom(z);
                    docKeyFound = true;
                }
            }
        }

        if (ok || docKeyFound) {
            SetCurrentZoomScale(mState.viewport.zoom);
            SetImgCursorHandling(mState.dynamic_cursors_enabled);
            mDocThemeApplied = false;
            return true;
        }
        return false;
#endif
    }

    bool JumpToAnchor(const char* anchorOrSlug)
    {
        return ImGui::JumpToDocumentAnchor(mState, anchorOrSlug);
    }

    bool JumpToSection(int tocIndex)
    {
        return ImGui::JumpToDocumentHeading(mState, tocIndex);
    }

    /** Resolves a path against (1) direct path, (2) <PluginRoot>/<relPath>, and (3) <PluginBinDir>/<relPath>. */
    static std::string ResolvePluginPath(const std::string& pathOrRel)
    {
        if (pathOrRel.empty()) return std::string();
        if (fileExistsRegular(pathOrRel)) return pathOrRel;

        std::vector<std::string> roots;
        const XPLMPluginID myId = XPLMGetMyID();
        if (myId != XPLM_NO_PLUGIN_ID) {
            char rawPluginPath[512] = {0};
            XPLMGetPluginInfo(myId, nullptr, rawPluginPath, nullptr, nullptr);
            std::string pPath = normalizePluginPath(rawPluginPath);
            if (!pPath.empty()) {
                const std::string binDir = extractParentDir(pPath);
                if (!binDir.empty()) {
                    const std::string parentDir = extractParentDir(binDir);
                    if (!parentDir.empty()) roots.push_back(parentDir);
                    roots.push_back(binDir);
                }
            }
        }

        for (size_t i = 0; i < roots.size(); ++i) {
            const std::string candidate = joinPath(roots[i], pathOrRel);
            if (fileExistsRegular(candidate)) {
                return candidate;
            }
        }
        return std::string();
    }

protected:
    ImGuiWindowFlags_ beforeBegin() override
    {
#if defined(IMGUI_WINDOW_CHROME_H)
        reconcileChromeAndViewerState(false);
        if (mFirstRender || !mDocThemeApplied) {
            ImGui::ApplyWindowChromeTheme(mChromeState.theme_index);
            mDocThemeApplied = true;
        }
        const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
            *this, IsResizableDecoration(), mScaleWindowOnZoom, WindowAnchor::TopLeft());
        ImgWindowChrome::PrepareFrameStyle(*this, host, mChromeState);
#else
        if (mFirstRender || !mDocThemeApplied) {
            ImGui::ApplyDocumentViewerTheme(
                mState.theme_index,
                mState.transparent_hud && IsSelfDecorated(),
                mState.window_opacity);
            mDocThemeApplied = true;
        }
#endif
        return static_cast<ImGuiWindowFlags_>(
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    }

    float getFontAdjust() const override
    {
#if defined(IMGUI_WINDOW_CHROME_H)
        return mChromeState.GetZoom();
#else
        return mState.viewport.zoom;
#endif
    }

    /** Optional subclass notification hooks (e.g. to persist settings or sync menu checkmarks) */
    virtual void onDocumentClosed() {}
    virtual void onDocumentZoomChanged(float /*oldZoom*/, float /*newZoom*/) {}
    virtual void onDocumentThemeChanged(int /*themeIndex*/, bool /*transparentHud*/, float /*opacity*/) {}

    void buildInterface() override
    {
        mDocImGuiContext = ImGui::GetCurrentContext();
        mState.is_open = true;

        // 0. Optional throttled mtime hot-reload when editing Markdown files on disk
        if (mAutoReloadOnDiskChange && !mSourceFilePath.empty()) {
            mAutoReloadAccum += ImGui::GetIO().DeltaTime;
            if (mAutoReloadAccum >= 1.0f) {
                mAutoReloadAccum = 0.0f;
                struct stat st;
                if (stat(mSourceFilePath.c_str(), &st) == 0 && st.st_mtime != mLastMtime) {
                    ReloadDocument();
                }
            }
        }

#if defined(IMGUI_WINDOW_CHROME_H)
        // 1. Reconcile any post-build Tier-3 wheel edits (or direct state mutations) from last frame
        reconcileChromeAndViewerState(true);

        // 2. Sync live WindowChrome config from DocumentViewer config & title
        const std::string resolvedTitle = (mConfig.title && mConfig.title[0] != '\0')
            ? std::string(mConfig.title)
            : (!mDocTitle.empty()
                ? mDocTitle
                : (!mState._auto_doc_title.empty() ? mState._auto_doc_title : std::string("Documentation")));
        mChromeConfig.title                = resolvedTitle.c_str();
        mChromeConfig.enable_row1          = mEnableTopDragGrip;
        mChromeConfig.enable_close_button  = mConfig.showCloseButton;
        mChromeConfig.enable_popout_button = mConfig.showPopOutButton;
        mChromeConfig.enable_fit           = mConfig.showFitButton;
        mChromeConfig.enable_cursor_toggle = mConfig.showCursorToggle;
        mChromeConfig.enable_theme         = mConfig.showThemePicker;
        mChromeConfig.enable_glass         = mConfig.showOpacityControls;
        mChromeConfig.enable_opacity       = mConfig.showOpacityControls;
        mChromeConfig.show_separator       = !mConfig.showHeaderRow2;

        const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
            *this, IsResizableDecoration(), mScaleWindowOnZoom, WindowAnchor::TopLeft());

        // 3. Draw unified WindowChrome backdrop + Row 1 (+ Flavor C [Gear] overlay drawer)
        ImGui::DrawWindowChromeBackdrop(host, mChromeState);
        ImGui::WindowChromeActions act = ImGui::DrawWindowChromeBar(mChromeConfig, host, mChromeState);

        // Include DocumentViewer's own fixed-1.0x Row 2 & Footer height in unscaled chrome math
        // so ApplyActions() calls SetUnscaledChrome() once with the exact total before any resize/[Fit].
        float extraDocChromeH = 0.0f;
        if (mConfig.showHeaderRow2) {
            extraDocChromeH += ImGui::GetFrameHeightWithSpacing() + 4.0f;
        }
        if (mConfig.showFooter) {
            extraDocChromeH += ImGui::GetTextLineHeightWithSpacing() + 6.0f;
        }
        if (act.measured_chrome_h > 0.0f) {
            act.measured_chrome_h += extraDocChromeH;
        }

        ImgWindowChrome::ApplyActions(*this, mChromeConfig, host, mChromeState, act, true, false);

        // Sync chrome edits back into DocumentViewerState and fire legacy subclass hooks
        syncViewerFromChrome();
        if (act.zoom_committed) {
            MarkUserStateDirty();
            onDocumentZoomChanged(act.from_zoom, act.to_zoom);
        }
        if (act.theme_changed || act.glass_changed || act.opacity_changed) {
            MarkUserStateDirty();
            onDocumentThemeChanged(mState.theme_index, mState.transparent_hud, mState.window_opacity);
        }
        if (act.cursors_changed) {
            if (!mChromeState.dynamic_cursors) {
                ImGui::GetIO().MouseDrawCursor = false;
            }
            MarkUserStateDirty();
        }

        // 4. Configure DocumentViewer as sleek Row 2 ([Contents] [Reset] [Find] ... [Reload] [PDF])
        //    + Nx zoomed Markdown viewport + 1.0x footer (zero duplicate Row-1 or appearance controls)
        ImGui::DocumentViewerConfig cfg = mConfig;
        cfg.title               = resolvedTitle.c_str();
        if ((!cfg.baseDir || cfg.baseDir[0] == '\0') && !mBaseDir.empty()) {
            cfg.baseDir = mBaseDir.c_str();
        }
        if ((!cfg.externalPdfPath || cfg.externalPdfPath[0] == '\0') && !mPdfPath.empty()) {
            cfg.externalPdfPath = mPdfPath.c_str();
        }
        cfg.isPoppedOut         = host.is_popped_out;
        cfg.isInVr              = host.is_in_vr;
        cfg.showHeaderRow1      = false;
        cfg.showTitle           = false;
        cfg.showCloseButton     = false;
        cfg.showPopOutButton    = false;
        cfg.showOpacityControls = false;
        cfg.showThemePicker     = false;
        cfg.userData            = this;
        cfg.onCloseRequested    = &ImgDocWindow::cbCloseRequested;
        cfg.onReloadRequested   = &ImgDocWindow::cbReloadRequested;

        // Tier-3 ImgWindowChrome::ApplyActions owns Cmd/Ctrl + Wheel zoom cleanly without scroll-leak
        mState.viewport.enable_ctrl_wheel = false;

        ImGui::DocumentViewer(
            "##img_doc_window_viewer",
            mMarkdownText.c_str(),
            mMarkdownText.size(),
            mState,
            &cfg,
            ImVec2(0.0f, 0.0f));

        if (act.close_requested) {
            cbCloseRequested(this);
        }
#else
        // Fallback path when WindowChrome is explicitly disabled at compile time
        ClearWindowDragArea();
        SetUnscaledChrome(0, kDefaultChromeH);

        ImGui::DocumentViewerConfig cfg = mConfig;
        if (!cfg.title || cfg.title[0] == '\0') {
            cfg.title = mDocTitle.c_str();
        }
        if ((!cfg.baseDir || cfg.baseDir[0] == '\0') && !mBaseDir.empty()) {
            cfg.baseDir = mBaseDir.c_str();
        }
        if ((!cfg.externalPdfPath || cfg.externalPdfPath[0] == '\0') && !mPdfPath.empty()) {
            cfg.externalPdfPath = mPdfPath.c_str();
        }
        cfg.isPoppedOut           = IsPoppedOut();
        cfg.isInVr                = IsInVR();
        cfg.showOpacityControls   = mConfig.showOpacityControls && IsSelfDecorated();
        cfg.showPopOutButton      = mConfig.showPopOutButton && !cfg.isInVr;
        cfg.userData              = this;
        cfg.onZoomChanged         = &ImgDocWindow::cbZoomChanged;
        cfg.onFitRequested        = &ImgDocWindow::cbFitRequested;
        cfg.onCursorToggled       = &ImgDocWindow::cbCursorToggled;
        cfg.onPopOutToggled       = &ImgDocWindow::cbPopOutToggled;
        cfg.onVrRequested         = &ImgDocWindow::cbVrRequested;
        cfg.onCloseRequested      = &ImgDocWindow::cbCloseRequested;
        cfg.onReloadRequested     = &ImgDocWindow::cbReloadRequested;
        cfg.onTransparencyToggled = &ImgDocWindow::cbTransparencyToggled;
        cfg.onOpacityChanged      = &ImgDocWindow::cbOpacityChanged;
        cfg.onThemeChanged        = &ImgDocWindow::cbThemeChanged;

        ImGui::DocumentViewer(
            "##img_doc_window_viewer",
            mMarkdownText.c_str(),
            mMarkdownText.size(),
            mState,
            &cfg,
            ImVec2(0.0f, 0.0f));
#endif
    }

private:
    void initDocWindow(const std::string& windowTitle, int initW, int initH, bool cursors)
    {
        mDocTitle = windowTitle;
        SetWindowTitle(windowTitle);
        SetWindowResizingLimits(kDefaultMinWidth, kDefaultMinHeight, kDefaultMaxWidth, kDefaultMaxHeight);
        SetUnscaledChrome(0, kDefaultChromeH);
        SetBaselineWindowSize(initW, initH);

        mState.dynamic_cursors_enabled = cursors;
        mState.transparent_hud         = IsSelfDecorated();

        mConfig.showFitButton    = true;
        mConfig.showCursorToggle = true;
        mConfig.showPopOutButton = true;
        mConfig.showVrButton     = false;
        mConfig.showCloseButton  = true;
        mConfig.showFooter       = true;

#if defined(IMGUI_WINDOW_CHROME_H)
        mChromeConfig.tier         = ImGui::WindowChromeTier::Panel;
#if defined(IMGEE_WINDOW_CHROME_ROW2_MODE_DEFINED)
        mChromeConfig.row2_mode    = ImGui::WindowChromeRow2Mode::OverlayDrawer;
#endif
        mChromeConfig.width_policy = ImGui::WindowChromeWidthPolicy::AdaptiveCollapse;
        mChromeConfig.title        = mDocTitle.c_str();
        mChromeConfig.min_zoom     = 0.50f;
        mChromeConfig.max_zoom     = 2.50f;

        mChromeState.viewport.min_zoom = 0.50f;
        mChromeState.viewport.max_zoom = 2.50f;
        mChromeState.theme_index       = mState.theme_index;
        mChromeState.glass_on          = mState.transparent_hud;
        mChromeState.glass_opacity     = mState.window_opacity;
        mChromeState.opaque_saturation = 1.00f;
        mChromeState.dynamic_cursors   = cursors;

        mLastSyncedZoom    = mChromeState.GetZoom();
        mLastSyncedTheme   = mChromeState.theme_index;
        mLastSyncedGlass   = mChromeState.glass_on;
        mLastSyncedOpacity = mChromeState.glass_opacity;
        mLastSyncedSat     = mChromeState.opaque_saturation;
#endif

        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        ImGuiContext* ownCtx  = getOwnImGuiContext();
        if (ownCtx) {
            mDocImGuiContext = ownCtx;
            ImGui::SetCurrentContext(ownCtx);
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
#if defined(IMGUI_WINDOW_CHROME_H)
            ImGui::ApplyWindowChromeTheme(mChromeState.theme_index);
            const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
                *this, IsResizableDecoration(), mScaleWindowOnZoom, WindowAnchor::TopLeft());
            ImgWindowChrome::ApplyWindowBgAlpha(host, mChromeState);
#else
            ImGui::ApplyDocumentViewerTheme(
                mState.theme_index,
                mState.transparent_hud && IsSelfDecorated(),
                mState.window_opacity);
#endif
        }
        if (prevCtx) {
            ImGui::SetCurrentContext(prevCtx);
        }
    }

    ImGuiContext* getOwnImGuiContext() const
    {
        return GetImGuiContext();
    }

#if defined(IMGUI_WINDOW_CHROME_H)
    void syncViewerFromChrome()
    {
        mState.viewport.SetZoom(mChromeState.GetZoom());
        mState.theme_index             = mChromeState.theme_index;
        mState.transparent_hud         = mChromeState.glass_on;
        mState.window_opacity          = mChromeState.glass_opacity;
        mState.dynamic_cursors_enabled = mChromeState.dynamic_cursors;

        mLastSyncedZoom    = mChromeState.GetZoom();
        mLastSyncedTheme   = mChromeState.theme_index;
        mLastSyncedGlass   = mChromeState.glass_on;
        mLastSyncedOpacity = mChromeState.glass_opacity;
        mLastSyncedSat     = mChromeState.opaque_saturation;
    }

    void reconcileChromeAndViewerState(bool fireCallbacks)
    {
        // Reconcile zoom (e.g. post-build Tier-3 Cmd/Ctrl+Wheel edited mChromeState, or caller edited mState)
        const float chromeZ = mChromeState.GetZoom();
        const float viewerZ = mState.viewport.zoom;
        if (std::fabs(chromeZ - viewerZ) > 0.0005f) {
            if (std::fabs(viewerZ - mLastSyncedZoom) <= 0.0005f) {
                // mChromeState moved (e.g. Tier-3 Cmd/Ctrl+Wheel)
                if (!mPendingZoomCallback) {
                    mPendingZoomCbOld = viewerZ;
                }
                mState.viewport.SetZoom(chromeZ);
                mLastSyncedZoom      = mState.viewport.zoom;
                mPendingZoomCallback = true;
            } else {
                // Caller mutated mState.viewport.zoom directly
                mChromeState.SetZoom(viewerZ);
                SetCurrentZoomScale(mChromeState.GetZoom());
                mLastSyncedZoom = mChromeState.GetZoom();
            }
        }

        // Reconcile appearance (e.g. post-build Tier-3 Option/Alt+Wheel edited glass_opacity / opaque_saturation)
        if (mChromeState.theme_index != mLastSyncedTheme) {
            mState.theme_index    = mChromeState.theme_index;
            mLastSyncedTheme      = mChromeState.theme_index;
            mPendingThemeCallback = true;
        } else if (mState.theme_index != mLastSyncedTheme) {
            mChromeState.theme_index = mState.theme_index;
            mLastSyncedTheme         = mState.theme_index;
            mDocThemeApplied         = false;
        }

        if (mChromeState.glass_on != mLastSyncedGlass) {
            mState.transparent_hud = mChromeState.glass_on;
            mLastSyncedGlass       = mChromeState.glass_on;
            mPendingThemeCallback  = true;
        } else if (mState.transparent_hud != mLastSyncedGlass) {
            mChromeState.glass_on = mState.transparent_hud;
            mLastSyncedGlass      = mState.transparent_hud;
        }

        if (std::fabs(mChromeState.glass_opacity - mLastSyncedOpacity) > 0.0005f) {
            mState.window_opacity = mChromeState.glass_opacity;
            mLastSyncedOpacity    = mChromeState.glass_opacity;
            mPendingThemeCallback = true;
        } else if (std::fabs(mState.window_opacity - mLastSyncedOpacity) > 0.0005f) {
            mChromeState.glass_opacity = mState.window_opacity;
            mLastSyncedOpacity         = mState.window_opacity;
        }

        if (std::fabs(mChromeState.opaque_saturation - mLastSyncedSat) > 0.0005f) {
            mLastSyncedSat        = mChromeState.opaque_saturation;
            mPendingThemeCallback = true;
        }

        if (fireCallbacks) {
            if (mPendingZoomCallback) {
                const float oldZ     = mPendingZoomCbOld;
                mPendingZoomCallback = false;
                onDocumentZoomChanged(oldZ, mState.viewport.zoom);
            }
            if (mPendingThemeCallback) {
                mPendingThemeCallback = false;
                onDocumentThemeChanged(mState.theme_index, mState.transparent_hud, mState.window_opacity);
            }
        }
    }
#endif

    // ------------------------------------------------------------------------
    // Static DocumentViewer Callback Trampolines
    // ------------------------------------------------------------------------

    static void cbZoomChanged(float oldZoom, float newZoom, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->SetCurrentZoomScale(newZoom);
        if (self->mScaleWindowOnZoom && std::fabs(newZoom - oldZoom) > 0.001f) {
            self->ScaleWindowGeometry(oldZoom, newZoom);
        }
        self->MarkUserStateDirty();
        self->onDocumentZoomChanged(oldZoom, newZoom);
    }

    static void cbFitRequested(float currentZoom, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->SetCurrentZoomScale(currentZoom);
        self->FitToBaselineOrUndo();
        self->MarkUserStateDirty();
    }

    static void cbCursorToggled(bool cursorsEnabled, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->SetImgCursorHandling(cursorsEnabled);
        if (!cursorsEnabled) {
            ImGui::GetIO().MouseDrawCursor = false;
        }
        self->MarkUserStateDirty();
    }

    static void cbPopOutToggled(bool wantPopOut, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->DeferPositioningMode(wantPopOut ? xplm_WindowPopOut : xplm_WindowPositionFree, -1);
    }

    static void cbVrRequested(void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->DeferPositioningMode(xplm_WindowVR, -1);
    }

    static void cbCloseRequested(void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->SetVisible(false);
        self->onDocumentClosed();
    }

    static void cbReloadRequested(void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->ReloadDocument();
    }

    static void cbTransparencyToggled(bool transparentHud, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->MarkUserStateDirty();
        self->onDocumentThemeChanged(self->mState.theme_index, transparentHud, self->mState.window_opacity);
    }

    static void cbOpacityChanged(float opacity, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->MarkUserStateDirty();
        self->onDocumentThemeChanged(self->mState.theme_index, self->mState.transparent_hud, opacity);
    }

    static void cbThemeChanged(int themeIndex, void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->MarkUserStateDirty();
        self->onDocumentThemeChanged(themeIndex, self->mState.transparent_hud, self->mState.window_opacity);
    }

    // ------------------------------------------------------------------------
    // Small Filesystem Helpers
    // ------------------------------------------------------------------------

    static bool fileExistsRegular(const std::string& p)
    {
        if (p.empty()) return false;
        struct stat st;
        return (stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode));
    }

    static bool readUtf8File(const std::string& p, std::string& out)
    {
        FILE* fp = std::fopen(p.c_str(), "rb");
        if (!fp) return false;
        if (std::fseek(fp, 0, SEEK_END) != 0) {
            std::fclose(fp);
            return false;
        }
        const long sz = std::ftell(fp);
        if (sz < 0 || std::fseek(fp, 0, SEEK_SET) != 0) {
            std::fclose(fp);
            return false;
        }
        std::string buf;
        if (sz > 0) {
            buf.resize(static_cast<size_t>(sz));
            const size_t n = std::fread(&buf[0], 1, static_cast<size_t>(sz), fp);
            buf.resize(n);
        }
        std::fclose(fp);
        out.swap(buf);
        return true;
    }

    static std::string extractParentDir(const std::string& p)
    {
        if (p.empty()) return std::string();
        size_t end = p.size();
        while (end > 1 && (p[end - 1] == '/' || p[end - 1] == '\\')) {
            --end;
        }
        const size_t slash = p.find_last_of("/\\", end - 1);
        if (slash == std::string::npos) return std::string();
        return (slash == 0) ? p.substr(0, 1) : p.substr(0, slash);
    }

    static std::string joinPath(const std::string& dir, const std::string& rel)
    {
        if (dir.empty()) return rel;
        if (rel.empty()) return dir;
        const char back = dir[dir.size() - 1];
        if (back == '/' || back == '\\') return dir + rel;
        return dir + "/" + rel;
    }

    static std::string normalizePluginPath(const char* raw)
    {
        if (!raw || raw[0] == '\0') return std::string();
        std::string s(raw);
#if defined(__APPLE__) || defined(__MACH__)
        // Convert legacy macOS HFS colon-delimited XPLM paths if XPLM_USE_NATIVE_PATHS was not enabled
        if (s.find('/') == std::string::npos && s.find(':') != std::string::npos) {
            const size_t firstColon = s.find(':');
            std::string tail = s.substr(firstColon);
            for (size_t i = 0; i < tail.size(); ++i) {
                if (tail[i] == ':') tail[i] = '/';
            }
            if (fileExistsRegular(tail)) {
                return tail;
            }
            std::string vol = "/Volumes/" + s.substr(0, firstColon) + tail;
            if (fileExistsRegular(vol)) {
                return vol;
            }
        }
#endif
        return s;
    }

#if defined(IMGEE_ATTRIBUTION_BADGE_DEFINED)
    static ImgDocWindow*& aboutImGeeWindowSlot()
    {
        static ImgDocWindow* s_AboutWin = nullptr;
        return s_AboutWin;
    }

    static void shutdownAboutImGeeWindow()
    {
        ImgDocWindow*& win = aboutImGeeWindowSlot();
        if (win) {
            delete win;
            win = nullptr;
        }
    }
#endif

    std::string                 mDocTitle;
    std::string                 mMarkdownText;
    std::string                 mFallbackMarkdown;
    std::string                 mRequestedFilePath;
    std::string                 mSourceFilePath;
    std::string                 mBaseDir;
    std::string                 mPdfPath;
    ImGui::DocumentViewerState  mState;
    ImGui::DocumentViewerConfig mConfig{};
    ImGuiContext*               mDocImGuiContext = nullptr;

#if defined(IMGUI_WINDOW_CHROME_H)
    ImGui::WindowChromeConfig   mChromeConfig;
    ImGui::WindowChromeState    mChromeState;
    float                       mLastSyncedZoom       = 1.00f;
    int                         mLastSyncedTheme      = ImGui::DocumentViewerTheme_Charcoal;
    bool                        mLastSyncedGlass      = true;
    float                       mLastSyncedOpacity    = 0.95f;
    float                       mLastSyncedSat        = 1.00f;
    bool                        mPendingZoomCallback  = false;
    float                       mPendingZoomCbOld     = 1.00f;
    bool                        mPendingThemeCallback = false;
#endif

    bool   mScaleWindowOnZoom      = true;
    bool   mEnableTopDragGrip      = true;
    bool   mAutoReloadOnDiskChange = true;
    bool   mDocThemeApplied        = false;
    time_t mLastMtime              = 0;
    float  mAutoReloadAccum        = 0.0f;
};

// Auto-register ImgDocWindow as ImGee's built-in User Guide launcher whenever both headers
// are present so every ImGeeBadge InfoBox automatically displays "Open ImGee User Guide"
// with zero per-plugin wiring (preserving any custom launcher registered earlier).
#if defined(IMGEE_USER_GUIDE_LAUNCHER_DEFINED) && !defined(IMGWINDOW_USER_GUIDE_LAUNCHER_AUTOWIRED)
#define IMGWINDOW_USER_GUIDE_LAUNCHER_AUTOWIRED
namespace ImgWindowDocBridge {
    struct AutoWireImGeeUserGuideLauncher {
        AutoWireImGeeUserGuideLauncher() {
            if (ImGui::GetImGeeUserGuideLauncher() == nullptr) {
                ImGui::SetImGeeUserGuideLauncher(&ImgDocWindow::LaunchImGeeUserGuide, nullptr);
            }
        }
    };
    static AutoWireImGeeUserGuideLauncher s_AutoWireImGeeUserGuideLauncher;
} // namespace ImgWindowDocBridge
#endif

#endif // defined(IMGUI_DOC_VIEWER_H)

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGWINDOW_CONTRIB_IMGDOCWINDOW_H
