#pragma once

// InlineEQ Windows Audio APO - stable identities.
//
// These GUIDs are part of the shipping contract. Changing a CLSID changes the
// registry identity that endpoint FX state refers to, so treat them as frozen
// once a phase is accepted.
//
// {8E1B4C62-7D3A-4E58-9C21-6A4F0D7B3E90}
#define INLINEEQ_APO_CLSID_STRING L"{8E1B4C62-7D3A-4E58-9C21-6A4F0D7B3E90}"

// {9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}
#define INLINEEQ_APO_NEUTRAL_CLSID_STRING L"{9F2C5D73-8E4B-4F69-AD32-7B501E8C4FA1}"

// Canonical display names. These are what the Windows Audio effects UI and the
// Equalizer-APO-style endpoint association write.
#define INLINEEQ_APO_NEUTRAL_NAME L"InlineEQ Neutral Pass-Through"

// Registration root read by the Windows audio engine.
#define INLINEEQ_APO_REGISTRATION_SUBKEY L"AudioEngine\\AudioProcessingObjects"