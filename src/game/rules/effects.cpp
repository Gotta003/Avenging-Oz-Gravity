//
// Created by gotta-franco on 12/4/26.
//
#include "game/rules/effects.hpp"
#include "game/rules/rules.hpp"
#include "game/rules/targeting.hpp"

void apply_effect(const Effect& effect, Combatant& source, const std::vector<Combatant*>& targets) {
    for (Combatant* target: targets) {
        switch (effect.kind) {
            case EffectKind::Hits:
                resolve_attack(source, *target, effect.amount.value());
                break;
            case EffectKind::GainBlock:
                gain_block(*target, effect.amount.value());
                break;
            case EffectKind::ApplyVulnerable:
                apply_vulnerable(*target, effect.amount.value());
                break;
            case EffectKind::Damage:
            case EffectKind::LoseHP:
            case EffectKind::GainStrength:
            case EffectKind::LoseStrength:
            case EffectKind::DoubleBlock:
            case EffectKind::DoubleStrength:
            case EffectKind::GainEnergy:
            case EffectKind::ApplyWeak:
            case EffectKind::Draw:
            case EffectKind::BlockDraw:
            case EffectKind::RetainBlock:
            case EffectKind::MaxBlock:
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