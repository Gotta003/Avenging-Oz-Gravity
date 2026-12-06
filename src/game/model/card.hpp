#pragma once
#include <string>
#include <vector>

enum class CardType {Attack, Skill, Power};
enum class CardId {Strike, Defend, Bash};
enum class EffectKind {Hits, GainBlock, ApplyVulnerable};
enum class Target {Self, AnyPlayer, SingleEnemy, AllEnemies, AllPlayers};

struct Effect {
    EffectKind kind;
    int amount;
    Target target;
};

struct CardVariant {
    int cost;
    std::vector<Effect> effects;
};

struct CardDef {
    CardId id;
    std::string name;
    CardType type;
    CardVariant base;
    CardVariant upgraded;
};

struct CardInstance {
    CardId id;
    bool upgraded=false;
};

const CardDef& get_card_def(CardId id);
const CardVariant& get_variant(const CardInstance& card);