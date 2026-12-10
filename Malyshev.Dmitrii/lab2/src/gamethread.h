#pragma once

#include <sys/types.h>

#include <condition_variable>
#include <mutex>

#include <QString>
#include <QThread>

class Conn;

// Поток с логикой игры (хост = волк). Читает числа козлёнка, считает ход, отвечает
// статусом. GUI получает прогресс только через сигналы, поэтому не блокируется.
class GameThread : public QThread {
    Q_OBJECT
public:
    GameThread(Conn& conn, pid_t child, int wolfTimeoutMs, QObject* parent = nullptr);

    void submitWolfNumber(int n);   // число, введённое пользователем (вызывается из GUI)
    void requestStop();             // окно закрыто - завершить игру
    bool failed() const { return failed_; }

signals:
    void status(const QString& text);                      // статусные сообщения
    void waitingForWolf(int round, int timeoutMs);         // можно вводить число волка
    void roundFinished(const QString& text);               // итоги хода
    void gameFinished(bool ok);

protected:
    void run() override;

private:
    bool waitWolfNumber(int& number, bool& manual);
    void reapChild();

    Conn& conn_;
    pid_t child_;
    int timeoutMs_;

    std::mutex mu_;
    std::condition_variable cv_;
    bool hasNumber_ = false;
    int number_ = 0;
    bool stop_ = false;
    bool failed_ = false;
};
