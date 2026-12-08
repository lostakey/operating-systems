#include "conn.hpp"

Conn::Conn(ConnectionId id, bool create) {
    auto path = "/tmp" + prefix(id.host, id.client) + ".sock";
    if (create) {
        paths_.push_back(path);
        listener_ = listenUnix(path);
    } else read_ = write_ = connectUnix(path);
}
void Conn::prepare() {
    if (read_ < 0) read_ = write_ = acceptUnix(listener_);
}
