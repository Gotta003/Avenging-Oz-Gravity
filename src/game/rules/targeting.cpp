//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/targeting.hpp"
#include "game/rules/board.hpp"
#include <cstddef>
namespace {
    bool is_alive(const Combatant& c) {
        return c.hp>0;
    }

    //Combatant at `index` or nullptr if the index is out of range or the combatant is dead
    template<typename Unit>
    Combatant* pick_living(std::vector<Unit>& units, int index) {
        if (index<0 || static_cast<std::size_t>(index)>=units.size()) {
            return nullptr;
        }
        Combatant& chosen=units[static_cast<std::size_t>(index)].combatant;
        return is_alive(chosen) ? &chosen : nullptr;
    }

    //Adds every living combatant to out in list order
    template<typename Unit>
    void add_all_living(std::vector<Unit>& units, std::vector<Combatant*>& out) {
        for (Unit& unit: units) {
            if (is_alive(unit.combatant)) {
                out.push_back(&unit.combatant);
            }
        }
    }
}

bool needs_target_choice(Target kind) {
    switch (kind) {
        case Target::AnyPlayer:
        case Target::SingleEnemy:
        case Target::AnyRow:
            return true;
        case Target::Self:
        case Target::AllEnemies:
        case Target::AllPlayers:
        case Target::TargetedPlayer:
        case Target::Attackers:
        case Target::EnemyId:
            return false;
    }
    return false;
}

std::vector<Combatant*> resolve_targets(
    Target kind,
    Combatant& self,
    std::vector<Player>& players,
    std::vector<Enemy>& enemies,
    int chosen_index
) {
    std::vector<Combatant*> result;
    switch (kind) {
        case Target::Self:
            result.push_back(&self);
            break;
        case Target::TargetedPlayer:
        case Target::AnyPlayer:
            if (Combatant* chosen=pick_living(players, chosen_index)) {
                result.push_back(chosen);
            }
            break;
        case Target::SingleEnemy:
            if (Combatant* chosen=pick_living(enemies, chosen_index)) {
                result.push_back(chosen);
            }
            break;
        case Target::AllEnemies:
            add_all_living(enemies, result);
            break;
        case Target::AllPlayers:
            add_all_living(players, result);
            break;
        case Target::AnyRow:
            if(chosen_index>=0 && static_cast<std::size_t>(chosen_index)<players.size()) {
                for(Enemy& enemy : enemies) {
                    if(is_active(enemy) && in_row(enemy, static_cast<std::size_t>(chosen_index))) {
                        result.push_back(&enemy.combatant);
                    }
                }
            }
            break;
        case Target::Attackers:
        case Target::EnemyId:
            break;
    }
    return result;
}