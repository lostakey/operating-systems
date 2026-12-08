#pragma once
#include <vector>

enum class Kind { Ready, Turn, Number, Result, Finish };
struct Packet { Kind kind; int value; };
struct Goat { int id; bool alive; int number; };
struct Round {
    std::vector<Goat> goats;
    int hidden = 0;
    int caught = 0;
    int dead = 0;
    bool finished = false;
};
class Game {
public:
    Round play(int wolf, const std::vector<Goat> &goats);
private:
    int deadRounds_ = 0;
};
