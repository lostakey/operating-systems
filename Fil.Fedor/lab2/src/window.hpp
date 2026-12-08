#pragma once
#include "session.hpp"
#include <QWidget>
#include <QTimer>
#include <map>
#include <memory>
#include <random>

class QPlainTextEdit;
class QSpinBox;
class QPushButton;
class QSocketNotifier;

class Window : public QWidget {
public:
    explicit Window(int signalFd);
    ~Window() override;
private:
    struct Client {
        std::unique_ptr<Session> session;
        bool connected = false;
        bool ready = false;
        bool alive = true;
        bool inRound = false;
        bool waiting = false;
        int number = 0;
    };
    void acceptClients();
    void schedule();
    void turn(int wolf);
    void complete();
    void disconnected(int id, const std::string &error);
    void log(const QString &text);
    std::map<int, Client> clients_;
    Semaphore join_;
    int signalFd_;
    QSocketNotifier *notifier_;
    QPlainTextEdit *log_;
    QSpinBox *input_;
    QPushButton *throw_;
    QTimer timer_;
    Game game_;
    std::mt19937 random_{std::random_device{}()};
    bool round_ = false;
    bool finished_ = false;
    int wolf_ = 0;
    int roundNumber_ = 0;
};
