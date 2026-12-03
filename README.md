# Limit Order Book in C++ and an Order Book Imbalance Signal

**Idea in one sentence:** I build in C++ the engine that sits inside every exchange,
a limit order book, and I test whether the imbalance between buyers and sellers
at the best prices predicts the next move of the price.

The project has two parts:

1. **The engine.** A limit order book that adds, cancels and matches orders with
   price-time priority. It rebuilds a full trading day message by message, at
   **65 to 90 nanoseconds per message (11 to 15 million messages per second)**.
2. **The signal.** On real Nasdaq data (Microsoft, one full day), when buyers outnumber
   sellers by far at the best prices, the next price move is up in **92% of cases**.
   The signal is real, but a trader who crosses the spread to use it loses money. I show why.

I run everything twice: on a simulated market and on real Nasdaq data from LOBSTER.

## 1. How a limit order book works

A limit order book is the list of all buy orders (**bids**) and sell orders (**asks**)
that wait to be executed, sorted by price.

```
        ASKS (sellers)
        50.58   500 shares
        50.57   600 shares
        50.56   600 shares   <- best ask
        ------------------   spread = 1 cent (1 tick)
        50.55  1300 shares   <- best bid
        50.52  1500 shares
        BIDS (buyers)
```

Three things can happen:

- **A new limit order** arrives. If it crosses the spread (a buy at 50.56 or more),
  it trades straight away. Otherwise it waits in the book.
- **A cancel** removes an order that waits in the book.
- **A market order** buys or sells now, at the best price available.

The matching rule is **price-time priority**: the best price trades first, and at the
same price, the order that arrived first trades first. This is why traders care
about their place in the queue.

## 2. The C++ engine

| File | What it does |
|---|---|
| `src/order_book.h/.cpp` | The order book: `add_limit`, `add_market`, `cancel`, `reduce` |
| `src/feed.h/.cpp` | Reads a feed in the LOBSTER format (one line per event) |
| `src/replay.h/.cpp` | Applies each message of the feed to the book |
| `src/simulator.h/.cpp` | Generates a random order flow (see section 4) |
| `src/signal.h/.cpp` | Imbalance, micro-price and the backtest |
| `src/main.cpp` | The program: `simulate` and `analyse` |
| `tests/test_order_book.cpp` | Checks of the matching rules |

The data structures are simple:

- **One `std::map` per side**, from price to level. A map keeps prices sorted,
  so the best bid is the last element and the best ask is the first one.
- **One `std::deque` per level**: the orders at that price, oldest first.
  New orders go to the back, trades take from the front (time priority).
- **One `std::unordered_map`** from order id to (side, price), to find
  an order quickly when it is cancelled.

## 3. Speed and correctness

I replay the full day five times and keep the fastest run.

| Data | Messages | Time per message | Messages per second |
|---|---|---|---|
| Simulated day | 530,431 | **65 ns** | **15.3 million** |
| MSFT, Nasdaq, 21 June 2012 | 668,765 | **87 ns** | **11.5 million** |

**Correctness check.** After every message, I compare my best bid and best ask with
the ones written in the data file.

| Data | Same best prices | Same best prices and sizes |
|---|---|---|
| Simulated day | 100% of rows | 100% of rows |
| MSFT | 95.9% of rows | 71.1% of rows |

On simulated data the match is perfect. On MSFT it is not, and the reason is in the data,
not in the engine: the LOBSTER "level 10" file only contains the messages that touch the
**10 best levels**. Orders that sit deeper are invisible. When the price moves, these
orders enter the top 10 without any message, and my book does not know them. So for the
signal on MSFT I use the book written in the LOBSTER file, which is exact.

The engine is not the fastest possible. A real HFT book uses arrays indexed by price
instead of a `std::map`, and avoids `std::deque` and memory allocation. I keep the
simple version because it is easy to read and already rebuilds a full day in a
fraction of a second.

## 4. Data

**Simulated feed (default).** I simulate a "zero-intelligence" market
(Smith, Farmer et al., 2003; Cont, Stoikov and Talreja, 2010): traders send limit
orders, market orders and cancels **at random**. Limit orders land more often close
to the best price. Nobody in this market knows anything about the future, so any
signal I find comes only from the mechanics of the book. The simulator writes its feed
in the **LOBSTER format**, so the same code reads simulated and real data.

One simulated day: 500,000 events, a $50 stock, a spread of 1 cent most of the time.

**Real data (LOBSTER).** [LOBSTER](https://lobsterdata.com/info/DataSamples.php) gives
free samples of real Nasdaq order books (one day, 21 June 2012, 10 levels). Each sample
has a `message` file (every event: new order, cancel, execution) and an `orderbook` file
(the 10 best levels after each event). I use **Microsoft (MSFT)**, a stock at $31 with a
spread of one cent most of the day: the same situation as my simulation.

![MSFT bid and ask](results/lobster_01_prices.png)

## 5. The signal: order book imbalance

At each moment, I look at the volume at the best bid and at the best ask:

```
imbalance = (bid size - ask size) / (bid size + ask size)        between -1 and +1
```

+1 means only buyers at the best price, -1 only sellers. The intuition: the price
moves when one of the two queues is empty. **The smaller queue empties first**, so
if there are far more buyers than sellers, the ask queue goes first and the price
goes up.

I keep only the moments when the best bid or ask changes, with a 1-tick spread.
I measure the probability that the **next change of the mid** is up, for 10 buckets of
imbalance, on the first half of the day, and I test on the second half.

![Imbalance signal](results/03_imbalance_signal.png)

| Probability next move is up | -1 to -0.8 | -0.4 to -0.2 | 0 to 0.2 | 0.4 to 0.6 | 0.8 to 1 |
|---|---|---|---|---|---|
| Simulated | 13% | 35% | 53% | 69% | 83% |
| MSFT | 8% | 40% | 49% | 66% | **92%** |

The two curves are very close. This is the main result: a market where traders act
**at random** already produces the signal, so the signal comes from the mechanics of
the queues, not from anybody's information.

On the second half of the day (out of sample), the sign of the imbalance gives the
right direction of the next move **66% of the time** on simulated data and **65%** on MSFT.

**Micro-price.** The mid `(bid + ask) / 2` ignores the queues. The micro-price
(Stoikov, 2018) moves the fair price towards the side that is about to give way:
`mid + average next move for this imbalance`. I compare three "fair prices" by how close
they are to the next mid (out of sample, root mean square error in ticks):

| Fair price | Simulated | MSFT |
|---|---|---|
| Mid | 0.591 | 0.500 |
| Weighted mid (bid and ask weighted by the opposite size) | 0.554 | 0.456 |
| Micro-price | 0.555 | 0.456 |

Both estimators that use the queues beat the mid: by 6% on simulated data and by
**9% on MSFT**. Here the weighted mid is as good as the micro-price, because I only look
at the very next move and at a 1-tick spread. Stoikov shows that the micro-price is
better over longer horizons and when the spread is wider.

## 6. Backtest: is the signal worth money?

The rule: when |imbalance| is above a threshold, trade in its direction, and close
at the next change of the mid. One position at a time.

- **Gross**: I buy and sell at the mid. This is impossible, but it measures the pure signal.
- **Net**: I buy at the ask and sell at the bid, as a trader who takes liquidity.

| Threshold | Trades (sim / MSFT) | Hit rate (sim / MSFT) | Gross per trade (sim / MSFT) | Net per trade (sim / MSFT) |
|---|---|---|---|---|
| 0.2 | 9,906 / 2,002 | 68% / 58% | +0.23 / +0.09 tick | -1.37 / -1.42 ticks |
| 0.4 | 8,973 / 1,992 | 72% / 60% | +0.27 / +0.10 tick | -1.32 / -1.40 ticks |
| 0.6 | 6,717 / 1,976 | 78% / 64% | +0.33 / +0.14 tick | -1.24 / -1.36 ticks |
| 0.8 | 2,998 / 1,922 | 85% / 69% | +0.40 / +0.19 tick | -1.16 / -1.31 ticks |

![Backtest MSFT](results/lobster_04_backtest.png)

On MSFT, a full day of signals earns $2.80 per share at the mid (threshold 0.6, chart above),
and loses $26.90 per share once the spread is paid.

**The signal is strong and the strategy loses money.** The mid moves by half a tick
when one queue empties, so the best a trader can earn is about half a tick. But to
trade, the trader pays the spread (1 tick) to get in and again to get out. Even with 85% of
good calls, +0.40 tick of signal never pays 1.5 ticks of costs. On MSFT the gap is
even larger: +0.19 tick of signal against 1.5 ticks of costs.

So who uses this signal? **The market maker**, who does not pay the spread but earns it.
The market maker uses the imbalance to know which of its quotes is about to be picked off: when the
ask queue is about to empty, they pull or raise their ask. The signal is worth money as
a defence against adverse selection, not as a directional bet.

## 7. What I learn

- **Price-time priority** in practice: a book is two sorted maps of queues, and a
  clean design is enough for millions of messages per second.
- **Check the engine against the data**: comparing my book with the exchange's book after
  every message is the test that matters, and it shows the limits of the data
  (the orders deeper than 10 levels are invisible).
- **Random traders already create the signal**: the simulated and the real curves are almost
  the same, so the imbalance signal comes from the queues, not from information.
- **A real signal is not a strategy**: 85% hit rate and still a loss once the spread is paid.
- **Microstructure signals belong to liquidity providers**, which is why
  market makers spend so much on speed: the signal lasts only until the next queue empties.

## 8. How to run

You need a C++17 compiler, CMake, and Python with pandas and matplotlib (`pip install -r requirements.txt`).

```bash
mkdir build && cd build && cmake .. && make && cd ..
./build/test_order_book                     # checks of the matching rules
./build/lob simulate                        # writes data/sim_message.csv and data/sim_orderbook.csv
./build/lob analyse data/sim_message.csv data/sim_orderbook.csv sim
python plots.py                             # charts in results/
```

With the LOBSTER sample of Microsoft (free, from the [LOBSTER website](https://lobsterdata.com/info/DataSamples.php),
or from a copy on Hugging Face):

```bash
URL=https://huggingface.co/datasets/totalorganfailure/lobster-data/resolve/main/LOBSTER_SampleFile_MSFT_2012-06-21_10
curl -L -o data/MSFT_message_10.csv   $URL/MSFT_2012-06-21_34200000_57600000_message_10.csv
curl -L -o data/MSFT_orderbook_10.csv $URL/MSFT_2012-06-21_34200000_57600000_orderbook_10.csv
./build/lob analyse data/MSFT_message_10.csv data/MSFT_orderbook_10.csv lobster
python plots.py