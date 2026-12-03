#include "../src/gorilla_ts.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>
#include <string>
#include <ctime>

// encodes ts, decodes it with the same count and checks both vectors are equal
static void roundtrip(const std::vector<int64_t> &ts, const std::string &name)
{
    BitWriter w;
    encode_timestamps(ts, w);
    BitReader r(w.words());
    std::vector<int64_t> out = decode_timestamps(r, ts.size());
    if (out != ts)
    {
        std::cout << "Failed in test-> " << name << "\n";
        for (size_t i = 0; i < ts.size(); i++)
        {
            if (i >= out.size() || out[i] != ts[i])
            {
                std::cout << "First difference at i=" << i
                          << "\nCorrect value=" << ts[i]
                          << "\nIncorrect value got=" << (i < out.size() ? out[i] : -1) << "\n";
                break;
            }
        }
    }
    assert(out == ts);
}

int main()
{

    // sizes with no D values (special branches)
    {
        roundtrip({}, "empty");
        roundtrip({1000}, "one timestamp");
        roundtrip({1000, 1060}, "two timestamps");
    }

    // regular 60 unit interval, last point arrives 1 unit late, D = 0, 0, 1
    {
        roundtrip({1000, 1060, 1120, 1180, 1241}, "one late point");
    }

    // gap changes then stays constant, gaps 60, 120, 120 so D = 60, 0
    {
        roundtrip({1000, 1060, 1180, 1300}, "changing gap");
    }

    // long constant interval, every D is 0, also prints the compression
    {
        std::vector<int64_t> ts;
        for (int i = 0; i < 1000; i++)
            ts.push_back(1700000000000LL + 60LL * i);
        roundtrip(ts, "constant interval");
        BitWriter w;
        encode_timestamps(ts, w);
        // expected 64 + 64 + 998 = 1126 bits, rounded up to 18 words = 1152 bits
        std::cout << "Constant interval-> " << w.words().size() * 64
                  << " bits (including padding) for " << ts.size()
                  << " points, vs " << ts.size() * 64 << " raw\n";
    }

    // edge cases
    // both sides of every bucket edge, plus the 64 bit fallback
    // ts = {0, gap, 2*gap + D} makes the single encoded D exactly the edge value
    {
        int64_t edges[] = {1, -1, 64, 65, -63, -64, 256, 257, -255, -256,
                           2048, 2049, -2047, -2048, 1000000, -1000000};
        for (int64_t D : edges)
        {
            int64_t gap = 5000;
            std::vector<int64_t> ts = {0, gap, 2 * gap + D};
            roundtrip(ts, "bucket edge D=" + std::to_string(D));
        }
    }

    // negative timestamps which rise and then go back in time, mixed gaps and negative D values in different buckets
    // gaps 1000, 500, -100, -6400 and D = -500, -600, -6300
    // -500 and -600 go in 12 bit bucket and -6300 goes to 64 bit fallback
    {
        roundtrip({-5000, -4000, -3500, -3600, -10000}, "negative and mixed");
    }

    // random sequences with a base gap of 1000 plus some variation
    {
        auto seed = time(0);
        std::mt19937_64 rng(seed);
        for (int trial = 0; trial < 100; trial++)
        {
            std::vector<int64_t> ts;
            int64_t t = 1700000000000LL;
            int len = (int)(rng() % 100);
            for (int i = 0; i < len; i++)
            {
                int64_t step = 1000;
                int kind = (int)(rng() % 10);
                // 50% exact gap, 20% off by up to 100, 20% off by up to 2500, 10% huge jump
                if (kind < 5)
                    step += 0;
                else if (kind < 7)
                    step += (int64_t)(rng() % 200) - 100;
                else if (kind < 9)
                    step += (int64_t)(rng() % 5000) - 2500;
                else
                    step += (int64_t)(rng() % 10000000);
                t += step;
                ts.push_back(t);
            }
            roundtrip(ts, "random, seed=" + std::to_string(seed) +
                              ", trial=" + std::to_string(trial));
        }
    }

    std::cout << "Timestamp encode and decode works\n";
}