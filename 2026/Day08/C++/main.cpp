#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <print>
#include <ranges>
#include <regex>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

struct PasswordParameters {
  std::string seed;
  uint64_t start = 0;  // 1-based
  uint64_t length = 0;

  explicit PasswordParameters(std::vector<std::string> const &rows) {
    static const std::regex seed_re(R"(^Seed: ([a-z]+)$)");
    static const std::regex start_re(R"(^Password start: (\d+)$)");
    static const std::regex length_re(R"(^Password length: (\d+)$)");

    for (auto const &row : rows) {
      if (row.empty()) {
        continue;
      }
      std::smatch m;
      if (std::regex_match(row, m, seed_re)) {
        seed = m[1];
      } else if (std::regex_match(row, m, start_re)) {
        start = std::stoull(m[1]);
      } else if (std::regex_match(row, m, length_re)) {
        length = std::stoull(m[1]);
      } else {
        std::println("Wrong format!!! {}", row);
      }
    }
    if (seed.empty() || start == 0 || length == 0) {
      throw std::runtime_error("Missing seed, password start or length");
    }
    // With a single letter the second step would copy a letter that does not
    // exist yet, and LetterAt would never finish.
    if (seed.size() < 2) {
      throw std::runtime_error("Seed must have at least two letters");
    }
  }

  // Maps a (1-based) position in the extended string back to the position it
  // was copied from, until it lands inside the seed. Step k appends letters
  // at positions L(k-1)+1..L(k-1)+k, where L(k) = |seed| + k(k+1)/2, and the
  // j-th of them (0-based) is a copy of position 2k-1-j.
  char LetterAt(uint64_t position) const {
    const uint64_t seed_length = seed.size();
    while (position > seed_length) {
      const uint64_t offset = position - seed_length;
      // Smallest k with k(k+1)/2 >= offset.
      auto k = static_cast<uint64_t>(std::sqrt(2.0L * offset));
      while (k > 0 && k * (k - 1) / 2 >= offset) {
        --k;
      }
      while (k * (k + 1) / 2 < offset) {
        ++k;
      }
      const uint64_t j = offset - k * (k - 1) / 2 - 1;
      position = 2 * k - 1 - j;
    }
    return seed[position - 1];
  }

  std::string Generate(uint64_t extra_start = 0) const {
    const uint64_t first = start + extra_start;
    return std::views::iota(first, first + length) |
           std::views::transform(
               [this](uint64_t position) { return LetterAt(position); }) |
           std::ranges::to<std::string>();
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
  std::println("AoC 2026 - Day 8");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const parameters = PasswordParameters(ReadInput(input_file));

    std::println("Part 1 - {}", parameters.Generate());
    std::println("Part 2 - {}", parameters.Generate(100000000000000ULL));
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
