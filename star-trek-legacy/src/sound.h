// Use the same PCM mixer and SDL output process as Dominion Wars.
#include <math.h>
static int silent;
typedef unsigned char B;
static int clampi(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
#define RP_AUDIO_OUTPUT "../build/audio-output"
#define RP_VOLUME "STL_VOLUME"
#define RP_PCM_ONLY
#define BLOCK AUDIO_BLOCK
#define V(x) WORD(x)
#define P(x) PTR(x)
#define A(x) ((U *)(x))
#include "../../dominion-wars/src/audio.h"
#undef A
#undef P
#undef V
#undef BLOCK
#include "spatial.h"
// Read-only MMIO. The guest may walk the entire mapped buffer using pchNext.
struct Wave {
    B *data;
    U size, pos, owned;
};
static struct Wave waves[128];
static U waveOpen(const char *name, U *info) {
    struct Wave w = {0};
    if (trace)
        LOG("MMIO %s\n", name ? name : "memory");
    if (!name && info && info[6]) {
        w.data = PTR(info[6]);
        w.size = info[5];
    } else {
        int fd = openLocal(local(name));
        if (fd < 0)
            return 0;
        struct stat s;
        if (fstat(fd, &s) || s.st_size <= 0 || s.st_size > 128 * 1024 * 1024) {
            close(fd);
            return 0;
        }
        w.size = s.st_size;
        w.data = mmap(NULL, w.size, PROT_READ, MAP_PRIVATE, fd, 0);
        close(fd);
        if (w.data == MAP_FAILED)
            return 0;
        w.owned = 1;
    }
    for (U i = 0; i < COUNT(waves); i++)
        if (!waves[i].data) {
            waves[i] = w;
            return (U)(waves + i);
        }
    if (w.owned)
        munmap(w.data, w.size);
    return 0;
}
static U descend(struct Wave *w, U *chunk, U *parent, U flags) {
    U end = w->size;
    if (parent && parent[3] <= end && parent[1] <= end - parent[3])
        end = parent[3] + parent[1];
    while (w->pos <= end && end - w->pos >= 8) {
        B *p = w->data + w->pos;
        U id = WORD(p), size = WORD(p + 4);
        w->pos += 8;
        if (size > end - w->pos)
            break;
        int list = id == 0x46464952 || id == 0x5453494c;
        if (list && size < 4)
            break;
        U type = list ? WORD(p + 8) : 0;
        if (!flags || ((flags & 16) && id == chunk[0]) || ((flags & 96) && list && type == chunk[2])) {
            memcpy(chunk, (U[]){id, size, type, w->pos, 0}, 20);
            if (list)
                w->pos += 4;
            return 0;
        }
        w->pos += size + (size & 1);
    }
    return 265;
}
