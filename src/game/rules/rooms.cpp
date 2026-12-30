//
// Created by gotta-franco on 12/29/26.
//
#include <algorithm>
#include "game/rules/rooms.hpp"
#include "game/model/game_data.hpp"
#include "game/rules/potions.hpp"

namespace {
    bool relic_has_path_freedom(const RelicData& data) {
        for(const RelicTrigger& trigger : data.triggers) {
            if(trigger.event!=RelicEvent::OnPathChoice) {
                continue;
            }
            for(const EffectList& list : trigger.choices) {
                for(const Effect& effect : list) {
                    if(effect.kind==EffectKind::NoPathRestriction) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void fire_room_event(RelicEvent event, std::size_t player, RunContext& run, std::size_t only_shot=static_cast<std::size_t>(-1)) {
        RelicContext context;
        context.run=&run;
        context.only_slot=only_shot;
        std::vector<Enemy> no_enemies;
        fire_relics(event, run.players[player], run.players, no_enemies, run.env, context);
    }

    bool owned_by_squad(const std::vector<Player>& players, std::size_t relic) {
        for(const Player& player : players) {
            if(owns_relic(player, relic)) {
                return true;
            }
        }
        return false;
    }
} //namespace

RestOptions rest_options(const Player& player) {
    RestOptions options;
    options.rest=!has_relic_rule(player, EffectKind::NoRest);
    options.smith=!has_relic_rule(player, EffectKind::NoSmith);
    return options;
}

RestResult rest_heal(std::size_t player, RunContext& run) {
    Player& owner=run.players[player];
    if(!rest_options(owner).rest) {
        return RestResult::NotAllowed;
    }
    Combatant& c=owner.combatant;
    c.hp=std::min(c.hp+REST_HEAL, c.max_hp);
    if(owner.hp_cap>0) {
        c.hp=std::min(c.hp, owner.hp_cap);
    }
    fire_room_event(RelicEvent::OnRest, player, run);;
    return RestResult::Ok;
}

RestResult rest_smith(std::size_t player, RunContext& run) {
    Player& owner=run.players[player];
    if(!rest_options(owner).smith) {
        return RestResult::NotAllowed;
    }
    const std::vector<std::size_t> candidates=upgrade_candidates(owner, "");
    if(candidates.empty()) {
        return RestResult::NothingToUpgrade;
    }
    std::vector<std::size_t> picked;
    if(run.env.choose_deck_cards) {
        picked=run.env.choose_deck_cards(owner, 1, candidates);
    }
    else {
        picked.push_back(candidates.front());
    }
    if(picked.empty() || std::find(candidates.begin(), candidates.end(), picked.front())==candidates.end()) {
        return RestResult::Cancelled;
    }
    upgrade_card(owner, picked.front(), run.env);
    return RestResult::Ok;
}

void enter_event_room(RunContext& run) {
    for(std::size_t p=0; p<run.players.size(); ++p) {
        fire_room_event(RelicEvent::OnEnterEvent, p, run);
    }
}

bool has_path_freedom(const std::vector<Player>& players) {
    for(const Player& player : players) {
        for(const RelicState& state : player.relics) {
            if(!state.discard && relic_has_path_freedom(installed_relics()[state.relic])) {
                return true;
            }
        }
    }
    return false;
}

std::vector<const MapNode*> free_path_choices(const GameMap& map, const MapNode* from) {
    return map.floor_nodes(from ? from->floor+1 : 0);
}

void spend_path_freedom(RunContext& run) {
    for(std::size_t p=0; p<run.players.size(); ++p) {
        Player& player=run.players[p];
        for(std::size_t slot=0; slot<player.relics.size(); ++slot) {
            if(player.relics[slot].discard || !relic_has_path_freedom(installed_relics()[player.relics[slot].relic])) {
                continue;
            }
            fire_room_event(RelicEvent::OnPathChoice, p, run, slot);
            return;
        }
    }
}

Merchant make_merchant(const std::vector<Player>& players, std::mt19937& rng) {
    Merchant merchant;
    std::vector<std::size_t> relics;
    for(std::size_t r=0; r<installed_relics().size(); ++r) {
        const RelicData& data=installed_relics()[r];
        if(data.price<0 || (data.rarity!=RelicRarity::Common && data.rarity!=RelicRarity::Shop)) {
            continue;
        }
        if(!owned_by_squad(players, r)) {
            relics.push_back(r);
        }
    }
    std::shuffle(relics.begin(), relics.end(), rng);
    relics.resize(std::min(relics.size(), static_cast<std::size_t>(MERCHANT_RELICS)));
    merchant.relics=relics;
    std::vector<std::size_t> potions;
    for(std::size_t p=0; p<installed_potions().size(); ++p) {
        if(installed_potions()[p].price>=0) {
            potions.push_back(p);
        }
    }
    std::shuffle(potions.begin(), potions.end(), rng);
    potions.resize(std::min(potions.size(), static_cast<std::size_t>(MERCHANT_POTIONS)));
    merchant.potions=potions;
    merchant.relic_sold.assign(merchant.relics.size(), false);
    merchant.potion_sold.assign(merchant.potions.size(), false);
    merchant.removed.assign(players.size(), false);
    return merchant;
}

int relic_price(const Merchant& merchant, std::size_t slot) {
    if(slot>=merchant.relics.size()) {
        return -1;
    }
    const int price=installed_relics()[merchant.relics[slot]].price;
    return slot==0 ? std::max(price-FIRST_RELIC_DISCOUNT, 0) : price;
}

int potion_price(const Merchant& merchant, std::size_t slot) {
    if(slot>=merchant.potions.size()) {
        return -1;
    }
    return installed_potions()[merchant.potions[slot]].price;
}

int card_price(Rarity rarity) {
    switch (rarity) {
        case Rarity::Common: return CARD_PRICE_COMMON;
        case Rarity::Uncommon: return CARD_PRICE_UNCOMMON;
        case Rarity::Rare: return CARD_PRICE_RARE;
        default: return 0;
    }
}

ShopResult buy_relic(Merchant& merchant, std::size_t player, std::size_t slot, RunContext& run) {
    if(slot>=merchant.relics.size()) {
        return ShopResult::InvalidSlot;
    }
    if(merchant.relic_sold[slot]) {
        return ShopResult::Sold;
    }
    const int price= relic_price(merchant, slot);
    if(!run.env.coins || *run.env.coins<price) {
        return ShopResult::NotEnoughCoins;
    }
    if(owned_by_squad(run.players, merchant.relics[slot])) {
        return ShopResult::NotAvailable;
    }
    *run.env.coins-=price;
    merchant.relic_sold[slot]=true;
    obtain_relic(player, merchant.relics[slot], run);
    return ShopResult::Ok;
}

ShopResult buy_potion(Merchant& merchant, std::size_t player, std::size_t slot, RunContext& run) {
    if(slot>=merchant.potions.size()) {
        return ShopResult::InvalidSlot;
    }
    if(merchant.potion_sold[slot]) {
        return ShopResult::Sold;
    }
    const int price= potion_price(merchant, slot);
    if(!run.env.coins || *run.env.coins<price)  {
        return ShopResult::NotEnoughCoins;
    }
    Player& buyer=run.players[player];
    if(buyer.potions.size()>=static_cast<std::size_t>(POTION_SLOTS) || has_relic_rule(buyer, EffectKind::NoPotions)) {
        return ShopResult::NoRoom;
    }
    give_potion(buyer, merchant.potions[slot]);
    *run.env.coins-=price;
    merchant.potion_sold[slot]=true;
    return ShopResult::Ok;
}

ShopResult buy_card(std::size_t player, Rarity rarity, RunContext& run, CardId* bought) {
    const int price= card_price(rarity);
    if(price==0) {
        return ShopResult::InvalidSlot;
    }
    if(!run.env.coins || *run.env.coins<price) {
        return ShopResult::NotEnoughCoins;
    }
    CardId card;
    if(!run.pools[player].draw(run.env.rng, rarity, card)) {
        return ShopResult::NotAvailable;
    }
    *run.env.coins-=price;
    if(bought) {
        *bought=card;
    }
    add_card_to_deck(player, CardInstance{card}, run);
    return ShopResult::Ok;
}

ShopResult buy_card_removal(Merchant& merchant, std::size_t player, RunContext& run) {
    if(player>=merchant.removed.size()) {
        return ShopResult::InvalidSlot;
    }
    if(merchant.removed[player]) {
        return ShopResult::AlreadyUsed;
    }
    if(!run.env.coins || *run.env.coins<REMOVE_CARD_PRICE) {
        return ShopResult::NotEnoughCoins;
    }
    if(run.players[player].deck.draw_pile().empty()) {
        return ShopResult::NotAvailable;
    }
    if(remove_cards(player, 1, run)==0) {
        return ShopResult::Cancelled;
    }
    *run.env.coins-=REMOVE_CARD_PRICE;
    merchant.removed[player]=true;
    return ShopResult::Ok;
}