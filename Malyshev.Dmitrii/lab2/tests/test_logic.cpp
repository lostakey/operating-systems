// Проверка правил игры (src/game_logic.cpp) без графики и без процессов.
#include <cstdio>
#include <vector>

#include "../src/game_logic.h"

static int failures = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("  [FAIL] %s (line %d)\n", #cond, __LINE__);       \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

int main() {
    {   // n = 1: порог "спрятался" = 70
        std::vector<Goat> g(1);
        g[0].number = 80;
        RoundStats st = playRound(10, g);          // разница 70 - ещё прячется
        CHECK(g[0].alive && g[0].hidden && st.hidden == 1 && st.caught == 0);
    }
    {
        std::vector<Goat> g(1);
        g[0].number = 81;
        RoundStats st = playRound(10, g);          // разница 71 - попался
        CHECK(!g[0].alive && g[0].caught && st.caught == 1 && st.dead == 1);
    }
    {   // мёртвый воскресает при разнице <= 20
        std::vector<Goat> g(1);
        g[0].alive = false;
        g[0].number = 30;
        RoundStats st = playRound(50, g);          // разница 20
        CHECK(g[0].alive && g[0].resurrected && st.resurrected == 1 && st.dead == 0);
    }
    {
        std::vector<Goat> g(1);
        g[0].alive = false;
        g[0].number = 29;
        RoundStats st = playRound(50, g);          // разница 21 - остаётся мёртвым
        CHECK(!g[0].alive && !g[0].resurrected && st.dead == 1);
    }
    {   // n = 7: порог 70/7 = 10 для живых и 20/7 ~ 2.86 для мёртвых
        std::vector<Goat> g(7);
        g[0].number = 60;                          // diff 10 -> спрятался
        g[1].number = 61;                          // diff 11 -> попался
        for (int i = 2; i < 5; ++i) g[i].number = 50;   // diff 0 -> спрятались
        g[5].alive = false; g[5].number = 47;      // diff 3 > 2.86 -> остаётся мёртвым
        g[6].alive = false; g[6].number = 48;      // diff 2 <= 2.86 -> воскресает
        RoundStats st = playRound(50, g);
        CHECK(st.hidden == 4 && st.caught == 1 && st.resurrected == 1);
        CHECK(st.dead == 2);                       // g[1] и g[5]
        CHECK(!allDead(g));
    }
    {   // допустимые диапазоны чисел
        Goat a; a.number = 100; CHECK(goatNumberValid(a));
        a.number = 101;         CHECK(!goatNumberValid(a));
        Goat d; d.alive = false; d.number = 50; CHECK(goatNumberValid(d));
        d.number = 51;           CHECK(!goatNumberValid(d));
        d.number = 0;            CHECK(!goatNumberValid(d));
    }
    {
        std::vector<Goat> g(2);
        g[0].alive = g[1].alive = false;
        CHECK(allDead(g));
        g[1].alive = true;
        CHECK(!allDead(g));
    }
    std::printf(failures ? "logic: FAILED\n" : "logic: OK\n");
    return failures ? 1 : 0;
}
