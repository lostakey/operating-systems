#pragma once

#include <semaphore.h>

#include <cstddef>
#include <cstdint>

#include "conn.h"

// Односторонний канал в разделяемой памяти: одно сообщение + два локальных
// (неименованных, sem_init с pshared=1) семафора:
//   empty - канал свободен (писатель ждёт его), full - сообщение готово (читатель ждёт его).
struct Channel {
    sem_t full;
    sem_t empty;
    uint32_t len;
    unsigned char data[kMaxMsg];
};

// Двусторонняя связь = два канала.
struct Duplex {
    Channel hostToClient;
    Channel clientToHost;
};

bool duplexInit(Duplex* d);
void duplexDestroy(Duplex* d);

// Все ожидания ограничены kConnTimeoutSec секундами.
bool channelWrite(Channel* c, const void* buf, size_t count);
bool channelRead(Channel* c, void* buf, size_t count);
