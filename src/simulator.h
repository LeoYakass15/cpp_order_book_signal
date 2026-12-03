#pragma once
#include <string>

// A "zero-intelligence" order flow (Smith, Farmer et al. 2003; Cont, Stoikov, Talreja 2010):
// traders send limit orders, market orders and cancels at random.
// Nobody knows anything about the future, so any signal we find comes
// only from the mechanics of the order book.
struct SimSettings {
    int n_events = 500000;          // about one trading day of a liquid stock
    unsigned seed = 42;
    int start_price = 5000;         // 50.00 dollars, in ticks of 1 cent
    double limit_rate = 1.0;        // new limit orders
    double market_rate = 0.2;       // market orders
    double cancel_rate = 0.03;     // cancels, per resting order
    int max_distance = 10;          // limit orders go 1 to 10 ticks from the opposite best price
};

// Writes the feed in the LOBSTER format, so the same code reads simulated and real data.
void simulate(const SimSettings& s, const std::string& message_path, const std::string& orderbook_path);
