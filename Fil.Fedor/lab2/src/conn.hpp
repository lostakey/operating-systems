#pragma once
#include "ipc.hpp"
#include <vector>

struct ConnectionId { pid_t host; pid_t client; };

class Conn {
public:
    Conn(ConnectionId id, bool create);
    ~Conn();
    Conn(const Conn &) = delete;
    Conn &operator=(const Conn &) = delete;
    void Read(void *data, size_t size);
    void Write(const void *data, size_t size);
private:
    void prepare();
    void cleanup();
    int read_ = -1;
    int write_ = -1;
    int listener_ = -1;
    int remoteRead_ = -1;
    int remoteWrite_ = -1;
    std::vector<std::string> paths_;
};
