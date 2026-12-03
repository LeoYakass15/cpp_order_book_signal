#include "signal.h"
#include <cmath>
#include <cstdio>

double imbalance(const Top& t) {
    return double(t.bid_size - t.ask_size) / double(t.bid_size + t.ask_size);
}

double weighted_mid(const Top& t) {
    double w = double(t.bid_size) / double(t.bid_size + t.ask_size);
    return w * t.ask + (1.0 - w) * t.bid;   // more buyers -> closer to the ask
}

static double mid(const Top& t) { return 0.5 * (t.bid + t.ask); }

void study_signal(const std::vector<Top>& all_tops, const std::string& name) {
    // 1) Keep only the moments when the best bid or ask changes (price or size),
    //    and only when the spread is one tick (the normal state of a liquid stock).
    std::vector<Top> tops;
    for (size_t i = 0; i < all_tops.size(); i++) {
        const Top& t = all_tops[i];
        if (t.bid <= 0 || t.ask <= t.bid) continue;
        if (!tops.empty()) {
            const Top& p = tops.back();
            if (p.bid == t.bid && p.ask == t.ask && p.bid_size == t.bid_size && p.ask_size == t.ask_size)
                continue;
        }
        tops.push_back(t);
    }

    // 2) For every row, find the next mid that is different from the current one.
    size_t n = tops.size();
    std::vector<double> next_mid(n, NAN);
    std::vector<size_t> next_row(n, 0);
    for (size_t i = n - 1; i-- > 0;) {
        if (mid(tops[i + 1]) != mid(tops[i])) { next_mid[i] = mid(tops[i + 1]); next_row[i] = i + 1; }
        else { next_mid[i] = next_mid[i + 1]; next_row[i] = next_row[i + 1]; }
    }

    // 3) Probability that the next move is up, for 10 buckets of imbalance.
    //    We use the first half of the day to measure it, the second half to test it.
    const int B = 10;
    auto bucket = [&](const Top& t) { return std::min(B - 1, (int)((imbalance(t) + 1.0) / 2.0 * B)); };
    auto usable = [&](size_t i) { return !std::isnan(next_mid[i]) && tops[i].ask - tops[i].bid == 1; };

    std::vector<int> count(B, 0), ups(B, 0);
    std::vector<double> move(B, 0.0);
    for (size_t i = 0; i < n / 2; i++) {
        if (!usable(i)) continue;
        double change = next_mid[i] - mid(tops[i]);       // in ticks
        int b = bucket(tops[i]);
        count[b]++;
        if (change > 0) ups[b]++;
        move[b] += change;
    }

    // Second half: is the sign right, and which "fair price" is closest to the next mid?
    //  - the mid,
    //  - the weighted mid (bid and ask weighted by the size on the other side),
    //  - the micro-price (Stoikov 2018): mid + average next move for this imbalance,
    //    measured on the first half of the day.
    double err_mid = 0, err_weighted = 0, err_micro = 0;
    int used = 0, correct = 0, n_test = 0;
    for (size_t i = n / 2; i < n; i++) {
        if (!usable(i)) continue;
        double I = imbalance(tops[i]);
        double change = next_mid[i] - mid(tops[i]);
        int b = bucket(tops[i]);
        double micro = mid(tops[i]) + (count[b] ? move[b] / count[b] : 0.0);
        if (I != 0) { used++; if ((I > 0) == (change > 0)) correct++; }
        err_mid += std::pow(next_mid[i] - mid(tops[i]), 2);
        err_weighted += std::pow(next_mid[i] - weighted_mid(tops[i]), 2);
        err_micro += std::pow(next_mid[i] - micro, 2);
        n_test++;
    }

    FILE* f = fopen(("results/" + name + "_buckets.csv").c_str(), "w");
    fprintf(f, "imbalance_from,imbalance_to,observations,prob_up,avg_next_move_ticks\n");
    for (int b = 0; b < B; b++) {
        double lo = -1.0 + 2.0 * b / B, hi = lo + 2.0 / B;
        fprintf(f, "%.1f,%.1f,%d,%.4f,%.4f\n", lo, hi, count[b],
                count[b] ? double(ups[b]) / count[b] : NAN, count[b] ? move[b] / count[b] : NAN);
    }
    fclose(f);

    printf("\n--- Signal (%s) ---\n", name.c_str());
    printf("Rows where the top of the book changes : %zu\n", n);
    printf("Second half of the day (out of sample), 1-tick spread only: %d rows\n", n_test);
    printf("Sign of imbalance = sign of next move  : %.1f%%\n", 100.0 * correct / used);
    printf("Error to the next mid (RMSE, ticks): mid %.3f | weighted mid %.3f | micro-price %.3f\n",
           std::sqrt(err_mid / n_test), std::sqrt(err_weighted / n_test), std::sqrt(err_micro / n_test));

    FILE* q = fopen(("results/" + name + "_fair_price.csv").c_str(), "w");
    fprintf(q, "estimator,rmse_ticks\nmid,%.4f\nweighted_mid,%.4f\nmicro_price,%.4f\n",
            std::sqrt(err_mid / n_test), std::sqrt(err_weighted / n_test), std::sqrt(err_micro / n_test));
    fprintf(q, "hit_rate_sign,%.4f\n", double(correct) / used);
    fclose(q);

    // 4) Backtest. When |imbalance| > threshold, trade in its direction,
    //    and get out at the next mid change.
    //    Gross: we trade at the mid (impossible, but shows the pure signal).
    //    Net: we buy at the ask and sell at the bid, as a trader who crosses the spread.
    FILE* g = fopen(("results/" + name + "_backtest.csv").c_str(), "w");
    fprintf(g, "threshold,trades,hit_rate,gross_ticks_per_trade,net_ticks_per_trade,gross_total_ticks,net_total_ticks\n");
    FILE* e = fopen(("results/" + name + "_equity.csv").c_str(), "w");
    fprintf(e, "time,cum_gross_ticks,cum_net_ticks\n");
    printf("\nBacktest (P&L in ticks per share, 1 tick = 1 cent)\n");
    printf("threshold  trades  hit rate  gross/trade  net/trade\n");

    for (double threshold : {0.2, 0.4, 0.6, 0.8}) {
        int trades = 0, wins = 0;
        double gross = 0, net = 0;
        size_t i = 0;
        while (i < n) {
            if (std::isnan(next_mid[i]) || tops[i].ask - tops[i].bid != 1) { i++; continue; }
            double I = imbalance(tops[i]);
            if (std::fabs(I) <= threshold) { i++; continue; }
            int dir = (I > 0) ? 1 : -1;
            const Top& in = tops[i];
            const Top& out = tops[next_row[i]];
            double g_pnl = dir * (mid(out) - mid(in));
            double n_pnl = (dir == 1) ? (out.bid - in.ask) : (in.bid - out.ask);
            trades++;
            if (g_pnl > 0) wins++;
            gross += g_pnl;
            net += n_pnl;
            if (threshold == 0.6) fprintf(e, "%.3f,%.1f,%.1f\n", out.time, gross, net);
            i = next_row[i];   // one position at a time
        }
        fprintf(g, "%.1f,%d,%.4f,%.4f,%.4f,%.1f,%.1f\n", threshold, trades, double(wins) / trades,
                gross / trades, net / trades, gross, net);
        printf("   %.1f    %7d    %5.1f%%    %+.3f      %+.3f\n", threshold, trades,
               100.0 * wins / trades, gross / trades, net / trades);
    }
    fclose(g);
    fclose(e);
}
