#include "goat.h"

#include <unistd.h>

#include <random>

#include "conn.h"
#include "log.h"
#include "protocol.h"

int runGoat(int hostId) {
    Conn conn(hostId, false);
    if (!conn.ok()) {
        logError(std::string("goat: cannot connect (") + Conn::TypeName() + ")");
        return 1;
    }
    logInfo(std::string("goat: connected via ") + Conn::TypeName());

    std::random_device rd;
    std::mt19937 rng(rd() ^ static_cast<unsigned>(getpid()));

    Msg join{kMsgJoin, static_cast<int32_t>(getpid())};
    if (!conn.Write(&join, sizeof(join))) {
        logError("goat: cannot send join message, stopping");
        return 2;
    }

    bool alive = true;
    while (true) {
        // живой бросает 1..100, мёртвый - 1..50
        std::uniform_int_distribution<int> dist(1, alive ? 100 : 50);
        Msg num{kMsgNumber, dist(rng)};
        if (!conn.Write(&num, sizeof(num))) {
            logError("goat: cannot send number, stopping");
            return 2;
        }
        Msg reply;
        if (!conn.Read(&reply, sizeof(reply)) || reply.type != kMsgStatus) {
            logError("goat: no answer from the wolf, stopping");
            return 2;
        }
        if (reply.value == kGameOver) {
            logInfo("goat: game over, exiting");
            return 0;
        }
        alive = (reply.value == kGoatAlive);
    }
}
