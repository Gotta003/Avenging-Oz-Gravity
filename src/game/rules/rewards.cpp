//
// Created by gotta-franco on 12/20/26.
//
#include "game/rules/rewards.hpp"
#include <algorithm>
#include <random>
#include "game/model/game_data.hpp"
#include "game/rules/potions.hpp"
#include "game/rules/relics.hpp"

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

std::vector<CardId> CardPool::offer(std::mt19937 &rng, bool rare_only, std::size_t count) const {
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
        while(offered.size()<count && offered.size()<rares_.size()) {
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
        if(offered.size()>=count) {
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
    player.retain_hand=false;
    player.retain_block_once=false;
    player.attack_bonus=0;
    player.combatant.max_hp+=player.max_hp_lost;
    player.max_hp_lost=0;
    Combatant& c=player.combatant;
    c.block=0;
    c.strength=0;
    c.vulnerable=0;
    c.weak=0;
    c.lost_hp=false;
}

Payout pay_rewards(std::vector<Player>& players, const Rewards& rewards, int& coins, std::mt19937& rng) {
    Payout payout;
    bool no_gold=false;
    for(const Player& player : players) {
        no_gold=no_gold || has_relic_rule(player, EffectKind::NoGoldObtain);
    }
    if(!no_gold) {
        coins+=rewards.coins;
        payout.coins=rewards.coins;
    }
    payout.potions_lost= award_potions(players, rewards.potions, rng);
    payout.potions_won=rewards.potions-payout.potions_lost;

    auto award_relics=[&](RelicRarity rarity, int count) {
        for(int i=0; i<count; ++i) {
            std::vector<std::size_t> pool;
            for(std::size_t r=0; r<installed_relics().size(); ++r) {
                if(installed_relics()[r].rarity!=rarity) {
                    continue;
                }
                bool taken=false;
                for(const Player& player : players) {
                    taken=taken|| owns_relic(player, r);
                }
                if(!taken) {
                    pool.push_back(r);
                }
            }
            if(pool.empty() || players.empty()) {
                return;
            }
            const std::size_t relic=pool[std::uniform_int_distribution<std::size_t>(0, pool.size()-1)(rng)];
            std::size_t best=0;
            for(std::size_t p=1; p<players.size(); ++p) {
                if(players[p].relics.size()<players[best].relics.size()) {
                    best=p;
                }
            }
            give_relic(players[best], relic);
            payout.relics.push_back(RelicAward{best, relic, rarity==RelicRarity::Boss});
        }
    };
    award_relics(RelicRarity::Common, rewards.relics);
    award_relics(RelicRarity::Boss, rewards.boss_relics);
    return payout;
}

Rewards finish_fight(std::vector<Player>& players, std::vector<Enemy>& enemies, int& coins, std::mt19937& rng, const Env& env, Payout* payout) {
    Env with_coins=env;
    with_coins.coins=&coins;
    finish_combat_relics(players, enemies, with_coins);
    const Rewards rewards= combat_rewards(enemies);
    const Payout paid= pay_rewards(players, rewards, coins, rng);
    if(payout) {
        *payout=paid;
    }
    for(Player& player : players) {
        end_combat(player);
    }
    return rewards;
}

bool CardPool::draw(std::mt19937& rng, Rarity rarity, CardId& out) {
    std::vector<CardId> options;
    if(rarity==Rarity::Rare) {
        options=rares_;
    }
    else {
        for(CardId card : entries_) {
            if(get_card_def(card).rarity==rarity) {
                options.push_back(card);
            }
        }
    }
    if(options.empty()) {
        return false;
    }
    out=options[std::uniform_int_distribution<std::size_t>(0, options.size()-1)(rng)];
    take(out);
    return true;
}

bool CardPool::random_card(std::mt19937& rng, CardId except, CardId& out) const {
    std::vector<CardId> options;
    for(CardId card : entries_)  {
        if(card!=except && std::find(options.begin(), options.end(), card)==options.end()) {
            options.push_back(card);
        }
    }
    for(CardId card : rares_) {
        if(card!=except) {
            options.push_back(card);
        }
    }
    if(options.empty()) {
        return false;
    }
    out=options[std::uniform_int_distribution<std::size_t>(0, options.size()-1)(rng)];
    return true;
};