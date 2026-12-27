#include <fnmatch.h>
#include "saves.h"
#include <linux/openat2.h>

static const char *local(const char *name) {
    static __thread char path[1024];
    if (!name)
        return NULL;
    if (name[0] && name[1] == ':')
        name += 2;
    while (*name == '/' || *name == '\\')
        name++;
    if (strlen(name) >= sizeof(path) || strstr(name, "..") || strchr(name, ':'))
        return NULL;
    char *s = path;
    while (*name) {
        *s++ = *name == '\\' ? '/' : tolower((unsigned char)*name);
        name++;
    }
    *s = 0;
    char *start = path;
    while (start[0] == 46 && start[1] == 47)
        start += 2;
    return *start ? start : ".";
}
static int openLocal(const char *path) {
    if (!path)
        return -1;
    struct open_how how = {.flags = O_RDONLY | O_CLOEXEC, .resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS};
    return syscall(SYS_openat2, AT_FDCWD, path, &how, sizeof(how));
}
static FILE *files[1024];
static U openFile(const char *name, U mode, U creation) {
    const char *path = local(name);
    if (trace)
        LOG("Open %s %x %u\n", name, mode, creation);
    int save = isSave(path);
    int fd = save ? -1 : openLocal(path);
    FILE *file = save ? openSave(path + 8, mode, creation) : fd < 0 ? NULL : fdopen(fd, "rb");
    if (!file && fd >= 0)
        close(fd);
    // Writes during startup (logs, settings) live only for this process.
    if (!save && mode & 0x40000000 && (creation == 2 || creation == 4)) {
        if (file)
            fclose(file);
        file = tmpfile();
    }
    if (!file) {
        lastError = 2;
        return ~0u;
    }
    if (path && !strcmp(path, "config.cfg")) {
        FILE *cfg = tmpfile();
        if (!cfg)
            fatal("config");
        char line[4096];
        while (fgets(line, sizeof(line), file)) {
            if (!strncmp(line, "cfg_NOINTRO =", 13))
                fputs("cfg_NOINTRO = 1\r\n", cfg);
            else
                fputs(line, cfg);
        }
        fclose(file);
        rewind(cfg);
        file = cfg;
    }
    for (U i = 16; i < COUNT(files); i++)
        if (!files[i]) {
            files[i] = file;
            lastError = 0;
            return i;
        }
    fclose(file);
    lastError = 4;
    return ~0u;
}

struct Entry {
    char *name;
    int size;
};
static struct Entry *entries;
static U entryCount;
static void catalog(void) {
    FILE *file = fopen("../build/catalog", "r");
    if (!file)
        fatal("catalog");
    char name[1024];
    int size;
    while (fscanf(file, "%d %1023[^\n]", &size, name) == 2) {
        if (!(entryCount % 1024))
            entries = realloc(entries, (entryCount + 1024) * sizeof(*entries));
        entries[entryCount++] = (struct Entry){strdup(name), size};
    }
    fclose(file);
}
struct Search {
    char pattern[1024];
    DIR *directory;
    U next;
};
static struct Search searches[64];
static int nextFile(struct Search *s, U out) {
    if (s->directory) {
        struct dirent *item;
        while ((item = readdir(s->directory))) {
            struct stat st;
            if (fnmatch(s->pattern + 8, item->d_name, FNM_PATHNAME) || !saveInfo(item->d_name, &st))
                continue;
            memset(PTR(out), 0, 320);
            WORD(out) = 32;
            WORD(out + 32) = st.st_size;
            strcpy(STR(out + 44), item->d_name);
            return 1;
        }
        lastError = 18;
        return 0;
    }
    while (s->next < entryCount) {
        struct Entry item = entries[s->next++];
        if (fnmatch(s->pattern, item.name, FNM_PATHNAME))
            continue;
        const char *leaf = strrchr(item.name, '/');
        memset(PTR(out), 0, 320);
        WORD(out) = item.size < 0 ? 16 : 32;
        WORD(out + 32) = item.size < 0 ? 0 : item.size;
        snprintf(STR(out + 44), 260, "%s", leaf ? leaf + 1 : item.name);
        return 1;
    }
    lastError = 18;
    return 0;
}
static U findFile(const char *name, U out) {
    const char *path = local(name);
    if (trace > 1)
        LOG("Find %s\n", name);
    if (path)
        for (U i = 0; i < COUNT(searches); i++) {
            struct Search *s = searches + i;
            if (*s->pattern)
                continue;
            strcpy(s->pattern, path);
            size_t n = strlen(path);
            if (n >= 3 && !strcmp(path + n - 3, "*.*"))
                s->pattern[n - 2] = 0;
            if (saveDir >= 0 && !strncmp(path, "stlsave/", 8)) {
                int dir = openat(saveDir, ".", O_RDONLY | O_CLOEXEC | O_DIRECTORY);
                if (dir >= 0 && !(s->directory = fdopendir(dir)))
                    close(dir);
            }
            if (nextFile(s, out))
                return 0x1000 + i;
            if (s->directory)
                closedir(s->directory);
            memset(s, 0, sizeof(*s));
            break;
        }
    lastError = 2;
    return ~0u;
}
