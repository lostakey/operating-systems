#pragma once

#include <vector>

// Правила игры "Волк и семеро козлят" (без графики и без межпроцессного обмена).
struct Goat {
    bool alive = true;   // состояние на начало хода, затем - после хода
    int number = 0;      // число, выброшенное козлёнком в этом ходу

    // Что произошло с козлёнком в последнем ходу.
    bool hidden = false;       // был жив и спрятался
    bool caught = false;       // был жив, но попался (теперь мёртв)
    bool resurrected = false;  // был мёртв и воскрес
};

struct RoundStats {
    int hidden = 0;        // спрятались
    int caught = 0;        // попались в этом ходу
    int resurrected = 0;   // воскресли в этом ходу
    int dead = 0;          // мёртвых после хода
};

// Допустимый диапазон числа козлёнка: живой 1..100, мёртвый 1..50.
bool goatNumberValid(const Goat& g);

// Один ход: у каждого козлёнка уже заполнено number. Живой спрятался, если его число
// отличается от числа волка не более чем на 70/n, иначе он попался и мёртв. Мёртвый
// воскресает, если разница не более 20/n (n - количество козлят).
RoundStats playRound(int wolfNumber, std::vector<Goat>& goats);

bool allDead(const std::vector<Goat>& goats);
