// Small checks of the matching rules. Run: ./test_order_book
#include <cassert>
#include <cstdio>
#include "../src/order_book.h"

int main() {
    // Two sellers at 101: order 1 arrives first, so it trades first (time priority).
    OrderBook book;
    book.add_limit(1, -1, 101, 100);
    book.add_limit(2, -1, 101, 200);
    book.add_limit(3, -1, 102, 500);
    book.add_limit(4, 1, 99, 300);
    assert(book.best_bid() == 99 && book.best_ask() == 101);
    assert(book.ask_size() == 300);

    // A market buy of 150 takes all of order 1 and 50 of order 2.
    auto fills = book.add_market(1, 150);
    assert(fills.size() == 2);
    assert(fills[0].resting_id == 1 && fills[0].size == 100);
    assert(fills[1].resting_id == 2 && fills[1].size == 50);
    assert(book.ask_size() == 150);

    // A buy limit at 102 for 400 clears 101 (150 left) then takes 250 at 102 (price priority).
    fills = book.add_limit(5, 1, 102, 400);
    assert(fills.size() == 2 && fills[1].price == 102 && fills[1].size == 250);
    assert(book.best_ask() == 102 && book.ask_size() == 250);

    // A limit that does not cross just waits in the book.
    book.add_limit(6, 1, 100, 100);
    assert(book.best_bid() == 100);

    // Cancel and partial cancel.
    assert(book.cancel(6));
    assert(book.best_bid() == 99);
    assert(!book.cancel(6));
    assert(book.reduce(4, 100) && book.bid_size() == 200);

    printf("All order book tests pass.\n");
    return 0;
}
