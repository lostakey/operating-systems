#include "game.hpp"
#include <iostream>
#include <stdexcept>

static void require(bool value) {
    if (!value) throw std::runtime_error("Ошибка проверки правил игры");
}
int main() {
    try {
        Game game;
        auto round = game.play(100, {{1, true, 30}});
        require(round.hidden == 1 && round.caught == 0 && round.dead == 0);
        round = game.play(100, {{1, true, 29}});
        require(round.caught == 1 && round.dead == 1 && !round.finished);
        round = game.play(50, {{1, false, 30}});
        require(round.goats[0].alive && round.dead == 0 && !round.finished);
        round = game.play(50, {{1, false, 29}});
        require(!round.goats[0].alive && !round.finished);
        round = game.play(100, {{1, false, 50}});
        require(round.finished);

        Game many;
        round = many.play(50, {{1, true, 15}, {2, true, 14}});
        require(round.hidden == 1 && round.caught == 1 && round.dead == 1);
        round = many.play(50, {{1, false, 40}, {2, false, 39}});
        require(round.goats[0].alive && !round.goats[1].alive);
        round = many.play(50, {{1, true, 27}, {2, true, 26}, {3, true, 50}});
        require(round.hidden == 2 && round.caught == 1);
        round = many.play(50, {{1, false, 44}, {2, false, 43}, {3, true, 50}});
        require(round.goats[0].alive && !round.goats[1].alive);
        require(!many.play(100, {}).finished);
        require(!many.play(100, {{1, true, 1}}).finished);
        require(!many.play(1, {{1, false, 1}}).finished);
        require(!many.play(100, {{1, true, 1}}).finished);
        for (auto goat : {Goat{1, true, 101}, Goat{1, false, 51}, Goat{1, true, 0}}) {
            bool failed = false;
            try { many.play(50, {goat}); }
            catch (const std::runtime_error &) { failed = true; }
            require(failed);
        }
        bool failed = false;
        try { many.play(0, {}); }
        catch (const std::runtime_error &) { failed = true; }
        require(failed);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
