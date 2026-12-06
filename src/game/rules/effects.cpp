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
                resolve_attack(source, *target, effect.amount);
                break;
            case EffectKind::GainBlock:
                gain_block(*target, effect.amount);
                break;
            case EffectKind::ApplyVulnerable:
                apply_vulnerable(*target, effect.amount);
                break;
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