//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/play.hpp"
#include "game/model/card.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/targeting.hpp"
#include <cstddef>

PlayResult can_play(const Player& player, int hand_index) {
    const std::vector<CardInstance>& hand=player.deck.hand();
    if (hand_index<0 || static_cast<std::size_t>(hand_index)>=hand.size()) {
        return PlayResult::InvalidCard;
    }
    const CardVariant& variant=get_variant(hand[static_cast<std::size_t>(hand_index)]);
    if (variant.cost>player.energy) {
        return PlayResult::NotEnoughEnergy;
    }
    return PlayResult::Ok;
}

PlayResult play_card(
    Player& source,
    std::vector<Player>& players,
    std::vector<Enemy>& enemies,
    int hand_index,
    int target_index)
{
    const PlayResult playable=can_play(source, hand_index);
    if (playable!=PlayResult::Ok) {
        return playable;
    }
    const std::size_t index=static_cast<std::size_t>(hand_index);
    const CardVariant& variant=get_variant(source.deck.hand()[index]);
    //Check target BEFORE paying anything
    for (const Effect& effect : variant.effects) {
        if (!needs_target_choice(effect.target)) {
            continue;
        }
        if (target_index<0) {
            return PlayResult::MissingTarget;
        }
        if (resolve_targets(effect.target, source.combatant, players, enemies, target_index).empty()) {
            return PlayResult::InvalidTarget;
        }
    }
    source.energy-=variant.cost;
    const CardInstance played=source.deck.take_from_hand(index);
    apply_effects(variant.effects, source.combatant, players, enemies, target_index);
    source.deck.add_to_discard(played);
    return PlayResult::Ok;
}