#pragma once
#include "conn.hpp"
#include "game.hpp"
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

class Session {
public:
    Session(pid_t host, pid_t client, std::function<void()> connected,
            std::function<void(int)> number, std::function<void()> ready,
            std::function<void(std::string)> ended);
    ~Session();
    void send(Packet packet);
    void stop();
private:
    void run();
    pid_t client_;
    Conn conn_;
    Semaphore request_;
    Semaphore response_;
    std::function<void()> connected_;
    std::function<void(int)> number_;
    std::function<void()> ready_;
    std::function<void(std::string)> ended_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Packet> commands_;
    bool stopping_ = false;
    std::thread thread_;
};
