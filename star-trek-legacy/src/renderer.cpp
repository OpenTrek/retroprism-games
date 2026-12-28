#include "protocol.h"
#include "visual/icon.hpp"
#include "visual/gl.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <png.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <vector>
#include <sstream>
#include "scene.hpp"

static constexpr const char *vertex = R"(
layout(location=0) in vec4 pos;
layout(location=1) in vec4 color;
layout(location=2) in vec2 uv;
out vec4 tint;
out vec2 coord;
void main() {
    gl_Position = pos;
    tint = color.bgra;
    coord = uv;
})";
static constexpr const char *fragment = R"(
uniform sampler2D image;
uniform bool textured;
in vec4 tint;
in vec2 coord;
out vec4 result;
void main() {
    result = tint * (textured ? texture(image, coord) : vec4(1));
})";

static void upload(GLuint id, Command cmd, void *data) {
    GLenum bind = cmd.op == TEX ? GL_TEXTURE_2D : GL_TEXTURE_CUBE_MAP;
    GLenum target = cmd.op == TEX ? GL_TEXTURE_2D : GL_TEXTURE_CUBE_MAP_POSITIVE_X + (cmd.op - FACE);
    glBindTexture(bind, id);
    glTexParameteri(bind, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(bind, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if ((cmd.c & 0xffffff) == 0x545844) {
        GLenum fmt = cmd.c == 0x31545844 ? 0x83f1 : cmd.c == 0x33545844 ? 0x83f2 : 0x83f3;
        glCompressedTexImage2D(target, 0, fmt, cmd.a, cmd.b, 0, cmd.bytes, data);
    } else if (cmd.c == 26) {
        glTexImage2D(target, 0, GL_RGBA8, cmd.a, cmd.b, 0, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV, data);
    } else if (cmd.bytes == cmd.a * cmd.b * 4) {
        glTexImage2D(target, 0, cmd.c == 22 ? GL_RGB8 : GL_RGBA8, cmd.a, cmd.b, 0, GL_BGRA,
                     GL_UNSIGNED_BYTE, data);
    } else
        fprintf(stderr, "Unsupported format %u\n", cmd.c);
    if (glGetError())
        throw std::runtime_error("OpenGL texture upload failed");
}

// The retail menus keep their 4:3 proportions centered in the native viewport.
// Only scripted input and probes use these reference coordinates. SDL mouse
// events already use native pixels.
static SDL_Point uiPoint(int w, int h, int x, int y) {
    return {(w - h * 4 / 3) / 2 + x * h / 768, y * h / 768};
}

// The retail layout has six full-width rows in the main menu and four in
// Options. Sample the blue button fills away from text and the cursor.
static bool menuVisible(int w, int h, bool options) {
    unsigned char pixels[12 * 4];
    for (int y : {360, 410, 610}) {
        auto pt = uiPoint(w, h, 340, y);
        glReadPixels(pt.x, h - 1 - pt.y, 12, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        unsigned green = 0;
        for (int i = 0; i < 12; i++)
            green += pixels[4 * i + 1];
        if ((green > 12 * 88) != (y == 410 || !options))
            return false;
    }
    return true;
}

static void capture(retro::gl::Context &ctx, int w, int h, const char *name) {
    std::vector<unsigned char> pixels(size_t(w) * h * 4);
    ctx.readBGRA(pixels.data(), w, h);
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = w;
    image.height = h;
    image.format = PNG_FORMAT_BGR;
    std::vector<unsigned char> rgb;
    rgb.reserve(w * h * 3);
    for (size_t i = 0; i < pixels.size(); i += 4)
        rgb.insert(rgb.end(), pixels.begin() + i, pixels.begin() + i + 3);
    if (!png_image_write_to_file(&image, name, 0, rgb.data(), 0, nullptr))
        throw std::runtime_error("Capture failed");
}

#include "mission-check.hpp"
static void poll(Events &input) {
    SDL_Event event;
    input.dx = input.dy = input.wheel = 0;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F12))
            input.quit = 1;
        if (event.type == SDL_MOUSEMOTION) {
            input.dx += event.motion.xrel;
            input.dy += event.motion.yrel;
        }
        if (event.type == SDL_MOUSEWHEEL)
            input.wheel += event.wheel.y * 120;
    }
    input.buttons = SDL_GetMouseState(&input.x, &input.y);
    const auto *keys = SDL_GetKeyboardState(nullptr);
    for (int i = 0; i < 26; i++)
        input.keys['A' + i] = keys[SDL_SCANCODE_A + i];
    for (int i = 0; i < 10; i++)
        input.keys['0' + i] = keys[i ? SDL_SCANCODE_1 + i - 1 : SDL_SCANCODE_0];
    for (int i = 0; i < 11; i++)
        input.keys[112 + i] = keys[SDL_SCANCODE_F1 + i];
    input.keys[8] = keys[SDL_SCANCODE_BACKSPACE];
    input.keys[9] = keys[SDL_SCANCODE_TAB];
    input.keys[16] = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
    input.keys[17] = keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL];
    input.keys[18] = keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT];
    input.keys[19] = keys[SDL_SCANCODE_PAUSE];
    input.keys[20] = keys[SDL_SCANCODE_CAPSLOCK];
    input.keys[33] = keys[SDL_SCANCODE_PAGEUP];
    input.keys[34] = keys[SDL_SCANCODE_PAGEDOWN];
    input.keys[46] = keys[SDL_SCANCODE_DELETE];
    input.keys[107] = keys[SDL_SCANCODE_KP_PLUS];
    input.keys[109] = keys[SDL_SCANCODE_KP_MINUS];
    input.keys[187] = keys[SDL_SCANCODE_EQUALS];
    input.keys[189] = keys[SDL_SCANCODE_MINUS];
    input.keys[220] = keys[SDL_SCANCODE_BACKSLASH];
    input.keys[27] = keys[SDL_SCANCODE_ESCAPE];
    input.keys[13] = keys[SDL_SCANCODE_RETURN];
    input.keys[32] = keys[SDL_SCANCODE_SPACE];
    input.keys[37] = keys[SDL_SCANCODE_LEFT];
    input.keys[38] = keys[SDL_SCANCODE_UP];
    input.keys[39] = keys[SDL_SCANCODE_RIGHT];
    input.keys[40] = keys[SDL_SCANCODE_DOWN];
}

static void serve(SDL_Window *window, int w, int h, bool check) {
    retro::gl::Context ctx(window, 46, true);
    Scene scene;
    if (ctx.version >= 45)
        glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    fprintf(stderr, "OpenGL %d %s\n", ctx.version, ctx.device.c_str());
    bool throttle = SDL_GL_SetSwapInterval(check ? 0 : 1) != 0;
    GLuint shader = ctx.program(vertex, fragment);
    glUseProgram(shader);
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void *)16);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)20);
    for (int i = 0; i < 3; i++)
        glEnableVertexAttribArray(i);
    glEnable(GL_BLEND);
    glViewport(0, 0, w, h);
    GLint textured = glGetUniformLocation(shader, "textured");
    const GLenum blend[] = {GL_ZERO,
                            GL_ZERO,
                            GL_ONE,
                            GL_SRC_COLOR,
                            GL_ONE_MINUS_SRC_COLOR,
                            GL_SRC_ALPHA,
                            GL_ONE_MINUS_SRC_ALPHA,
                            GL_DST_ALPHA,
                            GL_ONE_MINUS_DST_ALPHA,
                            GL_DST_COLOR,
                            GL_ONE_MINUS_DST_COLOR,
                            GL_SRC_ALPHA_SATURATE};
    std::unordered_map<unsigned, GLuint> textures;
    std::vector<unsigned char> bytes;
    Events input{};
    unsigned frame = 0, phase = 0, batches = 0;
    bool verify = check && getenv("STL_MISSION_CHECK");
    std::vector<SDL_Point> route;
    if (check && getenv("STL_ROUTE")) {
        std::istringstream path(getenv("STL_ROUTE"));
        SDL_Point pt;
        char comma;
        while (path >> pt.x >> comma >> pt.y) {
            if (comma != ',' || pt.x < -255 || pt.x >= 1024 || pt.y < 0 || pt.y >= 768)
                throw std::runtime_error("Invalid route");
            route.push_back(pt);
        }
        if (route.empty())
            throw std::runtime_error("Empty route");
    }
    if (check && (getenv("STL_1080P") ? (w != 1920 || h != 1080) : (w != 1024 || h != 768)))
        throw std::runtime_error("Unexpected test resolution");
    Command cmd;
    while (recv(0, &cmd, sizeof(cmd), MSG_WAITALL) == sizeof(cmd)) {
        if (cmd.bytes > 128 * 1024 * 1024)
            throw std::runtime_error("Invalid packet");
        bytes.resize(cmd.bytes);
        if (cmd.bytes && recv(0, bytes.data(), cmd.bytes, MSG_WAITALL) != cmd.bytes)
            break;
        switch (cmd.op) {
        case VIEW:
            glViewport(cmd.id, h - cmd.a - cmd.c, cmd.b, cmd.c);
            break;
        case CODE:
            scene.compile(cmd.id, bytes.data(), cmd.bytes);
            break;
        case FACE:
        case FACE + 1:
        case FACE + 2:
        case FACE + 3:
        case FACE + 4:
        case FACE + 5:
            scene.cubes.insert(cmd.id);
            [[fallthrough]];
        case TEX: {
            auto &id = textures[cmd.id];
            if (!id)
                glGenTextures(1, &id);
            upload(id, cmd, bytes.data());
            break;
        }
        case DROP:
            scene.drop(cmd.id);
            glDeleteTextures(1, &textures[cmd.id]);
            textures.erase(cmd.id);
            break;
        case CLEAR:
            glClearColor(((cmd.a >> 16) & 255) / 255.f, ((cmd.a >> 8) & 255) / 255.f, (cmd.a & 255) / 255.f,
                         (cmd.a >> 24) / 255.f);
            glDepthMask(GL_TRUE);
            {
                float value;
                memcpy(&value, &cmd.b, 4);
                glClearDepth(value);
            }
            glClear(((cmd.id & 1) ? GL_COLOR_BUFFER_BIT : 0) | ((cmd.id & 2) ? GL_DEPTH_BUFFER_BIT : 0));
            break;
        case MESH:
        case DRAW: {
            if (cmd.b >= 12 || cmd.c >= 12 || cmd.a > 6)
                throw std::runtime_error("Unsupported draw");
            const GLenum modes[] = {
                0, GL_POINTS, GL_LINES, GL_LINE_STRIP, GL_TRIANGLES, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN};
            glBlendFunc(blend[cmd.b], blend[cmd.c]);
            if (cmd.op == MESH) {
                if (cmd.bytes <= sizeof(Material))
                    throw std::runtime_error("Short mesh");
                scene.draw(*reinterpret_cast<const Material *>(bytes.data()), textures, modes[cmd.a],
                           cmd.bytes - sizeof(Material));
                batches++;
                break;
            }
            MOJOSHADER_glBindShaders(nullptr, nullptr);
            glBindVertexArray(vao);
            glUseProgram(shader);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_CULL_FACE);
            glUniform1i(textured, cmd.id != 0);
            glBindTexture(GL_TEXTURE_2D, cmd.id ? textures.at(cmd.id) : 0);
            glBufferData(GL_ARRAY_BUFFER, cmd.bytes, bytes.data(), GL_STREAM_DRAW);
            glDrawArrays(modes[cmd.a], 0, cmd.bytes / sizeof(Vertex));
            break;
        }
        case FLIP: {
            ++frame;
            bool finish = false;
            if (!route.empty()) {
                if (frame >= (phase ? 66u : 85u)) {
                    if (verify)
                        checkMission(ctx, phase, batches, w, h);
                    char path[64];
                    snprintf(path, sizeof(path), "../route-%02u.png", phase);
                    capture(ctx, w, h, path);
                    fprintf(stderr, "Captured %s\n", path);
                    finish = phase == route.size();
                    ++phase;
                    frame = 0;
                }
            } else if (check) {
                if (frame > 300)
                    throw std::runtime_error("Menu navigation timed out");
                if (frame >= 75 && menuVisible(w, h, phase == 1)) {
                    const char *shots[] = {"../menu.png", "../options.png", "../return.png"};
                    capture(ctx, w, h, shots[phase]);
                    fprintf(stderr, "Verified %s\n", shots[phase]);
                    ++phase;
                    frame = 0;
                }
            }
            batches = 0;
            SDL_GL_SwapWindow(window);
            if (!check && throttle)
                SDL_Delay(12);
            poll(input);
            if (!route.empty()) {
                input = {};
                if (phase && !finish) {
                    auto step = route[phase - 1];
                    auto point = step.x > 0 ? uiPoint(w, h, step.x, step.y) : SDL_Point{w / 2, h / 2};
                    input.x = point.x;
                    input.y = point.y;
                    if (frame >= 10 && frame < (step.x < 0 && step.y > 0 ? (unsigned)step.y + 10 : 16u)) {
                        if (step.x < 0)
                            input.keys[(-step.x) & 255] = 1;
                        else if (step.x)
                            input.buttons = 1;
                    }
                }
                input.quit = finish;
                SDL_Delay(10);
            } else if (check) {
                input = {};
                auto point = uiPoint(w, h, 512, phase == 2 ? 562 : 510);
                input.x = point.x;
                input.y = point.y;
                input.buttons = phase && frame >= 14 && frame < 22;
                input.quit = phase == 3;
                SDL_Delay(12);
            }
            if (send(0, &input, sizeof(input), MSG_NOSIGNAL) != sizeof(input) || input.quit)
                return;
            break;
        }
        default:
            throw std::runtime_error("Unknown renderer command");
        }
    }
}
int main(int argc, char **argv) {
    if (argc != 4 || SDL_Init(SDL_INIT_VIDEO) != 0)
        return 2;
    int w = atoi(argv[1]), h = atoi(argv[2]);
    bool check = atoi(argv[3]) != 0;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    Uint32 flags = SDL_WINDOW_OPENGL;
    SDL_DisplayMode desktop{};
    if (check)
        flags |= SDL_WINDOW_HIDDEN;
    else if (getenv("STL_1080P") && !SDL_GetDesktopDisplayMode(0, &desktop) && w == desktop.w &&
             h == desktop.h)
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    auto *window = SDL_CreateWindow("Star Trek: Legacy | RetroPrism", SDL_WINDOWPOS_CENTERED,
                                    SDL_WINDOWPOS_CENTERED, w, h, flags);
    retro::windowIcon(window);
    SDL_ShowCursor(SDL_DISABLE);
    try {
        serve(window, w, h, check);
    } catch (const std::exception &e) {
        fprintf(stderr, "Legacy renderer: %s\n", e.what());
        return 2;
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
}
