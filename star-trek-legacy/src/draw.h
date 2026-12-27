static U shaderId(Object *o) {
    if (!o->uploaded) {
        packet(CODE, (U)o, 0, 0, 0, o->size, o->data);
        o->uploaded = 1;
    }
    return (U)o;
}
static U textureId(Object *t) {
    if (!t)
        return 0;
    if (t->uploaded)
        return (U)t;
    if (t->kind == CUBE) {
        for (U i = 0; i < 6; i++) {
            Object *s = t->face[i] ? t->face[i]->surface : NULL;
            if (!s || !s->data)
                return 0;
        }
        for (U i = 0; i < 6; i++) {
            Object *s = t->face[i]->surface;
            packet(FACE + i, (U)t, s->width, s->height, s->format, s->size, s->data);
        }
    } else {
        Object *s = t->surface;
        if (!s || !s->data || t->kind != TEXTURE)
            return 0;
        packet(TEX, (U)t, s->width, s->height, s->format, s->size, s->data);
    }
    t->uploaded = 1;
    return (U)t;
}
static void draw(U op, U *x) {
    if (target != back)
        return;
    U prim = x[0], step = op == 83 ? x[3] : op == 84 ? x[7] : stride;
    U primitives = op == 81 ? x[2] : op == 82 ? x[5] : op == 83 ? x[1] : x[3];
    if (prim < 1 || prim > 6 || !primitives || primitives > 262144)
        return;
    U count = primitives * (U[]){0, 1, 2, 1, 3, 1, 1}[prim] + (U[]){0, 0, 0, 1, 0, 2, 2}[prim];
    int ui = step == sizeof(struct Vertex);
    if (!ui && ((step != 24 && step != 32) || !vs || !ps))
        return;
    U id = textureId(textures[0]);
    if (textures[0] && !id)
        return;
    int extra = step == 32 && tangents && tangentStride == 24 && decl && decl->size >= 48;
    U pitch = step + (extra ? 24 : 0);
    static struct {
        struct Material material;
        unsigned char data[16 * 1024 * 1024];
    } batch;
    if (count > sizeof(batch.data) / pitch)
        return;
    const char *v = op == 83   ? STR(x[2])
                    : op == 84 ? STR(x[6])
                    : vertices ? STR(vertices->data) + offset
                               : NULL;
    if (!v)
        return;
    void *idx = op == 82 && indices ? indices->data : op == 84 ? PTR(x[4]) : NULL;
    if (op == 82 && !idx)
        return;
    U size = (op == 82 ? indices->format : op == 84 ? x[5] : 0) == 101 ? 2 : 4;
    U start = op == 82 ? x[4] : 0;
    if (op == 82 && (start > indices->size / size || count > indices->size / size - start))
        return;
    for (U i = 0; i < count; i++) {
        U k = idx ? (size == 2 ? ((W *)idx)[start + i] : ((U *)idx)[start + i]) : i;
        if (op <= 82) {
            k += x[1];
            if (offset >= vertices->size || k >= (vertices->size - offset) / step)
                return;
        }
        unsigned char *dst = batch.data + i * pitch;
        memcpy(dst, v + k * step, step);
        if (extra) {
            if (tangentOffset >= tangents->size || k >= (tangents->size - tangentOffset) / 24)
                return;
            memcpy(dst + step, STR(tangents->data) + tangentOffset + 24 * k, 24);
        }
        if (step == 24) {
            unsigned char tmp = dst[12];
            dst[12] = dst[14];
            dst[14] = tmp;
        }
    }
    U src = state[27] ? state[19] : 2, dst = state[27] ? state[20] : 1;
    if (ui)
        packet(DRAW, id, prim, src, dst, count * step, batch.data);
    else {
        struct Material *m = &batch.material;
        m->vs = shaderId(vs);
        m->ps = shaderId(ps);
        m->stride = pitch;
        m->ztest = state[7] ? (state[23] ? state[23] : 4) : 0;
        m->zwrite = state[14];
        m->cull = state[22];
        for (U i = 0; i < 8; i++) {
            m->texture[i] = textureId(textures[i]);
            m->address[i] = sampler[i][1] | sampler[i][2] << 8;
        }
        memcpy(m->registers, uniforms, sizeof(uniforms));
        packet(MESH, 0, prim, src, dst, sizeof(*m) + count * pitch, &batch);
    }
    draws++;
}
