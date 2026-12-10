#include "sem_channel.h"

#include <cerrno>
#include <cstring>
#include <ctime>

#include "log.h"

static bool timedWait(sem_t* s, const char* what) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += kConnTimeoutSec;
    while (sem_timedwait(s, &ts) != 0) {
        if (errno == EINTR) continue;
        if (errno == ETIMEDOUT)
            logError(std::string("timeout (") + std::to_string(kConnTimeoutSec) + " s) waiting for " + what);
        else
            logError(std::string("sem_timedwait failed: ") + std::strerror(errno));
        return false;
    }
    return true;
}

static bool channelInit(Channel* c) {
    c->len = 0;
    if (sem_init(&c->full, 1, 0) != 0) return false;   // сообщения ещё нет
    if (sem_init(&c->empty, 1, 1) != 0) {              // место свободно
        sem_destroy(&c->full);
        return false;
    }
    return true;
}

bool duplexInit(Duplex* d) {
    if (!channelInit(&d->hostToClient)) {
        logError(std::string("sem_init failed: ") + std::strerror(errno));
        return false;
    }
    if (!channelInit(&d->clientToHost)) {
        sem_destroy(&d->hostToClient.full);
        sem_destroy(&d->hostToClient.empty);
        logError(std::string("sem_init failed: ") + std::strerror(errno));
        return false;
    }
    return true;
}

void duplexDestroy(Duplex* d) {
    sem_destroy(&d->hostToClient.full);
    sem_destroy(&d->hostToClient.empty);
    sem_destroy(&d->clientToHost.full);
    sem_destroy(&d->clientToHost.empty);
}

bool channelWrite(Channel* c, const void* buf, size_t count) {
    if (count == 0 || count > kMaxMsg) {
        logError("message size is out of range");
        return false;
    }
    if (!timedWait(&c->empty, "free channel (write)")) return false;
    std::memcpy(c->data, buf, count);
    c->len = static_cast<uint32_t>(count);
    sem_post(&c->full);
    return true;
}

bool channelRead(Channel* c, void* buf, size_t count) {
    if (!timedWait(&c->full, "message (read)")) return false;
    const bool sizeOk = (c->len == count);
    if (sizeOk) std::memcpy(buf, c->data, count);
    sem_post(&c->empty);
    if (!sizeOk) logError("unexpected message size");
    return sizeOk;
}
