#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <print>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

constexpr std::string_view kColors = "roygbv";
constexpr std::size_t kColorCount = kColors.size();

std::size_t ColorIndex(char color) {
  std::size_t const index = kColors.find(color);
  if (index == std::string_view::npos) {
    throw std::invalid_argument("Program contains an invalid color");
  }
  return index;
}

// Steps forward around the color wheel; staying on the same color takes a
// full turn.
std::int64_t Distance(std::size_t from, std::size_t to) {
  std::size_t const distance = (to + kColorCount - from) % kColorCount;
  return static_cast<std::int64_t>(distance == 0 ? kColorCount : distance);
}

// The pointer starts on red and moves to every color of the program in turn.
std::int64_t CalculateDistance(std::string_view program) {
  auto steps = std::views::concat(std::views::single('r'), program) |
               std::views::transform(ColorIndex) |
               std::views::pairwise_transform(Distance);
  return std::ranges::fold_left(steps, std::int64_t{0}, std::plus{});
}

// Greedily jumps to the farthest color still available: first every copy of
// the starting color, then the other colors in descending wheel order. Each
// step but one wraps around the wheel and the walk ends on the farthest color
// it can, so no other order is longer.
std::int64_t CalculateMaxDistance(std::string_view program) {
  std::array<std::size_t, kColorCount> remaining_counts{};
  for (char const instruction : program) {
    ++remaining_counts.at(ColorIndex(instruction));
  }

  std::size_t current_color = ColorIndex('r');
  std::int64_t total_distance = 0;

  for (std::size_t i = 0; i < program.size(); ++i) {
    for (std::size_t distance = kColorCount; distance > 0; --distance) {
      std::size_t const next_color = (current_color + distance) % kColorCount;
      if (remaining_counts.at(next_color) > 0) {
        --remaining_counts.at(next_color);
        total_distance += static_cast<std::int64_t>(distance);
        current_color = next_color;
        break;
      }
    }
  }

  return total_distance;
}

std::string ReadInput(const std::filesystem::path &input_file) {
  std::ifstream input_file_stream(input_file);
  if (!input_file_stream) {
    throw std::runtime_error("Could not open input file: " +
                             input_file.string());
  }

  std::string result;
  if (!std::getline(input_file_stream, result)) {
    throw std::runtime_error("Input file is empty");
  }
  if (result.ends_with('\r')) {
    result.pop_back();
  }
  return result;
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 2");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    std::string const input_data = ReadInput(input_file);

    std::println("Part 1 - {}", CalculateDistance(input_data));
    std::println("Part 2 - {}", CalculateMaxDistance(input_data));
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
