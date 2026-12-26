/*
 * ImgFontAtlas.cpp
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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <XPLMGraphics.h>
#include <XPLMUtilities.h>
#include "ImgFontAtlas.h"
#include "ImgWindow.h"

ImgFontAtlas::StandardFontsLoadedFn ImgFontAtlas::sStandardFontsLoadedFn = nullptr;

ImgFontAtlas::ImgFontAtlas():
    mOurAtlas(nullptr),
    mTextureBound(false),
    mTextureID((ImTextureID)0)
{
    mOurAtlas = new ImFontAtlas;
}

ImgFontAtlas::~ImgFontAtlas()
{
#ifdef IMGUI_V192_REFACTOR
    if (mOurAtlas) {
        for (int i = 0; i < mOurAtlas->TexList.Size; ++i) {
            ImTextureData* tex = mOurAtlas->TexList[i];
            if (tex && tex->TexID != ImTextureID_Invalid) {
                ImgWindow::DeleteTexture(tex->TexID);
                tex->SetTexID(ImTextureID_Invalid);
                tex->SetStatus(ImTextureStatus_Destroyed);
            }
        }
        mOurAtlas->Locked = false;
    }
    mTextureID = (ImTextureID)0;
    mTextureBound = false;
#else
    if (mTextureBound) {
        if (mTextureID != (ImTextureID)0) {
            ImgWindow::DeleteTexture(mTextureID);
            mTextureID = (ImTextureID)0;
        }
        mTextureBound = false;
    }
#endif
    delete mOurAtlas;
    mOurAtlas = nullptr;
}

ImFont *
ImgFontAtlas::AddFont(const ImFontConfig *font_cfg)
{
    return mOurAtlas->AddFont(font_cfg);
}

ImFont *
ImgFontAtlas::AddFontDefault(const ImFontConfig *font_cfg)
{
    return mOurAtlas->AddFontDefault(font_cfg);
}

ImFont *
ImgFontAtlas::AddFontFromFileTTF(const char *filename,
                                 float size_pixels,
                                 const ImFontConfig *font_cfg,
                                 const unsigned short *glyph_ranges)
{
    return mOurAtlas->AddFontFromFileTTF(filename, size_pixels, font_cfg, glyph_ranges);
}

ImFont *
ImgFontAtlas::AddFontFromMemoryTTF(void *font_data,
                                   int font_size,
                                   float size_pixels,
                                   const ImFontConfig *font_cfg,
                                   const unsigned short *glyph_ranges)
{
    return mOurAtlas->AddFontFromMemoryTTF(font_data, font_size, size_pixels, font_cfg, glyph_ranges);
}

ImFont *
ImgFontAtlas::AddFontFromMemoryCompressedTTF(const void *compressed_font_data,
                                             int compressed_font_size,
                                             float size_pixels,
                                             const ImFontConfig *font_cfg,
                                             const unsigned short *glyph_ranges)
{
    return mOurAtlas->AddFontFromMemoryCompressedTTF(compressed_font_data, compressed_font_size, size_pixels, font_cfg, glyph_ranges);
}

ImFont *
ImgFontAtlas::AddFontFromMemoryCompressedBase85TTF(const char *compressed_font_data_base85,
                                                   float size_pixels,
                                                   const ImFontConfig *font_cfg,
                                                   const unsigned short *glyph_ranges)
{
    return mOurAtlas->AddFontFromMemoryCompressedBase85TTF(compressed_font_data_base85, size_pixels, font_cfg, glyph_ranges);
}

ImFontAtlas *
ImgFontAtlas::getAtlas()
{
    return mOurAtlas;
}

void
ImgFontAtlas::bindTexture()
{
    if (mTextureBound)
        return;

#if defined(IMGWINDOW_USE_PANEL_GRAPHICS)
    if (ImgPanelGraphics::IsAvailable()) {
#ifndef IMGUI_V192_REFACTOR
        unsigned char *pixels = nullptr;
        int width = 0, height = 0;
        mOurAtlas->GetTexDataAsRGBA32(&pixels, &width, &height);
        if (pixels && width > 0 && height > 0) {
            std::vector<unsigned char> lin_pixels(pixels, pixels + (static_cast<size_t>(width) * static_cast<size_t>(height) * 4));
            // Force RGB to pure white (255) so the texture acts strictly as a pure opacity mask,
            // preventing black edge bleeding, and preserve linear alpha coverage without crushing:
            for (int i = 0; i < width * height; i++) {
                unsigned char* p = &lin_pixels[static_cast<size_t>(i) * 4];
                p[0] = 255;
                p[1] = 255;
                p[2] = 255;
            }
            mTextureID = (ImTextureID)(intptr_t)ImgPanelGraphics::CreateTexture(lin_pixels.data(), width, height);
            mOurAtlas->SetTexID(mTextureID);
            mTextureBound = (mTextureID != (ImTextureID)0);
        }
#else
        strct_texture_info outInfo;
        GetCustomAtlasTextureData(mOurAtlas, outInfo);
        
        if (outInfo.pixels && outInfo.width > 0 && outInfo.height > 0) {
            std::vector<unsigned char> lin_pixels(outInfo.pixels, outInfo.pixels + (static_cast<size_t>(outInfo.width) * static_cast<size_t>(outInfo.height) * 4));
            // Force RGB to pure white (255) so the texture acts strictly as a pure opacity mask,
            // preventing black edge bleeding, and preserve linear alpha coverage without crushing:
            for (int i = 0; i < outInfo.width * outInfo.height; i++) {
                unsigned char* p = &lin_pixels[static_cast<size_t>(i) * 4];
                p[0] = 255;
                p[1] = 255;
                p[2] = 255;
            }
            mTextureID = (ImTextureID)(intptr_t)ImgPanelGraphics::CreateTexture(lin_pixels.data(), outInfo.width, outInfo.height);
            if (mOurAtlas->TexData) {
                mOurAtlas->TexData->SetTexID(mTextureID);
                mOurAtlas->TexData->SetStatus(ImTextureStatus_OK);
            }
            mTextureBound = (mTextureID != (ImTextureID)0);
        }
#endif
    } else {
        int gl_tex = 0;
        XPLMGenerateTextureNumbers(&gl_tex, 1);

#ifndef IMGUI_V192_REFACTOR
        unsigned char *pixData = nullptr;
        int width, height;
        mOurAtlas->GetTexDataAsRGBA32(&pixData, &width, &height);
#else
        strct_texture_info outInfo;
        GetCustomAtlasTextureData(mOurAtlas, outInfo);
#endif

        XPLMBindTexture2d(gl_tex, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

#ifndef IMGUI_V192_REFACTOR
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixData);
        mOurAtlas->SetTexID((ImTextureID)(intptr_t)gl_tex);
#else
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, outInfo.width, outInfo.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, outInfo.pixels);
        if (mOurAtlas->TexData) {
            mOurAtlas->TexData->SetTexID((ImTextureID)(intptr_t)gl_tex);
            mOurAtlas->TexData->SetStatus(ImTextureStatus_OK);
        }
#endif
        mTextureID = (ImTextureID)(intptr_t)gl_tex;
        mTextureBound = (mTextureID != (ImTextureID)0);
    }
#else
    int gl_tex = 0;
    XPLMGenerateTextureNumbers(&gl_tex, 1);

#ifndef IMGUI_V192_REFACTOR
    unsigned char *pixData = nullptr;
    int width, height;
    mOurAtlas->GetTexDataAsRGBA32(&pixData, &width, &height);
#else
    strct_texture_info outInfo;
    GetCustomAtlasTextureData(mOurAtlas, outInfo);
#endif

    XPLMBindTexture2d(gl_tex, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

#ifndef IMGUI_V192_REFACTOR
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixData);
    mOurAtlas->SetTexID((ImTextureID)(intptr_t)gl_tex);
#else
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, outInfo.width, outInfo.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, outInfo.pixels);
    if (mOurAtlas->TexData) {
        mOurAtlas->TexData->SetTexID((ImTextureID)(intptr_t)gl_tex);
        mOurAtlas->TexData->SetStatus(ImTextureStatus_OK);
    }
#endif
    mTextureID = (ImTextureID)(intptr_t)gl_tex;
    mTextureBound = (mTextureID != (ImTextureID)0);
#endif

    mTextureBound = true;
}

#ifdef IMGUI_V192_REFACTOR
bool
ImgFontAtlas::GetCustomAtlasTextureData(ImFontAtlas* atlas, strct_texture_info& outInfo)
{
    // Ensure the atlas has populated the new TexList vector
    if (atlas->TexList.empty())
    {
        return false;
    }

    // Access the latest texture data using back()
    // (Using auto handles whether TexList stores objects or pointers)
    auto& texData = atlas->TexList.back();

    // Extract dimensions directly from the modern ImTextureData structure
    outInfo.width = texData->Width;
    outInfo.height = texData->Height;
    outInfo.bytesPerPixel = 4; // ImGui RGBA32

    // Extract the raw CPU-side pixel buffer
    outInfo.pixels = (unsigned char*)texData->Pixels;

    return (outInfo.pixels != nullptr && outInfo.width > 0 && outInfo.height > 0);
}

void ImgFontAtlas::updateTextureTracking(ImTextureID textureID)
{
    mTextureID = textureID;
    mTextureBound = (textureID != (ImTextureID)0);
}
#endif /* IMGUI_V192_REFACTOR */

#if defined(IMGWINDOW_ENABLE_FONTAWESOME)
#if defined(__has_include)
    #if __has_include("sample-code/fonts/fa-solid-900.inc")
        #include "sample-code/fonts/fa-solid-900.inc"
        #include "sample-code/fonts/IconsFontAwesome5.h"
    #elif __has_include("fonts/fa-solid-900.inc")
        #include "fonts/fa-solid-900.inc"
        #include "fonts/IconsFontAwesome5.h"
    #endif
#else
    #include "sample-code/fonts/fa-solid-900.inc"
    #include "sample-code/fonts/IconsFontAwesome5.h"
#endif

ImFont* ImgFontAtlas::MergeFontAwesome(ImFont* base_font,
                                       float size_pixels,
                                       const ImWchar* custom_ranges,
                                       float size_offset)
{
    if (!mOurAtlas) return nullptr;

    if (!base_font && !mOurAtlas->Fonts.empty()) {
        base_font = mOurAtlas->Fonts.back();
    }

    float font_size = size_pixels;
    if (font_size <= 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        float base_sz = base_font ? base_font->LegacySize : 14.0f;
#else
        float base_sz = base_font ? base_font->FontSize : 14.0f;
#endif
        font_size = (std::max)(8.0f, base_sz + size_offset);
    }

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
    // ImGui v1.92+ asserts if MergeMode passes an explicit SizePixels > 0 when
    // the destination font was added with an implicit reference size (e.g.
    // AddFontDefault() / AddFontDefaultVector() without an explicit SizePixels).
    if (base_font && (base_font->Flags & ImFontFlags_ImplicitRefSize)) {
        font_size = 0.0f;
    }
#endif

    ImFontConfig config;
    config.MergeMode = true;
    config.PixelSnapH = true;
    config.GlyphMinAdvanceX = font_size;

    static const ImWchar default_fa_ranges[] = { ICON_MIN_FA, ICON_MAX_FA, 0 };
    const ImWchar* ranges = custom_ranges ? custom_ranges : default_fa_ranges;

    return mOurAtlas->AddFontFromMemoryCompressedTTF(
        (void*)fa_solid_900_compressed_data,
        fa_solid_900_compressed_size,
        font_size,
        &config,
        ranges
    );
}
#endif // IMGWINDOW_ENABLE_FONTAWESOME

void ImgFontAtlas::SetStandardFontsLoadedCallback(StandardFontsLoadedFn fn)
{
    sStandardFontsLoadedFn = fn;
}

ImgFontAtlas::StandardFontsLoadedFn ImgFontAtlas::GetStandardFontsLoadedCallback()
{
    return sStandardFontsLoadedFn;
}

namespace {
static bool FontFileExists(const std::string& path)
{
    if (path.empty()) return false;
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

static std::string JoinFontPath(const std::string& dir, const char* file)
{
    if (dir.empty() || !file || !*file) return std::string();
    const char last = dir.back();
    if (last == '/' || last == '\\') {
        return dir + file;
    }
    return dir + "/" + file;
}

static std::string GetXPlaneResourcesFontsDir()
{
    char sysPath[512] = {0};
    XPLMGetSystemPath(sysPath);
    if (!sysPath[0]) return std::string();
    std::string base(sysPath);
    const char last = base.back();
    if (last != '/' && last != '\\') {
        base.push_back('/');
    }
    return base + "Resources/fonts/";
}
} // namespace

#if defined(IMGWINDOW_ENABLE_STANDARD_FONTS)
#if defined(__has_include)
    #if __has_include("sample-code/fonts/gf-roboto-regular-400.inc")
        #include "sample-code/fonts/gf-roboto-regular-400.inc"
        #include "sample-code/fonts/gf-roboto-medium.inc"
        #include "sample-code/fonts/gf-roboto-bold.inc"
        #include "sample-code/fonts/gf-roboto-italic-400.inc"
        #include "sample-code/fonts/gf-roboto-bold-italic.inc"
        #include "sample-code/fonts/gf-robotomono-regular-400.inc"
        #include "sample-code/fonts/gf-robotomono-regular.inc"
    #elif __has_include("fonts/gf-roboto-regular-400.inc")
        #include "fonts/gf-roboto-regular-400.inc"
        #include "fonts/gf-roboto-medium.inc"
        #include "fonts/gf-roboto-bold.inc"
        #include "fonts/gf-roboto-italic-400.inc"
        #include "fonts/gf-roboto-bold-italic.inc"
        #include "fonts/gf-robotomono-regular-400.inc"
        #include "fonts/gf-robotomono-regular.inc"
    #endif
#else
    #include "sample-code/fonts/gf-roboto-regular-400.inc"
    #include "sample-code/fonts/gf-roboto-medium.inc"
    #include "sample-code/fonts/gf-roboto-bold.inc"
    #include "sample-code/fonts/gf-roboto-italic-400.inc"
    #include "sample-code/fonts/gf-roboto-bold-italic.inc"
    #include "sample-code/fonts/gf-robotomono-regular-400.inc"
    #include "sample-code/fonts/gf-robotomono-regular.inc"
#endif

StandardFonts ImgFontAtlas::LoadStandardFonts(const StandardFontPackConfig& cfg)
{
    StandardFonts out;
    if (!mOurAtlas) return out;

    const float baseSz   = (cfg.baseSizePx >= 8.0f) ? cfg.baseSizePx : 14.0f;
    const float titleSz  = (std::max)(8.0f, baseSz + cfg.titleSizeDelta);
    const float smallSz  = (std::max)(8.0f, baseSz + cfg.smallSizeDelta);
    const float monoMedSz = (std::max)(8.0f, baseSz + cfg.monoMediumSizeDelta);

    auto loadCompressed = [&](const void* data, int sizeBytes, float px, const char* name) -> ImFont* {
        ImFontConfig fc;
        fc.FontDataOwnedByAtlas = false;
        std::snprintf(fc.Name, sizeof(fc.Name), "%s-%.0fpx", name, static_cast<double>(px));
        ImFont* f = mOurAtlas->AddFontFromMemoryCompressedTTF(data, sizeBytes, px, &fc, cfg.glyphRanges);
#if defined(IMGWINDOW_ENABLE_FONTAWESOME)
        if (f && cfg.mergeFontAwesome) {
            MergeFontAwesome(f, 0.0f, cfg.faGlyphRanges, cfg.faSizeOffset);
        }
#endif
        return f;
    };

    // Canonical 9-slot ImGee atlas order (Slots 0..8) + Slot 9 Medium 500 (dark-on-light crisp stems)
    out.regular         = loadCompressed(gf_roboto_regular_400_compressed_data,     static_cast<int>(gf_roboto_regular_400_compressed_size),     baseSz,    "Roboto-Regular");
    out.title           = loadCompressed(gf_roboto_medium_compressed_data,          static_cast<int>(gf_roboto_medium_compressed_size),          titleSz,   "Roboto-Medium");
    out.small           = loadCompressed(gf_roboto_regular_400_compressed_data,     static_cast<int>(gf_roboto_regular_400_compressed_size),     smallSz,   "Roboto-Small");
    out.bold            = loadCompressed(gf_roboto_bold_compressed_data,            static_cast<int>(gf_roboto_bold_compressed_size),            baseSz,    "Roboto-Bold");
    out.boldLarge       = loadCompressed(gf_roboto_bold_compressed_data,            static_cast<int>(gf_roboto_bold_compressed_size),            titleSz,   "Roboto-BoldLarge");
    out.monospace       = loadCompressed(gf_robotomono_regular_400_compressed_data, static_cast<int>(gf_robotomono_regular_400_compressed_size), baseSz,    "RobotoMono-Regular");
    out.italic          = loadCompressed(gf_roboto_italic_400_compressed_data,      static_cast<int>(gf_roboto_italic_400_compressed_size),      baseSz,    "Roboto-Italic");
    out.monospaceMedium = loadCompressed(gf_robotomono_regular_compressed_data,     static_cast<int>(gf_robotomono_regular_compressed_size),     monoMedSz, "RobotoMono-Medium");
    out.boldItalic      = loadCompressed(gf_roboto_bold_italic_compressed_data,     static_cast<int>(gf_roboto_bold_italic_compressed_size),     baseSz,    "Roboto-BoldItalic");
    out.medium          = loadCompressed(gf_roboto_medium_compressed_data,          static_cast<int>(gf_roboto_medium_compressed_size),          baseSz,    "Roboto-Medium");

    mStandardFonts = out;
    if (sStandardFontsLoadedFn && out.IsLoaded()) {
        sStandardFontsLoadedFn(out);
    }
    return out;
}
#endif // IMGWINDOW_ENABLE_STANDARD_FONTS

StandardFonts ImgFontAtlas::LoadStandardFontsFromDirectory(
    const char* fontDir,
    const StandardFontPackConfig& cfg)
{
    StandardFonts out;
    if (!mOurAtlas) return out;

    const std::string customDir = (fontDir && *fontDir) ? std::string(fontDir) : std::string();
    const std::string xpDir     = GetXPlaneResourcesFontsDir();

    const float baseSz    = (cfg.baseSizePx >= 8.0f) ? cfg.baseSizePx : 14.0f;
    const float titleSz   = (std::max)(8.0f, baseSz + cfg.titleSizeDelta);
    const float smallSz   = (std::max)(8.0f, baseSz + cfg.smallSizeDelta);
    const float monoMedSz = (std::max)(8.0f, baseSz + cfg.monoMediumSizeDelta);

    auto pickFirstExisting = [&](std::initializer_list<const char*> candidates) -> std::string {
        if (!customDir.empty()) {
            for (const char* f : candidates) {
                std::string p = JoinFontPath(customDir, f);
                if (FontFileExists(p)) return p;
            }
        }
        if (!xpDir.empty()) {
            for (const char* f : candidates) {
                std::string p = JoinFontPath(xpDir, f);
                if (FontFileExists(p)) return p;
            }
        }
        return std::string();
    };

    const std::string pReg    = pickFirstExisting({"Roboto-Regular.ttf", "Inter-Regular.ttf", "DejaVuSans.ttf"});
    const std::string pMed    = pickFirstExisting({"Roboto-Medium.ttf", "Inter-Medium.ttf", "Roboto-Bold.ttf", "Roboto-Regular.ttf", "DejaVuSans.ttf"});
    const std::string pBold   = pickFirstExisting({"Roboto-Bold.ttf", "Inter-Bold.ttf", "tahomabd.ttf", "Roboto-Regular.ttf", "DejaVuSans.ttf"});
    const std::string pItal   = pickFirstExisting({"Roboto-Italic.ttf", "Inter-Italic.ttf", "Roboto-Regular.ttf", "DejaVuSans.ttf"});
    const std::string pBItal  = pickFirstExisting({"Roboto-BoldItalic.ttf", "Inter-BoldItalic.ttf", "Roboto-Bold.ttf", "Roboto-Italic.ttf", "Roboto-Regular.ttf"});
    const std::string pMono   = pickFirstExisting({"RobotoMono-Regular.ttf", "B612Mono-Regular.ttf", "Inconsolata.ttf", "DejaVuSansMono.ttf", "Menlo-Regular.ttf"});
    const std::string pMonoM  = pickFirstExisting({"RobotoMono-Medium.ttf", "RobotoMono-Regular.ttf", "B612Mono-Regular.ttf", "Inconsolata.ttf", "DejaVuSansMono.ttf"});

    auto loadFileOrDefault = [&](const std::string& path, float px, const char* name) -> ImFont* {
        ImFontConfig fc;
        std::snprintf(fc.Name, sizeof(fc.Name), "%s-%.0fpx", name, static_cast<double>(px));
        ImFont* f = nullptr;
        if (!path.empty()) {
            f = mOurAtlas->AddFontFromFileTTF(path.c_str(), px, &fc, cfg.glyphRanges);
        }
        if (!f) {
            fc.SizePixels = px;
            f = mOurAtlas->AddFontDefault(&fc);
        }
#if defined(IMGWINDOW_ENABLE_FONTAWESOME)
        if (f && cfg.mergeFontAwesome) {
            MergeFontAwesome(f, 0.0f, cfg.faGlyphRanges, cfg.faSizeOffset);
        }
#endif
        return f;
    };

    out.regular         = loadFileOrDefault(pReg,   baseSz,    "Std-Regular");
    out.title           = loadFileOrDefault(pMed,   titleSz,   "Std-Title");
    out.small           = loadFileOrDefault(pReg,   smallSz,   "Std-Small");
    out.bold            = loadFileOrDefault(pBold,  baseSz,    "Std-Bold");
    out.boldLarge       = loadFileOrDefault(pBold,  titleSz,   "Std-BoldLarge");
    out.monospace       = loadFileOrDefault(pMono,  baseSz,    "Std-Mono");
    out.italic          = loadFileOrDefault(pItal,  baseSz,    "Std-Italic");
    out.monospaceMedium = loadFileOrDefault(pMonoM, monoMedSz, "Std-MonoMedium");
    out.boldItalic      = loadFileOrDefault(pBItal, baseSz,    "Std-BoldItalic");
    out.medium          = loadFileOrDefault(pMed,   baseSz,    "Std-Medium");

    mStandardFonts = out;
    if (sStandardFontsLoadedFn && out.IsLoaded()) {
        sStandardFontsLoadedFn(out);
    }
    return out;
}

StandardFonts ImgFontAtlas::LoadStandardFontsFromXPlane(const StandardFontPackConfig& cfg)
{
    return LoadStandardFontsFromDirectory(nullptr, cfg);
}
