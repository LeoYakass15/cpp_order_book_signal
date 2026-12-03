#include "feed.h"
#include <fstream>
#include <iostream>
#include <sstream>

// Splits "a,b,c" into numbers.
static std::vector<double> split(const std::string& line) {
    std::vector<double> values;
    std::stringstream ss(line);
    std::string cell;
    while (std::getline(ss, cell, ',')) values.push_back(std::stod(cell));
    return values;
}

static int to_ticks(double lobster_price) { return (int)(lobster_price / 100.0 + 0.5); }

std::vector<Message> read_messages(const std::string& path) {
    std::ifstream file(path);
    if (!file) { std::cerr << "Cannot open " << path << "\n"; exit(1); }
    std::vector<Message> messages;
    std::string line;
    while (std::getline(file, line)) {
        std::vector<double> v = split(line);
        // LOBSTER can add extra columns; we only need the first six.
        messages.push_back({v[0], (int)v[1], (long)v[2], (int)v[3], to_ticks(v[4]), (int)v[5]});
    }
    return messages;
}

// LOBSTER orderbook columns: ask1, asksize1, bid1, bidsize1, ask2, asksize2, ...
// Empty levels have a dummy price (9999999999 or -9999999999).
std::vector<Top> read_tops(const std::string& path, const std::vector<Message>& messages,
                           StartBook& start) {
    std::ifstream file(path);
    if (!file) { std::cerr << "Cannot open " << path << "\n"; exit(1); }
    std::vector<Top> tops;
    std::string line;
    size_t row = 0;
    while (std::getline(file, line)) {
        std::vector<double> v = split(line);
        if (row == 0) {
            for (size_t k = 0; k + 3 < v.size(); k += 4) {
                if (v[k] > 0 && v[k] < 9e9) start.asks.push_back({to_ticks(v[k]), (int)v[k + 1]});
                if (v[k + 2] > 0) start.bids.push_back({to_ticks(v[k + 2]), (int)v[k + 3]});
            }
        }
        bool ok = v[0] > 0 && v[0] < 9e9 && v[2] > 0;
        tops.push_back({messages[row].time,
                        ok ? to_ticks(v[2]) : 0, ok ? (int)v[3] : 0,
                        ok ? to_ticks(v[0]) : 0, ok ? (int)v[1] : 0});
        row++;
    }
    return tops;
}
