# v0.39 release-universality build evidence

Date: 2026-12-05

Source build commit:

~~~text
87973f4b975cc03bb9bda67118e4128e04d6c94e
~~~

Accepted branding input used by the build:

~~~text
resources/InlineEQ.ico
bytes 113737
SHA256 5F0BE466D25ABB56656CCC2277271FFF28D311B4C96F9966965A08D332A5B5CD
BRANDING_ICON_IDENTITY=PASS
BRANDING_ICON_SOURCE=PASS
~~~

Build environment reported:

~~~text
Windows SDK 10.0.26100.0
MSVC 19.44.35230.0
ASIO SDK C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
~~~

The complete owner build passed all deterministic inherited and v0.39-specific
gates. Release-universality gates included:

~~~text
UNIVERSAL_FILTER_CAPACITY=64
UNIVERSAL_ZERO_FILTER_PRESET=PASS
UNIVERSAL_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_FILTER_STATE_SIGNATURE=PASS
UNIVERSAL_PREVIEW_PROTOCOL_V2=PASS
UNIVERSAL_PREVIEW_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_STARTUP_DT770_HARDCODE_ABSENT=PASS
UNIVERSAL_NEUTRAL_FALLBACK=PASS
UNIVERSAL_COMMITTED_PRESET_PERSISTENCE=PASS
UNIVERSAL_EDITOR_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_EDITOR_BAND_CONTROLS=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
CANONICAL_ASIO_IDENTITY_BUILD=PASS
Build succeeded.
~~~

Release-facing artifact identities:

~~~text
InlineEqAsioProxyV039.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0

InlineEqControlPanel.exe
bytes 475136
SHA256 24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41

InlineEqBackendPanelLauncher.exe
bytes 28672
SHA256 E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6
~~~

Warnings were limited to the already-known classes C4324, C4005, C4127,
C4100, LNK4017 and LNK4104. No compile, link, deterministic-probe, branding,
identity or isolation gate failed.

v0.38 remains the accepted registered runtime. This build does not promote or
register v0.39.

Next gate: parser/status preflight for the pinned v0.39 live tools, followed by
one bounded Yamaha Steinberg USB ASIO 96 kHz / 64-sample regression if and only
if the status gate confirms accepted v0.38 is still registered.
