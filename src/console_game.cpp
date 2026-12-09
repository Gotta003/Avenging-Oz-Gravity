//
// Created by gotta-franco on 12/4/26.
//
#include <cstddef>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include "game/model/card.hpp"
#include "game/model/combatant.hpp"
#include "game/model/constants.hpp"
#include "game/model/deck.hpp"
#include "game/rules/play.hpp"
#include "game/rules/targeting.hpp"
#include "game/view/text.hpp"
#include "game/rules/turn.hpp"
#include "game/loader/game_loader.hpp"
#include "game/model/game_data.hpp"

#ifndef DATA_DIR
#define DATA_DIR "data"
#endif

namespace {
    void print_hand(const Player& player) {
        const std::vector<CardInstance>& hand=player.deck.hand();
        std::cout << "Hand (draw pile " << player.deck.draw_pile().size() << ", discard " << player.deck.discard_pile().size() << "):\n";
        for (std::size_t i=0; i<hand.size(); ++i) {
            const CardDef& def=get_card_def(hand[i].id);
            const CardVariant& variant=get_variant(hand[i]);
            std::cout << " " << (i+1) << ") " << def.name << (hand[i].upgraded ? "+" : "") << " (" << variant.cost << ") " << describe_effects(variant.effects);
            if (can_play(player, static_cast<int>(i))==PlayResult::NotEnoughEnergy) {
                std::cout << "  [not enough Energy]";
            }
            std::cout << "\n";
        }
        if (hand.empty()) {
            std::cout << "  (empty)\n";
        }
    }

    void print_statuses(const Combatant& c) {
        if (c.strength!=0) {
            std::cout << "  Strength " << c.strength;
        }
        if (c.vulnerable>0) {
            std::cout << "  Vulnerable " << c.vulnerable;
        }
        if (c.weak>0) {
            std::cout << "  Weak " << c.weak;
        }
    }

    void print_enemies(const std::vector<Enemy>& enemies) {
        for (std::size_t i=0; i<enemies.size(); ++i) {
            const Enemy& enemy=enemies[i];
            std::cout << " [" << (i+1) << "] " << enemy.name;
            if (enemy.combatant.hp<=0) {
                std::cout << " dead\n";
                continue;
            }
            std::cout << " HP " << enemy.combatant.hp << "/" << enemy.combatant.max_hp << " Block " << enemy.combatant.block;
            print_statuses(enemy.combatant);
            std::cout << "  intends: " << describe_effects(enemy.action) << "\n";
        }
    }

    void print_player(const Player& player, std::size_t number) {
        std::cout << " You";
        if (number>0) {
            std::cout << " (player " << (number+1) << ")";
        }
        std::cout << " HP " << player.combatant.hp << "/" << player.combatant.max_hp << " Block " << player.combatant.block << " Energy " << player.energy << "/" << MAX_ENERGY;
        print_statuses(player.combatant);
        std::cout << "\n";
    }

    void print_state(int round, const std::vector<Player>& players, const std::vector<Enemy>& enemies) {
        std::cout << "\n=== Round " << round << " ===\n";
        print_enemies(enemies);
        for (std::size_t i=0; i<players.size(); ++i) {
            print_player(players[i], i);
        }
    }

    const char* message_for(PlayResult result) {
        switch (result) {
            case PlayResult::Ok: return "";
            case PlayResult::InvalidCard: return "There is no such card in your hand";
            case PlayResult::NotEnoughEnergy: return "Not enough Energy for that card";
            case PlayResult::MissingTarget: return "That card needs a target: <card> <number>";
            case PlayResult::InvalidTarget: return "That is not a valid target";
        }
        return "?";
    }

    struct Command {
        enum class Kind {Play, End, Quit, Invalid};
        Kind kind=Kind::Invalid;
        int card=-1;
        int target=-1;
    };

    Command parse_command(const std::string& line) {
        Command command;
        std::istringstream in(line);
        std::string word;
        if (!(in >> word)) {
            return command;
        }
        if (word=="e") {
            command.kind=Command::Kind::End;
            return command;
        }
        if (word=="q") {
            command.kind=Command::Kind::Quit;
            return command;
        }
        int card=0;
        try {
            std::size_t used=0;
            card=std::stoi(word, &used);
            if (used!=word.size()) {
                return command;
            }
        } catch (...) {
            return command;
        }
        if (card<1) {
            return command;
        }
        command.card=card-1;
        if (in >> word) {
            try {
                std::size_t used=0;
                const int target=std::stoi(word, &used);
                if (used!=word.size() || target<1) {
                    return command;
                }
                command.target=target-1;
            } catch (...) {
                return command;
            }
        }
        command.kind=Command::Kind::Play;
        return command;
    }

    int auto_target(const Player& player, int hand_index, const std::vector<Player>& players, const std::vector<Enemy>& enemies) {
        const std::vector<CardInstance>& hand=player.deck.hand();
        if (hand_index<0 || static_cast<std::size_t>(hand_index)>=hand.size()) {
            return -1;
        }
        for (const Effect& effect : get_variant(hand[static_cast<std::size_t>(hand_index)]).effects) {
            if (effect.target==Target::SingleEnemy) {
                int only=-1;
                int living=0;
                for (std::size_t i=0; i<enemies.size(); ++i) {
                    if (enemies[i].combatant.hp>0) {
                        only=static_cast<int>(i);
                        ++living;
                    }
                }
                return living==1 ? only : -1;
            }
            if (effect.target==Target::AnyPlayer) {
                int only=-1;
                int living=0;
                for (std::size_t i=0; i<players.size(); ++i) {
                    if (players[i].combatant.hp>0) {
                        only=static_cast<int>(i);
                        ++living;
                    }
                }
                return living==1 ? only : -1;
            }
        }
        return -1;
    }
}

int main(int argc, char** argv) {
    // setup
    unsigned seed=std::random_device{}();
    if (argc>1) {
        try {
            seed=static_cast<unsigned>(std::stoul(argv[1]));
        } catch (...) {
            std::cout << "Usage: console_game [seed]\n";
            return 1;
        }
    }
    std::cout << "Seed: " << seed << std::endl;
    std::mt19937 rng(seed);
    try {
        install_game_data(read_game_data(DATA_DIR));
    }
    catch (const std::exception& error) {
        std::cout << "Cannot load the game data from " << DATA_DIR << ":\n " << error.what() << "\n";
        return 1;
    }

    std::vector<Player> players={make_warrior()};
    std::vector<Enemy> enemies={make_enemy(enemy_data("cultist_start"))};
    for (Player& player : players) {
        player.deck.shuffle_draw_pile(rng);
    }

    // Fight
    for (int round=1; ; ++round) {
        for (Player& player : players) {
            start_player_turn(player, rng);
        }
        //Player phase
        Player& me=players[0];
        bool turn_over=false;
        bool redraw=true; //Show board at the start of the turn and after each play
        while (!turn_over) {
            if (redraw) {
                print_state(round, players, enemies);
                print_hand(me);
                redraw=false;
            }
            std::cout << "> " << std::flush;
            std::string line;
            if (!std::getline(std::cin, line)) {
                std::cout << "\nInput ended.\n";
                return 0;
            }
            const Command command=parse_command(line);
            switch (command.kind) {
                case Command::Kind::Invalid:
                    std::cout << "Type a card number and a target number, e to end the turn, or q to quit.\n";
                    break;
                case Command::Kind::Quit:
                    std::cout << "Bye\n";
                    return 0;
                case Command::Kind::End:
                    turn_over=true;
                    break;
                case Command::Kind::Play: {
                    int target=command.target;
                    if (target<0) {
                        target=auto_target(me, command.card, players, enemies);
                    }
                    //Remember card name after it has left hand
                    std::string card_name;
                    if (static_cast<std::size_t>(command.card)<me.deck.hand().size()) {
                        card_name=get_card_def(me.deck.hand()[command.card].id).name;
                    }
                    const PlayResult result=play_card(me, players, enemies, command.card, target);
                    if (result!=PlayResult::Ok) {
                        std::cout << message_for(result) << "\n";
                    }
                    else {
                        std::cout << "You play " << card_name << ".\n";
                        redraw=true;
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
            end_player_turn(player);
        }
        //Enemy Turn
        std::cout << "\n === Enemy Turn ===\n";
        std::vector<int> hp_before;
        std::vector<int> block_before;
        for (const Player& player : players) {
            hp_before.push_back(player.combatant.hp);
            block_before.push_back(player.combatant.block);
        }
        enemy_turn(players, enemies);
        for (std::size_t i=0; i<players.size(); ++i) {
            std::cout << "You: HP " << hp_before[i] << " -> " << players[i].combatant.hp << ", Block " << block_before[i] << " -> " << players[i].combatant.block << "\n";
        }
        if (is_lost(players)) {
            std::cout << "\nDefeat. You died.\n";
            return 0;
        }
    }
}