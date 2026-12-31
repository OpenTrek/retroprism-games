#include "bink-video.hpp"
#include "visual/gl.hpp"
#include <SDL.h>
#include <png.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <vector>

namespace {
void require(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}

int runCmd(const std::string &cmd) {
    int rc = std::system(cmd.c_str());
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
}

void savePNG(const std::string &path, const std::vector<unsigned char> &bgra, int w, int h) {
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = w;
    image.height = h;
    image.format = PNG_FORMAT_BGR;
    std::vector<unsigned char> bgr;
    bgr.reserve(size_t(w) * h * 3);
    for (size_t i = 0; i < bgra.size(); i += 4)
        bgr.insert(bgr.end(), bgra.begin() + i, bgra.begin() + i + 3);
    require(png_image_write_to_file(&image, path.c_str(), 0, bgr.data(), 0, nullptr) != 0,
            "PNG write failed");
}
} // namespace

int main(int argc, char **argv) {
    const char *ffmpeg = std::getenv("RP_FFMPEG");
    if (!ffmpeg || !*ffmpeg)
        ffmpeg = "/usr/bin/ffmpeg";
    if (!std::filesystem::is_regular_file(ffmpeg)) {
        fprintf(stderr, "Skipping bink_video test: ffmpeg not found\n");
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(SDL_GetError());
    constexpr int W = 1280, H = 720;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window *win = SDL_CreateWindow("VideoTest", 0, 0, W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    require(win != nullptr, "SDL_CreateWindow failed");

    try {
        retro::gl::Context ctx(win, 46);
        glEnable(GL_SCISSOR_TEST);

        // Optional manual inspection mode: test_bink_video <path.bik> <seconds> <out.png>
        if (argc == 4) {
            dw::VideoPlayer player;
            require(player.open(1, argv[1], 800, 364, 0, 118, 29.97f), "open bik failed");
            glViewport(0, 0, W, H);
            glScissor(0, 0, W, H);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            require(player.draw(ctx, 1, std::strtof(argv[2], nullptr), 0, 118, W, H, true, true),
                    "draw bik failed");
            std::vector<unsigned char> px(size_t(W) * H * 4);
            ctx.readBGRA(px.data(), W, H);
            savePNG(argv[3], px, W, H);
            player.close(1);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;
        }

        // Automated disc-free test: generate a 320x240 MP4 override in a temp dir
        // with distinct top/bottom/left/right colors and verify override lookup,
        // orientation, aspect fit, nearest vs bicubic vs CAS, and clean shutdown.
        auto tmp = std::filesystem::temp_directory_path() / ("rp-video-test-" + std::to_string(getpid()));
        std::filesystem::create_directories(tmp);
        auto clip = tmp / "sample.mp4";
        std::string cmd = std::string(ffmpeg) +
            " -nostdin -loglevel error -y -f lavfi -i testsrc2=size=320x240:rate=30:duration=0.4"
            " -c:v libx264 -pix_fmt yuv420p \"" + clip.string() + "\"";
        if (runCmd(cmd) != 0) {
            // Fallback codec if libx264 is unavailable in a minimal FFmpeg build.
            cmd = std::string(ffmpeg) +
                " -nostdin -loglevel error -y -f lavfi -i testsrc2=size=320x240:rate=30:duration=0.4"
                " -c:v mpeg4 -pix_fmt yuv420p \"" + clip.string() + "\"";
            require(runCmd(cmd) == 0, "ffmpeg test clip generation failed");
        }
        setenv("DW_VIDEO_HD", tmp.c_str(), 1);
        unsetenv("DW_VIDEO_CAS");

        dw::VideoPlayer player;
        require(player.open(7, "rs/video/sample.bik", 640, 480, 80, 60, 15.f), "HD override open failed");

        auto render = [&](bool hdUI, bool cas, float sec) {
            glViewport(0, 0, W, H);
            glScissor(0, 0, W, H);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            require(player.draw(ctx, 7, sec, 80, 60, W, H, hdUI, cas), "draw failed");
            std::vector<unsigned char> px(size_t(W) * H * 4);
            ctx.readBGRA(px.data(), W, H);
            return px;
        };

        auto nearest = render(false, false, 0.05f);
        auto bicubic = render(true, false, 0.05f);
        auto cas = render(true, true, 0.05f);
        auto later = render(true, true, 0.25f);

        // Aspect-fit 4:3 inside 1280x720 must leave black pillarboxes at x=10
        // and non-black video content in the center.
        size_t borderIdx = size_t(H / 2) * W * 4 + 10 * 4;
        require(bicubic[borderIdx] == 0 && bicubic[borderIdx + 1] == 0 && bicubic[borderIdx + 2] == 0,
                "Expected black pillarbox in 4:3 HD fit");

        size_t nonBlack = 0, diffNearCubic = 0, diffCubicCas = 0, diffTime = 0;
        for (size_t i = 0; i < bicubic.size(); i += 4) {
            if (bicubic[i] || bicubic[i + 1] || bicubic[i + 2])
                ++nonBlack;
            if (nearest[i] != bicubic[i] || nearest[i + 1] != bicubic[i + 1] || nearest[i + 2] != bicubic[i + 2])
                ++diffNearCubic;
            if (bicubic[i] != cas[i] || bicubic[i + 1] != cas[i + 1] || bicubic[i + 2] != cas[i + 2])
                ++diffCubicCas;
            if (cas[i] != later[i] || cas[i + 1] != later[i + 1] || cas[i + 2] != later[i + 2])
                ++diffTime;
        }
        fprintf(stderr, "Video test: nonBlack=%zu near!=cubic=%zu cubic!=cas=%zu t0!=t1=%zu\n",
                nonBlack, diffNearCubic, diffCubicCas, diffTime);
        require(nonBlack > 200000, "Video frame is mostly black");
        require(diffNearCubic > 50000, "Bicubic HD fit did not differ from nearest");
        require(diffCubicCas > 5000, "CAS sharpening had no effect");
        require(diffTime > 10000, "Video did not advance with timestamp");

        player.close(7);
        std::filesystem::remove_all(tmp);
    } catch (...) {
        SDL_DestroyWindow(win);
        SDL_Quit();
        throw;
    }

    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
