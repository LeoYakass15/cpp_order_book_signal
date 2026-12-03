#pragma once
#include <string>
#include <vector>

// One row of a LOBSTER message file.
// type: 1 = new limit order, 2 = partial cancel, 3 = full cancel,
//       4 = execution of a visible order, 5 = hidden execution, 7 = trading halt.
struct Message {
    double time;     // seconds after midnight
    int type;
    long id;
    int size;
    int price;       // in ticks (LOBSTER gives dollars x 10000, we divide by 100)
    int side;        // side of the order in the book: +1 buy, -1 sell
};

// Best bid and best ask at one moment.
struct Top {
    double time;
    int bid, bid_size;
    int ask, ask_size;
};

// The first row of the orderbook file: every level we can see at the start.
struct StartBook {
    std::vector<std::pair<int, int>> bids;   // (price, size)
    std::vector<std::pair<int, int>> asks;
};

std::vector<Message> read_messages(const std::string& path);
std::vector<Top> read_tops(const std::string& path, const std::vector<Message>& messages,
                           StartBook& start);
