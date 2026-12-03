#pragma once
#include <deque>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

// Prices are in ticks (1 tick = 1 cent). Sizes are in shares.
// side = +1 for a buy order (bid), -1 for a sell order (ask).

struct Order {
    long id;
    int side;
    int price;
    int size;
};

// One trade between an incoming order and a resting order.
struct Fill {
    long resting_id;
    int price;
    int size;
};

// All the orders waiting at one price, oldest first (time priority).
struct Level {
    std::deque<Order> orders;
    int volume = 0;
};

class OrderBook {
public:
    // Limit order. If it crosses the spread it trades first, the rest waits in the book.
    std::vector<Fill> add_limit(long id, int side, int price, int size);

    // Market order. It trades against the best prices until it is filled.
    std::vector<Fill> add_market(int side, int size);

    // Removes a whole order. Returns false if the id is unknown.
    bool cancel(long id);

    // Removes part of an order (partial cancel, or an execution in a data feed).
    bool reduce(long id, int size);

    // Removes volume at one price, oldest orders first.
    // Used for orders that were already in the book before our data starts.
    void reduce_at_price(int side, int price, int size);

    bool has(long id) const;
    bool find(long id, Order& out) const;   // copies the order if it is in the book
    bool has_bids() const { return !bids_.empty(); }
    bool has_asks() const { return !asks_.empty(); }
    int best_bid() const;     // 0 if there is no bid
    int best_ask() const;     // 0 if there is no ask
    int bid_size() const;     // volume at the best bid
    int ask_size() const;     // volume at the best ask
    const Order* front_order(int side) const;   // oldest order at the best price
    int number_of_orders() const { return (int)where_.size(); }

    // The n best levels of one side: (price, volume), best first.
    std::vector<std::pair<int, int>> levels(int side, int n) const;

private:
    std::vector<Fill> match(int side, int limit_price, int& size);
    void remove_from_level(int side, int price, std::deque<Order>::iterator it);

    std::map<int, Level> bids_;   // best bid = last element
    std::map<int, Level> asks_;   // best ask = first element
    std::unordered_map<long, std::pair<int, int>> where_;   // id -> (side, price)
};
