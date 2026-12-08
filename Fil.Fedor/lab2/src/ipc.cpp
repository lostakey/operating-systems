#include "ipc.hpp"

#include <cerrno>
#include <climits>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

Deadline deadline() { return std::chrono::steady_clock::now() + std::chrono::seconds(5); }

void check(bool success, const char *operation) {
    if (!success) throw std::runtime_error(std::string(operation) + ": " + std::strerror(errno));
}

void waitFd(int fd, short events, Deadline until) {
    for (;;) {
        auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            until - std::chrono::steady_clock::now()).count();
        if (remaining <= 0) throw std::runtime_error("Тайм-аут связи (5 секунд)");
        pollfd item{fd, events, 0};
        int result = poll(&item, 1, static_cast<int>(remaining + 1));
        if (result < 0 && errno == EINTR) continue;
        check(result >= 0, "poll");
        if (result == 0) throw std::runtime_error("Тайм-аут связи (5 секунд)");
        if (item.revents & events) return;
        throw std::runtime_error("Соединение завершено");
    }
}

void transfer(int fd, void *data, size_t size, bool writing) {
    auto until = deadline();
    auto *bytes = static_cast<char *>(data);
    while (size) {
        waitFd(fd, writing ? POLLOUT : POLLIN, until);
        ssize_t count = writing ? write(fd, bytes, size) : read(fd, bytes, size);
        if (count < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        check(count >= 0, writing ? "write" : "read");
        if (!count) throw std::runtime_error("Соединение завершено");
        bytes += count;
        size -= static_cast<size_t>(count);
    }
}

std::string prefix(pid_t host, pid_t client) {
    return "/ff_lab2_" + std::to_string(getuid()) + "_" + TYPE_CODE + "_" +
           std::to_string(host) + "_" + std::to_string(client);
}

static sockaddr_un address(const std::string &path) {
    sockaddr_un result{};
    result.sun_family = AF_UNIX;
    if (path.size() >= sizeof(result.sun_path)) throw std::runtime_error("Слишком длинный путь сокета");
    std::memcpy(result.sun_path, path.c_str(), path.size() + 1);
    return result;
}

int listenUnix(const std::string &path) {
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    check(fd >= 0, "socket");
    try {
        auto addr = address(path);
        check(bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0, "bind");
        check(listen(fd, 1) == 0, "listen");
    } catch (...) { close(fd); unlink(path.c_str()); throw; }
    return fd;
}

int connectUnix(const std::string &path) {
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    check(fd >= 0, "socket");
    try {
        auto addr = address(path);
        int result = connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
        if (result < 0 && errno == EINPROGRESS) {
            waitFd(fd, POLLOUT, deadline());
            int error = 0;
            socklen_t size = sizeof(error);
            check(getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0, "getsockopt");
            errno = error;
            check(error == 0, "connect");
        } else check(result == 0, "connect");
    } catch (...) { close(fd); throw; }
    return fd;
}

int acceptUnix(int listener) {
    auto until = deadline();
    for (;;) {
        waitFd(listener, POLLIN, until);
        int fd = accept4(listener, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        check(fd >= 0, "accept");
        return fd;
    }
}

pid_t parsePid(const char *text) {
    std::string input(text);
    size_t end = 0;
    long value = std::stol(input, &end);
    if (end != input.size() || value <= 1 || value > INT_MAX)
        throw std::runtime_error("Неверный PID хоста");
    return static_cast<pid_t>(value);
}

Semaphore::Semaphore(const std::string &name, bool create, unsigned value)
    : name_(name), owner_(create),
      sem_(create ? sem_open(name.c_str(), O_CREAT | O_EXCL, 0600, value)
                  : sem_open(name.c_str(), 0)) {
    check(sem_ != SEM_FAILED, "sem_open");
}
Semaphore::~Semaphore() {
    sem_close(sem_);
    if (owner_) sem_unlink(name_.c_str());
}
void Semaphore::wait() {
    timespec until{};
    check(clock_gettime(CLOCK_REALTIME, &until) == 0, "clock_gettime");
    until.tv_sec += 5;
    while (sem_timedwait(sem_, &until) < 0) {
        if (errno == EINTR) continue;
        check(false, errno == ETIMEDOUT ? "Тайм-аут семафора (5 секунд)" : "sem_timedwait");
    }
}
void Semaphore::post() { check(sem_post(sem_) == 0, "sem_post"); }
