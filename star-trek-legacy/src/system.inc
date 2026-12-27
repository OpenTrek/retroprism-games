API(SetHandleCount, 1) : return a;
API(InterlockedExchange, 2) : return __sync_lock_test_and_set((U *)a, b);
API(InterlockedCompareExchange, 3) : return __sync_val_compare_and_swap((U *)a, c, b);
API(SetErrorMode, 1) : API(SetUnhandledExceptionFilter, 1) : return 0;
API(IsBadReadPtr, 2) : API(IsBadWritePtr, 2) : API(IsBadCodePtr, 1) : return !a;
API(GetSystemInfo, 1) : {
    U info[] = {0, 4096, 65536, 0x7ffeffff, 1, 1, 586, 65536, 6};
    memcpy(PTR(a), info, sizeof(info));
    return 0;
}
API(IsProcessorFeaturePresent, 1) : return a == 3 || a == 6 || a == 10;
API(GetUserDefaultLCID, 0) : API(GetSystemDefaultLCID, 0) : return 0x409;
API(GetLocalTime, 1) : API(GetSystemTime, 1) : {
    time_t now = time(NULL);
    struct tm t;
    if (sym->code == id_GetSystemTime)
        gmtime_r(&now, &t);
    else
        localtime_r(&now, &t);
    W v[] = {t.tm_year + 1900, t.tm_mon + 1, t.tm_wday, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, 0};
    memcpy(PTR(a), v, sizeof(v));
    return 0;
}
API(GetTimeZoneInformation, 1) : memset(PTR(a), 0, 172);
return 0;
API(GetCurrentDirectoryA, 2) : return snprintf(PTR(b), a, "C:\\");
API(GetDriveTypeA, 1) : return 3;
API(GetLogicalDrives, 0) : return 4;
API(GetUserNameA, 2) : snprintf(PTR(a), WORD(b), "Linux");
WORD(b) = 6;
return 1;
API(RegOpenKeyA, 3) : WORD(c) = 0x101;
return 0;
API(RegOpenKeyExA, 5) : if (trace) LOG("Registry %s\n", STR(b));
WORD(e) = 0x101;
return 0;
API(RegCreateKeyExA, 9) : WORD(r[8]) = 0x101;
if (r[9])
    WORD(r[9]) = 2;
return 0;
API(RegQueryValueExA, 6) : {
    if (trace)
        LOG("Registry value %s\n", STR(b));
    if (b && !strcasecmp(STR(b), "ProductLanguage")) {
        if (d)
            WORD(d) = 4;
        if (e && WORD(f) >= 4)
            WORD(e) = 1033;
        WORD(f) = 4;
        return 0;
    }
    if (!b || strcasecmp(STR(b), "InstallPath"))
        return 2;
    if (d)
        WORD(d) = 1;
    if (e && WORD(f) >= 4)
        memcpy(PTR(e), "C:\\", 4);
    WORD(f) = 4;
    return 0;
}
API(RegCloseKey, 1) : return 0;
API(RegSetValueExA, 6) : return 5;
API(CoInitializeEx, 2) : API(CoUninitialize, 0) : return 0;
API(CreateMutexA, 3) : lastError = 0;
return 0x8100;
API(ReleaseMutex, 1) : return 1;
API(FindWindowA, 2) : return 0;
API(GetSystemMetrics, 1) : return a == 0 ? width : a == 1 ? height : 0;
API(GetSystemDirectoryW, 2) : return convert((U) "C:\\Windows\\System32", ~0u, a, b, 1) - 1;
API(LCMapStringW, 6) : API(LCMapStringA, 6) : {
    int wide = sym->code == id_LCMapStringW;
    if (d == ~0u)
        d = (wide ? lengthW(PTR(c)) : strlen(STR(c))) + 1;
    if (!e || !f)
        return d;
    if (f < d)
        return 0;
    for (U i = 0; i < d; i++) {
        int ch = wide ? ((W *)c)[i] : ((unsigned char *)c)[i];
        if (ch < 128)
            ch = b & 0x100 ? tolower(ch) : b & 0x200 ? toupper(ch) : ch;
        if (wide)
            ((W *)e)[i] = ch;
        else
            STR(e)[i] = ch;
    }
    return d;
}
API(GetLocaleInfoW, 4) : API(GetLocaleInfoA, 4) : return 0;
API(IsValidLocale, 2) : API(IsValidCodePage, 1) : return 1;
API(IsDBCSLeadByte, 1) : API(IsDBCSLeadByteEx, 2) : return 0;
API(GlobalMemoryStatus, 1) : {
    U v[] = {32, 25, 1024u << 20, 768u << 20, 2048u << 20, 1536u << 20, 0x7ffeffff, 0x60000000};
    memcpy(PTR(a), v, sizeof(v));
    return 0;
}
API(GetKeyboardLayout, 1) : return 0x04090409;
API(GetKeyboardType, 1) : return a == 0 ? 4 : 0;
API(WSAStartup, 2) : return 10091;
API(ws2_32_ordinal_115, 2) : return 10091;
API(ws2_32_ordinal_116, 0) : return 0;
API(GetFileAttributesA, 1) : API(GetFileAttributesW, 1) : {
    const char *path = local(sym->code == id_GetFileAttributesA ? STR(a) : narrow(PTR(a)));
    if (trace)
        LOG("Stat %s\n", path);
    struct stat st;
    if (saveDir >= 0 && path && !strcmp(path, "stlsave"))
        return 16;
    if (isSave(path) && saveInfo(path + 8, &st))
        return 32;
    if (!path || lstat(path, &st) || S_ISLNK(st.st_mode)) {
        lastError = 2;
        return ~0u;
    }
    return S_ISDIR(st.st_mode) ? 16 : 32;
}
API(FindFirstFileA, 2) : return findFile(STR(a), b);
API(FindNextFileA, 2) : return a - 0x1000 < COUNT(searches) && nextFile(&searches[a - 0x1000], b);
API(FindClose, 1) : if (a - 0x1000 >= COUNT(searches)) return 0;

if (searches[a - 0x1000].directory)
    closedir(searches[a - 0x1000].directory);
memset(&searches[a - 0x1000], 0, sizeof(*searches));
return 1;
API(CreateFileA, 7) : return openFile(STR(a), b, e);
API(CreateFileW, 7) : return openFile(narrow(PTR(a)), b, e);
API(GetFileSize, 2) : {
    if (a >= COUNT(files) || !files[a])
        return ~0u;
    struct stat st;
    if (fstat(fileno(files[a]), &st))
        return ~0u;
    if (b)
        WORD(b) = 0;
    return st.st_size;
}
API(ReadFile, 5) : API(WriteFile, 5) : {
    if (a >= COUNT(files) || !files[a])
        return 0;
    U n = sym->code == id_ReadFile ? fread(PTR(b), 1, c, files[a]) : fwrite(PTR(b), 1, c, files[a]);
    if (d)
        WORD(d) = n;
    return !ferror(files[a]);
}
API(SetFilePointer, 4) : if (a >= COUNT(files) || !files[a] || fseek(files[a], (int)b, d)) return ~0u;
if (c)
    WORD(c) = 0;
return ftell(files[a]);
API(CloseHandle, 1) : if (a < COUNT(files) && files[a]) {
    fclose(files[a]);
    files[a] = NULL;
}
return 1;
API(FlushFileBuffers, 1) : return a < COUNT(files) && files[a] && !fflush(files[a]);
API(GetFullPathNameA, 4) : {
    U size = snprintf(STR(c), b, "C:\\%s", STR(a));
    if (d && size < b)
        WORD(d) = (U)strrchr(STR(c), '\\') + 1;
    return size;
}
API(SetCurrentDirectoryA, 1) : return !strcmp(STR(a), "C:\\");
API(CreateDirectoryA, 2) : API(DeleteFileA, 1) : API(SetFileAttributesA, 2) : lastError = 5;
return 0;
API(SHGetFolderPathA, 5) : strcpy(STR(e), "C:\\");
return 0;
API(CompareStringW, 6) : API(CompareStringA, 6) : {
    int w = sym->code == id_CompareStringW;
    if (d == ~0u)
        d = w ? lengthW(PTR(c)) : strlen(STR(c));
    if (f == ~0u)
        f = w ? lengthW(PTR(e)) : strlen(STR(e));
    for (U i = 0; i < d && i < f; i++) {
        int x = w ? ((W *)c)[i] : ((unsigned char *)c)[i];
        int y = w ? ((W *)e)[i] : ((unsigned char *)e)[i];
        if (b & 1) {
            if (x < 128)
                x = tolower(x);
            if (y < 128)
                y = tolower(y);
        }
        if (x != y)
            return x < y ? 1 : 3;
    }
    return d == f ? 2 : d < f ? 1 : 3;
}
API(lstrcmpiA, 2) : return strcasecmp(STR(a), STR(b));
API(GetDiskFreeSpaceA, 5) : WORD(b) = 8;
WORD(c) = 512;
WORD(d) = 512000;
WORD(e) = 1024000;
return 1;
API(GetDiskFreeSpaceExA, 4) : if (b) * (Q *)b = 1ULL << 30;
if (c)
    *(Q *)c = 2ULL << 30;
if (d)
    *(Q *)d = 1ULL << 30;
return 1;
API(CoCreateGuid, 1) : return syscall(SYS_getrandom, PTR(a), 16, 0) == 16 ? 0 : 0x80004005;
API(FormatMessageA, 7) : return 0;
API(SetThreadPriority, 2) : return 1;
API(dsound_ordinal_1, 3) : return silent ? 0x88780078 : soundDevice(b);
API(SetEnvironmentVariableA, 2) : API(SetEnvironmentVariableW, 2) : return 1;
API(GetTempPathA, 2) : return snprintf(PTR(b), a, "C:\\");
API(GetCurrentDirectoryW, 2) : return convert((U) "C:\\", ~0u, b, a, 1) - 1;
API(GetDriveTypeW, 1) : return 3;
API(GetWindowPlacement, 2) : API(SetWindowPlacement, 2) : return 0;
API(GetIconInfo, 2) : return 0;
API(ExtractIconW, 3) : return 0;
API(GetClassLongW, 2) : return 0;
API(SetMenu, 2) : API(DestroyMenu, 1) : return 1;
API(SendMessageA, 4) : API(SendMessageW, 4) : return 0;
API(EnumSystemLocalesA, 2) : ((U(WIN *)(const char *))a)("00000409");
return 1;
API(GetDateFormatA, 6) : API(GetTimeFormatA, 6) : return 0;

API(HeapValidate, 3) : return 1;
API(UnDecorateSymbolName, 4) : return 0;
API(DirectInput8Create, 5) : WORD(d) = (U)object(INPUT);
return 0;
API(_BinkSetSoundSystem, 2) : API(_BinkOpenDirectSound, 1) : return 0;
API(GetWindow, 2) : return 0;
API(CommDlgExtendedError, 0) : return 0;
API(CreateThread, 6) : return createThread(c, d, e, f);
API(ExitThread, 1) : finishThread(a);
return 0;
API(ResumeThread, 1) : return signalHandle(a, 1, 0);
API(GetExitCodeThread, 2) : if (!handle(a)) return 0;
WORD(b) = handle(a)->exitCode;
return 1;
API(CreateEventA, 4) : return createHandle(EVENT, !!c, 1, b);
API(CreateSemaphoreA, 4) : return createHandle(SEMAPHORE, b, c, 0);
API(ReleaseSemaphore, 3) : return signalHandle(a, b, c);
API(SetEvent, 1) : return signalHandle(a, 1, 0);
API(ResetEvent, 1) : return signalHandle(a, 0, 0);
API(WaitForSingleObject, 2) : return waitHandles(1, &a, 0, b);
API(WaitForMultipleObjects, 4) : return waitHandles(a, PTR(b), c, d);
API(comctl32_ordinal_17, 0) : return 0;
API(GetWindowTextA, 3) : return snprintf(STR(b), c, "Star Trek: Legacy");
API(ShellExecuteA, 6) : API(ShellExecuteExA, 1) : return 0;
API(ValidateRect, 2) : API(InvalidateRect, 3) : return 1;
API(SetTimer, 4) : return b;
API(KillTimer, 2) : return 1;
API(_BinkOpen, 2) : {
    static U movie[128] = {640, 480, 1, 1, 0, 30, 1};
    if (trace && frames < 1)
        LOG("Bink %s\n", STR(a));
    return (U)movie;
}
API(_BinkClose, 1)
    : API(_BinkSetVolume, 3)
    : API(_BinkDoFrame, 1) : API(_BinkNextFrame, 1) : API(_BinkCopyToBuffer, 7) : return 0;
API(_BinkWait, 1) : usleep(16000);
return 0;
API(_BinkDX9SurfaceType, 1) : return 3;
API(PostThreadMessageA, 4) : if (trace && b != 0x200) LOG("Post %x %x %x\n", b, c, d);
pthread_mutex_lock(&eventLock);
if (pending < COUNT(queue))
    pushMessage(a, b, c, d, &events);
pthread_mutex_unlock(&eventLock);
return 1;
