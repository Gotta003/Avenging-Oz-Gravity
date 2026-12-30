#pragma once
#include <random>
#include <vector>
#include <cstddef>
#include "game/model/card.hpp"

class Deck {
public:
    explicit Deck(std::vector<CardInstance> cards);
    void shuffle_draw_pile(std::mt19937& rng);
    std::vector<CardInstance> draw(int count, std::mt19937& rng);
    void discard_hand();
    CardInstance take_from_hand(std::size_t index);
    CardInstance take_from_discard(std::size_t index);
    CardInstance take_from_exhaust(std::size_t index);
    void add_to_hand(const CardInstance& card);
    bool take_top_card(std::mt19937 rng, CardInstance& out);
    void add_to_discard(const CardInstance& card);
    void add_to_draw_top(const CardInstance& card);
    void exhaust(const CardInstance& card);
    //Functions for tests and UI
    const std::vector<CardInstance>& draw_pile() const;
    void add_card(const CardInstance& card);
    CardInstance remove_card(std::size_t index);
    void set_card(std::size_t index, const CardInstance& card);
    CardInstance take_from_draw_pile(std::size_t index);
    int shuffles() const;
    const std::vector<CardInstance>& hand() const;
    const std::vector<CardInstance>& discard_pile() const;
    const std::vector<CardInstance>& exhaust_pile() const;
    void add_to_play(const CardInstance& card);
    const std::vector<CardInstance>& in_play() const;
    std::size_t total_cards() const;
    void end_of_combat();

private:
    int shuffles_=0;
    std::vector<CardInstance> draw_pile_;
    std::vector<CardInstance> hand_;
    std::vector<CardInstance> discard_pile_;
    std::vector<CardInstance> exhaust_pile_;
    std::vector<CardInstance> in_play_;
};

Deck make_starting_deck();