#pragma once
#include <array>
#include <cstdint>
#include <cstddef>

// Semantic roles are deliberately independent of parameters and widget IDs.
// Append roles when new components are introduced; retain the existing keys.
namespace samplerTheme
{
enum Role : std::size_t { background, panel, inset, border, text, value, track, knob,
                          accent, layer1, layer2, active, sync, cursor, loopMarker1, loopMarker2, playheadCursor, envelope1, envelope2, learnOutline, learnArmed, count };
struct RoleInfo { const char* key; const char* title; std::uint32_t factory; };
inline constexpr std::array<RoleInfo, count> roles {{
    {"background", "Window background", 0xff1b2026},
    {"panel", "Panel background", 0xff292c31},
    {"inset", "Waveform / grid background", 0xff171b20},
    {"border", "Panel / control borders", 0xff41454c},
    {"text", "Control labels", 0xff8d949e},
    {"value", "Values / header text", 0xffc5c8cd},
    {"track", "Knob tracks / grid lines", 0xff343940},
    {"knob", "Knob bodies", 0xff2b3036},
    {"accent", "Header / general accent", 0xff72b9a9},
    {"layer1", "Sample / sequencer 1", 0xffc4a269},
    {"layer2", "Sample / sequencer 2", 0xff729d9a},
    {"active", "Active controls / solo", 0xffffad42},
    {"sync", "Sync indicators", 0xff55c96b},
    {"cursor", "Sample boundary cursors", 0xffc5c8cd},
    {"loopMarker1", "Sample 1 loop markers", 0xff866332},
    {"loopMarker2", "Sample 2 loop markers", 0xff416d69},
    {"playheadCursor", "Playback cursors", 0xffc5c8cd},
    {"envelope1", "Sample 1 envelope", 0xfff0e4cc},
    {"envelope2", "Sample 2 envelope", 0xffd6ecea},
    {"learnOutline", "MIDI Learn outlines", 0xff619dde},
    {"learnArmed", "MIDI Learn armed", 0xffffad42}
}};
using Palette = std::array<std::uint32_t, count>;
constexpr Palette factoryPalette() noexcept
{
    Palette p{};
    for (std::size_t i = 0; i < count; ++i) p[i] = roles[i].factory;
    return p;
}
constexpr std::uint32_t opaque(std::uint32_t c) noexcept { return c | 0xff000000u; }
constexpr int validZoom(int z) noexcept { return z < 75 ? 75 : z > 300 ? 300 : z; }
struct InterfaceState
{
    Palette colours = factoryPalette();
    int zoom = 100;
    bool sequencers = false;
};
}
