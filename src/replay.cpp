#include "replay.h"

void seed(OrderBook& book, const StartBook& start) {
    long id = -1;
    for (auto& level : start.bids) book.add_limit(id--, 1, level.first, level.second);
    for (auto& level : start.asks) book.add_limit(id--, -1, level.first, level.second);
}

void apply(OrderBook& book, const Message& m) {
    switch (m.type) {
        case 1:   // new limit order
            book.add_limit(m.id, m.side, m.price, m.size);
            break;
        case 2:   // partial cancel
        case 4:   // execution: someone hit this resting order
            if (!book.reduce(m.id, m.size)) book.reduce_at_price(m.side, m.price, m.size);
            break;
        case 3:   // full cancel
            if (!book.cancel(m.id)) book.reduce_at_price(m.side, m.price, m.size);
            break;
        default:  // 5 = hidden execution, 6 = cross, 7 = halt: the visible book does not change
            break;
    }
}
