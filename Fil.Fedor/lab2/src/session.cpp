#include "session.hpp"
#include <csignal>

Session::Session(pid_t host, pid_t client, std::function<void()> connected,
                 std::function<void(int)> number, std::function<void()> ready,
                 std::function<void(std::string)> ended)
    : client_(client), conn_({host, client}, true),
      request_(prefix(host, client) + "_request", true),
      response_(prefix(host, client) + "_response", true),
      connected_(std::move(connected)), number_(std::move(number)),
      ready_(std::move(ready)), ended_(std::move(ended)),
      thread_(&Session::run, this) {}

Session::~Session() { stop(); thread_.join(); }

void Session::send(Packet packet) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopping_) return;
    commands_.push_back(packet);
    changed_.notify_one();
}
void Session::stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopping_) return;
    stopping_ = true;
    commands_.push_back({Kind::Finish, 0});
    changed_.notify_one();
}

void Session::run() {
    try {
        check(kill(client_, SIGUSR2) == 0, "kill SIGUSR2");
        Packet initial{Kind::Ready, 1};
        conn_.Write(&initial, sizeof(initial));
        response_.post();
        connected_();
        for (;;) {
            Packet packet;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                // Запланированное ожидание хода и ввода пользователя.
                changed_.wait(lock, [this] { return !commands_.empty(); });
                packet = commands_.front();
                commands_.pop_front();
            }
            conn_.Write(&packet, sizeof(packet));
            response_.post();
            if (packet.kind == Kind::Finish) break;
            if (packet.kind == Kind::Turn) {
                request_.wait();
                Packet answer{};
                conn_.Read(&answer, sizeof(answer));
                if (answer.kind != Kind::Number || answer.value < 1 ||
                    answer.value > (packet.value ? 100 : 50))
                    throw std::runtime_error("Неверное число козлёнка");
                number_(answer.value);
            } else if (packet.kind == Kind::Result) ready_();
        }
        ended_("");
    } catch (const std::exception &error) { ended_(error.what()); }
}
