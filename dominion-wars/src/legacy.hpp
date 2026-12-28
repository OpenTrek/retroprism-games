#pragma once
#include "catalog.hpp"
#include "impacts.hpp"
#include "damage.hpp"
#include "visual/gl.hpp"
#include "legacy-pack.hpp"
#include "legacy-gl.hpp"
#include <algorithm>
#include <cstdlib>

namespace legacy {
using retro::gl::HullPose;
constexpr bool blenderHull(int group) {
    return group == 31 || group == 39 || group == 40 || group == 44 || group == 45 || group == 48 || group == 49 || group == 55 || group == 64;
}

inline std::string file(int group) {
    const char *root = getenv("DW_LEGACY_FLEET");
    if (!root || !*root)
        return {};
    return std::string(root) + "/" + std::to_string(group) + ".rpl";
}

struct Scars {
    static constexpr unsigned limit = damage::Impacts::limit + 4;
    static_assert(limit == 28);
    std::array<float, 8 * limit> rows{};
    unsigned count = 0, effects = damage::all;
    bool breach = false;
    void add(const damage::Hit &s, damage::V3 origin, float scale, float seconds) {
        if (count >= limit || !(scale > 0))
            return;
        // Convert normalized picking coordinates to the common BOLT model frame.
        auto center = origin + s.center * (1 / scale);
        float *out = rows.data() + 8 * count++;
        for (float x : {center.x, center.y, center.z, s.radius(), s.normal.x, s.normal.y, s.normal.z,
                        std::exp(-1.45f * std::max(0.f, seconds - s.time))})
            *out++ = x;
        breach |= s.strength > 1;
    }
};

using damage::V3;
inline float length(V3 v) {
    return std::sqrt(v.dot(v));
}
inline V3 unit(V3 v) {
    return v * (1 / std::max(1e-10f, length(v)));
}
inline V3 xyz(const float *v) {
    return {v[0], v[1], v[2]};
}

// Original section damage painted over a replacement hull.
struct Coat {
    GLuint texture = 0;
    std::array<float, 3> low{}, scale{};
};

struct Flash {
    float x, y, q;
    V3 rgb;
};

struct Lighting {
    V3 sun{-.83f, .55f, .05f};
    std::vector<Flash> flashes;
    bool shadows = true;
    bool bloom = true;
    int limit = 8;
    void world(const float *rays) {
        V3 key = unit({-.8f, .51f, .24f});
        sun = {key.dot(unit(xyz(rays))), key.dot(unit(xyz(rays + 3))), -key.dot(unit(xyz(rays + 6)))};
    }
};

class Mesh {
    Shadow shadow;
    V3 origin{};
    GLuint shader = 0, vao = 0, buffers[2]{}, texture = 0;
    unsigned count = 0, decalCount = 0, innerCount = 0;
    GLuint damageTexture = 0;
    float radius = 0;
    catalog::Model picking;

    static constexpr char vertex[] = R"(
layout(location=0) in vec3 point;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 material;
uniform vec4 rows[4];
uniform vec2 center, extent;
uniform vec3 origin;
uniform float hullRadius;
uniform bool viewer;
out vec3 uv, pos, norm, localPoint, localNormal;
void main() {
    vec4 p=vec4(point,1.);
    float w=dot(rows[3],p);
    vec2 xy=center+vec2(dot(rows[0],p),-dot(rows[1],p))/w;
    vec2 screen=xy/extent*vec2(2.,-2.)+vec2(-1.,1.);
    float z=dot(rows[2],p);
    if(viewer)z*=w;
    gl_Position=vec4(screen*w,2.*z-w,w);
    mat3 view=transpose(mat3(normalize(rows[0].xyz),normalize(rows[1].xyz),-normalize(rows[3].xyz)));
    pos=view*(point-origin)/hullRadius;
    norm=view*normal;
    uv=material;
    localPoint=point;
    localNormal=normal;
})";
    static constexpr char fragment[] =
#include "legacy.inc"
        R"(
in vec3 uv, pos, norm, localPoint, localNormal;
uniform sampler2D maps, damageMaps;
uniform vec3 tint, eye;
uniform LegacyLights lights;
uniform sampler2DShadow sunMap;
uniform mat4 sunMatrix;
uniform bool castShadow;
uniform int scarCount, effects;
uniform float hullRadius;
uniform bool interior, decal, coated;
uniform sampler3D coatMap;
uniform vec3 coatLow, coatScale;
uniform vec4 scars[56]; // up to 24 hits and four section previews, two rows apiece
layout(location=0) out vec4 result;
layout(location=1) out vec4 emission;
layout(location=2) out vec4 selectedLight;
)"
#include "sabre-material.inc"
        R"(

void main(){
    vec3 power=vec3(0.),halo=vec3(0.);
    vec3 color=vec3(0.);
    vec4 coat=coated&&!interior?texture(coatMap,(localPoint-coatLow)*coatScale):vec4(0.);
    if(decal){
        if(coat.a>.35)discard;
        float slot=floor(uv.z+.5);
        vec2 base=vec2(mod(slot,2.),floor(slot*.5));
        vec4 ink=texture(maps,(base+clamp(uv.xy,.002,.998))*.25);
        if(ink.a<.5)discard;
        color=ink.rgb*.5+.012;
    }else if(!interior){
        vec3 clip=(sunMatrix*vec4(localPoint,1.)).xyz;
        float shadow=castShadow?legacyVisibility(sunMap,clip,dot(normalize(norm),lights.at[0].xyz)):1.;
#ifdef BLENDER_HULL
        color=blenderShade(normalize(eye-pos),shadow,power,halo);
#else
        color=legacyShade(maps,uv,pos,norm,lights,normalize(eye-pos),shadow,power,halo);
#endif
    }
    vec3 hot=vec3(0.);
    float exposed=0.;
    if(!decal&&coat.a>.01){
        // The original texel, lit like the plating it replaces.
        float cover=smoothstep(.02,.6,coat.a);
        float light=clamp(dot(color,vec3(.3,.59,.11))*1.3+.45,0.,1.25);
        color=mix(color,coat.rgb*light,cover);
        power*=1.-cover;halo*=1.-cover;
        float fire=clamp((coat.r-max(coat.g,coat.b)-.12)*3.,0.,1.);
        hot+=vec3(1.,.3,.03)*(fire*cover*.6);
    }
    for(int i=0;i<scarCount;++i){
        vec4 hit=scars[2*i], axis=scars[2*i+1];
        vec3 d=(localPoint-hit.xyz)/hit.w;
        float depth=dot(axis.xyz,d);
        // Reject the opposite plating even on very thin wings.
        if(dot(d,d)>2.56 || (!interior && (abs(depth)>.72 || dot(localNormal,axis.xyz)<-.2)))continue;
        vec3 up=abs(axis.y)<.9?vec3(0,1,0):vec3(1,0,0);
        vec3 u=normalize(cross(up,axis.xyz)),v=cross(axis.xyz,u);
        vec2 plane=vec2(dot(d,u),dot(d,v));
        vec2 tile=clamp(plane*.38+.5,.002,.998)*.5;
        vec4 burn=textureLod(damageMaps,tile+vec2(0,.5),0.);
        vec4 melt=textureLod(damageMaps,tile+.5,0.);
        float radius=length(plane);
        float edge=radius+.18*(.55-melt.a)+.25*(burn.r-.25);
        float breach=clamp((hit.w/hullRadius-.054)*11.,0.,.65);
        if(interior){
            if(breach>0. && edge<breach+.22)exposed=max(exposed,axis.w+.01);
            continue;
        }
        if((effects&1)!=0){
            float soot=(1.-smoothstep(.45,1.2,radius))*clamp(.33+burn.a,0.,.95);
            color=mix(color,burn.rgb*.44,soot);
            power*=1.-soot;halo*=1.-soot;
        }
        if((effects&2)!=0){
            if(breach>0. && edge<breach)discard;
            color=mix(color,melt.rgb*.65,.85*melt.a*(1.-smoothstep(.5,1.,radius)));
        }
        if((effects&4)!=0){
            float rim=1.-smoothstep(.025,.22,abs(edge-max(.18,breach)));
            float heat=axis.w*(rim+(.85+2.*melt.r)*(1.-smoothstep(.08,.78,radius)));
            hot+=vec3(1.,.22+.24*heat,.032)*heat;
        }
    }
    if(interior){
        if(exposed==0.)discard;
        vec2 tile=clamp(fract(uv.xy),.002,.998)*.5;
        color=textureLod(damageMaps,tile,0.).rgb*.52;
        if((effects&4)!=0)
            hot=textureLod(damageMaps,tile+vec2(.5,0.),0.).rgb*(.95+exposed*2.);
    }
    // Window and engine illumination is independent of the mission tint.
#ifdef BLENDER_HULL
    if(interior)color*=tint;
#else
    color*=tint;
#endif
    result=vec4(color+power+hot,1.);
    emission=vec4(hot,1.);
    selectedLight=vec4(halo+hot,-1.);
}
)";

    Mesh(const retro::gl::Context &ctx, const catalog::Model &source, Pack &pack, Pack &inner) {
        float lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30}, center[3];
        for (auto &part : source.parts)
            for (auto &p : part.triangles) {
                float xyz[] = {p.x, p.y, p.z};
                for (int j = 0; j < 3; ++j) {
                    lo[j] = std::min(lo[j], xyz[j]);
                    hi[j] = std::max(hi[j], xyz[j]);
                }
            }
        for (int j = 0; j < 3; ++j)
            center[j] = (lo[j] + hi[j]) * .5f;
        float r = 0;
        for (auto &part : source.parts)
            for (auto &p : part.triangles)
                r = std::max(r, std::hypot(p.x - center[0], p.y - center[1], p.z - center[2]));
        radius = r;
        origin = xyz(center);
        shadow.init(ctx);
        count = pack.indices.size();
        // The importer marks decal slots in the first material coefficient.
        const unsigned tile = pack.side / 4;
        while (pack.side == 4096 && decalCount < count) {
            unsigned slot = pack.vertices[pack.indices[count - decalCount - 1]].tex[2];
            if (pack.bgra[4 * (size_t(tile) * pack.side + tile + 3 * slot) + 3] != 255)
                break;
            ++decalCount;
        }
        count -= decalCount;
        innerCount = inner.indices.size();
        for (auto i : inner.indices)
            pack.indices.push_back(i + pack.vertices.size());
        pack.vertices.insert(pack.vertices.end(), inner.vertices.begin(), inner.vertices.end());
        for (auto &v : pack.vertices) {
            // Legacy is Y-up, +Z forward. Rotate into the BOLT frame
            // before picking, including the recessed shell and its normals.
            if (catalog::forwardNegativeY(source.group)) {
                for (auto axis : {v.pos, v.normal}) {
                    float up = axis[1];
                    axis[1] = -axis[2];
                    axis[2] = up;
                }
            } else if (source.group == 55) {
                // The BOLT Sabre faces +Y with +Z up.
                for (auto axis : {v.pos, v.normal}) {
                    axis[0] = -axis[0];
                    std::swap(axis[1], axis[2]);
                }
            }
            for (int j = 0; j < 3; ++j)
                v.pos[j] = center[j] + r * v.pos[j];
        }
        picking.parts.emplace_back();
        auto &triangles = picking.parts.front().triangles;
        triangles.reserve(count);
        for (unsigned i = 0; i < count; ++i) {
            auto &v = pack.vertices[pack.indices[i]];
            triangles.push_back(
                {v.pos[0], v.pos[1], v.pos[2], v.normal[0], v.normal[1], v.normal[2], 0, 0});
        }
        tileSize = pack.side / 4;
        // Blender hulls use the same packed metal and emission channels.
        if (blenderHull(source.group)) {
            std::string defines = "#define BLENDER_HULL\n";
            if (source.group == 31) defines += "#define ACHILLES\n";
            if (source.group == 39) defines += "#define GALOR\n";
            if (source.group == 40) defines += "#define HIDEKI\n";
            if (source.group == 44) defines += "#define JEMHADAR_WARSHIP\n";
            if (source.group == 45) defines += "#define JEMHADAR_FIGHTER\n";
            if (source.group == 49) defines += "#define JEMHADAR_STRIKE\n";
            if (source.group == 64) defines += "#define FREIGHTER\n";
            if (source.group == 48) defines += "#define STEAMRUNNER\n";
            shader = ctx.program(vertex, (defines + fragment).c_str());
        } else {
            shader = ctx.program(vertex, fragment);
        }
        GLint old;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old);
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(2, buffers);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
        glBufferData(GL_ARRAY_BUFFER, pack.vertices.size() * sizeof(Vertex), pack.vertices.data(),
                     GL_STATIC_DRAW);
        for (int i = 0; i < 3; ++i) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<void *>(i * 3 * sizeof(float)));
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, pack.indices.size() * 4, pack.indices.data(), GL_STATIC_DRAW);
        glBindVertexArray(old);
        auto upload = [](GLuint &texture, const Pack &pack) {
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, pack.side, pack.side, 0, GL_BGRA, GL_UNSIGNED_BYTE,
                         pack.bgra.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        };
        upload(texture, pack);
        upload(damageTexture, inner);
    }

  public:
    Mesh(const Mesh &) = delete;
    Mesh &operator=(const Mesh &) = delete;
    ~Mesh() {
        glDeleteTextures(1, &texture);
        glDeleteTextures(1, &damageTexture);
        glDeleteBuffers(2, buffers);
        glDeleteVertexArrays(1, &vao);
        glDeleteProgram(shader);
    }
    static std::unique_ptr<Mesh> load(const retro::gl::Context &ctx, const catalog::Model &source) {
        auto path = file(source.group);
        if (path.empty() || !std::ifstream(path))
            return {};
        try {
            Pack pack(path);
            Pack inner(std::string(getenv("DW_LEGACY_FLEET")) + "/interiors/" +
                       std::to_string(source.group) + ".rpl");
            return std::unique_ptr<Mesh>(new Mesh(ctx, source, pack, inner));
        } catch (const std::exception &e) {
            fprintf(stderr, "Legacy fallback: %s\n", e.what());
            return {};
        }
    }
    unsigned triangles() const {
        return count / 3;
    }
    unsigned tileSize = 0;
    const catalog::Model &surface() const {
        return picking;
    }
    // Both passes use the same model transform and depth buffer.
    unsigned draw(const HullPose &pose, int width, int height, bool write, const Scars &marks,
                  const Lighting &lighting, const Coat &coat = {}) const {
        GLint old, program;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glBindVertexArray(vao);
        auto &r = pose.rows;
        V3 rx = unit(xyz(r[0])), ry = unit(xyz(r[1])), rz = unit(xyz(r[3])) * (-1);
        auto view = [&](V3 v) { return V3{rx.dot(v), ry.dot(v), rz.dot(v)}; };
        auto local = [&](V3 v) { return rx * v.x + ry * v.y + rz * v.z; };
        V3 key = unit(lighting.sun);
        V3 sun = unit(local(key));
        V3 right = unit(sun.cross(std::abs(sun.y) < .95f ? V3{0, 1, 0} : V3{1, 0, 0}));
        V3 up = right.cross(sun);
        float matrix[16]{};
        int row = 0;
        for (V3 a : {right * (.98f / radius), up * (.98f / radius), sun * (-.49f / radius)}) {
            matrix[row] = a.x;
            matrix[4 + row] = a.y;
            matrix[8 + row] = a.z;
            matrix[12 + row] = (row == 2 ? .5f : 0.f) - a.dot(origin);
            ++row;
        }
        matrix[15] = 1;
        if (lighting.shadows)
            shadow.render([&](GLint location) {
                glUniformMatrix4fv(location, 1, GL_FALSE, matrix);
                glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
            });

        glUseProgram(shader);
        glActiveTexture(GL_TEXTURE2);
        GLint previousDepth;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousDepth);
        glBindTexture(GL_TEXTURE_2D, shadow.texture());
        glUniform1i(glGetUniformLocation(shader, "sunMap"), 2);
        glUniform1i(glGetUniformLocation(shader, "castShadow"), lighting.shadows);
        glUniformMatrix4fv(glGetUniformLocation(shader, "sunMatrix"), 1, GL_FALSE, matrix);
        glUniform3f(glGetUniformLocation(shader, "origin"), origin.x, origin.y, origin.z);
        float sx = length(xyz(r[0])), sy = length(xyz(r[1])), sz = length(xyz(r[3]));
        auto shift = [&](int i) { return xyz(r[i]).dot(origin) + r[i][3]; };
        V3 eye = {-shift(0) / (radius * sx), -shift(1) / (radius * sy), shift(3) / (radius * sz)};
        glUniform3f(glGetUniformLocation(shader, "eye"), eye.x, eye.y, eye.z);
        std::array<float, 32> positions{}, colors{};
        int lamps = 0;
        auto add = [&](V3 pos, float range, V3 color, float start) {
            if (lamps >= std::clamp(lighting.limit, 1, 8))
                return;
            int n = 4 * lamps++;
            for (float x : {pos.x, pos.y, pos.z, range})
                positions[n++] = x;
            n -= 4;
            for (float x : {color.x, color.y, color.z, start})
                colors[n++] = x;
        };
        // Leave headroom for the viewer's camera-facing fill and reflections.
        if (pose.viewer) {
            add(key, 0, {.70f, .72f, .74f}, 0);
            add(unit({.75f, -.22f, .64f}), 0, {.18f, .20f, .24f}, 0);
        } else {
            add(key, 0, {.91f, .90f, .87f}, 0);
            add(unit({.65f, .24f, -.72f}), 0, {.14f, .19f, .29f}, 0);
        }
        // The most recent impacts have priority over additive battle sprites.
        for (int i = int(marks.count) - 1; i >= 0; --i) {
            auto hit = &marks.rows[i * 8];
            if (hit[7] < .02f || !(marks.effects & damage::Heat))
                continue;
            add(view((xyz(hit) - origin) * (1 / radius) + xyz(hit + 4) * .15f), .62f,
                V3{1, .36f, .09f} * hit[7], .04f);
        }
        for (auto &flash : lighting.flashes) {
            if (lamps >= 8)
                break;
            float w = 1.f / flash.q;
            V3 pos = eye + V3{(flash.x - 400) * w / sx, (223 - flash.y) * w / sy, -w / sz} * (1 / radius);
            if (length(pos) < 3.f)
                add(pos, 2.2f, flash.rgb, .1f);
        }
        glUniform1i(glGetUniformLocation(shader, "lights.count"), lamps);
        glUniform4fv(glGetUniformLocation(shader, "lights.at[0]"), lamps, positions.data());
        glUniform4fv(glGetUniformLocation(shader, "lights.radiance[0]"), lamps, colors.data());
        glEnable(GL_DEPTH_TEST);
        glDepthMask(write);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform4fv(glGetUniformLocation(shader, "rows"), 4, pose.rows[0]);
        glUniform2fv(glGetUniformLocation(shader, "center"), 1, pose.center);
        glUniform2f(glGetUniformLocation(shader, "extent"), width, height);
        glUniform1i(glGetUniformLocation(shader, "viewer"), pose.viewer);
        glUniform3fv(glGetUniformLocation(shader, "tint"), 1, pose.tint);
        glUniform1f(glGetUniformLocation(shader, "hullRadius"), radius);
        glUniform1i(glGetUniformLocation(shader, "scarCount"), marks.count);
        glUniform1i(glGetUniformLocation(shader, "effects"), marks.effects);
        glUniform1i(glGetUniformLocation(shader, "damageMaps"), 1);
        GLint previous = 0;
        if (marks.count) {
            auto rows = marks.rows;
            for (unsigned i = 0; i < marks.count; ++i)
                rows[8 * i + 3] *= radius;
            glUniform4fv(glGetUniformLocation(shader, "scars"), 2 * marks.count, rows.data());
            glActiveTexture(GL_TEXTURE1);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
            glBindTexture(GL_TEXTURE_2D, damageTexture);
            glActiveTexture(GL_TEXTURE0);
        }
        // A 3D sampler needs its own unit even when nothing is bound.
        glUniform1i(glGetUniformLocation(shader, "coatMap"), 3);
        glUniform1i(glGetUniformLocation(shader, "coated"), coat.texture != 0);
        GLint previousCoat = 0;
        if (coat.texture) {
            glUniform3fv(glGetUniformLocation(shader, "coatLow"), 1, coat.low.data());
            glUniform3fv(glGetUniformLocation(shader, "coatScale"), 1, coat.scale.data());
            glActiveTexture(GL_TEXTURE3);
            glGetIntegerv(GL_TEXTURE_BINDING_3D, &previousCoat);
            glBindTexture(GL_TEXTURE_3D, coat.texture);
            glActiveTexture(GL_TEXTURE0);
        }
        auto pass = glGetUniformLocation(shader, "interior");
        bool open = marks.breach && (marks.effects & damage::Structure);
        if (open) {
            glUniform1i(pass, 1);
            glDrawElements(GL_TRIANGLES, innerCount, GL_UNSIGNED_INT,
                           reinterpret_cast<void *>(size_t(count + decalCount) * 4));
        }
        glUniform1i(pass, 0);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
        if (decalCount) {
            // Registry marks sit almost flush with the plating.
            glUniform1i(glGetUniformLocation(shader, "decal"), 1);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1.f, -2.f);
            glDrawElements(GL_TRIANGLES, decalCount, GL_UNSIGNED_INT, reinterpret_cast<void *>(size_t(count) * 4));
            glDisable(GL_POLYGON_OFFSET_FILL);
            glUniform1i(glGetUniformLocation(shader, "decal"), 0);
        }
        if (marks.count) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, previous);
            glActiveTexture(GL_TEXTURE0);
        }
        if (coat.texture) {
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_3D, previousCoat);
        }
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, previousDepth);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(old);
        glUseProgram(program);
        return open ? innerCount / 3 : 0;
    }
};
} // namespace legacy
