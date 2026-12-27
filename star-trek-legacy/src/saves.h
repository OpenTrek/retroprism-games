// Only STLSave files may persist. No subdirectories or links into the game tree.
#include <dirent.h>
static int saveDir = -1;

static void initSaves(void) {
    if (mkdir("../saves", 0700) && errno != EEXIST)
        fatal("saves");
    saveDir = open("../saves", O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_RDONLY);
    if (saveDir < 0)
        fatal("saves");
}
static int saveName(const char *leaf) {
    if (!leaf || !*leaf || *leaf == '.' || strchr(leaf, '/') || strchr(leaf, '\\') || strlen(leaf) > 240)
        return 0;
    const char *ext = strrchr(leaf, '.');
    return ext && (!strcmp(ext, ".sav") || !strcmp(ext, ".set"));
}
static int isSave(const char *path) {
    return saveDir >= 0 && path && !strncmp(path, "stlsave/", 8) && saveName(path + 8);
}
static int saveInfo(const char *leaf, struct stat *st) {
    return saveName(leaf) && !fstatat(saveDir, leaf, st, AT_SYMLINK_NOFOLLOW) && S_ISREG(st->st_mode) &&
           st->st_nlink == 1;
}
static FILE *openSave(const char *leaf, U mode, U creation) {
    int writing = !!(mode & 0x40000000);
    int flags = O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK | (writing ? O_RDWR : O_RDONLY);
    if (writing && creation <= 4 && creation != 3)
        flags |= O_CREAT;
    if (creation == 1)
        flags |= O_EXCL;
    int fd = openat(saveDir, leaf, flags, 0600);
    if (fd < 0)
        return NULL;
    struct stat st;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_nlink == 1 &&
        (!writing || (creation != 2 && creation != 5) || !ftruncate(fd, 0))) {
        FILE *out = fdopen(fd, writing ? "r+b" : "rb");
        if (out)
            return out;
    }
    close(fd);
    return NULL;
}
