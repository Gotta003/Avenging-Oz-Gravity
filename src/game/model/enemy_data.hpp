#pragma once

#include <string>
#include <vector>
#include "game/model/effect.hpp"

enum class EnemyType {Enemy, Elite, Boss, Recruiter};

enum class Behavior {Single, Roll, RollShuffle, RollPick, Cycle};

enum class RewardKind {Coin, Potion, Relic, BossRelic, CardChoice, RareCardChoice};

struct Reward {
    RewardKind kind=RewardKind::Coin;
    int amount=1;
};

struct Intent {
    EffectList effects;
    bool area=false;
    bool act_last=false;
};

struct CycleStep {
    Intent intent;
    int jump_step=0;
    std::string jump_mode;
};

struct EnemyMode {
    std::string name;
    std::vector<std::vector<Intent>> layouts;
    std::vector<CycleStep> steps;
    std::string passive_name;
    std::vector<EffectList> passives;
    int line=0;
};

struct EnemyData {
    std::string id;
    std::string name;
    EnemyType type=EnemyType::Enemy;
    int act=-1;
    std::string base;
    int ascension=0;
    std::vector<int> hp;
    Behavior behavior=Behavior::Single;
    std::vector<EnemyMode> modes;
    bool recruits_area=false;
    std::vector<std::string> recruits;
    std::vector<Reward> rewards;
    std::vector<int> dice;
    std::string notes;
    int line=0;
};