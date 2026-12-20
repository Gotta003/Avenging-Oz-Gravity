#pragma once
#include "game/model/combatant.hpp"
#include "game/model/effect.hpp"

struct AmountContext {
    const Player* player= nullptr;
    const Combatant* source= nullptr;
    int players=1;
    int x=0;
    int hits=0;
    int exhausted=0;
};

int evaluate(const Amount& amount, const AmountContext& context);
bool uses_strength(const Amount& amount);