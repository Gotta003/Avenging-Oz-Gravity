#include "game/rules/deck_ops.hpp"
#include <algorithm>
#include <random>
#include "game/model/game_data.hpp"

namespace {
    std::size_t index_of(const RunContext& run, const Player& player) {
        return static_cast<std::size_t>(&player-run.players.data());
    }

    std::vector<std::size_t> all_cards(const Player& player) {
        std::vector<std::size_t> indexes;
        for(std::size_t i=0; i<player.deck.draw_pile().size(); ++i) {
            indexes.push_back(i);
        }
        return indexes;
    }

    std::vector<std::size_t> pick_cards(const Player& player, std::size_t count, const std::vector<std::size_t>& candidates, const Env& env) {
        count=std::min(count, candidates.size());
        std::vector<std::size_t> picked;
        if(env.choose_deck_cards) {
            for(std::size_t index : env.choose_deck_cards(player, count, candidates)) {
                if(picked.size()<count && std::find(candidates.begin(), candidates.end(), index)!=candidates.end() && std::find(picked.begin(), picked.end(), index)==picked.end()) {
                    picked.push_back(index);
                }
            }
            return picked;
        }
        picked.assign(candidates.begin(), candidates.begin()+static_cast<std::ptrdiff_t>(count));
        return picked;
    }
} //namespace

bool can_upgrade(const CardInstance& card) {
    if(card.upgraded) {
        return false;
    }
    const CardType type= get_card_def(card.id).type;
    return type==CardType::Attack || type==CardType::Skill || type==CardType::Power;
}

std::vector<std::size_t> upgrade_candidates(const Player& player, const std::string& filter) {
    std::vector<std::size_t> found;
    const std::vector<CardInstance>& cards=player.deck.draw_pile();
    for(std::size_t i=0; i<cards.size(); ++i) {
        if(!can_upgrade(cards[i])) {
            continue;
        }
        const CardDef& def= get_card_def(cards[i].id);
        if(filter=="Defend" && cards[i].id!=CardId::Defend) {
            continue;
        }
        if(filter=="Strike" && cards[i].id!=CardId::Strike) {
            continue;
        }
        if(filter=="Attack" && def.type!=CardType::Attack) {
            continue;
        }
        if(filter=="Skill" && def.type!=CardType::Skill) {
            continue;
        }
        found.push_back(i);
    }
    return found;
}

bool upgrade_card(Player& player, std::size_t index, const Env& env) {
    if(index>=player.deck.draw_pile().size()) {
        return false;
    }
    CardInstance card=player.deck.draw_pile()[index];
    if(!can_upgrade(card)) {
        return false;
    }
    card.upgraded=true;
    const std::size_t options= get_card_def(card.id).upgraded.alternatives.size();
    card.alt=0;
    if(options>1 && env.choose_option) {
        const std::size_t answer=env.choose_option(player, options);
        if(answer<options) {
            card.alt=answer;
        }
    }
    player.deck.set_card(index, card);
    return true;
}

std::size_t add_card_to_deck(std::size_t player, const CardInstance& card, RunContext& run) {
    Player& owner=run.players[player];
    owner.deck.add_card(card);
    const std::size_t index=owner.deck.draw_pile().size()-1;
    const CardType type= get_card_def(card.id).type;
    RelicContext context;
    context.added_index=static_cast<int>(index);
    context.run=&run;
    std::vector<Enemy> no_enemies;
    if(type==CardType::Attack) {
        fire_relics(RelicEvent::OnAttackAdded, owner, run.players, no_enemies, run.env, context);
    }
    if(type==CardType::Skill) {
        fire_relics(RelicEvent::OnSkillAdded, owner, run.players, no_enemies, run.env, context);
    }
    return index;
}

int gain_curses(std::size_t player, int count, RunContext& run) {
    if(has_relic_rule(run.players[player], EffectKind::NoCurses)) {
        return 0;
    }
    std::vector<CardId> curses;
    for(const CardDef& def : installed_card_defs()) {
        if(def.type==CardType::Curse) {
            curses.push_back(def.id);
        }
    }
    if(curses.empty()) {
        return 0;
    }
    int gained=0;
    for(int i=0; i<count; ++i) {
        const CardId curse=curses[std::uniform_int_distribution<std::size_t>(0, curses.size()-1)(run.env.rng)];
        add_card_to_deck(player, CardInstance{curse}, run);
        ++gained;
    }
    return gained;
}

int remove_cards(std::size_t player, int count, RunContext& run) {
    Player& owner=run.players[player];
    std::vector<std::size_t> picked=pick_cards(owner, static_cast<std::size_t>(std::max(count, 0)), all_cards(owner), run.env);
    std::sort(picked.rbegin(), picked.rend());
    for(std::size_t index : picked) {
        owner.deck.remove_card(index);
    }
    return static_cast<int>(picked.size());
}

int transform_cards(std::size_t player, int count, RunContext& run) {
    Player& owner=run.players[player];
    const std::vector<std::size_t> picked= pick_cards(owner, static_cast<std::size_t>(std::max(count, 0)), all_cards(owner), run.env);
    int changed=0;
    for(std::size_t index : picked) {
        CardId replacement;
        if(!run.pools[player].random_card(run.env.rng, owner.deck.draw_pile()[index].id, replacement)) {
            continue;
        }
        owner.deck.set_card(index, CardInstance{replacement});
        ++changed;
    }
    return changed;
}

bool card_reward(std::size_t player, bool rare_only, std::size_t choices, RunContext& run) {
    Player& owner=run.players[player];
    const std::vector<CardId> offers=run.pools[player].offer(run.env.rng, rare_only, choices);
    if(offers.empty()) {
        return false;
    }
    int answer=0;
    if(run.env.choose_reward_card) {
        answer=run.env.choose_reward_card(owner, offers);
    }
    if(answer<0 || static_cast<std::size_t>(answer)>=offers.size()) {
        return false;
    }
    run.pools[player].take(offers[static_cast<std::size_t>(answer)]);
    add_card_to_deck(player, CardInstance{offers[static_cast<std::size_t>(answer)]}, run);
    return true;
}

bool obtain_relic(std::size_t player, std::size_t relic, RunContext& run) {
    Player& owner=run.players[player];
    if(!give_relic(owner, relic)) {
        return false;
    }
    RelicContext context;
    context.only_slot=owner.relics.size()-1;
    context.run=&run;
    std::vector<Enemy> no_enemies;
    fire_relics(RelicEvent::OnObtain, owner, run.players, no_enemies, run.env, context);
    return true;
}

int obtain_random_relics(std::size_t player, int count, RunContext& run) {
    int given=0;
    for(int i=0; i<count; ++i) {
        std::vector<std::size_t> pool;
        for(std::size_t r=0; r<installed_relics().size(); ++r) {
            if(installed_relics()[r].rarity!=RelicRarity::Common) {
                continue;
            }
            bool taken=false;
            for(const Player& other : run.players) {
                taken=taken || owns_relic(other, r);
            }
            if(!taken) {
                pool.push_back(r);
            }
        }
        if(pool.empty()) {
            break;
        }
        if(obtain_relic(player, pool[std::uniform_int_distribution<std::size_t>(0, pool.size()-1)(run.env.rng)], run)) {
            ++given;
        }
    }
    return given;
}

void run_deck_effect(const Effect& effect, Player& owner, std::size_t slot, const RelicContext& context, RunContext& run) {
    (void)slot;
    const std::size_t player=index_of(run, owner);
    if(player>=run.players.size()) {
        return;
    }
    const int amount=effect.amount.value();
    const int repeat=std::max(effect.repeat.value(), 1);
    switch (effect.kind) {
        case EffectKind::Upgrade: {
            if(effect.text=="Added") {
                if(context.added_index>=0) {
                    upgrade_card(owner, static_cast<std::size_t>(context.added_index), run.env);
                }
                return;
            }
            const std::vector<std::size_t> candidates= upgrade_candidates(owner, effect.text);
            std::vector<std::size_t> picked= pick_cards(owner, static_cast<std::size_t>(std::max(amount, 1)), candidates, run.env);
            for(std::size_t index : picked) {
                upgrade_card(owner, index, run.env);
            }
            return;
        }
        case EffectKind::RemoveCard:
            remove_cards(player, amount*repeat, run);
            return;
        case EffectKind::Transform:
            transform_cards(player, amount*repeat, run);
            return;
        case EffectKind::CardReward:
            for(int i=0; i<repeat; ++i) {
                card_reward(player, false, OFFER_SIZE, run);
            }
            return;
        case EffectKind::RareCardReward:
            for(int i=0; i<repeat; ++i) {
                card_reward(player, true, static_cast<std::size_t>(std::max(amount, 1)), run);
            }
            return;
        case EffectKind::ObtainRelic:
            obtain_random_relics(player, amount*repeat, run);
            return;
        case EffectKind::GainCurse:
            gain_curses(player, amount*repeat, run);
            return;
        default:
            return;
    }
}