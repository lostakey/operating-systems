#include "game.hpp"
#include <cstdlib>
#include <stdexcept>

Round Game::play(int wolf, const std::vector<Goat> &goats) {
    if (wolf < 1 || wolf > 100) throw std::runtime_error("Число волка должно быть от 1 до 100");
    Round result;
    result.goats = goats;
    for (auto &goat : result.goats) {
        if (goat.number < 1 || goat.number > (goat.alive ? 100 : 50))
            throw std::runtime_error("Неверное число козлёнка");
        auto distance = static_cast<long long>(std::abs(wolf - goat.number)) * goats.size();
        if (goat.alive) {
            goat.alive = distance <= 70;
            if (goat.alive) ++result.hidden;
            else ++result.caught;
        } else goat.alive = distance <= 20;
        if (!goat.alive) ++result.dead;
    }
    if (!goats.empty() && static_cast<size_t>(result.dead) == goats.size()) ++deadRounds_;
    else deadRounds_ = 0;
    result.finished = deadRounds_ >= 2;
    return result;
}
