//
// Created by gotta-franco on 12/19/26.
//
#include "game/rules/board.hpp"
#include <algorithm>
#include "game/model/game_data.hpp"
#include "game/rules/intent.hpp"

bool in_row(const Enemy& enemy, std::size_t row) {
    return enemy.boss || enemy.row==row;
}

int target_player_for(const Enemy& enemy, const std::vector<Player>& players) {
    const std::size_t count=players.size();
    for(std::size_t step=0; step<count; ++step) {
        const std::size_t index=(enemy.row+step)%count;
        if(players[index].combatant.hp>0) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

std::vector<Enemy> place_enemies(const std::vector<std::string>& ids, int player_count, std::mt19937& rng) {
    const std::size_t rows=static_cast<std::size_t>(std::max(player_count, 1));
    std::vector<Enemy> enemies;
    for(std::size_t i=0; i<ids.size(); ++i) {
        const EnemyData& data= enemy_data(ids[i]);
        Enemy enemy= spawn_enemy(data, player_count, rng);
        enemy.row=i%rows;
        enemies.push_back(enemy);
        if(!data.recruits_area || data.recruits.empty() || data.type==EnemyType::Boss) {
            continue;
        }

        //Sentries
        std::size_t next=0;
        for(std::size_t row=0; row<rows; ++row) {
            std::ptrdiff_t present=std::count_if(enemies.begin(), enemies.end(), [&](const Enemy& e) {return e.row==row && !e.boss;});
            for(; present<RECRUITS_PER_ROW; ++present) {
                Enemy recruit= spawn_enemy(enemy_data(data.recruits[next%data.recruits.size()]), player_count, rng);
                recruit.row=row;
                enemies.push_back(recruit);
                ++next;
            }
        }
    }
    return enemies;
}

Enemy summoned_enemy(const std::string& id, const Enemy& summoner, int player_count, std::mt19937& rng) {
    Enemy enemy= spawn_enemy(enemy_data(id), player_count, rng);
    enemy.row=summoner.row;
    return enemy;
}

bool is_active(const Enemy& enemy) {
    return enemy.combatant.hp>0 && !enemy.left;
}

void leave_combat(Enemy& enemy, std::vector<Enemy>& enemies) {
    enemy.left=true;
    enemy.combatant.hp=0;
    bool ends_combat=false;
    if(!enemy.id.empty()) {
        for(const EffectList& passive : enemy_data(enemy.id).modes.front().passives) {
            for(const Effect& effect : passive) {
                if(effect.prefix==Prefix::OnLeave && effect.kind==EffectKind::EndCombat) {
                    ends_combat=true;
                }
            }
        }
    }
    if(!ends_combat) {
        return;
    }
    for(Enemy& other : enemies) {
        other.left=other.left || other.combatant.hp>0;
        other.combatant.hp=0;
    }
}