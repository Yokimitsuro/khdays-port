// What a KH1 room's step effects are chosen by (docs/KH2_MAPS.md, "Steps in a KH1 room"): the masks of its .dpx's
// directory, the ground under a character and the events KH1 Sora's motions name (xa_ex_0010.mset).
#pragma once

#include "khdays/assets/kh2_effect.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace khdays::kh1_steps {

// In water, by how deep (sub_1402998A0): 10 under 20 units, 11 under 50, 12 deeper
constexpr int kShallow = 10, kWading = 11, kDeep = 12;
inline int water_ground(float depth)
{
    return depth < 20.0F ? kShallow : depth < 50.0F ? kWading : kDeep;
}

// A collision face's: water (the ground line's query mode 6, sub_140192990) and its ground kind (sub_140191D30)
inline bool is_water(std::uint32_t flags)
{
    return (flags & 6U) == 0 && (flags & 0xF0U) == 0x50U;
}
inline int ground_kind(std::uint32_t flags)
{
    return static_cast<int>(flags >> 18U & 15U);
}

// A motion's effect action as the two bits its element must have (sub_1402C2660)
inline std::uint32_t event_bits(int action)
{
    return (0x80000000U >> static_cast<unsigned>(action / 8)) | (1U << static_cast<unsigned>(action % 8));
}
constexpr std::uint32_t kSplash = 0x80000008U; // into the water from the air (sub_1402C21D0)

// The first element for `ground`, `events` and Sora (sub_1401DFFE0: every bit asked for in its masks); its size with
// none. Every player here is taken as Sora, whose motions these are (character bit 0).
inline std::size_t find(const std::vector<assets::kh2::EffectElement> &elements, int ground, std::uint32_t events)
{
    const std::uint32_t g = 1U << static_cast<unsigned>(ground);
    std::size_t i = 0;
    while (i < elements.size() && ((elements[i].grounds & g) == 0 || (elements[i].events & events) != events ||
                                   (elements[i].characters & 1U) == 0))
        ++i;
    return i;
}

// An action of a KH1 motion: when, in 60ths after the foot comes down, and whether at the foot or at the hips
struct Event final {
    int action;
    float after;
    bool foot;
};

// Sora's own for KH2's step actions (kh2_map.h step): walk (motion 2: 1 as a foot comes down), run (motion 5: a foot
// 10 and four ticks on 2, the hips 18 at 0, 6, 18 and 32 of its 36), a jump (motion 8), a landing (motion 11) and an
// attack's feet (motions 65 on). Which foot is KH1's first is not traced: taken as the right.
inline std::span<const Event> events_of(int action)
{
    static constexpr Event walk[] = {{1, 0, true}};
    static constexpr Event left[] = {{10, 0, true}, {2, 4, true}, {18, 6, false}, {18, 10, false}, {18, 16, false}};
    static constexpr Event right[] = {{10, 0, true}, {2, 4, true}, {18, 10, false}};
    static constexpr Event jump[] = {{8, 0, true}}, land[] = {{11, 0, true}}, attack[] = {{0, 0, true}, {8, 0, true}};
    switch (action) {
    case 0:
    case 1: return walk;
    case 2: return left;
    case 3: return right;
    case 4:
    case 5: return jump;
    case 6:
    case 7: return land;
    case 12:
    case 13: return attack;
    default: return {};
    }
}

// Standing still (motion 0, 120 ticks): action 4 at one foot at 2, at the other at 10. The foot (0 left, 1 right)
// whose turn came going from `before` to `now` (ticks since it stood still), -1 none.
constexpr int kIdle = 4;
inline int idle_foot(float before, float now)
{
    constexpr float loop = 120.0F, at[2] = {2.0F, 10.0F};
    for (int foot = 0; foot < 2; ++foot) {
        const float laps =
            before < at[foot] ? 0.0F : static_cast<float>(static_cast<int>((before - at[foot]) / loop) + 1);
        if (at[foot] + laps * loop <= now)
            return foot;
    }
    return -1;
}

} // namespace khdays::kh1_steps
