#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <print>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct ChristmasTreeMap {
  using Coordinate = std::ptrdiff_t;

  std::vector<std::string> rows;
  Coordinate width = 0;
  Coordinate height = 0;

  explicit ChristmasTreeMap(std::vector<std::string> map_rows)
      : rows(std::move(map_rows)) {
    if (rows.empty()) {
      throw std::runtime_error("Map is empty");
    }
    height = std::ssize(rows);
    width = std::ssize(rows.front());
    if (!std::ranges::all_of(rows, [this](const std::string &row) {
          return std::ssize(row) == width;
        })) {
      throw std::runtime_error("Map rows have different lengths");
    }
  }

  // All (y, x) positions of the map, row by row.
  auto Positions() const {
    return std::views::cartesian_product(
        std::views::iota(Coordinate{0}, height),
        std::views::iota(Coordinate{0}, width));
  }

  bool IsTree(Coordinate x, Coordinate y) const {
    return x >= 0 && y >= 0 && x < width && y < height &&
           rows[static_cast<size_t>(y)][static_cast<size_t>(x)] == '#';
  }

  // Squares with sides parallel to the edges of the map.
  size_t CountSquares() const {
    size_t count = 0;
    for (const auto [y, x] : Positions()) {
      if (!IsTree(x, y)) {
        continue;
      }
      const Coordinate max_distance = std::min(height - y, width - x) - 1;
      for (Coordinate d = 1; d <= max_distance; ++d) {
        if (IsTree(x + d, y) && IsTree(x, y + d) && IsTree(x + d, y + d)) {
          ++count;
        }
      }
    }
    return count;
  }

  // Every pair of trees is tried as a diagonal of a square, so each square is
  // found twice. For the diagonal (x1, y1)-(x2, y2) the other two corners are
  // ((x1 + x2 - dy) / 2, (y1 + y2 + dx) / 2) and
  // ((x1 + x2 + dy) / 2, (y1 + y2 - dx) / 2), which are integral exactly when
  // x1 + y1 and x2 + y2 have the same parity, so only such pairs are tried.
  size_t CountSquaresAnyRotation() const {
    std::array<std::vector<std::pair<Coordinate, Coordinate>>, 2> trees;
    for (const auto [y, x] : Positions()) {
      if (IsTree(x, y)) {
        trees.at(static_cast<size_t>((x + y) % 2)).emplace_back(x, y);
      }
    }

    size_t count = 0;
    for (const auto &same_parity : trees) {
      for (const auto [i, first] : std::views::enumerate(same_parity)) {
        const auto [x1, y1] = first;
        for (const auto &[x2, y2] : same_parity | std::views::drop(i + 1)) {
          const Coordinate dx = x2 - x1;
          const Coordinate dy = y2 - y1;
          if (IsTree((x1 + x2 - dy) / 2, (y1 + y2 + dx) / 2) &&
              IsTree((x1 + x2 + dy) / 2, (y1 + y2 - dx) / 2)) {
            ++count;
          }
        }
      }
    }
    return count / 2;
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
    if (!row.empty()) {
      result.push_back(row);
    }
  }
  return result;
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 3");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const christmas_tree_map = ChristmasTreeMap(ReadInput(input_file));

    std::println("Part 1 - {}", christmas_tree_map.CountSquares());
    std::println("Part 2 - {}", christmas_tree_map.CountSquaresAnyRotation());
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
