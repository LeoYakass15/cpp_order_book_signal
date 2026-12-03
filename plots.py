"""Charts from the CSV files written by the C++ program. Run: python plots.py"""
import os
import pandas as pd
import matplotlib.pyplot as plt

BLUE, ORANGE, GRAY = "#257de0", "#f47230", "#888888"
plt.rcParams.update({"axes.spines.top": False, "axes.spines.right": False,
                     "axes.grid": True, "grid.alpha": 0.3, "font.size": 10})

# Every data set analysed with ./lob analyse ... <name>
names = [n for n in ["sim", "lobster"] if os.path.exists(f"results/{n}_buckets.csv")]
labels = {"sim": "Simulated feed", "lobster": "MSFT, Nasdaq, 21 June 2012"}


def hours(seconds):
    return seconds / 3600


for name in names:
    # 1) Bid and ask during the day
    mid = pd.read_csv(f"results/{name}_mid.csv")
    mid = mid[(mid.bid > 0) & (mid.ask > mid.bid)]
    fig, ax = plt.subplots(figsize=(9, 4))
    ax.plot(hours(mid.time), mid.ask / 100, color=ORANGE, lw=1, label="Best ask")
    ax.plot(hours(mid.time), mid.bid / 100, color=BLUE, lw=1, label="Best bid")
    ax.set(title=f"Best bid and ask during the day - {labels[name]}", xlabel="Hour", ylabel="Price ($)")
    ax.legend(frameon=False)
    fig.tight_layout()
    fig.savefig(f"results/{name}_01_prices.png", dpi=150)

    # 2) The order book at the end of the day
    depth = pd.read_csv(f"results/{name}_depth.csv")
    fig, ax = plt.subplots(figsize=(9, 4))
    for side, color in [("bid", BLUE), ("ask", ORANGE)]:
        d = depth[depth.side == side]
        ax.bar(d.price_ticks / 100, d.volume, width=0.007, color=color, label=f"{side.title()}s")
    ax.set(title=f"Order book at the close (10 levels each side) - {labels[name]}",
           xlabel="Price ($)", ylabel="Shares waiting")
    ax.legend(frameon=False)
    fig.tight_layout()
    fig.savefig(f"results/{name}_02_book.png", dpi=150)

    # 3) Backtest: gross (at the mid) vs net (crossing the spread), threshold 0.6
    eq = pd.read_csv(f"results/{name}_equity.csv")
    fig, ax = plt.subplots(figsize=(9, 4))
    ax.plot(hours(eq.time), eq.cum_gross_ticks / 100, color=BLUE, lw=2, label="Gross: trade at the mid")
    ax.plot(hours(eq.time), eq.cum_net_ticks / 100, color=ORANGE, lw=2, label="Net: buy the ask, sell the bid")
    ax.axhline(0, color=GRAY, lw=1)
    ax.set(title=f"Imbalance strategy (|imbalance| > 0.6), P&L per share - {labels[name]}",
           xlabel="Hour", ylabel="Cumulative P&L ($ per share)")
    ax.legend(frameon=False)
    fig.tight_layout()
    fig.savefig(f"results/{name}_04_backtest.png", dpi=150)

# 4) The signal: probability that the next mid move is up, by imbalance bucket
fig, ax = plt.subplots(figsize=(8, 4.5))
for name, color in zip(names, [BLUE, ORANGE]):
    b = pd.read_csv(f"results/{name}_buckets.csv")
    x = (b.imbalance_from + b.imbalance_to) / 2
    ax.plot(x, b.prob_up * 100, "o-", color=color, lw=2, ms=8, label=labels[name])
ax.axhline(50, color=GRAY, lw=1, ls="--")
ax.set(title="When buyers outnumber sellers, the next move is more often up",
       xlabel="Order book imbalance at the best prices  (bid size - ask size) / (bid size + ask size)",
       ylabel="Probability next mid move is up (%)", ylim=(0, 100))
ax.legend(frameon=False)
fig.tight_layout()
fig.savefig("results/03_imbalance_signal.png", dpi=150)
print("Charts saved in results/")
