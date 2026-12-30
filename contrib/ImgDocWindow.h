// ============================================================================
// ImgWindow Contrib: Turnkey X-Plane Markdown Manual Window (ImgDocWindow.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Optional header-only X-Plane convenience wrapper subclassing ImgWindow and
// hosting ImGee's standalone ImGui::DocumentViewer (contrib/imgee.h).
//
// Automatically wires X-Plane window chrome and lifecycle callbacks:
//   - Proportional window resizing on zoom & [Fit] (via ScaleWindowGeometry /
//     ResizeToScale with unscaled 1.0x header + footer chrome)
//   - Deferred flight-loop Pop-Out <-> In-Sim <-> VR window mode transitions
//     with automatic in-sim boxel geometry save/restore
//   - Self-decorated top avionics drag grip (kept clear of Row 1 controls)
//   - Dynamic ImGui cursor toggle (SetImgCursorHandling)
//   - Plugin-relative Markdown & companion PDF path resolution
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

#if defined(IMGUI_DOC_VIEWER_H)

#include <XPLMDisplay.h>
#include <XPLMProcessing.h>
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
    static constexpr int kDefaultChromeH   = 72;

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

    ~ImgDocWindow() override
    {
#if defined(XPLM210)
        if (mFlightLoopId) {
            XPLMDestroyFlightLoop(mFlightLoopId);
            mFlightLoopId = nullptr;
        }
#else
        if (mLegacyFlightLoopRegistered) {
            XPLMUnregisterFlightLoopCallback(&ImgDocWindow::flightLoopCB, this);
            mLegacyFlightLoopRegistered = false;
        }
#endif
    }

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

    /** Configures an optional companion PDF manual path or URL (enables [PDF] button in Row 1).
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
    // Viewer State, Theme, Zoom & Navigation Accessors
    // ------------------------------------------------------------------------

    ImGui::DocumentViewerState&       GetViewerState()       { return mState; }
    const ImGui::DocumentViewerState& GetViewerState() const { return mState; }

    ImGui::DocumentViewerConfig&       GetViewerConfig()       { return mConfig; }
    const ImGui::DocumentViewerConfig& GetViewerConfig() const { return mConfig; }

    void SetScaleWindowOnZoom(bool enable) { mScaleWindowOnZoom = enable; }
    bool GetScaleWindowOnZoom() const { return mScaleWindowOnZoom; }

    void SetEnableTopDragGrip(bool enable) { mEnableTopDragGrip = enable; }
    bool GetEnableTopDragGrip() const { return mEnableTopDragGrip; }

    void SetAutoReloadOnDiskChange(bool enable) { mAutoReloadOnDiskChange = enable; }
    bool GetAutoReloadOnDiskChange() const { return mAutoReloadOnDiskChange; }

    void SetZoom(float zoom, bool resizeWindow = false)
    {
        const float oldZoom = mState.viewport.zoom;
        if (mState.viewport.SetZoom(zoom)) {
            SetCurrentZoomScale(mState.viewport.zoom);
            if (resizeWindow && mScaleWindowOnZoom) {
                ScaleWindowGeometry(oldZoom, mState.viewport.zoom);
            }
        }
    }
    float GetZoom() const { return mState.viewport.zoom; }

    void SetTheme(int themeIndex)
    {
        mState.theme_index = ImClamp(themeIndex, 0, ImGui::DocumentViewerTheme_COUNT - 1);
        mDocThemeApplied = (mDocImGuiContext != nullptr);
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        if (mDocImGuiContext) ImGui::SetCurrentContext(mDocImGuiContext);
        ImGui::ApplyDocumentViewerTheme(
            mState.theme_index,
            mState.transparent_hud && IsSelfDecorated(),
            mState.window_opacity);
        if (prevCtx) ImGui::SetCurrentContext(prevCtx);
    }
    int GetTheme() const { return mState.theme_index; }

    void SetWindowOpacity(float opacity)
    {
        mState.window_opacity = ImClamp(opacity, 0.10f, 1.00f);
        SetTheme(mState.theme_index);
    }
    float GetWindowOpacity() const { return mState.window_opacity; }

    void SetTransparentHud(bool enable)
    {
        mState.transparent_hud = enable;
        SetTheme(mState.theme_index);
    }
    bool GetTransparentHud() const { return mState.transparent_hud; }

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
     *  and DocumentViewer (theme + glass + opacity + dynamic cursors) state into
     *  a caller-supplied single-line ASCII buffer (zero heap allocation). */
    size_t ExportStateString(char* outBuf, size_t cap) const
    {
        if (!outBuf || cap == 0) return 0;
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
    }

    /** Exports combined Layer-1 + DocumentViewer state as a single newline-free
     *  ASCII string (auto-discovered by ImgWindowPrefs::Bind()). */
    std::string ExportStateString() const
    {
        char buf[512];
        const size_t n = ExportStateString(buf, sizeof(buf));
        return std::string(buf, n);
    }

    /** Restores combined Layer-1 + DocumentViewer state from a string produced by
     *  ExportStateString(). Unknown keys are silently ignored for forward compatibility. */
    bool ImportStateString(
        const char* str,
        WindowSanitizeMode sanitizeMode = WindowSanitizeMode::KeepVisibleMargin)
    {
        if (!str || !*str) return false;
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
        if (mFirstRender || !mDocThemeApplied) {
            ImGui::ApplyDocumentViewerTheme(
                mState.theme_index,
                mState.transparent_hud && IsSelfDecorated(),
                mState.window_opacity);
            mDocThemeApplied = true;
        }
        return static_cast<ImGuiWindowFlags_>(
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    }

    float getFontAdjust() const override
    {
        return mState.viewport.zoom;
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

        // 1. Canonical full-width Row-1 title/drag bar when self-decorated and not popped out
        //    (both 2D in-sim and VR; native OS titlebar owns Row 1 when popped out).
        const bool isPoppedOut       = IsPoppedOut();
        const bool isInVr            = IsInVR();
        const bool isSelfDecor       = IsSelfDecorated();
        const bool isSelfResizable2D = IsInsideSim() && (GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable);
        const bool showCanonicalRow1 = mEnableTopDragGrip && isSelfDecor && !isPoppedOut;

        const ImGuiStyle& style = ImGui::GetStyle();
        const float padX   = isSelfResizable2D ? 16.0f : (showCanonicalRow1 ? (std::max)(8.0f, style.WindowPadding.x) : 0.0f);
        const float padBot = isSelfResizable2D ? (mConfig.showFooterCloseButton ? 16.0f : 3.0f) : 0.0f;

        float contentTopY = isSelfResizable2D ? 10.0f : 0.0f;
        if (showCanonicalRow1) {
            contentTopY = renderCanonicalTitleDragBar(padX, isSelfResizable2D, isInVr);
            SetUnscaledChrome(0, kDefaultChromeH + 26);
        } else {
            ClearWindowDragArea();
            SetUnscaledChrome(0, kDefaultChromeH);
        }

        // 2. Sync live X-Plane host state into DocumentViewerConfig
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
        cfg.isPoppedOut         = isPoppedOut;
        cfg.isInVr              = isInVr;
        cfg.showOpacityControls = mConfig.showOpacityControls && isSelfDecor;
        if (showCanonicalRow1) {
            // Canonical Row 1 already renders [X], centered Title, and [Pop-Out] (2D only).
            cfg.showTitle        = false;
            cfg.showCloseButton  = false;
            cfg.showPopOutButton = false;
        } else if (isPoppedOut) {
            // Native OS titlebar owns Title and [X]; surface [Pop-In] on the right of the control row.
            cfg.showTitle        = false;
            cfg.showCloseButton  = false;
            cfg.showPopOutButton = mConfig.showPopOutButton;
        } else {
            cfg.showPopOutButton = mConfig.showPopOutButton && !isInVr;
        }
        cfg.userData            = this;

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

        // 3. Position DocumentViewer cleanly below Row 1 (and inset inside X-Plane's 15px
        //    self-resize border on left/right in 2D in-sim so controls stay 100% clickable).
        ImVec2 viewerSize(0.0f, 0.0f);
        if (showCanonicalRow1 || isSelfResizable2D) {
            const ImVec2 winSz = ImGui::GetWindowSize();
            ImGui::SetCursorPos(ImVec2(padX, contentTopY));
            viewerSize = ImVec2(
                (std::max)(64.0f, winSz.x - padX * 2.0f),
                (std::max)(64.0f, winSz.y - contentTopY - padBot));
        }

        // 4. Render composite left-Zoom header + Nx zoomed Markdown viewport + 1.0x footer
        ImGui::DocumentViewer(
            "##img_doc_window_viewer",
            mMarkdownText.c_str(),
            mMarkdownText.size(),
            mState,
            &cfg,
            viewerSize);
    }

private:
    void initDocWindow(const std::string& windowTitle, int initW, int initH, bool cursors)
    {
        mDocTitle = windowTitle;
        SetWindowTitle(windowTitle);
        SetWindowResizingLimits(kDefaultMinWidth, kDefaultMinHeight, kDefaultMaxWidth, kDefaultMaxHeight);
        SetUnscaledChrome(0, kDefaultChromeH + (IsSelfDecorated() ? 26 : 0));
        SetBaselineWindowSize(initW, initH);

        mState.dynamic_cursors_enabled = cursors;
        mState.transparent_hud         = IsSelfDecorated();

        mConfig.showFitButton    = true;
        mConfig.showCursorToggle = true;
        mConfig.showPopOutButton = true;
        mConfig.showVrButton     = false;
        mConfig.showCloseButton  = true;
        mConfig.showFooter       = true;

        GetWindowGeometry(mSavedSimLeft, mSavedSimTop, mSavedSimRight, mSavedSimBottom);
        mHasSavedSimGeometry = (mSavedSimRight > mSavedSimLeft && mSavedSimTop > mSavedSimBottom);

        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        ImGuiContext* ownCtx  = getOwnImGuiContext();
        if (ownCtx) {
            mDocImGuiContext = ownCtx;
            ImGui::SetCurrentContext(ownCtx);
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            ImGui::ApplyDocumentViewerTheme(
                mState.theme_index,
                mState.transparent_hud && IsSelfDecorated(),
                mState.window_opacity);
        }
        if (prevCtx) {
            ImGui::SetCurrentContext(prevCtx);
        }
    }

    ImGuiContext* getOwnImGuiContext() const
    {
        return GetImGuiContext();
    }

    float renderCanonicalTitleDragBar(float padX, bool isSelfResizable2D, bool inVR)
    {
        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);

        const ImGuiStyle& style  = ImGui::GetStyle();
        const ImVec2      winPos = ImGui::GetWindowPos();
        const ImVec2      winSz  = ImGui::GetWindowSize();
        ImDrawList*       dl     = ImGui::GetWindowDrawList();

        const ImVec4 winBg     = style.Colors[ImGuiCol_WindowBg];
        const bool   isLightBg = (winBg.x * 0.299f + winBg.y * 0.587f + winBg.z * 0.114f) > 0.55f;

        // Start at y = 8 on SelfDecoratedResizable 2D windows so y = 0..5 stays reserved for
        // X-Plane's top self-resize grab strip; compact 20px bar height matches FWL/RFC Row 1.
        const float topBarY  = isSelfResizable2D ? 8.0f : (std::max)(6.0f, style.WindowPadding.y * 0.75f);
        const float barItemH = 20.0f;
        const float closeW   = 22.0f;
        const bool  showClose    = mConfig.showCloseButton;
        const bool  showPopOut   = mConfig.showPopOutButton && !inVR;
        const bool  showVrFollow = inVR;
        const float leftBtnsW    = showClose ? closeW : 0.0f;
        const float rightBtnW    = (showPopOut || showVrFollow) ? 22.0f : 0.0f;

        // 1. Far-left [X] Close button (rendered in both 2D in-sim and VR)
        if (showClose) {
            ImGui::SetCursorPos(ImVec2(padX, topBarY));
            ImGui::PushStyleColor(ImGuiCol_Button, isLightBg ? ImVec4(0.76f, 0.78f, 0.82f, 0.55f) : ImVec4(0.32f, 0.34f, 0.38f, 0.38f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.24f, 0.24f, 0.92f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.16f, 0.16f, 1.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 1.0f));
            const bool closeClicked = ImGui::Button("##img_doc_row1_close", ImVec2(closeW, barItemH));
            const bool closeHovered = ImGui::IsItemHovered();
            const ImVec2 cMin = ImGui::GetItemRectMin();
            const ImVec2 cMax = ImGui::GetItemRectMax();
            const ImU32  cCol = closeHovered ? IM_COL32(255, 255, 255, 255) : ImGui::GetColorU32(ImGuiCol_Text);
            ImGui::DocViewerDetail::DrawToolbarGlyph(
                dl,
                ImVec2(0.5f * (cMin.x + cMax.x), 0.5f * (cMin.y + cMax.y)),
                ImGui::GetFontSize() * 0.82f,
                cCol,
                ImGui::DocViewerDetail::ToolbarGlyph_Close);
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(3);
            if (closeHovered) {
                ImGui::DocViewerDetail::SetToolbarCursor(mState, ImGuiMouseCursor_Hand);
            }
            ImGui::DocViewerDetail::ShowDelayedTip(
                ImGui::DocViewerDetail::GetItemIDCompat(),
                closeHovered,
                "Close window.");
            if (closeClicked) {
                cbCloseRequested(this);
            }
        }

        // 2. Far-right [Pop-Out] button (2D in-sim only -- hidden in VR)
        if (showPopOut) {
            const float popX = (std::max)(padX + leftBtnsW + 24.0f, winSz.x - padX - rightBtnW);
            ImGui::SetCursorPos(ImVec2(popX, topBarY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            const bool popClicked = ImGui::Button("##img_doc_row1_popout", ImVec2(rightBtnW, barItemH));
            const bool popHovered = ImGui::IsItemHovered();
            const ImVec2 pMin = ImGui::GetItemRectMin();
            const ImVec2 pMax = ImGui::GetItemRectMax();
            const ImU32  pCol = popHovered ? IM_COL32(255, 255, 255, 255) : ImGui::GetColorU32(ImGuiCol_Text);
            ImGui::DocViewerDetail::DrawToolbarGlyph(
                dl,
                ImVec2(0.5f * (pMin.x + pMax.x), 0.5f * (pMin.y + pMax.y)),
                ImGui::GetFontSize() * 0.88f,
                pCol,
                ImGui::DocViewerDetail::ToolbarGlyph_PopOut);
            ImGui::PopStyleVar();
            if (popHovered) {
                ImGui::DocViewerDetail::SetToolbarCursor(mState, ImGuiMouseCursor_Hand);
            }
            ImGui::DocViewerDetail::ShowDelayedTip(
                ImGui::DocViewerDetail::GetItemIDCompat(),
                popHovered,
                "**Pop Out Window**\n\nDetach this manual into an independent desktop OS window.");
            if (popClicked) {
                cbPopOutToggled(true, this);
            }
        } else if (showVrFollow) {
            // 2b. VR-only far-right [VR Follow on Teleport] toggle (occupies the hidden Pop-Out slot)
            const bool  vrFollow = GetVrFollowOnTeleport();
            const float vrfX     = (std::max)(padX + leftBtnsW + 24.0f, winSz.x - padX - rightBtnW);
            ImGui::SetCursorPos(ImVec2(vrfX, topBarY));
            ImVec4 acc = style.Colors[ImGuiCol_CheckMark];
            if (acc.w < 0.25f) acc = ImVec4(0.26f, 0.62f, 0.96f, 1.0f);
            if (vrFollow) {
                ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(acc.x, acc.y, acc.z, isLightBg ? 0.24f : 0.30f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(acc.x, acc.y, acc.z, isLightBg ? 0.34f : 0.42f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(acc.x, acc.y, acc.z, isLightBg ? 0.44f : 0.54f));
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button,        isLightBg ? ImVec4(0.76f, 0.78f, 0.82f, 0.50f) : ImVec4(0.32f, 0.34f, 0.38f, 0.36f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, isLightBg ? ImVec4(0.68f, 0.72f, 0.78f, 0.72f) : ImVec4(0.42f, 0.46f, 0.52f, 0.58f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive,  isLightBg ? ImVec4(0.60f, 0.65f, 0.72f, 0.85f) : ImVec4(0.50f, 0.54f, 0.60f, 0.72f));
            }
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            const bool vrfClicked = ImGui::Button("##img_doc_row1_vr_follow", ImVec2(rightBtnW, barItemH));
            const bool vrfHovered = ImGui::IsItemHovered();
            const ImVec2 fMin = ImGui::GetItemRectMin();
            const ImVec2 fMax = ImGui::GetItemRectMax();
            const ImVec2 fCtr(0.5f * (fMin.x + fMax.x), 0.5f * (fMin.y + fMax.y));
            const float  fSz  = ImGui::GetFontSize() * 0.86f;
            ImVec4 glyphCol = vrFollow
                ? acc
                : (vrfHovered ? style.Colors[ImGuiCol_Text] : style.Colors[ImGuiCol_TextDisabled]);
            if (!vrFollow && !vrfHovered && glyphCol.w < 0.45f) {
                glyphCol = style.Colors[ImGuiCol_Text];
                glyphCol.w *= 0.68f;
            }
            const ImU32 fCol = ImGui::GetColorU32(glyphCol);
            bool drewGlyph = false;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
            {
                const ImVec2 tl(std::floor(fCtr.x - fSz * 0.5f + 0.5f), std::floor(fCtr.y - fSz * 0.5f + 0.5f));
                drewGlyph = ImGui::DrawIconUnified(dl, tl, fSz, fCol, "magnet", nullptr, true, nullptr);
            }
#endif
            if (!drewGlyph && dl) {
                // Crisp fallback U-magnet glyph (open at top, two pole tips + rounded arch bottom)
                const float r  = fSz * 0.34f;
                const float sw = (std::max)(1.6f, fSz * 0.16f);
                const float topY = fCtr.y - r * 0.95f;
                const float midY = fCtr.y + r * 0.05f;
                dl->PathClear();
                dl->PathLineTo(ImVec2(fCtr.x - r, topY));
                dl->PathLineTo(ImVec2(fCtr.x - r, midY));
                dl->PathArcTo(ImVec2(fCtr.x, midY), r, 3.14159265f, 0.0f, 12);
                dl->PathLineTo(ImVec2(fCtr.x + r, topY));
                dl->PathStroke(fCol, 0, sw);
                const float tipH = (std::max)(1.6f, fSz * 0.17f);
                const ImU32 tipCol = vrFollow ? IM_COL32(255, 255, 255, 235) : fCol;
                dl->AddLine(ImVec2(fCtr.x - r, topY), ImVec2(fCtr.x - r, topY + tipH), tipCol, sw);
                dl->AddLine(ImVec2(fCtr.x + r, topY), ImVec2(fCtr.x + r, topY + tipH), tipCol, sw);
            }
            if (vrFollow && dl) {
                dl->AddRect(fMin, fMax, ImGui::GetColorU32(ImVec4(acc.x, acc.y, acc.z, 0.80f)), style.FrameRounding, 0, 1.0f);
            }
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(3);
            if (vrfHovered) {
                ImGui::DocViewerDetail::SetToolbarCursor(mState, ImGuiMouseCursor_Hand);
            }
            ImGui::DocViewerDetail::ShowDelayedTip(
                ImGui::DocViewerDetail::GetItemIDCompat(),
                vrfHovered,
                vrFollow
                    ? "**VR Follow on Teleport: ON**\n\nThis window follows you after VR seat-hops and external walkarounds.\nClick to leave it parked in place."
                    : "**VR Follow on Teleport: OFF**\n\nThis window stays parked in 3D space.\nClick to follow you on VR seat-hops and external walkarounds.");
            if (vrfClicked) {
                SetVrFollowOnTeleport(!vrFollow);
                MarkUserStateDirty();
            }
        }

        // 3. Full-width subtle drag strip + centered monospace Title
        const int dragL = static_cast<int>(padX + (showClose ? (leftBtnsW + 6.0f) : 0.0f));
        const int dragR = static_cast<int>((std::max)(
            static_cast<float>(dragL + 24),
            winSz.x - padX - ((showPopOut || showVrFollow) ? (rightBtnW + 6.0f) : 0.0f)));
        const int dragT = static_cast<int>(topBarY);
        const int dragB = static_cast<int>(topBarY + barItemH);

        if (!inVR) {
            SetWindowDragArea(dragL, dragT, dragR, dragB);
        } else {
            ClearWindowDragArea();
        }

        const ImVec2 stripMin(winPos.x + static_cast<float>(dragL), winPos.y + topBarY);
        const ImVec2 stripMax(winPos.x + static_cast<float>(dragR), winPos.y + topBarY + barItemH);
        const bool dragHovered = !inVR && ImGui::IsMouseHoveringRect(stripMin, stripMax) && !IsWindowMoving();
        const bool dragActive  = !inVR && IsWindowMoving();

        const ImU32 trackCol = isLightBg
            ? ((dragHovered || dragActive) ? IM_COL32(0, 0, 0, 26) : IM_COL32(0, 0, 0, 12))
            : ((dragHovered || dragActive) ? IM_COL32(255, 255, 255, 18) : IM_COL32(255, 255, 255, 7));
        dl->AddRectFilled(stripMin, stripMax, trackCol, 3.0f);

        const std::string barTitle = (mConfig.title && mConfig.title[0] != '\0')
            ? std::string(mConfig.title)
            : (!mDocTitle.empty()
                ? mDocTitle
                : (!mState._auto_doc_title.empty() ? mState._auto_doc_title : std::string("Documentation")));
        if (!barTitle.empty()) {
            bool pushedMono = false;
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
            if (ImFont* monoFont = ImGui::GetFont(ImGui::ImFontRole::Monospace)) {
                ImGui::ImGeeCompat::PushFont(monoFont);
                pushedMono = true;
            }
#endif
            ImFont* drawFont = ImGui::GetFont();
            const float fSz  = ImGui::GetFontSize();
            const ImVec2 tSz = drawFont ? drawFont->CalcTextSizeA(fSz, FLT_MAX, 0.0f, barTitle.c_str())
                                        : ImGui::CalcTextSize(barTitle.c_str());
            const float midX = 0.5f * (stripMin.x + stripMax.x);
            const float midY = 0.5f * (stripMin.y + stripMax.y);
            const float tx   = (std::max)(stripMin.x + 8.0f, std::floor(midX - 0.5f * tSz.x));
            const float ty   = std::floor(midY - 0.5f * tSz.y);
            const ImVec4 textCol4 = ImGui::GetStyleColorVec4(ImGuiCol_Text);
            const ImU32  tCol = ImGui::GetColorU32(ImVec4(
                textCol4.x, textCol4.y, textCol4.z,
                dragActive ? 0.96f : (dragHovered ? 0.92f : 0.85f)));
            dl->PushClipRect(stripMin, stripMax, true);
            dl->AddText(drawFont, fSz, ImVec2(tx, ty), tCol, barTitle.c_str());
            dl->PopClipRect();
            if (pushedMono) {
                ImGui::PopFont();
            }
        }

        if ((dragHovered || dragActive) && mState.dynamic_cursors_enabled) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
        if (!inVR) {
            ImGui::DocViewerDetail::ShowDelayedTip(
                ImGui::GetID("##img_doc_window_drag_bar"),
                dragHovered,
                "### Window Drag Bar\nLeft-drag here (or right-drag anywhere inside the window) to move it.");
        }

        return topBarY + barItemH + 6.0f;
    }

    void schedulePositionMode(XPLMWindowPositioningMode mode)
    {
        mPendingPosMode = static_cast<int>(mode);
#if defined(XPLM210)
        if (!mFlightLoopId) {
            XPLMCreateFlightLoop_t flDef;
            std::memset(&flDef, 0, sizeof(flDef));
            flDef.structSize   = sizeof(flDef);
            flDef.phase        = xplm_FlightLoop_Phase_BeforeFlightModel;
            flDef.callbackFunc = &ImgDocWindow::flightLoopCB;
            flDef.refcon       = this;
            mFlightLoopId      = XPLMCreateFlightLoop(&flDef);
        }
        if (mFlightLoopId) {
            XPLMScheduleFlightLoop(mFlightLoopId, -1.0f, 1);
        }
#else
        if (!mLegacyFlightLoopRegistered) {
            XPLMRegisterFlightLoopCallback(&ImgDocWindow::flightLoopCB, -1.0f, this);
            mLegacyFlightLoopRegistered = true;
        } else {
            XPLMSetFlightLoopCallbackInterval(&ImgDocWindow::flightLoopCB, -1.0f, 1, this);
        }
#endif
    }

    static float flightLoopCB(float, float, int, void* inRefcon)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(inRefcon);
        if (!self || self->mPendingPosMode < 0) {
            return 0.0f;
        }

        const XPLMWindowPositioningMode targetMode =
            static_cast<XPLMWindowPositioningMode>(self->mPendingPosMode);
        self->mPendingPosMode = -1;

        if ((targetMode == xplm_WindowPopOut || targetMode == xplm_WindowVR) && self->IsInsideSim()) {
            self->GetWindowGeometry(
                self->mSavedSimLeft, self->mSavedSimTop, self->mSavedSimRight, self->mSavedSimBottom);
            self->mHasSavedSimGeometry =
                (self->mSavedSimRight > self->mSavedSimLeft && self->mSavedSimTop > self->mSavedSimBottom);
        }

        self->SetWindowPositioningMode(targetMode, -1);

        if (targetMode == xplm_WindowPositionFree && self->mHasSavedSimGeometry) {
            int l = self->mSavedSimLeft;
            int t = self->mSavedSimTop;
            int r = self->mSavedSimRight;
            int b = self->mSavedSimBottom;
            ClampGeometryToScreen(
                l, t, r, b,
                kDefaultMinWidth, kDefaultMinHeight, kDefaultMaxWidth, kDefaultMaxHeight,
                self->GetEffectiveTopMargin());
            self->SetWindowGeometry(l, t, r, b);
        }
        return 0.0f;
    }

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
        self->schedulePositionMode(wantPopOut ? xplm_WindowPopOut : xplm_WindowPositionFree);
    }

    static void cbVrRequested(void* userData)
    {
        ImgDocWindow* self = static_cast<ImgDocWindow*>(userData);
        if (!self) return;
        self->schedulePositionMode(xplm_WindowVR);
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

    bool   mScaleWindowOnZoom      = true;
    bool   mEnableTopDragGrip      = true;
    bool   mAutoReloadOnDiskChange = true;
    bool   mDocThemeApplied        = false;
    time_t mLastMtime              = 0;
    float  mAutoReloadAccum        = 0.0f;

    int  mSavedSimLeft        = 0;
    int  mSavedSimTop         = 0;
    int  mSavedSimRight       = 0;
    int  mSavedSimBottom      = 0;
    bool mHasSavedSimGeometry = false;
    int  mPendingPosMode      = -1;

#if defined(XPLM210)
    XPLMFlightLoopID mFlightLoopId = nullptr;
#else
    bool mLegacyFlightLoopRegistered = false;
#endif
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
