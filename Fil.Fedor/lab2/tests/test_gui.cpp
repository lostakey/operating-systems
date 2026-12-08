#include "window.hpp"
#include <QApplication>
#include <QElapsedTimer>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QTest>
#include <csignal>
#include <iostream>
#include <sys/signalfd.h>
#include <unistd.h>

static void require(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}
template<class Predicate> static void waitFor(Predicate predicate) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < 10000) QTest::qWait(10);
    require(predicate(), "Истёк срок ожидания GUI");
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    QString client = QString::fromLocal8Bit(argv[1]);
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGUSR1);
    sigprocmask(SIG_BLOCK, &mask, nullptr);
    signal(SIGPIPE, SIG_IGN);
    QApplication app(argc, argv);
    std::vector<std::unique_ptr<QProcess>> processes;
    try {
        {
            int fd = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
            check(fd >= 0, "signalfd");
            Window window(fd);
            window.show();
            auto *log = window.findChild<QPlainTextEdit *>();
            auto *input = window.findChild<QSpinBox *>();
            auto *button = window.findChild<QPushButton *>();
            QTest::qWait(100);
            require(!button->isEnabled() && !log->toPlainText().contains("Ход "),
                    "Игра началась без козлят");
            for (int i = 0; i < 3; ++i) {
                auto process = std::make_unique<QProcess>();
                process->start(client, {QString::number(getpid())});
                require(process->waitForStarted(), "Не запущен клиент");
                processes.push_back(std::move(process));
            }
            waitFor([&] { return log->toPlainText().count("присоединился") == 3; });
            waitFor([&] { return button->isEnabled(); });
            input->setValue(37);
            QTest::mouseClick(button, Qt::LeftButton);
            waitFor([&] { return log->toPlainText().contains("Спрятались:"); });
            require(log->toPlainText().contains("Ход 1. Волк: 37"), "Не принято число пользователя");
            require(log->toPlainText().contains("Попались:") && log->toPlainText().contains("Мертвы:"),
                    "Не показаны итоги хода");
            waitFor([&] { return button->isEnabled(); });
            input->setValue(100);
            QTest::mouseClick(button, Qt::LeftButton);
            waitFor([&] { return log->toPlainText().count("Спрятались:") == 2; });
            require(log->toPlainText().contains("Ход 2. Волк: 100"), "Не выполнен второй ход");
            window.close();
        }
        for (auto &process : processes) {
            if (process->state() != QProcess::NotRunning)
                require(process->waitForFinished(7000), "Клиент не завершился с хостом");
            require(process->exitStatus() == QProcess::NormalExit && process->exitCode() == 0,
                    process->readAllStandardError().constData());
            require(process->readAllStandardOutput().contains("Клиент завершился"),
                    "Клиент не получил завершение");
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        for (auto &process : processes) { process->kill(); process->waitForFinished(); }
        return 1;
    }
}
