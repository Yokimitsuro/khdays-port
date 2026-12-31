#include "core/models/game_looks.h"

#include <algorithm>
#include <cmath>

namespace studio {

namespace {

namespace assets = khdays::assets;

template <class A> const A* named(const std::vector<A>& all, const std::string& name) {
    if (name.empty())
        return nullptr;
    const auto it = std::find_if(all.begin(), all.end(), [&](const A& a) { return a.name == name; });
    return it == all.end() ? nullptr : &*it;
}

std::array<float, 3> rgb555(std::uint16_t c) {
    return {static_cast<float>(c & 31u) / 31.0f, static_cast<float>(c >> 5 & 31u) / 31.0f,
            static_cast<float>(c >> 10 & 31u) / 31.0f};
}

}  // namespace

std::vector<GameMeshLook> game_looks(const GameModel& g, const std::string& animation, float frame) {
    const auto& looks = g.looks;
    const auto* visibility = named(looks.visibility, animation);
    const auto* colour = named(looks.colour, animation);
    const auto* srt = named(looks.srt, animation);
    const auto* pattern = named(looks.pattern, animation);
    // the game samples a whole frame (FX_Whole(frame) in each NNSi_G3dAnmCalcNs*)
    const int f = static_cast<int>(std::floor(std::max(0.0f, frame)));
    std::vector<GameMeshLook> out;
    out.reserve(g.model.meshes.size());
    for (const auto& mesh : g.model.meshes) {
        GameMeshLook look;
        look.shown = mesh.node_visible;
        if (visibility != nullptr) {
            if (const auto v = visibility->visible(mesh.node, f))
                look.shown = *v;
        }
        std::uint16_t diffuse = mesh.material_diffuse;
        look.alpha = mesh.material_alpha;
        if (colour != nullptr) {
            const int m = colour->find(mesh.material_name);
            if (m >= 0) {
                const auto c = colour->sample(static_cast<std::size_t>(m), f);
                diffuse = c.diffuse;
                look.alpha = static_cast<float>(c.alpha) / 31.0f;
            }
        }
        look.colour = rgb555(diffuse);
        // NNSi_G3dFuncSbc_SHP draws only a shown node's shapes with a material of some alpha (render
        // flags & 0x303 == 1: NODE sets bit 0, MAT bit 1 for alpha 0)
        look.shown = look.shown && look.alpha > 0.0f;
        bool has_srt = mesh.texture_srt_set;
        assets::TextureSrt values = mesh.texture_srt;
        if (srt != nullptr) {
            const int m = srt->find(mesh.material_name);
            if (m >= 0) {
                values = srt->sample(static_cast<std::size_t>(m), f);
                has_srt = true;
            }
        }
        if (has_srt) {
            look.texture_matrix = true;
            look.uv =
                assets::texture_matrix(g.model.texture_matrix_mode, values, mesh.texture_size[0], mesh.texture_size[1]);
        }
        look.texture = mesh.texture_name;
        if (pattern != nullptr) {
            const int m = pattern->find(mesh.material_name);
            if (m >= 0) {
                auto [texture, palette] = pattern->sample(static_cast<std::size_t>(m), f);
                if (!texture.empty()) {
                    look.texture = std::move(texture);
                    look.palette = std::move(palette);
                }
            }
        }
        out.push_back(std::move(look));
    }
    return out;
}

std::vector<std::pair<std::string, int>> look_only_animations(const GameModel& g) {
    std::vector<std::pair<std::string, int>> out;
    const auto add = [&](const std::string& name, int frames) {
        if (std::any_of(g.animations.begin(), g.animations.end(),
                        [&](const GameAnimation& a) { return a.name == name; }))
            return;
        const auto it = std::find_if(out.begin(), out.end(), [&](const auto& o) { return o.first == name; });
        if (it == out.end())
            out.emplace_back(name, frames);
        else
            it->second = std::max(it->second, frames);
    };
    for (const auto& a : g.looks.visibility)
        add(a.name, a.frames);
    for (const auto& a : g.looks.colour)
        add(a.name, a.frames);
    for (const auto& a : g.looks.pattern)
        add(a.name, a.frames);
    for (const auto& a : g.looks.srt)
        add(a.name, a.frames);
    return out;
}

int look_frames(const GameModel& g, const std::string& animation) {
    int frames = 0;
    const auto take = [&](const auto& all) {
        if (const auto* a = named(all, animation))
            frames = std::max(frames, a->frames);
    };
    take(g.looks.visibility);
    take(g.looks.colour);
    take(g.looks.pattern);
    take(g.looks.srt);
    return frames;
}

}  // namespace studio
