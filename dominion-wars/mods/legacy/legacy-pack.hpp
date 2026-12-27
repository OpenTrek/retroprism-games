#pragma once
#include <cmath>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace legacy {
struct Vertex {
    float pos[3], normal[3], tex[3];
};
struct Pack {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<unsigned char> bgra;
    uint32_t side;

    explicit Pack(const std::string &path) {
        static_assert(sizeof(Vertex) == 36);
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        auto size = in.tellg();
        in.seekg(0);
        auto check = [&](bool ok) {
            if (!ok)
                throw std::runtime_error("Invalid RPL1 model: " + path);
        };
        uint32_t header[4];
        check(bool(in.read(reinterpret_cast<char *>(header), sizeof header)));
        auto nv = header[1], ni = header[2];
        side = header[3];
        check(header[0] == 0x314c5052 && nv && nv <= 1000000 && ni && !(ni % 3) && ni <= 3000000 &&
              side >= 4 && side <= 4096 && !(side % 4));
        check(size == std::streamoff(sizeof header + nv * sizeof(Vertex) + ni * 4 + side * side * 4));
        auto read = [&](auto &a, size_t count) {
            a.resize(count);
            check(bool(in.read(reinterpret_cast<char *>(a.data()), count * sizeof(a[0]))));
        };
        read(vertices, nv);
        read(indices, ni);
        for (auto &v : vertices) {
            for (float x : v.pos)
                check(std::abs(x) <= 1.001f);
            for (float x : v.normal)
                check(std::abs(x) <= 1.001f);
            for (float x : v.tex)
                check(std::isfinite(x));
            check(v.tex[2] >= 0 && v.tex[2] <= 3 && v.tex[2] == std::floor(v.tex[2]));
        }
        for (auto i : indices)
            check(i < nv);
        read(bgra, side * side * 4);
    }
};
} // namespace legacy
