#include "conn.hpp"
#include <unistd.h>

void Conn::cleanup() {
    if (read_ >= 0) close(read_);
    if (write_ >= 0 && write_ != read_) close(write_);
    if (listener_ >= 0) close(listener_);
    if (remoteRead_ >= 0) close(remoteRead_);
    if (remoteWrite_ >= 0) close(remoteWrite_);
    for (const auto &path : paths_) unlink(path.c_str());
}
Conn::~Conn() { cleanup(); }
void Conn::Read(void *data, size_t size) { prepare(); transfer(read_, data, size, false); }
void Conn::Write(const void *data, size_t size) {
    prepare();
    transfer(write_, const_cast<void *>(data), size, true);
}
