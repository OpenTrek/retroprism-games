#include "legacy-shader.hpp"
#include <mojoshader/mojoshader.h>
#include <unordered_set>

struct Scene {
    MOJOSHADER_glContext *context;
    std::unordered_map<unsigned, MOJOSHADER_glShader *> code;
    std::unordered_set<unsigned> cubes;
    GLuint vao;
    Scene() {
        context = MOJOSHADER_glCreateContext(
            "glsl120", [](const char *fn, void *) { return SDL_GL_GetProcAddress(fn); }, nullptr, nullptr,
            nullptr, nullptr);
        if (!context)
            throw std::runtime_error(MOJOSHADER_glGetError());
        MOJOSHADER_glMakeContextCurrent(context);
        glGenVertexArrays(1, &vao);
    }
    ~Scene() {
        MOJOSHADER_glBindShaders(nullptr, nullptr);
        for (auto [id, s] : code)
            if (s)
                MOJOSHADER_glDeleteShader(s);
        MOJOSHADER_glDestroyContext(context);
        glDeleteVertexArrays(1, &vao);
    }
    void compile(unsigned id, unsigned char *data, unsigned len) {
        normalizeVertexShader(data, len);
        auto *s = MOJOSHADER_glCompileShader(data, len, nullptr, 0, nullptr, 0);
        if (!s)
            fprintf(stderr, "Shader %x: %s\n", id, MOJOSHADER_glGetError());
        code[id] = s;
    }
    void drop(unsigned id) {
        if (auto i = code.find(id); i != code.end()) {
            if (i->second)
                MOJOSHADER_glDeleteShader(i->second);
            code.erase(i);
        }
        cubes.erase(id);
    }
    void draw(const Material &m, const std::unordered_map<unsigned, GLuint> &textures, GLenum mode,
              unsigned length) {
        auto *vs = code.at(m.vs), *ps = code.at(m.ps);
        if (!vs || !ps)
            return;
        glBindVertexArray(vao);
        MOJOSHADER_glBindShaders(vs, ps);
        MOJOSHADER_glSetVertexShaderUniformF(0, m.registers[0][0], 256);
        MOJOSHADER_glSetPixelShaderUniformF(0, m.registers[1][0], 224);
        if (m.ztest) {
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_NEVER + m.ztest - 1);
        } else
            glDisable(GL_DEPTH_TEST);
        glDepthMask(m.zwrite != 0);
        if (m.cull > 1) {
            glEnable(GL_CULL_FACE);
            glCullFace(m.cull == 3 ? GL_FRONT : GL_BACK);
        } else
            glDisable(GL_CULL_FACE);
        for (unsigned i = 0; i < 8; i++) {
            const unsigned id = m.texture[i];
            glActiveTexture(GL_TEXTURE0 + i);
            bool cube = cubes.count(id);
            GLuint tex = id ? textures.at(id) : 0;
            glBindTexture(GL_TEXTURE_CUBE_MAP, cube ? tex : 0);
            glBindTexture(GL_TEXTURE_2D, cube ? 0 : tex);
            if (!cube && tex) {
                auto wrap = [](unsigned u) {
                    return u == 3 ? GL_CLAMP_TO_EDGE : u == 2 ? GL_MIRRORED_REPEAT : GL_REPEAT;
                };
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap(m.address[i] & 255));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap(m.address[i] >> 8));
            }
        }
        glActiveTexture(GL_TEXTURE0);
        glBufferData(GL_ARRAY_BUFFER, length, &m + 1, GL_STREAM_DRAW);
        auto attr = [&](MOJOSHADER_usage u, int size, uintptr_t offset) {
            bool color = u == MOJOSHADER_USAGE_COLOR;
            MOJOSHADER_glSetVertexAttribute(u, 0, size,
                                            color ? MOJOSHADER_ATTRIBUTE_UBYTE : MOJOSHADER_ATTRIBUTE_FLOAT,
                                            color, m.stride, (void *)offset);
        };
        attr(MOJOSHADER_USAGE_POSITION, 3, 0);
        if (m.stride == 24) {
            attr(MOJOSHADER_USAGE_COLOR, 4, 12);
            attr(MOJOSHADER_USAGE_TEXCOORD, 2, 16);
        } else {
            attr(MOJOSHADER_USAGE_NORMAL, 3, 12);
            attr(MOJOSHADER_USAGE_TEXCOORD, 2, 24);
            if (m.stride == 56) {
                attr(MOJOSHADER_USAGE_TANGENT, 3, 32);
                attr(MOJOSHADER_USAGE_BINORMAL, 3, 44);
            }
        }
        MOJOSHADER_glProgramReady();
        glDrawArrays(mode, 0, length / m.stride);
        if (auto e = glGetError()) {
            static int warnings = 0;
            if (warnings++ < 12)
                fprintf(stderr, "Draw %x/%x: GL %04x %s\n", m.vs, m.ps, e, MOJOSHADER_glGetError());
        }
    }
};
