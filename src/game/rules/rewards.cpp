//
// Created by gotta-franco on 12/20/26.
//
#include "game/rules/rewards.hpp"
#include <algorithm>
#include "game/model/game_data.hpp"

CardPool::CardPool(const std::string &owner, const Unlocks &unlocks) {
    for(const CardDef& def : installed_card_defs()) {
        if(def.owner!=owner || !unlocks.has(def.lock)) {
            continue;
        }
        if(def.rarity==Rarity::Common) {
            for(int copy=0; copy<COMMON_COPIES; ++copy) {
                entries_.push_back(def.id);
            }
        }
        else if (def.rarity==Rarity::Uncommon) {
            entries_.push_back(def.id);
        }
        else if(def.rarity==Rarity::Rare) {
            rares_.push_back(def.id);
        }
    }
}

std::vector<CardId> CardPool::offer(std::mt19937 &rng, bool rare_only) const {
    std::vector<CardId> offered;
    auto already=[&](CardId card) {
        return std::find(offered.begin(), offered.end(), card)!=offered.end();
    };
    auto offer_rare=[&](){
        std::vector<CardId> options;
        for(CardId rare : rares_) {
            if(!already(rare)) {
                options.push_back(rare);
            }
        }
        if(options.empty()) {
            return;
        }
        offered.push_back(options[std::uniform_int_distribution<std::size_t>(0, options.size()-1)(rng)]);
    };
    if(rare_only) {
        while(offered.size()<static_cast<std::size_t>(OFFER_SIZE) && offered.size()<rares_.size()) {
            offer_rare();
        }
        return offered;
    }
    std::vector<int> order;
    for(std::size_t i=0; i<entries_.size(); ++i) {
        order.push_back(static_cast<int>(i));
    }
    for(int slot=0; slot<rare_slots_; ++slot) {
        order.push_back(-1);
    }
    std::shuffle(order.begin(), order.end(), rng);
    for(int entry : order) {
        if(offered.size()>=static_cast<std::size_t>(OFFER_SIZE)) {
            break;
        }
        if(entry<0) {
            offer_rare();
        }
        else if(!already(entries_[static_cast<std::size_t>(entry)])) {
            offered.push_back(entries_[static_cast<std::size_t>(entry)]);
        }
    }
    return offered;
}

void CardPool::take(CardId card) {
    auto rare=std::find(rares_.begin(), rares_.end(), card);
    if(rare!=rares_.end()) {
        rares_.erase(rare);
        return;
    }
    auto entry=std::find(entries_.begin(), entries_.end(), card);
    if(entry!=entries_.end()) {
        entries_.erase(entry);
    }
}

Rewards combat_rewards(const std::vector<Enemy>& enemies) {
    Rewards total;
    for(const Enemy& enemy : enemies) {
        if(enemy.id.empty() || enemy.left || enemy.combatant.hp>0) {
            continue;
        }
        for(const Reward& reward : enemy_data(enemy.id).rewards) {
            switch(reward.kind) {
                case RewardKind::Coin: total.coins+=reward.amount; break;
                case RewardKind::Potion: total.potions+=reward.amount; break;
                case RewardKind::Relic: total.relics+=reward.amount; break;
                case RewardKind::BossRelic: total.boss_relics+=reward.amount; break;
                case RewardKind::CardChoice: total.card_choice=true; break;
                case RewardKind::RareCardChoice: total.rare_card_choice=true; break;
            }
        }
    }
    return total;
}

void end_combat(Player& player) {
    player.deck.end_of_combat();
    player.triggers.clear();
    player.energy=0;
    player.draw_blocked=false;
    player.retain_block=false;
    player.corruption=false;
    player.replay_attack=false;
    player.reflect=0;
    player.replay_skill=false;
    player.cards_played=0;
    player.combatant.max_hp+=player.max_hp_lost;
    player.max_hp_lost=0;
    Combatant& c=player.combatant;
    c.block=0;
    c.strength=0;
    c.vulnerable=0;
    c.weak=0;
    c.lost_hp=false;
}