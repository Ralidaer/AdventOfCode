# 🎄 Advent of Code

My solutions to the [Advent of Code](https://adventofcode.com/) puzzles. Day
numbers link to the puzzles and the answers are the ones for my input.

| Year | Solved | Languages |
| :--- | :----- | :-------- |
| [2026](#2026) | 12 of 12 days | C++26, Rust (days 1–3) |
| [2025](#2025) | 12 of 12 days | C++17, Python (days 1, 2, 10) |
| [2024](#2024) | 1 of 25 days | C++17 |

> [!NOTE]
> Puzzle inputs are not part of the repository, as
> [requested by the author of Advent of Code](https://adventofcode.com/about).
> To run a solution, save your input as `input.txt` (and the example from the
> puzzle as `input_example.txt`) in the folder of the day.

## Repository layout

```text
<year>/DayNN/
├── C++/main.cpp        C++ solution
├── Python/dayN.py      Python solution (when available)
├── Rust/               Rust solution (Cargo project, when available)
├── input.txt           puzzle input (not committed)
└── input_example.txt   example from the puzzle (not committed)
```

## Running

**C++ (2024, 2025)** reads `../input_example.txt` and `../input.txt`.
Day 11 of 2025 uses `../input_example_part1.txt` and `../input_example_part2.txt`
instead of a single example file.

```sh
cd 2025/Day01/C++
g++ -std=c++17 -O2 main.cpp -o main && ./main
```

**C++ (2026)** needs GCC 15 or newer and reads `../input.txt` or the file given
as an argument:

```sh
cd 2026/Day01/C++
g++-15 -std=c++26 -O2 main.cpp -o main && ./main
./main ../input_example.txt
```

**Rust (2026)** needs Rust 1.85 or newer:

```sh
cd 2026/Day01/Rust
cargo run --release
cargo run --release -- ../input_example.txt
cargo test
```

**Python (2025)** – Day 10 also needs NumPy, SciPy and PuLP 2.x
(`pip install numpy scipy "pulp<3"`):

```sh
cd 2025/Day01/Python
python3 day1.py
```

## 2026

| Day | Solution | Part 1 | Part 2 |
| :-: | :------- | -----: | -----: |
| [1](https://adventofcode.com/2026/day/1) | [C++](2026/Day01/C++/main.cpp) · [Rust](2026/Day01/Rust/src/main.rs) | `82169685` | `201179790` |
| [2](https://adventofcode.com/2026/day/2) | [C++](2026/Day02/C++/main.cpp) · [Rust](2026/Day02/Rust/src/main.rs) | `3690` | `6115` |
| [3](https://adventofcode.com/2026/day/3) | [C++](2026/Day03/C++/main.cpp) · [Rust](2026/Day03/Rust/src/main.rs) | `398` | `2076` |
| [4](https://adventofcode.com/2026/day/4) | [C++](2026/Day04/C++/main.cpp) | `8046` | `1855` |
| [5](https://adventofcode.com/2026/day/5) | [C++](2026/Day05/C++/main.cpp) | `14845` | `42224328` |
| [6](https://adventofcode.com/2026/day/6) | [C++](2026/Day06/C++/main.cpp) | `1631` | `33,50` |
| [7](https://adventofcode.com/2026/day/7) | [C++](2026/Day07/C++/main.cpp) | `14770,18422` | `10783,16349` |
| [8](https://adventofcode.com/2026/day/8) | [C++](2026/Day08/C++/main.cpp) | `sdpbwhcbpghcssbw` | `dppcsdpghwbsdpgc` |
| [9](https://adventofcode.com/2026/day/9) | [C++](2026/Day09/C++/main.cpp) | `8013614396` | `8745620588` |
| [10](https://adventofcode.com/2026/day/10) | [C++](2026/Day10/C++/main.cpp) | `34749388800` | `616917600` |
| [11](https://adventofcode.com/2026/day/11) | [C++](2026/Day11/C++/main.cpp) | `26325365` | `151371638198060` |
| [12](https://adventofcode.com/2026/day/12) | [C++](2026/Day12/C++/main.cpp) | `941195205437408` | — |

## 2025

| Day | Solution | Part 1 | Part 2 |
| :-: | :------- | -----: | -----: |
| [1](https://adventofcode.com/2025/day/1) | [C++](2025/Day01/C++/main.cpp) · [Python](2025/Day01/Python/day1.py) | `1105` | `6599` |
| [2](https://adventofcode.com/2025/day/2) | [C++](2025/Day02/C++/main.cpp) · [Python](2025/Day02/Python/day2.py) | `32976912643` | `54446379122` |
| [3](https://adventofcode.com/2025/day/3) | [C++](2025/Day03/C++/main.cpp) | `17244` | `171435596092638` |
| [4](https://adventofcode.com/2025/day/4) | [C++](2025/Day04/C++/main.cpp) | `1523` | `9290` |
| [5](https://adventofcode.com/2025/day/5) | [C++](2025/Day05/C++/main.cpp) | `868` | `354143734113772` |
| [6](https://adventofcode.com/2025/day/6) | [C++](2025/Day06/C++/main.cpp) | `5784380717354` | `7996218225744` |
| [7](https://adventofcode.com/2025/day/7) | [C++](2025/Day07/C++/main.cpp) | `1550` | `9897897326778` |
| [8](https://adventofcode.com/2025/day/8) | [C++](2025/Day08/C++/main.cpp) | `46398` | `8141888143` |
| [9](https://adventofcode.com/2025/day/9) | [C++](2025/Day09/C++/main.cpp) | `4769758290` | `1588990708` |
| [10](https://adventofcode.com/2025/day/10) | [C++](2025/Day10/C++/main.cpp) · [Python](2025/Day10/Python/day10.py) | `466` | `17214`[^python] |
| [11](https://adventofcode.com/2025/day/11) | [C++](2025/Day11/C++/main.cpp) | `534` | `499645520864100` |
| [12](https://adventofcode.com/2025/day/12) | [C++](2025/Day12/C++/main.cpp) | `546` | — |

## 2024

| Day | Solution | Part 1 | Part 2 |
| :-: | :------- | -----: | -----: |
| [1](https://adventofcode.com/2024/day/1) | [C++](2024/Day01/C++/main.cpp) | `765748` | `27732508` |

## License

The solutions are licensed under the [MIT License](LICENSE). The puzzles, their
text and the inputs belong to [Advent of Code](https://adventofcode.com/) and are
not part of this repository.

[^python]: The C++ solution solves part 2 only for the example; the answer
    comes from the Python solution.
