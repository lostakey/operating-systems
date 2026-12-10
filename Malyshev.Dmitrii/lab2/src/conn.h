#pragma once

#include <cstddef>

class Conn {
public:
    static const char* TypeName();
    static bool Prepare(int id);

    Conn(int id, bool create);
    Conn(const Conn&) = delete;
    Conn& operator=(const Conn&) = delete;
    ~Conn();

    bool ok() const;

    bool Read(void* buf, size_t count);
    bool Write(const void* buf, size_t count);

private:
    struct Impl;
    Impl* impl_;
};

constexpr int kConnTimeoutSec = 5;
constexpr size_t kMaxMsg = 256;
