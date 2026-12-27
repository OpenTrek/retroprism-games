#pragma once
#include <stdint.h>

enum Commands { TEX = 1, DRAW, FLIP, CLEAR, DROP, CODE, MESH, VIEW, FACE };
struct Command {
    uint32_t op, id, a, b, c, bytes;
};
struct Vertex {
    float x, y, z, w;
    uint32_t color;
    float u, v;
};
struct Events {
    int32_t x, y, dx, dy, buttons, wheel, quit;
    uint8_t keys[256];
};

struct Material {
    uint32_t vs, ps, ztest, zwrite, cull, stride;
    uint32_t texture[8], address[8];
    float registers[2][256][4];
};
