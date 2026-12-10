#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <ctime>
#include <string>

#include "conn.h"
#include "log.h"
#include "sem_channel.h"

namespace {
struct Region {
    int ready;
    Duplex d;
};

bool deadlinePassed(const struct timespec& end) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec > end.tv_sec || (now.tv_sec == end.tv_sec && now.tv_nsec >= end.tv_nsec);
}

void sleepShort() {
    struct timespec ts = {0, 10 * 1000 * 1000};
    nanosleep(&ts, nullptr);
}
}

struct Conn::Impl {
    Region* r = nullptr;
    bool host = false;
    std::string name;
};

const char* Conn::TypeName() { return "shm"; }

bool Conn::Prepare(int) { return true; }
Conn::Conn(int id, bool create) : impl_(new Impl) {
    impl_->host = create;
    impl_->name = "/wolf_goats_" + std::to_string(id);

    if (create) {
        const int fd = shm_open(impl_->name.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
        if (fd < 0) {
            logError("shm_open(create) failed: " + std::string(std::strerror(errno)));
            return;
        }
        if (ftruncate(fd, sizeof(Region)) != 0) {
            logError(std::string("ftruncate failed: ") + std::strerror(errno));
            close(fd);
            shm_unlink(impl_->name.c_str());
            return;
        }
        void* p = mmap(nullptr, sizeof(Region), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        close(fd);
        if (p == MAP_FAILED) {
            logError(std::string("mmap failed: ") + std::strerror(errno));
            shm_unlink(impl_->name.c_str());
            return;
        }
        Region* r = static_cast<Region*>(p);
        if (!duplexInit(&r->d)) {
            munmap(p, sizeof(Region));
            shm_unlink(impl_->name.c_str());
            return;
        }
        __atomic_store_n(&r->ready, 1, __ATOMIC_RELEASE);
        impl_->r = r;
        return;
    }

    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC, &end);
    end.tv_sec += kConnTimeoutSec;

    int fd = -1;
    while (true) {
        fd = shm_open(impl_->name.c_str(), O_RDWR, 0);
        if (fd >= 0) {
            struct stat st;
            if (fstat(fd, &st) == 0 && static_cast<size_t>(st.st_size) >= sizeof(Region)) break;
            close(fd);
            fd = -1;
        } else if (errno != ENOENT) {
            logError("shm_open(open) failed: " + std::string(std::strerror(errno)));
            return;
        }
        if (deadlinePassed(end)) {
            logError("timeout (5 s) waiting for shared memory object " + impl_->name);
            return;
        }
        sleepShort();
    }
    void* p = mmap(nullptr, sizeof(Region), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) {
        logError(std::string("mmap failed: ") + std::strerror(errno));
        return;
    }
    Region* r = static_cast<Region*>(p);
    while (__atomic_load_n(&r->ready, __ATOMIC_ACQUIRE) != 1) {
        if (deadlinePassed(end)) {
            logError("timeout (5 s) waiting for host to initialize shared memory");
            munmap(p, sizeof(Region));
            return;
        }
        sleepShort();
    }
    impl_->r = r;
    shm_unlink(impl_->name.c_str());
}

Conn::~Conn() {
    if (impl_->r) {
        if (impl_->host) duplexDestroy(&impl_->r->d);
        munmap(impl_->r, sizeof(Region));
    }
    if (impl_->host) shm_unlink(impl_->name.c_str());
    delete impl_;
}

bool Conn::ok() const { return impl_->r != nullptr; }

bool Conn::Read(void* buf, size_t count) {
    if (!impl_->r) return false;
    return channelRead(impl_->host ? &impl_->r->d.clientToHost : &impl_->r->d.hostToClient, buf, count);
}

bool Conn::Write(const void* buf, size_t count) {
    if (!impl_->r) return false;
    return channelWrite(impl_->host ? &impl_->r->d.hostToClient : &impl_->r->d.clientToHost, buf, count);
}
