#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <numeric>
#include <optional>
#include <print>
#include <regex>
#include <span>
#include <stdckdint.h>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using Coordinates = std::pair<int64_t, int64_t>;

struct Rational {
  int64_t num = 0;
  int64_t den = 1;

  Rational() = default;
  Rational(int64_t n, int64_t d = 1) : num(n), den(d) {  // NOLINT
    if (den == 0) {
      throw std::runtime_error("Division by zero");
    }
    if (den < 0) {
      num = -num;
      den = -den;
    }
    const int64_t g = std::gcd(num, den);
    if (g > 1) {
      num /= g;
      den /= g;
    }
  }

  static int64_t Mul(int64_t a, int64_t b) {
    int64_t r = 0;
    if (ckd_mul(&r, a, b)) {
      throw std::overflow_error("Rational overflow");
    }
    return r;
  }
  static int64_t Add(int64_t a, int64_t b) {
    int64_t r = 0;
    if (ckd_add(&r, a, b)) {
      throw std::overflow_error("Rational overflow");
    }
    return r;
  }

  bool IsZero() const { return num == 0; }
  Rational operator-(Rational const &o) const {
    const int64_t g = std::gcd(den, o.den);
    return {Add(Mul(num, o.den / g), Mul(-o.num, den / g)), Mul(den / g, o.den)};
  }
  Rational operator*(Rational const &o) const {
    const int64_t g1 = std::gcd(num, o.den);
    const int64_t g2 = std::gcd(o.num, den);
    return {Mul(num / (g1 ? g1 : 1), o.num / (g2 ? g2 : 1)),
            Mul(den / (g2 ? g2 : 1), o.den / (g1 ? g1 : 1))};
  }
  Rational operator/(Rational const &o) const {
    return *this * Rational(o.den, o.num);
  }
};

// Exact sparse Gauss-Jordan elimination; keeps every pivot row fully reduced
// so that a variable is uniquely determined iff its pivot row has no other
// variables left.
class LinearSystem {
 public:
  using Row = std::map<size_t, Rational>;

  void AddEquation(Row row, Rational rhs) {
    while (true) {
      auto it = std::find_if(row.begin(), row.end(), [this](auto const &kv) {
        return pivots_.contains(kv.first);
      });
      if (it == row.end()) {
        break;
      }
      const auto [col, factor] = *it;
      auto const &[pivot_row, pivot_rhs] = pivots_.at(col);
      Subtract(row, pivot_row, factor);
      rhs = rhs - factor * pivot_rhs;
    }
    if (row.empty()) {
      if (!rhs.IsZero()) {
        throw std::runtime_error("Inconsistent instructions");
      }
      return;
    }

    const auto [col, lead] = *row.begin();
    for (auto &[_, v] : row) {
      v = v / lead;
    }
    rhs = rhs / lead;

    for (auto &[_, pivot] : pivots_) {
      auto &[pivot_row, pivot_rhs] = pivot;
      auto found = pivot_row.find(col);
      if (found == pivot_row.end()) {
        continue;
      }
      const Rational factor = found->second;
      Subtract(pivot_row, row, factor);
      pivot_rhs = pivot_rhs - factor * rhs;
    }
    pivots_.emplace(col, std::make_pair(std::move(row), rhs));
  }

  std::optional<Rational> Value(size_t variable) const {
    auto it = pivots_.find(variable);
    if (it == pivots_.end() || it->second.first.size() != 1) {
      return std::nullopt;
    }
    return it->second.second;
  }

 private:
  static void Subtract(Row &target, Row const &source, Rational factor) {
    for (auto const &[k, v] : source) {
      Rational updated = target[k] - factor * v;
      if (updated.IsZero()) {
        target.erase(k);
      } else {
        target[k] = updated;
      }
    }
  }

  std::map<size_t, std::pair<Row, Rational>> pivots_;
};

struct Instruction {
  enum class Type { At, Offset, Between } type;
  Coordinates value{0, 0};
  std::string first;
  std::string second;
};

struct LocationInstructions {
  // A location may be described by several instructions.
  std::vector<std::pair<std::string, Instruction>> instructions;

  explicit LocationInstructions(std::vector<std::string> const &rows) {
    static const std::regex at_re(R"(^([A-Z]+) is at (-?\d+),(-?\d+)$)");
    static const std::regex offset_re(
        R"(^([A-Z]+) is ([-+]\d+),([-+]\d+) from ([A-Z]+)$)");
    static const std::regex between_re(
        R"(^([A-Z]+) is between ([A-Z]+) and ([A-Z]+)$)");

    for (auto const &row : rows) {
      if (row.empty()) {
        continue;
      }
      std::smatch m;
      Instruction instruction;
      if (std::regex_match(row, m, at_re)) {
        instruction.type = Instruction::Type::At;
        instruction.value = {std::stoll(m[2]), std::stoll(m[3])};
      } else if (std::regex_match(row, m, offset_re)) {
        instruction.type = Instruction::Type::Offset;
        instruction.value = {std::stoll(m[2]), std::stoll(m[3])};
        instruction.first = m[4];
      } else if (std::regex_match(row, m, between_re)) {
        instruction.type = Instruction::Type::Between;
        instruction.first = m[2];
        instruction.second = m[3];
      } else {
        std::println("Wrong format!!! {}", row);
        continue;
      }
      instructions.emplace_back(m[1], instruction);
    }
  }

  // Follows the instructions forwards only, as described in the puzzle.
  std::optional<Coordinates> Locate(std::string const &name) const {
    std::unordered_map<std::string, Coordinates> known;
    bool changed = true;
    while (changed) {
      changed = false;
      for (auto const &[target, instruction] : instructions) {
        if (known.contains(target)) {
          continue;
        }
        switch (instruction.type) {
          case Instruction::Type::At:
            known[target] = instruction.value;
            changed = true;
            break;
          case Instruction::Type::Offset: {
            auto const from = known.find(instruction.first);
            if (from != known.end()) {
              known[target] = {from->second.first + instruction.value.first,
                               from->second.second + instruction.value.second};
              changed = true;
            }
            break;
          }
          case Instruction::Type::Between: {
            auto const a = known.find(instruction.first);
            auto const b = known.find(instruction.second);
            if (a != known.end() && b != known.end()) {
              auto const [x1, y1] = a->second;
              auto const [x2, y2] = b->second;
              if ((x1 + x2) % 2 != 0 || (y1 + y2) % 2 != 0) {
                std::println("Warning: {} is not on integer coordinates",
                             target);
              }
              known[target] = {(x1 + x2) / 2, (y1 + y2) / 2};
              changed = true;
            }
            break;
          }
        }
      }
    }
    auto const it = known.find(name);
    if (it == known.end()) {
      return std::nullopt;
    }
    return it->second;
  }

  // Treats every instruction as a linear equation, so locations can also be
  // deduced backwards (e.g. an endpoint from a known midpoint).
  std::optional<Coordinates> Deduce(std::string const &name) const {
    std::unordered_map<std::string, size_t> ids;
    const auto id = [&ids](std::string const &n) {
      return ids.emplace(n, ids.size()).first->second;
    };

    std::array<LinearSystem, 2> systems;
    for (auto const &[target, instruction] : instructions) {
      for (int axis = 0; axis < 2; ++axis) {
        const int64_t value =
            axis == 0 ? instruction.value.first : instruction.value.second;
        LinearSystem::Row row;
        switch (instruction.type) {
          case Instruction::Type::At:
            row[id(target)] = 1;
            systems[axis].AddEquation(row, value);
            break;
          case Instruction::Type::Offset:
            row[id(target)] = 1;
            row[id(instruction.first)] = row[id(instruction.first)] - 1;
            systems[axis].AddEquation(row, value);
            break;
          case Instruction::Type::Between:
            row[id(target)] = 2;
            row[id(instruction.first)] = row[id(instruction.first)] - 1;
            row[id(instruction.second)] = row[id(instruction.second)] - 1;
            systems[axis].AddEquation(row, 0);
            break;
        }
      }
    }

    auto const it = ids.find(name);
    if (it == ids.end()) {
      return std::nullopt;
    }
    auto const x = systems[0].Value(it->second);
    auto const y = systems[1].Value(it->second);
    if (!x || !y || x->den != 1 || y->den != 1) {
      return std::nullopt;
    }
    return Coordinates{x->num, y->num};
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
  std::println("AoC 2026 - Day 7");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const instructions = LocationInstructions(ReadInput(input_file));

    if (auto const location = instructions.Locate("SHOVEL")) {
      std::println("Part 1 - {},{}", location->first, location->second);
    } else {
      std::println("Part 1 - SHOVEL cannot be located");
    }

    if (auto const location = instructions.Deduce("X")) {
      std::println("Part 2 - {},{}", location->first, location->second);
    } else {
      std::println("Part 2 - X cannot be determined");
    }
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
