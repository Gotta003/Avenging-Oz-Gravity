//
// Created by gotta-franco on 12/19/26.
//
#include "game/rules/events.hpp"
#include <algorithm>
#include <cstddef>
#include "game/model/game_data.hpp"
#include "game/rules/board.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/amounts.hpp"
#include "game/rules/effects.hpp"
#include "game/model/constants.hpp"
#include "game/rules/rules.hpp"
#include "game/rules/potions.hpp"
#include "game/rules/relics.hpp"

namespace {
    constexpr int MAX_DEPTH=16;
    int depth=0;

    struct DepthGuard {
        DepthGuard() {++depth;}
        ~DepthGuard() {--depth;}
    };

    int index_of(const std::vector<Player>& players, const Player& player) {
        for(std::size_t i=0; i<players.size(); ++i) {
            if(&players[i]==&player) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    bool is_power_trigger(Prefix prefix) {
        switch (prefix) {
            case Prefix::OnExhaust:
            case Prefix::StartOfTurn:
            case Prefix::EndOfTurn:
            case Prefix::OnStatusDraw:
            case Prefix::OnCurseDraw:
            case Prefix::OnBlockGain:
                return true;
            default:
                return false;
        }
    }

    int pick_target(const Effect& effect, const Player& owner, int owner_index, const std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        switch (effect.target) {
            case Target::AnyPlayer:
                return owner_index;
            case Target::AnyRow: {
                std::vector<int> rows;
                for (std::size_t row = 0; row < players.size(); ++row) {
                    for (const Enemy &enemy: enemies) {
                        if (is_active(enemy) && in_row(enemy, row)) {
                            rows.push_back(static_cast<int>(row));
                            break;
                        }
                    }
                }
                if (rows.empty()) {
                    return -1;
                }
                if (rows.size() == 1) {
                    return rows.front();
                }
                if (env.choose_row) {
                    const int answer = env.choose_row(owner);
                    if (std::find(rows.begin(), rows.end(), answer) != rows.end()) {
                        return answer;
                    }
                }
                return std::find(rows.begin(), rows.end(), owner_index)!=rows.end() ? owner_index : rows.front();
            }
            case Target::SingleEnemy: {
                std::vector<int> living;
                for(std::size_t i=0; i<enemies.size(); ++i) {
                    if(is_active(enemies[i])) {
                        living.push_back(static_cast<int>(i));
                    }
                }
                if(living.empty()) {
                    return -1;
                }
                if(living.size()==1) {
                    return living.front();
                }
                if(env.choose_enemy) {
                    const int answer=env.choose_enemy(owner);
                    if(std::find(living.begin(), living.end(), answer)!=living.end()) {
                        return answer;
                    }
                }
                return living.front();
            }
            default:
                return -1;
        }
    }

    void run_trigger_effect(const Effect& stored, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
        if(depth>=MAX_DEPTH || owner.combatant.hp<=0) {
            return;
        }
        DepthGuard guard;
        Effect effect=stored;
        effect.prefix=Prefix::None;
        int target=-1;
        if(needs_target_choice(effect.target)) {
            target=pick_target(effect, owner, index_of(players, owner), players, enemies, env);
            if(target<0) {
                return;
            }
        }
        apply_effects({effect}, owner.combatant, players, enemies, target, env);
    }

    bool granted_by_intent(const EnemyData& data, const std::string& name) {
        auto in_intent=[&](const Intent& intent) {
            for(const Effect& effect : intent.effects) {
                if(effect.kind==EffectKind::GainAbility && effect.text==name) {
                    return true;
                }
            }
            return false;
        };
        for(const EnemyMode& mode : data.modes) {
            for(const CycleStep& step : mode.steps) {
                if(in_intent(step.intent)) {
                    return true;
                }
            }
            for(const std::vector<Intent>& layout: mode.layouts) {
                for(const Intent& intent : layout) {
                    if(in_intent(intent)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    const std::vector<EffectList>& passives_of(const Enemy& enemy) {
        static const std::vector<EffectList> kEmpty{};
        if(enemy.id.empty()) {
            return kEmpty;
        }
        const EnemyData& data=enemy_data(enemy.id);
        const EnemyMode& mode=data.modes[std::min(enemy.mode, data.modes.size()-1)];
        if(!mode.passive_name.empty() && granted_by_intent(data, mode.passive_name) && std::find(enemy.abilities.begin(), enemy.abilities.end(), mode.passive_name)==enemy.abilities.end()) {
            return kEmpty;
        }
        return mode.passives;
    }

    bool has_prefix(const EffectList& list, Prefix prefix) {
        return !list.empty() && list.front().prefix==prefix;
    }

    EffectList without_prefix(EffectList list) {
        for(Effect& effect : list) {
            effect.prefix=Prefix::None;
        }
        return list;
    }
} //namespace

void exhaust_card(Player& owner, const CardInstance& card, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    owner.deck.exhaust(card);
    for(const Effect& effect : card_effects(card)) {
        if(effect.prefix==Prefix::OnExhaust) {
            run_trigger_effect(effect, owner, players, enemies, env);
        }
    }
    fire_event(Prefix::OnExhaust, owner, players, enemies, env);
}

void draw_cards(Player& owner, int count, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    const int shuffles=owner.deck.shuffles();
    const std::vector<CardInstance> drawn=owner.deck.draw(count, env.rng);
    if(owner.deck.shuffles()>shuffles) {
        fire_relics(RelicEvent::OnPileShuffle, owner, players, enemies, env);
    }
    for(const CardInstance& card : drawn) {
        const CardType type= get_card_def(card.id).type;
        if(type==CardType::Status) {
            fire_event(Prefix::OnStatusDraw, owner, players, enemies, env);
        }
        if(type==CardType::Curse) {
            fire_event(Prefix::OnCurseDraw, owner, players, enemies, env);
            fire_relics(RelicEvent::OnCurseDraw, owner, players, enemies, env);
        }
    }
}

void run_owner_effect(const Effect& effect, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    run_trigger_effect(effect, owner, players, enemies, env);
}

void fire_event(Prefix event, Player& owner, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    if(owner.combatant.hp<=0) {
        return;
    }
    std::vector<Trigger> due;
    for(const Trigger& trigger : owner.triggers) {
        if(trigger.effect.prefix==event) {
            due.push_back(trigger);
        }
    }
    owner.triggers.erase(std::remove_if(owner.triggers.begin(), owner.triggers.end(), [event](const Trigger& t){
        return t.once && t.effect.prefix==event;
    }), owner.triggers.end());
    for(const Trigger& trigger : due) {
        run_trigger_effect(trigger.effect, owner, players, enemies, env);
    }
}

bool card_resolved(Player& owner, const CardInstance& card) {
    const bool power= get_card_def(card.id).type==CardType::Power;
    for(const Effect& effect : card_effects(card)) {
        if(power && is_power_trigger(effect.prefix)) {
            owner.triggers.push_back(Trigger{effect, false});
        }
        if(!power && effect.prefix==Prefix::EndOfTurn) {
            owner.triggers.push_back(Trigger{effect, true});
        }
    }
    if(power) {
        owner.deck.add_to_play(card);
    }
    return power;
}

void collect_hand_end_effects(Player& owner) {
    for(const CardInstance& card : owner.deck.hand()) {
        const CardType type= get_card_def(card.id).type;
        if(type!=CardType::Status && type!=CardType::Curse) {
            continue;
        }
        for(const Effect& effect : card_effects(card)) {
            if(effect.prefix==Prefix::EndOfTurn) {
                owner.triggers.push_back(Trigger{effect, true});
            }
        }
    }
}

void end_of_round(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    for(Player& player : players) {
        fire_event(Prefix::EndOfTurn, player, players, enemies, env);
        fire_relics(RelicEvent::EndOfTurn, player, players, enemies, env);
    }
    process_deaths(players, enemies, env);
}

void after_player_attack_hit(Enemy& enemy, int hp_before, Player& attacker, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    if(enemy.combatant.hp>=hp_before || enemy.combatant.hp<=0) {
        return;
    }
    for(const EffectList& passive : passives_of(enemy)) {
        if(has_prefix(passive, Prefix::OnFirstAttackHpLoss)) {
            if(enemy.first_hit_used) {
                continue;
            }
            enemy.first_hit_used=true;
        }
        else if (!has_prefix(passive, Prefix::OnAttackHpLoss)) {
            continue;
        }
        apply_effects(without_prefix(passive), enemy.combatant, players, enemies, -1, env);
    }
}

void after_card_played(Player& actor, CardType type, std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    if(type==CardType::Power) {
        fire_relics(RelicEvent::OnPowerPlay, actor, players, enemies, env);
    }
    if(type==CardType::Attack) {
        fire_event(Prefix::AfterAttack, actor, players, enemies, env);
    }
    const Prefix wanted=type==CardType::Skill ? Prefix::OnSkillPlay : type==CardType::Attack ? Prefix::OnAttackPlay : Prefix::None;
    if(wanted==Prefix::None) {
        return;
    }
    const int actor_index= index_of(players, actor);
    for(std::size_t i=0; i<enemies.size(); ++i) {
        if(!is_active(enemies[i])) {
            continue;
        }
        for(const EffectList& passive : passives_of(enemies[i])) {
            if(!has_prefix(passive, wanted)) {
                continue;
            }
            Combatant& source=enemies[i].combatant;
            apply_effects(without_prefix(passive), source, players, enemies, actor_index, env);
        }
    }
}

bool start_of_turn_shift(Enemy& enemy) {
    if(!enemy.acted) {
        return false;
    }
    bool skip=false;
    for(const EffectList& passive : passives_of(enemy)) {
        if(!has_prefix(passive, Prefix::NoBlockAtStartTurn) || enemy.combatant.block>0) {
            continue;
        }
        for(const Effect& effect : passive) {
            if(effect.kind==EffectKind::EndTurn) {
                skip=true;
            }
            else if(effect.kind==EffectKind::SetMode) {
                const EnemyData& data= enemy_data(enemy.id);
                for(std::size_t i=0; i<data.modes.size(); ++i) {
                    if (data.modes[i].name==effect.text) {
                        enemy.mode=i;
                        enemy.step=0;
                    }
                }
            }
        }
        break;
    }
    return skip;
}

void process_deaths(std::vector<Player>& players, std::vector<Enemy>& enemies, const Env& env) {
    enforce_hp_caps(players);
    save_fallen_players(players, enemies, env);
    for(std::size_t i=0; i<enemies.size(); ++i) {
        if(enemies[i].combatant.hp>0 || enemies[i].left || enemies[i].death_handled || enemies[i].id.empty()) {
            continue;
        }
        enemies[i].death_handled=true;
        const Enemy dead=enemies[i];
        const int victim= target_player_for(dead, players);
        for(const EffectList& passive : passives_of(dead)) {
            if(!has_prefix(passive, Prefix::OnDeath)) {
                continue;
            }
            for(const Effect& effect : without_prefix(passive)) {
                if(effect.kind==EffectKind::Recruit) {
                    const EnemyData& data= enemy_data(dead.id);
                    const std::size_t rows=data.recruits_area ? players.size() : 1;
                    for(std::size_t row=0; row<rows; ++row) {
                        for(const std::string& id : data.recruits) {
                            Enemy recruit= spawn_enemy(enemy_data(id), static_cast<int>(players.size()), env.rng);
                            recruit.row=data.recruits_area ? row : dead.row;
                            enemies.push_back(recruit);
                        }
                    }
                }
                else {
                    Combatant source=dead.combatant;
                    apply_effects({effect}, source, players, enemies, victim, env);
                }
            }
        }
    }
}