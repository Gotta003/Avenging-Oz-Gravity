#pragma once
#include "game/card.hpp"
#include "game/combatant.hpp"
#include <vector>

bool needs_target_choice(Target kind);

std::vector<Combatant*> resolve_targets(
    Target kind,
    Combatant& self,
    std::vector<Player>& players,
    std::vector<Enemy>& enemies,
    int chosen_index
);