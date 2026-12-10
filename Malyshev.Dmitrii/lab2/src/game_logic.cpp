#include "game_logic.h"

#include <cstdlib>

bool goatNumberValid(const Goat& g) {
    return g.number >= 1 && g.number <= (g.alive ? 100 : 50);
}

RoundStats playRound(int wolfNumber, std::vector<Goat>& goats) {
    RoundStats st;
    const double n = static_cast<double>(goats.size());
    for (Goat& g : goats) {
        g.hidden = g.caught = g.resurrected = false;
        const int diff = std::abs(g.number - wolfNumber);
        if (g.alive) {
            if (diff <= 70.0 / n) {
                g.hidden = true;
                ++st.hidden;
            } else {
                g.alive = false;
                g.caught = true;
                ++st.caught;
            }
        } else if (diff <= 20.0 / n) {
            g.alive = true;
            g.resurrected = true;
            ++st.resurrected;
        }
        if (!g.alive) ++st.dead;
    }
    return st;
}

bool allDead(const std::vector<Goat>& goats) {
    for (const Goat& g : goats)
        if (g.alive) return false;
    return !goats.empty();
}
