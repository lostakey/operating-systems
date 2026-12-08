#include "conn.hpp"
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

// Сокет передаёт независимому процессу только дескрипторы pipe.
static void descriptors(int socket, int *fds, bool sending) {
    char byte = 0;
    iovec data{&byte, 1};
    alignas(cmsghdr) char control[CMSG_SPACE(2 * sizeof(int))]{};
    msghdr message{};
    message.msg_iov = &data;
    message.msg_iovlen = 1;
    message.msg_control = control;
    message.msg_controllen = sizeof(control);
    if (sending) {
        auto *header = CMSG_FIRSTHDR(&message);
        header->cmsg_level = SOL_SOCKET;
        header->cmsg_type = SCM_RIGHTS;
        header->cmsg_len = CMSG_LEN(2 * sizeof(int));
        std::memcpy(CMSG_DATA(header), fds, 2 * sizeof(int));
    }
    auto until = deadline();
    ssize_t result;
    do {
        waitFd(socket, sending ? POLLOUT : POLLIN, until);
        result = sending ? sendmsg(socket, &message, MSG_NOSIGNAL)
                         : recvmsg(socket, &message, MSG_CMSG_CLOEXEC);
    } while (result < 0 && (errno == EINTR || errno == EAGAIN));
    check(result == 1, sending ? "sendmsg" : "recvmsg");
    if (!sending) {
        auto *header = CMSG_FIRSTHDR(&message);
        if (!header || header->cmsg_level != SOL_SOCKET || header->cmsg_type != SCM_RIGHTS ||
            header->cmsg_len != CMSG_LEN(2 * sizeof(int)))
            throw std::runtime_error("Не получены дескрипторы pipe");
        std::memcpy(fds, CMSG_DATA(header), 2 * sizeof(int));
    }
}

Conn::Conn(ConnectionId id, bool create) {
    auto path = "/tmp" + prefix(id.host, id.client) + ".pipe";
    try {
        if (create) {
            int fds[2];
            check(pipe2(fds, O_NONBLOCK | O_CLOEXEC) == 0, "pipe");
            read_ = fds[0]; remoteWrite_ = fds[1];
            check(pipe2(fds, O_NONBLOCK | O_CLOEXEC) == 0, "pipe");
            remoteRead_ = fds[0]; write_ = fds[1];
            paths_.push_back(path);
            listener_ = listenUnix(path);
        } else {
            int socket = connectUnix(path);
            int fds[2];
            try { descriptors(socket, fds, false); }
            catch (...) { close(socket); throw; }
            close(socket);
            read_ = fds[0]; write_ = fds[1];
        }
    } catch (...) { cleanup(); throw; }
}
void Conn::prepare() {
    if (remoteRead_ < 0) return;
    int socket = acceptUnix(listener_);
    int fds[]{remoteRead_, remoteWrite_};
    try { descriptors(socket, fds, true); }
    catch (...) { close(socket); throw; }
    close(socket);
    close(remoteRead_); remoteRead_ = -1;
    close(remoteWrite_); remoteWrite_ = -1;
}
