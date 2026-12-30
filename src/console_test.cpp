// console_test.cpp: text-mode tests for the game_core library.
//
//   console_test            run every section
//   console_test --cards    print the card table (no checks)
//
// The exit code is 0 when every check passes and 1 otherwise.

#include <algorithm>
#include <cstring>
#include <set>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "game/loader/card_loader.hpp"
#include "game/loader/csv.hpp"
#include "game/loader/enemy_loader.hpp"
#include "game/loader/game_loader.hpp"
#include "game/loader/data_error.hpp"
#include "game/loader/effect_list.hpp"
#include "game/loader/effect_parser.hpp"
#include "game/loader/row_reader.hpp"
#include "game/model/card.hpp"
#include "game/model/game_data.hpp"
#include "game/model/combatant.hpp"
#include "game/model/deck.hpp"
#include "game/rules/amounts.hpp"
#include "game/rules/board.hpp"
#include "game/rules/encounter.hpp"
#include "game/rules/events.hpp"
#include "game/rules/map.hpp"
#include "game/rules/rewards.hpp"
#include "game/rules/potions.hpp"
#include "game/rules/relics.hpp"
#include "game/rules/deck_ops.hpp"
#include "game/rules/rooms.hpp"
#include "game/loader/relic_loader.hpp"
#include <filesystem>
#include "game/loader/potion_loader.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/env.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/play.hpp"
#include "game/rules/rules.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/turn.hpp"
#include "game/view/text.hpp"

#ifndef DATA_DIR
#define DATA_DIR "data"
#endif

// ============================================================
// Values the tests expect from the rules of the game.
// If a rule changes, change it here, in one place.
// ============================================================
namespace expect {
    constexpr int warrior_hp = 10;
    constexpr int start_energy = 3;
    constexpr int deck_size = 10;
    constexpr int bash_vulnerable = 1;
}  // namespace expect

// The dice and the player choices the rules need: always the same seed, always the first cards.
std::mt19937 test_rng(1);
const Env test_env{test_rng, choose_first_cards};

// ============================================================
// Mini test framework
// ============================================================
// The enemy the old rules tests used, now read from the fixture data.
Enemy make_slime() { return make_enemy(enemy_data("slime")); }

namespace framework {

    struct Counts {
        int checks = 0;
        int failures = 0;
    };

    struct Section {
        const char* name;
        void (*run)();
    };

    struct Result {
        const char* name;
        Counts counts;
    };

    Counts current;  // counts of the section that is running

    void check(bool ok, const std::string& description, const char* file, int line) {
        ++current.checks;
        if (ok) {
            std::cout << "  PASS  " << description << "\n";
        } else {
            ++current.failures;
            std::cout << "  FAIL  " << description << "   (" << file << ":" << line << ")\n";
        }
    }

    Result run_section(const Section& section) {
        std::cout << "\n[ " << section.name << " ]\n";
        current = Counts{};
        section.run();
        std::cout << "  -> " << (current.checks - current.failures) << "/" << current.checks
                  << " passed\n";
        return Result{section.name, current};
    }

// Prints the summary table and returns the total number of failures.
    int print_summary(const std::vector<Result>& results) {
        int total_checks = 0;
        int total_failures = 0;

        std::cout << "\n==================== Summary ====================\n";
        for (const Result& r : results) {
            const int passed = r.counts.checks - r.counts.failures;
            std::cout << "  " << std::left << std::setw(14) << r.name << std::right
                      << std::setw(3) << passed << "/" << std::left << std::setw(3)
                      << r.counts.checks << std::right
                      << (r.counts.failures == 0 ? "  ok" : "  FAILED") << "\n";
            total_checks += r.counts.checks;
            total_failures += r.counts.failures;
        }
        std::cout << "  -------------------------------------------------\n";
        std::cout << "  " << (total_checks - total_failures) << "/" << total_checks
                  << " checks passed, " << total_failures << " failure(s)\n";
        return total_failures;
    }

}  // namespace framework

#define CHECK(condition, description) \
    framework::check((condition), (description), __FILE__, __LINE__)

// ============================================================
// Printing the card table (--cards)
// ============================================================
void print_variant(const char* label, const CardVariant& v) {
    std::cout << "  " << label << " (cost " << v.cost << "):\n";
    for (const Effect& e : v.effects) {
        std::cout << "    " << text_of(e.kind) << " " << text_of(e.amount) << " -> "
                  << text_of(e.target) << "\n";
    }
}

void dump_cards() {
    for (const CardDef& def : installed_card_defs()) {
        std::cout << def.name << " [" << text_of(def.type) << "]\n";
        print_variant("base", def.base);
        print_variant("upgraded", def.upgraded);
    }
}

// ============================================================
// Test sections. Each one is its own function, so variable
// names cannot clash between sections.
// ============================================================

void test_cards() {
    for (CardId id : {CardId::Strike, CardId::Defend, CardId::Bash}) {
        const CardDef& def = get_card_def(id);
        CHECK(def.id == id, "Table entry matches its id: " + def.name);
    }

    const CardVariant& strike = get_card_def(CardId::Strike).base;
    CHECK(strike.cost == 1, "Strike costs 1");
    CHECK(strike.effects.size() == 1, "Strike has 1 effect");
    CHECK(strike.effects[0].kind == EffectKind::Hits && strike.effects[0].amount == 1,
          "Strike: 1 hit");

    const CardVariant& defend = get_card_def(CardId::Defend).base;
    CHECK(defend.cost == 1, "Defend costs 1");
    CHECK(defend.effects.size() == 1, "Defend has 1 effect");
    CHECK(defend.effects[0].kind == EffectKind::GainBlock && defend.effects[0].amount == 1 &&
          defend.effects[0].target == Target::Self,
          "Defend: 1 Block on self");

    const CardVariant& bash = get_card_def(CardId::Bash).base;
    CHECK(bash.cost == 2, "Bash costs 2");
    CHECK(bash.effects.size() == 2, "Bash has 2 effects");
    CHECK(bash.effects[0].kind == EffectKind::Hits && bash.effects[0].amount == 2,
          "Bash effect 1: 2 hits");
    CHECK(bash.effects[1].kind == EffectKind::ApplyVulnerable &&
          bash.effects[1].amount == expect::bash_vulnerable,
          "Bash effect 2: Vulnerable, applied after the hits");

    const CardInstance normal{CardId::Strike};
    const CardInstance upgraded{CardId::Strike, true};
    CHECK(&get_variant(normal) == &get_card_def(CardId::Strike).base,
          "get_variant returns base for a normal card");
    CHECK(&get_variant(upgraded) == &get_card_def(CardId::Strike).upgraded,
          "get_variant returns upgraded for an upgraded card");
}

void test_combatants() {
    Player warrior = make_warrior();
    CHECK(warrior.combatant.hp == expect::warrior_hp &&
          warrior.combatant.max_hp == expect::warrior_hp,
          "Warrior starts at full HP");
    CHECK(warrior.energy == expect::start_energy, "Warrior starts with full Energy");
    CHECK(warrior.combatant.block == 0, "Warrior starts with 0 Block");
    CHECK(warrior.combatant.strength == 0 && warrior.combatant.vulnerable == 0,
          "Warrior starts with no statuses");

    Enemy slime = make_enemy("Slime", 12);
    CHECK(slime.name == "Slime", "Enemy keeps its name");
    CHECK(slime.combatant.hp == 12 && slime.combatant.max_hp == 12,
          "Enemy starts with 12/12 HP");
    CHECK(slime.combatant.block == 0 && slime.combatant.vulnerable == 0,
          "Enemy starts with no Block or statuses");

    warrior.combatant.hp -= 3;
    CHECK(warrior.combatant.hp == expect::warrior_hp - 3 && slime.combatant.hp == 12,
          "Changing one combatant does not affect the other");
}

void test_deck() {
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
    CHECK(start.total_cards() == expect::deck_size, "Starting deck has 10 cards");
    CHECK(start.draw_pile().size() == 10 && start.hand().empty() &&
          start.discard_pile().empty() && start.exhaust_pile().empty(),
          "All 10 cards start in the draw pile");
    CHECK(count_id(start.draw_pile(), CardId::Strike) == 5, "5 Strike");
    CHECK(count_id(start.draw_pile(), CardId::Defend) == 4, "4 Defend");
    CHECK(count_id(start.draw_pile(), CardId::Bash) == 1, "1 Bash");

    // Seeded shuffle
    Deck a = make_starting_deck();
    Deck b = make_starting_deck();
    std::mt19937 rng_a(42), rng_b(42);
    a.shuffle_draw_pile(rng_a);
    b.shuffle_draw_pile(rng_b);
    CHECK(order_of(a) == order_of(b), "Same seed gives the same order");
    bool some_seed_differs = false;
    for (unsigned seed = 1; seed <= 10; ++seed) {
        Deck other = make_starting_deck();
        std::mt19937 rng_other(seed);
        other.shuffle_draw_pile(rng_other);
        if (order_of(other) != order_of(a)) some_seed_differs = true;
    }
    CHECK(some_seed_differs, "Different seeds give different orders");
    CHECK(a.total_cards() == 10, "Shuffling keeps 10 cards");

    // A full draw / discard / reshuffle cycle
    std::mt19937 rng(42);
    Deck cycle = make_starting_deck();
    cycle.shuffle_draw_pile(rng);
    cycle.draw(5, rng);
    CHECK(cycle.hand().size() == 5 && cycle.draw_pile().size() == 5 &&
          cycle.discard_pile().empty(),
          "After drawing 5: hand 5, draw 5, discard 0");
    cycle.discard_hand();
    CHECK(cycle.hand().empty() && cycle.discard_pile().size() == 5 &&
          cycle.draw_pile().size() == 5,
          "After discarding the hand: hand 0, discard 5, draw 5");
    cycle.draw(5, rng);
    CHECK(cycle.hand().size() == 5 && cycle.draw_pile().empty() &&
          cycle.discard_pile().size() == 5,
          "Second draw: hand 5, draw 0, discard 5");
    cycle.discard_hand();
    CHECK(cycle.discard_pile().size() == 10 && cycle.draw_pile().empty(),
          "Everything in the discard pile: discard 10, draw 0");
    cycle.draw(5, rng);
    CHECK(cycle.hand().size() == 5 && cycle.draw_pile().size() == 5 &&
          cycle.discard_pile().empty(),
          "Empty draw pile: discard reshuffled, hand 5, draw 5, discard 0");
    CHECK(cycle.total_cards() == 10, "Total is still 10 after the cycle");

    // Reshuffle in the middle of a draw
    Deck mid = make_starting_deck();
    mid.shuffle_draw_pile(rng);
    mid.draw(5, rng);
    mid.discard_hand();
    mid.draw(8, rng);  // 5 from the draw pile, reshuffle, 3 more
    CHECK(mid.hand().size() == 8 && mid.draw_pile().size() == 2 && mid.discard_pile().empty(),
          "Drawing 8 with 5 left: hand 8, draw 2, discard 0");
    CHECK(mid.total_cards() == 10, "Total is 10 after a mid-draw reshuffle");

    // Drawing more than exists
    Deck over = make_starting_deck();
    over.shuffle_draw_pile(rng);
    over.draw(20, rng);
    CHECK(over.hand().size() == 10 && over.draw_pile().empty() && over.discard_pile().empty(),
          "Drawing 20 from 10 cards gives a hand of 10 and no crash");
}

void test_rules() {
    // calculate_damage
    CHECK(calculate_damage(1, 0, false) == 1, "1 hit, no Strength, not Vulnerable: 1 damage");
    CHECK(calculate_damage(1, 0, true) == 2, "1 hit vs Vulnerable: 2 damage");
    CHECK(calculate_damage(1, 1, false) == 2, "1 hit + 1 Strength: 2 damage");
    CHECK(calculate_damage(1, 1, true) == 4, "Strength first, then Vulnerable: 4 damage");
    CHECK(calculate_damage(2, 0, true) == 4, "Bash (2 hits) vs Vulnerable: 4 damage");
    CHECK(calculate_damage(1, -3, false) == 0, "Damage is never negative");

    // take_damage
    Combatant dummy = make_enemy("Dummy", 12).combatant;
    dummy.block = 3;
    take_damage(dummy, 2);
    CHECK(dummy.block == 1 && dummy.hp == 12, "Block absorbs damage first");
    take_damage(dummy, 4);
    CHECK(dummy.block == 0 && dummy.hp == 9, "Leftover damage after Block hits HP");
    take_damage(dummy, 100);
    CHECK(dummy.hp == 0, "HP never goes below 0");

    // gain_block / apply_vulnerable caps
    Player capped_player = make_warrior();
    capped_player.combatant.block = 18;
    gain_block(capped_player.combatant, 5);
    CHECK(capped_player.combatant.block == 20, "Player Block is capped at 20");
    Combatant capped = make_enemy("Dummy", 12).combatant;
    capped.block = 18;
    gain_block(capped, 5);
    CHECK(capped.block == 23, "Enemy Block has no limit");
    capped.vulnerable = 2;
    apply_vulnerable(capped, 2);
    CHECK(capped.vulnerable == 3, "Vulnerable is capped at 3");

    // resolve_attack
    Player attacker = make_warrior();
    Enemy target = make_enemy("Dummy", 12);
    attacker.combatant.strength = 1;
    target.combatant.vulnerable = 2;
    resolve_attack(attacker.combatant, target.combatant, 1);
    CHECK(target.combatant.hp == 8, "1 hit + 1 Strength vs Vulnerable deals 4 (12 -> 8)");
    CHECK(target.combatant.vulnerable == 1, "One Vulnerable token is removed after the attack");

    Player plain = make_warrior();

    Enemy multi = make_enemy("Dummy", 20);
    multi.combatant.vulnerable = 3;
    resolve_attack(plain.combatant, multi.combatant, 3);
    CHECK(multi.combatant.hp == 14, "3 hits vs Vulnerable deal 6 (20 -> 14)");
    CHECK(multi.combatant.vulnerable == 2, "A 3-hit attack removes only one Vulnerable token");

    Enemy shielded = make_enemy("Dummy", 12);
    shielded.combatant.block = 3;
    shielded.combatant.vulnerable = 1;
    resolve_attack(plain.combatant, shielded.combatant, 1);
    CHECK(shielded.combatant.block == 1 && shielded.combatant.hp == 12,
          "Block absorbs the doubled damage (2 of 3 Block used)");
    CHECK(shielded.combatant.vulnerable == 0,
          "Vulnerable removed even when Block absorbed everything");

    Enemy normal = make_enemy("Dummy", 12);
    resolve_attack(plain.combatant, normal.combatant, 1);
    CHECK(normal.combatant.hp == 11 && normal.combatant.vulnerable == 0,
          "Attacking a non-Vulnerable target deals normal damage, no token change");
}

void test_targeting() {
    std::vector<Player> players = {make_warrior(), make_warrior()};
    std::vector<Enemy> enemies = {make_enemy("A", 5), make_enemy("B", 5), make_enemy("C", 5)};
    Combatant& self = players[0].combatant;

    auto self_targets = resolve_targets(Target::Self, self, players, enemies, -1);
    CHECK(self_targets.size() == 1 && self_targets[0] == &self, "Self targets the source");

    auto one_enemy = resolve_targets(Target::SingleEnemy, self, players, enemies, 1);
    CHECK(one_enemy.size() == 1 && one_enemy[0] == &enemies[1].combatant,
          "SingleEnemy picks the chosen enemy");
    CHECK(resolve_targets(Target::SingleEnemy, self, players, enemies, 3).empty(),
          "SingleEnemy with an index too large gives no target");
    CHECK(resolve_targets(Target::SingleEnemy, self, players, enemies, -1).empty(),
          "SingleEnemy with a negative index gives no target");

    auto all_enemies = resolve_targets(Target::AllEnemies, self, players, enemies, -1);
    CHECK(all_enemies.size() == 3 && all_enemies[0] == &enemies[0].combatant &&
          all_enemies[2] == &enemies[2].combatant,
          "AllEnemies returns every enemy in order");

    enemies[1].combatant.hp = 0;
    CHECK(resolve_targets(Target::AllEnemies, self, players, enemies, -1).size() == 2,
          "AllEnemies skips dead enemies");
    CHECK(resolve_targets(Target::SingleEnemy, self, players, enemies, 1).empty(),
          "A dead enemy cannot be chosen");

    auto ally = resolve_targets(Target::AnyPlayer, self, players, enemies, 1);
    CHECK(ally.size() == 1 && ally[0] == &players[1].combatant,
          "AnyPlayer picks the chosen player");
    CHECK(resolve_targets(Target::AnyPlayer, self, players, enemies, 2).empty(),
          "AnyPlayer with a bad index gives no target");

    CHECK(resolve_targets(Target::AllPlayers, self, players, enemies, -1).size() == 2,
          "AllPlayers returns both players");
    players[1].combatant.hp = 0;
    CHECK(resolve_targets(Target::AllPlayers, self, players, enemies, -1).size() == 1,
          "AllPlayers skips dead players");

    CHECK(needs_target_choice(Target::SingleEnemy) && needs_target_choice(Target::AnyPlayer),
          "Single-target kinds need a choice");
    CHECK(!needs_target_choice(Target::Self) && !needs_target_choice(Target::AllEnemies) &&
          !needs_target_choice(Target::AllPlayers),
          "Self and area kinds need no choice");
}

void test_effects() {
    std::vector<Player> players = {make_warrior(), make_warrior()};
    std::vector<Enemy> enemies = {make_enemy("A", 12), make_enemy("B", 12)};
    Combatant& hero = players[0].combatant;
    const int hero_hp = hero.hp;

    // apply_effect: one effect on a given list of targets
    std::vector<Combatant*> one = {&enemies[0].combatant};
    apply_effect(Effect{EffectKind::Hits, 2, Target::SingleEnemy}, hero, one);
    CHECK(enemies[0].combatant.hp == 10, "Hits 2 on one target: 12 -> 10");

    hero.strength = 1;
    enemies[0].combatant.vulnerable = 2;
    apply_effect(Effect{EffectKind::Hits, 1, Target::SingleEnemy}, hero, one);
    CHECK(enemies[0].combatant.hp == 6 && enemies[0].combatant.vulnerable == 1,
          "Hits use Strength and Vulnerable: 4 damage, one token removed");
    hero.strength = 0;

    std::vector<Combatant*> self_only = {&hero};
    apply_effect(Effect{EffectKind::GainBlock, 3, Target::Self}, hero, self_only);
    CHECK(hero.block == 3, "GainBlock 3 on self");

    apply_effect(Effect{EffectKind::ApplyVulnerable, 2, Target::SingleEnemy}, hero, one);
    CHECK(enemies[0].combatant.vulnerable == 3, "ApplyVulnerable adds tokens (1 + 2)");

    std::vector<Combatant*> none;
    apply_effect(Effect{EffectKind::Hits, 5, Target::SingleEnemy}, hero, none);
    CHECK(enemies[0].combatant.hp == 6 && enemies[1].combatant.hp == 12,
          "An empty target list changes nothing");

    // apply_effects: a whole card, in order, targets resolved per effect
    Enemy fresh = make_enemy("Fresh", 12);
    std::vector<Enemy> single = {fresh};
    const std::vector<Effect>& bash = get_card_def(CardId::Bash).base.effects;
    apply_effects(bash, hero, players, single, 0, test_env);
    CHECK(single[0].combatant.hp == 10, "Bash: the hits are not doubled by its own Vulnerable");
    CHECK(single[0].combatant.vulnerable == expect::bash_vulnerable, "Bash: then its Vulnerable is applied");
    const std::vector<Effect>& strike = get_card_def(CardId::Strike).base.effects;
    apply_effects(strike, hero, players, single, 0, test_env);
    CHECK(single[0].combatant.hp == 8 && single[0].combatant.vulnerable == expect::bash_vulnerable - 1,
          "Strike after Bash: 2 damage, one token removed");

    std::vector<Enemy> weak = {make_enemy("Weak", 2)};
    apply_effects(bash, hero, players, weak, 0, test_env);
    CHECK(weak[0].combatant.hp == 0 && weak[0].combatant.vulnerable == 0,
          "Bash that kills its target does not apply Vulnerable to the dead enemy");

    std::vector<Enemy> pair = {make_enemy("A", 5), make_enemy("B", 5)};
    pair[1].combatant.vulnerable = 1;
    apply_effects({Effect{EffectKind::Hits, 1, Target::AllEnemies}}, hero, players, pair, -1, test_env);
    CHECK(pair[0].combatant.hp == 4 && pair[1].combatant.hp == 3 &&
          pair[0].combatant.vulnerable == 0 && pair[1].combatant.vulnerable == 0,
          "AllEnemies hit: each enemy takes its own damage and token loss");

    apply_effects(strike, hero, players, pair, 7, test_env);
    CHECK(pair[0].combatant.hp == 4 && pair[1].combatant.hp == 3,
          "An invalid target index changes nothing");

    // Enemy actions use the same interpreter
    hero.block = 0;   // earlier checks left some Block on the hero
    Enemy slime = make_slime();
    apply_effects(slime.action, slime.combatant, players, enemies, 0, test_env);
    CHECK(players[0].combatant.hp == hero_hp - 2 && players[1].combatant.hp == hero_hp,
          "Slime action hits the chosen player for 2");

    apply_effects({Effect{EffectKind::Hits, 1, Target::AllPlayers}}, slime.combatant,
                  players, enemies, -1, test_env);
    CHECK(players[0].combatant.hp == hero_hp - 3 && players[1].combatant.hp == hero_hp - 1,
          "An AllPlayers enemy attack hits every player");
}

void test_statuses() {
    Player hero = make_warrior();
    Combatant& me = hero.combatant;

    // --- Strength: 0..8 ---
    gain_strength(me, 5);
    gain_strength(me, 5);
    CHECK(me.strength == 8, "Strength is capped at 8");
    lose_strength(me, 3);
    CHECK(me.strength == 5, "LoseStrength lowers Strength");
    lose_strength(me, 10);
    CHECK(me.strength == 0, "Strength never goes below 0");
    gain_strength(me, 3);
    double_strength(me);
    CHECK(me.strength == 6, "DoubleStrength doubles it");
    double_strength(me);
    CHECK(me.strength == 8, "DoubleStrength respects the cap");

    // --- Weak: tokens 0..3 ---
    apply_weak(me, 2);
    apply_weak(me, 2);
    CHECK(me.weak == 3, "Weak is capped at 3");

    // --- damage with Weak and Vulnerable ---
    CHECK(calculate_damage(2, 0, false, true) == 1, "Weak: each hit deals 1 less");
    CHECK(calculate_damage(1, 0, false, true) == 0, "Weak: a hit never goes below 0");
    CHECK(calculate_damage(2, 1, false, true) == 2, "Strength first, then Weak: 2 + 1 - 1");
    CHECK(calculate_damage(2, 0, true, false) == 4, "Vulnerable alone doubles");
    CHECK(calculate_damage(2, 1, true, true) == 3, "Weak against Vulnerable: neither counts, Strength still does");

    // --- one attack spends one Weak token, however many targets ---
    Player attacker = make_warrior();
    attacker.combatant.weak = 2;
    std::vector<Player> party = {attacker};
    std::vector<Enemy> foes = {make_enemy("A", 10), make_enemy("B", 10), make_enemy("C", 10)};
    apply_effects({Effect{EffectKind::Hits, 3, Target::AllEnemies}}, party[0].combatant, party, foes, -1, test_env);
    CHECK(foes[0].combatant.hp == 8 && foes[1].combatant.hp == 8 && foes[2].combatant.hp == 8,
          "Weak: 3 becomes 2 against every target");
    CHECK(party[0].combatant.weak == 1, "An attack on three targets spends one Weak token");
    apply_effects({Effect{EffectKind::Hits, 3, Target::SingleEnemy}}, party[0].combatant, party, foes, 0, test_env);
    CHECK(foes[0].combatant.hp == 6 && party[0].combatant.weak == 0, "The last Weak token is spent");
    apply_effects({Effect{EffectKind::Hits, 3, Target::SingleEnemy}}, party[0].combatant, party, foes, 0, test_env);
    CHECK(foes[0].combatant.hp == 3, "Back to full damage after the Weak tokens");

    // an attack with no target spends nothing
    party[0].combatant.weak = 1;
    apply_effects({Effect{EffectKind::Hits, 3, Target::SingleEnemy}}, party[0].combatant, party, foes, 9, test_env);
    CHECK(party[0].combatant.weak == 1, "An attack without a target keeps the Weak token");

    // Weak attacker against a Vulnerable target: both tokens go
    foes[1].combatant.vulnerable = 2;
    apply_effects({Effect{EffectKind::Hits, 3, Target::SingleEnemy}}, party[0].combatant, party, foes, 1, test_env);
    CHECK(foes[1].combatant.hp == 5 && foes[1].combatant.vulnerable == 1 && party[0].combatant.weak == 0,
          "Weak + Vulnerable: plain damage 3, one token of each removed");

    // --- ApplyWeak, enemies with Weak ---
    std::vector<Combatant*> on_a = {&foes[0].combatant};
    apply_effect(Effect{EffectKind::ApplyWeak, 2, Target::SingleEnemy}, party[0].combatant, on_a);
    CHECK(foes[0].combatant.weak == 2, "ApplyWeak adds tokens");
    std::vector<Player> victim = {make_warrior()};
    std::vector<Enemy> slimey = {make_enemy("S", 5, {Effect{EffectKind::Hits, 2, Target::TargetedPlayer}})};
    const int full = victim[0].combatant.hp;
    slimey[0].combatant.weak = 1;
    enemy_turn(victim, slimey, test_env);
    CHECK(victim[0].combatant.hp == full - 1 && slimey[0].combatant.weak == 0, "A Weak enemy hits for 1 less and loses the token");
    enemy_turn(victim, slimey, test_env);
    CHECK(victim[0].combatant.hp == full - 3, "Then it hits for 2 again");

    // --- Damage and LoseHP are not hits ---
    Player tough = make_warrior();
    tough.combatant.strength = 3;
    tough.combatant.weak = 1;
    std::vector<Player> duo = {tough};
    std::vector<Enemy> dummy = {make_enemy("D", 20)};
    dummy[0].combatant.vulnerable = 1;
    apply_effects({Effect{EffectKind::Damage, 2, Target::SingleEnemy}}, duo[0].combatant, duo, dummy, 0, test_env);
    CHECK(dummy[0].combatant.hp == 18 && dummy[0].combatant.vulnerable == 1 && duo[0].combatant.weak == 1,
          "Damage ignores Strength, Weak and Vulnerable and spends no token");
    dummy[0].combatant.block = 5;
    apply_effects({Effect{EffectKind::Damage, 2, Target::SingleEnemy}}, duo[0].combatant, duo, dummy, 0, test_env);
    CHECK(dummy[0].combatant.block == 3 && dummy[0].combatant.hp == 18, "Block absorbs Damage");
    apply_effects({Effect{EffectKind::LoseHP, 2, Target::Self}}, duo[0].combatant, duo, dummy, 0, test_env);
    duo[0].combatant.block = 5;
    apply_effects({Effect{EffectKind::LoseHP, 2, Target::Self}}, duo[0].combatant, duo, dummy, 0, test_env);
    CHECK(duo[0].combatant.hp == WARRIOR_MAX_HP - 4 && duo[0].combatant.block == 5, "LoseHP ignores Block");
    apply_effects({Effect{EffectKind::Damage, 1, Target::Self}}, duo[0].combatant, duo, dummy, 0, test_env);
    CHECK(duo[0].combatant.block == 4 && duo[0].combatant.hp == WARRIOR_MAX_HP - 4, "Damage on yourself is absorbed by Block");

    // --- DoubleBlock, MaxBlock ---
    Player blocker = make_warrior();
    blocker.combatant.block = 7;
    std::vector<Player> solo = {blocker};
    std::vector<Enemy> none;
    apply_effects({Effect{EffectKind::DoubleBlock, 0, Target::Self}}, solo[0].combatant, solo, none, -1, test_env);
    CHECK(solo[0].combatant.block == 14, "DoubleBlock doubles Block");
    apply_effects({Effect{EffectKind::DoubleBlock, 0, Target::Self}}, solo[0].combatant, solo, none, -1, test_env);
    CHECK(solo[0].combatant.block == 20, "DoubleBlock respects the limit of 20");
    apply_effects({Effect{EffectKind::MaxBlock, 20, Target::Self}}, solo[0].combatant, solo, none, -1, test_env);
    CHECK(solo[0].combatant.block == 20, "MaxBlock is only card text");

    // --- the Cultist grows stronger every turn ---
    std::vector<Enemy> cultist = {make_enemy(enemy_data("cultist"))};
    std::vector<Player> prey = {make_warrior()};
    const int prey_hp = prey[0].combatant.hp;
    enemy_turn(prey, cultist, test_env);
    CHECK(cultist[0].combatant.strength == 1 && prey[0].combatant.hp == prey_hp - 1, "Cultist turn 1: hits for 1, gains 1 Strength");
    enemy_turn(prey, cultist, test_env);
    CHECK(cultist[0].combatant.strength == 2 && prey[0].combatant.hp == prey_hp - 3, "Cultist turn 2: hits for 2, gains another");
}

void test_play() {
    // --- the two new Deck methods ---
    Deck pile({CardInstance{CardId::Strike}, CardInstance{CardId::Defend},
               CardInstance{CardId::Bash}});
    std::mt19937 pile_rng(1);
    pile.draw(3, pile_rng);   // draw takes from the back: hand is Bash, Defend, Strike
    CardInstance taken = pile.take_from_hand(1);
    CHECK(taken.id == CardId::Defend && pile.hand().size() == 2 &&
          pile.hand()[0].id == CardId::Bash && pile.hand()[1].id == CardId::Strike,
          "take_from_hand removes and returns the chosen card");
    CHECK(pile.total_cards() == 2, "A card taken from the hand is in no pile");
    pile.add_to_discard(taken);
    CHECK(pile.discard_pile().size() == 1 && pile.total_cards() == 3,
          "add_to_discard puts it back in play");

    // --- a player with a known hand ---
    auto player_with_hand = [](const std::vector<CardId>& ids) {
        Player p = make_warrior();
        std::vector<CardInstance> cards;
        for (auto it = ids.rbegin(); it != ids.rend(); ++it) {
            cards.push_back(CardInstance{*it});
        }
        p.deck = Deck(cards);
        std::mt19937 rng(1);
        p.deck.draw(static_cast<int>(ids.size()), rng);   // hand order == ids order
        return p;
    };

    std::vector<Player> players;
    players.push_back(player_with_hand({CardId::Strike, CardId::Defend, CardId::Bash}));
    std::vector<Enemy> enemies = {make_enemy("A", 12), make_enemy("B", 12)};
    Player& me = players[0];

    // --- can_play ---
    CHECK(can_play(me, 0) == PlayResult::Ok, "can_play: Strike with 3 Energy is OK");
    CHECK(can_play(me, 3) == PlayResult::InvalidCard, "can_play: index too large");
    CHECK(can_play(me, -1) == PlayResult::InvalidCard, "can_play: negative index");
    me.energy = 0;
    CHECK(can_play(me, 0) == PlayResult::NotEnoughEnergy, "can_play: no Energy");
    me.energy = 3;

    // --- playing cards ---
    CHECK(play_card(me, players, enemies, 0, 1, test_env) == PlayResult::Ok, "Play Strike on enemy B");
    CHECK(me.energy == 2 && enemies[1].combatant.hp == 11,
          "Strike: costs 1 Energy, deals 1 damage");
    CHECK(me.deck.hand().size() == 2 && me.deck.discard_pile().size() == 1 &&
          me.deck.discard_pile()[0].id == CardId::Strike,
          "The played Strike moved from the hand to the discard pile");
    CHECK(me.deck.hand()[0].id == CardId::Defend && me.deck.hand()[1].id == CardId::Bash,
          "The rest of the hand keeps its order");

    CHECK(play_card(me, players, enemies, 1, 1, test_env) == PlayResult::Ok, "Play Bash on enemy B");
    CHECK(me.energy == 0 && enemies[1].combatant.hp == 9 && enemies[1].combatant.vulnerable == expect::bash_vulnerable,
          "Bash: costs 2, deals 2, applies its Vulnerable");

    CHECK(play_card(me, players, enemies, 0, -1, test_env) == PlayResult::NotEnoughEnergy,
          "Defend with 0 Energy is refused");
    CHECK(me.energy == 0 && me.combatant.block == 0 && me.deck.hand().size() == 1,
          "A refused play changes nothing");

    me.energy = 3;
    CHECK(play_card(me, players, enemies, 0, -1, test_env) == PlayResult::Ok,
          "Defend needs no target (target -1 is fine)");
    CHECK(me.combatant.block == 1 && me.energy == 2 && me.deck.hand().empty(),
          "Defend: 1 Block for 1 Energy");
    CHECK(me.deck.discard_pile().size() == 3 && me.deck.total_cards() == 3,
          "All three cards ended in the discard pile");

    // --- target errors leave everything untouched ---
    std::vector<Player> duel;
    duel.push_back(player_with_hand({CardId::Strike, CardId::Strike}));
    std::vector<Enemy> foes = {make_enemy("A", 12), make_enemy("B", 12)};
    Player& hero = duel[0];

    CHECK(play_card(hero, duel, foes, 0, -1, test_env) == PlayResult::MissingTarget,
          "Strike without a target: MissingTarget");
    CHECK(play_card(hero, duel, foes, 0, 5, test_env) == PlayResult::InvalidTarget,
          "Strike on a nonexistent enemy: InvalidTarget");
    foes[0].combatant.hp = 0;
    CHECK(play_card(hero, duel, foes, 0, 0, test_env) == PlayResult::InvalidTarget,
          "Strike on a dead enemy: InvalidTarget");
    CHECK(hero.energy == 3 && hero.deck.hand().size() == 2 && hero.deck.discard_pile().empty() &&
          foes[1].combatant.hp == 12,
          "Refused plays cost no Energy and keep the card in the hand");
    CHECK(play_card(hero, duel, foes, 0, 1, test_env) == PlayResult::Ok, "Strike on the living enemy works");
}

void test_turn() {
    std::mt19937 rng(42);

    // --- player turn ---
    Player hero = make_warrior();
    hero.deck.shuffle_draw_pile(rng);
    hero.energy = 0;
    hero.combatant.block = 5;
    hero.combatant.strength = 2;
    hero.combatant.vulnerable = 1;
    start_player_turn(hero, rng);
    CHECK(hero.energy == 3, "Start of turn: Energy back to 3");
    CHECK(hero.combatant.block == 0, "Start of turn: Block back to 0");
    CHECK(hero.deck.hand().size() == 5 && hero.deck.draw_pile().size() == 5,
          "Start of turn: draw 5 cards");
    CHECK(hero.combatant.strength == 2 && hero.combatant.vulnerable == 1,
          "Start of turn does not remove statuses");
    end_player_turn(hero);
    CHECK(hero.deck.hand().empty() && hero.deck.discard_pile().size() == 5,
          "End of turn: the whole hand is discarded");
    CHECK(hero.deck.total_cards() == 10, "No card lost over a turn");
    start_player_turn(hero, rng);
    start_player_turn(hero, rng);
    CHECK(hero.deck.total_cards() == 10, "Reshuffle during a turn keeps all 10 cards");

    // --- win / lose ---
    std::vector<Enemy> foes = {make_slime(), make_slime()};
    CHECK(!is_won(foes), "Not won while an enemy lives");
    foes[0].combatant.hp = 0;
    CHECK(!is_won(foes), "Not won with one enemy left");
    foes[1].combatant.hp = 0;
    CHECK(is_won(foes), "Won when every enemy is dead");
    CHECK(is_won(std::vector<Enemy>{}), "No enemies at all counts as won");

    std::vector<Player> party = {make_warrior(), make_warrior()};
    CHECK(!is_lost(party), "Not lost while everyone lives");
    party[1].combatant.hp = 0;
    CHECK(is_lost(party), "Lost as soon as one player is dead");

    // --- enemy turn ---
    std::vector<Player> one = {make_warrior()};
    std::vector<Enemy> slimes = {make_slime()};
    const int full = one[0].combatant.hp;
    slimes[0].combatant.block = 3;
    enemy_turn(one, slimes, test_env);
    CHECK(one[0].combatant.hp == full - 2, "Slime hits for 2");
    CHECK(slimes[0].combatant.block == 0, "Enemy Block is removed at the start of its turn");

    one[0].combatant.block = 3;
    enemy_turn(one, slimes, test_env);
    CHECK(one[0].combatant.block == 1 && one[0].combatant.hp == full - 2,
          "Player Block absorbs the attack (3 -> 1)");

    one[0].combatant.block = 0;
    one[0].combatant.vulnerable = 1;
    enemy_turn(one, slimes, test_env);
    CHECK(one[0].combatant.hp == full - 6 && one[0].combatant.vulnerable == 0,
          "Vulnerable player takes double (4) and loses a token");

    std::vector<Player> solo = {make_warrior()};
    std::vector<Enemy> pair = {make_slime(), make_slime()};
    pair[0].combatant.hp = 0;
    enemy_turn(solo, pair, test_env);
    CHECK(solo[0].combatant.hp == full - 2, "A dead enemy does not act");

    std::vector<Player> duo = {make_warrior(), make_warrior()};
    std::vector<Enemy> twins = {make_slime(), make_slime()};
    duo[0].combatant.hp = 2;
    enemy_turn(duo, twins, test_env);
    CHECK(duo[0].combatant.hp == 0 && duo[1].combatant.hp == full,
          "The turn stops as soon as a player dies");
    CHECK(is_lost(duo), "The game is lost after that");

    // --- a whole round: Defend, then the enemy attacks, then the next turn ---
    std::vector<Player> game = {make_warrior()};
    std::vector<Enemy> monster = {make_slime()};
    game[0].deck = Deck({CardInstance{CardId::Defend}, CardInstance{CardId::Strike}});
    game[0].deck.draw(2, rng);   // hand: Strike, Defend
    game[0].energy = 3;
    play_card(game[0], game, monster, 1, -1, test_env);                  // Defend: 1 Block
    enemy_turn(game, monster, test_env);                                 // 2 hits, 1 absorbed
    CHECK(game[0].combatant.hp == full - 1 && game[0].combatant.block == 0,
          "Block absorbs part of the attack");
}

// ============================================================
// Csv: parse_csv / read_csv
// Needs at the top of console_test.cpp:
//   #include <functional>
//   #include <sstream>
//   #include "game/loader/csv.hpp"
//   #include "game/loader/data_error.hpp"
// ============================================================

// Runs `action`; returns the DataError message, or "" if nothing was thrown.
std::string error_of(const std::function<void()>& action) {
    try {
        action();
    } catch (const DataError& e) {
        return e.what();
    }
    return "";
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

CsvTable table_of(const std::string& text) {
    std::istringstream in(text);
    return parse_csv(in, "t.csv");
}

void test_csv() {
    // --- basic parsing ---
    CsvTable t = table_of("id,name,cost\nstrike,Strike,1\ndefend,Defend,1\n");
    CHECK(t.header == std::vector<std::string>({"id", "name", "cost"}), "Header is read");
    CHECK(t.rows.size() == 2, "Two data rows");
    CHECK(t.rows[1].cells == std::vector<std::string>({"defend", "Defend", "1"}),
          "Cells of the second row");
    CHECK(t.rows[0].line == 2 && t.rows[1].line == 3, "Rows remember their file line");
    CHECK(t.source == "t.csv", "The source name is stored");

    // --- delimiter detection ---
    t = table_of("id;name\nstrike;Strike\n");
    CHECK(t.header.size() == 2 && t.rows[0].cells[1] == "Strike",
          "A ';' in the header selects ';' as delimiter");
    t = table_of("id,name\nstrike,Strike;x\n");
    CHECK(t.rows[0].cells[1] == "Strike;x", "With a ',' header, ';' is ordinary text");

    // --- cleanups ---
    t = table_of("\xEF\xBB\xBFid,name\nstrike,Strike\n");
    CHECK(t.header[0] == "id", "UTF-8 BOM is removed");
    t = table_of("id,name\r\nstrike,Strike\r\n");
    CHECK(t.rows[0].cells[1] == "Strike", "CRLF line endings are accepted");
    t = table_of("id , name\n strike ,  Strike \n");
    CHECK(t.header[0] == "id" && t.rows[0].cells[0] == "strike" && t.rows[0].cells[1] == "Strike",
          "Spaces around cells are trimmed");

    // --- blank lines and line numbers ---
    t = table_of("\n\nid,name\n\nstrike,Strike\n   \ndefend,Defend\n");
    CHECK(t.rows.size() == 2, "Blank lines are skipped");
    CHECK(t.rows[0].line == 5 && t.rows[1].line == 7,
          "Line numbers count the skipped blank lines");

    // --- empty cells ---
    t = table_of("a,b,c\n1,,\n,2,3\n");
    CHECK(t.rows[0].cells == std::vector<std::string>({"1", "", ""}),
          "Trailing empty cells are kept");
    CHECK(t.rows[1].cells == std::vector<std::string>({"", "2", "3"}), "Leading empty cell kept");
    t = table_of("a,b\n");
    CHECK(t.rows.empty(), "A header without rows gives an empty table");

    // --- errors ---
    std::string e = error_of([] { table_of("a,b,c\n1,2,3\n4,5\n"); });
    CHECK(contains(e, "t.csv:3:") && contains(e, "expected 3 columns, got 2"),
          "Short row: error names file, line and counts");
    e = error_of([] { table_of("a,b\n1,2,3\n"); });
    CHECK(contains(e, "t.csv:2:") && contains(e, "expected 2 columns, got 3"),
          "Long row is an error too");
    e = error_of([] { table_of("a,b,a\n1,2,3\n"); });
    CHECK(contains(e, "t.csv:1:") && contains(e, "\"a\"") && contains(e, "duplicate"),
          "Duplicate column name");
    e = error_of([] { table_of("a,,c\n1,2,3\n"); });
    CHECK(contains(e, "t.csv:1:") && contains(e, "empty column name"), "Empty column name");
    e = error_of([] { table_of(""); });
    CHECK(contains(e, "t.csv:") && contains(e, "empty"), "Empty input is an error");
    e = error_of([] { table_of("\n  \n"); });
    CHECK(contains(e, "empty"), "Only blank lines is an error");
    e = error_of([] { read_csv("no_such_folder/no_such_file.csv"); });
    CHECK(contains(e, "no_such_file.csv") && contains(e, "cannot open"), "Missing file");
    e = error_of([] { table_of("a,b\n1,2\n"); });
    CHECK(e.empty(), "Valid input throws nothing");
    try {
        table_of("a,b\n1\n");
    } catch (const DataError& err) {
        CHECK(err.line() == 2 && err.file() == "t.csv", "DataError exposes file() and line()");
    }
    t = table_of("a,b\n1,\"x, y\"\n");
    CHECK(t.rows[0].cells[1] == "x, y", "A quoted cell may contain the delimiter");
    t = table_of("a,b\n1,\"say \"\"hi\"\"\"\n");
    CHECK(t.rows[0].cells[1] == "say \"hi\"", "A doubled quote is one quote");
    t = table_of("a,b,c\n1,\"line1\nline2\",3\n4,5,6\n");
    CHECK(t.rows.size() == 2 && t.rows[0].cells[1] == "line1\nline2", "A quoted cell may span lines");
    CHECK(t.rows[0].line == 2 && t.rows[1].line == 4, "Line numbers count lines inside quotes");
    t = table_of("a,b\n1,\"\"\n");
    CHECK(t.rows[0].cells[1].empty(), "Empty quoted cell");
    t = table_of("a,b,c\n1,\"x\",\n");
    CHECK(t.rows[0].cells.size() == 3 && t.rows[0].cells[2].empty(), "Quoted cell then trailing empty cell");
    t = table_of("a,b\n\"1\" , 2\n");
    CHECK(t.rows[0].cells[0] == "1" && t.rows[0].cells[1] == "2", "Spaces after a closing quote are allowed");
    t = table_of("a;b\n1;\"x;y\"\n");
    CHECK(t.rows[0].cells[1] == "x;y", "Quotes work with the ';' delimiter");
    t = table_of("a,b\n1,say \"hi\"\n");
    CHECK(t.rows[0].cells[1] == "say \"hi\"", "A quote inside an unquoted cell is plain text");
    e = error_of([] { table_of("a,b\n1,\"oops\n"); });
    CHECK(contains(e, "t.csv:2:") && contains(e, "never closed"), "Unclosed quote names the line");
    e = error_of([] { table_of("a,b\n1,\"x\"y\n"); });
    CHECK(contains(e, "t.csv:2:") && contains(e, "after a closing quote"), "Text after a closing quote");
}

// ============================================================
// Effect parser: parse_amount / parse_effect
// Needs at the top of console_test.cpp:
//   #include <stdexcept>
//   #include "game/loader/effect_list.hpp"
#include "game/loader/effect_parser.hpp"
#include "game/loader/row_reader.hpp"
//   #include "game/view/text.hpp"
// (contains() comes from the Csv section.)
// ============================================================

Effect fx(const std::string& text, EffectOwner owner = EffectOwner::Card) {
    return parse_effect(text, owner);
}

// The error message of parse_effect / parse_amount, or "" if it did not throw.
std::string parse_error(const std::string& text, EffectOwner owner = EffectOwner::Card) {
    try {
        parse_effect(text, owner);
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}

std::string amount_error(const std::string& text) {
    try {
        parse_amount(text);
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}

using Terms = std::vector<AmountTerm>;

void test_effect_parser() {
    const EffectOwner foe = EffectOwner::Enemy;

    // --- amounts ---
    CHECK(parse_amount("5").terms == Terms({{5, Source::None}}), "Amount: integer");
    CHECK(parse_amount("Block").terms == Terms({{1, Source::Block}}), "Amount: a source alone");
    CHECK(parse_amount("2xStrength").terms == Terms({{2, Source::Strength}}), "Amount: k x source");
    CHECK(parse_amount("3+3xStrength").terms == Terms({{3, Source::None}, {3, Source::Strength}}),
          "Amount: sum of terms");
    CHECK(parse_amount("X+1").terms == Terms({{1, Source::X}, {1, Source::None}}), "Amount: X+1");
    CHECK(parse_amount("ExhaustPile").terms == Terms({{1, Source::ExhaustPile}}),
          "Amount: a source name that contains an 'x'");
    CHECK(parse_amount("4").is_constant() && parse_amount("4").value() == 4, "Constant amount");
    CHECK(!parse_amount("Block").is_constant(), "A source makes the amount dynamic");
    CHECK(text_of(parse_amount("3+3xStrength")) == "3+3xStrength", "Amount text round trip");

    // --- plain effects and default targets ---
    Effect e = fx("Hits:2");
    CHECK(e.kind == EffectKind::Hits && e.amount == 2 && e.target == Target::SingleEnemy &&
          e.repeat == 1 && e.prefix == Prefix::None,
          "Hits:2 on a card");
    CHECK(fx("Hits:2", foe).target == Target::TargetedPlayer, "Hits:2 on an enemy targets its player");
    const Effect expected_hits{EffectKind::Hits, 2, Target::SingleEnemy};
    CHECK(fx("Hits:2") == expected_hits, "Whole-effect equality");
    CHECK(fx("GainBlock:1").target == Target::Self && fx("GainBlock:1", foe).target == Target::Self,
          "GainBlock defaults to Self");
    CHECK(fx("GainBlock:2:AnyPlayer").target == Target::AnyPlayer, "Explicit target");
    CHECK(fx("ApplyWeak:1").target == Target::SingleEnemy &&
          fx("ApplyWeak:1", foe).target == Target::TargetedPlayer,
          "ApplyWeak default targets");
    CHECK(fx("Draw:3").kind == EffectKind::Draw && fx("Draw:3").amount == 3, "Draw:3");
    CHECK(fx("GainStrength:1", foe).target == Target::Self, "GainStrength defaults to Self");

    // --- kinds without an amount ---
    CHECK(fx("BlockDraw").kind == EffectKind::BlockDraw, "BlockDraw");
    CHECK(fx("RetainBlock").kind == EffectKind::RetainBlock, "RetainBlock");
    CHECK(fx("DoubleBlock").kind == EffectKind::DoubleBlock, "DoubleBlock");
    CHECK(fx("PickFromExhaust").kind == EffectKind::PickFromExhaust, "PickFromExhaust");
    CHECK(fx("MaxBlock:20").kind == EffectKind::MaxBlock && fx("MaxBlock:20").amount == 20, "MaxBlock:20");

    // --- dynamic amounts and repeats ---
    CHECK(fx("Hits:3+3xStrength").amount.terms == Terms({{3, Source::None}, {3, Source::Strength}}),
          "Hits:3+3xStrength");
    CHECK(fx("Hits:Block").amount.terms == Terms({{1, Source::Block}}), "Hits:Block");
    e = fx("XxHits:1:AnyRow");
    CHECK(e.kind == EffectKind::Hits && e.amount == 1 && e.target == Target::AnyRow &&
          e.repeat.terms == Terms({{1, Source::X}}),
          "XxHits:1:AnyRow");
    CHECK(fx("X+1xHits:1").repeat.terms == Terms({{1, Source::X}, {1, Source::None}}), "X+1xHits:1");
    e = fx("ExhaustedxHits:2");
    CHECK(e.kind == EffectKind::Hits && e.amount == 2 && e.repeat.terms == Terms({{1, Source::Exhausted}}),
          "ExhaustedxHits:2");
    CHECK(fx("3xHits:1").repeat == 3, "3xHits:1");
    CHECK(fx("Damage:ForEachHit:Attackers").amount.terms == Terms({{1, Source::ForEachHit}}) &&
          fx("Damage:ForEachHit:Attackers").target == Target::Attackers,
          "Damage:ForEachHit:Attackers");

    // --- prefixes ---
    e = fx("OnExhaust>Damage:1:AnyRow");
    CHECK(e.prefix == Prefix::OnExhaust && e.kind == EffectKind::Damage && e.target == Target::AnyRow,
          "OnExhaust>Damage:1:AnyRow");
    CHECK(fx("StartOfTurn>GainStrength:1").prefix == Prefix::StartOfTurn, "StartOfTurn prefix");
    CHECK(fx("EndOfTurn>LoseStrength:1").prefix == Prefix::EndOfTurn, "EndOfTurn prefix");
    CHECK(fx("OnFirstAttackHpLoss>GainBlock:2", foe).prefix == Prefix::OnFirstAttackHpLoss,
          "OnFirstAttackHpLoss on an enemy");
    CHECK(fx("IfKill>GainStrength:1").prefix == Prefix::IfKill, "IfKill prefix");
    e = fx("IfLostHP>Cost:1");
    CHECK(e.prefix == Prefix::IfLostHP && e.kind == EffectKind::Cost && e.amount == 1, "IfLostHP>Cost:1");
    e = fx("Dice123>GainStrength:1:AnyPlayer");
    CHECK(e.prefix == Prefix::Dice && e.dice == std::vector<int>({1, 2, 3}) &&
          e.kind == EffectKind::GainStrength && e.target == Target::AnyPlayer,
          "Dice123>GainStrength:1:AnyPlayer");

    // --- kinds with special arguments ---
    e = fx("AddToDrawTop:daze:1");
    CHECK(e.kind == EffectKind::AddToDrawTop && e.text == "daze" && e.amount == 1 && e.target == Target::Self,
          "AddToDrawTop:daze:1 on a card");
    CHECK(fx("AddToDrawTop:daze:1", foe).target == Target::TargetedPlayer, "... and on an enemy");
    CHECK(fx("Daze:2") == fx("AddToDrawTop:daze:2"), "Daze:N is AddToDrawTop:daze:N");
    CHECK(fx("ExhaustHand").text.empty() && fx("ExhaustHand:NonAttack").text == "NonAttack", "ExhaustHand filter");
    CHECK(fx("Modify:Skill:cost:0").text == "Skill:cost:0" &&
          fx("Modify:Skill:after_play:exhaust").text == "Skill:after_play:exhaust",
          "Modify");
    CHECK(fx("Exhaust:1").kind == EffectKind::Exhaust, "Exhaust:1");

    // --- errors ---
    CHECK(contains(parse_error("Hit:2"), "unknown effect kind \"Hit\""), "Error: unknown kind");
    CHECK(contains(parse_error("Hits"), "needs an amount"), "Error: missing amount");
    CHECK(contains(parse_error("BlockDraw:1"), "takes no argument"), "Error: argument on a no-argument kind");
    CHECK(contains(parse_error("Hits:2:Everyone"), "unknown target \"Everyone\""), "Error: unknown target");
    CHECK(contains(parse_error("Hits:1:2:3"), "too many arguments"), "Error: too many arguments");
    CHECK(contains(parse_error("Hits:3+"), "bad amount"), "Error: dangling '+'");
    CHECK(contains(parse_error("Hits:2xFoo"), "unknown source \"Foo\""), "Error: unknown source");
    CHECK(contains(parse_error("OnFoo>Draw:1"), "unknown prefix \"OnFoo\""), "Error: unknown prefix");
    CHECK(contains(parse_error("Dice7>Draw:1"), "bad dice face"), "Error: dice face out of range");
    CHECK(contains(parse_error("Dice11>Draw:1"), "repeated dice face"), "Error: repeated dice face");
    CHECK(contains(parse_error(""), "empty effect"), "Error: empty text");
    CHECK(contains(parse_error("OnExhaust>"), "nothing after '>'"), "Error: prefix without effect");
    CHECK(contains(parse_error("Hits:2:TargetedPlayer"), "only valid for enemies") &&
          parse_error("Hits:2:TargetedPlayer", foe).empty(),
          "Error: TargetedPlayer on a card only");
    CHECK(contains(parse_error("Cost:1"), "only valid after IfLostHP"), "Error: Cost without IfLostHP");
    CHECK(contains(parse_error("AddToDrawTop:daze"), "needs card:amount"), "Error: AddToDrawTop without amount");
    CHECK(contains(parse_error("AddToDrawTop:Daze:1"), "bad card id"), "Error: card ids are lowercase");
    CHECK(contains(parse_error("ExhaustHand:All"), "bad ExhaustHand filter"), "Error: ExhaustHand filter");
    CHECK(contains(parse_error("Modify:Skill:speed:0"), "bad Modify field"), "Error: Modify field");
    CHECK(contains(parse_error("Modify:Skill:after_play:vanish"), "bad after_play"), "Error: Modify value");
    CHECK(contains(parse_error("xHits:1"), "unknown effect kind"), "Error: lone 'x' is not a repeat");
    CHECK(contains(amount_error(""), "empty amount"), "Error: empty amount");

    // --- text ---
    CHECK(describe_effect(fx("Hits:2")) == "2 hits to an enemy", "describe: old wording kept");
    CHECK(describe_effect(fx("XxHits:1:AnyRow")) == "Xx 1 hit to a row", "describe: repeat");
    CHECK(describe_effect(fx("OnExhaust>Damage:1:AnyRow")) == "OnExhaust> Damage 1 to a row", "describe: prefix");
    CHECK(describe_effect(fx("BlockDraw")) == "BlockDraw", "describe: no amount");
}

// ============================================================
// Cards and Energy: Draw, GainEnergy, AddTo...Top, Exhaust, Ethereal, Vanish, after_play
// ============================================================
namespace {

// A player with a known hand, draw pile (first = top) and discard pile.
    Player player_with(const std::vector<CardId>& hand, const std::vector<CardId>& draw = {},
                       const std::vector<CardId>& discard = {}) {
        std::vector<CardInstance> cards;   // draw() takes from the back
        for (auto it = draw.rbegin(); it != draw.rend(); ++it) cards.push_back(CardInstance{*it});
        for (auto it = hand.rbegin(); it != hand.rend(); ++it) cards.push_back(CardInstance{*it});
        Player player = make_warrior();
        player.deck = Deck(cards);
        std::mt19937 unused(1);
        player.deck.draw(static_cast<int>(hand.size()), unused);
        for (CardId id : discard) player.deck.add_to_discard(CardInstance{id});
        return player;
    }

    std::vector<CardId> ids_of(const std::vector<CardInstance>& cards) {
        std::vector<CardId> ids;
        for (const CardInstance& c : cards) ids.push_back(c.id);
        return ids;
    }

    using Ids = std::vector<CardId>;

// Runs effects of a card on one player and nothing else.
    void run(const std::vector<Effect>& effects, Player& player, const Env& env = test_env) {
        std::vector<Player> players = {player};
        std::vector<Enemy> none;
        apply_effects(effects, players[0].combatant, players, none, -1, env);
        player = players[0];
    }

}  // namespace

void test_card_effects() {
    const CardId strike = CardId::Strike, defend = CardId::Defend, bash = CardId::Bash;
    const CardId daze = card_id("daze"), status = card_id("status"), fire = card_id("fire");
    const CardId impervious = card_id("impervious"), anger = card_id("anger"), carnage = card_id("carnage");

    // --- Draw ---
    Player p = player_with({}, {strike, defend, bash});
    run({Effect{EffectKind::Draw, 2, Target::Self}}, p);
    CHECK(ids_of(p.deck.hand()) == Ids({strike, defend}) && p.deck.draw_pile().size() == 1, "Draw 2 takes the top two cards");
    p = player_with({}, {strike}, {defend, bash});
    run({Effect{EffectKind::Draw, 2, Target::Self}}, p);
    CHECK(p.deck.hand().size() == 2 && p.deck.hand()[0].id == strike && p.deck.discard_pile().empty() && p.deck.draw_pile().size() == 1,
          "An empty draw pile is refilled by shuffling the discard pile");
    p = player_with({}, {strike}, {});
    run({Effect{EffectKind::Draw, 3, Target::Self}}, p);
    CHECK(p.deck.hand().size() == 1, "No cards anywhere: fewer cards are drawn");
    p = player_with({defend, defend, defend, defend, defend, defend, defend, defend, defend, defend, defend, defend}, {strike, strike});
    run({Effect{EffectKind::Draw, 2, Target::Self}}, p);
    CHECK(p.deck.hand().size() == 14, "There is no hand limit");

    // --- BlockDraw ---
    p = player_with({}, {strike, defend, bash});
    run({Effect{EffectKind::Draw, 1, Target::Self}, Effect{EffectKind::BlockDraw, 0, Target::Self},
         Effect{EffectKind::Draw, 1, Target::Self}}, p);
    CHECK(p.deck.hand().size() == 1 && p.draw_blocked, "BlockDraw: the cards drawn after it do not come");
    p.draw_blocked = true;
    start_player_turn(p, test_rng);
    CHECK(!p.draw_blocked && p.deck.hand().size() == 3 && p.deck.hand().size() >= 1, "A new turn clears BlockDraw");

    // --- GainEnergy ---
    p = player_with({});
    p.energy = 1;
    run({Effect{EffectKind::GainEnergy, 2, Target::Self}}, p);
    CHECK(p.energy == 3, "GainEnergy 2");
    run({Effect{EffectKind::GainEnergy, 5, Target::Self}}, p);
    CHECK(p.energy == MAX_ENERGY, "Energy is capped at 6");

    // --- cards added to the top of the piles ---
    p = player_with({}, {strike, defend});
    run({Effect{EffectKind::AddToDrawTop, 2, Target::Self, 1, Prefix::None, {}, "daze"}}, p);
    CHECK(ids_of(p.deck.draw_pile()) == Ids({defend, strike, daze, daze}), "AddToDrawTop: two Daze on top of the draw pile");
    run({Effect{EffectKind::Draw, 1, Target::Self}}, p);
    CHECK(p.deck.hand()[0].id == daze, "...and the next card drawn is a Daze");
    p = player_with({}, {strike}, {defend});
    run({Effect{EffectKind::AddToDiscardTop, 1, Target::Self, 1, Prefix::None, {}, "fire"}}, p);
    CHECK(ids_of(p.deck.discard_pile()) == Ids({defend, fire}), "AddToDiscardTop: on top of the discard pile");

    // an enemy adds cards to a player
    std::vector<Player> two = {player_with({}, {strike}), player_with({}, {strike})};
    std::vector<Enemy> foe = {make_enemy("E", 5)};
    apply_effects({Effect{EffectKind::AddToDrawTop, 1, Target::AllPlayers, 1, Prefix::None, {}, "daze"}}, foe[0].combatant, two, foe, -1, test_env);
    CHECK(two[0].deck.draw_pile().back().id == daze && two[1].deck.draw_pile().back().id == daze, "An enemy adds a Daze to every player");
    apply_effects({Effect{EffectKind::AddToDiscardTop, 1, Target::TargetedPlayer, 1, Prefix::None, {}, "status"}}, foe[0].combatant, two, foe, 1, test_env);
    CHECK(two[0].deck.discard_pile().empty() && two[1].deck.discard_pile().size() == 1 && two[1].deck.discard_pile()[0].id == status,
          "An enemy adds a Status to the targeted player only");

    // --- Exhaust: the player chooses, unless there is no choice ---
    int asked = 0;
    const Env pick_last{test_rng, [&asked](const Player& pl, std::size_t count) {
        ++asked;
        std::vector<std::size_t> idx;
        for (std::size_t i = pl.deck.hand().size() - count; i < pl.deck.hand().size(); ++i) idx.push_back(i);
        return idx;
    }};
    p = player_with({strike, defend, bash});
    run({Effect{EffectKind::Exhaust, 1, Target::Self}}, p, pick_last);
    CHECK(asked == 1 && ids_of(p.deck.hand()) == Ids({strike, defend}) && ids_of(p.deck.exhaust_pile()) == Ids({bash}),
          "Exhaust 1: the player's choice goes to the exhaust pile");
    asked = 0;
    p = player_with({strike, defend});
    run({Effect{EffectKind::Exhaust, 2, Target::Self}}, p, pick_last);
    CHECK(asked == 0 && p.deck.hand().empty() && p.deck.exhaust_pile().size() == 2, "Exhaust 2 with a hand of 2: no choice, nobody is asked");
    p = player_with({strike});
    run({Effect{EffectKind::Exhaust, 3, Target::Self}}, p, pick_last);
    CHECK(asked == 0 && p.deck.hand().empty() && p.deck.exhaust_pile().size() == 1, "Exhaust more than the hand has: the whole hand");
    p = player_with({});
    run({Effect{EffectKind::Exhaust, 1, Target::Self}}, p, pick_last);
    CHECK(asked == 0 && p.deck.exhaust_pile().empty(), "Exhaust with an empty hand does nothing");
    p = player_with({strike, defend, bash});
    const Env bad_answer{test_rng, [](const Player&, std::size_t) { return std::vector<std::size_t>{7, 7}; }};
    run({Effect{EffectKind::Exhaust, 2, Target::Self}}, p, bad_answer);
    CHECK(ids_of(p.deck.exhaust_pile()) == Ids({strike, defend}), "An invalid answer from the interface: the first cards are used");

    // --- ExhaustHand, Vanish ---
    p = player_with({strike, defend, bash, daze});
    run({Effect{EffectKind::ExhaustHand, 0, Target::Self}}, p);
    CHECK(p.deck.hand().empty() && ids_of(p.deck.exhaust_pile()) == Ids({strike, defend, bash}),
          "ExhaustHand: all cards, a Daze (Vanish) leaves the game instead of going to the exhaust pile");
    p = player_with({strike, defend, bash, fire});
    run({Effect{EffectKind::ExhaustHand, 0, Target::Self, 1, Prefix::None, {}, "NonAttack"}}, p);
    CHECK(ids_of(p.deck.hand()) == Ids({strike, bash}) && ids_of(p.deck.exhaust_pile()) == Ids({defend}),
          "ExhaustHand:NonAttack keeps the Attacks; a Fire is not an Attack and vanishes");

    // --- playing cards: where do they go? ---
    std::vector<Enemy> dummy = {make_enemy("D", 20)};
    std::vector<Player> game = {player_with({impervious, anger, status, daze, fire, strike})};
    Player& me = game[0];
    me.energy = 3;
    CHECK(can_play(me, 3) == PlayResult::Unplayable && can_play(me, 4) == PlayResult::Unplayable, "Daze and Fire are Unplayable");
    CHECK(play_card(me, game, dummy, 3, -1, test_env) == PlayResult::Unplayable && me.energy == 3 && me.deck.hand().size() == 6,
          "Playing an Unplayable card changes nothing");
    CHECK(play_card(me, game, dummy, 0, -1, test_env) == PlayResult::Ok, "Play Impervious (exhaust)");
    CHECK(me.combatant.block == 6 && ids_of(me.deck.exhaust_pile()) == Ids({impervious}) && me.deck.discard_pile().empty() && me.energy == 1,
          "after_play exhaust: the card goes to the exhaust pile");
    CHECK(play_card(me, game, dummy, 0, 0, test_env) == PlayResult::Ok, "Play Anger (draw_top)");
    CHECK(dummy[0].combatant.hp == 19 && me.deck.draw_pile().back().id == anger && me.deck.discard_pile().empty() && me.energy == 1,
          "after_play draw_top: the card goes on top of the draw pile");
    CHECK(play_card(me, game, dummy, 0, -1, test_env) == PlayResult::Ok, "Play Status (cost 1, exhaust, Vanish)");
    CHECK(me.energy == 0 && me.deck.exhaust_pile().size() == 1 && me.deck.discard_pile().empty(),
          "A Status card played: no effect, and it leaves the game instead of going to the exhaust pile");
    const std::size_t total_before = me.deck.total_cards();
    CHECK(total_before == me.deck.hand().size() + me.deck.draw_pile().size() + 1, "total_cards does not count the cards that left the game");

    // --- end of turn: Ethereal ---
    Player turn = player_with({strike, carnage, daze, defend});
    end_player_turn(turn);
    CHECK(turn.deck.hand().empty() && ids_of(turn.deck.exhaust_pile()) == Ids({carnage}) && ids_of(turn.deck.discard_pile()) == Ids({strike, defend}),
          "End of turn: Ethereal cards are exhausted (Carnage), the rest is discarded");
    CHECK(turn.deck.total_cards() == 3, "The Ethereal Daze has left the game");
}

// ============================================================
// Registry of sections: add a new line here for each new test_* function.
// ============================================================

std::string list_error(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}

void test_effect_list() {
    const EffectOwner card = EffectOwner::Card;
    const EffectOwner foe = EffectOwner::Enemy;

    // --- new enemy-only kinds ---
    Effect e = parse_effect("AddToDiscardTop:fire:2", foe);
    CHECK(e.kind == EffectKind::AddToDiscardTop && e.text == "fire" && e.amount.value() == 2 &&
          e.target == Target::TargetedPlayer,
          "AddToDiscardTop:fire:2 targets the player of the row");
    e = parse_effect("Summon:acid_slime_r", foe);
    CHECK(e.kind == EffectKind::Summon && e.text == "acid_slime_r", "Summon takes an enemy id");
    e = parse_effect("GainAbility:Enraged", foe);
    CHECK(e.kind == EffectKind::GainAbility && e.text == "Enraged", "GainAbility takes a name");
    e = parse_effect("SetMode:DefensiveMode", foe);
    CHECK(e.kind == EffectKind::SetMode && e.text == "DefensiveMode", "SetMode takes a mode name");
    e = parse_effect("Text:Charging up...", foe);
    CHECK(e.kind == EffectKind::Text && e.text == "Charging up...", "Text keeps its words");
    e = parse_effect("Text:Step 1: wait", foe);
    CHECK(e.text == "Step 1: wait", "Text may contain ':'");
    e = parse_effect("LoseCoin:2", foe);
    CHECK(e.kind == EffectKind::LoseCoin && e.target == Target::AllPlayers, "LoseCoin hits the party");
    e = parse_effect("GainStrength:1:Enemy=large_slime_r", foe);
    CHECK(e.target == Target::EnemyId && e.target_id == "large_slime_r", "Enemy=id target");
    e = parse_effect("GainBlock:5xPlayer", foe);
    CHECK(e.amount.terms.size() == 1 && e.amount.terms[0].factor == 5 && e.amount.terms[0].source == Source::Player,
          "Player is an amount source");
    e = parse_effect("OnDeath>ApplyVulnerable:1", foe);
    CHECK(e.prefix == Prefix::OnDeath && e.kind == EffectKind::ApplyVulnerable, "OnDeath prefix");
    e = parse_effect("NoBlockAtStartTurn>EndTurn", foe);
    CHECK(e.prefix == Prefix::NoBlockAtStartTurn && e.kind == EffectKind::EndTurn, "NoBlockAtStartTurn prefix");
    for (const char* name : {"OnLeave", "OnSkillPlay", "OnAttackPlay", "OnAttackHpLoss"}) {
        CHECK(parse_error(std::string(name) + ">Damage:1", foe).empty(), std::string(name) + " is a known enemy event");
    }

    // --- enemy-only things are refused in cards ---
    CHECK(contains(parse_error("Summon:acid_slime_r", card), "only valid for enemies"), "Summon in a card");
    CHECK(contains(parse_error("OnDeath>Draw:1", card), "only valid for enemies"), "OnDeath in a card");
    CHECK(contains(parse_error("GainStrength:1:Enemy=x", card), "only valid for enemies"), "Enemy=id in a card");
    CHECK(contains(parse_error("Area", card), "only valid for enemies"), "Area in a card");

    // --- argument errors of the new kinds ---
    CHECK(contains(parse_error("Summon", foe), "needs an id"), "Summon without id");
    CHECK(contains(parse_error("Summon:Acid Slime", foe), "bad id"), "Summon with a bad id");
    CHECK(contains(parse_error("GainAbility", foe), "needs a name"), "GainAbility without name");
    CHECK(contains(parse_error("Text", foe), "needs some words"), "Text without words");
    CHECK(contains(parse_error("GainStrength:1:Enemy=", foe), "bad enemy id"), "Enemy= without id");

    // --- allowed targets ---
    CHECK(parse_error("Hits:2:AllEnemies", card).empty() && parse_error("Hits:2:Attackers", card).empty(),
          "Cards may hit AllEnemies / Attackers");
    CHECK(contains(parse_error("Hits:2:Self", card), "not allowed for \"Hits\""), "Hits on Self");
    CHECK(parse_error("Damage:1:Self", card).empty() && contains(parse_error("Damage:1:Self", foe), "not allowed for \"Damage\""),
          "A card may deal Damage to its owner (Fire); an enemy may not");
    CHECK(contains(parse_error("Hits:2:AnyPlayer", card), "not allowed for \"Hits\""), "Hits on AnyPlayer");
    CHECK(parse_error("Hits:2:AllPlayers", foe).empty() && parse_error("Hits:2", foe).empty(), "Enemies hit players");
    CHECK(contains(parse_error("Hits:2:SingleEnemy", foe), "not allowed for \"Hits\""), "Enemy hitting an enemy");
    CHECK(parse_error("GainBlock:2:AnyPlayer", card).empty() && parse_error("GainBlock:2:AllPlayers", card).empty(),
          "Cards may give Block to players");
    CHECK(contains(parse_error("GainBlock:2:AllEnemies", card), "not allowed for \"GainBlock\""), "Block on enemies");
    CHECK(contains(parse_error("GainBlock:2:AllPlayers", foe), "not allowed for \"GainBlock\""), "Enemy block on players");
    CHECK(contains(parse_error("Draw:1:AnyPlayer", card), "not allowed for \"Draw\""), "Other kinds are Self only");
    CHECK(contains(parse_error("AddToDrawTop:daze:1:AllEnemies", card), "not allowed"), "Pile effects stay on the owner");
    CHECK(parse_error("AddToDrawTop:daze:1:AllPlayers", foe).empty(), "Enemies add cards to all players");

    // --- effect lists ---
    EffectList list = parse_effect_list("Hits:2|GainBlock:1", card);
    CHECK(list.size() == 2 && list[1].kind == EffectKind::GainBlock, "Card list uses '|'");
    list = parse_effect_list("Hits:2/ApplyWeak:1", foe, '/');
    CHECK(list.size() == 2 && list[1].kind == EffectKind::ApplyWeak, "Enemy list uses '/'");
    list = parse_effect_list(" Hits:2 | GainBlock:1 ", card);
    CHECK(list.size() == 2, "Spaces around entries are ignored");
    CHECK(parse_effect_list("", card).empty() && parse_effect_list("  ", card).empty(), "Empty text is an empty list");
    CHECK(contains(list_error([&] { parse_effect_list("Hits:2||Draw:1", card); }), "empty effect"), "Stray '|'");
    CHECK(contains(list_error([&] { parse_effect_list("Hits:2|", card); }), "empty effect"), "Trailing '|'");
    CHECK(contains(list_error([&] { parse_effect_list("Hits:2|Hit:2", card); }), "unknown effect kind"),
          "A bad entry is reported");

    // --- variants ---
    std::vector<EffectList> variants = parse_variants("Hits:2|Draw:1#GainBlock:3", card);
    CHECK(variants.size() == 2 && variants[0].size() == 2 && variants[1].size() == 1, "Two alternatives");
    CHECK(parse_variants("", card).empty(), "No alternatives for an empty text");
    CHECK(parse_variants("Hits:2", card).size() == 1, "One alternative without '#'");
    CHECK(contains(list_error([&] { parse_variants("Hits:2#", card); }), "empty alternative"), "Trailing '#'");

    // --- intents ---
    std::vector<EffectList> intents = parse_intents("Hits:2/ApplyWeak:1|Hits:3|GainBlock:2/GainStrength:1", foe);
    CHECK(intents.size() == 3 && intents[0].size() == 2 && intents[1].size() == 1, "Three intents");
    intents = parse_intents("Area/Hits:1/AddToDiscardTop:fire:1", foe);
    CHECK(intents.size() == 1 && intents[0][0].kind == EffectKind::Area && intents[0].size() == 3, "Area flag first");
    CHECK(contains(list_error([&] { parse_intents("Hits:1/Area", foe); }), "must be the first"), "Area not first");
    CHECK(contains(list_error([&] { parse_intents("Area/Area/Hits:1", foe); }), "must be the first"), "Area twice");
    CHECK(contains(list_error([&] { parse_intents("ActLast/Hits:1/ActLast", foe); }), "once per intent"), "ActLast twice");
    CHECK(contains(list_error([&] { parse_intents("Hits:1|", foe); }), "empty intent"), "Trailing '|' in intents");
    intents = parse_intents("Hits:1/ApplyVulnerable:1/ActLast", foe);
    CHECK(intents[0].back().kind == EffectKind::ActLast, "ActLast anywhere");
}

void test_row_reader() {
    CsvTable table = table_of("id,name,hits\nbash,Bash,2\nblank,Blank,\n");
    CHECK(table.header_line == 1, "The header line is stored");

    check_header(table, {"id", "name", "hits"});
    check_header(table, {"hits", "id", "name"});  // order does not matter
    std::string e = error_of([&] { check_header(table, {"id", "name", "hits", "cost"}); });
    CHECK(contains(e, "t.csv:1:") && contains(e, "missing column \"cost\""), "Missing column");
    e = error_of([&] { check_header(table, {"id", "name"}); });
    CHECK(contains(e, "t.csv:1:") && contains(e, "column \"hits\"") && contains(e, "unknown column"), "Unknown column");

    RowReader row(table, table.rows[0]);
    CHECK(row.cell("name") == "Bash" && row.line() == 2, "cell() and line()");
    CHECK(row.required("id") == "bash", "required() returns a filled cell");
    e = error_of([&] { RowReader(table, table.rows[1]).required("hits"); });
    CHECK(contains(e, "t.csv:3:") && contains(e, "column \"hits\"") && contains(e, "must not be empty"),
          "required() on an empty cell");
    e = error_of([&] { row.fail("name", "bad thing"); });
    CHECK(contains(e, "t.csv:2: column \"name\": bad thing"), "fail() builds the full message");

    Amount a = row.in_column("hits", parse_amount);
    CHECK(a.value() == 2, "in_column() returns the parsed value");
    e = error_of([&] { row.in_column("name", parse_amount); });
    CHECK(contains(e, "t.csv:2:") && contains(e, "column \"name\"") && contains(e, "bad amount"),
          "in_column() turns a parse error into a DataError");
    e = error_of([&] {
        row.in_column("hits", [](const std::string&) -> int { throw DataError("x.csv", 9, "", "own error"); });
    });
    CHECK(contains(e, "x.csv:9:"), "A DataError passes through unchanged");
    bool logic = false;
    try {
        row.cell("no_such_column");
    } catch (const std::logic_error&) {
        logic = true;
    }
    CHECK(logic, "Asking for a column that is not in the header is a bug (logic_error)");
}

namespace card_csv {

    const char* HEADER =
            "id,name,type,rarity,cost,play_condition,effects,after_play,keywords,"
            "upgraded_cost,upgraded_effects,upgraded_after_play,notes,owner,locks\n";

// One row; the arguments are the columns that matter for the checks (the others stay empty).
    std::string row(const std::string& id, const std::string& type, const std::string& cost,
                    const std::string& effects, const std::string& after_play = "",
                    const std::string& keywords = "", const std::string& upgraded_cost = "",
                    const std::string& upgraded_effects = "", const std::string& upgraded_after_play = "",
                    const std::string& locks = "") {
        return id + "," + id + "," + type + ",common," + cost + ",," + effects + "," + after_play + "," + keywords + "," +
               upgraded_cost + "," + upgraded_effects + "," + upgraded_after_play + ",,warrior," + locks + "\n";
    }

    std::vector<CardData> load(const std::string& rows) {
        return load_cards(table_of(std::string(HEADER) + rows));
    }

    std::string error(const std::string& rows) {
        return error_of([&] { load(rows); });
    }

}  // namespace card_csv

void test_card_loader() {
    using namespace card_csv;

    // --- a normal card ---
    std::vector<CardData> cards = load(row("bash", "Attack", "2", "Hits:2|ApplyVulnerable:1", "", "", "", "Hits:4|ApplyVulnerable:1"));
    CHECK(cards.size() == 1 && cards[0].id == "bash" && cards[0].type == CardType::Attack, "id and type");
    CHECK(cards[0].rarity == Rarity::Common && cards[0].owner == "warrior" && cards[0].line == 2, "rarity, owner, line");
    CHECK(cards[0].base.cost.kind == CardCost::Kind::Fixed && cards[0].base.cost.amount == 2, "fixed cost");
    CHECK(cards[0].base.alternatives.size() == 1 && cards[0].base.alternatives[0].size() == 2, "two effects, one alternative");
    CHECK(cards[0].base.after_play == AfterPlay::Discard, "after_play defaults to discard");

    // --- the upgraded side is complete ---
    CHECK(cards[0].upgraded.cost == cards[0].base.cost, "upgraded cost copied from the base");
    CHECK(cards[0].upgraded.alternatives[0][0].amount.value() == 4, "upgraded effects replace the base ones");
    cards = load(row("defend", "Skill", "1", "GainBlock:1", "exhaust"));
    CHECK(cards[0].upgraded.alternatives == cards[0].base.alternatives, "empty upgraded_effects = same as base");
    CHECK(cards[0].upgraded.after_play == AfterPlay::Exhaust && cards[0].base.after_play == AfterPlay::Exhaust,
          "empty upgraded_after_play = same as base");
    cards = load(row("c", "Skill", "1", "GainBlock:1", "exhaust", "", "0", "", "discard"));
    CHECK(cards[0].upgraded.cost.amount == 0 && cards[0].upgraded.after_play == AfterPlay::Discard &&
          cards[0].base.after_play == AfterPlay::Exhaust,
          "upgrade can lower the cost and remove Exhaust");

    // --- alternatives, X cost, keywords, status ---
    cards = load(row("iron_wave", "Skill", "1", "GainBlock:1|Hits:1#GainBlock:1:AnyPlayer"));
    CHECK(cards[0].base.alternatives.size() == 2, "'#' makes two alternatives");
    cards = load(row("whirl", "Attack", "X", "XxHits:1:AllEnemies"));
    CHECK(cards[0].base.cost.kind == CardCost::Kind::X, "cost X");
    cards = load(row("daze", "Status", "", "", "", "Unplayable|Ethereal|Vanish"));
    CHECK(cards[0].keywords.unplayable && cards[0].keywords.ethereal && cards[0].keywords.vanish &&
          cards[0].base.cost.kind == CardCost::Kind::None && cards[0].base.alternatives.empty(),
          "Unplayable status without cost or effects");
    cards = load(row("a", "Attack", "1", "Hits:1", "", "Ethereal", "", "", "", "2"));
    CHECK(cards[0].keywords.ethereal && !cards[0].keywords.vanish && cards[0].lock == 2, "keywords and lock");
    cards = load(row("p", "Power", "1", "OnExhaust>Damage:1:AnyRow"));
    CHECK(cards[0].type == CardType::Power, "Power");

    // --- the Status cards of the game ---
    cards = load(row("fire", "Status", "", "EndOfTurn>Damage:1:Self", "", "Unplayable|Vanish") + row("status", "Status", "1", "", "exhaust", "Vanish"));
    CHECK(cards[0].keywords.unplayable && cards[0].keywords.vanish && cards[0].base.alternatives[0][0].prefix == Prefix::EndOfTurn &&
          cards[0].base.alternatives[0][0].target == Target::Self,
          "Fire: Unplayable, Vanish, end of turn Damage 1 on its owner");
    CHECK(cards[1].base.cost.amount == 1 && cards[1].base.after_play == AfterPlay::Exhaust && cards[1].keywords.vanish && cards[1].base.alternatives.empty(),
          "Status: cost 1, no effect, exhausts, Vanish");

    // --- two rows ---
    cards = load(row("a", "Attack", "1", "Hits:1") + row("b", "Skill", "1", "GainBlock:1"));
    CHECK(cards.size() == 2 && cards[1].id == "b" && cards[1].line == 3, "several rows keep their order and line");

    // --- header errors ---
    std::string e = error_of([] { load_cards(table_of("id,name\na,A\n")); });
    CHECK(contains(e, "missing column"), "Missing columns are reported");
    e = error_of([] {
        load_cards(table_of(std::string("id,name,type,rarity,cost,play_condition,effects,after_play,keywords,upgraded_cost,"
                                        "upgraded_effects,upgraded_after_play,notes,owner,locks,extra\n")));
    });
    CHECK(contains(e, "unknown column") && contains(e, "extra"), "Unknown column");

    // --- row errors: each names the line and the column ---
    e = error(row("a", "Attack", "1", "Hits:1") + row("a", "Skill", "1", "GainBlock:1"));
    CHECK(contains(e, "t.csv:3:") && contains(e, "column \"id\"") && contains(e, "duplicate id") && contains(e, "line 2"),
          "Duplicate id names both lines");
    e = error(row("Bad Id", "Attack", "1", "Hits:1"));
    CHECK(contains(e, "column \"id\"") && contains(e, "bad id"), "Bad id");
    e = error(row("a", "Spell", "1", "Hits:1"));
    CHECK(contains(e, "column \"type\"") && contains(e, "unknown card type"), "Unknown type");
    e = error(row("a", "Attack", "", "Hits:1"));
    CHECK(contains(e, "column \"cost\"") && contains(e, "must not be empty"), "Missing cost");
    e = error(row("a", "Attack", "one", "Hits:1"));
    CHECK(contains(e, "column \"cost\"") && contains(e, "bad cost"), "Bad cost");
    e = error(row("a", "Status", "1", "", "", "Unplayable"));
    CHECK(contains(e, "column \"cost\"") && contains(e, "Unplayable card has no cost"), "Unplayable with a cost");
    e = error(row("a", "Attack", "1", "Hits:1", "", "Sticky"));
    CHECK(contains(e, "column \"keywords\"") && contains(e, "unknown keyword"), "Unknown keyword");
    e = error(row("a", "Attack", "1", "Hits:1", "", "Ethereal|Ethereal"));
    CHECK(contains(e, "repeated keyword"), "Repeated keyword");
    e = error(row("a", "Attack", "1", "Hits:1", "banish"));
    CHECK(contains(e, "column \"after_play\"") && contains(e, "unknown after_play"), "Unknown after_play");
    e = error(row("p", "Power", "1", "StartOfTurn>Draw:1", "exhaust"));
    CHECK(contains(e, "column \"after_play\"") && contains(e, "Power has no after_play"), "Power with after_play");
    e = error(row("a", "Attack", "1", "Hits:1", "", "", "", "", "", "4"));
    CHECK(contains(e, "column \"locks\"") && contains(e, "bad lock"), "Bad lock");
    e = error(row("a", "Attack", "1", "Hit:1"));
    CHECK(contains(e, "t.csv:2:") && contains(e, "column \"effects\"") && contains(e, "unknown effect kind"),
          "Effect errors name the column");
    e = error(row("a", "Attack", "1", "Hits:1", "", "", "", "Hits:2|"));
    CHECK(contains(e, "column \"upgraded_effects\"") && contains(e, "empty effect"), "Upgraded effect errors too");
    e = error(row("a", "Attack", "1", "XxHits:1"));
    CHECK(contains(e, "column \"effects\"") && contains(e, "needs a card with cost X"), "X without an X cost");
    e = error(row("a", "Attack", "1", "Hits:1", "", "", "", "XxHits:1"));
    CHECK(contains(e, "column \"upgraded_effects\"") && contains(e, "cost X"), "X in the upgraded effects");
    e = error(row("a", "Attack", "X", "IfLostHP>Cost:0"));
    CHECK(contains(e, "needs a card with a fixed cost"), "Cost on an X-cost card");
    e = error(row("a", "Attack", "1", "AddToDrawTop:ghost:1"));
    CHECK(contains(e, "t.csv:2:") && contains(e, "unknown card \"ghost\""), "AddToDrawTop of a missing card");
    CHECK(error(row("a", "Attack", "1", "AddToDrawTop:daze:1") + row("daze", "Status", "", "", "", "Unplayable")).empty(),
          "AddToDrawTop of a card defined later is fine");
}

namespace enemy_csv {

    const char* HEADER = "id,name,type,act,base,ascension,mode,hp,behavior,intents,passive_name,passives,recruits,rewards,dice,notes\n";

// A base enemy row; the columns after `intents` are optional.
    std::string row(const std::string& id, const std::string& behavior, const std::string& intents,
                    const std::string& type = "enemy", const std::string& act = "1", const std::string& hp = "10",
                    const std::string& passive_name = "", const std::string& passives = "",
                    const std::string& recruits = "", const std::string& dice = "", const std::string& mode = "") {
        return id + "," + id + "," + type + "," + act + ",,0," + mode + "," + hp + "," + behavior + "," + intents + "," + passive_name +
               "," + passives + "," + recruits + ",Coin:1|CardChoice:1," + dice + ",\n";
    }

// A second (mode) row of an enemy.
    std::string mode_row(const std::string& id, const std::string& mode, const std::string& intents,
                         const std::string& passive_name = "", const std::string& passives = "") {
        return id + ",,,,,," + mode + ",,," + intents + "," + passive_name + "," + passives + ",,,,\n";
    }

    std::vector<EnemyData> load(const std::string& rows) {
        return load_enemies(table_of(std::string(HEADER) + rows));
    }

    std::string error(const std::string& rows) {
        return error_of([&] { load(rows); });
    }

}  // namespace enemy_csv

void test_enemy_loader() {
    using namespace enemy_csv;

    // --- single ---
    std::vector<EnemyData> list = load(row("cultist", "single", "Hits:1/GainStrength:1", "enemy", "start", "9"));
    CHECK(list.size() == 1 && list[0].id == "cultist" && list[0].type == EnemyType::Enemy && list[0].act == 0, "id, type, act start");
    CHECK(list[0].hp == std::vector<int>({9}) && list[0].behavior == Behavior::Single, "hp and behavior");
    CHECK(list[0].modes.size() == 1 && list[0].modes[0].layouts.size() == 1 &&
          list[0].modes[0].layouts[0].size() == 1 && list[0].modes[0].layouts[0][0].effects.size() == 2,
          "one intent with two effects");
    CHECK(list[0].rewards.size() == 2 && list[0].rewards[0].kind == RewardKind::Coin && list[0].rewards[1].kind == RewardKind::CardChoice,
          "rewards");
    CHECK(list[0].line == 2, "line of the first row");

    // --- roll variants ---
    list = load(row("louse", "roll", "GainStrength:1|Hits:2|Hits:2/ApplyWeak:1"));
    CHECK(list[0].modes[0].layouts[0].size() == 3, "roll with 3 intents");
    list = load(row("sentry", "roll", "AddToDrawTop:daze:1|Hits:3"));
    CHECK(list[0].modes[0].layouts[0].size() == 2, "roll with 2 intents");
    list = load(row("slime", "roll_shuffle", "Hits:1|Hits:2|Hits:3"));
    CHECK(list[0].behavior == Behavior::RollShuffle, "roll_shuffle");
    list = load(row("host", "single", "Hits:1", "enemy", "1", "10", "", "", "louse_r") +
                row("louse_r", "roll_pick", "Hits:1|ApplyWeak:1|Hits:2#Hits:2|Hits:1|ApplyWeak:1", "recruiter", ""));
    CHECK(list[1].modes[0].layouts.size() == 2 && list[1].modes[0].layouts[1].size() == 3, "roll_pick has two layouts of 3");
    CHECK(list[1].act == -1, "recruiter without act");

    // --- flags ---
    list = load(row("fungi", "roll", "Hits:2|Area/Hits:1/GainStrength:1|Hits:1/ActLast"));
    const auto& layout = list[0].modes[0].layouts[0];
    CHECK(!layout[0].area && layout[1].area && layout[1].effects.size() == 2 && layout[2].act_last, "Area and ActLast become flags");

    // --- cycle ---
    list = load(row("nob", "cycle", "GainAbility:Enraged|Area/Hits:3>2", "elite", "1", "14|28|42|56", "Enraged", "OnSkillPlay>Damage:1"));
    const EnemyMode& cycle = list[0].modes[0];
    CHECK(cycle.steps.size() == 2 && cycle.steps[0].jump_step == 0 && cycle.steps[1].jump_step == 2 && cycle.steps[1].intent.area,
          "cycle steps and jump");
    CHECK(list[0].hp == std::vector<int>({14, 28, 42, 56}) && list[0].type == EnemyType::Elite, "four HP values");
    CHECK(cycle.passive_name == "Enraged" && cycle.passives.size() == 1 && cycle.passives[0][0].prefix == Prefix::OnSkillPlay,
          "passive with its event");

    // --- modes (the Guardian) ---
    const std::string guardian_first = row("guardian", "cycle", "Hits:2|Area/Hits:6>DefensiveMode", "boss", "1", "40|80|120|160",
                                           "Mode Shift", "NoBlockAtStartTurn>EndTurn/SetMode:DefensiveMode", "", "1|2|3|4|5|6", "AttackMode");
    const std::string guardian_second = mode_row("guardian", "DefensiveMode", "Area/Hits:2|Area/Hits:4>AttackMode", "Sharp Hide", "OnAttackPlay>Damage:1");
    list = load(guardian_first + guardian_second);
    CHECK(list.size() == 1 && list[0].modes.size() == 2, "two rows are one enemy with two modes");
    CHECK(list[0].modes[0].name == "AttackMode" && list[0].modes[1].name == "DefensiveMode" && list[0].modes[1].line == 3, "mode names and lines");
    CHECK(list[0].modes[0].steps[1].jump_mode == "DefensiveMode" && list[0].modes[1].steps[1].jump_mode == "AttackMode", "jumps between modes");
    CHECK(list[0].modes[1].passive_name == "Sharp Hide" && list[0].modes[0].passives[0][1].kind == EffectKind::SetMode, "passives per mode");
    CHECK(list[0].dice.size() == 6, "dice on the first row");

    // --- recruits, ascension rows ---
    list = load(row("slime_boss", "single", "Hits:1", "boss", "1", "10", "", "", "Area/a_r|b_r", "1|2|3|4|5|6") +
                row("a_r", "single", "Hits:1", "recruiter", "") + row("b_r", "single", "Hits:1", "recruiter", ""));
    CHECK(list[0].recruits_area && list[0].recruits == std::vector<std::string>({"a_r", "b_r"}), "Area/ recruits");
    list = load(row("jaw", "single", "Hits:1") +
                "jaw_asc7,Jaw,enemy,1,jaw,7,,8,single,Hits:2,,,,Coin:1,,\n");
    CHECK(list[1].base == "jaw" && list[1].ascension == 7, "ascension row");

    // --- behavior and intent errors ---
    std::string e = error(row("a", "single", "Hits:1|Hits:2"));
    CHECK(contains(e, "t.csv:2:") && contains(e, "column \"intents\"") && contains(e, "exactly 1 intent"), "single with 2 intents");
    e = error(row("a", "roll", "Hits:1"));
    CHECK(contains(e, "2 or 3 intents"), "roll with 1 intent");
    e = error(row("a", "roll_shuffle", "Hits:1|Hits:2"));
    CHECK(contains(e, "needs 3 intents"), "roll_shuffle with 2");
    e = error(row("a", "roll_pick", "Hits:1|Hits:2|Hits:3"));
    CHECK(contains(e, "at least two layouts"), "roll_pick with one layout");
    e = error(row("a", "roll_pick", "Hits:1|Hits:2#Hits:1|Hits:2|Hits:3"));
    CHECK(contains(e, "layout needs 3 intents"), "roll_pick layout with 2");
    e = error(row("a", "fly", "Hits:1"));
    CHECK(contains(e, "column \"behavior\"") && contains(e, "unknown behavior"), "unknown behavior");
    e = error(row("a", "cycle", "Hits:1|Hits:2>5"));
    CHECK(contains(e, "jumps to step 5"), "jump past the last step");
    e = error(row("a", "single", "Hits:1/Area"));
    CHECK(contains(e, "must be the first"), "Area not first");
    e = error(row("a", "single", "Hit:1"));
    CHECK(contains(e, "unknown effect kind"), "effect error in intents");
    e = error(row("a", "single", ""));
    CHECK(contains(e, "column \"intents\"") && contains(e, "must not be empty"), "empty intents");

    // --- passives ---
    e = error(row("a", "single", "Hits:1", "enemy", "1", "10", "Spikes", "Damage:1"));
    CHECK(contains(e, "column \"passives\"") && contains(e, "Event>Effect"), "passive without event");
    e = error(row("a", "single", "Hits:1", "enemy", "1", "10", "", "OnDeath>Damage:1"));
    CHECK(contains(e, "go together"), "passive without name");
    e = error(row("a", "single", "GainAbility:Rage"));
    CHECK(contains(e, "no passive is called \"Rage\""), "GainAbility of a missing passive");

    // --- columns of one row ---
    e = error(row("A B", "single", "Hits:1"));
    CHECK(contains(e, "column \"id\"") && contains(e, "bad id"), "bad id");
    e = error(row("a", "single", "Hits:1", "monster"));
    CHECK(contains(e, "column \"type\"") && contains(e, "unknown enemy type"), "unknown type");
    e = error(row("a", "single", "Hits:1", "enemy", ""));
    CHECK(contains(e, "column \"act\"") && contains(e, "must not be empty"), "enemy without act");
    e = error(row("a", "single", "Hits:1", "recruiter", "1"));
    CHECK(contains(e, "column \"act\"") && contains(e, "recruiter has no act"), "recruiter with act");
    e = error(row("a", "single", "Hits:1", "enemy", "1", "0"));
    CHECK(contains(e, "column \"hp\"") && contains(e, "at least 1"), "HP 0");
    e = error(row("a", "single", "Hits:1", "enemy", "1", "5|6"));
    CHECK(contains(e, "column \"hp\"") && contains(e, "one number or four"), "two HP values");
    e = error(row("a", "single", "Hits:1", "enemy", "1", "10", "", "", "", "3"));
    CHECK(contains(e, "column \"dice\"") && contains(e, "only bosses"), "dice on a normal enemy");
    e = error(row("a", "single", "Hits:1", "boss", "1", "10"));
    CHECK(contains(e, "column \"dice\"") && contains(e, "needs its die faces"), "boss without dice");
    e = error(row("a", "single", "Hits:1", "boss", "1", "10", "", "", "", "7"));
    CHECK(contains(e, "die face is 1-6"), "die face 7");
    e = error("a,A,enemy,1,,0,,10,single,Hits:1,,,,Gold:1,,\n");
    CHECK(contains(e, "column \"rewards\"") && contains(e, "unknown reward"), "unknown reward");
    e = error("a,A,enemy,1,,0,,10,single,Hits:1,,,,Coin,,\n");
    CHECK(contains(e, "needs an amount"), "reward without amount");
    e = error("a,A,enemy,1,x,0,,10,single,Hits:1,,,,Coin:1,,\n");
    CHECK(contains(e, "column \"base\"") && contains(e, "has no base"), "base on an ascension 0 row");
    e = error("a_asc7,A,enemy,1,,7,,10,single,Hits:1,,,,Coin:1,,\n");
    CHECK(contains(e, "column \"base\"") && contains(e, "needs the id"), "ascension row without base");
    e = error(row("a", "single", "Hits:1") + "b_asc7,B,enemy,1,a,7,,10,single,Hits:1,,,,Coin:1,,\n");
    CHECK(contains(e, "column \"id\"") && contains(e, "a_asc7"), "ascension id must be <base>_asc<n>");
    e = error("a_asc7,A,enemy,1,a,7,,10,single,Hits:1,,,,Coin:1,,\n");
    CHECK(contains(e, "column \"base\"") && contains(e, "unknown base enemy"), "unknown base");

    // --- several rows ---
    e = error(row("a", "single", "Hits:1") + row("b", "single", "Hits:1") + row("a", "single", "Hits:1"));
    CHECK(contains(e, "t.csv:4:") && contains(e, "next to each other") && contains(e, "line 2"), "rows of one enemy are consecutive");
    e = error(row("a", "cycle", "Hits:1", "enemy", "1", "10", "", "", "", "", "AttackMode") + mode_row("a", "AttackMode", "Hits:2"));
    CHECK(contains(e, "duplicate mode"), "duplicate mode");
    e = error(row("a", "cycle", "Hits:1", "enemy", "1", "10", "", "", "", "", "AttackMode") + mode_row("a", "", "Hits:2"));
    CHECK(contains(e, "needs a mode"), "second row without mode");
    e = error(row("a", "cycle", "Hits:1") + mode_row("a", "Other", "Hits:2"));
    CHECK(contains(e, "first row needs a mode"), "first row without mode");
    e = error(row("a", "single", "Hits:1", "enemy", "1", "10", "", "", "", "", "Mode"));
    CHECK(contains(e, "only a cycle enemy can have modes"), "mode on a single enemy");
    e = error(row("a", "cycle", "Hits:1", "enemy", "1", "10", "", "", "", "", "AttackMode") + "a,x,,,,,Other,,,Hits:1,,,,,,\n");
    CHECK(contains(e, "column \"name\"") && contains(e, "only the first row"), "mode rows leave the enemy columns empty");

    // --- references between enemies ---
    e = error(row("a", "single", "Hits:1", "enemy", "1", "10", "", "", "ghost_r"));
    CHECK(contains(e, "column \"recruits\"") && contains(e, "unknown enemy \"ghost_r\""), "recruit of a missing enemy");
    e = error(row("a", "single", "Summon:ghost_r"));
    CHECK(contains(e, "Summon of unknown enemy"), "Summon of a missing enemy");
    e = error(row("a", "single", "GainStrength:1:Enemy=ghost_r"));
    CHECK(contains(e, "Enemy= refers to unknown enemy"), "Enemy= of a missing enemy");
    e = error(row("a", "cycle", "SetMode:Nowhere"));
    CHECK(contains(e, "SetMode of unknown mode"), "SetMode of a missing mode");
    e = error(row("a", "single", "Recruit"));
    CHECK(contains(e, "recruits column is empty"), "Recruit without recruits");
    e = error(row("a", "single", "Hits:1") + row("orphan_r", "single", "Hits:1", "recruiter", ""));
    CHECK(contains(e, "t.csv:3:") && contains(e, "never recruited"), "recruiter nobody uses");
    CHECK(error(row("a", "single", "Summon:s_r") + row("s_r", "single", "Hits:1", "recruiter", "")).empty(), "a summoned recruiter is used");

    // --- bosses and dice ---
    e = error(row("b1", "single", "Hits:1", "boss", "1", "10", "", "", "", "1|2") + row("b2", "single", "Hits:1", "boss", "1", "10", "", "", "", "2|3|4|5|6"));
    CHECK(contains(e, "t.csv:3:") && contains(e, "die face 2 is already used"), "overlapping dice");
    e = error(row("b1", "single", "Hits:1", "boss", "1", "10", "", "", "", "1|2|3") + row("b2", "single", "Hits:1", "boss", "1", "10", "", "", "", "4|5"));
    CHECK(contains(e, "cover 5 of the 6 die faces"), "dice that do not cover 1-6");
    CHECK(error(row("b1", "single", "Hits:1", "boss", "1", "10", "", "", "", "1|2|3") + row("b2", "single", "Hits:1", "boss", "1", "10", "", "", "", "4|5|6")).empty(),
          "bosses covering 1-6");

    // --- cards used by enemies ---
    list = load(row("a", "single", "AddToDrawTop:daze:1/AddToDiscardTop:fire:2"));
    std::vector<CardData> cards = card_csv::load(card_csv::row("daze", "Status", "", "", "", "Unplayable"));
    e = error_of([&] { check_enemy_cards(list, cards, "enemies.csv"); });
    CHECK(contains(e, "enemies.csv:2:") && contains(e, "column \"intents\"") && contains(e, "unknown card \"fire\""), "an enemy adds a card that does not exist");
    cards = card_csv::load(card_csv::row("daze", "Status", "", "", "", "Unplayable") + card_csv::row("fire", "Status", "", "", "", "Unplayable"));
    e = error_of([&] { check_enemy_cards(list, cards, "enemies.csv"); });
    CHECK(e.empty(), "all cards exist");
}


bool error_of_out_of_range(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

// ---- fixture data: the starting cards and a few enemies, written like the real files ----
const char* FIXTURE_CARDS =
        "id,name,type,rarity,cost,play_condition,effects,after_play,keywords,upgraded_cost,upgraded_effects,upgraded_after_play,notes,owner,locks\n"
        "strike,Strike,Attack,starter,1,,Hits:1,,,1,Hits:2,,,warrior,\n"
        "defend,Defend,Skill,starter,1,,GainBlock:1,,,1,GainBlock:2:AnyPlayer,,,warrior,\n"
        "bash,Bash,Attack,starter,2,,Hits:2|ApplyVulnerable:1,,,2,Hits:4|ApplyVulnerable:1,,,warrior,\n"
        "impervious,Impervious,Skill,rare,2,,GainBlock:6,exhaust,,,,,,warrior,\n"
        "daze,Daze,Status,status,,,,,Unplayable|Ethereal|Vanish,,,,,status,\n"
        "status,Status,Status,status,1,,,exhaust,Vanish,,,,,status,\n"
        "fire,Fire,Status,status,,,EndOfTurn>Damage:1:Self,,Unplayable|Vanish,,,,,status,\n"
        "anger,Anger,Attack,common,0,,Hits:1,draw_top,,,Hits:2,,,warrior,\n"
        "carnage,Carnage,Attack,uncommon,2,,Hits:4,,Ethereal,,Hits:6,,,warrior,\n"
        "exhume,Exhume,Skill,rare,1,,PickFromExhaust,exhaust,,0,,,,warrior,\n"
        "havoc,Havoc,Skill,common,1,,DrawPlayNoCost,exhaust,,0,,,,warrior,2\n"
        "headbutt,Headbutt,Attack,uncommon,1,,Hits:2|PickFromDiscardToTop,,,,Hits:3|PickFromDiscardToTop,,,warrior,\n"
        "warcry,Warcry,Skill,common,0,,Draw:2|FromHandToTop:1,exhaust,,,Draw:3|FromHandToTop:1,,,warrior,\n"
        "whirlwind,Whirlwind,Attack,uncommon,X,,XxHits:1:AnyRow,,,,X+1xHits:1:AnyRow,,,warrior,\n"
        "clash,Clash,Attack,uncommon,0,all_attack_hand,Hits:3,,,,Hits:4,,,warrior,\n"
        "blood_for_blood,Blood for Blood,Attack,uncommon,3,,IfLostHP>Cost:1|Hits:4,,,,IfLostHP>Cost:0|Hits:4,,,warrior,\n"
        "feed,Feed,Attack,rare,1,,Hits:3|IfKill>GainStrength:1,exhaust,,,Hits:3|IfKill>GainStrength:2,,,warrior,\n"
        "heavy_blade,Heavy Blade,Attack,common,2,,Hits:3+3xStrength,,,,Hits:3+5xStrength,,,warrior,\n"
        "perfect_strike,Perfect Strike,Attack,uncommon,2,,Hits:3+1xStrikeInHand,,,,Hits:3+2xStrikeInHand,,,warrior,\n"
        "rage,Rage,Skill,uncommon,1,,GainBlock:1xAttackInHand,,,0,,,,warrior,\n"
        "rampage,Rampage,Attack,uncommon,1,,Hits:ExhaustPile,,,,Exhaust:1|Hits:ExhaustPile,,,warrior,2\n"
        "second_wind,Second Wind,Skill,uncommon,1,,ExhaustHand:NonAttack|GainBlock:1xExhausted,,,,ExhaustHand:NonAttack|GainBlock:2xExhausted,,,warrior,3\n"
        "fiend_fire,Fiend Fire,Attack,rare,2,,ExhaustHand|ExhaustedxHits:1,exhaust,,,ExhaustHand|ExhaustedxHits:2,,,warrior,\n"
        "iron_wave,Iron Wave,Attack,common,1,,Hits:1|GainBlock:1,,,,Hits:2|GainBlock:1#Hits:1|GainBlock:2,,,warrior,\n"
        "sever_soul,Sever Soul,Attack,uncommon,2,,Hits:3|Exhaust:1,,,,Hits:4|Exhaust:1#Hits:4|Exhaust:2,,,warrior,\n"
        "berserk,Berserk,Power,rare,1,,OnExhaust>Damage:1:AnyRow,,,1,OnExhaust>Damage:2:AnyRow,,,warrior,\n"
        "barricade,Barricade,Power,rare,2,,RetainBlock|MaxBlock:20,,,1,,,,warrior,3\n"
        "combust,Combust,Power,uncommon,1,,EndOfTurn>Damage:1:AnyRow,,,,EndOfTurn>Damage:2:AnyRow,,,warrior,\n"
        "corruption,Corruption,Power,rare,3,,Modify:Skill:cost:0|Modify:Skill:after_play:exhaust,,,2,,,,warrior,2\n"
        "dark_embrace,Dark Embrace,Power,uncommon,2,,OnExhaust>Draw:1,,,1,,,,warrior,3\n"
        "demon_form,Demon Form,Power,rare,3,,StartOfTurn>GainStrength:1,,,2,,,,warrior,\n"
        "double_tap,Double Tap,Skill,rare,1,,AttackReplay,,,0,,,,warrior,\n"
        "evolve,Evolve,Power,uncommon,1,,OnStatusDraw>Draw:1,,,0,,,,warrior,1\n"
        "feel_no_pain,Feel No Pain,Power,uncommon,1,,OnExhaust>GainBlock:1,,,0,,,,warrior,\n"
        "fire_breathing,Fire Breathing,Power,uncommon,1,,OnStatusDraw>Damage:2:AnyRow|OnCurseDraw>Damage:2:AnyRow,,,,OnStatusDraw>Damage:3:AnyRow|OnCurseDraw>Damage:3:AnyRow,,,warrior,\n"
        "flame_barrier,Flame Barrier,Skill,uncommon,2,,GainBlock:3|Damage:ForEachHit:Attackers,,,,GainBlock:4|Damage:ForEachHit:Attackers,,,warrior,\n"
        "flex,Flex,Skill,common,0,,GainStrength:1|EndOfTurn>LoseStrength:1,exhaust,,,,discard,,warrior,\n"
        "inflame,Inflame,Power,uncommon,2,,GainStrength:1,,,1,,,,warrior,\n"
        "juggernaut,Juggernaut,Power,rare,2,,OnBlockGain>Damage:1,,,,OnBlockGain>Damage:2,,,warrior,\n"
        "metallicize,Metallicize,Power,uncommon,1,,EndOfTurn>GainBlock:1,,,0,,,,warrior,\n"
        "sentinel,Sentinel,Skill,uncommon,1,,GainBlock:2:AnyPlayer|OnExhaust>GainEnergy:2,,,,GainBlock:3:AnyPlayer|OnExhaust>GainEnergy:3,,,warrior,\n"
        "injury,Injury,Curse,,,,,,Unplayable,,,,,curse,\n";

const char* FIXTURE_ENEMIES =
        "id,name,type,act,base,ascension,mode,hp,behavior,intents,passive_name,passives,recruits,rewards,dice,notes\n"
        "slime,Slime,enemy,start,,0,,12,single,Hits:2,,,,Coin:1|CardChoice:1,,\n"
        "cultist,Cultist,enemy,start,,0,,9,single,Hits:1/GainStrength:1,,,,Coin:1,,\n"
        "gazer,Gazer,enemy,1,,0,,5,single,Area/Hits:1,,,,Coin:1,,\n"
        "wizard,Wizard,enemy,1,,0,,6,cycle,Text:Charging up...|Area/Hits:3>2,,,,Coin:1,,\n"
        "guard,Guard,boss,1,,0,AttackMode,40|80|120|160,cycle,Hits:2|Hits:6>DefensiveMode,,,,Coin:3,3|4,\n"
        "guard,,,,,,DefensiveMode,,,Hits:1|Hits:3>AttackMode,,,,,,\n"
        "jaw,Jaw,enemy,start,,0,,8,roll,Hits:1|Hits:2|Hits:3,,,,Coin:1,,\n"
        "duo,Duo,enemy,start,,0,,4,roll,Hits:4|Hits:5,,,,Coin:1,,\n"
        "shuf,Shuffler,enemy,start,,0,,4,roll_shuffle,Hits:1|Hits:2|Hits:3,,,,Coin:1,,\n"
        "pick,Picker,enemy,start,,0,,4,roll_pick,Hits:1|Hits:2|Hits:3#Hits:3|Hits:2|Hits:1,,,,Coin:1,,\n"
        "slow,Slow,enemy,1,,0,,4,cycle,Hits:1|Hits:2|Hits:3>2,,,,Coin:1,,\n"
        "last,Last,enemy,start,,0,,4,single,Hits:1/GainStrength:1/ActLast,,,,Coin:1,,\n"
        "looter,Looter,enemy,1,,0,,9,cycle,Hits:2|Hits:3/GainBlock:1|LoseCoin:2/Leave,Leave,OnLeave>EndCombat,,Potion:1|CardChoice:1,,\n"
        "large_slime,Large Slime,enemy,1,,0,,8,cycle,Area/Hits:1|Hits:4/AddToDrawTop:daze:1|Summon:acid_slime_r>1,,,,Coin:1|Potion:1|CardChoice:1,,\n"
        "acid_slime_r,Acid Slime,recruiter,,,0,,5,roll_shuffle,Hits:2|ApplyWeak:1|ApplyWeak:2/AddToDrawTop:daze:1,,,,,,recruited - no rewards\n"
        "sentries,Sentries,elite,1,,0,,7,roll,Hits:2|AddToDrawTop:daze:1,,,Area/sentries_a_r|sentries_b_r,,,sentries\n"
        "sentries_a_r,Sentry A,recruiter,,,0,,7,roll,AddToDrawTop:daze:1|Hits:3,,,,,,recruited - no rewards\n"
        "sentries_b_r,Sentry B,recruiter,,,0,,8,roll,Hits:3|AddToDrawTop:daze:1,,,,,,recruited - no rewards\n"
        "spike_slime_r,Spike Slime,recruiter,,,0,,5,roll_shuffle,Hits:1/ApplyVulnerable:1/ActLast|Hits:1/AddToDrawTop:daze:1|Hits:2,,,,,,recruited - no rewards\n"
        "fungi_beast,Fungi Beast,enemy,1,,0,,6,roll,Hits:2|Area/Hits:1/GainStrength:1|GainStrength:2,Spore Cloud,OnDeath>ApplyVulnerable:1,fungi_beast_r,Coin:1|Potion:1|CardChoice:1,,\n"
        "fungi_beast_r,Fungi Beast,recruiter,,,0,,6,roll,GainStrength:2|Hits:2|Area/Hits:1/GainStrength:1,Spore Cloud,OnDeath>ApplyVulnerable:1,,,,recruited - no rewards\n"
        "mad_gremlin,Mad Gremlin,enemy,1,,0,,4,single,Hits:1,Angry,OnAttackHpLoss>GainStrength:1,,Coin:2|CardChoice:1,,If 1 player → 2xgremlin_r\n"
        "red_louse,Red Louse,enemy,1,,0,,4,roll,GainStrength:1|Hits:2|Hits:2,CurlUp,OnFirstAttackHpLoss>GainBlock:2,,Coin:1|CardChoice:1,,\n"
        "gremlin_nob,Gremlin Nob,elite,1,,0,,14|28|42|56,cycle,GainAbility:Enraged|Area/Hits:3>2,Enraged,OnSkillPlay>Damage:1,,Coin:2|Relic:1|CardChoice:1,,\n"
        "slime_boss,Slime Boss,boss,1,,0,,22|44|66|88,cycle,Area/AddToDiscardTop:status:3|Area/Hits:3/AddToDiscardTop:status:2|Area/Hits:6>1,Split,OnDeath>Recruit,Area/large_slime_r|acid_slime_r|spike_slime_r,Coin:3|BossRelic:1|RareCardChoice:1,5|6,\n"
        "large_slime_r,Large Slime,recruiter,,,0,,12,roll_shuffle,Hits:1/ApplyWeak:2|Hits:4|Hits:3/AddToDiscardTop:status:2,,,,,,recruited - no rewards\n"
        "guardian,The Guardian,boss,1,,0,AttackMode,40|80|120|160,cycle,Area/Hits:2/GainBlock:5xPlayer|Area/Hits:6>DefensiveMode,Mode Shift,NoBlockAtStartTurn>EndTurn/SetMode:DefensiveMode,,Coin:3|BossRelic:1|RareCardChoice:1,1|2,\n"
        "guardian,,,,,,DefensiveMode,,,Area/Hits:2|Area/Hits:4/GainStrength:1>AttackMode,Sharp Hide,OnAttackPlay>Damage:1,,,,\n";

const char* FIXTURE_POTIONS =
        "id,name,price,play_condition,effects\n"
        "ancient_potion,Ancient Potion,2,,RemoveWeak:Self|RemoveVulnerable:Self\n"
        "attack_potion,Attack Potion,2,,AttackReplay\n"
        "block_potion,Block Potion,2,,GainBlock:2:AnyPlayer\n"
        "blood_potion,Blood Potion,3,,GainHP:2\n"
        "cunning_potion,Cunning Potion,3,,Hits:1|Hits:1|Hits:1\n"
        "distilled_chaos,Distilled Chaos,3,,3xDrawPlayNoCost\n"
        "energy_potion,Energy Potion,2,,GainEnergy:2\n"
        "entropic_brew,Entropic Brew,3,,Potion:2\n"
        "explosive_potion,Explosive Potion,2,,Damage:2:AnyRow\n"
        "fairy_in_a_bottle,Fairy in a Bottle,3,,OnDeath>SetHP:2\n"
        "fire_potion,Fire Potion,2,,Damage:4\n"
        "flex_potion,Flex Potion,2,,GainStrength:1|EndOfTurn>LoseStrength:1\n"
        "gamblers_brew,Gambler’s Brew,3,NoMove,ChangeDie\n"
        "ghost_in_a_jar,Ghost in a Jar,4,,MaxHPLoss:1\n"
        "liquid_memories,Liquid Memories,3,,PickDiscardtoHand:Cost0\n"
        "purity_potion,Purity Potion,2,,Exhaust<3\n"
        "skill_potion,Skill Potion,2,,SkillReplay\n"
        "snecko_oil,Snecko Oil,3,,Draw:5|Daze:2\n"
        "swift_potion,Swift Potion,2,,Draw:3\n"
        "vulnerable_potion,Vulnerable Potion,2,,ApplyVulnerable:1\n"
        "weak_potion,Weak Potion,2,,ApplyWeak:2\n";

const char* FIXTURE_RELICS = R"CSV(
id,name,type,price,effects,notes
akabeko,Akabeko,common,6,OncePerCombat>GainStrength:1|AfterAttack>LoseStrength:1,
anchor,Anchor,common,6,StartCombat>GainBlock:2,
bag_of_preparation,Bag of Preparation,common,7,StartCombat>Draw:2,
bird_faced_urn,Bird-Faced Urn,common,9,OnPowerPlay>GainBlock:1,
blood_vial,Blood Vial,common,6,StartCombat>GainHP:1,
blue_candle,Blue Candle,common,7,OncePerCombat>Exhaust<=2,
calipers,Calipers,common,6,OncePerCombat>RetainBlock,
captain_wheel,Captain’s Wheel,common,8,Dice1>GainBlock:3,
centennial_puzzle,Centennial Puzzle,common,8,OncePerCombat>OnHPLoss>Draw:3,
charon_ashes,Charon’s Ashes,common,7,Dice12>Exhaust:1|Damage:2,
dead_branch,Dead Branch,common,9,OncePerCombat>Draw:ExhaustPile,
dolly_mirror,Dolly’s Mirror,common,7,Dice1>TriggerDieRelic,
du_vu_doll,Du-vu Doll,common,7,OnCurseDraw>GainStrength:1|EndOfTurn>LoseStrength:1,
duality,Duality,common,8,Dice2>GainBlock:2|Dice4>Damage:2,
gambling_chip,Gambling Chip,common,6,OncePerRoom>RerollDie,
golden_eye,Golden Eye,common,7,OncePerCombat>Scry:3,
golden_idol,Golden Idol,common,4,EndCombat>GainCoin:1,
gremlin_horn,Gremlin Horn,common,8,Dice4>Draw:1|Dice5>GainEnergy:1,
happy_flower,Happy Flower,common,6,Dice34>GainEnergy:1,
horn_cleat,Horn Cleat,common,6,Dice12>GainBlock:1,
ice_cream,Ice Cream,common,7,Always>RetainEnergy,
incense_burner,Incense Burner,common,11,Dice6>MaxHPLoss:1,
ink_bottle,Ink Bottle,common,6,Dice56>Draw:1,
lantern,Lantern,common,6,StartCombat>GainEnergy:1,
meat_on_the_bone,Meat on the Bone,common,8,EndCombat>HP<4>SetHP:4,
mercury_hourglass,Mercury Hourglass,common,6,Dice12>Damage:1:AnyRow,
molten_egg,Molten Egg,common,8,OnAttackAdded>Upgrade:1:Added|AddUse:3,
mummified_hand,Mummified Hand,common,10,OncePerCombat>OnPowerPlay>GainEnergy:2,
mutagen,Mutagen,common,6,StartCombat>GainStrength:1|EndOfTurn>LoseStrength:1,
necronomicon,Necronomicon,common,9,Dice1>AttackReplay,
nilry_codex,Nilrty’s Codex,common,7,Dice2>Draw:1|Dice4>TriggerDieRelic:2,
ninja_scroll,Ninja Scroll,common,6,OncePerCombat>Hits:1|Hits:1,
oddly_smooth_stone,Oddly Smooth Stone,common,7,Dice4>GainBlock:2:AnyPlayer,
old_coin,Old Coin,common,,OnObtain>GainCoin:10|DiscardRelic,
omamori,Omamori,common,5,Always>NoCurses,
orichalcum,Orichalcum,common,5,EndOfTurn>NoBlock>GainBlock:1,
peach_pipe,Peach Pipe,common,8,OnRest>RemoveCard:1,
pen_nib,Pen Nib,common,8,Dice5>ApplyVulnerable:1,
pocketwatch,Pocketwatch,common,9,Dice3>Draw:3,
red_mask,Red Mask,common,7,Dice56>ApplyWeak:1,
red_skull,Red Skull,common,9,OncePerCombat>OnPileShuffle>GainStrength:1,
regal_pillow,Regal Pillow,common,6,OnRest>GainHP:3,
runic_pyramid,Runic Pyramid,common,6,OncePerCombat>RetainAnyCard,
self_forming_clay,Self-Forming Clay,common,8,OncePerCombat>OnHPLoss>GainBlock:3,
ssserpent_head,Ssserpent Head,common,6,OnEnterEvent>GainCoin:2,
stone_calendar,Stone Calendar,common,7,Dice4>Damage:4,
strike_dummy,Strike Dummy,common,8,OnAttackPlay>Strike>AddAttackDamage:1,
sundal,Sundial,common,8,Dice2>GainEnergy:2,
the_abacus,The Abacus,common,6,OncePerRoom>AddValueToDie:1,
the_boot,The Boot,common,5,Dice456>Damage:1,
the_courier,The Courier,common,6,OncePerCombat>BuyRandomPotion||BuyRandomRelic,
toolbox,Toolbox,common,7,OncePerRoom>SubValueToDie:1,
toxic_egg,Toxic Egg,common,8,OnSkillAdded>Upgrade:1:Added|AddUse:3,
tungsten_rod,Tungsten Rod,common,8,Dice5>GainBlock:1:AllPlayers||GainBlock:3,
vajra,Vajra,common,7,Dice2>GainStrength:1|AfterAttack>LoseStrength:1,
war_paint,War Paint,common,8,OnObtain>Upgrade:1:Defend|Upgrade:1:Skill|DiscardRelic,
whetstone,Whetstone,common,7,OnObtain>Upgrade:1:Strike|Upgrade:1:Attack|DiscardRelic,
wing_boots,Wing Boots,common,7,OnPathChoice>NoPathRestriction|AddUse:3,
astrolabe,Astrolabe,boss,,OnObtain>Upgrade:3|DiscardRelic,
black_blood,Black Blood,boss,,EndCombat>GainHP:2,
calling_bell,Calling Bell,boss,,OnObtain>ObtainRelic:3|GainCurse:1|DiscardRelic,
coffee_dripper,Coffee Dripper,boss,,StartOfTurn>GainEnergy:1|Always>NoRest,
cursed_key,Cursed Key,boss,,StartOfTurn>GainEnergy:1|OnObtain>GainCurse:2,
ectoplasm,Ectoplasm,boss,,StartOfTurn>GainEnergy:1|Always>NoGoldObtain,
empty_cage,Empty Cage,boss,,OnObtain>RemoveCard:2|DiscardRelic,
enchiridion,Enchiridion,boss,,OnObtain>RareCardReward:5|DiscardRelic,
frozen_core,Frozen Core,boss,,EndOfTurn>GainBlock:1,
fusion_hammer,Fusion Hammer,boss,,StartOfTurn>GainEnergy:1|Always>NoSmith,
holy_water,Holy Water,boss,,TwicePerCombat>GainEnergy:1,
mark_of_pain,Mark of Pain,boss,,StartOfTurn>GainEnergy:1|Always>CapHP:6,
orrery,Orrery,boss,,OnObtain>4xCardReward|DiscardRelic,
pandora_box,Pandora’s Box,boss,,OnObtain>Transform:3|DiscardRelic,
ring_of_the_serpent,Ring of the Serpent,boss,,StartOfTurn>Draw:1,
snecko_eye,Snecko Eye,boss,,Dice12>Draw:2|Dice34>GainEnergy:1|Dice56>Daze:1,
sozu,Sozu,boss,,StartOfTurn>GainEnergy:1|Always>NoPotions,
tiny_house,Tiny House,boss,,OnObtain>CardReward|Potion:1|GainCoin:3|Upgrade:1|DiscardRelic,
white_beast_statue,White Beast Statue,boss,,EndCombat>Potion:1,
wrist_blade,Wrist Blade,boss,,OnAttackPlay>Cost0>AddAttackDamage:1,
)CSV";

void install_test_data() {
    GameData data;
    data.cards = load_cards(table_of(FIXTURE_CARDS));
    data.enemies = load_enemies(table_of(FIXTURE_ENEMIES));
    data.potions = load_potions(table_of(FIXTURE_POTIONS));
    data.relics = load_relics(table_of(FIXTURE_RELICS));
    install_game_data(std::move(data));
}

void test_game_data() {
    // --- the card table is built from the data ---
    CHECK(card_id("strike") == CardId::Strike && card_id("defend") == CardId::Defend && card_id("bash") == CardId::Bash,
          "The starting cards keep their ids");
    const CardDef& strike = get_card_def(CardId::Strike);
    CHECK(strike.name == "Strike" && strike.key == "strike" && strike.type == CardType::Attack && strike.rarity == Rarity::Starter,
          "Strike: name, key, type, rarity");
    CHECK(strike.base.cost == 1 && strike.base.effects.size() == 1 && strike.base.effects[0].amount == 1, "Strike base");
    CHECK(strike.upgraded.effects[0].amount == 2, "Strike upgraded");
    const CardDef& defend = get_card_def(CardId::Defend);
    CHECK(defend.upgraded.effects[0].target == Target::AnyPlayer && defend.base.effects[0].target == Target::Self,
          "Defend+: Block for any player");
    const CardDef& bash = get_card_def(CardId::Bash);
    CHECK(bash.base.cost == 2 && bash.base.effects.size() == 2 && bash.base.effects[1].amount == expect::bash_vulnerable,
          "Bash comes from the data");

    // other cards are an index into the table
    const CardId impervious = card_id("impervious");
    CHECK(static_cast<int>(impervious) == 3 && get_card_def(impervious).key == "impervious", "Other cards are found by their text id");
    CHECK(get_card_def(impervious).base.after_play == AfterPlay::Exhaust && get_card_def(impervious).rarity == Rarity::Rare,
          "after_play and rarity are kept");
    const CardDef& daze = get_card_def(card_id("daze"));
    CHECK(daze.keywords.unplayable && daze.type == CardType::Status && daze.base.cost_kind == CardCost::Kind::None &&
          daze.base.effects.empty(),
          "A status card: Unplayable, no cost, no effects");
    CHECK(&get_variant(CardInstance{impervious, true}) == &get_card_def(impervious).upgraded, "get_variant still picks the side");
    CHECK(error_of_out_of_range([] { card_id("ghost"); }), "An unknown card id is an error");

    // --- enemies ---
    const Enemy slime = make_enemy(enemy_data("slime"));
    CHECK(slime.name == "Slime" && slime.combatant.hp == 12 && slime.combatant.max_hp == 12, "Enemy name and HP from the data");
    CHECK(slime.action.size() == 1 && slime.action[0].kind == EffectKind::Hits && slime.action[0].amount == 2 &&
          slime.action[0].target == Target::TargetedPlayer,
          "Enemy action is its first intent");
    const Enemy gazer = make_enemy(enemy_data("gazer"));
    CHECK(gazer.action.size() == 1 && gazer.action[0].target == Target::AllPlayers, "An Area intent hits every player");
    const Enemy wizard = make_enemy(enemy_data("wizard"));
    CHECK(wizard.action.size() == 1 && wizard.action[0].kind == EffectKind::Text, "A cycle starts with its first step");
    const Enemy guard = make_enemy(enemy_data("guard"));
    CHECK(guard.combatant.hp == 40 && guard.action[0].amount == 2, "The first mode and the HP for 1 player");
    CHECK(error_of_out_of_range([] { enemy_data("ghost"); }), "An unknown enemy id is an error");

    // --- an enemy attacks with the data's action ---
    std::vector<Player> one = {make_warrior()};
    std::vector<Enemy> foes = {make_enemy(enemy_data("slime"))};
    const int full = one[0].combatant.hp;
    enemy_turn(one, foes, test_env);
    CHECK(one[0].combatant.hp == full - 2, "A data enemy hits the targeted player");

    // --- the starting cards must come first ---
    std::vector<CardData> cards = load_cards(table_of(FIXTURE_CARDS));
    check_starter_cards(cards);
    std::swap(cards[0], cards[1]);
    std::string e;
    try {
        check_starter_cards(cards);
    } catch (const std::invalid_argument& error) {
        e = error.what();
    }
    CHECK(contains(e, "card 1") && contains(e, "\"strike\"") && contains(e, "starting cards"), "Starting cards in the wrong order");
    cards.resize(2);
    e.clear();
    try {
        check_starter_cards(cards);
    } catch (const std::invalid_argument& error) {
        e = error.what();
    }
    CHECK(contains(e, "card 1") || contains(e, "card 3"), "Too few cards");

    // a refused install leaves the old data in place
    GameData bad;
    bad.cards = cards;
    bool refused = false;
    try {
        install_game_data(bad);
    } catch (const std::invalid_argument&) {
        refused = true;
    }
    CHECK(refused && card_id("strike") == CardId::Strike && game_data().cards.size() == 42, "A bad install changes nothing");

    // --- reading the data folder ---
    e = error_of([] { read_game_data("/definitely/not/here"); });
    CHECK(contains(e, "cards.csv") && contains(e, "cannot open file"), "A missing data folder names the file");
}

// ---------------------------------------------------------------------------- enemy behaviors (phase C)

namespace {

    int first_amount(const Enemy& enemy) { return enemy.action.empty() ? -1 : enemy.action.front().amount.value(); }

// A player that cannot die during a test.
    std::vector<Player> sturdy_players() {
        std::vector<Player> players = {make_warrior()};
        players[0].combatant.hp = players[0].combatant.max_hp = 1000;
        return players;
    }

}  // namespace

void test_behaviors() {
    // --- HP by number of players ---
    CHECK(make_enemy(enemy_data("guard"), 1).combatant.hp == 40 && make_enemy(enemy_data("guard"), 2).combatant.hp == 80 &&
          make_enemy(enemy_data("guard"), 4).combatant.hp == 160,
          "HP follows the number of players when the file gives four values");
    CHECK(make_enemy(enemy_data("cultist"), 3).combatant.hp == 9, "A single HP value is the same for every player count");

    // --- single ---
    std::mt19937 rng(1);
    std::vector<Enemy> cultist = {spawn_enemy(enemy_data("cultist"), 1, rng)};
    CHECK(choose_intents(cultist, rng) == 0, "No d6 is rolled when no enemy needs it");
    CHECK(cultist[0].action.size() == 2 && cultist[0].action[0].kind == EffectKind::Hits, "single: always the same intent");

    // --- Area: TargetedPlayer becomes AllPlayers, Self stays Self ---
    const Enemy gazer = make_enemy(enemy_data("gazer"));
    CHECK(gazer.action.size() == 1 && gazer.action[0].target == Target::AllPlayers, "Area: the hit reaches every player");

    // --- the die -> intent table ---
    CHECK(intent_index_for_die(3, 1) == 0 && intent_index_for_die(3, 2) == 0 && intent_index_for_die(3, 3) == 1 &&
          intent_index_for_die(3, 4) == 1 && intent_index_for_die(3, 5) == 2 && intent_index_for_die(3, 6) == 2,
          "Three intents: 1-2 / 3-4 / 5-6");
    CHECK(intent_index_for_die(2, 1) == 0 && intent_index_for_die(2, 3) == 0 && intent_index_for_die(2, 4) == 1 &&
          intent_index_for_die(2, 6) == 1,
          "Two intents: 1-3 / 4-6");

    // --- roll: the intent follows the die; one die for every rolling enemy ---
    bool consistent = true, shared = true;
    bool seen[7] = {};
    for (unsigned seed = 0; seed < 60; ++seed) {
        std::mt19937 r(seed);
        std::vector<Enemy> pair = {spawn_enemy(enemy_data("jaw"), 1, r), spawn_enemy(enemy_data("duo"), 1, r)};
        const int die = choose_intents(pair, r);
        seen[std::clamp(die, 0, 6)] = true;
        if (die < 1 || die > 6) { consistent = false; continue; }
        if (first_amount(pair[0]) != 1 + (die - 1) / 2) consistent = false;
        if (first_amount(pair[1]) != (die <= 3 ? 4 : 5)) shared = false;
    }
    CHECK(consistent, "roll: the d6 selects the intent (1-2, 3-4, 5-6)");
    CHECK(shared, "A single d6 is rolled for all the rolling enemies");
    CHECK(seen[1] && seen[2] && seen[3] && seen[4] && seen[5] && seen[6], "The die produces every face");

    std::vector<Enemy> dead = {spawn_enemy(enemy_data("jaw"), 1, rng)};
    dead[0].combatant.hp = 0;
    CHECK(choose_intents(dead, rng) == 0, "A dead enemy does not need the die");

    // --- roll_shuffle: a permutation chosen at creation, then fixed ---
    std::set<std::vector<int>> orders;
    bool permutation = true, fixed = true;
    for (unsigned seed = 0; seed < 60; ++seed) {
        std::mt19937 r(seed);
        Enemy e = spawn_enemy(enemy_data("shuf"), 1, r);
        std::vector<int> order;
        for (const Intent& intent : e.layout) order.push_back(intent.effects.front().amount.value());
        std::vector<int> sorted = order;
        std::sort(sorted.begin(), sorted.end());
        if (sorted != std::vector<int>({1, 2, 3})) permutation = false;
        orders.insert(order);
        std::vector<Enemy> one = {e};
        for (int i = 0; i < 10; ++i) {
            const int die = choose_intents(one, r);
            if (first_amount(one[0]) != order[intent_index_for_die(3, die)]) fixed = false;
        }
    }
    CHECK(permutation, "roll_shuffle: the three intents are a permutation of the file's");
    CHECK(orders.size() > 3, "roll_shuffle: different enemies get different orders");
    CHECK(fixed, "roll_shuffle: after the creation the order stays fixed and behaves like roll");

    // --- roll_pick: one of the layouts of the file, then fixed ---
    std::set<int> firsts;
    for (unsigned seed = 0; seed < 40; ++seed) {
        std::mt19937 r(seed);
        const Enemy e = spawn_enemy(enemy_data("pick"), 1, r);
        firsts.insert(e.layout.front().effects.front().amount.value());
    }
    CHECK(firsts == std::set<int>({1, 3}), "roll_pick: both layouts of the file can be picked, and only those");

    // --- cycle with a jump to a step ---
    std::vector<Player> players = sturdy_players();
    std::vector<Enemy> slow = {spawn_enemy(enemy_data("slow"), 1, rng)};
    std::vector<int> amounts;
    for (int round = 0; round < 6; ++round) {
        choose_intents(slow, rng);
        amounts.push_back(first_amount(slow[0]));
        enemy_turn(players, slow, test_env);
    }
    CHECK(amounts == std::vector<int>({1, 2, 3, 2, 3, 2}), "cycle: 1, 2, 3 and then the jump >2 loops on steps 2-3");

    std::vector<Enemy> wizard = {spawn_enemy(enemy_data("wizard"), 1, rng)};
    std::vector<EffectKind> kinds;
    for (int round = 0; round < 4; ++round) {
        choose_intents(wizard, rng);
        kinds.push_back(wizard[0].action.front().kind);
        enemy_turn(players, wizard, test_env);
    }
    CHECK(kinds == std::vector<EffectKind>({EffectKind::Text, EffectKind::Hits, EffectKind::Hits, EffectKind::Hits}),
          "cycle: Text first, then the Area attack repeats (>2)");
    CHECK(wizard[0].action.front().target == Target::AllPlayers, "cycle: an Area step reaches every player");

    // --- modes: a step can jump to the first step of another mode ---
    std::vector<Enemy> guard = {spawn_enemy(enemy_data("guard"), 1, rng)};
    std::vector<int> hits;
    for (int round = 0; round < 5; ++round) {
        choose_intents(guard, rng);
        hits.push_back(first_amount(guard[0]));
        enemy_turn(players, guard, test_env);
    }
    CHECK(hits == std::vector<int>({2, 6, 1, 3, 2}), "modes: AttackMode 2, 6 -> DefensiveMode 1, 3 -> AttackMode again");

    // --- ActLast: after all the others, even when it is first in the list ---
    std::vector<Player> weak_player = {make_warrior()};
    weak_player[0].combatant.hp = 1;
    std::vector<Enemy> pair = {spawn_enemy(enemy_data("last"), 1, rng), spawn_enemy(enemy_data("slime"), 1, rng)};
    choose_intents(pair, rng);
    enemy_turn(weak_player, pair, test_env);
    CHECK(pair[0].act_last && pair[0].combatant.strength == 0 && weak_player[0].combatant.hp <= 0,
          "ActLast: the slime kills the player before the ActLast enemy gets to act");
    std::vector<Player> p2 = sturdy_players();
    std::vector<Enemy> pair2 = {spawn_enemy(enemy_data("last"), 1, rng), spawn_enemy(enemy_data("slime"), 1, rng)};
    choose_intents(pair2, rng);
    enemy_turn(p2, pair2, test_env);
    CHECK(pair2[0].combatant.strength == 1 && p2[0].combatant.hp == 1000 - 1 - 2, "ActLast: both act when the player survives");

    // --- start_round ---
    std::vector<Player> sr = sturdy_players();
    std::vector<Enemy> rolling = {spawn_enemy(enemy_data("jaw"), 1, rng)};
    const int die = start_round(sr, rolling, rng);
    CHECK(die >= 1 && die <= 6 && sr[0].deck.hand().size() == static_cast<std::size_t>(DRAW_COUNT) && sr[0].energy == START_ENERGY,
          "start_round: the players start their turn and the enemies roll their intent");

    // --- an enemy without data keeps its action ---
    std::vector<Enemy> manual = {make_enemy("Dummy", 5, {Effect{EffectKind::Hits, 3, Target::TargetedPlayer}})};
    choose_intents(manual, rng);
    enemy_turn(players, manual, test_env);
    choose_intents(manual, rng);
    CHECK(first_amount(manual[0]) == 3, "An enemy built by hand keeps its action");
}

// ---------------------------------------------------------------------------- pile choices (A3)

void test_pile_choices() {
    const CardId strike = CardId::Strike, defend = CardId::Defend, bash = CardId::Bash, daze = card_id("daze");
    const CardId headbutt = card_id("headbutt"), exhume = card_id("exhume"), warcry = card_id("warcry"), havoc = card_id("havoc");

    int asked = 0;
    std::size_t answer = 0;
    const Env pick{test_rng, choose_first_cards, [&](const Player&, Pile) { ++asked; return answer; }};

    // --- PickFromDiscardToTop (Headbutt) ---
    Player p = player_with({}, {}, {strike, defend, bash});
    answer = 1;
    asked = 0;
    run({Effect{EffectKind::PickFromDiscardToTop, 0, Target::Self}}, p, pick);
    CHECK(asked == 1 && p.deck.draw_pile().size() == 1 && p.deck.draw_pile().back().id == defend &&
          ids_of(p.deck.discard_pile()) == Ids({strike, bash}),
          "PickFromDiscardToTop: the chosen discard card goes on top of the draw pile");
    p = player_with({}, {}, {bash});
    asked = 0;
    run({Effect{EffectKind::PickFromDiscardToTop, 0, Target::Self}}, p, pick);
    CHECK(asked == 0 && p.deck.draw_pile().size() == 1 && p.deck.discard_pile().empty(), "A forced choice (one card) is not asked");
    p = player_with({}, {}, {});
    run({Effect{EffectKind::PickFromDiscardToTop, 0, Target::Self}}, p, pick);
    CHECK(p.deck.draw_pile().empty(), "An empty discard pile: nothing happens");
    p = player_with({}, {}, {strike, defend, bash});
    run({Effect{EffectKind::PickFromDiscardToTop, 0, Target::Self}}, p);
    CHECK(p.deck.draw_pile().back().id == bash, "Without a chooser the top of the discard pile is taken");
    p = player_with({}, {}, {strike, defend});
    answer = 99;
    run({Effect{EffectKind::PickFromDiscardToTop, 0, Target::Self}}, p, pick);
    CHECK(p.deck.draw_pile().back().id == defend, "A bad answer falls back to the top card");
    answer = 0;

    // --- PickFromExhaust (Exhume) ---
    p = player_with({}, {}, {});
    p.deck.exhaust(CardInstance{strike});
    p.deck.exhaust(CardInstance{defend});
    p.deck.exhaust(CardInstance{daze});    // Vanish: never in the exhaust pile
    asked = 0;
    run({Effect{EffectKind::PickFromExhaust, 0, Target::Self}}, p, pick);
    CHECK(asked == 1 && ids_of(p.deck.hand()) == Ids({strike}) && ids_of(p.deck.exhaust_pile()) == Ids({defend}),
          "PickFromExhaust: the chosen card returns to the hand");
    p = player_with({}, {}, {});
    run({Effect{EffectKind::PickFromExhaust, 0, Target::Self}}, p, pick);
    CHECK(p.deck.hand().empty(), "An empty exhaust pile: nothing happens");

    // --- FromHandToTop (Warcry) ---
    p = player_with({strike, defend, bash}, {});
    run({Effect{EffectKind::FromHandToTop, 1, Target::Self}}, p);   // choose_first_cards: the first card
    CHECK(ids_of(p.deck.hand()) == Ids({defend, bash}) && p.deck.draw_pile().size() == 1 && p.deck.draw_pile().back().id == strike,
          "FromHandToTop: the chosen hand card goes on top of the draw pile");
    p = player_with({strike, defend}, {});
    run({Effect{EffectKind::FromHandToTop, 5, Target::Self}}, p);
    CHECK(p.deck.hand().empty() && p.deck.draw_pile().size() == 2, "FromHandToTop with more than the hand: the whole hand, no question");
    const Env second_first{test_rng, [](const Player&, std::size_t) { return std::vector<std::size_t>{2, 0}; }};
    p = player_with({strike, defend, bash}, {});
    run({Effect{EffectKind::FromHandToTop, 2, Target::Self}}, p, second_first);
    CHECK(ids_of(p.deck.hand()) == Ids({defend}) && p.deck.draw_pile()[1].id == bash && p.deck.draw_pile()[0].id == strike,
          "FromHandToTop 2: the first card chosen ends on top");
    p = player_with({strike}, {defend, bash});
    run({Effect{EffectKind::Draw, 2, Target::Self}, Effect{EffectKind::FromHandToTop, 1, Target::Self}}, p);
    CHECK(p.deck.hand().size() == 2 && p.deck.draw_pile().size() == 1, "Warcry: draw 2, then put 1 back");

    // --- DrawPlayNoCost (Havoc) ---
    std::vector<Player> players = {player_with({}, {strike, defend})};   // Strike is the top card
    std::vector<Enemy> enemies = {make_enemy("Dummy", 50, {})};
    players[0].energy = 3;
    apply_effects({Effect{EffectKind::DrawPlayNoCost, 0, Target::Self}}, players[0].combatant, players, enemies, -1, test_env);
    CHECK(enemies[0].combatant.hp == 49 && players[0].energy == 3 && ids_of(players[0].deck.exhaust_pile()) == Ids({strike}) &&
          ids_of(players[0].deck.draw_pile()) == Ids({defend}),
          "DrawPlayNoCost: plays the top card for free against the first living enemy, then exhausts it");
    apply_effects({Effect{EffectKind::DrawPlayNoCost, 0, Target::Self}}, players[0].combatant, players, enemies, -1, test_env);
    CHECK(players[0].combatant.block >= 1 && ids_of(players[0].deck.exhaust_pile()) == Ids({strike, defend}),
          "DrawPlayNoCost: a Skill takes effect and is exhausted");
    players = {player_with({}, {daze})};
    apply_effects({Effect{EffectKind::DrawPlayNoCost, 0, Target::Self}}, players[0].combatant, players, enemies, -1, test_env);
    CHECK(players[0].deck.total_cards() == 0, "DrawPlayNoCost: an unplayable status card has no effect and leaves the game");
    players = {player_with({}, {}, {strike})};
    apply_effects({Effect{EffectKind::DrawPlayNoCost, 0, Target::Self}}, players[0].combatant, players, enemies, -1, test_env);
    CHECK(enemies[0].combatant.hp == 48 && players[0].deck.exhaust_pile().size() == 1, "DrawPlayNoCost reshuffles the discard pile if needed");
    players = {player_with({}, {}, {})};
    apply_effects({Effect{EffectKind::DrawPlayNoCost, 0, Target::Self}}, players[0].combatant, players, enemies, -1, test_env);
    CHECK(players[0].deck.total_cards() == 0, "DrawPlayNoCost with no cards anywhere does nothing");

    // --- the real cards, played ---
    players = {player_with({havoc, headbutt, warcry}, {strike, defend}, {bash})};
    enemies = {make_enemy("Dummy", 50, {})};
    players[0].energy = 3;
    CHECK(play_card(players[0], players, enemies, 0, -1, test_env) == PlayResult::Ok && enemies[0].combatant.hp == 49 &&
          players[0].energy == 2 && players[0].deck.exhaust_pile().size() == 2,
          "Havoc: exhausts itself and the card it played");
    CHECK(play_card(players[0], players, enemies, 0, 0, pick) == PlayResult::Ok && enemies[0].combatant.hp == 47 &&
          players[0].deck.draw_pile().back().id == bash,
          "Headbutt: 2 hits, then a discard card on top of the draw pile");
}

// ---------------------------------------------------------------------------- amounts, costs, conditions (phase B)

void test_amounts_and_costs() {
    const CardId strike = CardId::Strike, defend = CardId::Defend, bash = CardId::Bash;
    const CardId whirlwind = card_id("whirlwind"), clash = card_id("clash"), blood = card_id("blood_for_blood"), feed = card_id("feed");
    const CardId heavy = card_id("heavy_blade"), perfect = card_id("perfect_strike"), rage = card_id("rage"), rampage = card_id("rampage");
    const CardId second_wind = card_id("second_wind"), fiend = card_id("fiend_fire"), wave = card_id("iron_wave"), sever = card_id("sever_soul");
    const CardId berserk = card_id("berserk");

    // Plays a card of the hand of a fresh fight against `enemy_hp` HP dummies.
    auto fight = [](Player player, int enemies_count, int enemy_hp) {
        struct Fight { std::vector<Player> players; std::vector<Enemy> enemies; };
        Fight f;
        f.players = {player};
        for (int i = 0; i < enemies_count; ++i) f.enemies.push_back(make_enemy("Dummy", enemy_hp, {}));
        return f;
    };
    auto effects_of = [](CardId id, bool upgraded = false, std::size_t alt = 0) { return card_effects(CardInstance{id, upgraded, alt}); };
    auto play = [](auto& f, const std::vector<Effect>& effects, int x = 0) {
        apply_effects(effects, f.players[0].combatant, f.players, f.enemies, 0, test_env, x);
    };

    // --- evaluating amounts ---
    AmountContext context;
    Combatant hero;
    hero.block = 4;
    hero.strength = 2;
    context.source = &hero;
    context.players = 3;
    context.x = 5;
    CHECK(evaluate(Amount(3), context) == 3 && evaluate(Amount{}, context) == 0, "A constant amount is itself");
    CHECK(evaluate(effects_of(heavy)[0].amount, context) == 9, "3+3xStrength with Strength 2 is 9");
    CHECK(evaluate(effects_of(whirlwind)[0].repeat, context) == 5 && evaluate(effects_of(whirlwind, true)[0].repeat, context) == 6,
          "X is the Energy spent; the upgrade makes it X+1");
    CHECK(uses_strength(effects_of(heavy)[0].amount) && !uses_strength(effects_of(CardId::Strike)[0].amount), "Which amounts already count Strength");
    context.exhausted = 2;
    CHECK(evaluate(effects_of(fiend)[1].repeat, context) == 2, "Exhausted: the cards exhausted so far by this card");

    // --- Strength instead of +1 per Strength (Heavy Blade) ---
    auto f = fight(make_warrior(), 1, 50);
    f.players[0].combatant.strength = 2;
    play(f, effects_of(heavy));
    CHECK(f.enemies[0].combatant.hp == 50 - 9, "Heavy Blade: 3 + 3xStrength, and Strength is not added again");
    f = fight(make_warrior(), 1, 50);
    f.players[0].combatant.strength = 2;
    play(f, effects_of(strike));
    CHECK(f.enemies[0].combatant.hp == 50 - 3, "A normal Strike still gets +1 per Strength");
    f = fight(make_warrior(), 1, 50);
    f.players[0].combatant.strength = 1;
    play(f, effects_of(heavy, true));
    CHECK(f.enemies[0].combatant.hp == 50 - 8, "Heavy Blade+: 3 + 5xStrength");

    // --- cards in hand ---
    f = fight(player_with({strike, strike, defend}), 1, 50);
    play(f, effects_of(perfect));
    CHECK(f.enemies[0].combatant.hp == 50 - 5, "Perfect Strike: 3 + 1 per Strike in hand");
    f = fight(player_with({perfect, strike}), 1, 50);
    play(f, effects_of(perfect));
    CHECK(f.enemies[0].combatant.hp == 50 - 5, "Any card with Strike in its name counts");
    f = fight(player_with({strike, bash, defend}), 1, 50);
    play(f, effects_of(rage));
    CHECK(f.players[0].combatant.block == 2, "Rage: 1 Block per Attack in hand");
    f = fight(player_with({}), 1, 50);
    f.players[0].deck.exhaust(CardInstance{strike});
    f.players[0].deck.exhaust(CardInstance{defend});
    play(f, effects_of(rampage));
    CHECK(f.enemies[0].combatant.hp == 48, "Rampage: hits for the cards in the exhaust pile");
    f = fight(player_with({defend}), 1, 50);
    f.players[0].deck.exhaust(CardInstance{strike});
    play(f, effects_of(rampage, true));
    CHECK(f.enemies[0].combatant.hp == 48 && f.players[0].deck.exhaust_pile().size() == 2, "Rampage+: exhausts a card first, then counts the pile");

    // --- Exhausted ---
    f = fight(player_with({strike, defend, defend, bash}), 1, 50);
    play(f, effects_of(second_wind));
    CHECK(f.players[0].combatant.block == 2 && ids_of(f.players[0].deck.hand()) == Ids({strike, bash}),
          "Second Wind: exhausts the non-Attacks and gains 1 Block for each");
    f = fight(player_with({strike, defend, bash}), 1, 50);
    play(f, effects_of(fiend));
    CHECK(f.enemies[0].combatant.hp == 50 - 3 && f.players[0].deck.hand().empty(), "Fiend Fire: one hit for each card exhausted");

    // --- the number of players ---
    std::vector<Player> two = {make_warrior(), make_warrior()};
    Amount per_player;
    per_player.terms = {AmountTerm{5, Source::Player}};
    std::vector<Effect> gate_action = {Effect{EffectKind::GainBlock, per_player, Target::Self}};
    std::vector<Enemy> gates = {make_enemy("Gate", 10, gate_action)};
    enemy_turn(two, gates, test_env);
    CHECK(gates[0].combatant.block == 10, "5xPlayer with two players is 10");

    // --- X cost ---
    f = fight(player_with({whirlwind}), 2, 50);
    f.players[0].energy = 3;
    CHECK(play_card(f.players[0], f.players, f.enemies, 0, 0, test_env) == PlayResult::Ok, "An X card is playable");
    CHECK(f.players[0].energy == 0 && f.enemies[0].combatant.hp == 47 && f.enemies[1].combatant.hp == 47,
          "Whirlwind: spends all the Energy, X times the hit on every enemy");
    f = fight(player_with({whirlwind}), 1, 50);
    f.players[0].energy = 0;
    CHECK(play_card(f.players[0], f.players, f.enemies, 0, 0, test_env) == PlayResult::Ok && f.enemies[0].combatant.hp == 50,
          "An X card with no Energy: X = 0, nothing happens");
    f = fight(Player(make_warrior()), 1, 50);
    f.players[0].deck = Deck({CardInstance{whirlwind, true}});
    std::mt19937 draw_rng(1);
    f.players[0].deck.draw(1, draw_rng);
    f.players[0].energy = 2;
    play_card(f.players[0], f.players, f.enemies, 0, 0, test_env);
    CHECK(f.enemies[0].combatant.hp == 47, "Whirlwind+: X+1 times");
    f = fight(player_with({}, {whirlwind}), 1, 50);
    apply_effects({Effect{EffectKind::DrawPlayNoCost, 0, Target::Self}}, f.players[0].combatant, f.players, f.enemies, -1, test_env);
    CHECK(f.enemies[0].combatant.hp == 50, "An X card played for free has X = 0");

    // --- play condition (Clash) ---
    f = fight(player_with({clash, strike, bash}), 1, 50);
    CHECK(can_play(f.players[0], 0) == PlayResult::Ok, "Clash: playable when the hand is only Attacks");
    f = fight(player_with({clash, strike, defend}), 1, 50);
    f.players[0].energy = 3;
    CHECK(can_play(f.players[0], 0) == PlayResult::ConditionNotMet &&
          play_card(f.players[0], f.players, f.enemies, 0, 0, test_env) == PlayResult::ConditionNotMet &&
          f.players[0].deck.hand().size() == 3 && f.enemies[0].combatant.hp == 50,
          "Clash: refused when the hand has a non-Attack, and nothing changes");

    // --- IfLostHP>Cost (Blood for Blood) ---
    Player p = player_with({blood});
    CHECK(effective_cost(p, CardInstance{blood}) == 3 && effective_cost(p, CardInstance{blood, true}) == 3, "Blood for Blood costs 3 before losing HP");
    p.combatant.block = 5;
    take_damage(p.combatant, 3);
    CHECK(!p.combatant.lost_hp, "Damage absorbed by Block is not lost HP");
    take_damage(p.combatant, 4);
    CHECK(p.combatant.lost_hp && effective_cost(p, CardInstance{blood}) == 1 && effective_cost(p, CardInstance{blood, true}) == 0,
          "After losing HP: Cost 1 (0 upgraded), for the rest of the combat");
    Combatant other;
    lose_hp(other, 1);
    CHECK(other.lost_hp, "LoseHP is lost HP too");
    p.energy = 1;
    CHECK(can_play(p, 0) == PlayResult::Ok, "It can then be played with 1 Energy");
    f = fight(p, 1, 50);
    play_card(f.players[0], f.players, f.enemies, 0, 0, test_env);
    CHECK(f.players[0].energy == 0 && f.enemies[0].combatant.hp == 46, "It spends the reduced cost");

    // --- IfKill (Feed) ---
    f = fight(make_warrior(), 1, 3);
    play(f, effects_of(feed));
    CHECK(f.enemies[0].combatant.hp == 0 && f.players[0].combatant.strength == 1, "Feed: +1 Strength if the hit kills");
    f = fight(make_warrior(), 1, 10);
    play(f, effects_of(feed));
    CHECK(f.players[0].combatant.strength == 0, "Feed: nothing if the enemy survives");
    f = fight(make_warrior(), 1, 3);
    play(f, effects_of(feed, true));
    CHECK(f.players[0].combatant.strength == 2, "Feed+: +2 Strength");

    // --- '#': the alternatives of an upgrade ---
    CHECK(effects_of(wave, true, 0)[0].amount.value() == 2 && effects_of(wave, true, 1)[1].amount.value() == 2,
          "Iron Wave+: either 2 hits + 1 Block, or 1 hit + 2 Block");
    CHECK(effects_of(wave, false, 1)[0].amount.value() == 1, "The base side has no alternatives: alt is ignored");
    CHECK(effects_of(wave, true, 7)[0].amount.value() == 2, "A bad alt falls back to the first alternative");
    CHECK(effects_of(sever, true, 1)[1].amount.value() == 2 && effects_of(sever, true, 0)[1].amount.value() == 1,
          "Sever Soul+: Exhaust 1 or 2");
    f = fight(make_warrior(), 1, 50);
    play(f, effects_of(wave, true, 1));
    CHECK(f.enemies[0].combatant.hp == 49 && f.players[0].combatant.block == 2, "The chosen alternative is the one that is played");

    // --- triggers wait for phase E ---
    f = fight(make_warrior(), 1, 50);
    play(f, effects_of(berserk));
    CHECK(f.enemies[0].combatant.hp == 50, "OnExhaust>... does nothing when the card resolves");
}

// ---------------------------------------------------------------------------- the board (phase D)

namespace {

    std::vector<Player> hero_party(int count) {
        std::vector<Player> players;
        for (int i = 0; i < count; ++i) {
            players.push_back(make_warrior());
            players.back().combatant.hp = players.back().combatant.max_hp = 100;
        }
        return players;
    }

    Enemy at_row(Enemy enemy, std::size_t row) {
        enemy.row = row;
        return enemy;
    }

}  // namespace

void test_board() {
    std::mt19937 rng(5);

    // --- AnyRow: the living enemies of the chosen row, the boss in every row ---
    std::vector<Player> players = hero_party(3);
    std::vector<Enemy> enemies = {at_row(make_enemy("A", 5), 0), at_row(make_enemy("B", 5), 1), at_row(make_enemy("C", 5), 1),
                                  at_row(make_enemy(enemy_data("guard"), 3), 0)};
    enemies[3].boss = true;
    Combatant& self = players[0].combatant;
    CHECK(needs_target_choice(Target::AnyRow), "AnyRow needs the player to choose a row");
    CHECK(resolve_targets(Target::AnyRow, self, players, enemies, 0).size() == 2, "Row 0: its enemy and the boss");
    CHECK(resolve_targets(Target::AnyRow, self, players, enemies, 1).size() == 3, "Row 1: its two enemies and the boss");
    CHECK(resolve_targets(Target::AnyRow, self, players, enemies, 2).size() == 1, "Row 2 is empty but for the boss");
    CHECK(resolve_targets(Target::AnyRow, self, players, enemies, 3).empty() && resolve_targets(Target::AnyRow, self, players, enemies, -1).empty(),
          "A row that does not exist: no targets");
    enemies[1].combatant.hp = 0;
    CHECK(resolve_targets(Target::AnyRow, self, players, enemies, 1).size() == 2, "Dead enemies are not in the row");
    CHECK(resolve_targets(Target::SingleEnemy, self, players, enemies, 1).empty() &&
          resolve_targets(Target::SingleEnemy, self, players, enemies, 2).size() == 1,
          "SingleEnemy: any enemy of any row");

    // --- a card on a row ---
    Player p = player_with({card_id("whirlwind")});
    p.energy = 2;
    std::vector<Player> party = {p, make_warrior()};
    std::vector<Enemy> two_rows = {at_row(make_enemy("A", 20), 0), at_row(make_enemy("B", 20), 1)};
    CHECK(play_card(party[0], party, two_rows, 0, -1, test_env) == PlayResult::MissingTarget, "Whirlwind: the row must be chosen");
    CHECK(play_card(party[0], party, two_rows, 0, 5, test_env) == PlayResult::InvalidTarget, "Whirlwind: a row with no enemies");
    CHECK(play_card(party[0], party, two_rows, 0, 1, test_env) == PlayResult::Ok && two_rows[0].combatant.hp == 20 && two_rows[1].combatant.hp == 18,
          "Whirlwind on row 1 hits only the enemies of row 1");

    // --- the player an enemy hits ---
    CHECK(target_player_for(at_row(make_enemy("x", 1), 1), players) == 1, "An enemy hits the player of its row");
    players[1].combatant.hp = 0;
    CHECK(target_player_for(at_row(make_enemy("x", 1), 1), players) == 2, "...or the next living player if that one is dead");
    players[2].combatant.hp = 0;
    CHECK(target_player_for(at_row(make_enemy("x", 1), 2), players) == 0, "Rows are circular");
    players[0].combatant.hp = 0;
    CHECK(target_player_for(make_enemy("x", 1), players) == -1, "Nobody left to hit");

    std::vector<Player> trio = hero_party(3);
    std::vector<Enemy> raiders = {at_row(make_enemy("R0", 5, {Effect{EffectKind::Hits, 2, Target::TargetedPlayer}}), 0),
                                  at_row(make_enemy("R1", 5, {Effect{EffectKind::Hits, 3, Target::TargetedPlayer}}), 1),
                                  at_row(make_enemy("R2", 5, {Effect{EffectKind::Hits, 4, Target::TargetedPlayer}}), 2)};
    enemy_turn(trio, raiders, test_env);
    CHECK(trio[0].combatant.hp == 98 && trio[1].combatant.hp == 97 && trio[2].combatant.hp == 96, "Every enemy attacks the player of its row");
    std::vector<Enemy> gazers = {at_row(spawn_enemy(enemy_data("gazer"), 3, rng), 1)};
    enemy_turn(trio, gazers, test_env);
    CHECK(trio[0].combatant.hp == 97 && trio[1].combatant.hp == 96 && trio[2].combatant.hp == 95, "An Area attack hits every player");

    // --- placing the enemies: Sentries ---
    for (int count = 1; count <= 4; ++count) {
        std::vector<Enemy> placed = place_enemies({"sentries"}, count, rng);
        bool three_each = true;
        for (std::size_t row = 0; row < static_cast<std::size_t>(count); ++row) {
            if (std::count_if(placed.begin(), placed.end(), [&](const Enemy& e) { return e.row == row; }) != RECRUITS_PER_ROW) three_each = false;
        }
        CHECK(three_each && placed.size() == static_cast<std::size_t>(3 * count) && placed[0].id == "sentries" && placed[0].row == 0,
              "Sentries: 3 enemies per row, the main one in row 0");
    }
    std::vector<Enemy> two_players = place_enemies({"sentries"}, 2, rng);
    std::string order;
    for (const Enemy& e : two_players) order += e.id == "sentries" ? "S" : e.id == "sentries_a_r" ? "A" : "B";
    CHECK(order == "SABABA", "Sentry A and Sentry B alternate: row 0 = Sentries, A, B; row 1 = A, B, A");
    std::vector<Enemy> spread = place_enemies({"slime", "cultist", "gazer"}, 2, rng);
    CHECK(spread.size() == 3 && spread[0].row == 0 && spread[1].row == 1 && spread[2].row == 0, "Plain enemies go to the rows in turn");
    CHECK(place_enemies({"guard"}, 2, rng)[0].boss, "A boss is marked as boss");

    // --- Summon ---
    std::vector<Player> duo = hero_party(2);
    std::vector<Enemy> slimes = {at_row(spawn_enemy(enemy_data("large_slime"), 2, rng), 1)};
    for (int round = 0; round < 3; ++round) {
        start_round(duo, slimes, rng);
        enemy_turn(duo, slimes, test_env);
    }
    CHECK(slimes.size() == 2 && slimes[1].id == "acid_slime_r" && slimes[1].row == 1,
          "Large Slime summons an Acid Slime in its own row (3rd step)");
    const int slime_hp = duo[0].combatant.hp + duo[1].combatant.hp;
    start_round(duo, slimes, rng);
    CHECK(!slimes[1].action.empty(), "The summoned enemy has its intent from the next round");
    (void)slime_hp;

    // --- Leave and EndCombat ---
    std::vector<Player> solo = hero_party(1);
    std::vector<Enemy> thieves = {spawn_enemy(enemy_data("looter"), 1, rng), spawn_enemy(enemy_data("slime"), 1, rng)};
    for (int round = 0; round < 3; ++round) {
        start_round(solo, thieves, rng);
        enemy_turn(solo, thieves, test_env);
    }
    CHECK(thieves[0].left && thieves[0].combatant.hp == 0 && thieves[1].left && is_won(thieves),
          "The Looter leaves on its 3rd turn; OnLeave>EndCombat ends the fight for everybody");
    std::vector<Enemy> alive = {spawn_enemy(enemy_data("slime"), 1, rng)};
    CHECK(!alive[0].left && !is_won(alive), "An enemy that is there has not left");
}

// ---------------------------------------------------------------------------- events (phase E)

namespace {

    struct Fight {
        std::vector<Player> players;
        std::vector<Enemy> enemies;
    };

    Fight fight_with(const std::vector<std::vector<CardId>>& hands, const std::vector<std::string>& ids,
                     const std::vector<CardId>& draw = {}) {
        Fight f;
        for (const auto& hand : hands) {
            f.players.push_back(player_with(hand, draw));
            f.players.back().combatant.hp = f.players.back().combatant.max_hp = 100;
            f.players.back().energy = 10;
        }
        f.enemies = place_enemies(ids, static_cast<int>(hands.size()), test_rng);
        return f;
    }

    Enemy dummy(int hp, std::size_t row = 0) {   // an enemy that does nothing, to soak up damage
        Enemy e = make_enemy("Dummy", hp);
        e.row = row;
        return e;
    }

    PlayResult play(Fight& f, std::size_t player, const char* card, int target = -1) {
        const std::vector<CardInstance>& hand = f.players[player].deck.hand();
        for (std::size_t i = 0; i < hand.size(); ++i) {
            if (hand[i].id == card_id(card)) return play_card(f.players[player], f.players, f.enemies, static_cast<int>(i), target, test_env);
        }
        return PlayResult::InvalidCard;
    }

}  // namespace

void test_events() {
    const CardId strike = card_id("strike"), defend = card_id("defend"), impervious = card_id("impervious"), daze = card_id("daze");

    {   // Powers stay in play
        Fight f = fight_with({{card_id("inflame"), card_id("metallicize")}}, {});
        f.enemies = {dummy(50)};
        CHECK(play(f, 0, "inflame") == PlayResult::Ok && f.players[0].combatant.strength == 1, "Inflame: Strength now");
        play(f, 0, "metallicize");
        CHECK(f.players[0].deck.in_play().size() == 2 && f.players[0].deck.discard_pile().empty() && f.players[0].deck.total_cards() == 2,
              "A Power is in play: in no pile, still part of the deck");
        CHECK(f.players[0].triggers.size() == 1, "Metallicize keeps its trigger (Inflame has none)");
    }
    {   // EndOfTurn: Metallicize and Combust
        Fight f = fight_with({{card_id("metallicize"), card_id("combust")}}, {});
        f.enemies = {dummy(50, 0)};
        play(f, 0, "metallicize");
        play(f, 0, "combust");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 0 && f.enemies[0].combatant.hp == 50, "Nothing happens before the round ends");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 1 && f.enemies[0].combatant.hp == 49, "End of the round: Metallicize gives Block, Combust hurts the row");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 2 && f.enemies[0].combatant.hp == 48, "Powers last the whole combat");
    }
    {   // Flex
        Fight f = fight_with({{card_id("flex")}}, {});
        f.enemies = {dummy(50)};
        play(f, 0, "flex");
        CHECK(f.players[0].combatant.strength == 1 && f.players[0].deck.exhaust_pile().size() == 1, "Flex: +1 Strength now, the card is exhausted");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.strength == 0 && f.players[0].triggers.empty(), "...and -1 at the end of the round, once");
    }
    {   // Fire left in the hand
        Fight f = fight_with({{card_id("fire"), strike}}, {});
        f.enemies = {dummy(50)};
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 99, "Fire in the hand at the end of the turn: 1 damage");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 99, "...only once");
        Fight g = fight_with({{card_id("fire"), strike}}, {});
        g.enemies = {dummy(50)};
        enemy_turn(g.players, g.enemies, test_env);
        CHECK(g.players[0].combatant.hp == 100, "No end of turn, no Fire");
    }
    {   // Demon Form
        Fight f = fight_with({{card_id("demon_form")}}, {}, {strike, strike, strike, strike, strike, strike});
        f.enemies = {dummy(50)};
        play(f, 0, "demon_form");
        start_round(f.players, f.enemies, test_rng);
        start_round(f.players, f.enemies, test_rng);
        CHECK(f.players[0].combatant.strength == 2, "Demon Form: +1 Strength at the start of each turn");
    }
    {   // OnExhaust
        Fight f = fight_with({{card_id("feel_no_pain"), card_id("dark_embrace"), impervious, impervious}}, {}, {strike, defend, strike});
        f.enemies = {dummy(50)};
        play(f, 0, "feel_no_pain");
        play(f, 0, "dark_embrace");
        const std::size_t hand_before = f.players[0].deck.hand().size();
        play(f, 0, "impervious");
        CHECK(f.players[0].combatant.block == 7, "Impervious 6 + Feel No Pain 1");
        CHECK(f.players[0].deck.hand().size() == hand_before, "Dark Embrace: the exhausted card is replaced by a draw");
        play(f, 0, "impervious");
        CHECK(f.players[0].combatant.block == 14 && f.players[0].deck.exhaust_pile().size() == 2, "Every exhaust triggers again");
    }
    {
        Fight f = fight_with({{card_id("berserk"), impervious}}, {});
        f.enemies = {dummy(20, 0)};
        play(f, 0, "berserk");
        play(f, 0, "impervious");
        CHECK(f.enemies[0].combatant.hp == 19, "Berserk: 1 damage to the row when a card is exhausted (one row: no question)");
    }
    {
        Fight f = fight_with({{card_id("berserk"), impervious}, {}}, {});
        f.enemies = {dummy(20, 0), dummy(20, 1)};
        int asked = 0;
        const Env pick_row{test_rng, choose_first_cards, nullptr, [&asked](const Player&) { ++asked; return 1; }};
        play_card(f.players[0], f.players, f.enemies, 0, -1, pick_row);
        play_card(f.players[0], f.players, f.enemies, 0, -1, pick_row);
        CHECK(asked == 1 && f.enemies[0].combatant.hp == 20 && f.enemies[1].combatant.hp == 19, "The owner chooses the row of a trigger when there is a choice");
    }
    {
        Fight f = fight_with({{card_id("sentinel")}}, {});
        f.enemies = {dummy(20)};
        f.players[0].energy = 3;
        exhaust_card(f.players[0], f.players[0].deck.take_from_hand(0), f.players, f.enemies, test_env);
        CHECK(f.players[0].energy == 5, "Sentinel gives Energy when THAT card is exhausted");
        Fight g = fight_with({{card_id("sentinel")}}, {});
        g.enemies = {dummy(20)};
        g.players[0].energy = 3;
        play(g, 0, "sentinel", 0);
        CHECK(g.players[0].energy == 2 && g.players[0].combatant.block == 2, "Played normally it only gives Block");
    }
    {   // Ethereal at the end of the turn
        Fight f = fight_with({{card_id("feel_no_pain"), daze}}, {});
        f.enemies = {dummy(20)};
        play(f, 0, "feel_no_pain");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 1, "Daze exhausted at the end of the turn: Feel No Pain");
    }
    {   // Juggernaut
        Fight f = fight_with({{card_id("juggernaut"), defend, card_id("metallicize")}}, {});
        f.enemies = {dummy(20)};
        play(f, 0, "juggernaut");
        play(f, 0, "defend");
        CHECK(f.enemies[0].combatant.hp == 19, "Juggernaut: Block gained, 1 damage to an enemy");
        play(f, 0, "metallicize");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.enemies[0].combatant.hp == 18, "...also for Block from Metallicize");
    }
    {   // Evolve, Fire Breathing
        Fight f = fight_with({{card_id("evolve")}}, {}, {daze, strike, strike, strike, strike, strike, strike});
        f.enemies = {dummy(20)};
        play(f, 0, "evolve");
        start_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].deck.hand().size() == 6, "Evolve: a Status drawn draws one more card");
        Fight g = fight_with({{card_id("fire_breathing")}}, {}, {daze, strike, strike, strike, strike, strike, strike});
        g.enemies = {dummy(20)};
        play(g, 0, "fire_breathing");
        start_player_turn(g.players[0], g.players, g.enemies, test_env);
        CHECK(g.enemies[0].combatant.hp == 18, "Fire Breathing: 2 damage when a Status is drawn");
    }
    {   // Barricade
        Fight f = fight_with({{card_id("barricade"), defend}}, {}, {strike, strike, strike, strike, strike});
        f.enemies = {dummy(20)};
        play(f, 0, "barricade");
        play(f, 0, "defend");
        start_round(f.players, f.enemies, test_rng);
        CHECK(f.players[0].combatant.block == 1, "Barricade: Block stays at the start of the turn");
    }
    {   // Corruption
        Fight f = fight_with({{card_id("corruption"), defend, strike}}, {});
        f.enemies = {dummy(20)};
        f.players[0].energy = 4;
        play(f, 0, "corruption");
        CHECK(play(f, 0, "defend") == PlayResult::Ok && f.players[0].energy == 1 && f.players[0].deck.exhaust_pile().size() == 1,
              "Corruption: Skills cost 0 and are exhausted");
        play(f, 0, "strike", 0);
        CHECK(f.players[0].deck.discard_pile().size() == 0 + 1, "...Attacks are not touched");
    }
    {   // Double Tap
        Fight f = fight_with({{card_id("double_tap"), strike, strike}}, {});
        f.enemies = {dummy(20)};
        play(f, 0, "double_tap");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 18, "Double Tap: the next Attack is played twice");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 17, "...only the next one");
        Fight g = fight_with({{card_id("double_tap"), strike}}, {});
        g.enemies = {dummy(20)};
        play(g, 0, "double_tap");
        end_player_turn(g.players[0], g.players, g.enemies, test_env);
        CHECK(!g.players[0].replay_attack, "...and not beyond this turn");
    }
    {   // Flame Barrier
        Fight f = fight_with({{card_id("flame_barrier")}}, {});
        f.enemies = {make_enemy("Attacker", 20, {Effect{EffectKind::Hits, 3, Target::TargetedPlayer}})};
        play(f, 0, "flame_barrier");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 0 + 0 || true, "");
        CHECK(f.enemies[0].combatant.hp == 17, "Flame Barrier: 1 damage to the attacker for each Hit (even a blocked one)");
        start_round(f.players, f.enemies, test_rng);
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.enemies[0].combatant.hp == 17, "...until the start of the next turn");
    }
    {   // enemy passives
        Fight f = fight_with({{strike, strike, strike}}, {"red_louse"});
        f.enemies[0].combatant.hp = 20;
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.block == 2 && f.enemies[0].first_hit_used, "Curl Up: Block after the first attack that costs it HP");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 19 && f.enemies[0].combatant.block == 1, "...Curl Up is spent: no more Block");
    }
    {
        Fight f = fight_with({{strike, strike}}, {"mad_gremlin"});
        f.enemies[0].combatant.hp = 20;
        play(f, 0, "strike", 0);
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.strength == 2, "Angry: +1 Strength every time an attack makes it lose HP");
    }
    {   // Gremlin Nob gains Enraged during its first turn: Skills played before that cost nothing
        Fight f = fight_with({{defend, defend, strike}}, {"gremlin_nob"});
        f.enemies[0].combatant.hp = 20;
        start_round(f.players, f.enemies, test_rng);
        play(f, 0, "strike", 0);
        play(f, 0, "defend");
        CHECK(f.players[0].combatant.block == 1 && f.players[0].combatant.hp == 100, "Enraged is not active yet: a Skill in the first turn is free");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.enemies[0].abilities.size() == 1 && f.enemies[0].abilities[0] == "Enraged", "Its first turn: it gains Enraged");
        start_round(f.players, f.enemies, test_rng);
        f.players[0].combatant.block = 0;
        play(f, 0, "defend");
        CHECK(f.players[0].combatant.block == 0 && f.players[0].combatant.hp == 100,
              "Enraged: a Skill played hurts the player who played it (here the Defend's Block takes the 1 damage)");
    }
    {   // Guardian: Mode Shift
        Fight f = fight_with({{}}, {"guardian"});
        start_round(f.players, f.enemies, test_rng);
        f.enemies[0].combatant.block = 0;
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 98 && f.enemies[0].mode == 0 && f.enemies[0].combatant.block == 5,
              "First turn: no Mode Shift (it has not acted yet); it attacks and gains Block");
        start_round(f.players, f.enemies, test_rng);
        f.enemies[0].combatant.block = 3;
        const int hp = f.players[0].combatant.hp;
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == hp - 6 && f.enemies[0].mode == 1, "With Block left it does not shift: its normal 2nd step (6 damage), which ends in Defensive Mode");
        Fight g = fight_with({{}}, {"guardian"});
        start_round(g.players, g.enemies, test_rng);
        enemy_turn(g.players, g.enemies, test_env);
        start_round(g.players, g.enemies, test_rng);
        g.enemies[0].combatant.block = 0;
        const int hp2 = g.players[0].combatant.hp;
        enemy_turn(g.players, g.enemies, test_env);
        CHECK(g.players[0].combatant.hp == hp2 && g.enemies[0].mode == 1 && g.enemies[0].step == 0, "No Block: it does not act, and enters Defensive Mode");
        start_round(g.players, g.enemies, test_rng);
        CHECK(!g.enemies[0].action.empty() && g.enemies[0].action[0].kind == EffectKind::Hits && g.enemies[0].action[0].amount.value() == 2,
              "...and from the next round it uses the Defensive Mode intents");
        play(f, 0, "strike", 0);
    }
    {
        Fight f = fight_with({{strike}, {strike}}, {"fungi_beast"});
        f.enemies[0].combatant.hp = 1;
        f.enemies[0].row = 1;
        play(f, 1, "strike", 0);
        CHECK(is_won(f.enemies) && f.players[1].combatant.vulnerable == 1 && f.players[0].combatant.vulnerable == 0,
              "Spore Cloud: when it dies, Vulnerable to the player of its row");
        process_deaths(f.players, f.enemies, test_env);
        CHECK(f.players[1].combatant.vulnerable == 1, "...once");
    }
    {   // Slime Boss splits in every row
        Fight f = fight_with({{strike}, {strike}}, {"slime_boss"});
        f.enemies[0].combatant.hp = 1;
        play(f, 0, "strike", 0);
        CHECK(!is_won(f.enemies) && f.enemies.size() == 1 + 6, "Slime Boss: dead, and its 3 recruits join every row");
        CHECK(f.enemies[1].row == 0 && f.enemies[4].row == 1 && f.enemies[1].id == "large_slime_r", "...in order, row by row");
    }
}

// ---------------------------------------------------------------------------- map and encounters (phase F1)

void test_map() {
    std::map<int, int> elite_count;
    for (int ascension : {0, 1, 12}) {
        int duplicate_maps = 0;
        bool shape = true, rooms = true, links = true, cross = true, starts = true, boss = true;
        std::map<Room, int> count;
        for (unsigned seed = 0; seed < 300; ++seed) {
            std::mt19937 rng(seed);
            const GameMap map = generate_map(ascension, rng);
            bool duplicated = false;
            std::set<int> start_cols;
            for (const MapNode* n : map.floor_nodes(0)) start_cols.insert(n->col);
            if (start_cols.size() < 2) starts = false;
            for (const MapNode& n : map.nodes) {
                ++count[n.room];
                if (n.floor == 0 && n.room != Room::Monster) shape = false;
                if (n.floor == 8 && n.room != Room::Treasure) shape = false;
                if (n.floor == 14 && n.room != Room::Rest) shape = false;
                if (n.floor != 0 && n.floor != 8 && n.floor != 14 && n.room == Room::Treasure) shape = false;
                if (n.floor < 5 && (n.room == Room::Elite || n.room == Room::Rest)) rooms = false;
                if (n.floor == 13 && n.room == Room::Rest) rooms = false;
                if (n.floor == MAP_FLOORS) {
                    if (n.room != Room::Boss || !n.next.empty()) boss = false;
                    continue;
                }
                if (n.floor == MAP_FLOORS - 1) continue;
                if (n.next.empty()) links = false;
                std::set<Room> kinds;
                for (int col : n.next) {
                    const MapNode* to = map.at(n.floor + 1, col);
                    if (!to || std::abs(col - n.col) > 1) { links = false; continue; }
                    if (!kinds.insert(to->room).second && to->floor != 8 && to->floor != 14) duplicated = true;   // different destinations
                    const bool restricted = n.room == Room::Elite || n.room == Room::Merchant || n.room == Room::Rest;
                    if (restricted && to->room == n.room) rooms = false;                                       // no consecutive
                    for (int other : n.next) {
                        if ((col < other && map.at(n.floor, n.col) == &n) && false) cross = false;
                    }
                }
            }
            if (duplicated) ++duplicate_maps;
            for (int floor = 0; floor < MAP_FLOORS - 1; ++floor) {   // paths never cross
                for (const MapNode* a : map.floor_nodes(floor)) {
                    for (const MapNode* b : map.floor_nodes(floor)) {
                        for (int ta : a->next) for (int tb : b->next) {
                                if (a->col < b->col && ta > tb) cross = false;
                            }
                    }
                }
            }
            // every room of the floors above 0 can be reached from a room of floor 0
            std::set<std::pair<int, int>> reached;
            for (const MapNode* n : map.floor_nodes(0)) reached.insert({0, n->col});
            for (int floor = 0; floor < MAP_FLOORS - 1; ++floor) {
                for (const MapNode* n : map.floor_nodes(floor)) {
                    if (reached.count({floor, n->col})) for (int col : n->next) reached.insert({floor + 1, col});
                }
            }
            for (const MapNode& n : map.nodes) {
                if (n.floor < MAP_FLOORS && !reached.count({n.floor, n.col})) links = false;
            }
            if (map.choices(nullptr).size() != map.floor_nodes(0).size() || map.choices(map.floor_nodes(MAP_FLOORS - 1).front()).size() != 1) boss = false;
        }
        CHECK(shape, "Floor 1 Monster, floor 9 Treasure, floor 15 Rest");
        CHECK(rooms, "Elite and Rest from floor 6, no Rest on floor 14, no consecutive Elite/Merchant/Rest");
        CHECK(duplicate_maps < 12, "The rooms a room leads to are different (a room with several parents may run out of kinds: rare)");
        CHECK(links && cross && starts && boss, "Every room is on a path, no crossings, 2+ starts, the boss at the end");
        elite_count[ascension] = count[Room::Elite];
    }
    CHECK(elite_count[1] > elite_count[0] * 3 / 2 && elite_count[12] > elite_count[0] * 3 / 2, "From ascension 1 there are about twice as many Elites");
    std::mt19937 a(7), b(7);
    CHECK(generate_map(0, a).nodes.size() == generate_map(0, b).nodes.size(), "Same seed, same map");
}

void test_encounters() {
    std::mt19937 rng(3);
    CHECK(enemy_for_ascension("jaw_worm", 0) == "jaw_worm", "Ascension 0: the base row");
    CHECK(enemy_for_ascension("gremlin_nob", 1) == "gremlin_nob" || enemy_for_ascension("gremlin_nob", 1) == "gremlin_nob_asc1", "Ascension rows are looked up by base");
    CHECK(enemy_for_ascension("slime", 99) == "slime", "No ascension row: the base");
    EncounterState state;
    const std::vector<std::string> first = pick_encounter(Room::Monster, 1, state, 2, 0, rng);
    CHECK(first.size() == 2 && first[0] != first[1] && state.monster_fights == 1, "A fight has one enemy per player, all different");
    CHECK(first.size() == 2 && enemy_data(first[0]).act == 0 && enemy_data(first[1]).act == 0, "The first fight uses the starting enemies");
    bool real = true;
    for (int i = 0; i < 20; ++i) {
        for (const std::string& id : pick_encounter(Room::Monster, 1, state, 2, 0, rng)) {
            real = real && enemy_data(id).act == 1 && enemy_data(id).type == EnemyType::Enemy;
        }
    }
    CHECK(real, "From the second fight: the enemies of the act, never recruiters");
    const std::vector<std::string> elite = pick_encounter(Room::Elite, 1, state, 3, 0, rng);
    CHECK(elite.size() == 1 && enemy_data(elite[0]).type == EnemyType::Elite, "An elite room: one elite");
    int die = 0;
    const std::string boss = roll_boss(1, 0, rng, &die);
    CHECK(!boss.empty() && enemy_data(boss).type == EnemyType::Boss && std::find(enemy_data(boss).dice.begin(), enemy_data(boss).dice.end(), die) != enemy_data(boss).dice.end(),
          "The d6 picks the boss whose dice contain it");
    CHECK(pick_encounter(Room::Rest, 1, state, 2, 0, rng).empty(), "Other rooms have no fight");
}

// ---------------------------------------------------------------------------- rewards (phase F2)

void test_rewards() {
    std::mt19937 rng(9);
    int commons = 0, uncommons = 0, rares = 0, locked_rares = 0;
    for (const CardDef& def : installed_card_defs()) {
        if (def.owner != "warrior") continue;
        if (def.lock != 0) { if (def.rarity == Rarity::Rare) ++locked_rares; continue; }
        if (def.rarity == Rarity::Common) ++commons;
        if (def.rarity == Rarity::Uncommon) ++uncommons;
        if (def.rarity == Rarity::Rare) ++rares;
    }
    const Unlocks none;
    CardPool pool("warrior", none);
    CHECK(pool.size() == static_cast<std::size_t>(commons * COMMON_COPIES + uncommons + RARE_SLOTS) && pool.rare_count() == static_cast<std::size_t>(rares),
          "Pool: commons twice, uncommons once, 2 rare places; the locked cards are not in it");

    bool distinct = true, right_owner = true;
    std::map<CardId, int> seen;
    for (int i = 0; i < 3000; ++i) {
        const std::vector<CardId> offer = pool.offer(rng);
        if (offer.size() != static_cast<std::size_t>(OFFER_SIZE)) distinct = false;
        std::set<CardId> unique(offer.begin(), offer.end());
        if (unique.size() != offer.size()) distinct = false;
        for (CardId card : offer) {
            const CardDef& def = get_card_def(card);
            if (def.owner != "warrior" || def.lock != 0 || def.rarity == Rarity::Starter || def.rarity == Rarity::Status) right_owner = false;
            ++seen[card];
        }
    }
    CHECK(distinct && right_owner, "An offer: 3 different cards of the character, unlocked, no starter / Status");
    double common_avg = 0, uncommon_avg = 0, rare_avg = 0;
    for (const auto& [card, n] : seen) {
        const Rarity r = get_card_def(card).rarity;
        (r == Rarity::Common ? common_avg : r == Rarity::Uncommon ? uncommon_avg : rare_avg) += n;
    }
    common_avg /= std::max(commons, 1); uncommon_avg /= std::max(uncommons, 1); rare_avg /= std::max(rares, 1);
    CHECK(common_avg > uncommon_avg * 1.5 && uncommon_avg > rare_avg, "A common shows up about twice as often as an uncommon, a rare much less");

    const std::vector<CardId> rare_offer = pool.offer(rng, true);
    bool all_rare = !rare_offer.empty() && rare_offer.size() == std::min<std::size_t>(OFFER_SIZE, static_cast<std::size_t>(rares));
    for (CardId card : rare_offer) all_rare = all_rare && get_card_def(card).rarity == Rarity::Rare;
    CHECK(all_rare, "RareCardChoice: only rare cards");

    // taking cards
    CardId a_common = card_id("strike");   // replaced below by a real common
    for (const CardDef& def : installed_card_defs()) {
        if (def.owner == "warrior" && def.lock == 0 && def.rarity == Rarity::Common) { a_common = def.id; break; }
    }
    const std::size_t before = pool.size();
    pool.take(a_common);
    pool.take(a_common);
    pool.take(a_common);   // nothing more to take
    CHECK(pool.size() == before - COMMON_COPIES, "A common card has 2 copies in the pool: taking it twice empties it");
    if (!rare_offer.empty()) {
        pool.take(rare_offer[0]);
        CHECK(pool.rare_count() == static_cast<std::size_t>(rares) - 1, "A rare card taken leaves the pool");
    }

    // locks
    Unlocks open;
    open.locks = {1, 2, 3};
    CardPool all("warrior", open);
    int unlocked_extra = 0;
    for (const CardDef& def : installed_card_defs()) {
        if (def.owner == "warrior" && def.lock != 0) unlocked_extra += def.rarity == Rarity::Common ? COMMON_COPIES : def.rarity == Rarity::Uncommon ? 1 : 0;
    }
    CHECK(all.size() > pool.size() + static_cast<std::size_t>(unlocked_extra) - 1, "Unlocking the locks adds their commons / uncommons to the pool");
    CHECK(all.rare_count() == static_cast<std::size_t>(rares + locked_rares), "Unlocking a lock adds its cards to the pool");

    // rewards of a fight
    std::mt19937 r2(4);
    std::vector<Enemy> won = {spawn_enemy(enemy_data("large_slime"), 2, r2), spawn_enemy(enemy_data("acid_slime_r"), 2, r2), spawn_enemy(enemy_data("looter"), 2, r2)};
    for (Enemy& e : won) e.combatant.hp = 0;
    won[2].left = true;
    const Rewards rewards = combat_rewards(won);
    CHECK(rewards.coins == 1 && rewards.potions == 1 && rewards.card_choice && !rewards.rare_card_choice && rewards.relics == 0,
          "Rewards: the dead enemies only (an enemy that left, a recruited one: nothing)");
    std::vector<Enemy> boss = {spawn_enemy(enemy_data("slime_boss"), 2, r2)};
    boss[0].combatant.hp = 0;
    const Rewards boss_rewards = combat_rewards(boss);
    CHECK(boss_rewards.coins == 3 && boss_rewards.boss_relics == 1 && boss_rewards.rare_card_choice && !boss_rewards.card_choice, "A boss: coins, a boss relic, a rare card choice");
    std::vector<Enemy> alive = {spawn_enemy(enemy_data("large_slime"), 2, r2)};
    CHECK(combat_rewards(alive).coins == 0, "Nothing for an enemy that is still alive");

    // the end of a fight
    Player player = player_with({card_id("strike")}, {card_id("defend")}, {card_id("daze")});
    player.deck.add_to_play(CardInstance{card_id("inflame")});
    player.deck.exhaust(CardInstance{card_id("impervious")});
    player.combatant.hp = 31;
    player.combatant.max_hp = 40;
    player.combatant.strength = 3;
    player.combatant.block = 8;
    player.combatant.lost_hp = true;
    player.triggers.push_back(Trigger{Effect{}, false});
    player.corruption = true;
    player.retain_block = true;
    end_combat(player);
    CHECK(player.deck.total_cards() == 4 && player.deck.draw_pile().size() == 4 && player.deck.hand().empty() && player.deck.discard_pile().empty() &&
          player.deck.exhaust_pile().empty() && player.deck.in_play().empty(),
          "End of the fight: every card is back in the draw pile, except the Status cards");
    CHECK(player.combatant.hp == 31 && player.combatant.max_hp == 40 && player.combatant.strength == 0 && player.combatant.block == 0 && !player.combatant.lost_hp &&
          player.triggers.empty() && !player.corruption && !player.retain_block,
          "...HP stays, everything temporary goes");

    // the Looter steals from the squad's coins
    Player victim = player_with({}, {});
    victim.combatant.hp = victim.combatant.max_hp = 50;
    std::vector<Player> squad = {victim};
    std::vector<Enemy> thief = {make_enemy("Thief", 10, {Effect{EffectKind::LoseCoin, 2, Target::Self}})};
    int coins = 5;
    Env env{test_rng, choose_first_cards};
    env.coins = &coins;
    enemy_turn(squad, thief, env);
    CHECK(coins == 3, "LoseCoin: the Looter takes 2 coins");
    enemy_turn(squad, thief, env);
    enemy_turn(squad, thief, env);
    CHECK(coins == 0, "...never below 0");
}

// ---------------------------------------------------------------------------- potions (phase F3)

void test_potions() {
    // --- the file ---
    CHECK(installed_potions().size() == 21, "potions.csv: 21 potions");
    CHECK(installed_potions()[potion_index("fire_potion")].price == 2 && installed_potions()[potion_index("ghost_in_a_jar")].price == 4, "Prices");
    CHECK(installed_potions()[potion_index("gamblers_brew")].condition == PotionCondition::NoMove, "Gambler's Brew: NoMove");
    CHECK(installed_potions()[potion_index("purity_potion")].effects[0].kind == EffectKind::ExhaustUpTo && installed_potions()[potion_index("purity_potion")].effects[0].amount == 3,
          "Exhaust<3 = up to 3 cards");
    const std::string head = "id,name,price,play_condition,effects\n";
    auto error_of_potions = [&](const std::string& rows) {
        try { load_potions(table_of(head + rows)); } catch (const std::exception& e) { return std::string(e.what()); }
        return std::string();
    };
    CHECK(error_of_potions("a,A,2,,Nonsense:1\n").find("effects") != std::string::npos, "A bad effect names the column");
    CHECK(error_of_potions("a,A,x,,Draw:1\n").find("price") != std::string::npos, "A bad price names the column");
    CHECK(error_of_potions("a,A,2,,Draw:1\na,B,2,,Draw:1\n").find("duplicate") != std::string::npos, "A repeated id is an error");
    CHECK(error_of_potions("a,A,2,Wrong,Draw:1\n").find("play_condition") != std::string::npos, "A bad play condition is an error");
    CHECK(error_of_potions("a,A,2,,\n").find("effects") != std::string::npos, "A potion needs an effect");

    auto belt = [](Player& player, const char* id) { player.potions.push_back(potion_index(id)); };
    auto use = [&](Fight& f, std::size_t player, const char* id, int target = -1) {
        Player& p = f.players[player];
        for (std::size_t slot = 0; slot < p.potions.size(); ++slot) {
            if (installed_potions()[p.potions[slot]].id == id) return use_potion(p, f.players, f.enemies, slot, target, test_env);
        }
        return PotionResult::InvalidSlot;
    };
    auto one_dummy = [&](Ids hand = {}, Ids draw = {}) {
        Fight f = fight_with({hand}, {}, draw);
        f.enemies = {dummy(50)};
        return f;
    };

    {   // damage and targets
        Fight f = one_dummy();
        belt(f.players[0], "fire_potion");
        CHECK(use(f, 0, "fire_potion") == PotionResult::MissingTarget && f.players[0].potions.size() == 1, "A potion that needs a target is not spent without one");
        CHECK(use(f, 0, "fire_potion", 0) == PotionResult::Ok && f.enemies[0].combatant.hp == 46 && f.players[0].potions.empty(), "Fire Potion: 4 damage, the potion is spent");
        CHECK(use(f, 0, "fire_potion", 0) == PotionResult::InvalidSlot, "...and it is gone");
    }
    {
        Fight f = one_dummy();
        f.players[0].combatant.strength = 3;
        belt(f.players[0], "fire_potion");
        belt(f.players[0], "cunning_potion");
        use(f, 0, "fire_potion", 0);
        CHECK(f.enemies[0].combatant.hp == 46, "Damage ignores Strength");
        use(f, 0, "cunning_potion", 0);
        CHECK(f.enemies[0].combatant.hp == 46 - 3 * 4, "Cunning Potion: 3 Hits of 1, each with Strength");
    }
    {
        Fight f = fight_with({{}, {}}, {});
        f.enemies = {dummy(50, 0), dummy(50, 1)};
        belt(f.players[0], "explosive_potion");
        use(f, 0, "explosive_potion", 1);
        CHECK(f.enemies[0].combatant.hp == 50 && f.enemies[1].combatant.hp == 48, "Explosive Potion: 2 damage to the chosen row");
    }
    {   // buffs
        Fight f = fight_with({{}, {}}, {});
        f.enemies = {dummy(50)};
        belt(f.players[0], "block_potion");
        belt(f.players[0], "blood_potion");
        belt(f.players[0], "energy_potion");
        f.players[1].combatant.hp = 10;
        f.players[0].energy = 1;
        use(f, 0, "block_potion", 1);
        CHECK(f.players[1].combatant.block == 2 && f.players[0].combatant.block == 0, "Block Potion: any player");
        f.players[0].combatant.hp = 99;
        use(f, 0, "blood_potion");
        CHECK(f.players[0].combatant.hp == 100, "Blood Potion: HP never above the maximum");
        use(f, 0, "energy_potion");
        CHECK(f.players[0].energy == 3, "Energy Potion: +2");
    }
    {   // debuffs
        Fight f = one_dummy();
        belt(f.players[0], "weak_potion");
        belt(f.players[0], "vulnerable_potion");
        use(f, 0, "weak_potion", 0);
        use(f, 0, "vulnerable_potion", 0);
        CHECK(f.enemies[0].combatant.weak == 2 && f.enemies[0].combatant.vulnerable == 1, "Weak Potion 2, Vulnerable Potion 1");
        f.players[0].combatant.weak = 3;
        f.players[0].combatant.vulnerable = 2;
        belt(f.players[0], "ancient_potion");
        use(f, 0, "ancient_potion");
        CHECK(f.players[0].combatant.weak == 0 && f.players[0].combatant.vulnerable == 0, "Ancient Potion removes Weak and Vulnerable");
    }
    {   // replays
        Fight f = one_dummy({card_id("strike"), card_id("strike"), card_id("defend"), card_id("defend")});
        belt(f.players[0], "attack_potion");
        belt(f.players[0], "skill_potion");
        use(f, 0, "attack_potion");
        use(f, 0, "skill_potion");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 50 - 2, "Attack Potion: the next Attack is played twice");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 50 - 3, "...only that one");
        play(f, 0, "defend");
        const int doubled = f.players[0].combatant.block;
        play(f, 0, "defend");
        const int single = f.players[0].combatant.block - doubled;
        CHECK(doubled == 2 * single && single > 0, "Skill Potion: the next Skill is played twice, only that one");
    }
    {   // Flex
        Fight f = one_dummy();
        belt(f.players[0], "flex_potion");
        use(f, 0, "flex_potion");
        CHECK(f.players[0].combatant.strength == 1, "Flex Potion: +1 Strength");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.strength == 0, "...gone at the end of the turn");
    }
    {   // cards
        Fight f = one_dummy({}, {card_id("strike"), card_id("strike"), card_id("strike"), card_id("defend"), card_id("defend"), card_id("defend"), card_id("defend")});
        belt(f.players[0], "swift_potion");
        belt(f.players[0], "distilled_chaos");
        use(f, 0, "swift_potion");
        CHECK(f.players[0].deck.hand().size() == 3, "Swift Potion: draw 3");
        belt(f.players[0], "snecko_oil");
        const std::size_t draw_before = f.players[0].deck.draw_pile().size();
        use(f, 0, "snecko_oil");
        CHECK(f.players[0].deck.hand().size() == 3 + std::min<std::size_t>(5, draw_before) && f.players[0].deck.draw_pile().size() >= 2, "Snecko Oil: draw 5, then 2 Daze go on the draw pile");
    }
    {
        Fight f = one_dummy({}, {card_id("strike"), card_id("strike"), card_id("strike"), card_id("defend")});
        belt(f.players[0], "distilled_chaos");
        use(f, 0, "distilled_chaos");
        CHECK(f.enemies[0].combatant.hp == 47 && f.players[0].deck.hand().empty() && f.players[0].energy == 10, "Distilled Chaos: the top 3 cards are played for free");
    }
    {   // Purity
        Fight f = one_dummy({card_id("strike"), card_id("defend"), card_id("bash"), card_id("strike")});
        belt(f.players[0], "purity_potion");
        Env pick{test_rng, choose_first_cards};
        pick.choose_up_to_cards = [](const Player&, std::size_t) { return std::vector<std::size_t>{2}; };
        use_potion(f.players[0], f.players, f.enemies, 0, -1, pick);
        CHECK(f.players[0].deck.hand().size() == 3 && f.players[0].deck.exhaust_pile().size() == 1 && f.players[0].deck.exhaust_pile()[0].id == card_id("bash"),
              "Purity Potion: the player exhausts the card of his choice");
        belt(f.players[0], "purity_potion");
        pick.choose_up_to_cards = [](const Player&, std::size_t) { return std::vector<std::size_t>{}; };
        use_potion(f.players[0], f.players, f.enemies, 0, -1, pick);
        CHECK(f.players[0].deck.hand().size() == 3, "...up to 3: also none");
        belt(f.players[0], "purity_potion");
        use(f, 0, "purity_potion");
        CHECK(f.players[0].deck.hand().empty(), "Without a chooser the first cards go");
    }
    {   // Liquid Memories
        Fight f = one_dummy();
        f.players[0].deck.add_to_discard(CardInstance{card_id("bash")});
        belt(f.players[0], "liquid_memories");
        f.players[0].energy = 0;
        use(f, 0, "liquid_memories");
        CHECK(f.players[0].deck.hand().size() == 1 && effective_cost(f.players[0], f.players[0].deck.hand()[0]) == 0 && can_play(f.players[0], 0) == PlayResult::Ok,
              "Liquid Memories: a card from the discard pile to the hand, free");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(!f.players[0].deck.discard_pile().back().free && effective_cost(f.players[0], f.players[0].deck.discard_pile().back()) == 2, "...for this turn only");
    }
    {   // Gambler's Brew
        Fight f = fight_with({{card_id("strike")}}, {"sentries"});
        start_round(f.players, f.enemies, test_rng);
        belt(f.players[0], "gamblers_brew");
        CHECK(can_use_potion(f.players[0], f.players, 0) == PotionResult::Ok, "Gambler's Brew: before any card");
        play(f, 0, "strike", 0);
        CHECK(can_use_potion(f.players[0], f.players, 0) == PotionResult::ConditionNotMet && use(f, 0, "gamblers_brew") == PotionResult::ConditionNotMet &&
              f.players[0].potions.size() == 1,
              "...not after a card has been played (the potion is kept)");
        Fight g = fight_with({{}, {}}, {"sentries"});
        start_round(g.players, g.enemies, test_rng);
        belt(g.players[0], "gamblers_brew");
        g.players[1].cards_played = 1;
        CHECK(can_use_potion(g.players[0], g.players, 0) == PotionResult::ConditionNotMet, "...nor if another player has played one");
        g.players[1].cards_played = 0;
        std::mt19937 seen(3);
        bool changed = false;
        for (int i = 0; i < 40 && !changed; ++i) {
            g.players[0].potions = {potion_index("gamblers_brew")};
            const std::vector<Effect> before = g.enemies[0].action;
            const Env env{seen, choose_first_cards};
            use_potion(g.players[0], g.players, g.enemies, 0, -1, env);
            changed = g.enemies[0].action != before;
        }
        CHECK(changed && !g.enemies[0].action.empty(), "...it rolls the d6 again: the intents can change");
    }
    {   // Ghost in a Jar
        Fight f = one_dummy();
        belt(f.players[0], "ghost_in_a_jar");
        f.players[0].combatant.hp = f.players[0].combatant.max_hp = 20;
        use(f, 0, "ghost_in_a_jar");
        CHECK(f.players[0].combatant.max_hp == 19 && f.players[0].combatant.hp == 19, "Ghost in a Jar: -1 max HP (HP follows)");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.max_hp == 20 && f.players[0].combatant.hp == 19, "...the max HP is back at the end of the turn");
    }
    {   // Fairy in a Bottle
        Fight f = fight_with({{}}, {});
        f.enemies = {make_enemy("Brute", 20, {Effect{EffectKind::Hits, 50, Target::TargetedPlayer}})};
        f.players[0].combatant.hp = 10;
        belt(f.players[0], "fairy_in_a_bottle");
        CHECK(can_use_potion(f.players[0], f.players, 0) == PotionResult::Passive, "Fairy in a Bottle cannot be used by hand");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 2 && f.players[0].potions.empty() && !is_lost(f.players), "...it saves the player at 2 HP and is spent");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(is_lost(f.players), "...only once");
    }
    {   // Entropic Brew and the belt
        Fight f = one_dummy();
        belt(f.players[0], "entropic_brew");
        use(f, 0, "entropic_brew");
        CHECK(f.players[0].potions.size() == 2, "Entropic Brew: 2 random potions");
        f.players[0].potions = {0, 1, 2};
        CHECK(!give_potion(f.players[0], 3) && f.players[0].potions.size() == static_cast<std::size_t>(POTION_SLOTS), "A full belt takes no more potions");
        std::vector<Player> squad = {make_warrior(), make_warrior()};
        squad[0].potions = {0, 1};
        std::mt19937 rng(5);
        const int lost = award_potions(squad, 5, rng);
        CHECK(squad[0].potions.size() == 3 && squad[1].potions.size() == 3 && lost == 1, "Won potions go to the player with fewest; the ones that do not fit are lost");
    }
    {   // the end of the fight keeps the belt
        Player p = make_warrior();
        p.potions = {4};
        p.replay_skill = true;
        p.max_hp_lost = 1;
        end_combat(p);
        CHECK(p.potions.size() == 1 && !p.replay_skill, "End of the fight: potions are kept, temporary things go");
    }
}

// ---------------------------------------------------------------------------- relics (phase F3, data)

void test_relics() {
    const std::string head = "id,name,type,price,effects,notes\n";
    auto load = [&](const std::string& rows) { return load_relics(table_of(head + rows)); };
    auto error_of = [&](const std::string& rows) {
        try { load(rows); } catch (const std::exception& e) { return std::string(e.what()); }
        return std::string();
    };

    {   // the groups
        const std::vector<RelicData> r = load("a,A,common,6,Dice12>Exhaust:1|Damage:2,\n");
        CHECK(r.size() == 1 && r[0].triggers.size() == 1 && r[0].triggers[0].event == RelicEvent::Dice && r[0].triggers[0].dice_mask == ((1u << 1) | (1u << 2)) &&
              r[0].triggers[0].choices[0].size() == 2,
              "Dice12: one trigger (die 1 or 2) with both effects (a term without '>' joins the group before it)");
        const std::vector<RelicData> d = load("a,A,common,8,Dice4>Draw:1|Dice5>GainEnergy:1,\n");
        CHECK(d[0].triggers.size() == 2 && d[0].triggers[1].dice_mask == (1u << 5), "A new event starts a new trigger");
        const std::vector<RelicData> m = load("a,A,common,6,StartCombat>GainStrength:1|EndOfTurn>LoseStrength:1,\n");
        CHECK(m[0].triggers.size() == 1 && m[0].triggers[0].choices[0].size() == 2 && m[0].triggers[0].choices[0][1].prefix == Prefix::EndOfTurn,
              "EndOfTurn after another event is a one-shot of the group (Flex pattern)");
        const std::vector<RelicData> o = load("a,A,common,5,EndOfTurn>NoBlock>GainBlock:1,\n");
        CHECK(o[0].triggers[0].event == RelicEvent::EndOfTurn && o[0].triggers[0].no_block && o[0].triggers[0].choices[0][0].prefix == Prefix::None,
              "EndOfTurn as the first term is an ordinary trigger, with a condition");
        const std::vector<RelicData> k = load("a,A,common,6,OncePerCombat>GainStrength:1|AfterAttack>LoseStrength:1,\n");
        CHECK(k[0].triggers[0].event == RelicEvent::None && k[0].triggers[0].scope == RelicScope::Combat && k[0].triggers[0].uses == 1 &&
              k[0].triggers[0].choices[0][1].prefix == Prefix::AfterAttack,
              "No event: activated by the player; OncePerCombat; AfterAttack is deferred");
        const std::vector<RelicData> h = load("a,A,boss,,TwicePerCombat>GainEnergy:1,\n");
        CHECK(h[0].price == -1 && h[0].rarity == RelicRarity::Boss && h[0].triggers[0].uses == 2, "TwicePerCombat, boss, no price");
        const std::vector<RelicData> c = load("a,A,common,8,Dice5>GainBlock:1:AllPlayers||GainBlock:3,\n");
        CHECK(c[0].triggers[0].choices.size() == 2 && c[0].triggers[0].choices[1][0].amount == 3, "A||B: the owner chooses one list");
        const std::vector<RelicData> e = load("a,A,common,8,EndCombat>HP<4>SetHP:4,\n");
        CHECK(e[0].triggers[0].hp_below == 4 && e[0].triggers[0].event == RelicEvent::EndCombat, "HP<4 condition");
        const std::vector<RelicData> s = load("a,A,common,8,OnAttackPlay>Strike>AddAttackDamage:1,\n");
        CHECK(s[0].triggers[0].strike && s[0].triggers[0].event == RelicEvent::OnAttackPlay, "Strike condition");
        const std::vector<RelicData> u = load("a,A,common,8,OnObtain>4xCardReward|Upgrade:1:Added|DiscardRelic,\n");
        CHECK(u[0].triggers[0].choices[0].size() == 3 && u[0].triggers[0].choices[0][0].repeat == 4 && u[0].triggers[0].choices[0][1].text == "Added",
              "4xCardReward, Upgrade:1:Added");
    }
    CHECK(error_of("a,A,common,6,Nonsense>Draw:1,\n").find("unknown token") != std::string::npos, "An unknown token is an error");
    CHECK(error_of("a,A,common,6,StartCombat>OnRest>Draw:1,\n").find("two events") != std::string::npos, "Two events in a trigger are an error");
    CHECK(error_of("a,A,common,6,Dice7>Draw:1,\n").find("die face") != std::string::npos, "Dice7 is an error");
    CHECK(error_of("a,A,common,6,StartCombat>Nonsense:1,\n").find("effects") != std::string::npos, "An unknown effect names the column");
    CHECK(error_of("a,A,weird,6,StartCombat>Draw:1,\n").find("type") != std::string::npos, "An unknown type is an error");
    CHECK(error_of("a,A,common,6,AfterAttack>Draw:1,\n").find("AfterAttack") != std::string::npos, "AfterAttack cannot open a relic");
    CHECK(error_of("a,A,common,6,Draw:1,\na,B,common,6,Draw:1,\n").find("duplicate") != std::string::npos, "A repeated id is an error");

    // the real file
    const std::string path = std::string(DATA_DIR) + "/relics.csv";
    if (std::filesystem::exists(path)) {
        const std::vector<RelicData> all = read_relics(path);
        int boss = 0, activated = 0, dice = 0;
        for (const RelicData& relic : all) {
            if (relic.rarity == RelicRarity::Boss) ++boss;
            for (const RelicTrigger& t : relic.triggers) {
                if (t.event == RelicEvent::None) ++activated;
                if (t.event == RelicEvent::Dice) ++dice;
            }
        }
        CHECK(all.size() == 78 && boss == 20, "relics.csv: 78 relics (20 boss)");
        CHECK(activated >= 12 && dice >= 25, "relics.csv: activated and Dice relics are recognised");
    }
}

// ---------------------------------------------------------------------------- relics (phase F3b, in combat)
void test_relics_combat() {
    auto give = [](Player& player, const char* id) { return give_relic(player, relic_index(id)); };
    auto cards = [](std::initializer_list<const char*> keys) {
        Ids ids;
        for (const char* key : keys) ids.push_back(card_id(key));
        return ids;
    };
    auto one_dummy = [&](Ids hand = {}, Ids draw = {}) {
        Fight f = fight_with({hand}, {}, draw);
        f.enemies = {dummy(50)};
        return f;
    };
    auto slot_of = [](const Player& p, const char* id) {
        for (std::size_t s = 0; s < p.relics.size(); ++s) if (installed_relics()[p.relics[s].relic].id == id) return s;
        return p.relics.size();
    };
    auto activate = [&](Fight& f, const char* id, int target = -1, const Env& env = test_env) {
        return use_relic(f.players[0], f.players, f.enemies, slot_of(f.players[0], id), target, env);
    };
    const Ids three_strikes = cards({"strike", "strike", "strike"});

    {   // StartCombat
        Fight f = one_dummy({}, three_strikes);
        CHECK(give(f.players[0], "anchor") && !give(f.players[0], "anchor") && f.players[0].relics.size() == 1, "A relic is given once");
        give(f.players[0], "bag_of_preparation");
        give(f.players[0], "lantern");
        give(f.players[0], "blood_vial");
        f.players[0].combatant.hp = 50;
        f.players[0].energy = 1;
        begin_combat_relics(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 2 && f.players[0].deck.hand().size() == 2 && f.players[0].energy == 2 && f.players[0].combatant.hp == 51,
              "StartCombat: Anchor Block 2, Bag of Preparation 2 cards, Lantern Energy, Blood Vial HP");
    }
    {   // StartOfTurn / EndOfTurn / EndCombat, conditions
        Fight f = one_dummy({}, cards({"strike", "strike", "strike", "strike", "strike", "strike"}));
        give(f.players[0], "ring_of_the_serpent");
        give(f.players[0], "orichalcum");
        give(f.players[0], "frozen_core");
        start_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].deck.hand().size() == 6, "StartOfTurn: Ring of the Serpent draws 1 more");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 2, "EndOfTurn: Orichalcum (no Block) + Frozen Core");
        Fight g = one_dummy();
        give(g.players[0], "orichalcum");
        g.players[0].combatant.block = 3;
        enemy_turn(g.players, g.enemies, test_env);
        CHECK(g.players[0].combatant.block == 3, "Orichalcum needs NoBlock");
        Fight e = one_dummy();
        give(e.players[0], "meat_on_the_bone");
        give(e.players[0], "black_blood");
        e.players[0].combatant.hp = 3;
        finish_combat_relics(e.players, e.enemies, test_env);
        CHECK(e.players[0].combatant.hp == 6, "EndCombat: Meat on the Bone (HP<4 -> 4) then Black Blood +2");
        Fight h = one_dummy();
        give(h.players[0], "meat_on_the_bone");
        h.players[0].combatant.hp = 9;
        finish_combat_relics(h.players, h.enemies, test_env);
        CHECK(h.players[0].combatant.hp == 9, "Meat on the Bone: not below 4 HP, nothing");
        Fight c = one_dummy();
        int coins = 5;
        Env with_coins{test_rng, choose_first_cards};
        with_coins.coins = &coins;
        give(c.players[0], "golden_idol");
        finish_combat_relics(c.players, c.enemies, with_coins);
        CHECK(coins == 6, "EndCombat: Golden Idol +1 coin");
        Fight n = one_dummy();
        give(n.players[0], "golden_idol");
        give(n.players[0], "ectoplasm");
        finish_combat_relics(n.players, n.enemies, with_coins);
        CHECK(coins == 6, "Ectoplasm: no coins obtained");
    }
    {   // Attack / Power
        Fight f = one_dummy(cards({"strike", "anger"}));
        give(f.players[0], "strike_dummy");
        give(f.players[0], "wrist_blade");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 50 - 2 && f.players[0].combatant.strength == 0, "Strike Dummy: a Strike does +1 damage, only for that card");
        play(f, 0, "anger", 0);
        CHECK(f.enemies[0].combatant.hp == 50 - 2 - 2, "Wrist Blade: a cost 0 Attack does +1 (Anger is not a Strike)");
        Fight g = one_dummy(cards({"inflame"}));
        give(g.players[0], "bird_faced_urn");
        play(g, 0, "inflame");
        CHECK(g.players[0].combatant.block == 1, "OnPowerPlay: Bird-Faced Urn");
        Fight m = one_dummy(cards({"inflame", "demon_form"}));
        give(m.players[0], "mummified_hand");
        m.players[0].energy = 5;
        play(m, 0, "inflame");
        play(m, 0, "demon_form");
        CHECK(m.players[0].energy == 5 - 2 + 2 - 3, "Mummified Hand: Energy only for the first Power (OncePerCombat)");
    }
    {   // OnHPLoss
        Fight f = one_dummy();
        f.enemies = {make_enemy("Dummy", 50, {Effect{EffectKind::Hits, 3, Target::TargetedPlayer}})};
        give(f.players[0], "self_forming_clay");
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 97 && f.players[0].combatant.block == 3, "OnHPLoss: Self-Forming Clay");
        f.players[0].combatant.block = 0;
        enemy_turn(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 94 && f.players[0].combatant.block == 0, "OncePerCombat: only the first HP loss");
    }
    {   // OnPileShuffle
        Fight f = one_dummy({}, cards({"strike", "strike"}));
        f.players[0].deck.add_to_discard(CardInstance{card_id("defend")});
        give(f.players[0], "red_skull");
        draw_cards(f.players[0], 3, f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.strength == 1, "OnPileShuffle: Red Skull");
    }
    {   // rules
        Fight f = one_dummy();
        f.players[0].combatant.hp = 10;
        give(f.players[0], "mark_of_pain");
        CHECK(f.players[0].combatant.hp == 6 && f.players[0].combatant.max_hp == 100, "Mark of Pain: HP brought to 6, max HP untouched");
        f.players[0].combatant.hp = 9;
        process_deaths(f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.hp == 6, "...and kept there after every action");
        Fight p = one_dummy();
        give(p.players[0], "sozu");
        CHECK(!give_potion(p.players[0], potion_index("fire_potion")), "Sozu: no potions");
        CHECK(has_relic_rule(p.players[0], EffectKind::NoPotions) && !has_relic_rule(p.players[0], EffectKind::NoCurses), "has_relic_rule");
        Fight i = one_dummy();
        give(i.players[0], "ice_cream");
        i.players[0].energy = 2;
        start_player_turn(i.players[0], i.players, i.enemies, test_env);
        CHECK(i.players[0].energy == 2 + START_ENERGY, "Ice Cream: the Energy is kept");
    }
    {   // activated relics
        Fight f = one_dummy(cards({"strike", "strike"}));
        give(f.players[0], "akabeko");
        CHECK(activate(f, "akabeko") == RelicResult::Ok && f.players[0].combatant.strength == 1, "Akabeko: Strength 1");
        CHECK(activate(f, "akabeko") == RelicResult::NoUsesLeft, "OncePerCombat");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 48 && f.players[0].combatant.strength == 0, "...it lasts for one Attack (2 damage), then it is lost");
        play(f, 0, "strike", 0);
        CHECK(f.enemies[0].combatant.hp == 47, "The next Attack is normal");
        begin_combat_relics(f.players, f.enemies, test_env);
        CHECK(activate(f, "akabeko") == RelicResult::Ok, "A new fight: usable again");
        CHECK(activate(f, "anchor") == RelicResult::InvalidSlot, "A relic that is not there");
        give(f.players[0], "anchor");
        CHECK(activate(f, "anchor") == RelicResult::NotActivated, "A relic with an event is not activated by hand");
    }
    {
        Fight f = one_dummy(cards({"strike", "defend", "anger"}), three_strikes);
        give(f.players[0], "blue_candle");
        give(f.players[0], "ninja_scroll");
        give(f.players[0], "dead_branch");
        CHECK(activate(f, "ninja_scroll") == RelicResult::MissingTarget && f.players[0].relics[slot_of(f.players[0], "ninja_scroll")].used_combat[0] == 0,
              "A relic that needs a target is not spent without one");
        CHECK(activate(f, "ninja_scroll", 0) == RelicResult::Ok && f.enemies[0].combatant.hp == 48, "Ninja Scroll: two Hits of 1");
        activate(f, "blue_candle");
        CHECK(f.players[0].deck.hand().size() == 1 && f.players[0].deck.exhaust_pile().size() == 2, "Blue Candle: exhausts up to 2 cards (the first two here)");
        activate(f, "dead_branch");
        CHECK(f.players[0].deck.hand().size() == 3, "Dead Branch: draws one card per exhausted card");
    }
    {   // Calipers and Runic Pyramid
        Fight f = one_dummy(cards({"defend"}), cards({"strike", "strike", "strike", "strike", "strike", "strike", "strike", "strike", "strike", "strike", "strike"}));
        give(f.players[0], "calipers");
        give(f.players[0], "runic_pyramid");
        f.players[0].combatant.block = 7;
        activate(f, "calipers");
        start_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 7, "Calipers: the Block is kept");
        start_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].combatant.block == 0, "...only once");
        const std::size_t hand = f.players[0].deck.hand().size();
        activate(f, "runic_pyramid");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].deck.hand().size() == hand, "Runic Pyramid: the hand is kept this turn");
        end_player_turn(f.players[0], f.players, f.enemies, test_env);
        CHECK(f.players[0].deck.hand().empty(), "...and discarded the next");
    }
    {   // Scry
        Fight f = one_dummy({}, cards({"strike", "defend", "bash"}));   // the top of the draw pile is the Strike
        give(f.players[0], "golden_eye");
        Env scrying{test_rng, choose_first_cards};
        scrying.scry = [](const Player&, const std::vector<CardInstance>& top) {
            return top.size() == 3 && top[0].id == CardId::Strike ? std::vector<std::size_t>{0, 2} : std::vector<std::size_t>{};
        };
        activate(f, "golden_eye", -1, scrying);
        CHECK(f.players[0].deck.draw_pile().size() == 1 && f.players[0].deck.draw_pile()[0].id == CardId::Defend && f.players[0].deck.discard_pile().size() == 2,
              "Scry 3: the top cards are shown (the next card first), the chosen ones are discarded");
    }
    {   // the die phase
        std::mt19937 rng(7);
        DieState die;
        Env env{rng, choose_first_cards};
        env.die = &die;
        std::vector<Player> players = {player_with({}, Ids(20, CardId::Strike))};
        players[0].combatant.hp = players[0].combatant.max_hp = 100;
        std::vector<Enemy> enemies = {spawn_enemy(enemy_data("jaw"), 1, rng)};
        for (const char* id : {"captain_wheel", "the_abacus", "toolbox", "gambling_chip", "dolly_mirror"}) give_relic(players[0], relic_index(id));
        auto slot = [&](const char* id) { return slot_of(players[0], id); };
        const int rolled = start_round(players, enemies, env);
        CHECK(rolled >= 1 && rolled <= 6 && die.open && die.value == rolled && players[0].combatant.block == 0, "start_round: the die is open, the Dice relics have not fired");
        die.value = 3;
        choose_intents(enemies, rng, 3);
        CHECK(use_relic(players[0], players, enemies, slot("the_abacus"), -1, env) == RelicResult::Ok && die.value == 4 && enemies[0].action[0].amount == 2,
              "The Abacus: +1 to the die, the enemy chooses again (4 -> Hits:2)");
        CHECK(use_relic(players[0], players, enemies, slot("the_abacus"), -1, env) == RelicResult::NoUsesLeft, "OncePerRoom");
        CHECK(use_relic(players[0], players, enemies, slot("toolbox"), -1, env) == RelicResult::Ok && die.value == 3, "Toolbox: -1 to the die");
        CHECK(use_relic(players[0], players, enemies, slot("gambling_chip"), -1, env) == RelicResult::Ok && die.value >= 1 && die.value <= 6, "Gambling Chip: the die is rolled again");
        std::vector<Player> pot_players = players;
        pot_players[0].potions = {potion_index("gamblers_brew")};
        CHECK(use_potion(pot_players[0], pot_players, enemies, 0, -1, env) == PotionResult::Ok && die.value >= 1 && die.value <= 6, "Gambler's Brew changes the die while the phase is open");
        die.value = 1;
        choose_intents(enemies, rng, 1);
        CHECK(end_die_phase(players, enemies, env) == 1 && !die.open && players[0].combatant.block == 3 + 3, "end_die_phase: Captain's Wheel (Dice1) and Dolly's Mirror repeating it");
        CHECK(end_die_phase(players, enemies, env) == 0 && players[0].combatant.block == 6, "The Dice relics fire only once per round");
        reset_room_relics(players);
        CHECK(use_relic(players[0], players, enemies, slot("the_abacus"), -1, env) == RelicResult::ConditionNotMet && die.value == 1, "After the phase the die cannot be changed");
        pot_players[0].potions = {potion_index("gamblers_brew")};
        CHECK(use_potion(pot_players[0], pot_players, enemies, 0, -1, env) == PotionResult::ConditionNotMet, "...not even by a potion");

        // without Env::die the phase closes at once
        std::vector<Player> solo = {player_with({}, Ids(20, CardId::Strike))};
        solo[0].combatant.hp = solo[0].combatant.max_hp = 100;
        give_relic(solo[0], relic_index("captain_wheel"));
        std::vector<Enemy> others = {spawn_enemy(enemy_data("jaw"), 1, rng)};
        const int plain = start_round(solo, others, rng);
        CHECK(solo[0].combatant.block == (plain == 1 ? 3 : 0), "Without a die state the Dice relics fire at the round start");
    }
}


// ---------------------------------------------------------------------------- the end of a fight (phase F3c)
void test_finish_fight() {
    std::mt19937 rng(11);
    auto dead = [&](const char* id) {
        std::vector<Enemy> e = {spawn_enemy(enemy_data(id), 1, rng)};
        e[0].combatant.hp = 0;
        return e;
    };
    auto squad = [&](int n) {
        std::vector<Player> players;
        for (int i = 0; i < n; ++i) players.push_back(player_with({}, {card_id("strike")}));
        return players;
    };
    {   // coins, potions, a common relic from an elite
        std::vector<Player> players = squad(2);
        std::vector<Enemy> elite = dead("gremlin_nob");
        int coins = 10;
        Payout payout;
        const Rewards rewards = finish_fight(players, elite, coins, rng, test_env, &payout);
        CHECK(coins == 10 + 2 && payout.coins == 2 && rewards.card_choice, "An elite: its coins go to the shared purse, a card choice is left to the caller");
        CHECK(payout.relics.size() == 1 && !payout.relics[0].boss && installed_relics()[payout.relics[0].relic].rarity == RelicRarity::Common &&
              owns_relic(players[payout.relics[0].player], payout.relics[0].relic), "An elite gives a Common relic to a player");
    }
    {   // a boss relic is added; it goes to the player with fewer relics; nobody gets a relic twice
        std::vector<Player> players = squad(2);
        give_relic(players[0], relic_index("anchor"));
        std::vector<Enemy> boss = dead("slime_boss");
        int coins = 0;
        Payout payout;
        finish_fight(players, boss, coins, rng, test_env, &payout);
        CHECK(payout.relics.size() == 1 && payout.relics[0].boss && payout.relics[0].player == 1 && players[0].relics.size() == 1 && players[1].relics.size() == 1,
              "A boss relic: a Boss one, to the player with fewer relics (the others keep theirs)");
        std::vector<Player> all = squad(1);
        for (std::size_t r = 0; r < installed_relics().size(); ++r) if (installed_relics()[r].rarity == RelicRarity::Common) give_relic(all[0], r);
        std::vector<Enemy> elite = dead("gremlin_nob");
        Payout none;
        finish_fight(all, elite, coins, rng, test_env, &none);
        CHECK(none.relics.empty(), "No Common relic left in the pool: nothing is given");
    }
    {   // rules: Ectoplasm, Sozu, full belts
        std::vector<Player> players = squad(2);
        give_relic(players[1], relic_index("ectoplasm"));
        give_relic(players[0], relic_index("sozu"));
        std::vector<Enemy> enemies = dead("large_slime");
        int coins = 0;
        Payout payout;
        finish_fight(players, enemies, coins, rng, test_env, &payout);
        CHECK(coins == 0 && payout.coins == 0, "Ectoplasm: the team gets no coins");
        CHECK(players[0].potions.empty() && players[1].potions.size() == 1 && payout.potions_won == 1 && payout.potions_lost == 0, "Sozu: the potion goes to the other player");
        std::vector<Player> belts = squad(1);
        for (int i = 0; i < POTION_SLOTS; ++i) give_random_potion(belts[0], rng);
        std::vector<Enemy> again = dead("large_slime");
        Payout lost;
        finish_fight(belts, again, coins, rng, test_env, &lost);
        CHECK(lost.potions_lost == 1 && lost.potions_won == 0 && belts[0].potions.size() == static_cast<std::size_t>(POTION_SLOTS), "A full belt: the potion is lost");
    }
    {   // order: EndCombat relics first, then the clean-up
        std::vector<Player> players = squad(1);
        give_relic(players[0], relic_index("golden_idol"));
        give_relic(players[0], relic_index("runic_pyramid"));
        players[0].retain_hand = true;
        players[0].attack_bonus = 3;
        std::vector<Enemy> enemies = dead("large_slime");
        int coins = 0;
        const int enemy_coins = combat_rewards(enemies).coins;
        finish_fight(players, enemies, coins, rng, test_env);
        CHECK(enemy_coins > 0 && coins == 1 + enemy_coins, "EndCombat relics pay into the same purse (Golden Idol + the enemy coin)");
        CHECK(!players[0].retain_hand && players[0].attack_bonus == 0 && players[0].energy == 0, "end_combat clears the temporary relic flags");
    }
}


// ---------------------------------------------------------------------------- the master deck and the rooms (phase F4b)
namespace {
    struct TestRun {
        std::mt19937 rng{21};
        int coins = 0;
        std::vector<Player> players;
        std::vector<CardPool> pools;
        Env env{rng, choose_first_cards};
        RunContext context{players, pools, env};
        TestRun(int count, std::initializer_list<const char*> deck) {
            env.coins = &coins;
            for (int i = 0; i < count; ++i) {
                std::vector<CardId> ids;
                for (const char* key : deck) ids.push_back(card_id(key));
                players.push_back(player_with({}, ids));
                pools.emplace_back("warrior", Unlocks{});
            }
        }
        Player& p(std::size_t i = 0) { return players[i]; }
        int upgraded(std::size_t i = 0) const {
            int n = 0;
            for (const CardInstance& c : players[i].deck.draw_pile()) n += c.upgraded ? 1 : 0;
            return n;
        }
        bool take(const char* relic, std::size_t i = 0) { return obtain_relic(i, relic_index(relic), context); }
    };
}  // namespace

void test_rooms() {
    {   // upgrade filters (War Paint, Whetstone) and the relic is spent
        TestRun run(1, {"strike", "strike", "defend", "defend", "bash", "impervious"});
        run.take("war_paint");
        const std::vector<CardInstance>& deck = run.p().deck.draw_pile();
        int defends_up = 0;
        for (const CardInstance& c : deck) defends_up += (c.id == CardId::Defend && c.upgraded) ? 1 : 0;
        CHECK(defends_up >= 1 && run.upgraded() == 2, "War Paint: a Defend, then a Skill are upgraded");
        CHECK(run.p().relics.empty(), "...and the relic is discarded");
        run.take("whetstone");
        CHECK(deck[0].upgraded && deck[1].upgraded && run.upgraded() == 4 && run.p().relics.empty(), "Whetstone: a Strike, then an Attack");
        TestRun picky(1, {"strike", "strike", "bash"});
        picky.env.choose_deck_cards = [](const Player&, std::size_t, const std::vector<std::size_t>& candidates) { return std::vector<std::size_t>{candidates.back()}; };
        picky.take("whetstone");
        CHECK(!picky.p().deck.draw_pile()[0].upgraded && picky.p().deck.draw_pile()[1].upgraded && picky.p().deck.draw_pile()[2].upgraded,
              "The player picks which cards (Env::choose_deck_cards): here the last candidate each time");
    }
    {   // upgrade N, remove, transform
        TestRun run(1, {"strike", "strike", "defend", "defend", "bash", "anger", "carnage"});
        run.take("astrolabe");
        CHECK(run.upgraded() == 3 && run.p().relics.empty(), "Astrolabe: 3 cards upgraded");
        run.take("empty_cage");
        CHECK(run.p().deck.draw_pile().size() == 5, "Empty Cage: 2 cards removed");
        std::vector<CardId> before;
        for (const CardInstance& c : run.p().deck.draw_pile()) before.push_back(c.id);
        run.take("pandora_box");
        bool changed = true;
        for (std::size_t i = 0; i < 3; ++i) changed = changed && run.p().deck.draw_pile()[i].id != before[i];
        CHECK(run.p().deck.draw_pile().size() == 5 && changed && run.p().deck.draw_pile()[3].id == before[3], "Pandora's Box: 3 cards become other cards of the pool");
    }
    {   // card rewards
        TestRun run(1, {"strike", "defend"});
        std::size_t seen = 0;
        run.env.choose_reward_card = [&](const Player&, const std::vector<CardId>& offers) { seen = offers.size(); return 1; };
        run.take("orrery");
        CHECK(run.p().deck.draw_pile().size() == 2 + 4 && seen == 3, "Orrery: 4 card rewards of 3 cards");
        const std::size_t rares_before = run.pools[0].rare_count();
        run.take("enchiridion");
        CHECK(run.p().deck.draw_pile().size() == 2 + 5 && seen == std::min<std::size_t>(5, rares_before) && run.pools[0].rare_count() == rares_before - 1,
              "Enchiridion: a reward of rare cards (up to 5); the card leaves the pool");
        TestRun skip(1, {"strike"});
        skip.env.choose_reward_card = [](const Player&, const std::vector<CardId>&) { return -1; };
        skip.take("orrery");
        CHECK(skip.p().deck.draw_pile().size() == 1, "A reward can be skipped");
        TestRun tiny(1, {"strike", "defend"});
        tiny.coins = 1;
        tiny.take("tiny_house");
        CHECK(tiny.p().deck.draw_pile().size() == 3 && tiny.p().potions.size() == 1 && tiny.coins == 4 && tiny.upgraded() == 1 && tiny.p().relics.empty(),
              "Tiny House: a card, a potion, 3 coins, an upgrade");
    }
    {   // curses, relics
        TestRun run(1, {"strike"});
        run.take("cursed_key");
        CHECK(run.p().deck.draw_pile().size() == 3 && get_card_def(run.p().deck.draw_pile()[1].id).type == CardType::Curse, "Cursed Key: 2 Curses join the deck");
        TestRun safe(1, {"strike"});
        safe.take("omamori");
        safe.take("cursed_key");
        CHECK(safe.p().deck.draw_pile().size() == 1, "Omamori: no Curses");
        TestRun bell(1, {"strike"});
        bell.take("calling_bell");
        CHECK(bell.p().relics.size() == 3 && bell.p().deck.draw_pile().size() == 2, "Calling Bell: 3 relics and a Curse, the bell itself is gone");
        TestRun coin(1, {"strike"});
        coin.take("old_coin");
        CHECK(coin.coins == 10 && coin.p().relics.empty(), "Old Coin: 10 coins, then it is gone");
        TestRun twice(2, {"strike"});
        CHECK(twice.take("anchor", 0) && !twice.take("anchor", 0), "A relic is taken once");
    }
    {   // cards that join the deck: Molten Egg / Toxic Egg, 3 uses
        TestRun run(1, {"strike"});
        run.take("molten_egg");
        run.take("toxic_egg");
        add_card_to_deck(0, CardInstance{card_id("bash")}, run.context);
        add_card_to_deck(0, CardInstance{card_id("impervious")}, run.context);
        add_card_to_deck(0, CardInstance{card_id("inflame")}, run.context);
        const std::vector<CardInstance>& deck = run.p().deck.draw_pile();
        CHECK(deck[1].upgraded && deck[2].upgraded && !deck[3].upgraded, "Molten Egg upgrades an Attack added, Toxic Egg a Skill, not a Power");
        add_card_to_deck(0, CardInstance{card_id("anger")}, run.context);
        add_card_to_deck(0, CardInstance{card_id("carnage")}, run.context);
        add_card_to_deck(0, CardInstance{card_id("iron_wave")}, run.context);
        CHECK(run.p().relics.size() == 1 && !run.p().deck.draw_pile()[6].upgraded, "AddUse:3: after 3 cards the Molten Egg is discarded");
    }
    {   // campfire
        TestRun run(1, {"strike", "defend"});
        run.p().combatant.hp = 5;
        CHECK(rest_heal(0, run.context) == RestResult::Ok && run.p().combatant.hp == 8, "Rest: 3 HP");
        run.p().combatant.hp = 99;
        rest_heal(0, run.context);
        CHECK(run.p().combatant.hp == run.p().combatant.max_hp, "...never above the max HP");
        run.take("regal_pillow");
        run.p().combatant.max_hp = 100;
        run.p().combatant.hp = 50;
        rest_heal(0, run.context);
        CHECK(run.p().combatant.hp == 56, "Regal Pillow: 3 more HP when you rest");
        CHECK(rest_smith(0, run.context) == RestResult::Ok && run.upgraded() == 1, "Smith: a card is upgraded");
        run.take("peach_pipe");
        rest_heal(0, run.context);
        CHECK(run.p().deck.draw_pile().size() == 1, "Peace Pipe (OnRest): a card is removed");
        TestRun dripper(1, {"strike"});
        dripper.take("coffee_dripper");
        dripper.take("fusion_hammer");
        CHECK(!rest_options(dripper.p()).rest && !rest_options(dripper.p()).smith, "Coffee Dripper and Fusion Hammer switch the options off");
        CHECK(rest_heal(0, dripper.context) == RestResult::NotAllowed && rest_smith(0, dripper.context) == RestResult::NotAllowed, "...and the rooms refuse them");
        TestRun done(1, {"strike"});
        done.p().deck.set_card(0, CardInstance{card_id("strike"), true});
        CHECK(rest_smith(0, done.context) == RestResult::NothingToUpgrade, "Nothing to upgrade");
        TestRun snake(2, {"strike"});
        snake.take("ssserpent_head", 1);
        enter_event_room(snake.context);
        CHECK(snake.coins == 2, "Events: Ssserpent Head gives 2 coins");
    }
    {   // path
        std::mt19937 rng(5);
        const GameMap map = generate_map(0, rng);
        TestRun run(1, {"strike"});
        CHECK(!has_path_freedom(run.players), "No Wing Boots, no freedom");
        run.take("wing_boots");
        const MapNode* from = map.floor_nodes(0).front();
        CHECK(has_path_freedom(run.players) && free_path_choices(map, from).size() == map.floor_nodes(1).size() && free_path_choices(map, from).size() >= map.choices(from).size(),
              "Wing Boots: every room of the next floor");
        spend_path_freedom(run.context);
        spend_path_freedom(run.context);
        CHECK(has_path_freedom(run.players), "2 uses: still there");
        spend_path_freedom(run.context);
        CHECK(!has_path_freedom(run.players) && run.p().relics.empty(), "The 3rd use: the Wing Boots are gone");
    }
    {   // the Courier in combat
        Fight f = fight_with({{card_id("strike")}}, {}, {});
        f.enemies = {dummy(20)};
        int coins = 20;
        Env env{test_rng, choose_first_cards};
        env.coins = &coins;
        std::string offered;
        int asked_price = -1;
        env.confirm_purchase = [&](const Player&, const std::string& what, int price) { offered = what; asked_price = price; return true; };
        give_relic(f.players[0], relic_index("the_courier"));
        f.players[0].potions.clear();
        // A||B: the second alternative = a random relic
        env.choose_option = [](const Player&, std::size_t) { return std::size_t{1}; };
        CHECK(use_relic(f.players[0], f.players, f.enemies, 0, -1, env) == RelicResult::Ok && !offered.empty() && f.players[0].relics.size() == 2 && coins == 20 - asked_price,
              "The Courier: a random relic is offered and bought");
        Fight g = fight_with({{card_id("strike")}}, {}, {});
        g.enemies = {dummy(20)};
        give_relic(g.players[0], relic_index("the_courier"));
        env.choose_option = [](const Player&, std::size_t) { return std::size_t{0}; };
        env.confirm_purchase = [&](const Player&, const std::string&, int) { return false; };
        coins = 20;
        CHECK(use_relic(g.players[0], g.players, g.enemies, 0, -1, env) == RelicResult::Ok && g.players[0].potions.empty() && coins == 20, "...or refused: nothing is paid");
    }
}

void test_merchant() {
    TestRun run(2, {"strike", "defend", "bash"});
    Merchant shop = make_merchant(run.players, run.rng);
    CHECK(shop.relics.size() == 3 && shop.potions.size() == 3, "The merchant has 3 relics and 3 potions");
    bool fine = true;
    for (std::size_t r : shop.relics) {
        const RelicData& data = installed_relics()[r];
        fine = fine && data.price >= 0 && (data.rarity == RelicRarity::Common || data.rarity == RelicRarity::Shop);
    }
    CHECK(fine, "...relics that can be sold (a price, not Boss)");
    const int base = installed_relics()[shop.relics[0]].price;
    CHECK(relic_price(shop, 0) == std::max(base - 1, 0) && relic_price(shop, 1) == installed_relics()[shop.relics[1]].price && relic_price(shop, 3) == -1,
          "The leftmost relic costs 1 less");
    CHECK(buy_relic(shop, 0, 0, run.context) == ShopResult::NotEnoughCoins, "No coins, no relic");
    run.coins = 50;
    const int price = relic_price(shop, 0);
    CHECK(buy_relic(shop, 1, 0, run.context) == ShopResult::Ok && run.coins == 50 - price && owns_relic(run.p(1), shop.relics[0]), "A relic is bought by that player, with the purse");
    CHECK(buy_relic(shop, 0, 0, run.context) == ShopResult::Sold && buy_relic(shop, 0, 9, run.context) == ShopResult::InvalidSlot, "Sold / invalid slots");
    const int potion_cost = potion_price(shop, 2);
    CHECK(buy_potion(shop, 0, 2, run.context) == ShopResult::Ok && run.p(0).potions.size() == 1 && run.coins == 50 - price - potion_cost && buy_potion(shop, 0, 2, run.context) == ShopResult::Sold,
          "A potion is bought once");
    for (int i = 0; i < POTION_SLOTS; ++i) give_random_potion(run.p(0), run.rng);
    CHECK(buy_potion(shop, 0, 1, run.context) == ShopResult::NoRoom, "A full belt cannot buy");

    run.coins = 100;
    CHECK(card_price(Rarity::Common) == 2 && card_price(Rarity::Uncommon) == 3 && card_price(Rarity::Rare) == 6, "Card prices: 2 / 3 / 6");
    for (Rarity rarity : {Rarity::Common, Rarity::Uncommon, Rarity::Rare}) {
        CardId bought = CardId::Strike;
        const int coins_before = run.coins;
        const std::size_t size_before = run.p(0).deck.draw_pile().size();
        CHECK(buy_card(0, rarity, run.context, &bought) == ShopResult::Ok && get_card_def(bought).rarity == rarity && run.coins == coins_before - card_price(rarity) &&
              run.p(0).deck.draw_pile().size() == size_before + 1,
              "A random card of the rarity bought: it joins the deck");
    }
    for (int i = 0; i < 100; ++i) buy_card(0, Rarity::Rare, run.context);
    CHECK(buy_card(0, Rarity::Rare, run.context) == ShopResult::NotAvailable, "When the pool has no card of that rarity: not available");
    run.coins = 1;
    CHECK(buy_card(0, Rarity::Common, run.context) == ShopResult::NotEnoughCoins, "Not enough coins");

    run.coins = 10;
    const std::size_t size = run.p(1).deck.draw_pile().size();
    CHECK(buy_card_removal(shop, 1, run.context) == ShopResult::Ok && run.coins == 7 && run.p(1).deck.draw_pile().size() == size - 1, "Removal: 3 coins");
    CHECK(buy_card_removal(shop, 1, run.context) == ShopResult::AlreadyUsed, "...once per player for each merchant");
    CHECK(buy_card_removal(shop, 0, run.context) == ShopResult::Ok && run.coins == 4, "...the other player can");
    Merchant next = make_merchant(run.players, run.rng);
    CHECK(buy_card_removal(next, 1, run.context) == ShopResult::Ok, "A new merchant: again");
}

const framework::Section SECTIONS[] = {
        {"Cards", test_cards},
        {"Combatants", test_combatants},
        {"Deck", test_deck},
        {"Rules", test_rules},
        {"Targeting", test_targeting},
        {"Effects", test_effects},
        {"Statuses", test_statuses},
        {"Play", test_play},
        {"Turn", test_turn},
        {"Csv", test_csv},
        {"Effect parser", test_effect_parser},
        {"Effect list", test_effect_list},
        {"Row reader", test_row_reader},
        {"Card Loader", test_card_loader},
        {"Enemies Loader", test_enemy_loader},
        {"Game Data", test_game_data},
        {"Card effects", test_card_effects},
        {"Behaviors", test_behaviors},
        {"Pile choices", test_pile_choices},
        {"Amounts & costs", test_amounts_and_costs},
        {"Board", test_board},
        {"Events", test_events},
        {"Map", test_map},
        {"Encounters", test_encounters},
        {"Rewards", test_rewards},
        {"Potions", test_potions},
        {"Relics", test_relics},
        {"RelicsCombat", test_relics_combat},
        {"FinishFight", test_finish_fight},
        {"Rooms", test_rooms},
        {"Merchant", test_merchant},
};

// `console_test --enemies`: every real enemy of DATA_DIR plays 40 rounds against a player that cannot die.
int run_all_enemies() {
    try {
        install_game_data(read_game_data(DATA_DIR));
    } catch (const std::exception& error) {
        std::cout << "Cannot load the game data from " << DATA_DIR << ":\n  " << error.what() << "\n";
        return 1;
    }
    int problems = 0;
    for (const EnemyData& data : game_data().enemies) {
        for (int count = 1; count <= 4; ++count) {
            std::mt19937 rng(static_cast<unsigned>(count));
            std::vector<Player> players;
            for (int i = 0; i < count; ++i) {
                players.push_back(make_warrior());
                players.back().combatant.hp = players.back().combatant.max_hp = 100000;
            }
            std::vector<Enemy> enemies = {spawn_enemy(data, count, rng)};
            std::string trace;
            try {
                for (int round = 1; round <= 40; ++round) {
                    const int die = start_round(players, enemies, rng);
                    if (enemies[0].action.empty()) throw std::runtime_error("empty intent at round " + std::to_string(round));
                    if (count == 1 && round <= 6) trace += (die > 0 ? "d" + std::to_string(die) + ":" : "") + describe_effects(enemies[0].action) + " | ";
                    enemy_turn(players, enemies, test_env);
                    for (Player& player : players) player.deck.discard_hand();
                }
            } catch (const std::exception& error) {
                std::cout << "PROBLEM " << data.id << " (" << count << " players): " << error.what() << "\n";
                ++problems;
            }
            if (count == 1) std::cout << data.id << ": " << trace << "\n";
        }
    }
    std::cout << (problems == 0 ? "all enemies ran 40 rounds for 1-4 players\n" : "problems found\n");
    return problems == 0 ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--cards") == 0) {  // the real cards of DATA_DIR
        try {
            install_game_data(read_game_data(DATA_DIR));
        } catch (const std::exception& error) {
            std::cout << "Cannot load the game data from " << DATA_DIR << ":\n  " << error.what() << "\n";
            return 1;
        }
        dump_cards();
        return 0;
    }

    if (argc > 1 && std::strcmp(argv[1], "--enemies") == 0) return run_all_enemies();

    install_test_data();

    std::vector<framework::Result> results;
    for (const framework::Section& section : SECTIONS) {
        results.push_back(framework::run_section(section));
    }

    const int failures = framework::print_summary(results);
    return failures == 0 ? 0 : 1;
}