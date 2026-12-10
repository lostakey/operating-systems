#include "gamethread.h"

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <random>
#include <vector>

#include "conn.h"
#include "game_logic.h"
#include "log.h"
#include "protocol.h"

GameThread::GameThread(Conn& conn, pid_t child, int wolfTimeoutMs, QObject* parent)
    : QThread(parent), conn_(conn), child_(child), timeoutMs_(wolfTimeoutMs) {}

void GameThread::submitWolfNumber(int n) {
    std::lock_guard<std::mutex> lk(mu_);
    number_ = n;
    hasNumber_ = true;
    cv_.notify_all();
}

void GameThread::requestStop() {
    std::lock_guard<std::mutex> lk(mu_);
    stop_ = true;
    cv_.notify_all();
}

// Ждёт число волка от пользователя; если за timeoutMs_ (3 с) оно не введено - выбирает случайно.
// false - запрошена остановка.
bool GameThread::waitWolfNumber(int& number, bool& manual) {
    std::unique_lock<std::mutex> lk(mu_);
    cv_.wait_for(lk, std::chrono::milliseconds(timeoutMs_), [this] { return hasNumber_ || stop_; });
    if (stop_) return false;
    if (hasNumber_) {
        number = number_;
        manual = true;
    } else {
        static thread_local std::mt19937 rng{std::random_device{}()};
        number = std::uniform_int_distribution<int>(1, 100)(rng);
        manual = false;
    }
    return true;
}

// Дожидается завершения процесса-козлёнка (до 3 с), иначе убивает его.
void GameThread::reapChild() {
    for (int i = 0; i < 60; ++i) {
        int st = 0;
        const pid_t r = waitpid(child_, &st, WNOHANG);
        if (r == child_) {
            if (WIFEXITED(st))
                emit status(QStringLiteral("Козлёнок завершился (код %1)").arg(WEXITSTATUS(st)));
            else
                emit status(QStringLiteral("Козлёнок завершён сигналом %1").arg(WTERMSIG(st)));
            return;
        }
        if (r < 0) return;   // уже собран
        usleep(50 * 1000);
    }
    logError("goat did not exit in time, killing it");
    kill(child_, SIGKILL);
    waitpid(child_, nullptr, 0);
    emit status(QStringLiteral("Козлёнок не завершился сам и был остановлен принудительно"));
}

void GameThread::run() {
    auto fail = [this](const QString& why) {
        failed_ = true;
        logError(why.toStdString());
        emit status(why);
    };

    emit status(QStringLiteral("Ожидание козлёнка... (способ связи: %1)").arg(Conn::TypeName()));

    // До подключения козлёнка ничего не происходит.
    Msg join;
    if (!conn_.Read(&join, sizeof(join)) || join.type != kMsgJoin) {
        fail(QStringLiteral("Козлёнок не подключился: связь прервана"));
        reapChild();
        emit gameFinished(false);
        return;
    }
    emit status(QStringLiteral("Козлёнок подключился (pid %1)").arg(join.value));
    logInfo("wolf: goat joined, pid " + std::to_string(join.value));

    std::vector<Goat> goats(1);   // конфигурация "один к одному": n = 1
    int deadStreak = 0;
    bool finishedNormally = false;

    for (int round = 1;; ++round) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            hasNumber_ = false;   // число, введённое "впрок", не засчитывается
        }
        emit waitingForWolf(round, timeoutMs_);

        int wolf = 0;
        bool manual = false;
        if (!waitWolfNumber(wolf, manual)) {   // окно закрыто
            Msg bye{kMsgStatus, kGameOver};
            conn_.Write(&bye, sizeof(bye));
            emit status(QStringLiteral("Игра прервана пользователем"));
            break;
        }
        if (!manual) emit status(QStringLiteral("Ход %1: число не введено за отведённое время, выбрано случайно").arg(round));

        Msg num;
        if (!conn_.Read(&num, sizeof(num)) || num.type != kMsgNumber) {
            fail(QStringLiteral("Связь с козлёнком прервана: он не ответил за %1 с").arg(kConnTimeoutSec));
            break;
        }
        goats[0].number = num.value;
        if (!goatNumberValid(goats[0])) {
            fail(QStringLiteral("Козлёнок прислал недопустимое число %1").arg(num.value));
            break;
        }

        const bool wasAlive = goats[0].alive;
        const RoundStats st = playRound(wolf, goats);
        deadStreak = allDead(goats) ? deadStreak + 1 : 0;
        const bool over = deadStreak >= 2;

        Msg reply{kMsgStatus, over ? kGameOver : (goats[0].alive ? kGoatAlive : kGoatDead)};
        if (!conn_.Write(&reply, sizeof(reply))) {
            fail(QStringLiteral("Связь с козлёнком прервана: не удалось отправить ему статус"));
            break;
        }

        QString what;
        if (goats[0].hidden) what = QStringLiteral("спрятался");
        else if (goats[0].caught) what = QStringLiteral("попался");
        else if (goats[0].resurrected) what = QStringLiteral("воскрес");
        else what = QStringLiteral("остался мёртвым");
        const QString roundText =
            QStringLiteral("Ход %1: волк - %2, козлёнок (%3) - %4: %5. Спрятались: %6, попались: %7, мёртвых: %8")
                .arg(round).arg(wolf).arg(wasAlive ? QStringLiteral("жив") : QStringLiteral("мёртв"))
                .arg(num.value).arg(what).arg(st.hidden).arg(st.caught).arg(st.dead);
        logInfo(roundText.toStdString());
        emit roundFinished(roundText);

        if (over) {
            emit status(QStringLiteral("Игра окончена: два хода подряд все козлята мертвы"));
            finishedNormally = true;
            break;
        }
    }

    reapChild();
    emit gameFinished(finishedNormally || !failed_);
}
