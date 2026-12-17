#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <print>
#include <regex>
#include <span>
#include <stdckdint.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using Int = __int128;
// Inclusive interval of accumulator values; kInfinity marks an unbounded end.
using Interval = std::pair<Int, Int>;
constexpr Int kInfinity = static_cast<Int>(1) << 100;

// Merges overlapping or adjacent intervals of a list sorted by lower bound.
std::vector<Interval> Coalesce(std::vector<Interval> const &sorted) {
  std::vector<Interval> result;
  result.reserve(sorted.size());
  for (auto const &[lo, hi] : sorted) {
    if (lo > hi) {
      continue;
    }
    if (!result.empty() && lo <= result.back().second + 1) {
      result.back().second = std::max(result.back().second, hi);
    } else {
      result.emplace_back(lo, hi);
    }
  }
  return result;
}

std::vector<Interval> Intersect(std::vector<Interval> const &intervals,
                                Interval const &range) {
  std::vector<Interval> result;
  for (auto const &[lo, hi] : intervals) {
    const Int new_lo = std::max(lo, range.first);
    const Int new_hi = std::min(hi, range.second);
    if (new_lo <= new_hi) {
      result.emplace_back(new_lo, new_hi);
    }
  }
  return result;
}

struct Instruction {
  enum class Operation { Add, SubtractFrom } operation;
  int64_t value = 0;
  enum class Condition { None, Less, Greater } condition = Condition::None;
  int64_t threshold = 0;

  bool ShouldRun(int64_t acc) const {
    switch (condition) {
    case Condition::Less:
      return acc < threshold;
    case Condition::Greater:
      return acc > threshold;
    case Condition::None:
      break;
    }
    return true;
  }

  int64_t Apply(int64_t acc) const {
    if (!ShouldRun(acc)) {
      return acc;
    }
    int64_t result = 0;
    const bool overflow = operation == Operation::Add
                              ? ckd_add(&result, acc, value)
                              : ckd_sub(&result, value, acc);
    if (overflow) {
      throw std::overflow_error("Accumulator overflow");
    }
    return result;
  }

  // Accumulator values for which the instruction runs, and for which it does
  // not.
  std::pair<Interval, std::optional<Interval>> Regions() const {
    switch (condition) {
    case Condition::Less:
      return {{-kInfinity, Int{threshold} - 1}, Interval{threshold, kInfinity}};
    case Condition::Greater:
      return {{Int{threshold} + 1, kInfinity}, Interval{-kInfinity, threshold}};
    case Condition::None:
      break;
    }
    return {{-kInfinity, kInfinity}, std::nullopt};
  }

  // All accumulator values before the instruction that lead to a value in
  // `outputs` after it. `outputs` must be sorted and disjoint, and so is the
  // result; everything runs in linear time.
  std::vector<Interval> Preimage(std::vector<Interval> const &outputs) const {
    const auto clamp = [](Int v) {
      return std::max(-kInfinity, std::min(kInfinity, v));
    };
    // Undoing an addition keeps the order of the intervals, undoing a
    // subtraction from a constant reverses it.
    std::vector<Interval> inverted;
    inverted.reserve(outputs.size());
    if (operation == Operation::Add) {
      for (auto const &[lo, hi] : outputs) {
        inverted.emplace_back(lo == -kInfinity ? lo : clamp(lo - value),
                              hi == kInfinity ? hi : clamp(hi - value));
      }
    } else {
      for (auto it = outputs.rbegin(); it != outputs.rend(); ++it) {
        auto const &[lo, hi] = *it;
        inverted.emplace_back(hi == kInfinity ? -kInfinity : clamp(value - hi),
                              lo == -kInfinity ? kInfinity : clamp(value - lo));
      }
    }
    auto const [run, skip] = Regions();
    auto const ran = Intersect(inverted, run);
    if (!skip) {
      return Coalesce(ran);
    }
    auto const unchanged = Intersect(outputs, *skip);
    std::vector<Interval> merged;
    merged.reserve(ran.size() + unchanged.size());
    std::ranges::merge(ran, unchanged, std::back_inserter(merged));
    return Coalesce(merged);
  }
};

struct LogisticsSoftware {
  std::vector<Instruction> instructions;

  explicit LogisticsSoftware(std::vector<std::string> const &rows) {
    static const std::regex instruction_re(
        R"(^acc = (?:acc \+ (-?\d+)|(-?\d+) - acc)(?: if acc ([<>]) (-?\d+))?$)");

    for (auto const &row : rows) {
      if (row.empty()) {
        continue;
      }
      std::smatch m;
      if (!std::regex_match(row, m, instruction_re)) {
        std::println("Wrong format!!! {}", row);
        continue;
      }
      Instruction instruction;
      if (m[1].matched) {
        instruction.operation = Instruction::Operation::Add;
        instruction.value = std::stoll(m[1]);
      } else {
        instruction.operation = Instruction::Operation::SubtractFrom;
        instruction.value = std::stoll(m[2]);
      }
      if (m[3].matched) {
        instruction.condition = m[3] == "<" ? Instruction::Condition::Less
                                            : Instruction::Condition::Greater;
        instruction.threshold = std::stoll(m[4]);
      }
      instructions.push_back(instruction);
    }
  }

  int64_t Run(int64_t item_number) const {
    int64_t acc = item_number;
    for (auto const &instruction : instructions) {
      acc = instruction.Apply(acc);
    }
    return acc;
  }

  // Runs the program backwards over sets of intervals; returns nullopt when
  // infinitely many inputs produce `output`.
  std::optional<Int> CountInputsProducing(int64_t output) const {
    std::vector<Interval> values{{output, output}};
    for (auto it = instructions.rbegin(); it != instructions.rend(); ++it) {
      values = it->Preimage(values);
    }
    Int count = 0;
    for (auto const &[lo, hi] : values) {
      if (lo == -kInfinity || hi == kInfinity) {
        return std::nullopt;
      }
      count += hi - lo + 1;
    }
    return count;
  }
};

std::vector<std::string> ReadInput(const std::filesystem::path &input_file) {
  std::ifstream input_file_stream(input_file);
  if (!input_file_stream) {
    throw std::runtime_error("Could not open input file: " +
                             input_file.string());
  }

  std::vector<std::string> result;
  std::string row;
  while (std::getline(input_file_stream, row)) {
    if (!row.empty() && row.back() == '\r') {
      row.pop_back();
    }
    result.push_back(row);
  }
  return result;
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 11");

  try {
    const std::filesystem::path input =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const software = LogisticsSoftware(ReadInput(input));

    std::println("Part 1 - {}", software.Run(2026));

    if (auto const count = software.CountInputsProducing(2026)) {
      std::println("Part 2 - {}", *count);
    } else {
      std::println("Part 2 - infinitely many location IDs");
    }
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
