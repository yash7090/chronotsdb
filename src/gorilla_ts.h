#pragma once
#include "bitstream.h"
#include <vector>
#include <cstdint>

inline void encode_timestamps(const std::vector<int64_t> &ts, BitWriter &w)
{
    int64_t pre_del = 0;
    if (ts.size() == 0)
    {
        return;
    }
    else if (ts.size() == 1)
    {
        w.write_bits(uint64_t(ts[0]), 64);
    }
    else if (ts.size() == 2)
    {
        pre_del = ts[1] - ts[0];
        w.write_bits(uint64_t(ts[0]), 64);
        w.write_bits(uint64_t(pre_del), 64);
    }
    else
    {
        pre_del = ts[1] - ts[0];
        w.write_bits(uint64_t(ts[0]), 64);
        w.write_bits(uint64_t(pre_del), 64);
        for (uint64_t i = 2; i < ts.size(); i++)
        {
            int64_t del = ts[i] - ts[i - 1];
            int64_t D = del - pre_del;
            if (D == 0)
            {
                w.write_bits(uint64_t(D), 1);
            }
            else if (-63 <= D && D <= 64)
            {
                w.write_bits(0b10, 2);
                w.write_bits(uint64_t(D + 63), 7);
            }
            else if (-255 <= D && D <= 256)
            {
                w.write_bits(0b110, 3);
                w.write_bits(uint64_t(D + 255), 9);
            }
            else if (-2047 <= D && D <= 2048)
            {
                w.write_bits(0b1110, 4);
                w.write_bits(uint64_t(D + 2047), 12);
            }
            else
            {
                w.write_bits(0b1111, 4);
                w.write_bits(uint64_t(D), 64);
            }
            pre_del = del;
        }
    }
}

inline std::vector<int64_t> decode_timestamps(BitReader &r, size_t count)
{
    std::vector<int64_t> ts;
    if (count == 0)
    {
        return ts;
    }
    else if (count == 1)
    {
        ts.push_back(int64_t(r.read_bits(64)));
    }
    else if (count == 2)
    {
        int64_t base = int64_t(r.read_bits(64));
        ts.push_back(base);
        int64_t pre_del = int64_t(r.read_bits(64));
        ts.push_back(base + pre_del);
    }
    else
    {
        int64_t base = int64_t(r.read_bits(64));
        ts.push_back(base);
        int64_t pre_del = int64_t(r.read_bits(64));
        ts.push_back(base + pre_del);
        for (uint64_t i = 2; i < count; i++)
        {
            int c1 = 0;
            while (c1 < 4 && r.read_bits(1) != 0)
            {
                c1++;
            }
            if (c1 == 0)
            {
                ts.push_back(ts.back() + pre_del);
            }
            else if (c1 == 1)
            {
                int64_t D = int64_t(r.read_bits(7)) - 63;
                ts.push_back(ts.back() + pre_del + D);
                pre_del += D;
            }
            else if (c1 == 2)
            {
                int64_t D = int64_t(r.read_bits(9)) - 255;
                ts.push_back(ts.back() + pre_del + D);
                pre_del += D;
            }
            else if (c1 == 3)
            {
                int64_t D = int64_t(r.read_bits(12)) - 2047;
                ts.push_back(ts.back() + pre_del + D);
                pre_del += D;
            }
            else
            {
                int64_t D = int64_t(r.read_bits(64));
                ts.push_back(ts.back() + pre_del + D);
                pre_del += D;
            }
        }
    }
    return ts;
}