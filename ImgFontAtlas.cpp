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

#include <cmath>
#include <vector>
#include <XPLMGraphics.h>
#include "ImgFontAtlas.h"
#include "ImgWindow.h"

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
