#pragma once
#include <random>
#include <set>
#include <string>
#include <vector>

#include "game/model/combatant.hpp"
#include "game/rules/env.hpp"

struct Unlocks {
    std::set<int> locks;
    bool has(int lock) const {
        return lock==0 || locks.count(lock)>0;
    }
};

constexpr int COMMON_COPIES=2;
constexpr int RARE_SLOTS=2;
constexpr int OFFER_SIZE=3;

class CardPool {
public:
    CardPool(const std::string& owner, const Unlocks& unlocks);
    std::vector<CardId> offer(std::mt19937& rng, bool rare_only=false, std::size_t count=OFFER_SIZE) const;
    void take(CardId card);
    bool draw(std::mt19937& rng, Rarity rarity, CardId& out);
    bool random_card(std::mt19937& rng, CardId except, CardId& out) const;
    std::size_t size() const {
        return entries_.size()+static_cast<std::size_t>(rare_slots_);
    }
    std::size_t rare_count() const {
        return rares_.size();
    }
private:
    std::vector<CardId> entries_;
    std::vector<CardId> rares_;
    int rare_slots_=RARE_SLOTS;
};

struct Rewards {
    int coins=0;
    int potions=0;
    int relics=0;
    int boss_relics=0;
    bool card_choice=false;
    bool rare_card_choice=false;
};

Rewards combat_rewards(const std::vector<Enemy>& enemies);

struct RelicAward {
    std::size_t player=0;
    std::size_t relic=0;
    bool boss=false;
};

struct Payout {
    int coins=0;
    int potions_won=0;
    int potions_lost=0;
    std::vector<RelicAward> relics;
};

Payout pay_rewards(std::vector<Player>& players, const Rewards& rewards, int& coins, std::mt19937& rng);
Rewards finish_fight(std::vector<Player>& players, std::vector<Enemy>& enemies, int& coins, std::mt19937& rng, const Env& env, Payout* payout= nullptr);
void end_combat(Player& player);