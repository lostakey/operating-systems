#include "conn.hpp"
#include <csignal>
#include <iostream>
#include <sys/wait.h>
#include <unistd.h>

int main() {
    signal(SIGPIPE, SIG_IGN);
    pid_t host = getpid();
    int start[2];
    if (pipe(start) < 0) return 1;
    pid_t child = fork();
    if (child < 0) return 1;
    try {
        if (child == 0) {
            close(start[1]);
            char byte;
            transfer(start[0], &byte, 1, false);
            close(start[0]);
            Conn conn({host, getpid()}, false);
            int value = 0;
            conn.Read(&value, sizeof(value));
            if (value != 42) return 1;
            value = 73;
            conn.Write(&value, sizeof(value));
            return 0;
        }
        close(start[0]);
        auto path = "/tmp" + prefix(host, child);
        {
            Conn conn({host, child}, true);
            char byte = 0;
            transfer(start[1], &byte, 1, true);
            close(start[1]);
            int value = 42;
            conn.Write(&value, sizeof(value));
            conn.Read(&value, sizeof(value));
            if (value != 73) throw std::runtime_error("Ошибка обмена");
        }
        int status = 0;
        check(waitpid(child, &status, 0) == child, "waitpid");
        if (!WIFEXITED(status) || WEXITSTATUS(status)) return 1;
        for (const auto &suffix : {".in", ".out", ".pipe", ".sock"})
            if (access((path + suffix).c_str(), F_OK) == 0)
                throw std::runtime_error("Файлы IPC не удалены");

        auto name = prefix(host) + "_test";
        {
            Semaphore creator(name, true);
            Semaphore peer(name, false);
            creator.post();
            peer.wait();
            auto begin = std::chrono::steady_clock::now();
            bool timeout = false;
            try { peer.wait(); } catch (const std::runtime_error &) { timeout = true; }
            auto elapsed = std::chrono::steady_clock::now() - begin;
            if (!timeout || elapsed < std::chrono::seconds(4) || elapsed > std::chrono::seconds(6))
                throw std::runtime_error("Ошибка тайм-аута семафора");
        }
        sem_t *removed = sem_open(name.c_str(), 0);
        if (removed != SEM_FAILED) { sem_close(removed); return 1; }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        if (child > 0) { kill(child, SIGKILL); waitpid(child, nullptr, 0); }
        return 1;
    }
}
