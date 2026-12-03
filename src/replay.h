#pragma once
#include "feed.h"
#include "order_book.h"

// Puts the orders of the first orderbook row in our book.
// We do not know their ids, so we give them negative ids.
void seed(OrderBook& book, const StartBook& start);

// Applies one message of the feed to our book.
void apply(OrderBook& book, const Message& m);
