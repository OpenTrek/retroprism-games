// Keep SDL sampling in the 64-bit process and queue Win32 transitions by filter.
static pthread_mutex_t eventLock = PTHREAD_MUTEX_INITIALIZER;
struct Message {
    U hwnd, msg, param, detail, time, x, y;
};
struct RoutedMessage {
    struct Message msg;
    U tid;
};
static struct RoutedMessage queue[256];
static U pending;
static struct Events events;
static void pushMessage(U tid, U msg, U param, U detail, struct Events *in) {
    if (pending < COUNT(queue))
        queue[pending++] = (struct RoutedMessage){
            {tid ? 0 : 0x1001, msg, param, detail, usec() / 1000, in->x, in->y}, tid};
}
// PC set 1 codes. DirectInput marks extended keys with the high bit.
static const unsigned char scanCodes[256] = {
    [8] = 14,   [9] = 15,   [13] = 28,  [16] = 42,  [17] = 29,  [18] = 56,  [19] = 197, [20] = 58,
    [27] = 1,   [32] = 57,  [33] = 201, [34] = 209, [35] = 207, [36] = 199, [37] = 203, [38] = 200,
    [39] = 205, [40] = 208, [46] = 211, ['0'] = 11, 2,          3,          4,          5,
    6,          7,          8,          9,          10,         ['A'] = 30, 48,         46,
    32,         18,         33,         34,         35,         23,         36,         37,
    38,         50,         49,         24,         25,         16,         19,         31,
    20,         22,         47,         17,         45,         21,         44,         [107] = 78,
    [109] = 74, [112] = 59, 60,         61,         62,         63,         64,         65,
    66,         67,         68,         87,         88,         [187] = 13, [189] = 12, [220] = 43};
static void updateEvents(struct Events *in) {
    pthread_mutex_lock(&eventLock);
    U xy = ((U)in->y << 16) | (in->x & 65535), buttons = (in->buttons & 1) | ((in->buttons & 4) >> 1);
    if (in->x != events.x || in->y != events.y)
        pushMessage(0, 0x200, buttons, xy, in);
    if ((in->buttons ^ events.buttons) & 1)
        pushMessage(0, in->buttons & 1 ? 0x201 : 0x202, buttons, xy, in);
    if ((in->buttons ^ events.buttons) & 4)
        pushMessage(0, in->buttons & 4 ? 0x204 : 0x205, buttons, xy, in);
    if ((in->buttons ^ events.buttons) & 2)
        pushMessage(0, in->buttons & 2 ? 0x207 : 0x208, buttons, xy, in);
    if (in->wheel)
        pushMessage(0, 0x20a, buttons | ((U)in->wheel << 16), xy, in);
    for (U k = 0; k < 256; k++)
        if (in->keys[k] != events.keys[k]) {
            U scan = scanCodes[k];
            if (!scan)
                continue;
            pushMessage(0, in->keys[k] ? 0x100 : 0x101, k,
                        1 | ((scan & 127) << 16) | ((scan & 128) << 17) | (in->keys[k] ? 0 : 0xc0000000),
                        in);
        }
    events = *in;
    pthread_mutex_unlock(&eventLock);
}
static U peekMessage(U address, U lo, U hi, U flags) {
    pthread_mutex_lock(&eventLock);
    for (U i = 0; i < pending; i++) {
        if (queue[i].tid != (current ? current->tid : 0))
            continue;
        struct Message msg = queue[i].msg;
        if ((lo || hi) && (msg.msg < lo || msg.msg > hi))
            continue;
        if (trace && msg.msg != 0x200)
            LOG("Input %x %x (%u,%u) filter %x\n", msg.msg, msg.param, msg.x, msg.y, lo);
        memcpy(PTR(address), &msg, sizeof(msg));
        if (flags & 1)
            memmove(queue + i, queue + i + 1, (--pending - i) * sizeof(queue[0]));
        pthread_mutex_unlock(&eventLock);
        return 1;
    }
    pthread_mutex_unlock(&eventLock);
    return 0;
}
