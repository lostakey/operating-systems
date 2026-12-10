#include <sys/mman.h>

#include <cerrno>
#include <cstring>

#include "conn.h"
#include "log.h"
#include "sem_channel.h"

static Duplex* g_duplex = nullptr;

struct Conn::Impl {
    Duplex* d = nullptr;
    bool host = false;
};

const char* Conn::TypeName() { return "mmap"; }

bool Conn::Prepare(int) {
    void* p = mmap(nullptr, sizeof(Duplex), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        logError(std::string("mmap failed: ") + std::strerror(errno));
        return false;
    }
    g_duplex = static_cast<Duplex*>(p);
    if (!duplexInit(g_duplex)) {
        munmap(g_duplex, sizeof(Duplex));
        g_duplex = nullptr;
        return false;
    }
    return true;
}

Conn::Conn(int, bool create) : impl_(new Impl) {
    impl_->host = create;
    impl_->d = g_duplex;
    if (!impl_->d) logError("mmap: Conn::Prepare was not called before fork");
}

Conn::~Conn() {
    if (impl_->d) {
        if (impl_->host) duplexDestroy(impl_->d);
        munmap(impl_->d, sizeof(Duplex));
        g_duplex = nullptr;
    }
    delete impl_;
}

bool Conn::ok() const { return impl_->d != nullptr; }

bool Conn::Read(void* buf, size_t count) {
    if (!impl_->d) return false;
    return channelRead(impl_->host ? &impl_->d->clientToHost : &impl_->d->hostToClient, buf, count);
}

bool Conn::Write(const void* buf, size_t count) {
    if (!impl_->d) return false;
    return channelWrite(impl_->host ? &impl_->d->hostToClient : &impl_->d->clientToHost, buf, count);
}
