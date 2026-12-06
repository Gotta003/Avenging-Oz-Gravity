//
// Created by gotta-franco on 12/4/26.
//
#include "game/view/text.hpp"

const char* text_of(CardType type) {
    switch (type) {
        case CardType::Attack: return "Attack";
        case CardType::Skill: return "Skill";
        case CardType::Power: return "Power";
    }
    return "?";
}

const char* text_of(EffectKind kind) {
    switch (kind) {
        case EffectKind::Hits: return "Hits";
        case EffectKind::GainBlock: return "GainBlock";
        case EffectKind::ApplyVulnerable: return "ApplyVulnerable";
    }
    return "?";
}

const char* text_of(Target target) {
    switch (target) {
        case Target::Self: return "Self";
        case Target::AnyPlayer: return "AnyPlayer";
        case Target::SingleEnemy: return "SingleEnemy";
        case Target::AllEnemies: return "AllEnemies";
        case Target::AllPlayers: return "AllPlayers";
    }
    return "?";
}

namespace {
    const char* target_phrase(Target target) {
        switch (target) {
            case Target::Self: return "self";
            case Target::AnyPlayer: return "a player";
            case Target::SingleEnemy: return "an enemy";
            case Target::AllEnemies: return "all enemies";
            case Target::AllPlayers: return "all players";
        }
        return "?";
    }
}

std::string describe_effect(const Effect& effect) {
    const std::string amount=std::to_string(effect.amount);
    switch (effect.kind) {
        case EffectKind::Hits:
            return amount + (effect.amount==1 ? " hit to " : " hits to ") + target_phrase(effect.target);
        case EffectKind::GainBlock:
            if (effect.target==Target::Self) {
                return amount+" Block";
            }
            return amount + " Block to " + target_phrase(effect.target);
        case EffectKind::ApplyVulnerable:
            return amount + " Vulnerable to " + target_phrase(effect.target);
    }
    return "?";
}

std::string describe_effects(const std::vector<Effect>& effects) {
    std::string text;
    for (std::size_t i=0; i<effects.size(); ++i) {
        if (i>0) {
            text+=", then ";
        }
        text+=describe_effect(effects[i]);
    }
    return text;
}