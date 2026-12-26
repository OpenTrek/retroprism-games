#pragma once
#include <stdint.h>
// No punteros por el socket. Todos los campos son iguales en i386 y x86-64.
enum { UPLOAD=1, CLEAR, DRAW, SWAP, MENU };
typedef struct {
    uint32_t op, id, flags, count;
    int32_t x,y,w,h;
    float depth;
} Packet;
typedef struct { int32_t type, key, x, y; } Input;
