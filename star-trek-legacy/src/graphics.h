// i386 stdcall COM methods. dispatch returns HRESULT in eax and argument words in edx.
enum Kind {
    INPUT,
    KEYBOARD,
    MOUSE,
    D3D,
    DEVICE,
    SURFACE,
    TEXTURE,
    VERTEX,
    INDEX,
    DECL,
    SHADER,
    BLOCK,
    CUBE,
    VOLUME,
    SLICE,
    LISTENER,
    POSITIONAL
};
typedef struct Object {
    void *const *vt;
    enum Kind kind;
    U refs, width, height, format, size, uploaded;
    void *data;
    struct Object *surface, *face[6];
} Object;
static Object *object(enum Kind kind) {
    Object *o = calloc(1, sizeof(*o));
    o->vt = methods;
    o->kind = kind;
    o->refs = 1;
    return o;
}
#define DONE(n, result) return ((Q)((n) + 1) << 32) | (U)(result)
#define OK(n) DONE(n, 0)
static Q input(Object *self, U op, U *args) {
    U a = args[0], b = args[1], c = args[2];
    if (self->kind == INPUT) {
        switch (op) {
        case 3: {
            U guid = WORD(a);
            if (trace)
                LOG("Input device %08x\n", guid);
            if (guid != 0x6f1d2b61 && guid != 0x6f1d2b60)
                DONE(3, 0x80070002);
            WORD(b) = (U)object(guid == 0x6f1d2b61 ? KEYBOARD : MOUSE);
            OK(3);
        }
        case 4:
            OK(4);
        case 5:
            OK(1);
        }
    } else {
        switch (op) {
        case 3:
            WORD(a + 4) = 1;
            WORD(a + 8) = self->kind == MOUSE ? 0x12 : 0x13;
            OK(1);
        case 4:
            OK(3);
        case 6:
            OK(2);
        case 7:
        case 8:
        case 25:
            OK(0);
        case 9:
            memset(PTR(b), 0, a);
            if (self->kind == MOUSE && a >= 16) {
                pthread_mutex_lock(&eventLock);
                WORD(b) = events.dx;
                WORD(b + 4) = events.dy;
                WORD(b + 8) = events.wheel;
                STR(b)[12] = (events.buttons & 1) ? 128 : 0;
                STR(b)[13] = (events.buttons & 4) ? 128 : 0;
                STR(b)[14] = (events.buttons & 2) ? 128 : 0;
                events.dx = events.dy = events.wheel = 0;
                pthread_mutex_unlock(&eventLock);
            } else if (self->kind == KEYBOARD && a >= 256) {
                pthread_mutex_lock(&eventLock);
                for (U i = 0; i < 256; i++)
                    if (events.keys[i] && scanCodes[i])
                        STR(b)[scanCodes[i]] = 128;
                pthread_mutex_unlock(&eventLock);
            }
            OK(2);
        case 10:
            WORD(c) = 0;
            OK(4);
        case 11:
        case 12:
            OK(1);
        case 13:
            OK(2);
        }
    }
    return 0;
}
static void bindObject(Object **slot, Object *o);
#include "device.h"
#include "resources.h"
static Q spatial(Object *o, U op, U *args);
Q dispatch(U *stack) {
    U op = stack[0], *args = stack + 3;
    Object *self = PTR(stack[2]);
    if (trace > 1)
        LOG("COM %d:%u @%x\n", self->kind, op, stack[1]);
    if (op == 0) {
        WORD(args[1]) = (U)self;
        self->refs++;
        OK(2);
    }
    if (op == 1)
        DONE(0, ++self->refs);
    if (op == 2) {
        U n = self->refs - 1;
        release(self);
        DONE(0, n);
    }
    Q result = 0;
    if (self->kind >= LISTENER)
        result = spatial(self, op, args);
    else if (self->kind <= MOUSE)
        result = input(self, op, args);
    else if (self->kind == D3D)
        result = adapter(op, args);
    else if (self->kind == DEVICE)
        result = device(op, args);
    else
        result = resource(self, op, args);
    if (result)
        return result;
    LOG("Unsupported COM kind=%d method=%u caller=%08x\n", self->kind, op, stack[1]);
    _exit(3);
}
