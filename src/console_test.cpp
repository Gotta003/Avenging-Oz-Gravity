// console_test.cpp: text-mode tests for the game_core library.
//
//   console_test            run every section
//   console_test --cards    print the card table (no checks)
//
// The exit code is 0 when every check passes and 1 otherwise.

#include "game/model/card.hpp"
#include "game/model/combatant.hpp"
#include "game/model/deck.hpp"
#include "game/rules/rules.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/effects.hpp"
#include "game/rules/play.hpp"
#include "game/rules/turn.hpp"
#include "game/loader/csv.hpp"
#include "game/loader/data_error.hpp"

#include <cstring>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <functional>
#include <sstream>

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

// ============================================================
// Mini test framework
// ============================================================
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
// Helpers for printing the card table
// ============================================================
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
        case Target::AllPlayers:  return "AllPlayers";
    }
    return "?";
}

void print_variant(const char* label, const CardVariant& v) {
    std::cout << "  " << label << " (cost " << v.cost << "):\n";
    for (const Effect& e : v.effects) {
        std::cout << "    " << name_of(e.kind) << " " << e.amount << " -> "
                  << name_of(e.target) << "\n";
    }
}

void dump_cards() {
    for (CardId id : {CardId::Strike, CardId::Defend, CardId::Bash}) {
        const CardDef& def = get_card_def(id);
        std::cout << def.name << " [" << name_of(def.type) << "]\n";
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
    Combatant capped = make_enemy("Dummy", 12).combatant;
    capped.block = 8;
    gain_block(capped, 5);
    CHECK(capped.block == 10, "Block is capped at 10");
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
    apply_effects(bash, hero, players, single, 0);
    CHECK(single[0].combatant.hp == 10, "Bash: the hits are not doubled by its own Vulnerable");
    CHECK(single[0].combatant.vulnerable == 1, "Bash: then 2 Vulnerable are applied");
    const std::vector<Effect>& strike = get_card_def(CardId::Strike).base.effects;
    apply_effects(strike, hero, players, single, 0);
    CHECK(single[0].combatant.hp == 8 && single[0].combatant.vulnerable == 0,
          "Strike after Bash: 2 damage, one token removed");

    std::vector<Enemy> weak = {make_enemy("Weak", 2)};
    apply_effects(bash, hero, players, weak, 0);
    CHECK(weak[0].combatant.hp == 0 && weak[0].combatant.vulnerable == 0,
          "Bash that kills its target does not apply Vulnerable to the dead enemy");

    std::vector<Enemy> pair = {make_enemy("A", 5), make_enemy("B", 5)};
    pair[1].combatant.vulnerable = 1;
    apply_effects({Effect{EffectKind::Hits, 1, Target::AllEnemies}}, hero, players, pair, -1);
    CHECK(pair[0].combatant.hp == 4 && pair[1].combatant.hp == 3 &&
              pair[0].combatant.vulnerable == 0 && pair[1].combatant.vulnerable == 0,
          "AllEnemies hit: each enemy takes its own damage and token loss");

    apply_effects(strike, hero, players, pair, 7);
    CHECK(pair[0].combatant.hp == 4 && pair[1].combatant.hp == 3,
          "An invalid target index changes nothing");

    // Enemy actions use the same interpreter
    hero.block = 0;   // earlier checks left some Block on the hero
    Enemy slime = make_slime();
    apply_effects(slime.action, slime.combatant, players, enemies, 0);
    CHECK(players[0].combatant.hp == hero_hp - 2 && players[1].combatant.hp == hero_hp,
          "Slime action hits the chosen player for 2");

    apply_effects({Effect{EffectKind::Hits, 1, Target::AllPlayers}}, slime.combatant,
                  players, enemies, -1);
    CHECK(players[0].combatant.hp == hero_hp - 3 && players[1].combatant.hp == hero_hp - 1,
          "An AllPlayers enemy attack hits every player");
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
    CHECK(play_card(me, players, enemies, 0, 1) == PlayResult::Ok, "Play Strike on enemy B");
    CHECK(me.energy == 2 && enemies[1].combatant.hp == 11,
          "Strike: costs 1 Energy, deals 1 damage");
    CHECK(me.deck.hand().size() == 2 && me.deck.discard_pile().size() == 1 &&
              me.deck.discard_pile()[0].id == CardId::Strike,
          "The played Strike moved from the hand to the discard pile");
    CHECK(me.deck.hand()[0].id == CardId::Defend && me.deck.hand()[1].id == CardId::Bash,
          "The rest of the hand keeps its order");

    CHECK(play_card(me, players, enemies, 1, 1) == PlayResult::Ok, "Play Bash on enemy B");
    CHECK(me.energy == 0 && enemies[1].combatant.hp == 9 && enemies[1].combatant.vulnerable == 1,
          "Bash: costs 2, deals 2, applies 1 Vulnerable");

    CHECK(play_card(me, players, enemies, 0, -1) == PlayResult::NotEnoughEnergy,
          "Defend with 0 Energy is refused");
    CHECK(me.energy == 0 && me.combatant.block == 0 && me.deck.hand().size() == 1,
          "A refused play changes nothing");

    me.energy = 3;
    CHECK(play_card(me, players, enemies, 0, -1) == PlayResult::Ok,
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

    CHECK(play_card(hero, duel, foes, 0, -1) == PlayResult::MissingTarget,
          "Strike without a target: MissingTarget");
    CHECK(play_card(hero, duel, foes, 0, 5) == PlayResult::InvalidTarget,
          "Strike on a nonexistent enemy: InvalidTarget");
    foes[0].combatant.hp = 0;
    CHECK(play_card(hero, duel, foes, 0, 0) == PlayResult::InvalidTarget,
          "Strike on a dead enemy: InvalidTarget");
    CHECK(hero.energy == 3 && hero.deck.hand().size() == 2 && hero.deck.discard_pile().empty() &&
              foes[1].combatant.hp == 12,
          "Refused plays cost no Energy and keep the card in the hand");
    CHECK(play_card(hero, duel, foes, 0, 1) == PlayResult::Ok, "Strike on the living enemy works");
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
    enemy_turn(one, slimes);
    CHECK(one[0].combatant.hp == full - 2, "Slime hits for 2");
    CHECK(slimes[0].combatant.block == 0, "Enemy Block is removed at the start of its turn");

    one[0].combatant.block = 3;
    enemy_turn(one, slimes);
    CHECK(one[0].combatant.block == 1 && one[0].combatant.hp == full - 2,
          "Player Block absorbs the attack (3 -> 1)");

    one[0].combatant.block = 0;
    one[0].combatant.vulnerable = 1;
    enemy_turn(one, slimes);
    CHECK(one[0].combatant.hp == full - 6 && one[0].combatant.vulnerable == 0,
          "Vulnerable player takes double (4) and loses a token");

    std::vector<Player> solo = {make_warrior()};
    std::vector<Enemy> pair = {make_slime(), make_slime()};
    pair[0].combatant.hp = 0;
    enemy_turn(solo, pair);
    CHECK(solo[0].combatant.hp == full - 2, "A dead enemy does not act");

    std::vector<Player> duo = {make_warrior(), make_warrior()};
    std::vector<Enemy> twins = {make_slime(), make_slime()};
    duo[0].combatant.hp = 2;
    enemy_turn(duo, twins);
    CHECK(duo[0].combatant.hp == 0 && duo[1].combatant.hp == full,
          "The turn stops as soon as a player dies");
    CHECK(is_lost(duo), "The game is lost after that");

    // --- a whole round: Defend, then the enemy attacks, then the next turn ---
    std::vector<Player> game = {make_warrior()};
    std::vector<Enemy> monster = {make_slime()};
    game[0].deck = Deck({CardInstance{CardId::Defend}, CardInstance{CardId::Strike}});
    game[0].deck.draw(2, rng);   // hand: Strike, Defend
    game[0].energy = 3;
    play_card(game[0], game, monster, 1, -1);                  // Defend: 1 Block
    enemy_turn(game, monster);                                 // 2 hits, 1 absorbed
    CHECK(game[0].combatant.hp == full - 1 && game[0].combatant.block == 0,
          "Block absorbs part of the attack");
}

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
}

// ============================================================
// Registry of sections: add a new line here for each new test_* function.
// ============================================================
const framework::Section SECTIONS[] = {
    {"Cards", test_cards},
    {"Combatants", test_combatants},
    {"Deck", test_deck},
    {"Rules", test_rules},
    {"Targeting", test_targeting},
    {"Effects", test_effects},
    {"Plays", test_play},
    {"Turns", test_turn},
    {"Csv", test_csv},
};

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--cards") == 0) {
        dump_cards();
        return 0;
    }

    std::vector<framework::Result> results;
    for (const framework::Section& section : SECTIONS) {
        results.push_back(framework::run_section(section));
    }

    const int failures = framework::print_summary(results);
    return failures == 0 ? 0 : 1;
}