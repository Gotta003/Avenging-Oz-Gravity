// console_game.cpp: play a fight in the terminal.
//
//   console_game          random seed
//   console_game 42       fixed seed (the same fight every time)
//
// Commands:  <card> [target]   play a card (both numbered from 1)
//            p <slot> [target] use a potion (free, any time of your turn)
//            r <slot> [target] activate a relic (free, your turn; the ones with no event)
//            d                 close the die phase (the Dice relics fire; also done by your first card or by e)
//            e                 end your turn
//            q                 quit

#include "game/loader/game_loader.hpp"
#include "game/model/game_data.hpp"
#include "game/model/card.hpp"
#include "game/model/combatant.hpp"
#include "game/model/constants.hpp"
#include "game/model/deck.hpp"
#include "game/rules/env.hpp"
#include "game/rules/play.hpp"
#include "game/rules/potions.hpp"
#include "game/rules/relics.hpp"
#include "game/rules/rewards.hpp"
#include "game/rules/targeting.hpp"
#include "game/view/text.hpp"
#include "game/rules/board.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/turn.hpp"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#ifndef DATA_DIR
#define DATA_DIR "data"
#endif

namespace {

// ---------------------------------------------------------------- printing

    void print_statuses(const Combatant& c) {
        if (c.strength != 0) {
            std::cout << "  Strength " << c.strength;
        }
        if (c.vulnerable > 0) {
            std::cout << "  Vulnerable " << c.vulnerable;
        }
        if (c.weak > 0) {
            std::cout << "  Weak " << c.weak;
        }
    }

    void print_enemies(const std::vector<Enemy>& enemies) {
        for (std::size_t i = 0; i < enemies.size(); ++i) {
            const Enemy& enemy = enemies[i];
            std::cout << "  [" << (i + 1) << "] " << enemy.name << (enemy.boss ? "  (boss)" : "  (row " + std::to_string(enemy.row + 1) + ")");
            if (enemy.left) {
                std::cout << "  left the fight\n";
                continue;
            }
            if (enemy.combatant.hp <= 0) {
                std::cout << "  dead\n";
                continue;
            }
            std::cout << "  HP " << enemy.combatant.hp << "/" << enemy.combatant.max_hp
                      << "  Block " << enemy.combatant.block;
            print_statuses(enemy.combatant);
            std::cout << "   intends: " << describe_effects(enemy.action) << "\n";
        }
    }

    void print_player(const Player& player, std::size_t number) {
        std::cout << "  You";
        if (number > 0) {
            std::cout << " (player " << (number + 1) << ")";
        }
        std::cout << "  HP " << player.combatant.hp << "/" << player.combatant.max_hp
                  << "  Block " << player.combatant.block
                  << "  Energy " << player.energy << "/" << START_ENERGY;
        print_statuses(player.combatant);
        std::cout << "\n";
    }

    std::string cost_text(const Player& player, const CardInstance& card, const CardVariant& variant) {
        return variant.cost_kind == CardCost::Kind::X ? std::string("X") : std::to_string(effective_cost(player, card));
    }

    void print_hand(const Player& player) {
        const std::vector<CardInstance>& hand = player.deck.hand();
        std::cout << "Hand (draw pile " << player.deck.draw_pile().size()
                  << ", discard " << player.deck.discard_pile().size() << "):\n";
        for (std::size_t i = 0; i < hand.size(); ++i) {
            const CardDef& def = get_card_def(hand[i].id);
            const CardVariant& variant = get_variant(hand[i]);
            std::cout << "  " << (i + 1) << ") " << def.name << (hand[i].upgraded ? "+" : "")
                      << " (" << (def.keywords.unplayable ? std::string("Unplayable") : cost_text(player, hand[i], variant))
                      << ")  " << describe_effects(card_effects(hand[i]));
            if (def.keywords.ethereal) {
                std::cout << "   [Ethereal]";
            }
            if (can_play(player, static_cast<int>(i)) == PlayResult::NotEnoughEnergy) {
                std::cout << "   [not enough Energy]";
            }
            std::cout << "\n";
        }
        if (hand.empty()) {
            std::cout << "  (empty)\n";
        }
    }

    void print_state(int round, const std::vector<Player>& players,
                     const std::vector<Enemy>& enemies) {
        std::cout << "\n=== Round " << round << " ===\n";
        print_enemies(enemies);
        for (std::size_t i = 0; i < players.size(); ++i) {
            print_player(players[i], i);
        }
    }

    const char* message_for(PlayResult result) {
        switch (result) {
            case PlayResult::Ok:              return "";
            case PlayResult::InvalidCard:     return "There is no such card in your hand.";
            case PlayResult::Unplayable:      return "That card cannot be played.";
            case PlayResult::ConditionNotMet: return "You cannot play that card now (see its condition).";
            case PlayResult::NotEnoughEnergy: return "Not enough Energy for that card.";
            case PlayResult::MissingTarget:   return "That card needs a target: <card> <number>.";
            case PlayResult::InvalidTarget:   return "That is not a valid target.";
        }
        return "?";
    }

// ----------------------------------------------------------------- input

    struct Command {
        enum class Kind { Play, Potion, Relic, Die, End, Quit, Invalid };
        Kind kind = Kind::Invalid;
        int card = -1;     // 0-based index into the hand
        int target = -1;   // 0-based, or -1 when the player gave none
    };

    Command parse_command(const std::string& line) {
        Command command;
        std::istringstream in(line);
        std::string word;
        if (!(in >> word)) {
            return command;   // empty line
        }
        if (word == "e") {
            command.kind = Command::Kind::End;
            return command;
        }
        if (word == "q") {
            command.kind = Command::Kind::Quit;
            return command;
        }
        if (word == "d") {
            command.kind = Command::Kind::Die;
            return command;
        }
        if (word == "p" || word == "r") {
            const bool relic = word == "r";
            int slot = 0;
            if (!(in >> slot) || slot < 1) return command;
            command.card = slot - 1;
            int target = 0;
            if (in >> target) {
                if (target < 1) return command;
                command.target = target - 1;
            }
            command.kind = relic ? Command::Kind::Relic : Command::Kind::Potion;
            return command;
        }

        int card = 0;
        try {
            std::size_t used = 0;
            card = std::stoi(word, &used);
            if (used != word.size()) {
                return command;
            }
        } catch (...) {
            return command;
        }
        if (card < 1) {
            return command;
        }
        command.card = card - 1;

        if (in >> word) {
            try {
                std::size_t used = 0;
                const int target = std::stoi(word, &used);
                if (used != word.size() || target < 1) {
                    return command;
                }
                command.target = target - 1;
            } catch (...) {
                return command;
            }
        }
        command.kind = Command::Kind::Play;
        return command;
    }

// If the card needs a target, none was typed, and only one candidate is alive,
// pick it for the player. Returns -1 when there is nothing to pick automatically.
    int auto_target(const Player& player, int hand_index, const std::vector<Player>& players,
                    const std::vector<Enemy>& enemies) {
        const std::vector<CardInstance>& hand = player.deck.hand();
        if (hand_index < 0 || static_cast<std::size_t>(hand_index) >= hand.size()) {
            return -1;
        }
        for (const Effect& effect : card_effects(hand[static_cast<std::size_t>(hand_index)])) {
            if (effect.prefix != Prefix::None && effect.prefix != Prefix::IfKill && effect.prefix != Prefix::IfLostHP) continue;   // a trigger: its target comes later
            if (effect.target == Target::SingleEnemy) {
                int only = -1;
                int living = 0;
                for (std::size_t i = 0; i < enemies.size(); ++i) {
                    if (enemies[i].combatant.hp > 0) {
                        only = static_cast<int>(i);
                        ++living;
                    }
                }
                return living == 1 ? only : -1;
            }
            if (effect.target == Target::AnyRow) {
                return players.size() == 1 ? 0 : -1;   // a single row: no choice
            }
            if (effect.target == Target::AnyPlayer) {
                int only = -1;
                int living = 0;
                for (std::size_t i = 0; i < players.size(); ++i) {
                    if (players[i].combatant.hp > 0) {
                        only = static_cast<int>(i);
                        ++living;
                    }
                }
                return living == 1 ? only : -1;
            }
        }
        return -1;
    }

// Asks the player which cards of the hand to give up (Exhaust, ...). Without input it takes the first ones.
    std::vector<std::size_t> ask_cards(const Player& player, std::size_t count) {
        print_hand(player);
        while (true) {
            std::cout << "Choose " << count << " card" << (count == 1 ? "" : "s")
                      << " (numbers separated by spaces): " << std::flush;
            std::string line;
            if (!std::getline(std::cin, line)) {
                return choose_first_cards(player, count);
            }
            std::istringstream in(line);
            std::vector<std::size_t> chosen;
            int number = 0;
            bool ok = true;
            while (in >> number) {
                if (number < 1 || static_cast<std::size_t>(number) > player.deck.hand().size()) ok = false;
                else chosen.push_back(static_cast<std::size_t>(number - 1));
            }
            std::vector<std::size_t> sorted = chosen;
            std::sort(sorted.begin(), sorted.end());
            if (ok && chosen.size() == count && std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end()) {
                return chosen;
            }
            std::cout << "Pick exactly " << count << " different cards of your hand.\n";
        }
    }

// Asks which cards of the hand to exhaust, up to `most` (Purity Potion). An empty line: none.
    std::vector<std::size_t> ask_up_to_cards(const Player& player, std::size_t most) {
        print_hand(player);
        while (true) {
            std::cout << "Choose up to " << most << " card" << (most == 1 ? "" : "s") << " to exhaust (numbers separated by spaces, empty = none): " << std::flush;
            std::string line;
            if (!std::getline(std::cin, line)) return {};
            std::istringstream in(line);
            std::vector<std::size_t> chosen;
            int number = 0;
            bool ok = true;
            while (in >> number) {
                if (number < 1 || static_cast<std::size_t>(number) > player.deck.hand().size()) ok = false;
                else chosen.push_back(static_cast<std::size_t>(number - 1));
            }
            std::vector<std::size_t> sorted = chosen;
            std::sort(sorted.begin(), sorted.end());
            if (ok && chosen.size() <= most && std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end()) return chosen;
            std::cout << "Pick at most " << most << " different cards of your hand.\n";
        }
    }

    void print_potions(const Player& player) {
        std::cout << "Potions:";
        if (player.potions.empty()) std::cout << " none";
        for (std::size_t i = 0; i < player.potions.size(); ++i) {
            std::cout << "  " << (i + 1) << ") " << installed_potions()[player.potions[i]].name;
        }
        std::cout << "\n";
    }

    void print_relics(const Player& player) {
        std::cout << "Relics:";
        if (player.relics.empty()) std::cout << " none";
        for (std::size_t i = 0; i < player.relics.size(); ++i) {
            const RelicData& relic = installed_relics()[player.relics[i].relic];
            bool activated = false;
            for (const RelicTrigger& trigger : relic.triggers) activated = activated || trigger.event == RelicEvent::None;
            std::cout << "  " << (i + 1) << ") " << relic.name << (activated ? " [r]" : "");
        }
        std::cout << "\n";
    }

    const char* relic_message(RelicResult result) {
        switch (result) {
            case RelicResult::Ok:               return "";
            case RelicResult::InvalidSlot:      return "There is no relic in that slot.";
            case RelicResult::NotActivated:     return "That relic works on its own: it cannot be activated by hand.";
            case RelicResult::NoUsesLeft:       return "That relic has no uses left (this fight / this room).";
            case RelicResult::ConditionNotMet:  return "You cannot use that relic now (the die phase is over).";
            case RelicResult::NotYet:           return "That relic works outside the fights (not played yet).";
            case RelicResult::MissingTarget:    return "That relic needs a target: r <slot> <number>.";
            case RelicResult::InvalidTarget:    return "That is not a valid target.";
        }
        return "?";
    }

    const char* potion_message(PotionResult result) {
        switch (result) {
            case PotionResult::Ok:               return "";
            case PotionResult::InvalidSlot:      return "There is no potion in that slot.";
            case PotionResult::Passive:          return "That potion works on its own: it cannot be used by hand.";
            case PotionResult::ConditionNotMet:  return "You cannot use that potion now (no player must have played a card yet, and the die phase must be open).";
            case PotionResult::MissingTarget:    return "That potion needs a target: p <slot> <number>.";
            case PotionResult::InvalidTarget:    return "That is not a valid target.";
        }
        return "?";
    }

// Asks which card of a pile to take (Headbutt: discard pile, Exhume: exhaust pile). Without input: the top card.
    std::size_t ask_pile_card(const Player& player, Pile pile) {
        const std::vector<CardInstance>& cards = pile == Pile::Discard ? player.deck.discard_pile() : player.deck.exhaust_pile();
        std::cout << (pile == Pile::Discard ? "Discard pile" : "Exhaust pile") << " (the last one is the top):\n";
        for (std::size_t i = 0; i < cards.size(); ++i) {
            const CardDef& def = get_card_def(cards[i].id);
            std::cout << "  " << (i + 1) << ") " << def.name << (cards[i].upgraded ? "+" : "") << "  "
                      << describe_effects(card_effects(cards[i])) << "\n";
        }
        while (true) {
            std::cout << "Take which card? " << std::flush;
            std::string line;
            if (!std::getline(std::cin, line)) return cards.size() - 1;
            try {
                const std::size_t number = std::stoul(line);
                if (number >= 1 && number <= cards.size()) return number - 1;
            } catch (...) {
            }
            std::cout << "Pick a number from 1 to " << cards.size() << ".\n";
        }
    }

}  // namespace

int main(int argc, char** argv) {
    // ---- setup ----
    unsigned seed = std::random_device{}();
    if (argc > 1) {
        try {
            seed = static_cast<unsigned>(std::stoul(argv[1]));
        } catch (...) {
            std::cout << "Usage: console_game [seed [enemy_id ...]]\n";
            return 1;
        }
    }
    std::cout << "Seed: " << seed << "  (run `console_game " << seed << "` to replay)\n";
    std::mt19937 rng(seed);
    // A Power that triggers on its own asks for a row / an enemy (only when there is a real choice).
    auto ask_number = [](const std::string& what, int count) {
        while (true) {
            std::cout << what << " (1-" << count << "): " << std::flush;
            std::string line;
            if (!std::getline(std::cin, line)) return 0;
            try {
                const int number = std::stoi(line);
                if (number >= 1 && number <= count) return number - 1;
            } catch (...) {
            }
        }
    };
    const std::vector<Player>* board_players = nullptr;   // set once the fight exists
    const std::vector<Enemy>* board_enemies = nullptr;
    DieState die_state;
    int coins = 0;
    Env env{rng, ask_cards, ask_pile_card,
            [&](const Player&) { return ask_number("A trigger needs a row", static_cast<int>(board_players->size())); },
            [&](const Player&) { return ask_number("A trigger needs an enemy (number in the list)", static_cast<int>(board_enemies->size())); },
            nullptr, ask_up_to_cards};
    env.die = &die_state;
    env.coins = &coins;
    env.scry = [](const Player&, const std::vector<CardInstance>& top) {
        std::cout << "Scry - the top of your draw pile (next card first):\n";
        for (std::size_t i = 0; i < top.size(); ++i) std::cout << "  " << (i + 1) << ") " << get_card_def(top[i].id).name << "\n";
        std::cout << "Numbers to discard (e.g. 1 3), empty to keep all: " << std::flush;
        std::string line;
        std::getline(std::cin, line);
        std::istringstream in(line);
        std::vector<std::size_t> out;
        for (std::size_t n; in >> n;) if (n >= 1 && n <= top.size()) out.push_back(n - 1);
        return out;
    };
    env.choose_option = [&](const Player&, std::size_t count) {
        std::cout << "Choose one option (1-" << count << "): " << std::flush;
        std::string line;
        std::getline(std::cin, line);
        try { return static_cast<std::size_t>(std::max(1, std::stoi(line)) - 1); } catch (...) { return std::size_t{0}; }
    };
    env.choose_relic = [&](const Player& owner, const std::vector<std::size_t>& slots) {
        std::cout << "Repeat which relic?\n";
        for (std::size_t slot : slots) std::cout << "  " << (slot + 1) << ") " << installed_relics()[owner.relics[slot].relic].name << "\n";
        std::cout << "> " << std::flush;
        std::string line;
        std::getline(std::cin, line);
        try { return static_cast<std::size_t>(std::stoi(line) - 1); } catch (...) { return slots.front(); }
    };

    try {
        install_game_data(read_game_data(DATA_DIR));
    } catch (const std::exception& error) {
        std::cout << "Cannot load the game data from " << DATA_DIR << ":\n  " << error.what() << "\n";
        return 1;
    }

    std::vector<Player> players = {make_warrior()};
    for (Player& player : players) {
        player.deck.shuffle_draw_pile(rng);
        give_random_potion(player, rng);   // two random potions to try them in the console
        give_random_potion(player, rng);
        // three random relics to try them in the console
        std::vector<std::size_t> all;
        for (std::size_t i = 0; i < installed_relics().size(); ++i) all.push_back(i);
        std::shuffle(all.begin(), all.end(), rng);
        for (std::size_t i = 0; i < all.size() && player.relics.size() < 3; ++i) give_relic(player, all[i]);
    }
    std::vector<Enemy> enemies;
    board_players = &players;
    board_enemies = &enemies;
    try {
        std::vector<std::string> ids;
        for (int i = 2; i < argc; ++i) ids.push_back(argv[i]);
        if (!ids.empty()) enemies = place_enemies(ids, static_cast<int>(players.size()), rng);
    } catch (const std::exception& error) {
        std::cout << error.what() << "\n";
        return 1;
    }
    if (enemies.empty()) enemies = place_enemies({"cultist_start"}, static_cast<int>(players.size()), rng);

    // ---- fight ----
    begin_combat_relics(players, enemies, env);
    for (int round = 1;; ++round) {
        const int die = start_round(players, enemies, env);
        if (die > 0) std::cout << "\n(die: " << die << " - change it with potions / relics, then d, a card or e closes the die phase)\n";
        auto close_die = [&]() {
            const int final_die = end_die_phase(players, enemies, env);
            if (final_die > 0) std::cout << "Die phase over: the die is " << final_die << ".\n";
        };
        auto victory = [&]() {
            std::cout << "\nVictory! Every enemy is dead.\n";
            Payout payout;
            const Rewards rewards = finish_fight(players, enemies, coins, rng, env, &payout);
            std::cout << "Rewards: " << payout.coins << " coin(s) (purse: " << coins << "), " << payout.potions_won << " potion(s)"
                      << (payout.potions_lost > 0 ? " (" + std::to_string(payout.potions_lost) + " lost: no room)" : std::string())
                      << ".\n";
            for (const RelicAward& award : payout.relics) {
                std::cout << "  " << (award.boss ? "Boss relic: " : "Relic: ") << installed_relics()[award.relic].name << "\n";
            }
            if (rewards.card_choice || rewards.rare_card_choice) {
                const CardPool pool("warrior", Unlocks{});
                std::cout << (rewards.rare_card_choice ? "Rare card choice:" : "Card choice:");
                for (CardId id : pool.offer(rng, rewards.rare_card_choice)) std::cout << "  " << get_card_def(id).name;
                std::cout << "\n(the master deck comes with the rooms: the card is not added yet)\n";
            }
        };
        // Player phase. Only the first player is controlled for now.
        Player& me = players[0];
        bool turn_over = false;
        bool redraw = true;   // show the board at the start of the turn and after each play
        while (!turn_over) {
            if (redraw) {
                print_state(round, players, enemies);
                print_hand(me);
                print_potions(me);
                print_relics(me);
                if (die_state.open) std::cout << "Die: " << die_state.value << " (open)\n";
                redraw = false;
            }
            std::cout << "> " << std::flush;

            std::string line;
            if (!std::getline(std::cin, line)) {
                std::cout << "\nInput ended.\n";
                return 0;
            }

            const Command command = parse_command(line);
            switch (command.kind) {
                case Command::Kind::Invalid:
                    std::cout << "Type a card number (and a target number), e to end the turn, "
                                 "or q to quit.\n";
                    break;
                case Command::Kind::Quit:
                    std::cout << "Bye.\n";
                    return 0;
                case Command::Kind::End:
                    close_die();
                    turn_over = true;
                    break;
                case Command::Kind::Die:
                    if (!die_state.open) std::cout << "The die phase is over.\n";
                    close_die();
                    redraw = true;
                    break;
                case Command::Kind::Relic: {
                    int target = command.target;
                    if (target < 0) {
                        int living = 0, only = -1;
                        for (std::size_t i = 0; i < enemies.size(); ++i) {
                            if (enemies[i].combatant.hp > 0) { only = static_cast<int>(i); ++living; }
                        }
                        if (living == 1) target = only;
                    }
                    const RelicResult result = use_relic(me, players, enemies, static_cast<std::size_t>(command.card), target, env);
                    if (result != RelicResult::Ok) {
                        std::cout << relic_message(result) << "\n";
                    } else {
                        std::cout << "You activate " << installed_relics()[me.relics[static_cast<std::size_t>(command.card)].relic].name << ".\n";
                        redraw = true;
                        if (is_won(enemies)) {
                            victory();
                            return 0;
                        }
                    }
                    break;
                }
                case Command::Kind::Potion: {
                    int target = command.target;
                    if (target < 0 && static_cast<std::size_t>(command.card) < me.potions.size()) {
                        for (const Effect& effect : installed_potions()[me.potions[static_cast<std::size_t>(command.card)]].effects) {
                            if (effect.target == Target::SingleEnemy) {
                                int only = -1, living = 0;
                                for (std::size_t i = 0; i < enemies.size(); ++i) {
                                    if (enemies[i].combatant.hp > 0) { only = static_cast<int>(i); ++living; }
                                }
                                if (living == 1) target = only;
                            } else if (effect.target == Target::AnyRow && players.size() == 1) {
                                target = 0;
                            } else if (effect.target == Target::AnyPlayer && players.size() == 1) {
                                target = 0;
                            }
                        }
                    }
                    std::string potion_name;
                    if (static_cast<std::size_t>(command.card) < me.potions.size()) {
                        potion_name = installed_potions()[me.potions[static_cast<std::size_t>(command.card)]].name;
                    }
                    const PotionResult result = use_potion(me, players, enemies, static_cast<std::size_t>(command.card), target, env);
                    if (result != PotionResult::Ok) {
                        std::cout << potion_message(result) << "\n";
                    } else {
                        std::cout << "You drink " << potion_name << ".\n";
                        redraw = true;
                        if (is_won(enemies)) {
                            victory();
                            return 0;
                        }
                    }
                    break;
                }
                case Command::Kind::Play: {
                    int target = command.target;
                    if (target < 0) {
                        target = auto_target(me, command.card, players, enemies);
                    }
                    // Remember the name now: after the play the card has left the hand.
                    std::string card_name;
                    if (static_cast<std::size_t>(command.card) < me.deck.hand().size()) {
                        card_name = get_card_def(me.deck.hand()[command.card].id).name;
                    }
                    if (die_state.open) close_die();   // the first card closes the die phase
                    const PlayResult result =
                            play_card(me, players, enemies, command.card, target, env);
                    if (result != PlayResult::Ok) {
                        std::cout << message_for(result) << "\n";
                    } else {
                        std::cout << "You play " << card_name << ".\n";
                        redraw = true;
                        if (is_won(enemies)) {
                            victory();
                            return 0;
                        }
                    }
                    break;
                }
            }
        }

        for (Player& player : players) {
            end_player_turn(player, players, enemies, env);
        }

        // Enemy turn, with a short report of what changed.
        std::cout << "\n--- Enemy turn ---\n";
        std::vector<int> hp_before;
        std::vector<int> block_before;
        for (const Player& player : players) {
            hp_before.push_back(player.combatant.hp);
            block_before.push_back(player.combatant.block);
        }
        enemy_turn(players, enemies, env);
        for (std::size_t i = 0; i < players.size(); ++i) {
            std::cout << "You: HP " << hp_before[i] << " -> " << players[i].combatant.hp
                      << ", Block " << block_before[i] << " -> " << players[i].combatant.block
                      << "\n";
        }

        if (is_lost(players)) {
            std::cout << "\nDefeat. You died.\n";
            return 0;
        }
    }
}