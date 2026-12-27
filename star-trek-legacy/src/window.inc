// Startup GDI handles for the splash and UI font probes.
API(CreateFontIndirectA, 1) : API(CreateFontIndirectW, 1) : return 0x510;
API(CreateCompatibleDC, 1) : API(GetDC, 1) : return 0x520;
API(SelectObject, 2) : API(GetStockObject, 1) : return 0x530;
API(CreateSolidBrush, 1) : API(CreatePatternBrush, 1) : API(CreatePen, 3) : return 0x540;
API(CreateBitmap, 5) : API(CreateCompatibleBitmap, 3) : return 0x550;
API(DeleteObject, 1) : API(DeleteDC, 1) : API(ReleaseDC, 2) : API(BitBlt, 9) : return 1;
API(EnumFontsA, 4) : API(GetObjectA, 3) : API(GetObjectW, 3) : return 0;
API(LoadImageA, 6) : return 0;
API(SetTextColor, 2) : API(SetBkColor, 2) : return 0;
API(SetBkMode, 2) : API(GetMapMode, 1) : API(SetMapMode, 2) : return 1;
API(LoadCursorA, 2) : API(LoadCursorW, 2) : return 0x560;
API(RegisterClassA, 1) : API(RegisterClassW, 1) : wndProc = WORD(a + 4);
return 1;
API(CreateWindowExA, 12)
    : API(CreateWindowExW, 12)
    : if (trace) LOG("Window %s\n", sym->code == id_CreateWindowExW ? narrow(PTR(c)) : STR(c));
return 0x1001;
API(SetWindowLongW, 3) : if (b == (U)-4) {
    U old = wndProc;
    wndProc = c;
    return old;
}
return 0;
API(GetWindowLongW, 2) : return b == (U)-4 ? wndProc : 0;
API(GetWindowRect, 2) : API(GetClientRect, 2) : memcpy(PTR(b), (U[]){0, 0, width, height}, 16);
return 1;
API(SetRect, 5) : memcpy(PTR(a), r + 2, 16);
return 1;
API(GetForegroundWindow, 0) : return 0x1001;
API(GetCursorPos, 1) : pthread_mutex_lock(&eventLock);
WORD(a) = events.x;
WORD(a + 4) = events.y;
pthread_mutex_unlock(&eventLock);
return 1;
API(GetKeyState, 1) : {
    pthread_mutex_lock(&eventLock);
    U pressed = events.keys[a & 255];
    pthread_mutex_unlock(&eventLock);
    return pressed ? 0x8000 : 0;
}
API(GetMenu, 1) : API(IsZoomed, 1) : API(IsIconic, 1) : return 0;
API(SetFocus, 1) : API(SetCapture, 1) : API(SetCursor, 1) : return 0;
API(SetForegroundWindow, 1)
    : API(ReleaseCapture, 0)
    : API(SetCursorPos, 2)
    : API(IsWindowVisible, 1)
    : API(IsWindow, 1)
    : API(EnableWindow, 2)
    : API(AdjustWindowRect, 3)
    : API(ShowWindow, 2)
    : API(UpdateWindow, 1)
    : API(SetWindowPos, 7)
    : API(DestroyWindow, 1)
    : API(UnregisterClassW, 2)
    : API(SetWindowTextA, 2)
    : API(MoveWindow, 6)
    : API(ClipCursor, 1)
    : API(ScreenToClient, 2) : API(ClientToScreen, 2) : API(SetSystemCursor, 2) : return 1;
API(DefWindowProcA, 4) : API(DefWindowProcW, 4) : return 0;
API(PeekMessageA, 5) : return peekMessage(a, c, d, e);
API(TranslateMessage, 1) : return 0;
API(DispatchMessageA, 1)
    : return wndProc && WORD(a)
    ? ((U(WIN *)(U, U, U, U))wndProc)(WORD(a), WORD(a + 4), WORD(a + 8), WORD(a + 12))
    : 0;
API(PostQuitMessage, 1) : _exit(check ? 4 : 0);
API(SystemParametersInfoA, 4) : API(SystemParametersInfoW, 4) : return 0;
API(SetWindowsHookExW, 4) : API(UnhookWindowsHookEx, 1) : return 0;
API(MapVirtualKeyA, 2) : {
    if (b == 0 || b == 4)
        return scanCodes[a & 255];
    if (b == 2)
        return a;
    for (U i = 0; i < 256; i++)
        if (scanCodes[i] && (scanCodes[i] & 127) == (a & 127))
            return i;
    return 0;
}
API(DialogBoxParamA, 5) : LOG("Dialog requested by %08x\n", r[0]);
return 1;
