ChronoTSDB

A compressed time-series storage engine in C++20, based on the compression scheme from Facebook's Gorilla paper.

Project Overview

Time-series data (sensor readings, market ticks, metrics) arrives as (timestamp, value) pairs, and storing each pair raw takes 128 bits. In practice timestamps are usually evenly spaced and consecutive values are usually close, so most points can be stored in a few bits. This project implements the compression described in Section 4.1 of Gorilla: A Fast, Scalable, In-Memory Time Series Database (Pelkonen et al., VLDB 2015), and will build block storage and time-range queries on top of it.

Paper: https://www.vldb.org/pvldb/vol8/p1816-teller.pdf

TABLE OF CONTENTS

•Features

•Technical Methodology

•Installation & Usage

•Code Structure


FEATURES

•Bit Stream: Packs fields of any width from 1 to 64 bits back to back, splitting fields across 64-bit word boundaries when needed.

•Timestamp Compression: Delta-of-delta encoding with a prefix code, storing a regular timestamp in 1 bit.

•Lossless: Any sequence of int64_t timestamps decodes to exactly the input, including negative and irregular ones.

•Tested: Exhaustive and randomized tests, all run under AddressSanitizer and UndefinedBehaviorSanitizer.

•In Progress: XOR compression for double values, on-disk block storage and time-range queries.


TECHNICAL METHODOLOGY

The engine is built in layers, each using the one below it:

1. The Bit Stream (src/bitstream.h)

•Problem: Memory works in whole bytes and words, but compressed data is a sequence of fields of arbitrary bit widths, such as a 1-bit flag followed by a 7-bit number.

•Solution: BitWriter writes fields into 64-bit words, most significant bit first. When a field does not fit in the space left in the current word, its top part goes at the end of that word and the rest at the start of the next one. BitReader reads the fields back in the same order and joins split fields back together.

•Edge Cases: Bits above the requested width are masked off, so callers can pass unmasked values. A width of 64 is handled without shifting by 64, which is undefined behavior in C++. A width of 0 writes and reads nothing.

2. The Timestamp Encoder (src/gorilla_ts.h)

•Problem: Raw timestamps take 64 bits each, even though regular data has nearly the same gap between every pair.

•Solution: The encoder stores the first timestamp and the first gap as 64 raw bits each. For every later timestamp it stores only the change in gap, D = (t[i] - t[i-1]) - (t[i-1] - t[i-2]), which is almost always 0 on regular data. Each D is written with a prefix code:

&emsp;&emsp;•D = 0: prefix 0, no payload (1 bit)
  
&emsp;&emsp;•D from -63 to 64: prefix 10, then D + 63 in 7 bits (9 bits)
  
&emsp;&emsp;•D from -255 to 256: prefix 110, then D + 255 in 9 bits (12 bits)
  
&emsp;&emsp;•D from -2047 to 2048: prefix 1110, then D + 2047 in 12 bits (16 bits)
  
&emsp;&emsp;•Anything else: prefix 1111, then D in 64 raw bits (68 bits)
  

•Bias: Adding a fixed bias makes every payload non-negative, so no sign extension is needed when decoding.

•Fallback: The paper uses a 32-bit fallback; this uses 64 bits so that any int64_t sequence round-trips exactly.

•Result: 1,000 timestamps at a constant interval compress from 64,000 bits to 1,152 bits (18 words, including padding). This is the best case for the scheme; irregular data compresses less.

3. Next Layers (Planned)

•Value Compression: XOR each double with the previous one and store only the bits that changed (Section 4.1.2 of the paper).

•Block Storage: Group points into blocks with a header (count, first and last timestamp) and write them to disk.

•Range Queries: Skip blocks outside the requested time range, then read blocks with mmap.

•Benchmarks: Compression ratio and speed on real data.

INSTALLATION & USAGE

Prerequisites

•g++ 10 or newer (C++20)

•Linux, or WSL on Windows

Running the Project

1. Clone the repository:

```bash
git clone https://github.com/yash7090/chronotsdb.git
cd chronotsdb
```

2. Build and run the bit stream tests:

```bash
g++ -std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined tests/test_bitstream.cpp -o test_bitstream
./test_bitstream
```

Output:
```bash
Bit read and write works
```

3. Build and run the timestamp tests:

```bash
g++ -std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined tests/test_gorilla_ts.cpp -o test_gorilla_ts
./test_gorilla_ts
```

Output:
```bash
Constant interval-> 1152 bits (including padding) for 1000 points, vs 64000 raw
Timestamp encode and decode works
```


CODE STRUCTURE

•src/bitstream.h: BitWriter and BitReader

•src/gorilla_ts.h: encode_timestamps and decode_timestamps

•tests/test_bitstream.cpp:

&emsp;&emsp;•Fields within one word, split across two words, and ending exactly on a word boundary
  
&emsp;&emsp;•64-bit fields at the start and in the middle of a word
  
&emsp;&emsp;•Values with bits set above the requested width
  
&emsp;&emsp;•An exhaustive sweep of every starting offset (0 to 63) and width (1 to 64): 4,096 cases
  
&emsp;&emsp;•10,000 random fields of random widths, and zero-width reads and writes
  

•tests/test_gorilla_ts.cpp:

&emsp;&emsp;•Empty input, one timestamp and two timestamps
  
&emsp;&emsp;•Constant, slightly irregular and changing gaps
  
&emsp;&emsp;•Values on both sides of every bucket boundary, and the 64-bit fallback
  
&emsp;&emsp;•Negative timestamps and gaps
  
&emsp;&emsp;•200 random sequences mixing constant gaps, small and medium variation and large jumps
