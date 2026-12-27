enum { THREAD, EVENT, SEMAPHORE };
struct Handle {
    U kind, count, limit, exitCode, tid;
    U(WIN *start)(U);
    U arg;
    int manual, suspended;
};
static struct Handle objects[512];
static U used;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static __thread struct Handle *current;

static struct Handle *handle(U id) {
    return id - 0x9000 < used ? &objects[id - 0x9000] : NULL;
}
static U createHandle(U kind, U value, U limit, int manual) {
    U idx = __sync_fetch_and_add(&used, 1);
    if (idx >= COUNT(objects)) {
        LOG("Handle limit reached\n");
        _exit(3);
    }
    objects[idx] =
        (struct Handle){.kind = kind, .count = value, .limit = limit, .manual = manual, .exitCode = 259};
    return idx + 0x9000;
}
static void finishThread(U result) {
    pthread_mutex_lock(&lock);
    if (current) {
        current->exitCode = result;
        current->count = 1;
        pthread_cond_broadcast(&changed);
    }
    pthread_mutex_unlock(&lock);
    pthread_exit(NULL);
}
static void *worker(void *arg) {
    struct Handle *h = arg;
    setupThread();
    current = h;
    pthread_mutex_lock(&lock);
    h->tid = syscall(SYS_gettid);
    pthread_cond_broadcast(&changed);
    while (h->suspended)
        pthread_cond_wait(&changed, &lock);
    pthread_mutex_unlock(&lock);
    finishThread(h->start(h->arg));
    return NULL;
}
static U createThread(U fn, U arg, U flags, U result) {
    if (trace)
        LOG("Thread %x flags %x arg %x\n", fn, flags, arg);
    U id = createHandle(THREAD, 0, 1, 1);
    struct Handle *h = handle(id);
    h->start = PTR(fn);
    h->arg = arg;
    h->suspended = flags & 4;
    pthread_t t;
    if (pthread_create(&t, NULL, worker, h))
        return 0;
    pthread_detach(t);
    pthread_mutex_lock(&lock);
    while (!h->tid)
        pthread_cond_wait(&changed, &lock);
    if (result)
        WORD(result) = h->tid;
    pthread_mutex_unlock(&lock);
    return id;
}
static U signalHandle(U id, int delta, U previous) {
    struct Handle *h = handle(id);
    if (!h)
        return 0;
    pthread_mutex_lock(&lock);
    if (previous)
        WORD(previous) = h->count;
    if (h->kind == THREAD)
        h->suspended = 0;
    else if (h->kind == EVENT)
        h->count = delta != 0;
    else if ((U)delta <= h->limit - h->count)
        h->count += delta;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
    return 1;
}
static U waitHandles(U count, U *ids, U all, U timeout) {
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_nsec += (timeout % 1000) * 1000000;
    until.tv_sec += timeout / 1000 + until.tv_nsec / 1000000000;
    until.tv_nsec %= 1000000000;
    pthread_mutex_lock(&lock);
    U result = 258;
    for (;;) {
        U ready = 0;
        for (U i = 0; i < count; i++) {
            struct Handle *h = handle(ids[i]);
            if (h && !h->count)
                continue;
            if (!all) {
                if (h && !h->manual)
                    --h->count;
                result = i;
                goto done;
            }
            ready++;
        }
        if (ready == count) {
            for (U i = 0; i < count; i++) {
                struct Handle *h = handle(ids[i]);
                if (h && !h->manual)
                    --h->count;
            }
            result = 0;
            break;
        }
        if (!timeout)
            break;
        if (timeout == ~0u)
            pthread_cond_wait(&changed, &lock);
        else if (pthread_cond_timedwait(&changed, &lock, &until))
            break;
    }
done:
    pthread_mutex_unlock(&lock);
    return result;
}
