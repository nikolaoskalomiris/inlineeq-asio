#pragma once

// Non-realtime validation shared by APO negotiation and the WASAPI diagnostic.
// This is an identity contract, not an assertion that Windows or any particular
// driver exposes these formats, or that EQ is implemented for every encoding.
#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <cstdint>

namespace InlineEqApo
{
struct LinearAudioFormat
{
    WORD tag;
    WORD channels;
    DWORD rate;
    WORD containerBits;
    WORD validBits;
    DWORD mask;
    WORD stride;

    bool operator==(const LinearAudioFormat& rhs) const noexcept
    {
        return tag == rhs.tag && channels == rhs.channels && rate == rhs.rate &&
               containerBits == rhs.containerBits && validBits == rhs.validBits &&
               mask == rhs.mask && stride == rhs.stride;
    }
};

inline bool ParseLinearFormat(const WAVEFORMATEX* wave, LinearAudioFormat& result) noexcept
{
    if (!wave || wave->nChannels < AUDIO_MIN_CHANNELS || wave->nChannels > AUDIO_MAX_CHANNELS ||
        wave->nSamplesPerSec < AUDIO_MIN_FRAMERATE || wave->nSamplesPerSec > AUDIO_MAX_FRAMERATE)
        return false;

    LinearAudioFormat f{wave->wFormatTag, wave->nChannels, wave->nSamplesPerSec,
        wave->wBitsPerSample, wave->wBitsPerSample, 0, wave->nBlockAlign};
    if (f.tag == WAVE_FORMAT_EXTENSIBLE)
    {
        if (wave->cbSize < sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) return false;
        const auto& ext = *reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(wave);
        constexpr GUID pcm{WAVE_FORMAT_PCM,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
        constexpr GUID ieee{WAVE_FORMAT_IEEE_FLOAT,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
        if (ext.SubFormat == pcm) f.tag = WAVE_FORMAT_PCM;
        else if (ext.SubFormat == ieee) f.tag = WAVE_FORMAT_IEEE_FLOAT;
        else return false; // including encoded passthrough/IEC61937
        f.validBits = ext.Samples.wValidBitsPerSample;
        f.mask = ext.dwChannelMask;
        if (f.mask)
        {
            unsigned speakers = 0;
            for (DWORD m = f.mask; m; m &= m - 1) ++speakers;
            if (speakers != f.channels) return false;
        }
    }
    // Zero mask means discrete/unspecified. Never infer a remix or pair.
    if (f.tag == WAVE_FORMAT_PCM)
    {
        if (f.containerBits != 8 && f.containerBits != 16 &&
            f.containerBits != 24 && f.containerBits != 32) return false;
        if (!f.validBits || f.validBits > f.containerBits) return false;
    }
    else if (f.tag == WAVE_FORMAT_IEEE_FLOAT)
    {
        if ((f.containerBits != 32 && f.containerBits != 64) || f.validBits != f.containerBits)
            return false;
    }
    else return false;

    if (f.stride != f.channels * (f.containerBits / 8u) ||
        std::uint64_t(f.rate) * f.stride != wave->nAvgBytesPerSec) return false;
    result = f;
    return true;
}
} // namespace InlineEqApo
