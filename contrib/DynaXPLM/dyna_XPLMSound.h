/*
 * DynaXPLM -- XPLMSound.h Dynamic APIs (XPLM 400)
 *
 * Covers X-Plane 12 PCM audio bus playback & 3D spatial controls (plus
 * XPLMGetFMODStudio / XPLMGetFMODChannelGroup when _FMOD_COMMON_H is defined).
 *
 * Does NOT require #include "XPLMSound.h" (works even on SDK 3.x headers).
 *
 * Copyright (c) 2026 Steven L. Goldberg (@slgoldberg)
 * Conceived, architected, and maintained by Steven L. Goldberg
 * (developed with AI pair-programming assistance from Google Gemini / Antigravity).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef DYNA_XPLM_SOUND_H
#define DYNA_XPLM_SOUND_H

#include "dyna_XPLMCore.h"

namespace DynaXPLM {

enum {
    xplm_AudioRadioCom1                      = 0,
    xplm_AudioRadioCom2                      = 1,
    xplm_AudioRadioPilot                     = 2,
    xplm_AudioRadioCopilot                   = 3,
    xplm_AudioExteriorAircraft               = 4,
    xplm_AudioExteriorEnvironment            = 5,
    xplm_AudioExteriorUnprocessed            = 6,
    xplm_AudioInterior                       = 7,
    xplm_AudioUI                             = 8,
    xplm_AudioGround                         = 9,
    xplm_Master                              = 10
};
typedef int XPLMAudioBus;

enum {
    xplm_MasterBank                          = 0,
    xplm_RadioBank                           = 1
};
typedef int XPLMBankID;

// Sentinel returned by FMOD_RESULT-returning wrappers when the symbol is
// unavailable at runtime (distinct from FMOD_OK == 0).
static constexpr int kFmodUnavailable        = -1;

#if defined(_FMOD_COMMON_H) || (defined(_XPLMSound_h_) && defined(XPLM400))
typedef ::FMOD_RESULT       FMOD_RESULT;
typedef ::FMOD_SOUND_FORMAT FMOD_SOUND_FORMAT;
typedef ::FMOD_CHANNEL      FMOD_CHANNEL;
typedef ::FMOD_VECTOR       FMOD_VECTOR;
static constexpr FMOD_RESULT       kFmodOk              = ::FMOD_OK;
static constexpr FMOD_SOUND_FORMAT kFmodSoundFormatPcm16 = ::FMOD_SOUND_FORMAT_PCM16;
static constexpr FMOD_RESULT       FMOD_OK              = ::FMOD_OK;
static constexpr FMOD_SOUND_FORMAT FMOD_SOUND_FORMAT_PCM16 = ::FMOD_SOUND_FORMAT_PCM16;
#else
enum {
    FMOD_OK                                  = 0
};
typedef int FMOD_RESULT;

enum {
    FMOD_SOUND_FORMAT_PCM16                  = 2
};
typedef int FMOD_SOUND_FORMAT;

static constexpr FMOD_RESULT       kFmodOk              = FMOD_OK;
static constexpr FMOD_SOUND_FORMAT kFmodSoundFormatPcm16 = FMOD_SOUND_FORMAT_PCM16;

typedef void FMOD_CHANNEL;

struct FMOD_VECTOR {
    float x;
    float y;
    float z;
};
#endif

typedef void (*XPLMPCMComplete_f)(void* inRefcon, FMOD_RESULT status);

#if defined(_FMOD_COMMON_H)
typedef ::FMOD_STUDIO_SYSTEM* (*XPLMGetFMODStudio_f)(void);
inline XPLMGetFMODStudio_f Get_XPLMGetFMODStudio() {
    static XPLMGetFMODStudio_f s_fn =
        Detail::FindSymbol<XPLMGetFMODStudio_f>("XPLMGetFMODStudio");
    return s_fn;
}
inline bool Has_XPLMGetFMODStudio() { return Get_XPLMGetFMODStudio() != nullptr; }
inline ::FMOD_STUDIO_SYSTEM* XPLMGetFMODStudio() {
    XPLMGetFMODStudio_f fn = Get_XPLMGetFMODStudio();
    return (fn != nullptr) ? fn() : nullptr;
}

typedef ::FMOD_CHANNELGROUP* (*XPLMGetFMODChannelGroup_f)(XPLMAudioBus audioType);
inline XPLMGetFMODChannelGroup_f Get_XPLMGetFMODChannelGroup() {
    static XPLMGetFMODChannelGroup_f s_fn =
        Detail::FindSymbol<XPLMGetFMODChannelGroup_f>("XPLMGetFMODChannelGroup");
    return s_fn;
}
inline bool Has_XPLMGetFMODChannelGroup() { return Get_XPLMGetFMODChannelGroup() != nullptr; }
inline ::FMOD_CHANNELGROUP* XPLMGetFMODChannelGroup(XPLMAudioBus audioType) {
    XPLMGetFMODChannelGroup_f fn = Get_XPLMGetFMODChannelGroup();
    return (fn != nullptr) ? fn(audioType) : nullptr;
}
#endif // _FMOD_COMMON_H

typedef FMOD_CHANNEL* (*XPLMPlayPCMOnBus_f)(
    void* audioBuffer, int bufferSize, FMOD_SOUND_FORMAT soundFormat,
    int freqHz, int numChannels, int loop, XPLMAudioBus audioType,
    XPLMPCMComplete_f inCallback, void* inRefcon);
inline XPLMPlayPCMOnBus_f Get_XPLMPlayPCMOnBus() {
    static XPLMPlayPCMOnBus_f s_fn =
        Detail::FindSymbol<XPLMPlayPCMOnBus_f>("XPLMPlayPCMOnBus");
    return s_fn;
}
inline bool Has_XPLMPlayPCMOnBus() { return Get_XPLMPlayPCMOnBus() != nullptr; }
inline FMOD_CHANNEL* XPLMPlayPCMOnBus(
    void* audioBuffer, int bufferSize, FMOD_SOUND_FORMAT soundFormat,
    int freqHz, int numChannels, int loop, XPLMAudioBus audioType,
    XPLMPCMComplete_f inCallback, void* inRefcon) {
    XPLMPlayPCMOnBus_f fn = Get_XPLMPlayPCMOnBus();
    return (fn != nullptr)
        ? fn(audioBuffer, bufferSize, soundFormat, freqHz, numChannels,
             loop, audioType, inCallback, inRefcon)
        : nullptr;
}

typedef FMOD_RESULT (*XPLMStopAudio_f)(FMOD_CHANNEL* fmod_channel);
inline XPLMStopAudio_f Get_XPLMStopAudio() {
    static XPLMStopAudio_f s_fn =
        Detail::FindSymbol<XPLMStopAudio_f>("XPLMStopAudio");
    return s_fn;
}
inline bool Has_XPLMStopAudio() { return Get_XPLMStopAudio() != nullptr; }
inline FMOD_RESULT XPLMStopAudio(FMOD_CHANNEL* fmod_channel) {
    XPLMStopAudio_f fn = Get_XPLMStopAudio();
    return (fn != nullptr) ? fn(fmod_channel) : static_cast<FMOD_RESULT>(kFmodUnavailable);
}

typedef FMOD_RESULT (*XPLMSetAudioPosition_f)(
    FMOD_CHANNEL* fmod_channel, FMOD_VECTOR* position, FMOD_VECTOR* velocity);
inline XPLMSetAudioPosition_f Get_XPLMSetAudioPosition() {
    static XPLMSetAudioPosition_f s_fn =
        Detail::FindSymbol<XPLMSetAudioPosition_f>("XPLMSetAudioPosition");
    return s_fn;
}
inline bool Has_XPLMSetAudioPosition() { return Get_XPLMSetAudioPosition() != nullptr; }
inline FMOD_RESULT XPLMSetAudioPosition(
    FMOD_CHANNEL* fmod_channel, FMOD_VECTOR* position, FMOD_VECTOR* velocity) {
    XPLMSetAudioPosition_f fn = Get_XPLMSetAudioPosition();
    return (fn != nullptr) ? fn(fmod_channel, position, velocity)
                           : static_cast<FMOD_RESULT>(kFmodUnavailable);
}

typedef FMOD_RESULT (*XPLMSetAudioFadeDistance_f)(
    FMOD_CHANNEL* fmod_channel, float min_fade_distance, float max_fade_distance);
inline XPLMSetAudioFadeDistance_f Get_XPLMSetAudioFadeDistance() {
    static XPLMSetAudioFadeDistance_f s_fn =
        Detail::FindSymbol<XPLMSetAudioFadeDistance_f>("XPLMSetAudioFadeDistance");
    return s_fn;
}
inline bool Has_XPLMSetAudioFadeDistance() { return Get_XPLMSetAudioFadeDistance() != nullptr; }
inline FMOD_RESULT XPLMSetAudioFadeDistance(
    FMOD_CHANNEL* fmod_channel, float min_fade_distance, float max_fade_distance) {
    XPLMSetAudioFadeDistance_f fn = Get_XPLMSetAudioFadeDistance();
    return (fn != nullptr) ? fn(fmod_channel, min_fade_distance, max_fade_distance)
                           : static_cast<FMOD_RESULT>(kFmodUnavailable);
}

typedef FMOD_RESULT (*XPLMSetAudioVolume_f)(FMOD_CHANNEL* fmod_channel, float source_volume);
inline XPLMSetAudioVolume_f Get_XPLMSetAudioVolume() {
    static XPLMSetAudioVolume_f s_fn =
        Detail::FindSymbol<XPLMSetAudioVolume_f>("XPLMSetAudioVolume");
    return s_fn;
}
inline bool Has_XPLMSetAudioVolume() { return Get_XPLMSetAudioVolume() != nullptr; }
inline FMOD_RESULT XPLMSetAudioVolume(FMOD_CHANNEL* fmod_channel, float source_volume) {
    XPLMSetAudioVolume_f fn = Get_XPLMSetAudioVolume();
    return (fn != nullptr) ? fn(fmod_channel, source_volume)
                           : static_cast<FMOD_RESULT>(kFmodUnavailable);
}

typedef FMOD_RESULT (*XPLMSetAudioPitch_f)(FMOD_CHANNEL* fmod_channel, float audio_pitch_hz);
inline XPLMSetAudioPitch_f Get_XPLMSetAudioPitch() {
    static XPLMSetAudioPitch_f s_fn =
        Detail::FindSymbol<XPLMSetAudioPitch_f>("XPLMSetAudioPitch");
    return s_fn;
}
inline bool Has_XPLMSetAudioPitch() { return Get_XPLMSetAudioPitch() != nullptr; }
inline FMOD_RESULT XPLMSetAudioPitch(FMOD_CHANNEL* fmod_channel, float audio_pitch_hz) {
    XPLMSetAudioPitch_f fn = Get_XPLMSetAudioPitch();
    return (fn != nullptr) ? fn(fmod_channel, audio_pitch_hz)
                           : static_cast<FMOD_RESULT>(kFmodUnavailable);
}

typedef FMOD_RESULT (*XPLMSetAudioCone_f)(
    FMOD_CHANNEL* fmod_channel, float inside_angle, float outside_angle,
    float outside_volume, FMOD_VECTOR* orientation);
inline XPLMSetAudioCone_f Get_XPLMSetAudioCone() {
    static XPLMSetAudioCone_f s_fn =
        Detail::FindSymbol<XPLMSetAudioCone_f>("XPLMSetAudioCone");
    return s_fn;
}
inline bool Has_XPLMSetAudioCone() { return Get_XPLMSetAudioCone() != nullptr; }
inline FMOD_RESULT XPLMSetAudioCone(
    FMOD_CHANNEL* fmod_channel, float inside_angle, float outside_angle,
    float outside_volume, FMOD_VECTOR* orientation) {
    XPLMSetAudioCone_f fn = Get_XPLMSetAudioCone();
    return (fn != nullptr)
        ? fn(fmod_channel, inside_angle, outside_angle, outside_volume, orientation)
        : static_cast<FMOD_RESULT>(kFmodUnavailable);
}

} // namespace DynaXPLM

#endif // DYNA_XPLM_SOUND_H
