#include "conn.hpp"
#include <fcntl.h>
#include <sys/stat.h>

Conn::Conn(ConnectionId id, bool create) {
    auto base = "/tmp" + prefix(id.host, id.client);
    auto request = base + ".in";
    auto response = base + ".out";
    try {
        if (create) {
            check(mkfifo(request.c_str(), 0600) == 0, "mkfifo");
            paths_.push_back(request);
            check(mkfifo(response.c_str(), 0600) == 0, "mkfifo");
            paths_.push_back(response);
        }
        read_ = open((create ? request : response).c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        check(read_ >= 0, "open fifo");
        write_ = open((create ? response : request).c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        check(write_ >= 0, "open fifo");
    } catch (...) { cleanup(); throw; }
}
void Conn::prepare() {}
