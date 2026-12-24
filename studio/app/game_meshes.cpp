#include "game_meshes.h"

#include "core/models/bones.h"

namespace studio {

void draw_game_meshes(Preview& p, const GameModel& g, const std::vector<Mat>& palette,
                      const std::vector<GameMeshLook>& looks, const GamePicture& picture, const GamePlace& place,
                      bool cull) {
    const auto& meshes = g.model.meshes;
    for (std::size_t m = 0; m < meshes.size() && m < looks.size(); ++m) {
        const auto& mesh = meshes[m];
        const GameMeshLook& look = looks[m];
        if (!look.shown)
            continue;
        PreviewImage image;
        if (!look.texture.empty())
            image = picture(look.texture, look.palette);
        image.repeat = mesh.repeat;
        image.mirror = mesh.mirror;
        const float tw = image.rgba != nullptr ? static_cast<float>(image.width) : 1.0f;
        const float th = image.rgba != nullptr ? static_cast<float>(image.height) : 1.0f;
        const auto& uv = look.uv;
        auto vertex = [&](std::uint32_t index) {
            const auto& v = mesh.vertices[index];
            PreviewVertex o;
            std::array<float, 3> pos{0, 0, 0}, nrm{0, 0, 0};
            for (std::size_t k = 0; k < 4; ++k) {
                const float wgt = v.weights[k];
                const std::uint32_t jt = v.joints[k];
                if (wgt <= 0.0f || jt >= palette.size())
                    continue;
                const auto q = mat_point(palette[jt], v.position);
                const auto n = mat_vec(palette[jt], v.normal);
                for (std::size_t c = 0; c < 3; ++c) {
                    pos[c] += wgt * q[c];
                    nrm[c] += wgt * n[c];
                }
            }
            place(pos, nrm);
            o.position = pos;
            o.normal = nrm;
            float s = v.texcoord[0], t = v.texcoord[1];
            if (look.texture_matrix) {
                const float s0 = s;
                s = uv[0] * s0 + uv[2] * t + uv[4];
                t = uv[1] * s0 + uv[3] * t + uv[5];
            }
            o.uv = {s / tw, t / th};
            // the material's colour until the display list's first COLOR, the vertex's after
            const bool material = index < mesh.material_colour_vertices;
            o.colour = {material ? look.colour[0] : v.color[0] / 255.0f,
                        material ? look.colour[1] : v.color[1] / 255.0f,
                        material ? look.colour[2] : v.color[2] / 255.0f, v.color[3] / 255.0f * look.alpha};
            return o;
        };
        const bool back = cull && !mesh.double_sided;
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
            p.triangle(vertex(mesh.indices[i]), vertex(mesh.indices[i + 1]), vertex(mesh.indices[i + 2]), image, back,
                       {1, 1, 1});
    }
}

}  // namespace studio
