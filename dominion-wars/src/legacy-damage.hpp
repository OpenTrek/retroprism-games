#pragma once
#ifndef GL_GLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES
#endif
#include <GL/glcorearb.h>
#include "damage.hpp"
#include "visual/gl.hpp"
#include "visual/mods.hpp"
#include <algorithm>
#include <array>
#include <map>

namespace legacy {
// The game shows hull damage by swapping the mesh and texture of each of its
// four sections. A replacement hull covers both, so read the stage from the
// suppressed draws and paint the original damage onto the new surface: a
// volume holds, around every point, what the closest original texel shows.
class SectionDamage {
    using Key = std::array<float, 6>;
    struct Spot {
        unsigned section, stage;
    };
    struct Sample {
        float x, y, z;
        uint32_t rgba; // damaged texel, coverage in alpha
    };
    static constexpr int longest = 128, reach = 6;
    std::map<std::string, std::map<Key, Spot>> sheets;
    std::array<std::array<std::vector<Sample>, 4>, 4> samples; // [section][stage]
    std::map<unsigned, GLuint> cache;
    float voxel = 0;
    template <class T> static Key uv(const T *t) {
        return {t[0].u, t[0].v, t[1].u, t[1].v, t[2].u, t[2].v};
    }

  public:
    using Stages = std::array<unsigned, 4>;
    std::array<int, 3> size{};
    std::array<float, 3> low{};
    SectionDamage() = default;
    SectionDamage(const SectionDamage &) = delete;
    SectionDamage &operator=(const SectionDamage &) = delete;
    ~SectionDamage() {
        for (auto &entry : cache)
            glDeleteTextures(1, &entry.second);
    }

    // Size the volume to the replacement hull. Call before add().
    void match(const catalog::Model &surface) {
        float high[3] = {-1e30f, -1e30f, -1e30f};
        low = {1e30f, 1e30f, 1e30f};
        for (auto &part : surface.parts)
            for (auto &a : part.triangles) {
                float p[] = {a.x, a.y, a.z};
                for (int k = 0; k < 3; ++k) {
                    low[k] = std::min(low[k], p[k]);
                    high[k] = std::max(high[k], p[k]);
                }
            }
        float extent = std::max({high[0] - low[0], high[1] - low[1], high[2] - low[2]});
        if (!(extent > 0))
            return;
        voxel = extent / (longest - 2 * reach);
        for (int k = 0; k < 3; ++k) {
            low[k] -= reach * voxel;
            size[k] = int((high[k] - low[k]) / voxel) + reach + 1;
        }
    }
    std::array<float, 3> scale() const {
        return {1 / (voxel * size[0]), 1 / (voxel * size[1]), 1 / (voxel * size[2])};
    }
    // `model` comes from Archive::load(item, {s, s, s, s}), stage 0 included.
    void add(const catalog::Model &clean, const catalog::Model &model, unsigned stage) {
        if (stage > 3 || !(voxel > 0))
            return;
        for (size_t i = 0; i < model.images.size(); ++i) {
            auto &image = model.images[i];
            auto *base = stage ? damage::reference(clean, model.names[i]) : nullptr;
            auto field = base ? damage::mask(*base, image) : catalog::Image{};
            std::map<Key, Spot> *lookup = nullptr;
            if (field.w)
                lookup = &sheets[retro::Mods::keyOf(image.pixels, image.w, image.h)];
            for (auto &part : model.parts) {
                if (part.image != i || part.section > 3)
                    continue;
                auto &out = samples[part.section][stage];
                for (size_t t = 0; t + 2 < part.triangles.size(); t += 3) {
                    auto *c = &part.triangles[t];
                    if (lookup)
                        lookup->emplace(uv(c), Spot{part.section, stage});
                    auto length = [](auto &a, auto &b) {
                        return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
                    };
                    float edge = std::max({length(c[0], c[1]), length(c[1], c[2]), length(c[2], c[0])});
                    int n = std::clamp(int(edge / (voxel * .6f)) + 1, 1, 200);
                    for (int j = 0; j <= n; ++j)
                        for (int k = 0; k <= n - j; ++k) {
                            float u = float(j) / n, v = float(k) / n;
                            auto mix = [&](float x, float y, float z) {
                                return x + (y - x) * u + (z - x) * v;
                            };
                            uint32_t rgba = 0;
                            if (field.w) {
                                auto texel = [](float t, int s) {
                                    return std::min(s - 1, int((t - std::floor(t)) * s));
                                };
                                int x = texel(mix(c[0].u, c[1].u, c[2].u), field.w);
                                int y = texel(mix(c[0].v, c[1].v, c[2].v), field.h);
                                size_t at = size_t(y) * field.w + x;
                                rgba = (image.pixels[at] & 0xffffffu) | (field.pixels[at] << 24);
                            }
                            out.push_back({mix(c[0].x, c[1].x, c[2].x), mix(c[0].y, c[1].y, c[2].y),
                                           mix(c[0].z, c[1].z, c[2].z), rgba});
                        }
                }
            }
        }
    }
    // RGBA voxels for one combination of section stages.
    std::vector<uint32_t> voxels(const Stages &stages) const {
        size_t total = size_t(size[0]) * size[1] * size[2];
        std::vector<std::array<uint32_t, 5>> sum(total); // rgb*a, a, count
        for (unsigned section = 0; section < 4; ++section) {
            unsigned stage = std::min(stages[section], 3u);
            for (auto &s : samples[section][stage]) {
                float p[] = {s.x, s.y, s.z};
                int at[3];
                for (int k = 0; k < 3; ++k)
                    at[k] = int(std::floor((p[k] - low[k]) / voxel));
                if (at[0] < 0 || at[1] < 0 || at[2] < 0 || at[0] >= size[0] || at[1] >= size[1] || at[2] >= size[2])
                    continue;
                auto &v = sum[(size_t(at[2]) * size[1] + at[1]) * size[0] + at[0]];
                uint32_t a = s.rgba >> 24;
                for (int k = 0; k < 3; ++k)
                    v[k] += (s.rgba >> 8 * k & 255) * a;
                v[3] += a;
                v[4]++;
            }
        }
        std::vector<uint32_t> out(total);
        std::vector<char> filled(total);
        std::vector<size_t> front, next;
        for (size_t i = 0; i < total; ++i) {
            auto &v = sum[i];
            if (!v[4])
                continue;
            uint32_t rgba = (v[3] / v[4]) << 24;
            if (v[3])
                for (int k = 0; k < 3; ++k)
                    rgba |= (v[k] / v[3]) << 8 * k;
            out[i] = rgba;
            filled[i] = 1;
            front.push_back(i);
        }
        // The new plating sits a little off the old one. Carry each value out.
        const std::ptrdiff_t stride[] = {1, size[0], std::ptrdiff_t(size[0]) * size[1]};
        for (int step = 0; step < reach; ++step) {
            next.clear();
            for (size_t i : front) {
                size_t at[] = {i % size[0], i / size[0] % size[1], i / stride[2]};
                for (int k = 0; k < 3; ++k)
                    for (int d = -1; d <= 1; d += 2) {
                        if ((d < 0 && at[k] == 0) || (d > 0 && at[k] + 1 == size_t(size[k])))
                            continue;
                        size_t j = i + d * stride[k];
                        if (filled[j])
                            continue;
                        filled[j] = 1;
                        out[j] = out[i];
                        next.push_back(j);
                    }
            }
            front.swap(next);
        }
        return out;
    }
    // 3D texture for these stages, or zero for an intact ship.
    GLuint texture(const Stages &stages) {
        unsigned key = stages[0] | stages[1] << 2 | stages[2] << 4 | stages[3] << 6;
        if (!key || !(voxel > 0))
            return 0;
        auto &id = cache[key];
        if (id)
            return id;
        auto data = voxels(stages);
        GLint old;
        glGetIntegerv(GL_TEXTURE_BINDING_3D, &old);
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_3D, id);
        glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, size[0], size[1], size[2], 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     data.data());
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        for (auto axis : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
            glTexParameteri(GL_TEXTURE_3D, axis, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_3D, old);
        return id;
    }
    // One original draw. `sheet` is the key of the texture it uses.
    void read(const std::string &sheet, const retro::gl::Point *points, size_t count,
              Stages &stages) const {
        auto found = sheets.find(sheet);
        if (found == sheets.end())
            return;
        for (size_t i = 0; i + 2 < count; i += 3) {
            auto spot = found->second.find(uv(points + i));
            if (spot == found->second.end())
                continue;
            auto &stage = stages[spot->second.section];
            stage = std::max(stage, spot->second.stage);
        }
    }
};
} // namespace legacy
