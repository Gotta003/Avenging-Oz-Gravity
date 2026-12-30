//
// Created by gotta-franco on 12/1/26.
//
#include "game/model/deck.hpp"
#include <algorithm>
#include <utility>
#include <cassert>

Deck::Deck(std::vector<CardInstance> cards) : draw_pile_(std::move(cards)) {
    //hand_, discard_pile, exhaust_pile_ start empty
}

void Deck::shuffle_draw_pile(std::mt19937& rng) {
    std::shuffle(draw_pile_.begin(), draw_pile_.end(), rng);
}

std::vector<CardInstance> Deck::draw(int count, std::mt19937& rng) {
    std::vector<CardInstance> drawn;
    for (int i=0; i<count; ++i) {
        if (draw_pile_.empty()) {
            draw_pile_=std::move(discard_pile_);
            discard_pile_.clear();
            shuffle_draw_pile(rng);
            ++shuffles_;
        }
        if (draw_pile_.empty()) {
            return drawn;
        }
        CardInstance card=draw_pile_.back();
        draw_pile_.pop_back();
        hand_.push_back(card);
        drawn.push_back(card);
    }
    return drawn;
}

void Deck::discard_hand() {
    for(CardInstance card : hand_) {
        card.free=false;
        discard_pile_.push_back(card);
    }
    hand_.clear();
}

CardInstance Deck::take_from_hand(std::size_t index) {
    assert(index<hand_.size());
    CardInstance card=hand_[index];
    hand_.erase(hand_.begin()+static_cast<std::ptrdiff_t>(index));
    return card;
}

CardInstance Deck::take_from_discard(std::size_t index) {
    assert(index<discard_pile_.size());
    CardInstance card=discard_pile_[index];
    discard_pile_.erase(discard_pile_.begin()+static_cast<std::ptrdiff_t>(index));
    return card;
}

CardInstance Deck::take_from_exhaust(std::size_t index) {
    assert(index<exhaust_pile_.size());
    CardInstance card=exhaust_pile_[index];
    exhaust_pile_.erase(exhaust_pile_.begin()+static_cast<std::ptrdiff_t>(index));
    return card;
}

void Deck::add_to_hand(const CardInstance &card) {
    hand_.push_back(card);
}

bool Deck::take_top_card(std::mt19937 rng, CardInstance &out) {
    if(draw_pile_.empty()){
        draw_pile_=std::move(discard_pile_);
        discard_pile_.clear();
        shuffle_draw_pile(rng);
        ++shuffles_;
    }
    if(draw_pile_.empty()){
        return false;
    }
    out=draw_pile_.back();
    draw_pile_.pop_back();
    return true;
}

void Deck::add_to_discard(const CardInstance &card) {
    discard_pile_.push_back(card);
    discard_pile_.back().free=false;
}

void Deck::add_to_draw_top(const CardInstance &card) {
    draw_pile_.push_back(card);
    draw_pile_.back().free=false;
}

void Deck::exhaust(const CardInstance &card) {
    if(get_card_def(card.id).keywords.vanish) {
        return;
    }
    exhaust_pile_.push_back(card);
    exhaust_pile_.back().free=false;
}

const std::vector<CardInstance>& Deck::draw_pile() const {return draw_pile_;}
const std::vector<CardInstance>& Deck::hand() const {return hand_;}
const std::vector<CardInstance>& Deck::discard_pile() const {return discard_pile_;}
const std::vector<CardInstance>& Deck::exhaust_pile() const {return exhaust_pile_;}

void Deck::add_to_play(const CardInstance &card) {
    in_play_.push_back(card);
}

const std::vector<CardInstance>& Deck::in_play() const {return in_play_;}

std::size_t Deck::total_cards() const {
    return draw_pile_.size()+hand_.size()+discard_pile_.size()+exhaust_pile_.size()+in_play_.size();
}

Deck make_starting_deck() {
    std::vector<CardInstance> cards;
    cards.insert(cards.end(), 5, CardInstance{CardId::Strike});
    cards.insert(cards.end(), 4, CardInstance{CardId::Defend});
    cards.insert(cards.end(), 1, CardInstance{CardId::Bash});
    return Deck(cards);
}

void Deck::end_of_combat() {
    std::vector<CardInstance> all;
    for(const std::vector<CardInstance>* pile : {&draw_pile_, &hand_, &discard_pile_, &exhaust_pile_, &in_play_}) {
        for(const CardInstance& card : *pile) {
            if(get_card_def(card.id).type!=CardType::Status) {
                all.push_back(card);
                all.back().free=false;
            }
        }
    }
    draw_pile_=all;
    hand_.clear();
    discard_pile_.clear();
    exhaust_pile_.clear();
    in_play_.clear();
}

CardInstance Deck::take_from_draw_pile(std::size_t index) {
    assert(index<draw_pile_.size());
    CardInstance card=draw_pile_[index];
    draw_pile_.erase(draw_pile_.begin()+static_cast<std::ptrdiff_t>(index));
    return card;
}

int Deck::shuffles() const {return shuffles_;}

void Deck::add_card(const CardInstance& card) {
    draw_pile_.push_back(card);
}

CardInstance Deck::remove_card(std::size_t index) {
    return take_from_draw_pile(index);
}

void Deck::set_card(std::size_t index, const CardInstance& card) {
    assert(index<draw_pile_.size());
    draw_pile_[index]=card;
}