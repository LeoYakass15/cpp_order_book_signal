#include <chrono>
#include <cstdio>
#include <string>
#include "feed.h"
#include "order_book.h"
#include "replay.h"
#include "signal.h"
#include "simulator.h"

// Usage:
//   ./lob simulate                         -> writes data/sim_message.csv and data/sim_orderbook.csv
//   ./lob analyse <message> <orderbook> <name>
//                                          -> rebuilds the book, checks it, times it, studies the signal

static void analyse(const std::string& message_path, const std::string& book_path, const std::string& name) {
    std::vector<Message> messages = read_messages(message_path);
    StartBook start;
    std::vector<Top> file_tops = read_tops(book_path, messages, start);
    printf("Read %zu messages from %s\n", messages.size(), message_path.c_str());

    // 1) Rebuild the book message by message, and compare with the orderbook file.
    //    Row 0 of the orderbook file is the book after message 0, so we start from it.
    OrderBook book;
    seed(book, start);
    std::vector<Top> tops;
    tops.push_back(file_tops[0]);
    long same = 0, same_prices = 0;
    for (size_t k = 1; k < messages.size(); k++) {
        apply(book, messages[k]);
        Top t = {messages[k].time, book.best_bid(), book.bid_size(), book.best_ask(), book.ask_size()};
        tops.push_back(t);
        const Top& f = file_tops[k];
        if (t.bid == f.bid && t.ask == f.ask) same_prices++;
        if (t.bid == f.bid && t.ask == f.ask && t.bid_size == f.bid_size && t.ask_size == f.ask_size) same++;
    }
    double pct_prices = 100.0 * same_prices / (messages.size() - 1);
    double pct_all = 100.0 * same / (messages.size() - 1);
    printf("Our best bid and ask = the file's on %.2f%% of rows (prices and sizes: %.2f%%)\n",
           pct_prices, pct_all);

    // 2) Speed: replay the whole day 5 times, keep the fastest run.
    double best_ns = 1e18;
    for (int run = 0; run < 5; run++) {
        OrderBook b;
        seed(b, start);
        auto t0 = std::chrono::steady_clock::now();
        for (size_t k = 1; k < messages.size(); k++) apply(b, messages[k]);
        auto t1 = std::chrono::steady_clock::now();
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / (messages.size() - 1);
        if (ns < best_ns) best_ns = ns;
    }
    printf("Speed: %.0f ns per message, %.1f million messages per second\n", best_ns, 1000.0 / best_ns);

    FILE* f = fopen(("results/" + name + "_speed.csv").c_str(), "w");
    fprintf(f, "messages,ns_per_message,million_messages_per_second,best_prices_match_pct,prices_and_sizes_match_pct\n");
    fprintf(f, "%zu,%.1f,%.2f,%.2f,%.2f\n", messages.size(), best_ns, 1000.0 / best_ns, pct_prices, pct_all);
    fclose(f);

    // 3) A picture of the book at the end of the day, and the mid price during the day.
    f = fopen(("results/" + name + "_depth.csv").c_str(), "w");
    fprintf(f, "side,price_ticks,volume\n");
    for (auto& level : book.levels(1, 10)) fprintf(f, "bid,%d,%d\n", level.first, level.second);
    for (auto& level : book.levels(-1, 10)) fprintf(f, "ask,%d,%d\n", level.first, level.second);
    fclose(f);

    f = fopen(("results/" + name + "_mid.csv").c_str(), "w");
    fprintf(f, "time,bid,ask\n");
    size_t every = tops.size() / 2000 + 1;
    for (size_t k = 0; k < tops.size(); k += every)
        fprintf(f, "%.3f,%d,%d\n", tops[k].time, tops[k].bid, tops[k].ask);
    fclose(f);

    // 4) The signal. We use the book written in the feed file: on simulated data it is
    //    exactly our book; on LOBSTER data it is exact even when our rebuilt book is not
    //    (the level-10 file does not show the orders that sit deeper than 10 levels).
    study_signal(file_tops, name);
}

int main(int argc, char** argv) {
    std::string mode = (argc > 1) ? argv[1] : "";
    if (mode == "simulate") {
        SimSettings s;
        if (argc > 2) s.n_events = std::stoi(argv[2]);
        simulate(s, "data/sim_message.csv", "data/sim_orderbook.csv");
        printf("Simulated %d events -> data/sim_message.csv, data/sim_orderbook.csv\n", s.n_events);
    } else if (mode == "analyse" && argc == 5) {
        analyse(argv[2], argv[3], argv[4]);
    } else {
        printf("Usage:\n  ./lob simulate [events]\n  ./lob analyse <message.csv> <orderbook.csv> <name>\n");
    }
    return 0;
}
