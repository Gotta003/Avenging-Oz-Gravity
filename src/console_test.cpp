#include "game/card.hpp"
#include <iostream>

// ---- enum to text (an enum class can't be printed directly) ----
const char* name_of(CardType t) {
    switch (t) {
        case CardType::Attack: return "Attack";
        case CardType::Skill:  return "Skill";
        case CardType::Power:  return "Power";
    }
    return "?";
}

const char* name_of(EffectKind k) {
    switch (k) {
        case EffectKind::Hits:            return "Hits";
        case EffectKind::GainBlock:       return "GainBlock";
        case EffectKind::ApplyVulnerable: return "ApplyVulnerable";
    }
    return "?";
}

const char* name_of(Target t) {
    switch (t) {
        case Target::Self:        return "Self";
        case Target::AnyPlayer:   return "AnyPlayer";
        case Target::SingleEnemy: return "SingleEnemy";
        case Target::AllEnemies:  return "AllEnemies";
    }
    return "?";
}

// ---- printing ----
void print_variant(const char* label, const CardVariant& v) {
    std::cout << "  " << label << " (cost " << v.cost << "):\n";
    for (const Effect& e : v.effects) {
        std::cout << "    " << name_of(e.kind) << " " << e.amount
                  << " -> " << name_of(e.target) << "\n";
    }
}

void print_card(CardId id) {
    const CardDef& def = get_card_def(id);
    std::cout << def.name << " [" << name_of(def.type) << "]\n";
    print_variant("base", def.base);
    print_variant("upgraded", def.upgraded);
}

// ---- tiny test helper ----
int failures = 0;

void check(bool condition, const char* description) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << description << "\n";
    if (!condition) ++failures;
}

int main() {
    std::cout << "=== Card table ===\n";
    for (CardId id : {CardId::Strike, CardId::Defend, CardId::Bash}) {
        print_card(id);
    }

    std::cout << "\n=== Checks ===\n";

    const CardVariant& strike = get_card_def(CardId::Strike).base;
    check(strike.cost == 1, "Strike costs 1");
    check(strike.effects.size() == 1, "Strike has 1 effect");
    check(strike.effects[0].kind == EffectKind::Hits && strike.effects[0].amount == 1,
          "Strike: 1 hit");

    const CardVariant& defend = get_card_def(CardId::Defend).base;
    check(defend.cost == 1, "Defend costs 1");
    check(defend.effects.size() == 1, "Defend has 1 effect");
    check(defend.effects[0].kind == EffectKind::GainBlock && defend.effects[0].amount == 1
          && defend.effects[0].target == Target::Self,
          "Defend: 1 Block on self");

    const CardVariant& bash = get_card_def(CardId::Bash).base;
    check(bash.cost == 2, "Bash costs 2");
    check(bash.effects.size() == 2, "Bash has 2 effects");
    check(bash.effects[0].kind == EffectKind::Hits && bash.effects[0].amount == 2,
          "Bash effect 1: 2 hits");
    check(bash.effects[1].kind == EffectKind::ApplyVulnerable && bash.effects[1].amount == 2,
          "Bash effect 2: 2 Vulnerable (after the hits)");

    CardInstance plain{CardId::Strike};
    CardInstance upgraded{CardId::Strike, true};
    check(&get_variant(plain) == &get_card_def(CardId::Strike).base,
          "get_variant returns base for a normal card");
    check(&get_variant(upgraded) == &get_card_def(CardId::Strike).upgraded,
          "get_variant returns upgraded for an upgraded card");

    std::cout << "\n" << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}