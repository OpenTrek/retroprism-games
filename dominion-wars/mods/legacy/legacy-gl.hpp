#pragma once
#include <string>
#include <stdexcept>

namespace legacy {
// Both desktop renderers use a depth-only pass before the lit geometry.
class Shadow {
    GLuint depth = 0, fbo = 0, program = 0;
    static constexpr int side = 1024;

  public:
    Shadow() = default;
    Shadow(const Shadow &) = delete;
    ~Shadow() {
        glDeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &depth);
        glDeleteProgram(program);
    }
    template <class Context> void init(const Context &ctx) {
        GLint old;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &old);
        program = ctx.program(R"(
layout(location=0) in vec3 p;
uniform mat4 lightMatrix;
void main(){
    vec4 clip=lightMatrix*vec4(p,1.);
    gl_Position=vec4(clip.xy,2.*clip.z-clip.w,clip.w);
})",
                              "void main(){}");
        glGenTextures(1, &depth);
        glBindTexture(GL_TEXTURE_2D, depth);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, side, side, 0, GL_DEPTH_COMPONENT, GL_FLOAT,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
        glDrawBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Legacy shadow framebuffer incomplete");
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, old);
    }
    template <class Draw> void render(Draw draw) const {
        GLint old, viewport[4];
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &old);
        glGetIntegerv(GL_VIEWPORT, viewport);
        const bool scissor = glIsEnabled(GL_SCISSOR_TEST);
        glDisable(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glViewport(0, 0, side, side);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_CULL_FACE);
        glClearDepth(1.);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(program);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.5f, 2.f);
        draw(glGetUniformLocation(program, "lightMatrix"));
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, old);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        if (scissor)
            glEnable(GL_SCISSOR_TEST);
    }
    GLuint texture() const {
        return depth;
    }
};

// The scene and emitter attachments are kept separate through the two
// horizontal filters. The vertical pass adds their light before the HUD.
class Bloom {
    GLuint fbo = 0, blur[2]{}, horizontal = 0, vertical = 0;
    int w = 0, h = 0;
    static constexpr char vertex[] = R"(
out vec2 uv;
void main(){
    uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(2.*uv-1.,0.,1.);
})";
    static constexpr char filter[] = R"(
in vec2 uv;
uniform sampler2D imageA,imageB;
uniform vec2 stepUV;
layout(location=0) out vec4 result;
#ifdef FIRST
layout(location=1) out vec4 glow;
#endif
const float bloomKernel[7]=float[7](.199471,.176033,.120985,.064759,.026995,.008764,.002216);
const float glowKernel[5]=float[5](.3,.15,.07,.03,.01);
void main(){
    vec3 bright=vec3(0),halo=vec3(0);
    for(int i=-6;i<=6;++i){
        vec2 coord=uv+float(i)*stepUV;
        vec3 c=textureLod(imageA,coord,0.).rgb;
        vec4 source=textureLod(imageB,coord,0.);
#ifdef FIRST
        c*=.18/(.08+.001);
        c=max(vec3(0),c*(1.+c/(.8*.8))-5.);
        c=c/(10.+c)*clamp(-source.a,0.,1.);
#endif
        bright+=c*bloomKernel[abs(i)];
        if(abs(i)<=4)halo+=source.rgb*glowKernel[abs(i)];
    }
#ifdef FIRST
    result=vec4(1.9*bright,0);
    glow=vec4(1.9*halo,0);
#else
    result=vec4(1.-exp(-1.9*(bright+halo)),0);
#endif
})";

  public:
    Bloom() = default;
    Bloom(const Bloom &) = delete;
    ~Bloom() {
        glDeleteFramebuffers(1, &fbo);
        glDeleteTextures(2, blur);
        glDeleteProgram(horizontal);
        glDeleteProgram(vertical);
    }
    template <class Context>
    void apply(const Context &ctx, GLuint scene, GLuint selection, int width, int height, int left = 0,
               int bottom = 0) {
        GLint old, previous, viewport[4], box[4];
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &old);
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_SCISSOR_BOX, box);
        bool scissor = glIsEnabled(GL_SCISSOR_TEST);
        if (!fbo) {
            horizontal = ctx.program(vertex, (std::string("#define FIRST\n") + filter).c_str());
            vertical = ctx.program(vertex, filter);
            glGenFramebuffers(1, &fbo);
            glGenTextures(2, blur);
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glActiveTexture(GL_TEXTURE0);
        if (w != width || h != height) {
            w = width;
            h = height;
            for (int i = 0; i < 2; ++i) {
                glBindTexture(GL_TEXTURE_2D, blur[i]);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D,
                                       blur[i], 0);
            }
            GLenum targets[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
            glDrawBuffers(2, targets);
            if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Legacy bloom framebuffer incomplete");
        }
        auto pass = [&](GLuint shader, GLuint a, GLuint b, float dx, float dy) {
            glUseProgram(shader);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, b);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, a);
            glUniform1i(glGetUniformLocation(shader, "imageB"), 1);
            glUniform2f(glGetUniformLocation(shader, "stepUV"), dx, dy);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        };
        glViewport(0, 0, w, h);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        pass(horizontal, scene, selection, 1.f / w, 0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, old);
        GLenum buffers[3];
        for (int i = 0; i < 3; ++i) {
            GLint value;
            glGetIntegerv(GL_DRAW_BUFFER0 + i, &value);
            buffers[i] = value;
        }
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glEnable(GL_SCISSOR_TEST);
        glScissor(left, bottom, w - left, h - bottom);
        glEnable(GL_BLEND);
        // Screen the halo over the hull to preserve detail in highlights.
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        pass(vertical, blur[0], blur[1], 0, 1.f / h);
        glDrawBuffers(3, buffers);
        glDisable(GL_BLEND);
        if (!scissor)
            glDisable(GL_SCISSOR_TEST);
        glScissor(box[0], box[1], box[2], box[3]);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(previous);
    }
};
} // namespace legacy
