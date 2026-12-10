#include "log.h"

#include <unistd.h>

#include <cstdio>
#include <ctime>

static void writeLog(const char* level, const std::string& msg) {
    char stamp[32];
    const time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tmv);

    const std::string line =
        std::string("[") + stamp + "] [pid " + std::to_string(getpid()) + "] " + level + ": " + msg + "\n";
    fputs(line.c_str(), stderr);  // одной записью, чтобы строки процессов не перемешивались
}

void logInfo(const std::string& msg) { writeLog("INFO", msg); }
void logError(const std::string& msg) { writeLog("ERROR", msg); }
