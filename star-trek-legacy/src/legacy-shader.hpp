#pragma once
#include <cstdint>
#include <cstring>

// In vs_1_1 EXPP.y returns the fractional part of the source scalar.
// MojoShader's GLSL backend uses exp2 for every mask. Legacy uses just Y
// for phase reduction in the hull distortion shader. Lower that case to
// FRC before compilation so long flights do not overflow the sine polynomial.
inline void normalizeVertexShader(unsigned char *data, unsigned bytes) {
    auto word = [data](unsigned i) {
        uint32_t value;
        std::memcpy(&value, data + i * 4, 4);
        return value;
    };
    const unsigned words = bytes / 4;
    if (!words || word(0) != 0xfffe0101)
        return;
    for (unsigned i = 1; i < words;) {
        uint32_t op = word(i++);
        if (op == 0xffff)
            break;
        if ((op & 65535) == 0xfffe) {
            i += (op >> 16) & 32767; // COMMENT, including CTAB
        } else if (op == 81) {
            i += 5; // DEF has four literal operands
        } else if (op == 78 && i + 1 < words && (word(i) & 0x800f0000) == 0x80020000) {
            uint32_t frc = 19;
            std::memcpy(data + (i - 1) * 4, &frc, 4);
        }
    }
}
