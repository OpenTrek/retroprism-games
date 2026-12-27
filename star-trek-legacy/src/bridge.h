#include "protocol.h"
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>

static int channel = -1, check;
static pid_t renderer;
#include "events.h"
static void startRenderer(U w, U h) {
    int fd[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fd))
        fatal("socketpair");
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fd[1], 0);
    posix_spawn_file_actions_addclosefrom_np(&actions, 3);
    char sx[20], sy[20];
    snprintf(sx, sizeof(sx), "%u", w);
    snprintf(sy, sizeof(sy), "%u", h);
    char *args[] = {"../build/graphics/legacy-renderer", sx, sy, check ? "1" : "0", NULL};
    int error = posix_spawn(&renderer, args[0], &actions, NULL, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    if (error) {
        errno = error;
        fatal("renderer");
    }
    close(fd[1]);
    channel = fd[0];
}
static void transfer(const void *src, U length) {
    while (length) {
        int sent = send(channel, src, length, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR)
            continue;
        if (sent <= 0)
            fatal("sending frame");
        length -= sent;
        src = (const char *)src + sent;
    }
}
static void packet(U op, U id, U a, U b, U c, U size, const void *data) {
    // A loading thread can release a texture while the render thread sends its frame.
    static pthread_mutex_t sendLock = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&sendLock);
    struct Command cmd = {op, id, a, b, c, size};
    transfer(&cmd, sizeof(cmd));
    if (size)
        transfer(data, size);
    pthread_mutex_unlock(&sendLock);
}
static void present(void) {
    packet(FLIP, 0, 0, 0, 0, 0, NULL);
    struct Events in;
    if (recv(channel, &in, sizeof(in), MSG_WAITALL) != sizeof(in))
        fatal("renderer exited");
    updateEvents(&in);
    if (in.quit) {
        close(channel);
        int status;
        if (waitpid(renderer, &status, 0) < 0 || status)
            _exit(2);
        LOG("Clean renderer shutdown\n");
        _exit(0);
    }
}
