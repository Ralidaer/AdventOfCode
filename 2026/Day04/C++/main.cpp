#include <algorithm>
#include <cstddef>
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
#include <vector>

constexpr std::string_view kColors = "roygbv";
constexpr char kUnknownColor = '?';

std::vector<std::string> ReadInput(const std::filesystem::path &input_file) {
  std::ifstream input_file_stream(input_file);
  if (!input_file_stream) {
    throw std::runtime_error("Could not open input file: " +
                             input_file.string());
  }

  std::vector<std::string> result;
  std::string row;
  while (std::getline(input_file_stream, row)) {
    if (row.ends_with('\r')) {
      row.pop_back();
    }
    if (!row.empty()) {
      result.push_back(row);
    }
  }

  if (result.empty()) {
    throw std::runtime_error("Input file contains no barcodes");
  }
  return result;
}

// Length of the shortest instruction sequence which, repeated, prints the
// barcode: positions congruent modulo that length must not show two different
// known colors.
std::size_t MinimumInstructions(std::string_view barcode) {
  if (barcode.empty()) {
    throw std::runtime_error("Barcode must not be empty");
  }

  std::string distinct_colors;
  for (const char color : barcode) {
    if (color == kUnknownColor) {
      continue;
    }
    if (!kColors.contains(color)) {
      throw std::runtime_error("Barcode contains an invalid color");
    }
    if (!distinct_colors.contains(color)) {
      distinct_colors.push_back(color);
    }
  }

  // The sequence has to contain every color that appears in the barcode.
  const std::size_t first_period =
      std::max<std::size_t>(distinct_colors.size(), 1);
  std::vector<char> instructions;
  for (std::size_t period = first_period; period <= barcode.size(); ++period) {
    instructions.assign(period, kUnknownColor);
    bool matches = true;

    for (const auto [i, color] : std::views::enumerate(barcode)) {
      if (color == kUnknownColor) {
        continue;
      }

      char &instruction = instructions[static_cast<std::size_t>(i) % period];
      if (instruction == kUnknownColor) {
        instruction = color;
      } else if (instruction != color) {
        matches = false;
        break;
      }
    }

    if (matches) {
      return period;
    }
  }

  throw std::runtime_error("Could not find a valid instruction sequence");
}

std::size_t CalculatePartOne(const std::vector<std::string> &barcodes) {
  return std::ranges::fold_left(
      barcodes | std::views::transform(MinimumInstructions), 0UZ, std::plus{});
}

std::size_t CalculatePartTwo(const std::vector<std::string> &barcodes) {
  return MinimumInstructions(barcodes | std::views::join |
                             std::ranges::to<std::string>());
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 4");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    const std::vector<std::string> input_data = ReadInput(input_file);

    std::println("Part 1 - {}", CalculatePartOne(input_data));
    std::println("Part 2 - {}", CalculatePartTwo(input_data));
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
