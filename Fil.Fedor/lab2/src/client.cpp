#include "conn.hpp"
#include "game.hpp"
#include <csignal>
#include <iostream>
#include <random>
#include <unistd.h>

int main(int argc, char **argv) {
    try {
        if (argc != 2) throw std::runtime_error("Запуск: client_" TYPE_CODE " PID_хоста");
        pid_t host = parsePid(argv[1]);
        sigset_t mask;
        sigemptyset(&mask);
        sigaddset(&mask, SIGUSR2);
        check(sigprocmask(SIG_BLOCK, &mask, nullptr) == 0, "sigprocmask");
        signal(SIGPIPE, SIG_IGN);
        Semaphore join(prefix(host) + "_join", false);
        join.wait();
        try {
            check(kill(host, SIGUSR1) == 0, "kill SIGUSR1");
            timespec timeout{5, 0};
            siginfo_t info{};
            int result = sigtimedwait(&mask, &info, &timeout);
            check(result == SIGUSR2, "Знакомство: ожидание сигнала (5 секунд)");
            if (info.si_pid != host) throw std::runtime_error("Ответ получен от другого хоста");
        } catch (...) { join.post(); throw; }
        join.post();
        Conn conn({host, getpid()}, false);
        Semaphore request(prefix(host, getpid()) + "_request", false);
        Semaphore response(prefix(host, getpid()) + "_response", false);
        std::mt19937 random(std::random_device{}());
        bool started = false;
        bool awaitingResult = false;
        for (;;) {
            response.wait();
            Packet packet{};
            conn.Read(&packet, sizeof(packet));
            if (packet.kind == Kind::Finish) {
                std::cout << "Клиент завершился" << std::endl;
                return 0;
            }
            if (packet.kind == Kind::Ready && !started) {
                started = true;
                std::cout << "Клиент присоединился" << std::endl;
            } else if (packet.kind == Kind::Turn && started && !awaitingResult &&
                       (packet.value == 0 || packet.value == 1)) {
                int number = std::uniform_int_distribution<int>(1, packet.value ? 100 : 50)(random);
                Packet answer{Kind::Number, number};
                conn.Write(&answer, sizeof(answer));
                request.post();
                awaitingResult = true;
                std::cout << "Число козлёнка: " << number << std::endl;
            } else if (packet.kind == Kind::Result && awaitingResult &&
                       (packet.value == 0 || packet.value == 1)) {
                awaitingResult = false;
                std::cout << (packet.value ? "Жив" : "Мёртв") << std::endl;
            } else throw std::runtime_error("Неверное сообщение хоста");
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
