/*
 * ImgFontAtlas.h
 *
 * Integration for dear imgui into X-Plane: ImGui Font Atlas
 *
 * Copyright (C) 2020, Christopher Collins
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

#ifndef IMGFONTATLAS_H
#define IMGFONTATLAS_H

#include "SystemGL.h"
#include <imgui.h>

// Enabling the turnkey embedded Standard Typography Pack implies FontAwesome 5 Solid support
// so developers only need a single compile flag (-DIMGWINDOW_ENABLE_STANDARD_FONTS).
#if defined(IMGWINDOW_ENABLE_STANDARD_FONTS) && !defined(IMGWINDOW_ENABLE_FONTAWESOME)
#define IMGWINDOW_ENABLE_FONTAWESOME 1
#endif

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

/** Construct an empty font atlas we can use later
 *
 * This also assigns the texture name which is necessary as, again, must be done
 * in an x-plane compatible manner.
 *
 */
class ImgWindow;

/** Configuration options for ImgFontAtlas::LoadStandardFonts*(). */
struct StandardFontPackConfig {
    float          baseSizePx          = 14.0f;   // Primary UI font size (Roboto Regular 400)
    float          titleSizeDelta      = 2.0f;    // Title / BoldLarge offset (+2px -> 16px)
    float          smallSizeDelta      = -2.0f;   // Small / caption offset (-2px -> 12px)
    float          monoMediumSizeDelta = 1.0f;    // MonospaceMedium offset (+1px -> 15px)
    bool           mergeFontAwesome    = true;    // Auto-merge FontAwesome 5 Solid into every face when enabled
    float          faSizeOffset        = -2.0f;   // Optical FontAwesome size offset relative to host face
    const ImWchar* glyphRanges         = nullptr; // nullptr = default ranges (or full on-demand on ImGui v1.92+)
    const ImWchar* faGlyphRanges       = nullptr; // nullptr = full FA5 catalog (ICON_MIN_FA..ICON_MAX_FA)
};

/** Canonical 10-face typography suite loaded by ImgFontAtlas::LoadStandardFonts*().
 *  Slots 0..8 match ImGee's canonical 9-slot ImFontRole layout 1-to-1; Slot 9 (`medium`)
 *  supplies crisp Medium-500 weight for dark-on-light surfaces (Paper Light, InfoNote, StickyNote). */
struct StandardFonts {
    ImFont* regular         = nullptr; // Slot 0: Regular 400 (baseSizePx)
    ImFont* title           = nullptr; // Slot 1: Medium 500 (baseSizePx + titleSizeDelta)
    ImFont* smallFont       = nullptr; // Slot 2: Regular 400 (baseSizePx + smallSizeDelta) -- avoids Windows <rpcndr.h> `#define small char`
    ImFont* bold            = nullptr; // Slot 3: Bold 700 (baseSizePx)
    ImFont* boldLarge       = nullptr; // Slot 4: Bold 700 (baseSizePx + titleSizeDelta)
    ImFont* monospace       = nullptr; // Slot 5: Mono Regular 400 (baseSizePx)
    ImFont* italic          = nullptr; // Slot 6: Italic 400 (baseSizePx)
    ImFont* monospaceMedium = nullptr; // Slot 7: Mono Medium 500 (baseSizePx + monoMediumSizeDelta)
    ImFont* boldItalic      = nullptr; // Slot 8: Bold-Italic 700 (baseSizePx)
    ImFont* medium          = nullptr; // Slot 9: Medium 500 (baseSizePx -- crisp dark-on-light stems)

    bool IsLoaded() const { return regular != nullptr; }
};

class ImgFontAtlas {
    friend class ImgWindow;

public:
    ImgFontAtlas();

    virtual ~ImgFontAtlas();

    ImFont *AddFont(const ImFontConfig *font_cfg);

    ImFont *AddFontDefault(const ImFontConfig *font_cfg = NULL);

    ImFont *AddFontFromFileTTF(const char *filename,
                               float size_pixels,
                               const ImFontConfig *font_cfg = NULL,
                               const unsigned short *glyph_ranges = NULL);

    ImFont *AddFontFromMemoryTTF(void *font_data,
                                 int font_size,
                                 float size_pixels,
                                 const ImFontConfig *font_cfg = NULL,
                                 const unsigned short *glyph_ranges = NULL); // Note: Transfer ownership of 'ttf_data' to ImFontAtlas! Will be deleted after destruction of the atlas. Set font_cfg->FontDataOwnedByAtlas=false to keep ownership of your data and it won't be freed.
    ImFont *AddFontFromMemoryCompressedTTF(const void *compressed_font_data,
                                           int compressed_font_size,
                                           float size_pixels,
                                           const ImFontConfig *font_cfg = NULL,
                                           const unsigned short *glyph_ranges = NULL); // 'compressed_font_data' still owned by caller. Compress with binary_to_compressed_c.cpp.
    ImFont *AddFontFromMemoryCompressedBase85TTF(const char *compressed_font_data_base85,
                                                 float size_pixels,
                                                 const ImFontConfig *font_cfg = NULL,
                                                 const unsigned short *glyph_ranges = NULL);              // 'compressed_font_data_base85' still owned by caller. Compress with binary_to_compressed_c.cpp with -base85 parameter.

#if defined(IMGWINDOW_ENABLE_FONTAWESOME)
    // Optional turnkey FontAwesome 5 Solid merge helper.
    // Merges icons into base_font (or the last loaded font if base_font is NULL).
    // If size_pixels <= 0.0f, defaults to base_font->FontSize + size_offset (default -2px optical balance).
    // If custom_ranges is NULL, merges the complete FontAwesome catalog (ICON_MIN_FA .. ICON_MAX_FA).
    ImFont* MergeFontAwesome(ImFont* base_font = nullptr,
                             float size_pixels = 0.0f,
                             const ImWchar* custom_ranges = nullptr,
                             float size_offset = -2.0f);
#endif

#if defined(IMGWINDOW_ENABLE_STANDARD_FONTS)
    /** Turnkey 1-Line Embedded Standard Typography Pack (-DIMGWINDOW_ENABLE_STANDARD_FONTS).
     *  Loads the complete matched Roboto (400/500/700/Italic/BoldItalic) + RobotoMono (400/500)
     *  suite directly from memory, optionally merges FontAwesome 5 Solid into every face,
     *  and automatically wires ImGee font roles when contrib/imgee.h is present. */
    StandardFonts LoadStandardFonts(const StandardFontPackConfig& cfg = StandardFontPackConfig());
#endif

    /** Zero-bloat disk-backed Standard Typography loader (always available without extra
     *  compile flags). Searches `fontDir` (if non-null/non-empty) for standard Roboto /
     *  RobotoMono TTFs, gracefully falling back to X-Plane's shipped `Resources/fonts/`
     *  and finally ImGui's default font so every slot is always usable. */
    StandardFonts LoadStandardFontsFromDirectory(
        const char* fontDir,
        const StandardFontPackConfig& cfg = StandardFontPackConfig());

    /** Convenience zero-asset loader backed directly by X-Plane's built-in `Resources/fonts/`. */
    StandardFonts LoadStandardFontsFromXPlane(
        const StandardFontPackConfig& cfg = StandardFontPackConfig());

    const StandardFonts& GetStandardFonts() const { return mStandardFonts; }
    bool HasStandardFonts() const { return mStandardFonts.IsLoaded(); }

    /** Zero-coupling notification callback invoked whenever LoadStandardFonts*() finishes
     *  (auto-wired by contrib/imgee.h to register all ImGee ImFontRole slots). */
    typedef void (*StandardFontsLoadedFn)(const StandardFonts& fonts);
    static void SetStandardFontsLoadedCallback(StandardFontsLoadedFn fn);
    static StandardFontsLoadedFn GetStandardFontsLoadedCallback();

    ImFontAtlas *getAtlas();

#ifdef IMGUI_V192_REFACTOR
    struct strct_texture_info {
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
        int bytesPerPixel = 4; // RGBA32
    };

    // Custom replacement function for extracting the font atlas pixel data in v1.92+
    static bool GetCustomAtlasTextureData(ImFontAtlas* atlas, strct_texture_info& outInfo);

    // Keep native trackers updated during runtime re-bakes.
    void updateTextureTracking(ImTextureID textureID);
#endif /* IMGUI_V192_REFACTOR */

protected:
    ImFontAtlas   *mOurAtlas;
    bool           mTextureBound;
    ImTextureID    mTextureID;
    StandardFonts  mStandardFonts;

private:
    static StandardFontsLoadedFn sStandardFontsLoadedFn;
    // bindTexture uploads the font atlas pixels from CPU memory to X-Plane's VRAM (Vulkan/Metal or OpenGL).
    // Note: ImgWindow calls this automatically during the first draw frame. Users of this framework *cannot* call this directly; it is exclusively managed by ImgWindow.
    virtual void bindTexture();
};

/** Define the structures we need for our panel graphics "bridge" support.
 *  This allows us to support dynamic binding to the panel graphics library
 *  if it's available, and to fall back to the standard OpenGL rendering if
 *  not -- but only if the user has defined IMGWINDOW_USE_PANEL_GRAPHICS.
 */
#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)

// =========================================================================
// Dynamic X-Plane 12.4.4+ Panel Graphics Bridge (Powered by DynaXPLM)
// =========================================================================
// Uses vendored contrib/DynaXPLM/ headers so plugins can compile cleanly
// with or without -DXPLM440=1 (preserving XP11 / older XP12 OpenGL fallback)
// without duplicating hand-spoofed SDK 4.4 structs or XPLMFindSymbol calls.

#include "contrib/DynaXPLM/dyna_XPLMDisplay.h"
#include "contrib/DynaXPLM/dyna_XPLMPanelGraphics.h"

namespace ImgPanelGraphics {
    // True if runtime supports X-Plane 12.4.4b3+ Panel Graphics
    bool IsAvailable();
    const char* GetFallbackReason();

    // Panel Graphics API wrappers (backed by DynaXPLM + live-texture safety guard)
    void* CreateTexture(const unsigned char* rgba_image, int width, int height);
    void DestroyTexture(void* tex_ref);
    void DrawCalls(const dyna::XPLMMesh_t* inMesh, int inCount, const dyna::XPLMDrawCall_t inDrawCalls[]);

    // XPLM v4.4 (b3+) Transform API
    void TransformPush();
    void TransformPop();
    void TransformTranslate(float x, float y);
    void TransformScale(float x, float y);
}

#endif // IMGWINDOW_USE_PANEL_GRAPHICS

#endif //IMGFONTATLAS_H
