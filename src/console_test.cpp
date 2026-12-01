#include "game/card.hpp"
#include "game/combatant.hpp"
#include "game/deck.hpp"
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
    check(bash.effects[1].kind == EffectKind::ApplyVulnerable && bash.effects[1].amount == 1,
          "Bash effect 2: 1 Vulnerable (after the hits)");

    CardInstance plain{CardId::Strike};
    CardInstance upgraded{CardId::Strike, true};
    check(&get_variant(plain) == &get_card_def(CardId::Strike).base,
          "get_variant returns base for a normal card");
    check(&get_variant(upgraded) == &get_card_def(CardId::Strike).upgraded,
          "get_variant returns upgraded for an upgraded card");

    std::cout << "\n=== Combatants ===\n";

    Player warrior = make_warrior();
    check(warrior.combatant.hp == 10 && warrior.combatant.max_hp == 10,
          "Warrior starts with 9/9 HP");
    check(warrior.energy == 3, "Warrior starts with 3 Energy");
    check(warrior.combatant.block == 0, "Warrior starts with 0 Block");
    check(warrior.combatant.strength == 0 && warrior.combatant.vulnerable == 0,
          "Warrior starts with no statuses");

    Enemy slime = make_enemy("Slime", 12);
    check(slime.name == "Slime", "Enemy keeps its name");
    check(slime.combatant.hp == 12 && slime.combatant.max_hp == 12,
          "Enemy starts with 12/12 HP");
    check(slime.combatant.block == 0 && slime.combatant.vulnerable == 0,
          "Enemy starts with no Block or statuses");

    warrior.combatant.hp -= 3;
    check(warrior.combatant.hp == 7 && slime.combatant.hp == 12,
          "Changing one combatant does not affect the other");

    std::cout << "\n=== Deck ===\n";

    auto count_id = [](const std::vector<CardInstance>& pile, CardId id) {
        int n = 0;
        for (const CardInstance& c : pile) {
            if (c.id == id) ++n;
        }
        return n;
    };
    auto order_of = [](const Deck& d) {
        std::vector<CardId> ids;
        for (const CardInstance& c : d.draw_pile()) ids.push_back(c.id);
        return ids;
    };

    // Starting deck contents
    Deck start = make_starting_deck();
    check(start.total_cards() == 10, "Starting deck has 10 cards");
    check(start.draw_pile().size() == 10 && start.hand().empty()
          && start.discard_pile().empty() && start.exhaust_pile().empty(),
          "All 10 cards start in the draw pile");
    check(count_id(start.draw_pile(), CardId::Strike) == 5, "5 Strike");
    check(count_id(start.draw_pile(), CardId::Defend) == 4, "4 Defend");
    check(count_id(start.draw_pile(), CardId::Bash) == 1, "1 Bash");

    // Seeded shuffle
    Deck a = make_starting_deck();
    Deck b = make_starting_deck();
    std::mt19937 rng_a(42), rng_b(42);
    a.shuffle_draw_pile(rng_a);
    b.shuffle_draw_pile(rng_b);
    check(order_of(a) == order_of(b), "Same seed gives the same order");
    bool some_seed_differs = false;
    for (unsigned seed = 1; seed <= 10; ++seed) {
        Deck c = make_starting_deck();
        std::mt19937 rng_c(seed);
        c.shuffle_draw_pile(rng_c);
        if (order_of(c) != order_of(a)) some_seed_differs = true;
    }
    check(some_seed_differs, "Different seeds give different orders");
    check(a.total_cards() == 10, "Shuffling keeps 10 cards");

    // A full draw / discard / reshuffle cycle
    std::mt19937 rng(42);
    Deck d = make_starting_deck();
    d.shuffle_draw_pile(rng);
    d.draw(5, rng);
    check(d.hand().size() == 5 && d.draw_pile().size() == 5 && d.discard_pile().empty(),
          "After drawing 5: hand 5, draw 5, discard 0");
    d.discard_hand();
    check(d.hand().empty() && d.discard_pile().size() == 5 && d.draw_pile().size() == 5,
          "After discarding the hand: hand 0, discard 5, draw 5");
    d.draw(5, rng);
    check(d.hand().size() == 5 && d.draw_pile().empty() && d.discard_pile().size() == 5,
          "Second draw: hand 5, draw 0, discard 5");
    d.discard_hand();
    check(d.discard_pile().size() == 10 && d.draw_pile().empty(),
          "Everything in the discard pile: discard 10, draw 0");
    d.draw(5, rng);
    check(d.hand().size() == 5 && d.draw_pile().size() == 5 && d.discard_pile().empty(),
          "Empty draw pile: discard reshuffled, hand 5, draw 5, discard 0");
    check(d.total_cards() == 10, "Total is still 10 after the cycle");

    // Reshuffle in the middle of a draw
    Deck e = make_starting_deck();
    e.shuffle_draw_pile(rng);
    e.draw(5, rng);
    e.discard_hand();
    e.draw(8, rng);   // 5 from the draw pile, reshuffle, 3 more
    check(e.hand().size() == 8 && e.draw_pile().size() == 2 && e.discard_pile().empty(),
          "Drawing 8 with 5 left: hand 8, draw 2, discard 0");
    check(e.total_cards() == 10, "Total is 10 after a mid-draw reshuffle");

    // Drawing more than exists
    Deck f = make_starting_deck();
    f.shuffle_draw_pile(rng);
    f.draw(20, rng);
    check(f.hand().size() == 10 && f.draw_pile().empty() && f.discard_pile().empty(),
          "Drawing 20 from 10 cards gives a hand of 10 and no crash");

    std::cout << "\n" << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}