#include "src/legacy-shader.hpp"
int main() {
    uint32_t code[] = {0xfffe0101, 0x0003fffe, 78,         0x80020001, 0x80000000, 81,
                       0xa00f0000, 78,         0x80020002, 0x80000000, 0,          78,
                       0x80020004, 0x80ff0002, 78,         0x80040003, 0x80ff0002, 0xffff};
    auto normalize = [&] { normalizeVertexShader(reinterpret_cast<unsigned char *>(code), sizeof(code)); };
    normalize();
    if (code[2] != 78 || code[7] != 78 || code[11] != 19 || code[14] != 78)
        return 1;
    code[11] = 78;
    code[0] = 0xfffe0200;
    normalize();
    return code[11] != 78;
}
