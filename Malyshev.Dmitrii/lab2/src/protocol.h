#pragma once

#include <cstdint>

// Сообщения между волком (хост) и козлёнком (клиент).
enum MsgType : int32_t {
    kMsgJoin = 1,     // козлёнок -> волк: value = pid козлёнка (знакомство)
    kMsgNumber = 2,   // козлёнок -> волк: value = выброшенное число
    kMsgStatus = 3    // волк -> козлёнок: value = GoatStatus
};

enum GoatStatus : int32_t {
    kGoatAlive = 0,
    kGoatDead = 1,
    kGameOver = 2     // игра окончена, козлёнок должен завершиться
};

struct Msg {
    int32_t type;
    int32_t value;
};
