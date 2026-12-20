#pragma once
#include <random>
#include <set>
#include <string>
#include <vector>

#include "game/model/combatant.hpp"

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
    std::vector<CardId> offer(std::mt19937& rng, bool rare_only=false) const;
    void take(CardId card);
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
void end_combat(Player& player);