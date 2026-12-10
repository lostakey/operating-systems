#pragma once

#include <string>

// Лог в stderr: время, pid процесса, уровень, сообщение.
void logInfo(const std::string& msg);
void logError(const std::string& msg);
