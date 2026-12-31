#pragma once
#include "visual/gl.hpp"
#ifndef GL_GLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES
#endif
#include <GL/glcorearb.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <errno.h>
#include <fcntl.h>
#include <filesystem>
#include <signal.h>
#include <spawn.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char **environ;

namespace dw {

// Streams Bink (.bik) or drop-in HD remasters (video-hd/<name>.{mp4,mkv,webm})
// in the 64-bit OpenGL renderer via FFmpeg and presents them with anti-ringing
// Catmull-Rom bicubic scaling and optional Contrast-Adaptive Sharpening (CAS).
class VideoPlayer {
    GLuint program = 0, vao = 0, tex = 0;
    GLint locImage = -1, locTexSize = -1, locOutSize = -1, locMode = -1;
    uint32_t currentId = 0;
    int texW = 0, texH = 0;
    int streamW = 0, streamH = 0;
    int origW = 0, origH = 0;
    int destX = 0, destY = 0;
    double streamFps = 30.0;
    bool isOverride = false;
    bool hasFrame = false;
    bool eof = false;
    int decodedFrame = -1;
    std::string sourcePath;
    int pipeFd = -1;
    pid_t childPid = -1;
    std::vector<uint8_t> frameBuf;

    static constexpr const char *vertSrc = R"(
out vec2 uv;
void main(){
    vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    uv=vec2(p.x,1.-p.y);
    gl_Position=vec4(p*2.-1.,0.,1.);
})";

    static constexpr const char *fragSrc = R"(
in vec2 uv;
uniform sampler2D image;
uniform vec2 texSize,outSize;
uniform int mode; // 0: nearest, 1: anti-ringing bicubic, 2: bicubic + CAS
out vec4 color;

vec4 cubicW(float t){
    float t2=t*t,t3=t2*t;
    return vec4(-.5*t+t2-.5*t3, 1.-2.5*t2+1.5*t3,
                .5*t+2.*t2-1.5*t3, -.5*t2+.5*t3);
}

vec3 sampleBicubic(vec2 tc){
    vec2 p=tc*texSize-.5;
    vec2 f=fract(p);
    vec2 base=floor(p);
    vec4 wx=cubicW(f.x),wy=cubicW(f.y);
    vec3 sum=vec3(0.);
    vec3 lo=vec3(1.),hi=vec3(0.);
    for(int j=0;j<4;++j){
        vec3 row=vec3(0.);
        for(int i=0;i<4;++i){
            vec2 q=(clamp(base+vec2(float(i-1),float(j-1)),vec2(0.),texSize-1.)+.5)/texSize;
            vec3 s=textureLod(image,q,0.).rgb;
            if(i>=1&&i<=2&&j>=1&&j<=2){lo=min(lo,s);hi=max(hi,s);}
            row+=wx[i]*s;
        }
        sum+=wy[j]*row;
    }
    // Clamp Catmull-Rom lobes to the inner 2x2 texels to prevent edge ringing.
    return clamp(sum,lo,hi);
}

vec3 evalPixel(vec2 tc){
    if(mode==0)return textureLod(image,tc,0.).rgb;
    if(texSize.x>=outSize.x-.5&&texSize.y>=outSize.y-.5)return textureLod(image,tc,0.).rgb;
    return sampleBicubic(tc);
}

float dither(vec2 p){
    float n=fract(52.9829189*fract(dot(p,vec2(.06711056,.00583715))));
    return (n-.5)/255.;
}

void main(){
    vec3 c=evalPixel(uv);
    if(mode==2){
        vec2 stepUV=1./outSize;
        vec3 a=evalPixel(clamp(uv-vec2(stepUV.x,0.),0.,1.));
        vec3 b=evalPixel(clamp(uv+vec2(stepUV.x,0.),0.,1.));
        vec3 d=evalPixel(clamp(uv-vec2(0.,stepUV.y),0.,1.));
        vec3 e=evalPixel(clamp(uv+vec2(0.,stepUV.y),0.,1.));
        vec3 low=min(c,min(min(a,b),min(d,e)));
        vec3 high=max(c,max(max(a,b),max(d,e)));
        vec3 w=-.155*sqrt(clamp(min(low,1.-high)/max(high,.001),0.,1.));
        c=clamp((c+w*(a+b+d+e))/(1.+4.*w),0.,1.);
    }
    if(mode>0)c=clamp(c+dither(gl_FragCoord.xy),0.,1.);
    color=vec4(c,1.);
})";

    static std::string ffmpegPath() {
        const char *env = std::getenv("RP_FFMPEG");
        return (env && *env) ? env : "/usr/bin/ffmpeg";
    }

    static bool probeStream(const std::string &path, int &w, int &h, double &fps) {
        int pfd[2];
        if (pipe2(pfd, O_CLOEXEC))
            return false;
        int devnull = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        std::string bin = ffmpegPath();
        char *argv[] = {
            bin.data(), const_cast<char *>("-nostdin"), const_cast<char *>("-hide_banner"),
            const_cast<char *>("-i"), const_cast<char *>(path.c_str()), nullptr
        };
        posix_spawn_file_actions_t act;
        posix_spawn_file_actions_init(&act);
        if (devnull >= 0)
            posix_spawn_file_actions_adddup2(&act, devnull, 0);
        if (devnull >= 0)
            posix_spawn_file_actions_adddup2(&act, devnull, 1);
        posix_spawn_file_actions_adddup2(&act, pfd[1], 2);
        posix_spawn_file_actions_addclosefrom_np(&act, 3);
        pid_t pid = -1;
        int err = posix_spawn(&pid, argv[0], &act, nullptr, argv, environ);
        posix_spawn_file_actions_destroy(&act);
        if (devnull >= 0)
            ::close(devnull);
        ::close(pfd[1]);
        if (err) {
            ::close(pfd[0]);
            return false;
        }
        std::string out;
        char buf[512];
        while (out.size() < 16384) {
            ssize_t n = ::read(pfd[0], buf, sizeof(buf));
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                break;
            out.append(buf, size_t(n));
        }
        ::close(pfd[0]);
        while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}

        // Parse FFmpeg's stream summary line: "Stream #...: Video: ..., WxH ..., FPS fps"
        size_t pos = out.find("Video:");
        if (pos == std::string::npos)
            return false;
        size_t end = out.find('\n', pos);
        std::string line = out.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        int pw = 0, ph = 0;
        for (size_t i = 0; i < line.size(); ++i) {
            if (line[i] != ' ' && line[i] != ',')
                continue;
            int a = 0, b = 0, consumed = 0;
            if (std::sscanf(line.c_str() + i + 1, "%dx%d%n", &a, &b, &consumed) == 2 &&
                a >= 16 && a <= 4096 && b >= 16 && b <= 4096) {
                char next = line[i + 1 + size_t(consumed)];
                if (next == '\0' || next == ',' || next == ' ' || next == '[') {
                    pw = a;
                    ph = b;
                    break;
                }
            }
        }
        double rate = 0.0;
        for (const char *tag : {" fps", " tbr"}) {
            size_t t = line.find(tag);
            if (t == std::string::npos)
                continue;
            size_t s = t;
            while (s > 0 && ((line[s - 1] >= '0' && line[s - 1] <= '9') || line[s - 1] == '.'))
                --s;
            if (s < t) {
                rate = std::strtod(line.c_str() + s, nullptr);
                if (rate >= 1.0 && rate <= 240.0)
                    break;
                rate = 0.0;
            }
        }
        if (!pw || !ph)
            return false;
        w = pw;
        h = ph;
        fps = rate > 0.0 ? rate : 30.0;
        return true;
    }

    static bool readExact(int fd, uint8_t *dst, size_t need) {
        size_t got = 0;
        while (got < need) {
            ssize_t n = ::read(fd, dst + got, need - got);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                return false;
            got += size_t(n);
        }
        return true;
    }

    void stopProcess() {
        if (childPid > 0)
            kill(childPid, SIGKILL);
        if (pipeFd >= 0) {
            ::close(pipeFd);
            pipeFd = -1;
        }
        if (childPid > 0) {
            while (waitpid(childPid, nullptr, 0) < 0 && errno == EINTR) {}
            childPid = -1;
        }
    }

    bool spawnDecoder() {
        stopProcess();
        eof = false;
        decodedFrame = -1;
        int pfd[2];
        if (pipe2(pfd, O_CLOEXEC))
            return false;
        fcntl(pfd[1], F_SETPIPE_SZ, 1048576);
        int devnull = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        std::string bin = ffmpegPath();
        std::vector<char *> argv;
        argv.push_back(bin.data());
        argv.push_back(const_cast<char *>("-nostdin"));
        argv.push_back(const_cast<char *>("-loglevel"));
        argv.push_back(const_cast<char *>("error"));
        if (!isOverride) {
            argv.push_back(const_cast<char *>("-f"));
            argv.push_back(const_cast<char *>("bink"));
        }
        argv.push_back(const_cast<char *>("-i"));
        argv.push_back(const_cast<char *>(sourcePath.c_str()));
        argv.push_back(const_cast<char *>("-map"));
        argv.push_back(const_cast<char *>("0:v:0"));
        argv.push_back(const_cast<char *>("-an"));
        argv.push_back(const_cast<char *>("-pix_fmt"));
        argv.push_back(const_cast<char *>("rgb24"));
        argv.push_back(const_cast<char *>("-f"));
        argv.push_back(const_cast<char *>("rawvideo"));
        argv.push_back(const_cast<char *>("pipe:1"));
        argv.push_back(nullptr);

        posix_spawn_file_actions_t act;
        posix_spawn_file_actions_init(&act);
        if (devnull >= 0)
            posix_spawn_file_actions_adddup2(&act, devnull, 0);
        posix_spawn_file_actions_adddup2(&act, pfd[1], 1);
        posix_spawn_file_actions_addclosefrom_np(&act, 3);
        pid_t pid = -1;
        int err = posix_spawn(&pid, argv[0], &act, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&act);
        if (devnull >= 0)
            ::close(devnull);
        ::close(pfd[1]);
        if (err) {
            ::close(pfd[0]);
            return false;
        }
        pipeFd = pfd[0];
        childPid = pid;
        return true;
    }

    void ensureGL(const retro::gl::Context &ctx) {
        if (!program) {
            program = ctx.program(vertSrc, fragSrc);
            locImage = glGetUniformLocation(program, "image");
            locTexSize = glGetUniformLocation(program, "texSize");
            locOutSize = glGetUniformLocation(program, "outSize");
            locMode = glGetUniformLocation(program, "mode");
        }
        if (!vao)
            glGenVertexArrays(1, &vao);
        if (!tex)
            glGenTextures(1, &tex);
    }

  public:
    VideoPlayer() = default;
    VideoPlayer(const VideoPlayer &) = delete;
    VideoPlayer &operator=(const VideoPlayer &) = delete;
    ~VideoPlayer() {
        stopProcess();
        if (tex)
            glDeleteTextures(1, &tex);
        if (vao)
            glDeleteVertexArrays(1, &vao);
        if (program)
            glDeleteProgram(program);
    }

    bool open(uint32_t id, const std::string &relPath, int w, int h, int x, int y, float fps) {
        stopProcess();
        currentId = id;
        origW = w;
        origH = h;
        destX = x;
        destY = y;
        streamW = w;
        streamH = h;
        streamFps = fps > 0.5f ? double(fps) : 30.0;
        isOverride = false;
        hasFrame = false;
        sourcePath = relPath;

        // Optional private HD remasters live in video-hd/<stem>.{mp4,mkv,webm}.
        const char *hdEnv = std::getenv("DW_VIDEO_HD");
        std::filesystem::path hdRoot = (hdEnv && *hdEnv) ? hdEnv : "video-hd";
        std::string stem = std::filesystem::path(relPath).stem().string();
        if (!stem.empty() && stem.find("..") == std::string::npos) {
            for (const char *ext : {".mp4", ".mkv", ".webm"}) {
                auto candidate = hdRoot / (stem + ext);
                int pw = 0, ph = 0;
                double pfps = 0.0;
                if (std::filesystem::is_regular_file(candidate) && probeStream(candidate.string(), pw, ph, pfps)) {
                    sourcePath = candidate.string();
                    streamW = pw;
                    streamH = ph;
                    streamFps = pfps;
                    isOverride = true;
                    break;
                }
            }
        }
        frameBuf.resize(size_t(streamW) * size_t(streamH) * 3);
        if (!spawnDecoder()) {
            fprintf(stderr, "Video decode failed: %s\n", sourcePath.c_str());
            return false;
        }
        fprintf(stderr, "Video %s %s (%dx%d %.2f fps)\n",
                isOverride ? "HD" : "BIK", sourcePath.c_str(), streamW, streamH, streamFps);
        return true;
    }

    void close(uint32_t id) {
        if (id && id != currentId)
            return;
        // Stop FFmpeg immediately, but retain the last uploaded GL texture
        // so the final frame can still be presented on the closing SWAP.
        stopProcess();
    }

    void discard() {
        stopProcess();
        currentId = 0;
        hasFrame = false;
    }

    bool draw(const retro::gl::Context &ctx, uint32_t id, float seconds, int x, int y,
              int screenW, int screenH, bool hdUI, bool cas) {
        if (!id || id != currentId || streamW <= 0 || streamH <= 0)
            return false;
        ensureGL(ctx);
        destX = x;
        destY = y;

        int target = std::max(0, int(std::floor(double(seconds) * streamFps + 0.002)));
        if (pipeFd >= 0 && target + 1 < decodedFrame) {
            // Looped back to the start via BinkGoto.
            spawnDecoder();
        }
        bool updated = false;
        if (pipeFd >= 0 && !eof) {
            int steps = 0;
            while (decodedFrame < target && steps < 12) {
                if (!readExact(pipeFd, frameBuf.data(), frameBuf.size())) {
                    eof = true;
                    stopProcess();
                    break;
                }
                ++decodedFrame;
                updated = true;
                ++steps;
            }
        }
        if (updated) {
            glBindTexture(GL_TEXTURE_2D, tex);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            if (texW != streamW || texH != streamH) {
                texW = streamW;
                texH = streamH;
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, texW, texH, 0, GL_RGB, GL_UNSIGNED_BYTE, frameBuf.data());
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texW, texH, GL_RGB, GL_UNSIGNED_BYTE, frameBuf.data());
            }
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            hasFrame = true;
        }
        if (!hasFrame)
            return false;

        int vx = 0, vy = 0, vw = screenW, vh = screenH;
        if (hdUI) {
            double scale = std::min(double(screenW) / streamW, double(screenH) / streamH);
            vw = std::max(1, int(std::lround(streamW * scale)));
            vh = std::max(1, int(std::lround(streamH * scale)));
            vx = (screenW - vw) / 2;
            vy = (screenH - vh) / 2;
        } else {
            int left = (screenW - screenH * 4 / 3) / 2;
            int areaW = screenH * 4 / 3;
            vx = left + destX * areaW / 800;
            vw = std::max(1, origW * areaW / 800);
            vh = std::max(1, origH * screenH / 600);
            vy = screenH - (destY + origH) * screenH / 600;
        }

        const char *casEnv = std::getenv("DW_VIDEO_CAS");
        if (casEnv && !std::strcmp(casEnv, "0"))
            cas = false;
        else if (casEnv && !std::strcmp(casEnv, "1"))
            cas = true;
        int mode = !hdUI ? 0 : (cas ? 2 : 1);

        glBindTexture(GL_TEXTURE_2D, tex);
        GLint filter = mode == 0 ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);

        glViewport(vx, vy, vw, vh);
        glScissor(vx, vy, vw, vh);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);

        glUseProgram(program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glUniform1i(locImage, 0);
        glUniform2f(locTexSize, float(texW), float(texH));
        glUniform2f(locOutSize, float(vw), float(vh));
        glUniform1i(locMode, mode);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glViewport(0, 0, screenW, screenH);
        glScissor(0, 0, screenW, screenH);
        return true;
    }
};

} // namespace dw
