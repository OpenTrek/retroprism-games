static Object *tangents;
static U tangentOffset, tangentStride;
static Object *vs, *ps, *back;
static float uniforms[2][256][4];
static Object *api, *gpu, *target, *depth, *textures[16], *vertices, *indices, *decl;
static U width = 1280, height = 720, state[256], sampler[16][16], stages[8][34], fvf, stride, offset;
static U viewport[6] = {0, 0, 1280, 720, 0, 0x3f800000};
static U modes[][4] = {{800, 600, 60, 22}, {1024, 768, 60, 22}, {1280, 720, 60, 22}, {1920, 1080, 60, 22}};
static U WIN create9(U version) {
    LOG("Direct3DCreate9 SDK %u\n", version);
    api = object(D3D);
    return (U)api;
}
static void caps(U *p) {
    memset(p, 0, 304);
    p[0] = 1;
    p[3] = 0x20020000;
    p[5] = 0x80000001;
    p[6] = 1;
    p[7] = 0x001bbef0;
    for (int i = 8; i <= 21; i++)
        p[i] = 0xffffff;
    p[15] = 0x1ec45;
    p[22] = p[23] = 4096;
    p[24] = 256;
    p[25] = 8192;
    p[26] = 4096;
    p[27] = 16;
    p[28] = 0x4f000000;
    p[34] = 0xff;
    p[35] = 8;
    p[36] = 0x3ffffff;
    p[37] = p[38] = 8;
    p[39] = 0x1ff;
    p[40] = 8;
    p[41] = 6;
    p[42] = 4;
    p[44] = 0x43000000;
    p[45] = p[46] = 0xfffff;
    p[47] = 16;
    p[48] = 255;
    p[49] = 0xfffe0300;
    p[50] = 256;
    p[51] = 0xffff0300;
    p[52] = 0x41000000;
    p[53] = 0x51;
    p[58] = 1;
    p[59] = 0x3ff;
    p[60] = 1;
    p[61] = p[16];
    p[62] = 1;
    p[63] = p[64] = 32;
    p[65] = 4;
    p[66] = 31;
    p[67] = p[68] = 32;
    p[69] = 4;
    p[70] = 512;
    p[72] = p[73] = 65535;
    p[74] = p[75] = 512;
}
static Object *surface(U w, U h, U fmt) {
    Object *o = object(SURFACE);
    o->width = w;
    o->height = h;
    o->format = fmt;
    return o;
}
static void reset(U *pp) {
    if (pp[0] && pp[1]) {
        width = pp[0];
        height = pp[1];
    }
    viewport[2] = width;
    viewport[3] = height;
    target = surface(width, height, pp[2] ? pp[2] : 22);
    back = target;
    back->refs++;
    depth = surface(width, height, pp[10]);
    if (channel < 0)
        startRenderer(width, height);
    LOG("Direct3D9 device %ux%u format %u\n", width, height, target->format);
}
static Q adapter(U op, U *x) {
    U b = x[1], c = x[2], d = x[3];
    switch (op) {
    case 4:
        DONE(0, 1);
    case 5:
        memset(PTR(c), 0, 1100);
        strcpy(STR(c), "retroprism");
        strcpy(STR(c + 512), "RetroPrism OpenGL");
        strcpy(STR(c + 1024), "DISPLAY1");
        WORD(c + 1064) = 0x10de;
        WORD(c + 1068) = 0x1b81;
        OK(3);
    case 6:
        DONE(2, b == 22 ? COUNT(modes) : 0);
    case 7:
        if (c >= COUNT(modes))
            DONE(4, 0x8876086c);
        memcpy(PTR(d), modes[c], 16);
        OK(4);
    case 8:
        memcpy(PTR(b), modes[width == 1920 ? 3 : 2], 16);
        OK(2);
    case 9:
        OK(5);
    case 10:
        OK(6);
    case 11:
        if (x[5])
            WORD(x[5]) = 1;
        DONE(6, x[4] ? 0x8876086a : 0);
    case 12:
        OK(5);
    case 13:
        OK(4);
    case 14:
        caps(PTR(c));
        OK(3);
    case 15:
        DONE(1, 1);
    case 16:
        gpu = object(DEVICE);
        reset(PTR(x[4]));
        WORD(x[5]) = (U)gpu;
        OK(6);
    }
    return 0;
}
static Q ref(U dest, Object *o, U count) {
    if (o)
        o->refs++;
    WORD(dest) = (U)o;
    OK(count);
}
static U frames, draws;
#include "draw.h"
static Q device(U op, U *x) {
    U a = x[0], b = x[1], c = x[2];
    switch (op) {
    case 3:
    case 5:
    case 41:
    case 42:
        OK(0);
    case 4:
        DONE(0, 512 << 20);
    case 6:
        return ref(a, api, 1);
    case 7:
        caps(PTR(a));
        OK(1);
    case 8:
        memcpy(PTR(b), modes[width == 1920 ? 3 : 2], 16);
        OK(2);
    case 9:
        memcpy(PTR(a), (U[]){0, 1, 0x1001, 64}, 16);
        OK(1);
    case 10:
    case 11:
        OK(3);
    case 12:
    case 20:
    case 49:
    case 75:
    case 77:
        OK(1);
    case 16:
        reset(PTR(a));
        OK(1);
    case 17:
        if (trace && frames % 60 == 0)
            LOG("Present %u draws=%u\n", frames, draws);
        draws = 0;
        frames++;
        present();
        OK(4);
    case 18:
        return ref(x[3], back, 4);
    case 21:
        OK(3);
    case 23: {
        Object *o = object(TEXTURE);
        o->width = a;
        o->height = b;
        o->format = x[4];
        o->size = c ? c : 1;
        WORD(x[6]) = (U)o;
        OK(8);
    }
    case 24:
    case 25: {
        Object *o = object(op == 24 ? VOLUME : CUBE);
        o->width = a;
        o->height = op == 24 ? b : a;
        o->format = op == 24 ? x[5] : x[3];
        o->size = op == 24 ? c : 1;
        WORD(x[op == 24 ? 7 : 5]) = (U)o;
        DONE(op == 24 ? 9 : 7, 0);
    }
    case 26:
    case 27: {
        Object *o = object(op == 26 ? VERTEX : INDEX);
        o->size = a;
        o->data = calloc(1, a);
        o->format = c;
        WORD(x[4]) = (U)o;
        OK(6);
    }
    case 28:
    case 29:
        WORD(x[6]) = (U)surface(a, b, c);
        OK(8);
    case 34:
        OK(5);
    case 35:
        OK(3);
    case 36:
        WORD(x[4]) = (U)surface(a, b, c);
        OK(6);
    case 37:
        bindObject(&target, PTR(b));
        OK(2);
    case 38:
        return ref(b, target, 2);
    case 39:
        bindObject(&depth, PTR(a));
        OK(1);
    case 40:
        return ref(a, depth, 1);
    case 43:
        if (target == back)
            packet(CLEAR, c, x[3], x[4], 0, 0, NULL);
        OK(6);
    case 44:
    case 51:
    case 53:
    case 55:
        OK(2);
    case 47:
        memcpy(viewport, PTR(a), 24);
        packet(VIEW, viewport[0], viewport[1], viewport[2], viewport[3], 0, NULL);
        OK(1);
    case 48:
        memcpy(PTR(a), viewport, 24);
        OK(1);
    case 57:
        state[a & 255] = b;
        OK(2);
    case 58:
        WORD(b) = state[a & 255];
        OK(2);
    case 59:
        WORD(b) = (U)object(BLOCK);
        OK(2);
    case 60:
        OK(0);
    case 61:
        WORD(a) = (U)object(BLOCK);
        OK(1);
    case 93:
        return ref(a, vs, 1);
    case 108:
        return ref(a, ps, 1);
    case 64:
        return ref(b, textures[a & 15], 2);
    case 65:
        bindObject(&textures[a & 15], PTR(b));
        OK(2);
    case 66:
        WORD(c) = stages[a & 7][b % 34];
        OK(3);
    case 67:
        stages[a & 7][b % 34] = c;
        OK(3);
    case 68:
        WORD(c) = sampler[a & 15][b & 15];
        OK(3);
    case 69:
        sampler[a & 15][b & 15] = c;
        OK(3);
    case 70:
        WORD(a) = 1;
        OK(1);
    case 78:
        OK(0);
    case 81:
    case 82:
    case 83:
    case 84:
        draw(op, x);
        DONE(op == 81 ? 3 : op == 82 ? 6 : op == 83 ? 4 : 8, 0);
    case 86:
    case 91:
    case 106: {
        Object *o = object(op == 86 ? DECL : SHADER);
        U *src = PTR(a);
        U n = 0;
        if (op == 86) {
            do {
                n += 2;
            } while (n < 128 && (src[n - 2] & 65535) != 255);
        } else {
            n = 1;
            while (n < 65536) {
                U token = src[n++];
                if (token == 0xffff)
                    break;
                if ((token & 65535) == 0xfffe)
                    n += (token >> 16) & 32767;
                else if ((src[0] & 0xff00) >= 0x200)
                    n += (token >> 24) & 15;
            }
        }
        o->size = n * 4;
        o->data = malloc(o->size);
        memcpy(o->data, src, o->size);
        WORD(b) = (U)o;
        OK(2);
    }
    case 87:
        bindObject(&decl, PTR(a));
        OK(1);
    case 88:
        return ref(a, decl, 1);
    case 89:
        fvf = a;
        OK(1);
    case 90:
        WORD(a) = fvf;
        OK(1);
    case 92:
        bindObject(&vs, PTR(a));
        OK(1);
    case 107:
        bindObject(&ps, PTR(a));
        OK(1);
    case 94:
    case 109:
        if (a < 256 && c <= 256 - a)
            memcpy(uniforms[op == 109][a], PTR(b), c * 16);
        OK(3);
    case 95:
    case 110:
        if (a < 256 && c <= 256 - a)
            memcpy(PTR(b), uniforms[op == 110][a], c * 16);
        OK(3);
    case 96:
    case 98:
    case 111:
    case 113:
        OK(3);
    case 100:
        if (!a) {
            bindObject(&vertices, PTR(b));
            offset = c;
            stride = x[3];
        } else if (a == 1) {
            bindObject(&tangents, PTR(b));
            tangentOffset = c;
            tangentStride = x[3];
        }
        OK(4);
    case 104:
        bindObject(&indices, PTR(a));
        OK(1);
    case 118:
        DONE(2, 0x8876086a);
    }
    return 0;
}
