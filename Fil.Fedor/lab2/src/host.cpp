#include "window.hpp"
#include <QApplication>
#include <csignal>
#include <iostream>
#include <sys/signalfd.h>

int main(int argc, char **argv) {
    try {
        sigset_t mask;
        sigemptyset(&mask);
        sigaddset(&mask, SIGUSR1);
        sigaddset(&mask, SIGTERM);
        sigaddset(&mask, SIGINT);
        check(sigprocmask(SIG_BLOCK, &mask, nullptr) == 0, "sigprocmask");
        signal(SIGPIPE, SIG_IGN);
        QApplication app(argc, argv);
        int fd = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
        check(fd >= 0, "signalfd");
        Window window(fd);
        window.show();
        return app.exec();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
