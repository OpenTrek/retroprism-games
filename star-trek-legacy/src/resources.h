static int compressed(U fmt) {
    return (fmt & 0xffffff) == 0x545844;
}
static U rowBytes(U w, U fmt) {
    if (compressed(fmt))
        return ((w + 3) / 4) * (fmt == 0x31545844 ? 8 : 16);
    if (fmt == 28 || fmt == 50 || fmt == 41)
        return w;
    if (fmt == 20)
        return w * 3;
    if ((fmt >= 23 && fmt <= 26) || fmt == 51 || fmt == 60 || fmt == 111)
        return w * 2;
    if (fmt == 36 || fmt == 113)
        return w * 8;
    if (fmt == 116)
        return w * 16;
    return w * 4;
}
static Object *level(Object *tex, U n) {
    if (!tex->surface)
        tex->surface = surface(tex->width, tex->height, tex->format);
    Object *s = tex->surface;
    for (U i = 0; i < n && i < 16; i++) {
        if (!s->surface)
            s->surface =
                surface(s->width > 1 ? s->width / 2 : 1, s->height > 1 ? s->height / 2 : 1, s->format);
        s = s->surface;
    }
    return s;
}
static void releaseSpatial(Object *o);
static void release(Object *o) {
    if (o && !--o->refs) {
        if (o->kind == POSITIONAL)
            releaseSpatial(o);
        if (o->uploaded)
            packet(DROP, (U)o, 0, 0, 0, 0, NULL);
        release(o->surface);
        for (U i = 0; i < 6; i++)
            release(o->face[i]);
        free(o->data);
        free(o);
    }
}
static void bindObject(Object **slot, Object *o) {
    if (o)
        o->refs++;
    release(*slot);
    *slot = o;
}
static void describe(Object *s, U dst) {
    U desc[] = {s->format, 1, 0, 0, 0, 0, s->width, s->height};
    memcpy(PTR(dst), desc, sizeof(desc));
}
static void lockSurface(Object *s, U dst, U rect) {
    U pitch = rowBytes(s->width, s->format);
    if (!s->data) {
        s->size = pitch * (compressed(s->format) ? (s->height + 3) / 4 : s->height);
        s->data = calloc(1, s->size);
        if (!s->data)
            fatal("surface");
    }
    WORD(dst) = pitch;
    WORD(dst + 4) = (U)s->data;
    if (rect)
        WORD(dst + 4) += WORD(rect + 4) * pitch + rowBytes(WORD(rect), s->format);
}
static Q resource(Object *o, U op, U *x) {
    U a = x[0], b = x[1], c = x[2];
    if (op == 3)
        return ref(a, gpu, 1);
    if (o->kind == BLOCK && (op == 4 || op == 5))
        OK(0);
    if (o->kind == DECL || o->kind == SHADER) {
        if (op != 4)
            return 0;
        if (a)
            memcpy(PTR(a), o->data, o->size);
        WORD(b) = o->size / (o->kind == DECL ? 8 : 1);
        OK(2);
    }
    if (o->kind == CUBE) {
        if (op == 10)
            DONE(0, 5);
        if (op == 13)
            DONE(0, 1);
        if (op == 17) {
            describe(level(o, a), b);
            OK(2);
        }
        if (op == 18 || op == 19) {
            Object **face = &o->face[a % 6];
            if (!*face)
                *face = surface(o->width, o->height, o->format);
            Object *s = level(*face, b);
            if (op == 18)
                return ref(c, s, 3);
            lockSurface(s, c, x[3]);
            OK(5);
        }
        if (op == 20 || op == 21)
            OK(2);
    }
    if (o->kind == VOLUME || o->kind == SLICE) {
        if (op == 10 && o->kind == VOLUME)
            DONE(0, 4);
        if (op == 13)
            DONE(0, 1);
        if (op == 17 || op == 8) {
            memcpy(PTR(op == 17 ? b : a), (U[]){o->format, 2, 0, 0, o->width, o->height, o->size}, 28);
            DONE(op == 17 ? 2 : 1, 0);
        }
        if (op == 18) {
            if (!o->surface) {
                o->surface = surface(o->width, o->height, o->format);
                o->surface->kind = SLICE;
                o->surface->size = o->size;
            }
            return ref(b, o->surface, 2);
        }
        if (op == 19 || op == 9) {
            U dst = op == 19 ? b : a, pitch = rowBytes(o->width, o->format);
            if (!o->data)
                o->data = calloc(o->size, pitch * o->height);
            WORD(dst) = pitch;
            WORD(dst + 4) = pitch * o->height;
            WORD(dst + 8) = (U)o->data;
            DONE(op == 19 ? 4 : 3, 0);
        }
        if (op == 20 || op == 21)
            OK(1);
        if (op == 10)
            OK(0);
    }
    if (op == 7)
        OK(1);
    if (op == 8 || op == 9)
        OK(0);
    if (op == 10)
        DONE(0, o->kind == SURFACE ? 1 : o->kind == TEXTURE ? 3 : o->kind == INDEX ? 7 : 6);
    if (o->kind == VERTEX || o->kind == INDEX) {
        if (op == 11) {
            if (a > o->size || b > o->size - a)
                DONE(4, 0x8876086c);
            WORD(c) = (U)o->data + a;
            OK(4);
        }
        if (op == 12)
            OK(0);
        if (op == 13) {
            memcpy(PTR(a), (U[]){o->format, o->kind == INDEX ? 7 : 6, 0, 0, o->size}, 20);
            OK(1);
        }
    } else if (o->kind == SURFACE) {
        if (op == 12) {
            describe(o, a);
            OK(1);
        }
        if (op == 13) {
            lockSurface(o, a, b);
            OK(3);
        }
        if (op == 14)
            OK(0);
    } else if (o->kind == TEXTURE) {
        switch (op) {
        case 11:
        case 14:
        case 21:
            OK(1);
        case 12:
        case 15:
        case 16:
            OK(0);
        case 13:
            DONE(0, o->size);
        case 17:
            describe(level(o, a), b);
            OK(2);
        case 18:
            return ref(b, level(o, a), 2);
        case 19:
            o->uploaded = 0;
            lockSurface(level(o, a), b, c);
            OK(4);
        case 20:
            OK(1);
        }
    }
    return 0;
}
