// console_game.cpp: play a fight in the terminal.
//
//   console_game          random seed
//   console_game 42       fixed seed (the same fight every time)
//
// Commands:  <card> [target]   play a card (both numbered from 1)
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
        enum class Kind { Play, End, Quit, Invalid };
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
    const Env env{rng, ask_cards, ask_pile_card,
                  [&](const Player&) { return ask_number("A trigger needs a row", static_cast<int>(board_players->size())); },
                  [&](const Player&) { return ask_number("A trigger needs an enemy (number in the list)", static_cast<int>(board_enemies->size())); }};

    try {
        install_game_data(read_game_data(DATA_DIR));
    } catch (const std::exception& error) {
        std::cout << "Cannot load the game data from " << DATA_DIR << ":\n  " << error.what() << "\n";
        return 1;
    }

    std::vector<Player> players = {make_warrior()};
    for (Player& player : players) {
        player.deck.shuffle_draw_pile(rng);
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
    for (int round = 1;; ++round) {
        const int die = start_round(players, enemies, env);
        if (die > 0) std::cout << "\n(enemy die: " << die << ")\n";

        // Player phase. Only the first player is controlled for now.
        Player& me = players[0];
        bool turn_over = false;
        bool redraw = true;   // show the board at the start of the turn and after each play
        while (!turn_over) {
            if (redraw) {
                print_state(round, players, enemies);
                print_hand(me);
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
                    turn_over = true;
                    break;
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
                    const PlayResult result =
                            play_card(me, players, enemies, command.card, target, env);
                    if (result != PlayResult::Ok) {
                        std::cout << message_for(result) << "\n";
                    } else {
                        std::cout << "You play " << card_name << ".\n";
                        redraw = true;
                        if (is_won(enemies)) {
                            std::cout << "\nVictory! Every enemy is dead.\n";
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