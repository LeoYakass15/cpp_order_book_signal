#include "order_book.h"
#include <algorithm>
#include <climits>

std::vector<Fill> OrderBook::add_limit(long id, int side, int price, int size) {
    // 1) Trade against the other side if the price crosses the spread.
    std::vector<Fill> fills = match(side, price, size);

    // 2) Whatever is left waits in the book, at the back of the queue.
    if (size > 0) {
        Level& level = (side == 1) ? bids_[price] : asks_[price];
        level.orders.push_back({id, side, price, size});
        level.volume += size;
        where_[id] = {side, price};
    }
    return fills;
}

std::vector<Fill> OrderBook::add_market(int side, int size) {
    int limit_price = (side == 1) ? INT_MAX : INT_MIN;   // any price is fine
    return match(side, limit_price, size);
}

// An incoming order of `side` takes liquidity from the other side,
// best price first, then oldest order first (price-time priority).
std::vector<Fill> OrderBook::match(int side, int limit_price, int& size) {
    std::vector<Fill> fills;
    std::map<int, Level>& other = (side == 1) ? asks_ : bids_;

    while (size > 0 && !other.empty()) {
        auto it = (side == 1) ? other.begin() : std::prev(other.end());
        int price = it->first;
        if (side == 1 && price > limit_price) break;    // ask too expensive
        if (side == -1 && price < limit_price) break;   // bid too cheap

        Level& level = it->second;
        while (size > 0 && !level.orders.empty()) {
            Order& resting = level.orders.front();
            int traded = std::min(size, resting.size);
            fills.push_back({resting.id, price, traded});
            resting.size -= traded;
            level.volume -= traded;
            size -= traded;
            if (resting.size == 0) {
                where_.erase(resting.id);
                level.orders.pop_front();
            }
        }
        if (level.orders.empty()) other.erase(it);
    }
    return fills;
}

void OrderBook::remove_from_level(int side, int price, std::deque<Order>::iterator it) {
    std::map<int, Level>& book = (side == 1) ? bids_ : asks_;
    Level& level = book[price];
    level.volume -= it->size;
    where_.erase(it->id);
    level.orders.erase(it);
    if (level.orders.empty()) book.erase(price);
}

bool OrderBook::cancel(long id) {
    auto found = where_.find(id);
    if (found == where_.end()) return false;
    int side = found->second.first;
    int price = found->second.second;

    std::deque<Order>& queue = ((side == 1) ? bids_ : asks_)[price].orders;
    for (auto it = queue.begin(); it != queue.end(); ++it) {
        if (it->id == id) {
            remove_from_level(side, price, it);
            return true;
        }
    }
    return false;
}

bool OrderBook::reduce(long id, int size) {
    auto found = where_.find(id);
    if (found == where_.end()) return false;
    int side = found->second.first;
    int price = found->second.second;

    Level& level = ((side == 1) ? bids_ : asks_)[price];
    for (auto it = level.orders.begin(); it != level.orders.end(); ++it) {
        if (it->id == id) {
            if (size >= it->size) {
                remove_from_level(side, price, it);
            } else {
                it->size -= size;
                level.volume -= size;
            }
            return true;
        }
    }
    return false;
}

void OrderBook::reduce_at_price(int side, int price, int size) {
    std::map<int, Level>& book = (side == 1) ? bids_ : asks_;
    auto found = book.find(price);
    if (found == book.end()) return;   // we never saw this level

    Level& level = found->second;
    while (size > 0 && !level.orders.empty()) {
        Order& order = level.orders.front();
        int removed = std::min(size, order.size);
        order.size -= removed;
        level.volume -= removed;
        size -= removed;
        if (order.size == 0) {
            where_.erase(order.id);
            level.orders.pop_front();
        }
    }
    if (level.orders.empty()) book.erase(found);
}

bool OrderBook::has(long id) const { return where_.count(id) > 0; }

bool OrderBook::find(long id, Order& out) const {
    auto found = where_.find(id);
    if (found == where_.end()) return false;
    const std::map<int, Level>& book = (found->second.first == 1) ? bids_ : asks_;
    for (const Order& order : book.at(found->second.second).orders) {
        if (order.id == id) { out = order; return true; }
    }
    return false;
}

int OrderBook::best_bid() const { return bids_.empty() ? 0 : bids_.rbegin()->first; }
int OrderBook::best_ask() const { return asks_.empty() ? 0 : asks_.begin()->first; }
int OrderBook::bid_size() const { return bids_.empty() ? 0 : bids_.rbegin()->second.volume; }
int OrderBook::ask_size() const { return asks_.empty() ? 0 : asks_.begin()->second.volume; }

const Order* OrderBook::front_order(int side) const {
    if (side == 1) return bids_.empty() ? nullptr : &bids_.rbegin()->second.orders.front();
    return asks_.empty() ? nullptr : &asks_.begin()->second.orders.front();
}

std::vector<std::pair<int, int>> OrderBook::levels(int side, int n) const {
    std::vector<std::pair<int, int>> out;
    if (side == 1) {
        for (auto it = bids_.rbegin(); it != bids_.rend() && (int)out.size() < n; ++it)
            out.push_back({it->first, it->second.volume});
    } else {
        for (auto it = asks_.begin(); it != asks_.end() && (int)out.size() < n; ++it)
            out.push_back({it->first, it->second.volume});
    }
    return out;
}
