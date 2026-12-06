#pragma once
#include "game/model/combatant.hpp"
#include <vector>

enum class PlayResult {Ok, InvalidCard, NotEnoughEnergy, MissingTarget, InvalidTarget};

PlayResult can_play(const Player& player, int hand_index);

PlayResult play_card(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, int hand_index, int target_index);