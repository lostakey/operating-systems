#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>
#include <iostream>

#include <QApplication>

#include "conn.h"
#include "gamethread.h"
#include "goat.h"
#include "log.h"
#include "mainwindow.h"

namespace {
void usage(const char* prog) {
    std::cerr << "Usage: " << prog << " [--timeout-ms N] [--quit-on-end]\n"
              << "  --timeout-ms N  time given to the user to enter the wolf's number (default 3000)\n"
              << "  --quit-on-end   close the window automatically when the game is over (for tests)\n";
}
}

int main(int argc, char* argv[]) {
    int timeoutMs = 3000;
    bool quitOnEnd = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--quit-on-end") == 0) {
            quitOnEnd = true;
        } else if (std::strcmp(argv[i], "--timeout-ms") == 0 && i + 1 < argc) {
            timeoutMs = std::atoi(argv[++i]);
            if (timeoutMs <= 0) {
                usage(argv[0]);
                return 2;
            }
        } else {
            usage(argv[0]);
            return std::strcmp(argv[i], "--help") == 0 ? 0 : 2;
        }
    }

    const int hostId = static_cast<int>(getpid());
    logInfo(std::string("host: connection type = ") + Conn::TypeName());

    if (!Conn::Prepare(hostId)) {
        logError("host: cannot prepare the connection");
        return 1;
    }

    const pid_t child = fork();
    if (child < 0) {
        logError("host: fork failed");
        return 1;
    }
    if (child == 0) {
        const int rc = runGoat(hostId);
        _exit(rc);
    }

    Conn conn(hostId, true);
    if (!conn.ok()) {
        logError("host: cannot create the connection");
        kill(child, SIGKILL);
        waitpid(child, nullptr, 0);
        return 1;
    }

    QApplication app(argc, argv);
    GameThread game(conn, child, timeoutMs);
    MainWindow window(&game, QString::fromLatin1(Conn::TypeName()), quitOnEnd);
    window.show();
    game.start();

    app.exec();
    game.requestStop();
    game.wait();
    logInfo(game.failed() ? "host: finished with a connection error" : "host: finished");
    return game.failed() ? 1 : 0;
}
