#include "simulator.h"
#include "order_book.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

void simulate(const SimSettings& s, const std::string& message_path, const std::string& orderbook_path) {
    std::mt19937 rng(s.seed);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::uniform_int_distribution<int> lots(1, 5);           // 100 to 500 shares

    // Limit orders land more often close to the best price: weight 1 / distance.
    std::vector<double> weights;
    for (int d = 1; d <= s.max_distance; d++) weights.push_back(1.0 / d);
    std::discrete_distribution<int> distance(weights.begin(), weights.end());

    FILE* messages = fopen(message_path.c_str(), "w");
    FILE* book_file = fopen(orderbook_path.c_str(), "w");

    OrderBook book;
    std::vector<long> live_ids;     // orders we may cancel later
    long next_id = 1;
    double time = 34200.0;          // 9:30 am
    double step = 23400.0 / s.n_events;   // the day lasts 6.5 hours

    // LOBSTER units: price x 100 (dollars x 10000), sides +1 / -1.
    auto write = [&](int type, long id, int size, int price, int side) {
        fprintf(messages, "%.6f,%d,%ld,%d,%d,%d\n", time, type, id, size, price * 100, side);
        fprintf(book_file, "%d,%d,%d,%d\n", book.best_ask() * 100, book.ask_size(),
                book.best_bid() * 100, book.bid_size());
    };

    // Opening book: 10 levels on each side, 2 orders per level.
    for (int level = 1; level <= 10; level++) {
        for (int k = 0; k < 2; k++) {
            int size = 100 * lots(rng);
            book.add_limit(next_id, 1, s.start_price - level, size);
            live_ids.push_back(next_id);
            write(1, next_id++, size, s.start_price - level, 1);
            size = 100 * lots(rng);
            book.add_limit(next_id, -1, s.start_price + level, size);
            live_ids.push_back(next_id);
            write(1, next_id++, size, s.start_price + level, -1);
        }
    }

    for (int event = 0; event < s.n_events; event++) {
        time += step;
        int side = (uniform(rng) < 0.5) ? 1 : -1;

        // Which event happens? Each one has a rate; cancels grow with the book size.
        double cancels = s.cancel_rate * book.number_of_orders();
        double total = s.limit_rate + s.market_rate + cancels;
        double u = uniform(rng) * total;
        bool one_side_empty = !book.has_bids() || !book.has_asks();

        if (u < s.limit_rate || one_side_empty) {
            // New limit order, d ticks away from the best price on the other side.
            if (!book.has_bids()) side = 1;
            if (!book.has_asks()) side = -1;
            int d = distance(rng) + 1;
            int price;
            if (side == 1) price = book.has_asks() ? book.best_ask() - d : book.best_bid() + 1 - d;
            else           price = book.has_bids() ? book.best_bid() + d : book.best_ask() - 1 + d;
            int size = 100 * lots(rng);
            book.add_limit(next_id, side, price, size);
            live_ids.push_back(next_id);
            write(1, next_id++, size, price, side);
        } else if (u < s.limit_rate + s.market_rate) {
            // Market order: we send it one resting order at a time,
            // so that the feed shows every execution, as in LOBSTER.
            int remaining = 100 * lots(rng);
            while (remaining > 0) {
                const Order* resting = book.front_order(-side);
                if (resting == nullptr) break;
                long id = resting->id;
                int price = resting->price;
                int traded = std::min(remaining, resting->size);
                book.add_market(side, traded);
                remaining -= traded;
                write(4, id, traded, price, -side);   // side of the resting order
            }
        } else {
            // Cancel a random resting order.
            while (!live_ids.empty()) {
                size_t k = (size_t)(uniform(rng) * live_ids.size());
                long id = live_ids[k];
                live_ids[k] = live_ids.back();
                live_ids.pop_back();
                Order order;
                if (!book.find(id, order)) continue;   // already traded
                book.cancel(id);
                write(3, id, order.size, order.price, order.side);
                break;
            }
        }
    }
    fclose(messages);
    fclose(book_file);
}
