// backtester.cpp
// Compile: g++ -std=c++17 -O2 backtester.cpp -o backtester
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>

using namespace std;

// Simple CSV loader: expects header and at least columns: Date,Open,High,Low,Close,Volume
vector<double> load_close_prices(const string &path) {
    vector<double> closes;
    ifstream in(path);
    if (!in) {
        cerr << "Failed to open " << path << "\n";
        return closes;
    }
    string line;
    getline(in, line); // skip header
    while (getline(in, line)) {
        if (line.empty()) continue;
        // naive CSV split by comma
        stringstream ss(line);
        string token;
        vector<string> cols;
        while (getline(ss, token, ',')) cols.push_back(token);
        if (cols.size() < 5) continue;
        // assume Close is 4th index (Date,Open,High,Low,Close,...)
        // tolerant: find last numeric col as close
        string close_str = cols[4];
        try {
            double c = stod(close_str);
            closes.push_back(c);
        } catch(...) { continue; }
    }
    return closes;
}

// compute SMA with O(n)
vector<double> sma(const vector<double>& data, int window) {
    vector<double> out(data.size(), NAN);
    if (window <= 0 || (int)data.size() < window) return out;
    double sum = 0.0;
    for (int i = 0; i < (int)data.size(); ++i) {
        sum += data[i];
        if (i >= window) sum -= data[i - window];
        if (i >= window - 1) out[i] = sum / window;
    }
    return out;
}

// Backtest simple SMA crossover: go long when fast > slow, exit when fast < slow
struct Trade { int entry_idx; int exit_idx; double entry_price; double exit_price; double pnl; };
vector<Trade> backtest_sma_crossover(const vector<double>& price, const vector<double>& fast, const vector<double>& slow) {
    vector<Trade> trades;
    bool in_pos = false;
    int entry_idx = -1;
    double entry_price = 0.0;
    for (int i = 0; i < (int)price.size(); ++i) {
        if (!isnan(fast[i]) && !isnan(slow[i])) {
            if (!in_pos && fast[i] > slow[i]) {
                // enter at next open/price (here: use price[i])
                in_pos = true; entry_idx = i; entry_price = price[i];
            } else if (in_pos && fast[i] < slow[i]) {
                // exit
                double exit_price = price[i];
                Trade t{entry_idx, i, entry_price, exit_price, exit_price - entry_price};
                trades.push_back(t);
                in_pos = false;
            }
        }
    }
    // close any open position at last price
    if (in_pos) {
        int i = price.size()-1;
        double exit_price = price[i];
        Trade t{entry_idx, i, entry_price, exit_price, exit_price - entry_price};
        trades.push_back(t);
    }
    return trades;
}

// simple PnL metrics
double total_pnl(const vector<Trade>& trades) {
    double s = 0.0; for (auto &t: trades) s += t.pnl; return s;
}

int main(int argc, char** argv){
    if (argc < 2) {
        cout << "Usage: " << argv[0] << " <historical.csv>\n";
        return 0;
    }
    string csv = argv[1];
    auto prices = load_close_prices(csv);
    if (prices.empty()) { cerr << "No prices loaded.\n"; return 1; }
    // windows
    int fast_w = 10, slow_w = 50;
    auto fast = sma(prices, fast_w);
    auto slow = sma(prices, slow_w);
    auto trades = backtest_sma_crossover(prices, fast, slow);
    cout << "Loaded " << prices.size() << " rows. Trades: " << trades.size() << "\n";
    cout << "Total PnL (price diff): " << total_pnl(trades) << "\n";
    for (auto &t: trades) {
        cout << "Entry idx " << t.entry_idx << " price " << t.entry_price
             << " -> Exit idx " << t.exit_idx << " price " << t.exit_price
             << " pnl " << t.pnl << "\n";
    }
    return 0;
}
