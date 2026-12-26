#pragma once
#include <string>
#include <vector>

enum class EffectKind {
    Hits, GainBlock, ApplyVulnerable,
    Damage, LoseHP, GainStrength, LoseStrength, DoubleBlock, DoubleStrength, GainEnergy, ApplyWeak,
    Draw, BlockDraw, RetainBlock, MaxBlock, AddToDrawTop,
    Exhaust, ExhaustHand, PickFromExhaust, PickFromDiscardToTop, FromHandToTop, DrawPlayNoCost,
    AttackReplay, Modify, Cost,
    // potions (data/potions.csv)
    RemoveWeak, RemoveVulnerable, GainHP, SkillReplay, GainPotion, SetHP, ChangeDie, MaxHPLoss,
    PickDiscardToHand, ExhaustUpTo,
    //relics
    Scry, RetainEnergy, RetainAnyCard, CapHP, AddAttackDamage, GainCoin, RerollDie, AddValueToDie, SubValueToDie, TriggerDieRelic,
    //relics rules
    NoCurses, NoGoldObtain, NoPotions, NoRest, NoSmith, NoPathRestriction,
    //relics no fights
    Upgrade, RemoveCard, Transform, CardReward, RareCardReward, ObtainRelic, GainCurse, DiscardRelic, AddUse, BuyRandomPotion, BuyRandomRelic,
    // enemy-only kinds (see data/FORMAT.md, section 2)
    AddToDiscardTop, Summon, Recruit, GainAbility, LoseCoin, Leave, EndCombat, EndTurn, SetMode, Text,
    Area, ActLast  // flags of an intent, not real effects
};

enum class Target {
    Self, AnyPlayer, SingleEnemy, AllEnemies, AllPlayers, TargetedPlayer, AnyRow, Attackers, EnemyId
};

enum class Source {
    None, X, Block, Strength, AttackInHand, StrikeInHand, ExhaustPile, Exhausted, ForEachHit, Player
};

struct AmountTerm {
    int factor=1;
    Source source=Source::None;
    bool operator==(const AmountTerm&) const=default;
};

struct Amount {
    std::vector<AmountTerm> terms;
    Amount(int constant=0) : terms{AmountTerm{constant, Source::None}} {}

    bool is_constant() const {
        for (const AmountTerm& term : terms) {
            if (term.source!=Source::None) {
                return false;
            }
        }
        return true;
    }

    int value() const {
        int sum=0;
        for (const AmountTerm& term : terms) {
            if (term.source==Source::None) {
                sum+=term.factor;
            }
        }
        return sum;
    }

    bool operator==(const Amount&) const=default;
};

enum class Prefix {
    None, OnExhaust, StartOfTurn, EndOfTurn, OnStatusDraw, OnCurseDraw, OnBlockGain, OnFirstAttackHpLoss, IfLostHP, IfKill, Dice, AfterAttack, OnDeath, OnLeave, OnSkillPlay, OnAttackPlay, OnAttackHpLoss, NoBlockAtStartTurn
};

struct Effect {
    EffectKind kind;
    Amount amount=0;
    Target target=Target::Self;
    Amount repeat=1;
    Prefix prefix=Prefix::None;
    std::vector<int> dice={};
    std::string text={};
    std::string target_id={};
    bool operator==(const Effect&) const=default;
};

using EffectList=std::vector<Effect>;