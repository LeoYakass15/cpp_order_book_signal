#pragma once
#include <string>
#include <vector>
#include "feed.h"

// Order book imbalance at the best prices, between -1 (only sellers) and +1 (only buyers).
double imbalance(const Top& t);

// Weighted mid: the mid, pulled towards the side with less volume.
double weighted_mid(const Top& t);

// Tests whether the imbalance predicts the next move of the mid,
// runs a small backtest, and writes the CSV files in results/.
void study_signal(const std::vector<Top>& tops, const std::string& name);
