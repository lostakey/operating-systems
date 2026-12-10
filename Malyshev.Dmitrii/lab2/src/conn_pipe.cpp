#include <poll.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <ctime>

#include "conn.h"
#include "log.h"

static int g_h2c[2] = {-1, -1};
static int g_c2h[2] = {-1, -1};

struct Conn::Impl {
    int rfd = -1;
    int wfd = -1;
};

const char* Conn::TypeName() { return "pipe"; }

bool Conn::Prepare(int) {
    if (pipe(g_h2c) != 0 || pipe(g_c2h) != 0) {
        logError(std::string("pipe failed: ") + std::strerror(errno));
        return false;
    }
    return true;
}

Conn::Conn(int, bool create) : impl_(new Impl) {
    signal(SIGPIPE, SIG_IGN);
    if (g_h2c[0] < 0 || g_c2h[0] < 0) {
        logError("pipe: Conn::Prepare was not called before fork");
        return;
    }
    if (create) {
        close(g_h2c[0]);
        close(g_c2h[1]);
        impl_->wfd = g_h2c[1];
        impl_->rfd = g_c2h[0];
    } else {
        close(g_h2c[1]);
        close(g_c2h[0]);
        impl_->rfd = g_h2c[0];
        impl_->wfd = g_c2h[1];
    }
    g_h2c[0] = g_h2c[1] = g_c2h[0] = g_c2h[1] = -1;
}

Conn::~Conn() {
    if (impl_->rfd >= 0) close(impl_->rfd);
    if (impl_->wfd >= 0) close(impl_->wfd);
    delete impl_;
}

bool Conn::ok() const { return impl_->rfd >= 0 && impl_->wfd >= 0; }

bool Conn::Read(void* buf, size_t count) {
    if (!ok() || count == 0 || count > kMaxMsg) return false;

    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    size_t got = 0;
    while (got < count) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        const long elapsedMs = (now.tv_sec - start.tv_sec) * 1000L + (now.tv_nsec - start.tv_nsec) / 1000000L;
        const long leftMs = kConnTimeoutSec * 1000L - elapsedMs;
        if (leftMs <= 0) {
            logError("timeout (5 s) waiting for message (read)");
            return false;
        }
        struct pollfd pfd;
        pfd.fd = impl_->rfd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        const int r = poll(&pfd, 1, static_cast<int>(leftMs));
        if (r < 0) {
            if (errno == EINTR) continue;
            logError(std::string("poll failed: ") + std::strerror(errno));
            return false;
        }
        if (r == 0) continue;
        const ssize_t n = read(impl_->rfd, static_cast<char*>(buf) + got, count - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            logError(std::string("read failed: ") + std::strerror(errno));
            return false;
        }
        if (n == 0) {
            logError("pipe closed by the other side");
            return false;
        }
        got += static_cast<size_t>(n);
    }
    return true;
}

bool Conn::Write(const void* buf, size_t count) {
    if (!ok() || count == 0 || count > kMaxMsg) return false;
    size_t sent = 0;
    while (sent < count) {
        const ssize_t n = write(impl_->wfd, static_cast<const char*>(buf) + sent, count - sent);
        if (n < 0) {
            if (errno == EINTR) continue;
            logError(std::string("write failed: ") + std::strerror(errno));
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}
