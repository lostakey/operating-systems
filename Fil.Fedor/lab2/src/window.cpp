#include "window.hpp"
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSocketNotifier>
#include <QSpinBox>
#include <QVBoxLayout>
#include <cerrno>
#include <csignal>
#include <iostream>
#include <sys/signalfd.h>
#include <unistd.h>

Window::Window(int signalFd)
    : join_(prefix(getpid()) + "_join", true, 1), signalFd_(signalFd) {
    setWindowTitle("Волк и семеро козлят");
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(QString("PID хоста: %1").arg(getpid()), this));
    log_ = new QPlainTextEdit(this);
    log_->setReadOnly(true);
    layout->addWidget(log_);
    input_ = new QSpinBox(this);
    input_->setRange(1, 100);
    layout->addWidget(input_);
    throw_ = new QPushButton("Бросить", this);
    throw_->setEnabled(false);
    layout->addWidget(throw_);
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, [this] {
        turn(std::uniform_int_distribution<int>(1, 100)(random_));
    });
    connect(throw_, &QPushButton::clicked, this, [this] { turn(input_->value()); });
    notifier_ = new QSocketNotifier(signalFd_, QSocketNotifier::Read, this);
    connect(notifier_, &QSocketNotifier::activated, this, [this] { acceptClients(); });
    resize(650, 500);
    log(QString("Хост включился. PID: %1. Тип связи: %2").arg(getpid()).arg(TYPE_CODE));
}

Window::~Window() {
    timer_.stop();
    notifier_->setEnabled(false);
    for (auto &entry : clients_) entry.second.session->stop();
    clients_.clear();
    ::close(signalFd_);
}

void Window::log(const QString &text) {
    log_->appendPlainText(text);
    std::cout << text.toStdString() << std::endl;
}

void Window::acceptClients() {
    signalfd_siginfo info{};
    while (read(signalFd_, &info, sizeof(info)) == sizeof(info)) {
        if (info.ssi_signo == SIGTERM || info.ssi_signo == SIGINT) { close(); return; }
        int id = static_cast<int>(info.ssi_pid);
        if (finished_ || info.ssi_uid != getuid() || id <= 1 || clients_.count(id)) continue;
        try {
            auto connected = [this, id] {
                QMetaObject::invokeMethod(this, [this, id] {
                    auto it = clients_.find(id);
                    if (it == clients_.end()) return;
                    it->second.connected = it->second.ready = true;
                    game_ = Game{};
                    log(QString("Козлёнок %1 присоединился").arg(id));
                    schedule();
                }, Qt::QueuedConnection);
            };
            auto number = [this, id](int value) {
                QMetaObject::invokeMethod(this, [this, id, value] {
                    auto it = clients_.find(id);
                    if (it == clients_.end()) return;
                    it->second.number = value;
                    it->second.waiting = false;
                    complete();
                }, Qt::QueuedConnection);
            };
            auto ready = [this, id] {
                QMetaObject::invokeMethod(this, [this, id] {
                    auto it = clients_.find(id);
                    if (it == clients_.end()) return;
                    it->second.ready = true;
                    schedule();
                }, Qt::QueuedConnection);
            };
            auto ended = [this, id](std::string error) {
                QMetaObject::invokeMethod(this, [this, id, error] { disconnected(id, error); },
                                          Qt::QueuedConnection);
            };
            auto session = std::make_unique<Session>(getpid(), id, connected, number, ready, ended);
            clients_[id].session = std::move(session);
        } catch (const std::exception &error) { log(QString::fromUtf8(error.what())); }
    }
    if (errno != EAGAIN && errno != EINTR) log("Ошибка чтения сигнала");
}

void Window::schedule() {
    if (finished_ || round_ || timer_.isActive()) return;
    bool connected = false;
    for (const auto &entry : clients_) {
        if (!entry.second.connected) continue;
        connected = true;
        if (!entry.second.ready) return;
    }
    if (!connected) return;
    log("Введите число волка от 1 до 100. Через 3 секунды число выбирается случайно.");
    throw_->setEnabled(true);
    timer_.start(3000);
}

void Window::turn(int wolf) {
    timer_.stop();
    throw_->setEnabled(false);
    wolf_ = wolf;
    round_ = true;
    ++roundNumber_;
    log(QString("Ход %1. Волк: %2").arg(roundNumber_).arg(wolf));
    for (auto &entry : clients_) {
        auto &client = entry.second;
        client.inRound = client.connected && client.ready;
        if (!client.inRound) continue;
        client.ready = false;
        client.waiting = true;
        client.session->send({Kind::Turn, client.alive ? 1 : 0});
    }
    complete();
}

void Window::complete() {
    if (!round_) return;
    std::vector<Goat> goats;
    bool joinedDuringRound = false;
    for (const auto &entry : clients_) {
        const auto &client = entry.second;
        if (!client.inRound) {
            if (client.connected) joinedDuringRound = true;
            continue;
        }
        if (client.waiting) return;
        goats.push_back({entry.first, client.alive, client.number});
    }
    auto result = game_.play(wolf_, goats);
    if (joinedDuringRound) {
        game_ = Game{};
        result.finished = false;
    }
    for (const auto &goat : result.goats) {
        auto &client = clients_.at(goat.id);
        client.alive = goat.alive;
        client.inRound = false;
        client.session->send({Kind::Result, goat.alive ? 1 : 0});
        log(QString("Козлёнок %1: %2, %3").arg(goat.id).arg(goat.number)
            .arg(goat.alive ? "жив" : "мёртв"));
    }
    log(QString("Спрятались: %1. Попались: %2. Мертвы: %3.")
        .arg(result.hidden).arg(result.caught).arg(result.dead));
    round_ = false;
    if (result.finished) {
        finished_ = true;
        log("Игра завершилась: все козлята мертвы два хода подряд.");
        for (auto &entry : clients_) entry.second.session->stop();
    } else schedule();
}

void Window::disconnected(int id, const std::string &error) {
    clients_.erase(id);
    log(QString("Козлёнок %1 завершился%2").arg(id)
        .arg(error.empty() ? "" : ": " + QString::fromStdString(error)));
    if (clients_.empty()) {
        timer_.stop();
        throw_->setEnabled(false);
        game_ = Game{};
    }
    complete();
    schedule();
}
