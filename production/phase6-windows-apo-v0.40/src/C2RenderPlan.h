#pragma once

// C2.3 offline only. A single render path, one active mode, two required
// originals. No registry identities, device selection or runtime policy lookup.
#ifndef INLINEEQ_APO_C2_OFFLINE
#error The synthetic stage identities must not be used by a deployable APO
#endif
#include <windows.h>
#include <audioenginebaseapo.h>

namespace InlineEqApo::C2
{
// Distinct test identities for the two positions, not shipping CLSIDs. Two
// streams have independent objects of the *same* pre-mix class.
inline constexpr CLSID PreMix{0x6d68f461,0xe53a,0x4730,{0x93,0xde,0xaa,0x70,0x8c,0xab,0x77,0xb7}};
inline constexpr CLSID PostMix{0xd5c35f2a,0x14a5,0x4a56,{0xaf,0xc1,0x59,0x51,0x77,0xaf,0xcc,0x01}};

enum class Slot : UINT32 { None = 0, Lfx = 1, Gfx = 2, Sfx = 5, Mfx = 6, Efx = 7 };
// Supplied by the test controller for this very signal path, not inferred
// from whether another endpoint or the ASIO backend happens to be active.
enum class OtherCorrection : UINT32 { Unknown, Absent, Present };

struct Stage
{
    Slot slot;
    CLSID original;
    CLSID metadata;
};

struct RenderPlan
{
    Stage pre, post;
    Slot owner; // one choice, never two independently enabled booleans
    OtherCorrection elsewhere;

    bool Valid() const noexcept
    {
        const bool pair = (pre.slot == Slot::Lfx && post.slot == Slot::Gfx) ||
            (pre.slot == Slot::Sfx && (post.slot == Slot::Mfx || post.slot == Slot::Efx));
        return pair && (owner == pre.slot || owner == post.slot) &&
            elsewhere == OtherCorrection::Absent && pre.original != post.original &&
            pre.metadata != post.metadata;
    }
};

using CreateStage = HRESULT (WINAPI*)(const RenderPlan*, REFCLSID,
    IAudioProcessingObject*, IAudioProcessingObject**);
} // namespace InlineEqApo::C2
