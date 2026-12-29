//
// Created by Matteo Gottardelli on 20/12/26.
//
#include "game/rules/potions.hpp"
#include <algorithm>
#include "game/model/constants.hpp"
#include "game/model/game_data.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/events.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/relics.hpp"

namespace {
    bool runs_when_used(const Effect& effect) {
        return effect.prefix==Prefix::None || effect.prefix==Prefix::IfKill || effect.prefix==Prefix::IfLostHP;
    }
} //namespace

PotionResult use_potion(Player& source, std::vector<Player>& players, std::vector<Enemy>& enemies, std::size_t slot, int target_index, const Env& env) {
    const PotionResult usable=can_use_potion(source, players, slot, &env);
    if (usable!=PotionResult::Ok) {
        return usable;
    }
    const PotionData& potion=installed_potions()[source.potions[slot]];
    for (const Effect& effect : potion.effects) {
        if (!runs_when_used(effect) || !needs_target_choice(effect.target)) {
            continue;
        }
        if (target_index<0) {
            return PotionResult::MissingTarget;
        }
        if (resolve_targets(effect.target, source.combatant, players, enemies, target_index).empty()) {
            return PotionResult::InvalidTarget;
        }
    }
    source.potions.erase(source.potions.begin()+static_cast<std::ptrdiff_t>(slot));
    apply_effects(potion.effects, source.combatant, players, enemies, target_index, env);
    for (const Effect& effect : potion.effects) {
        if (effect.prefix==Prefix::EndOfTurn) {
            source.triggers.push_back(Trigger{effect, true});
        }
    }
    process_deaths(players, enemies, env);
    return PotionResult::Ok;
}

bool give_potion(Player &player, std::size_t potion) {
    if(has_relic_rule(player, EffectKind::NoPotions)) {
        return false;
    }
    if (player.potions.size()>=static_cast<std::size_t>(POTION_SLOTS)) {
        return false;
    }
    player.potions.push_back(potion);
    return true;
}

int award_potions(std::vector<Player> &players, int count, std::mt19937 &rng) {
    int lost=0;
    for (int i=0; i<count; ++i) {
        Player* best=nullptr;
        for (Player& player : players) {
            if (player.potions.size()>=static_cast<std::size_t>(POTION_SLOTS) || has_relic_rule(player, EffectKind::NoPotions)) {
                continue;
            }
            if (best==nullptr || player.potions.size()<best->potions.size()) {
                best=&player;
            }
        }
        if (best==nullptr || !give_random_potion(*best, rng)) {
            ++lost;
        }
    }
    return lost;
}

PotionResult can_use_potion(const Player &player, const std::vector<Player> &players, std::size_t slot, const Env* env) {
    if (slot>=player.potions.size()) {
        return PotionResult::InvalidSlot;
    }
    const PotionData& potion=installed_potions()[player.potions[slot]];
    if (is_passive_potion(potion)) {
        return PotionResult::Passive;
    }
    for(const Effect& effect : potion.effects) {
        if(effect.kind==EffectKind::ChangeDie && env && env->die && !die_is_open(*env)) {
            return PotionResult::ConditionNotMet;
        }
    }
    if (potion.condition==PotionCondition::NoMove) {
        for (const Player& other : players) {
            if (other.cards_played>0) {
                return PotionResult::ConditionNotMet;
            }
        }
    }
    return PotionResult::Ok;
}

bool is_passive_potion(const PotionData &potion) {
    for (const Effect& effect : potion.effects) {
        if (runs_when_used(effect)) {
            return false;
        }
    }
    return true;
}

bool give_random_potion(Player &player, std::mt19937 &rng) {
    const std::size_t count=installed_potions().size();
    if (count==0) {
        return false;
    }
    return give_potion(player, std::uniform_int_distribution<std::size_t>(0, count-1)(rng));
}

void save_fallen_players(std::vector<Player> &players, std::vector<Enemy> &enemies, const Env &env) {
    for (Player& player : players) {
        if (player.combatant.hp>0) {
            continue;
        }
        for (std::size_t slot=0; slot<player.potions.size(); ++slot) {
            const PotionData& potion=installed_potions()[player.potions[slot]];
            std::vector<Effect> saving;
            for (const Effect& effect : potion.effects) {
                if (effect.prefix==Prefix::OnDeath) {
                    Effect now=effect;
                    now.prefix=Prefix::None;
                    saving.push_back(now);
                }
            }
            if (saving.empty()) {
                continue;
            }
            player.potions.erase(player.potions.begin()+static_cast<std::ptrdiff_t>(slot));
            apply_effects(saving, player.combatant, players, enemies, -1, env);
            break;
        }
    }
}
