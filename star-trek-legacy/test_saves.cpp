// Run inside a temporary fixture. No dependency on retail game data.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
using U = unsigned;
static void fatal(const char *what) {
    perror(what);
    exit(1);
}
#include "src/saves.h"
static void require(bool test) {
    if (!test)
        fatal("Legacy save check");
}
int main() {
    char root[] = "/tmp/retroprism-legacy-XXXXXX";
    require(mkdtemp(root) && !chdir(root) && !mkdir("game", 0700) && !chdir("game"));
    initSaves();
    require(isSave("stlsave/autosave.sav") && isSave("stlsave/shell.set"));
    require(!isSave("stlsave/../outside.sav") && !isSave("stlsave/legacy.exe") &&
            !isSave("game/shell.set"));
    FILE *file = openSave("autosave.sav", 0x40000000, 2);
    require(file && fputs("campaign", file) >= 0 && !fclose(file));
    struct stat st;
    require(saveInfo("autosave.sav", &st) && st.st_size == 8);
    require(!symlinkat("autosave.sav", saveDir, "linked.sav"));
    require(!openSave("linked.sav", 0x40000000, 2));
    file = openSave("autosave.sav", 0x80000000, 3);
    char data[16] = {};
    require(file && fread(data, 1, sizeof(data), file) == 8 && !strcmp(data, "campaign") && !fclose(file));
    require(!unlinkat(saveDir, "linked.sav", 0) && !unlinkat(saveDir, "autosave.sav", 0));
    close(saveDir);
    require(!chdir("..") && !rmdir("game") && !rmdir("saves") && !chdir("/") && !rmdir(root));
}
