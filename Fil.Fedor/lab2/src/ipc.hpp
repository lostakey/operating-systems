#pragma once

#include <chrono>
#include <semaphore.h>
#include <stdexcept>
#include <string>
#include <sys/types.h>

using Deadline = std::chrono::steady_clock::time_point;
Deadline deadline();
void check(bool success, const char *operation);
void waitFd(int fd, short events, Deadline until);
void transfer(int fd, void *data, size_t size, bool writing);
std::string prefix(pid_t host, pid_t client = 0);
int listenUnix(const std::string &path);
int connectUnix(const std::string &path);
int acceptUnix(int listener);
pid_t parsePid(const char *text);

class Semaphore {
public:
    Semaphore(const std::string &name, bool create, unsigned value = 0);
    ~Semaphore();
    Semaphore(const Semaphore &) = delete;
    Semaphore &operator=(const Semaphore &) = delete;
    void wait();
    void post();
private:
    std::string name_;
    bool owner_;
    sem_t *sem_;
};
