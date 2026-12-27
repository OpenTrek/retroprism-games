API(mmioOpenA, 3) : return waveOpen(STR(a), PTR(b));
API(mmioClose, 2) : {
    struct Wave *w = PTR(a);
    if (!w)
        return 5;
    if (w->owned)
        munmap(w->data, w->size);
    memset(w, 0, sizeof(*w));
    return 0;
}
API(mmioDescend, 4) : return descend(PTR(a), PTR(b), PTR(c), d);
API(mmioAscend, 3) : {
    struct Wave *w = PTR(a);
    U end = WORD(b + 12) + WORD(b + 4) + (WORD(b + 4) & 1);
    if (end > w->size)
        return 5;
    w->pos = end;
    return 0;
}
API(mmioRead, 3) : {
    struct Wave *w = PTR(a);
    if (c > w->size - w->pos)
        c = w->size - w->pos;
    memcpy(PTR(b), w->data + w->pos, c);
    w->pos += c;
    return c;
}
API(mmioSeek, 3) : {
    struct Wave *w = PTR(a);
    U pos = (c == 1 ? w->pos : c == 2 ? w->size : 0) + b;
    if (pos > w->size)
        return ~0u;
    return w->pos = pos;
}
API(mmioSetInfo, 3) : {
    struct Wave *w = PTR(a);
    U pos = WORD(b + 28) - (U)w->data;
    if (pos > w->size)
        return 5;
    w->pos = pos;
    return 0;
}
API(mmioAdvance, 3) : API(mmioGetInfo, 3) : {
    struct Wave *w = PTR(a);
    U base = (U)w->data;
    memset(PTR(b), 0, 72);
    WORD(b + 20) = w->size;
    WORD(b + 24) = base;
    WORD(b + 28) = base + w->pos;
    WORD(b + 32) = WORD(b + 36) = base + w->size;
    WORD(b + 44) = w->size;
    WORD(b + 68) = a;
    return 0;
}
