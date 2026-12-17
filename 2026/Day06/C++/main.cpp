#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <print>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using Point = std::pair<long long, long long>;

struct Anchor {
  long long id;
  Point position;
};

// Unlike std::stoll, rejects anything but a whole number.
long long ParseId(std::string_view text) {
  long long id = 0;
  const char *const first = std::to_address(text.begin());
  const char *const last = std::to_address(text.end());
  if (const auto result = std::from_chars(first, last, id);
      !result || result.ptr != last) {
    throw std::runtime_error(std::format("Invalid light id: '{}'", text));
  }
  return id;
}

struct LightingSystem {
  std::vector<long long> ids;
  std::vector<std::vector<size_t>> neighbours;
  std::unordered_map<long long, size_t> index_of;
  // Light indices laid out in rows of a square grid, starting from an
  // arbitrary corner.
  std::vector<std::vector<size_t>> grid;

  explicit LightingSystem(std::vector<std::string> const &rows) {
    for (const std::string_view row : rows) {
      const auto dash = row.find('-');
      if (dash == std::string_view::npos) {
        continue;
      }
      const size_t light = GetIndex(ParseId(row.substr(0, dash)));
      for (const auto part : std::views::split(row.substr(dash + 1), ',')) {
        const std::string_view other(part.begin(), part.end());
        if (other.empty()) {
          continue;
        }
        const size_t other_index = GetIndex(ParseId(other));
        neighbours.at(light).push_back(other_index);
        neighbours.at(other_index).push_back(light);
      }
    }
    for (auto &list : neighbours) {
      std::ranges::sort(list);
      list.erase(std::ranges::unique(list).begin(), list.end());
    }

    grid = BuildGrid();
    if (grid.empty()) {
      throw std::runtime_error("Lights do not form a square grid");
    }
  }

  size_t GetIndex(long long id) {
    const auto [it, inserted] = index_of.try_emplace(id, ids.size());
    if (inserted) {
      ids.push_back(id);
      neighbours.emplace_back();
    }
    return it->second;
  }

  // The middle light is the unique light with the smallest maximum distance
  // to all other lights; in a square grid it exists only for an odd width.
  std::optional<long long> FindMiddleLight() const {
    const size_t width = grid.size();
    if (width % 2 == 0) {
      return std::nullopt;
    }
    return ids.at(grid.at(width / 2).at(width / 2));
  }

  // Maps the grid onto the plane with the affine transformation determined by
  // the positions of three anchor lights.
  std::expected<Point, std::string> LocateLight(
      long long target, std::array<Anchor, 3> const &anchors) const {
    for (const long long id :
         {anchors[0].id, anchors[1].id, anchors[2].id, target}) {
      if (!index_of.contains(id)) {
        return std::unexpected(std::format("unknown light {}", id));
      }
    }
    std::vector<Point> grid_position(ids.size());
    for (const auto [row, lights] : std::views::enumerate(grid)) {
      for (const auto [col, light] : std::views::enumerate(lights)) {
        grid_position[light] = {col, row};
      }
    }
    const auto grid_of = [&](long long id) {
      return grid_position[index_of.at(id)];
    };

    const Point g1 = grid_of(anchors[0].id);
    const Point g2 = grid_of(anchors[1].id);
    const Point g3 = grid_of(anchors[2].id);
    const Point g = grid_of(target);
    const Point p1 = anchors[0].position;
    const Point p2 = anchors[1].position;
    const Point p3 = anchors[2].position;

    const long long ux = g2.first - g1.first, uy = g2.second - g1.second;
    const long long vx = g3.first - g1.first, vy = g3.second - g1.second;
    const long long wx = g.first - g1.first, wy = g.second - g1.second;
    const long long det = ux * vy - uy * vx;
    if (det == 0) {
      return std::unexpected("anchor lights are collinear");
    }
    // g - g1 = (a * u + b * v) / det
    const long long a = wx * vy - wy * vx;
    const long long b = ux * wy - uy * wx;
    const long long x_num =
        a * (p2.first - p1.first) + b * (p3.first - p1.first);
    const long long y_num =
        a * (p2.second - p1.second) + b * (p3.second - p1.second);
    if (x_num % det != 0 || y_num % det != 0) {
      return std::unexpected("the light is not at integer coordinates");
    }
    return Point{p1.first + x_num / det, p1.second + y_num / det};
  }

 private:
  // Walks along one edge from a corner to lay out the first row, then fills
  // every following row with the unplaced neighbours of the row above.
  // Returns an empty grid unless every light is connected exactly to its grid
  // neighbours.
  std::vector<std::vector<size_t>> BuildGrid() const {
    const size_t count = ids.size();
    if (count == 1 && neighbours.front().empty()) {
      return {{0}};
    }
    const auto corner = std::ranges::find_if(
        neighbours, [](const auto &list) { return list.size() == 2; });
    if (corner == neighbours.end()) {
      return {};
    }

    std::vector<bool> placed(count, false);
    std::vector<std::vector<size_t>> result(1);
    size_t current = static_cast<size_t>(corner - neighbours.begin());
    result.at(0).push_back(current);
    placed.at(current) = true;
    while (true) {
      const auto &list = neighbours.at(current);
      const auto next = std::ranges::find_if(list, [&](size_t n) {
        return !placed.at(n) && neighbours.at(n).size() <= 3;
      });
      if (next == list.end()) {
        break;
      }
      current = *next;
      result.at(0).push_back(current);
      placed.at(current) = true;
      if (neighbours.at(current).size() == 2) {
        break;
      }
    }

    const size_t width = result.at(0).size();
    if (width * width != count) {
      return {};
    }
    for (size_t row = 1; row < width; ++row) {
      result.emplace_back();
      for (size_t col = 0; col < width; ++col) {
        const auto &list = neighbours.at(result.at(row - 1).at(col));
        const auto below =
            std::ranges::find_if(list, [&](size_t n) { return !placed.at(n); });
        if (below == list.end()) {
          return {};
        }
        result.at(row).push_back(*below);
        placed.at(*below) = true;
      }
    }

    if (!ConnectedExactlyAsGrid(result)) {
      return {};
    }
    return result;
  }

  // Whether every light is connected to exactly its neighbours in `grid`.
  bool ConnectedExactlyAsGrid(
      std::vector<std::vector<size_t>> const &grid_rows) const {
    const size_t width = grid_rows.size();
    for (size_t row = 0; row < width; ++row) {
      for (size_t col = 0; col < width; ++col) {
        std::vector<size_t> expected;
        if (row > 0) {
          expected.push_back(grid_rows.at(row - 1).at(col));
        }
        if (row + 1 < width) {
          expected.push_back(grid_rows.at(row + 1).at(col));
        }
        if (col > 0) {
          expected.push_back(grid_rows.at(row).at(col - 1));
        }
        if (col + 1 < width) {
          expected.push_back(grid_rows.at(row).at(col + 1));
        }
        std::ranges::sort(expected);
        if (expected != neighbours.at(grid_rows.at(row).at(col))) {
          return false;
        }
      }
    }
    return true;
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

// Part 2: the light to locate and the lights whose positions are known.
constexpr long long kTargetLight = 2026;
constexpr std::array<Anchor, 3> kAnchors{
    {{1, {47, 30}}, {2, {29, 59}}, {3, {56, 35}}}};

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 6");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const lighting_system = LightingSystem(ReadInput(input_file));

    if (const auto middle_light = lighting_system.FindMiddleLight()) {
      std::println("Part 1 - {}", *middle_light);
    } else {
      std::println("Part 1 - no unique middle light");
    }

    if (const auto location =
            lighting_system.LocateLight(kTargetLight, kAnchors)) {
      std::println("Part 2 - {},{}", location->first, location->second);
    } else {
      std::println("Part 2 - cannot locate light {}: {}", kTargetLight,
                   location.error());
    }
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
