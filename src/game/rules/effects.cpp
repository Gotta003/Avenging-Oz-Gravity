//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/effects.hpp"
#include "game/rules/rules.hpp"
#include "game/rules/targeting.hpp"

void apply_effect(const Effect& effect, Combatant& source, const std::vector<Combatant*>& targets) {
    if (effect.kind==EffectKind::Hits) {
        if (targets.empty()) {
            return;
        }
        const bool was_weak=source.weak>0;
        for (Combatant* target : targets) {
            resolve_attack(source, *target, effect.amount.value());
        }
        if (was_weak) {
            --source.weak;
        }
        return;
    }
    for (Combatant* target: targets) {
        switch (effect.kind) {
            case EffectKind::Hits:
                break;
            case EffectKind::Damage:
                take_damage(*target, effect.amount.value());
                break;
            case EffectKind::GainBlock:
                gain_block(*target, effect.amount.value());
                break;
            case EffectKind::ApplyVulnerable:
                apply_vulnerable(*target, effect.amount.value());
                break;
            case EffectKind::ApplyWeak:
                apply_weak(*target, effect.amount.value());
                break;
            case EffectKind::LoseHP:
                lose_hp(*target, effect.amount.value());
                break;
            case EffectKind::GainStrength:
                gain_strength(*target, effect.amount.value());
                break;
            case EffectKind::LoseStrength:
                lose_strength(*target, effect.amount.value());
                break;
            case EffectKind::DoubleBlock:
                double_block(*target);
                break;
            case EffectKind::DoubleStrength:
                double_strength(*target);
                break;
            case EffectKind::MaxBlock:
                break;
            case EffectKind::GainEnergy:
            case EffectKind::Draw:
            case EffectKind::BlockDraw:
            case EffectKind::RetainBlock:
            case EffectKind::AddToDrawTop:
            case EffectKind::Exhaust:
            case EffectKind::ExhaustHand:
            case EffectKind::PickFromExhaust:
            case EffectKind::PickFromDiscardToTop:
            case EffectKind::FromHandToTop:
            case EffectKind::DrawPlayNoCost:
            case EffectKind::AttackReplay:
            case EffectKind::Modify:
            case EffectKind::Cost:
            case EffectKind::AddToDiscardTop:
            case EffectKind::Summon:
            case EffectKind::Recruit:
            case EffectKind::GainAbility:
            case EffectKind::LoseCoin:
            case EffectKind::Leave:
            case EffectKind::EndCombat:
            case EffectKind::EndTurn:
            case EffectKind::SetMode:
            case EffectKind::Text:
            case EffectKind::Area:
            case EffectKind::ActLast:
                break;  // TODO
        }
    }
}

void apply_effects(
    const std::vector<Effect>& effects,
    Combatant& source,
    std::vector<Player>& players,
    std::vector<Enemy>& enemies,
    int chosen_index) {
    for (const Effect& effect : effects) {
        std::vector<Combatant*> targets=resolve_targets(effect.target, source, players, enemies, chosen_index);
        apply_effect(effect, source, targets);
    }
}