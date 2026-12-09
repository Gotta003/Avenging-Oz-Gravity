//
// Created by gotta-franco on 12/4/26.
//
#include "game/view/text.hpp"

const char* text_of(CardType type) {
    switch (type) {
        case CardType::Attack: return "Attack";
        case CardType::Skill: return "Skill";
        case CardType::Power: return "Power";
        case CardType::Status: return "Status";
        case CardType::Curse: return "Curse";
    }
    return "?";
}

const char* text_of(EffectKind kind) {
    switch (kind) {
        case EffectKind::Hits: return "Hits";
        case EffectKind::GainBlock: return "GainBlock";
        case EffectKind::ApplyVulnerable: return "ApplyVulnerable";
        case EffectKind::Damage: return "Damage";
        case EffectKind::LoseHP: return "LoseHP";
        case EffectKind::GainStrength: return "GainStrength";
        case EffectKind::LoseStrength: return "LoseStrength";
        case EffectKind::DoubleBlock: return "DoubleBlock";
        case EffectKind::DoubleStrength: return "DoubleStrength";
        case EffectKind::GainEnergy: return "GainEnergy";
        case EffectKind::ApplyWeak: return "ApplyWeak";
        case EffectKind::Draw: return "Draw";
        case EffectKind::BlockDraw: return "BlockDraw";
        case EffectKind::RetainBlock: return "RetainBlock";
        case EffectKind::MaxBlock: return "MaxBlock";
        case EffectKind::AddToDrawTop: return "AddToDrawTop";
        case EffectKind::Exhaust: return "Exhaust";
        case EffectKind::ExhaustHand: return "ExhaustHand";
        case EffectKind::PickFromExhaust: return "PickFromExhaust";
        case EffectKind::PickFromDiscardToTop: return "PickFromDiscardToTop";
        case EffectKind::FromHandToTop: return "FromHandToTop";
        case EffectKind::DrawPlayNoCost: return "DrawPlayNoCost";
        case EffectKind::AttackReplay: return "AttackReplay";
        case EffectKind::Modify: return "Modify";
        case EffectKind::Cost: return "Cost";
        case EffectKind::AddToDiscardTop:      return "AddToDiscardTop";
        case EffectKind::Summon:               return "Summon";
        case EffectKind::Recruit:              return "Recruit";
        case EffectKind::GainAbility:          return "GainAbility";
        case EffectKind::LoseCoin:             return "LoseCoin";
        case EffectKind::Leave:                return "Leave";
        case EffectKind::EndCombat:            return "EndCombat";
        case EffectKind::EndTurn:              return "EndTurn";
        case EffectKind::SetMode:              return "SetMode";
        case EffectKind::Text:                 return "Text";
        case EffectKind::Area:                 return "Area";
        case EffectKind::ActLast:              return "ActLast";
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
        case Target::TargetedPlayer: return "TargetedPlayer";
        case Target::AnyRow: return "AnyRow";
        case Target::Attackers: return "Attackers";
        case Target::EnemyId: return "Enemy";
    }
    return "?";
}

const char* text_of(Source source) {
    switch (source) {
        case Source::None:         return "";
        case Source::X:            return "X";
        case Source::Block:        return "Block";
        case Source::Strength:     return "Strength";
        case Source::AttackInHand: return "AttackInHand";
        case Source::StrikeInHand: return "StrikeInHand";
        case Source::ExhaustPile:  return "ExhaustPile";
        case Source::Exhausted:    return "Exhausted";
        case Source::ForEachHit:   return "ForEachHit";
        case Source::Player:       return "Player";
    }
    return "?";
}

const char* text_of(Prefix prefix) {
    switch (prefix) {
        case Prefix::None:                return "";
        case Prefix::OnExhaust:           return "OnExhaust";
        case Prefix::StartOfTurn:         return "StartOfTurn";
        case Prefix::EndOfTurn:           return "EndOfTurn";
        case Prefix::OnStatusDraw:        return "OnStatusDraw";
        case Prefix::OnCurseDraw:         return "OnCurseDraw";
        case Prefix::OnBlockGain:         return "OnBlockGain";
        case Prefix::OnFirstAttackHpLoss: return "OnFirstAttackHpLoss";
        case Prefix::IfLostHP:            return "IfLostHP";
        case Prefix::IfKill:              return "IfKill";
        case Prefix::Dice:                return "Dice";
        case Prefix::OnDeath:             return "OnDeath";
        case Prefix::OnLeave:             return "OnLeave";
        case Prefix::OnSkillPlay:         return "OnSkillPlay";
        case Prefix::OnAttackPlay:        return "OnAttackPlay";
        case Prefix::OnAttackHpLoss:      return "OnAttackHpLoss";
        case Prefix::NoBlockAtStartTurn:  return "NoBlockAtStartTurn";
    }
    return "?";
}

std::string text_of(const Amount& amount) {
    std::string text;
    for (const AmountTerm& term : amount.terms) {
        if (!text.empty()) text += "+";
        if (term.source == Source::None) {
            text += std::to_string(term.factor);
        } else if (term.factor == 1) {
            text += text_of(term.source);
        } else {
            text += std::to_string(term.factor) + "x" + text_of(term.source);
        }
    }
    return text;
}

namespace {
    const char* target_phrase(Target target) {
        switch (target) {
            case Target::Self:           return "self";
            case Target::AnyPlayer:      return "a player";
            case Target::SingleEnemy:    return "an enemy";
            case Target::AllEnemies:     return "all enemies";
            case Target::AllPlayers:     return "all players";
            case Target::TargetedPlayer: return "the targeted player";
            case Target::AnyRow:         return "a row";
            case Target::Attackers:      return "the attackers";
            case Target::EnemyId:        return "the enemies with that id";
        }
        return "?";
    }
}

std::string describe_effect(const Effect& effect) {
    const std::string amount=text_of(effect.amount);
    const bool one=effect.amount.is_constant() && effect.amount.value()==1;
    std::string core;
    switch (effect.kind) {
        case EffectKind::Hits:
            core=amount+(one ? " hit to " : " hits to ")+target_phrase(effect.target);
            break;
        case EffectKind::GainBlock:
            core=(effect.target==Target::Self) ? amount+" Block" : amount+" Block to "+target_phrase(effect.target);
            break;
        case EffectKind::ApplyVulnerable:
            core=amount+" Vulnerable to "+target_phrase(effect.target);
            break;
        default: {
            core=text_of(effect.kind);
            if (!(effect.amount.is_constant() && effect.amount.value()==0)) {
                core+=" "+amount;
            }
            if (!effect.text.empty()) {
                core+=" "+effect.text;
            }
            if (effect.target!=Target::Self) {
                core+=" to "+std::string(target_phrase(effect.target));
            }
        }
    }
    std::string text;
    if (effect.prefix!=Prefix::None) {
        text+=text_of(effect.prefix);
        for (int face : effect.dice) {
            text+=std::to_string(face);
        }
        text+="> ";
    }
    if (!(effect.repeat.is_constant() && effect.repeat.value()==1)) {
        text+=text_of(effect.repeat)+"x ";
    }
    return text+core;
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