#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <print>
#include <queue>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

constexpr int kInf = std::numeric_limits<int>::max() / 4;

// Directions: up, down, left, right.
constexpr std::array<int, 4> kDr = {-1, 1, 0, 0};
constexpr std::array<int, 4> kDc = {0, 0, -1, 1};
constexpr std::array<int, 4> kOpposite = {1, 0, 3, 2};

// Upper bound on the total size of the exact two-robot cost tables.
constexpr size_t kMaxPairEntries = size_t{1} << 22;

// Hashes robot positions, so that search states need no extra encoding.
struct StateHash {
  size_t operator()(std::vector<int> const &state) const {
    size_t hash = state.size();
    for (const int cell : state) {
      hash ^= static_cast<size_t>(cell) + 0x9e3779b97f4a7c15ULL + (hash << 6) +
              (hash >> 2);
    }
    return hash;
  }
};

class Region {
 public:
  explicit Region(std::vector<std::string> grid) : grid_(std::move(grid)) {
    height_ = static_cast<int>(grid_.size());
    for (auto const &row : grid_) {
      width_ = std::max(width_, static_cast<int>(row.size()));
    }
    for (auto &row : grid_) {
      row.resize(width_, '#');
    }

    for (int d = 0; d < 4; ++d) {
      auto &step = step_.at(d);
      step.assign(Cells(), -1);
      for (int cell = 0; cell < Cells(); ++cell) {
        const int r = (cell / width_) + kDr.at(d);
        const int c = (cell % width_) + kDc.at(d);
        if (Open(cell) && r >= 0 && r < height_ && c >= 0 && c < width_ &&
            Open((r * width_) + c)) {
          step[cell] = (r * width_) + c;
        }
      }
    }
  }

  // Robots in different connected components never interact, so every
  // component is solved independently and the results are summed.
  std::optional<int64_t> MinInstructions() const {
    int64_t total = 0;
    for (auto const &cells : FindComponents().cells) {
      std::vector<int> robots;
      std::vector<int> shelters;
      for (const int cell : cells) {
        if (At(cell) == '@') {
          robots.push_back(cell);
        } else if (At(cell) == 'S') {
          shelters.push_back(cell);
        }
      }
      if (robots.empty()) {
        continue;
      }
      const auto cost = SolveComponent(robots, shelters);
      if (!cost) {
        return std::nullopt;
      }
      total += *cost;
    }
    return total;
  }

  // Exact A* over the joint robot positions where every instruction moves all
  // robots at once, so every robot moves at most one cell per instruction.
  // Lower bounds: the distance of each robot to its nearest shelter and, for
  // two robots that are each alone in their part of the region (so nothing
  // else can ever block them), the exact number of instructions that brings
  // both of them into shelters at the same time. Both bounds drop by at most
  // one per instruction, so their maximum is consistent.
  std::optional<int64_t> MinBroadcastInstructions() const {
    std::vector<int> robots;
    std::vector<int> shelters;
    for (int cell = 0; cell < Cells(); ++cell) {
      if (At(cell) == '@') {
        robots.push_back(cell);
      } else if (At(cell) == 'S') {
        shelters.push_back(cell);
      }
    }
    const std::vector<int> shelter_dist = Bfs(shelters);

    const Components components = FindComponents();
    const auto &local_index = components.local_index;
    const std::vector<PairBound> pair_bounds = PairBounds(robots, components);

    // Zero exactly when every robot is in a shelter.
    const auto heuristic = [&](std::vector<int> const &state) {
      int h = 0;
      for (const int cell : state) {
        h = std::max(h, shelter_dist[cell]);
      }
      for (auto const &bound : pair_bounds) {
        const size_t a = static_cast<size_t>(local_index[state[bound.first]]);
        const size_t b = static_cast<size_t>(local_index[state[bound.second]]);
        h = std::max(h, bound.cost[(a * bound.stride) + b]);
      }
      return h;
    };

    // Robots furthest along the direction move first, so a robot may follow
    // directly behind another one, but never into a cell that stays occupied.
    std::vector<bool> occupied(Cells(), false);
    std::vector<size_t> order(robots.size());
    const auto apply = [&](std::vector<int> const &state, int d) {
      std::ranges::iota(order, 0UZ);
      const auto key = [&](int cell) {
        return ((cell / width_) * kDr.at(d)) + ((cell % width_) * kDc.at(d));
      };
      std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return key(state[a]) > key(state[b]);
      });
      std::vector<int> moved = state;
      for (const int cell : state) {
        occupied[cell] = true;
      }
      for (const size_t i : order) {
        const int next = step_.at(d)[state[i]];
        if (next >= 0 && !occupied[next]) {
          occupied[state[i]] = false;
          occupied[next] = true;
          moved[i] = next;
        }
      }
      for (const int cell : moved) {
        occupied[cell] = false;
      }
      return moved;
    };

    const int h0 = heuristic(robots);
    if (h0 >= kInf) {
      return std::nullopt;
    }
    // Among equal estimates, states with the smaller h (deeper ones) first.
    using Entry = std::tuple<int, int, std::vector<int>>;  // f, h, state
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    std::unordered_map<std::vector<int>, int, StateHash> best_g;
    best_g.emplace(robots, 0);
    open.emplace(h0, h0, robots);

    while (!open.empty()) {
      auto [f, h, state] = open.top();
      open.pop();
      const int g = f - h;
      if (best_g.at(state) < g) {
        continue;
      }
      if (h == 0) {
        return g;
      }
      for (int d = 0; d < 4; ++d) {
        std::vector<int> moved = apply(state, d);
        if (moved == state) {
          continue;
        }
        const int next_h = heuristic(moved);
        if (next_h >= kInf) {
          continue;
        }
        const auto [it, inserted] = best_g.try_emplace(moved, g + 1);
        if (!inserted) {
          if (it->second <= g + 1) {
            continue;
          }
          it->second = g + 1;
        }
        open.emplace(g + 1 + next_h, next_h, std::move(moved));
      }
    }
    return std::nullopt;
  }

 private:
  // Exact costs for robots `first` and `second` (see PairCosts), indexed by
  // the local numbers of their cells.
  struct PairBound {
    size_t first;
    size_t second;
    size_t stride;
    std::vector<int> cost;
  };

  struct Components {
    std::vector<int> id;           // per cell, -1 for walls
    std::vector<int> local_index;  // position of the cell in `cells[id]`
    std::vector<std::vector<int>> cells;
  };

  int Cells() const { return width_ * height_; }

  // Open cells next to `cell`.
  auto Neighbours(int cell) const {
    return std::views::iota(0, 4) |
           std::views::transform(
               [this, cell](int d) { return step_.at(d)[cell]; }) |
           std::views::filter([](int next) { return next >= 0; });
  }
  char At(int cell) const { return grid_[cell / width_][cell % width_]; }
  bool Open(int cell) const { return At(cell) != '#'; }

  // Splits the open cells into connected components.
  Components FindComponents() const {
    Components result{std::vector<int>(Cells(), -1),
                      std::vector<int>(Cells(), -1), {}};
    for (int start = 0; start < Cells(); ++start) {
      if (!Open(start) || result.id[start] >= 0) {
        continue;
      }
      const int id = static_cast<int>(result.cells.size());
      std::vector<int> &cells = result.cells.emplace_back(1, start);
      result.id[start] = id;
      for (size_t i = 0; i < cells.size(); ++i) {
        const int cell = cells[i];
        result.local_index[cell] = static_cast<int>(i);
        for (const int next : Neighbours(cell)) {
          if (result.id[next] < 0) {
            result.id[next] = id;
            cells.push_back(next);
          }
        }
      }
    }
    return result;
  }

  // Exact pair costs for every two robots that are each alone in their
  // component, as long as the tables fit into kMaxPairEntries.
  std::vector<PairBound> PairBounds(std::vector<int> const &robots,
                                    Components const &components) const {
    std::vector<int> robots_in(components.cells.size(), 0);
    for (const int robot : robots) {
      ++robots_in[components.id[robot]];
    }

    std::vector<PairBound> bounds;
    size_t budget = kMaxPairEntries;
    for (size_t i = 0; i < robots.size(); ++i) {
      for (size_t j = i + 1; j < robots.size(); ++j) {
        const int first_id = components.id[robots[i]];
        const int second_id = components.id[robots[j]];
        auto const &first = components.cells[first_id];
        auto const &second = components.cells[second_id];
        if (robots_in[first_id] != 1 || robots_in[second_id] != 1 ||
            first.size() * second.size() > budget) {
          continue;
        }
        budget -= first.size() * second.size();
        bounds.push_back({i, j, second.size(),
                          PairCosts(first, second, components.local_index)});
      }
    }
    return bounds;
  }

  // Distance from every cell to the nearest of `sources`.
  std::vector<int> Bfs(std::vector<int> const &sources) const {
    std::vector<int> dist(Cells(), kInf);
    std::queue<int> queue;
    for (const int source : sources) {
      dist[source] = 0;
      queue.push(source);
    }
    while (!queue.empty()) {
      const int cell = queue.front();
      queue.pop();
      for (const int next : Neighbours(cell)) {
        if (dist[next] == kInf) {
          dist[next] = dist[cell] + 1;
          queue.push(next);
        }
      }
    }
    return dist;
  }

  // For every cell of `cells` (numbered by their position there), the cells
  // from which moving in direction d ends on it: the cell behind it, and the
  // cell itself when the way forward is blocked; -1 marks a missing one.
  std::array<std::vector<int>, 4> LocalPredecessors(
      std::vector<int> const &cells,
      std::vector<int> const &local_index) const {
    std::array<std::vector<int>, 4> result;
    for (int d = 0; d < 4; ++d) {
      auto const &forward = step_.at(d);
      auto const &backward = step_.at(kOpposite.at(d));
      auto &from = result.at(d);
      from.reserve(2 * cells.size());
      for (const auto [i, cell] : std::views::enumerate(cells)) {
        const int behind = backward[cell];
        from.push_back(behind >= 0 ? local_index[behind] : -1);
        from.push_back(forward[cell] < 0 ? static_cast<int>(i) : -1);
      }
    }
    return result;
  }

  // Exact number of broadcast instructions that bring one robot from any cell
  // of `first` and another one from any cell of `second` into shelters at the
  // same time, indexed by local cell numbers. Searches backwards from the
  // goal positions; the two areas must be different components.
  std::vector<int> PairCosts(std::vector<int> const &first,
                             std::vector<int> const &second,
                             std::vector<int> const &local_index) const {
    const size_t stride = second.size();
    const auto first_from = LocalPredecessors(first, local_index);
    const auto second_from = LocalPredecessors(second, local_index);
    std::vector<int> cost(first.size() * stride, kInf);
    std::vector<size_t> queue;
    queue.reserve(cost.size());
    for (size_t a = 0; a < first.size(); ++a) {
      if (At(first[a]) != 'S') {
        continue;
      }
      for (size_t b = 0; b < stride; ++b) {
        if (At(second[b]) == 'S') {
          cost[(a * stride) + b] = 0;
          queue.push_back((a * stride) + b);
        }
      }
    }
    for (size_t head = 0; head < queue.size(); ++head) {
      const size_t a = queue[head] / stride;
      const size_t b = queue[head] % stride;
      const int next_cost = cost[queue[head]] + 1;
      for (int d = 0; d < 4; ++d) {
        auto const &a_from = first_from.at(d);
        auto const &b_from = second_from.at(d);
        for (size_t i = 2 * a; i < (2 * a) + 2; ++i) {
          const int from_a = a_from[i];
          if (from_a < 0) {
            continue;
          }
          for (size_t j = 2 * b; j < (2 * b) + 2; ++j) {
            const int from_b = b_from[j];
            if (from_b < 0) {
              continue;
            }
            const size_t previous = (static_cast<size_t>(from_a) * stride) +
                                    static_cast<size_t>(from_b);
            if (cost[previous] == kInf) {
              cost[previous] = next_cost;
              queue.push_back(previous);
            }
          }
        }
      }
    }
    return cost;
  }

  // Exact A* over the joint (unordered) robot positions. The heuristic is the
  // minimum-cost assignment of robots to distinct shelters ignoring
  // collisions; a single move changes it by at most one, so it is consistent.
  std::optional<int64_t> SolveComponent(std::vector<int> const &robots,
                                        std::vector<int> const &shelters) const {
    const size_t k = robots.size();
    const size_t s = shelters.size();
    if (k > s) {
      return std::nullopt;
    }
    if (s > 20) {
      throw std::runtime_error("Too many shelters in a component");
    }

    std::vector<std::vector<int>> shelter_dist;
    shelter_dist.reserve(s);
    for (const int shelter : shelters) {
      shelter_dist.push_back(Bfs({shelter}));
    }

    std::vector<int> dp(size_t{1} << s);
    const auto heuristic = [&](std::vector<int> const &state) {
      // Robot i is assigned when the mask of used shelters has popcount i.
      std::fill(dp.begin(), dp.end(), kInf);
      dp[0] = 0;
      int best = kInf;
      for (size_t mask = 0; mask < dp.size(); ++mask) {
        if (dp[mask] >= kInf) {
          continue;
        }
        const auto i = static_cast<size_t>(std::popcount(mask));
        if (i == k) {
          best = std::min(best, dp[mask]);
          continue;
        }
        for (size_t j = 0; j < s; ++j) {
          const size_t bit = size_t{1} << j;
          const int d = shelter_dist[j][state[i]];
          if ((mask & bit) == 0 && d < kInf) {
            dp[mask | bit] = std::min(dp[mask | bit], dp[mask] + d);
          }
        }
      }
      return best;
    };

    const auto is_goal = [&](std::vector<int> const &state) {
      return std::all_of(state.begin(), state.end(),
                         [&](int cell) { return At(cell) == 'S'; });
    };

    std::vector<int> start = robots;
    std::sort(start.begin(), start.end());
    const int h0 = heuristic(start);
    if (h0 >= kInf) {
      return std::nullopt;
    }

    using Entry = std::tuple<int, int, std::vector<int>>;  // f, g, state
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    std::unordered_map<std::vector<int>, int, StateHash> best_g;
    best_g.emplace(start, 0);
    open.emplace(h0, 0, start);

    while (!open.empty()) {
      auto [_, g, state] = open.top();
      open.pop();
      if (best_g.at(state) < g) {
        continue;
      }
      if (is_goal(state)) {
        return g;
      }
      for (size_t i = 0; i < k; ++i) {
        for (const int next : Neighbours(state[i])) {
          if (std::ranges::contains(state, next)) {
            continue;
          }
          std::vector<int> moved = state;
          moved[i] = next;
          std::sort(moved.begin(), moved.end());
          auto it = best_g.find(moved);
          if (it != best_g.end() && it->second <= g + 1) {
            continue;
          }
          const int h = heuristic(moved);
          if (h >= kInf) {
            continue;
          }
          best_g.insert_or_assign(moved, g + 1);
          open.emplace(g + 1 + h, g + 1, std::move(moved));
        }
      }
    }
    return std::nullopt;
  }

  std::vector<std::string> grid_;
  int width_ = 0;
  int height_ = 0;
  // step_[d][cell]: the open cell next to `cell` in direction d, or -1.
  std::array<std::vector<int>, 4> step_;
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

std::vector<Region> ParseRegions(std::vector<std::string> const &rows) {
  std::vector<Region> regions;
  std::vector<std::string> current;
  for (auto const &row : rows) {
    if (row.empty()) {
      if (!current.empty()) {
        regions.emplace_back(std::move(current));
        current.clear();
      }
    } else {
      current.push_back(row);
    }
  }
  if (!current.empty()) {
    regions.emplace_back(std::move(current));
  }
  return regions;
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 10");

  try {
    const std::filesystem::path input =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const regions = ParseRegions(ReadInput(input));

    int64_t product = 1;
    for (auto const [i, region] : std::views::enumerate(regions)) {
      auto const cost = region.MinInstructions();
      if (!cost) {
        std::println("Region {} cannot be solved", i + 1);
        return 1;
      }
      std::println("Region {} - {}", i + 1, *cost);
      product *= *cost;
    }
    std::println("Part 1 - {}", product);

    int64_t broadcast_product = 1;
    for (auto const [i, region] : std::views::enumerate(regions)) {
      auto const cost = region.MinBroadcastInstructions();
      if (!cost) {
        std::println("Region {} cannot be solved in broadcast mode", i + 1);
        return 1;
      }
      std::println("Region {} - {}", i + 1, *cost);
      broadcast_product *= *cost;
    }
    std::println("Part 2 - {}", broadcast_product);
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
