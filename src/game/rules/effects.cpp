//
// Created by gotta-franco on 12/4/26.
//
#include <algorithm>
#include <functional>
#include <utility>
#include <string>
#include "game/rules/amounts.hpp"
#include "game/rules/effects.hpp"
#include "game/model/constants.hpp"
#include "game/model/game_data.hpp"
#include "game/rules/rules.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/events.hpp"
#include "game/rules/board.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/potions.hpp"
#include "game/rules/relics.hpp"

void apply_effect(const Effect& effect, Combatant& source, const std::vector<Combatant*>& targets, bool use_strength) {
    if (effect.kind==EffectKind::Hits) {
        if (targets.empty()) {
            return;
        }
        const bool was_weak=source.weak>0;
        for (Combatant* target : targets) {
            resolve_attack(source, *target, effect.amount.value(), use_strength);
        }
        if (was_weak) {
            --source.weak;
        }
        return;
    }
    for (Combatant* target: targets) {
        switch (effect.kind) {
            case EffectKind::Hits:
                break;
            case EffectKind::Damage:
                take_damage(*target, effect.amount.value());
                break;
            case EffectKind::GainBlock:
                gain_block(*target, effect.amount.value());
                break;
            case EffectKind::ApplyVulnerable:
                apply_vulnerable(*target, effect.amount.value());
                break;
            case EffectKind::ApplyWeak:
                apply_weak(*target, effect.amount.value());
                break;
            case EffectKind::LoseHP:
                lose_hp(*target, effect.amount.value());
                break;
            case EffectKind::GainStrength:
                gain_strength(*target, effect.amount.value());
                break;
            case EffectKind::LoseStrength:
                lose_strength(*target, effect.amount.value());
                break;
            case EffectKind::DoubleBlock:
                double_block(*target);
                break;
            case EffectKind::DoubleStrength:
                double_strength(*target);
                break;
            case EffectKind::RemoveWeak:
                target->weak=0;
                break;
            case EffectKind::RemoveVulnerable:
                target->vulnerable=0;
                break;
            case EffectKind::GainHP:
                if (target->hp>0) {
                    target->hp=std::min(target->hp+effect.amount.value(), target->max_hp);
                }
                break;
            case EffectKind::SetHP:
                target->hp=std::min(effect.amount.value(), target->max_hp);
                break;
            case EffectKind::MaxBlock:
                break;
            case EffectKind::GainEnergy:
            case EffectKind::Draw:
            case EffectKind::BlockDraw:
            case EffectKind::RetainBlock:
            case EffectKind::AddToDrawTop:
            case EffectKind::Exhaust:
            case EffectKind::ExhaustHand:
            case EffectKind::PickFromExhaust:
            case EffectKind::PickFromDiscardToTop:
            case EffectKind::FromHandToTop:
            case EffectKind::DrawPlayNoCost:
                break;
            case EffectKind::AttackReplay:
            case EffectKind::SkillReplay:
            case EffectKind::GainPotion:
            case EffectKind::ChangeDie:
            case EffectKind::MaxHPLoss:
            case EffectKind::PickDiscardToHand:
            case EffectKind::ExhaustUpTo:
            case EffectKind::Modify:
            case EffectKind::Cost:
            case EffectKind::AddToDiscardTop:
            case EffectKind::Summon:
            case EffectKind::Recruit:
            case EffectKind::GainAbility:
            case EffectKind::LoseCoin:
            case EffectKind::Leave:
            case EffectKind::EndCombat:
            case EffectKind::EndTurn:
            case EffectKind::SetMode:
            case EffectKind::Text:
            case EffectKind::Area:
            case EffectKind::ActLast:
                break;  // TODO
        }
    }
}

namespace {
    Player* player_of(const Combatant* combatant, std::vector<Player>& players) {
        for (Player& player : players) {
            if (&player.combatant==combatant) {
                return &player;
            }
        }
        return nullptr;
    }

    bool acts_on_cards_or_energy(EffectKind kind) {
        switch (kind) {
            case EffectKind::GainEnergy:
            case EffectKind::Draw:
            case EffectKind::BlockDraw:
            case EffectKind::AddToDrawTop:
            case EffectKind::AddToDiscardTop:
            case EffectKind::Exhaust:
            case EffectKind::ExhaustHand:
            case EffectKind::PickFromExhaust:
            case EffectKind::PickFromDiscardToTop:
            case EffectKind::FromHandToTop:
            case EffectKind::RetainBlock:
            case EffectKind::AttackReplay:
            case EffectKind::SkillReplay:
            case EffectKind::GainPotion:
            case EffectKind::ChangeDie:
            case EffectKind::MaxHPLoss:
            case EffectKind::PickDiscardToHand:
            case EffectKind::ExhaustUpTo:
            case EffectKind::Modify:
                return true;
            default:
                return false;
        }
    }

    int exhaust_hand_cards(Player& player, std::vector<std::size_t> indexes, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        std::sort(indexes.begin(), indexes.end());
        std::vector<CardInstance> cards;
        for (auto it=indexes.rbegin(); it!=indexes.rend(); ++it) {
            cards.push_back(player.deck.take_from_hand(*it));
        }
        for (auto it=cards.rbegin(); it!=cards.rend(); ++it) {
            exhaust_card(player, *it, players, enemies, env);
        }
        return static_cast<int>(cards.size());
    }

    int exhaust_chosen(Player& player, int amount, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        const std::size_t hand_size=player.deck.hand().size();
        const std::size_t count=std::min(static_cast<std::size_t>(std::max(amount, 0)), hand_size);
        if (count==0) {
            return 0;
        }
        std::vector<std::size_t> indexes;
        if (count==hand_size) {
            for (std::size_t i=0; i<hand_size; ++i) {
                indexes.push_back(i);
            }
        }
        else {
            indexes=env.choose_cards(player, count);
            std::vector<std::size_t> sorted=indexes;
            std::sort(sorted.begin(), sorted.end());
            const bool valid=sorted.size()==count && sorted.back()<hand_size && std::adjacent_find(sorted.begin(), sorted.end())==sorted.end();
            if (!valid) {
                indexes.clear();
                for (std::size_t i=0; i<count; i++) {
                    indexes.push_back(i);
                }
            }
        }
        return exhaust_hand_cards(player, indexes, players, enemies, env);
    }

    int exhaust_whole_hand(Player& player, const std::string& filter, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        std::vector<std::size_t> indexes;
        const std::vector<CardInstance>& hand=player.deck.hand();
        for (std::size_t i=0; i<hand.size(); ++i) {
            if (filter.empty() || get_card_def(hand[i].id).type!=CardType::Attack) {
                indexes.push_back(i);
            }
        }
        return exhaust_hand_cards(player, indexes, players, enemies, env);
    }

    std::size_t choose_in_pile(const Player& player, Pile pile, std::size_t size, const Env& env) {
        if(size<=1 || !env.choose_pile_card) {
            return size-1;
        }
        const std::size_t index=env.choose_pile_card(player, pile);
        return index<size ? index : size-1;
    }

    void hand_to_top(Player& player, int amount, const Env& env) {
        const std::size_t hand_size=player.deck.hand().size();
        const std::size_t count=std::min(static_cast<std::size_t>(std::max(amount, 0)), hand_size);
        if(count==0) {
            return;
        }
        std::vector<std::size_t> chosen;
        if(count==hand_size) {
            for(std::size_t i=0; i<hand_size; ++i) {
                chosen.push_back(i);
            }
        }
        else {
            chosen=env.choose_cards ? env.choose_cards(player, count) : choose_first_cards(player, count);
            std::vector<std::size_t> sorted=chosen;
            std::sort(sorted.begin(), sorted.end());
            const bool valid=chosen.size()==count && sorted.back()<hand_size && std::adjacent_find(sorted.begin(), sorted.end())==sorted.end();
            if(!valid) {
                chosen=choose_first_cards(player, count);
            }
        }
        std::vector<std::size_t> descending=chosen;
        std::sort(descending.begin(), descending.end(), std::greater<std::size_t>());
        std::vector<std::pair<std::size_t, CardInstance>> taken;
        for(std::size_t index : descending) {
            taken.emplace_back(index, player.deck.take_from_hand(index));
        }
        for(auto it=chosen.rbegin(); it!=chosen.rend(); ++it) {
            for(const auto& entry : taken) {
                if(entry.first==*it) {
                    player.deck.add_to_draw_top(entry.second);
                }
            }
        }
    }

    void apply_player_effect(const Effect& effect, Player& player, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env, int& exhausted) {
        const int amount=effect.amount.value();
        switch (effect.kind) {
            case EffectKind::GainEnergy:
                player.energy=std::min(player.energy+amount, MAX_ENERGY);
                break;
            case EffectKind::Draw:
                if (!player.draw_blocked) {
                    draw_cards(player, amount, players, enemies, env);
                }
                break;
            case EffectKind::BlockDraw:
                player.draw_blocked=true;
                break;
            case EffectKind::AddToDrawTop:
                for (int i=0; i<amount; ++i) {
                    player.deck.add_to_draw_top(CardInstance{card_id(effect.text)});
                }
                break;
            case EffectKind::AddToDiscardTop:
                for (int i=0; i<amount; ++i) {
                    player.deck.add_to_discard(CardInstance{card_id(effect.text)});
                }
                break;
            case EffectKind::Exhaust:
                exhausted+=exhaust_chosen(player, amount, players, enemies, env);
                break;
            case EffectKind::ExhaustHand:
                exhausted+=exhaust_whole_hand(player, effect.text, players, enemies, env);
                break;
            case EffectKind::PickFromDiscardToTop: {
                const std::size_t size=player.deck.discard_pile().size();
                if(size==0) {
                    break;
                }
                player.deck.add_to_draw_top(player.deck.take_from_discard(choose_in_pile(player, Pile::Discard, size, env)));
                break;
            }
            case EffectKind::PickFromExhaust: {
                const std::size_t size=player.deck.exhaust_pile().size();
                if(size==0) {
                    break;
                }
                player.deck.add_to_hand(player.deck.take_from_exhaust(choose_in_pile(player, Pile::Exhaust, size, env)));
                break;
            }
            case EffectKind::FromHandToTop:
                hand_to_top(player, amount, env);
                break;
            case EffectKind::RetainBlock:
                player.retain_block=true;
                break;
            case EffectKind::AttackReplay:
                player.replay_attack=true;
                break;
            case EffectKind::SkillReplay:
                player.replay_skill=true;
                break;
            case EffectKind::GainPotion:
                for(int i=0; i<amount; ++i) {
                    give_random_potion(player, env.rng);
                }
                break;
            case EffectKind::ChangeDie:
                if(env.die) {
                    reroll_die(enemies, env);
                }
                else {
                    choose_intents(enemies, env.rng);
                }
                break;
            case EffectKind::MaxHPLoss: {
                const int loss=std::min(amount, std::max(player.combatant.max_hp-1, 0));
                player.combatant.max_hp-=loss;
                player.max_hp_lost+=loss;
                player.combatant.hp=std::min(player.combatant.hp, player.combatant.max_hp);
                break;
            }
            case EffectKind::PickDiscardToHand: {
                const std::size_t size=player.deck.discard_pile().size();
                if(size==0) {
                    break;
                }
                CardInstance card=player.deck.take_from_discard(choose_in_pile(player, Pile::Discard, size, env));
                card.free=(effect.text=="Cost0");
                player.deck.add_to_hand(card);
                break;
            }
            case EffectKind::ExhaustUpTo: {
                const std::size_t hand_size=player.deck.hand().size();
                const std::size_t most=std::min(static_cast<std::size_t>(std::max(amount, 0)), hand_size);
                std::vector<std::size_t> chosen;
                if(env.choose_up_to_cards) {
                    chosen=env.choose_up_to_cards(player, most);
                    std::vector<std::size_t> sorted=chosen;
                    std::sort(sorted.begin(), sorted.end());
                    const bool valid=chosen.size()<=most && (sorted.empty() || sorted.back()<hand_size) && std::adjacent_find(sorted.begin(), sorted.end())==sorted.end();
                    if(!valid) {
                        chosen.clear();
                    }
                }
                else {
                    for(std::size_t i=0; i<most; ++i) {
                        chosen.push_back(i);
                    }
                }
                exhausted+= exhaust_hand_cards(player, chosen, players, enemies, env);
                break;
            }
            case EffectKind::Modify:
                if(effect.text.rfind("Skill:", 0)==0) {
                    player.corruption=true;
                }
                break;
            default:
                break;
        }
    }

    bool runs_now(const Effect& effect, const Combatant& source, bool killed) {
        switch(effect.prefix) {
            case Prefix::None: return true;
            case Prefix::IfKill: return killed;
            case Prefix::IfLostHP: return source.lost_hp;
            default: return false;
        }
    }

} //namespace

static void play_top_card_free(Player& player, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    CardInstance card;
    const int shuffles=player.deck.shuffles();
    if(!player.deck.take_top_card(env.rng, card)) {
        return;
    }
    if(player.deck.shuffles()>shuffles) {
        fire_relics(RelicEvent::OnPileShuffle, player, players, enemies, env);
    }
    const CardDef& def=get_card_def(card.id);
    const CardVariant& variant=get_variant(card);
    int target=-1;
    for(const Effect& effect : variant.effects) {
        if(!needs_target_choice(effect.target)) {
            continue;
        }
        if(effect.target==Target::AnyPlayer) {
            for(std::size_t i=0; i<players.size(); ++i) {
                if(&players[i]==&player) {
                    target=static_cast<int>(i);
                }
            }
        }
        else {
            for(std::size_t i=0; i<enemies.size(); ++i) {
                if(enemies[i].combatant.hp>0) {
                    target=static_cast<int>(i);
                    break;
                }
            }
        }
        break;
    }
    if(!def.keywords.unplayable) {
        apply_effects(variant.effects, player.combatant, players, enemies, target, env);
    }
    card_resolved(player, card);   // a Power stays in play
    if(def.type!=CardType::Power) {
        exhaust_card(player, card, players, enemies, env);
    }
    after_card_played(player, def.type, players, enemies, env);
}

void apply_effects(
        const std::vector<Effect>& effects,
        Combatant& source,
        std::vector<Player>& players,
        std::vector<Enemy>& enemies,
        int chosen_index,
        const Env& env,
        int x
) {
    AmountContext context;
    context.player= player_of(&source, players);
    context.source=&source;
    context.players=static_cast<int>(players.size());
    context.x=x;
    bool killed=false;
    for (const Effect& effect : effects) {
        if(effect.kind==EffectKind::Cost) {
            continue;
        }
        if(!runs_now(effect, source, killed)) {
            continue;
        }
        if(effect.kind==EffectKind::GainAbility) {
            for(Enemy& enemy : enemies) {
                if(&enemy.combatant==&source && std::find(enemy.abilities.begin(), enemy.abilities.end(), effect.text)==enemy.abilities.end()) {
                    enemy.abilities.push_back(effect.text);
                }
            }
            continue;
        }
        if(effect.kind==EffectKind::LoseCoin) {
            if(env.coins) {
                *env.coins=std::max(0, *env.coins- evaluate(effect.amount, context));
            }
            continue;
        }
        if(effect.kind==EffectKind::Damage && effect.target==Target::Attackers) {
            if(Player* owner=player_of(&source, players)) {
                AmountContext per_hit=context;
                per_hit.hits=1;
                owner->reflect=evaluate(effect.amount, per_hit);
            }
            continue;
        }
        const int repeat=evaluate(effect.repeat, context);
        for(int turn=0; turn<repeat; ++turn) {
            std::vector<Combatant*> targets=resolve_targets(effect.target, source, players, enemies, chosen_index);
            if(effect.target==Target::EnemyId) {
                for(Enemy& enemy : enemies) {
                    if(is_active(enemy) && enemy.id==effect.target_id) {
                        targets.push_back(&enemy.combatant);
                    }
                }
            }
            Effect now=effect;
            now.amount=Amount(evaluate(effect.amount, context));
            now.repeat=1;
            if(effect.kind==EffectKind::DrawPlayNoCost) {
                if(Player* player=player_of(&source, players)) {
                    play_top_card_free(*player, players, enemies, env);
                }
            }
            else if(acts_on_cards_or_energy(effect.kind)) {
                for(Combatant* target : targets) {
                    if(Player* player=player_of(target, players)) {
                        apply_player_effect(now, *player, players, enemies, env, context.exhausted);
                    }
                }
            }
            else {
                Player* attacker= player_of(&source, players);
                std::vector<int> hp_before;
                if(effect.kind==EffectKind::Hits && attacker) {
                    for(const Combatant* target : targets) {
                        hp_before.push_back(target->hp);
                    }
                }
                std::vector<std::pair<Player*, int>> watched;
                if(effect.kind==EffectKind::Hits || effect.kind==EffectKind::Damage || effect.kind==EffectKind::LoseHP) {
                    for(Combatant* target : targets) {
                        if(Player* victim=player_of(target, players)) {
                            watched.emplace_back(victim, victim->combatant.hp);
                        }
                    }
                }
                apply_effect(now, source, targets, !uses_strength(effect.amount));
                for(const auto& entry : watched) {
                    if(entry.first->combatant.hp<entry.second) {
                        fire_relics(RelicEvent::OnHPLoss, *entry.first, players, enemies, env);
                    }
                }
                if(effect.kind==EffectKind::Hits) {
                    for(const Combatant* target : targets) {
                        if(target->hp<=0) {
                            killed=true;
                        }
                    }
                    if(attacker) {
                        for(std::size_t t=0; t<targets.size(); ++t) {
                            for(Enemy& enemy : enemies) {
                                if(&enemy.combatant==targets[t]) {
                                    after_player_attack_hit(enemy, hp_before[t], *attacker, players, enemies, env);
                                }
                            }
                        }
                    }
                    else {
                        for(Combatant* target : targets) {
                            Player* victim= player_of(target, players);
                            if(victim && victim->reflect>0) {
                                take_damage(source, victim->reflect*now.amount.value());
                            }
                        }
                    }
                }
                if(effect.kind==EffectKind::GainBlock && now.amount.value()>0) {   // Juggernaut
                    for(Combatant* target : targets) {
                        if(Player* gainer= player_of(target, players)) {
                            fire_event(Prefix::OnBlockGain, *gainer, players, enemies, env);
                        }
                    }
                }
            }
        }
    }
}