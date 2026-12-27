// DirectSound3D vectors and parameters use 32-bit floats in world coordinates.
struct Vector {
    float x, y, z;
};
struct Listener {
    U size;
    struct Vector position, velocity, front, up;
    float distance, rolloff, doppler;
};
struct Source {
    U size;
    struct Vector position, velocity;
    U inner, outer;
    struct Vector direction;
    int outside;
    float minimum, maximum;
    U mode;
};
static struct Listener listener = {.size = sizeof(listener),
                                   .front = {0, 0, 1},
                                   .up = {0, 1, 0},
                                   .distance = 1,
                                   .rolloff = 1,
                                   .doppler = 1};
struct Emitter {
    Voice *voice;
    struct Source source;
    struct Emitter *next;
};
static struct Emitter *emitters;
static void updateSource(struct Emitter *e) {
    Voice *v = e->voice;
    levels(v);
    struct Source *s = &e->source;
    if (s->mode == 2)
        return;
    struct Vector r = s->position, f = listener.front, u = listener.up;
    if (s->mode == 0) {
        r.x -= listener.position.x;
        r.y -= listener.position.y;
        r.z -= listener.position.z;
    }
    float d = sqrtf(r.x * r.x + r.y * r.y + r.z * r.z);
    if (!(d > 0))
        return;
    float along = s->mode ? r.x
                          : r.x * (u.y * f.z - u.z * f.y) + r.y * (u.z * f.x - u.x * f.z) +
                                r.z * (u.x * f.y - u.y * f.x);
    float pan = fmaxf(-1, fminf(1, along / d));
    float distance = fminf(d, s->maximum);
    float scale = distance > s->minimum && s->minimum > 0
                      ? 1.f / (1 + listener.rolloff * (distance / s->minimum - 1))
                      : 1;
    if (d >= s->maximum && (v->flags & 0x20000))
        scale = 0;
    v->left *= scale * sqrtf(1 - fmaxf(0, pan));
    v->right *= scale * sqrtf(1 + fminf(0, pan));
}
static void releaseSpatial(Object *o) {
    struct Emitter *e = o->data;
    pthread_mutex_lock(&gate);
    struct Emitter **p = &emitters;
    while (*p && *p != e)
        p = &(*p)->next;
    if (*p)
        *p = e->next;
    U args[4] = {0, (U)e->voice, 0, 0};
    handleSound(1002, args);
    pthread_mutex_unlock(&gate);
}
U legacySound(U method, U *r) {
    if (method == 1000) {
        U guid = WORD(r[2]);
        if (guid == 0x279afa84 || guid == 0x279afa86) {
            Object *o = object(guid == 0x279afa84 ? LISTENER : POSITIONAL);
            if (o->kind == POSITIONAL) {
                struct Emitter *e = o->data = calloc(1, sizeof(*e));
                e->voice = PTR(r[1]);
                e->source = (struct Source){.size = sizeof(struct Source),
                                            .inner = 360,
                                            .outer = 360,
                                            .minimum = 1,
                                            .maximum = 1e9f};
                pthread_mutex_lock(&gate);
                e->voice->refs++;
                e->next = emitters;
                emitters = e;
                pthread_mutex_unlock(&gate);
            }
            WORD(r[3]) = (U)o;
            return 0;
        }
    }
    if (method == 1015 || method == 1016) {
        pthread_mutex_lock(&gate);
        U result = handleSound(method, r);
        for (struct Emitter *e = emitters; e; e = e->next)
            if ((U)e->voice == r[1])
                updateSource(e);
        pthread_mutex_unlock(&gate);
        return result;
    }
    return sound(method, r);
}
static Q spatial(Object *o, U op, U *x) {
    static const U la[] = {0, 0, 0, 1, 1, 1, 2, 1, 1, 1, 2, 2, 2, 7, 4, 2, 4, 0};
    static const U sa[] = {0, 0, 0, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 3, 4, 2, 2, 2, 2, 4, 4};
    int isListener = o->kind == LISTENER;
    if (op >= (isListener ? COUNT(la) : COUNT(sa)))
        return 0;
    U n = isListener ? la[op] : sa[op];
    pthread_mutex_lock(&gate);
    if (isListener) {
        switch (op) {
        case 3:
            memcpy(PTR(*x), &listener, sizeof(listener));
            break;
        case 4:
        case 5:
        case 8:
            memcpy(PTR(*x),
                   op == 4   ? &listener.distance
                   : op == 5 ? &listener.doppler
                             : &listener.rolloff,
                   4);
            break;
        case 6:
            memcpy(PTR(*x), &listener.front, 12);
            memcpy(PTR(x[1]), &listener.up, 12);
            break;
        case 7:
        case 9:
            memcpy(PTR(*x), op == 7 ? &listener.position : &listener.velocity, 12);
            break;
        case 10:
            memcpy(&listener, PTR(*x), sizeof(listener));
            break;
        case 11:
        case 12:
        case 15:
            memcpy(op == 11 ? &listener.distance : op == 12 ? &listener.doppler : &listener.rolloff, x, 4);
            break;
        case 13:
            memcpy(&listener.front, x, 12);
            memcpy(&listener.up, x + 3, 12);
            break;
        case 14:
        case 16:
            memcpy(op == 14 ? &listener.position : &listener.velocity, x, 12);
            break;
        }
        if (op == 17 || (op >= 10 && !x[n - 1]))
            for (struct Emitter *e = emitters; e; e = e->next)
                updateSource(e);
    } else {
        struct Emitter *e = o->data;
        struct Source *s = &e->source;
        void *fields[] = {s,           &s->inner, &s->direction, &s->outside, &s->maximum,
                          &s->minimum, &s->mode,  &s->position,  &s->velocity};
        U sizes[] = {sizeof(*s), 8, 12, 4, 4, 4, 4, 12, 12};
        U i = op >= 12 ? op - 12 : op - 3;
        if (op == 4) {
            WORD(x[0]) = s->inner;
            WORD(x[1]) = s->outer;
        } else if (op < 12)
            memcpy(PTR(*x), fields[i], sizes[i]);
        else {
            memcpy(fields[i], op == 12 ? PTR(*x) : x, sizes[i]);
            if (!x[n - 1])
                updateSource(e);
        }
    }
    pthread_mutex_unlock(&gate);
    OK(n);
}
