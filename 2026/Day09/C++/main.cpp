#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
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

// Directions: 0 - up, 1 - right, 2 - down, 3 - left.
constexpr std::array<int, 4> kDr = {-1, 0, 1, 0};
constexpr std::array<int, 4> kDc = {0, 1, 0, -1};

struct Shape {
  char symbol;
  uint8_t connections;  // bit d set if the shape connects in direction d
  uint64_t base_time;
};

constexpr std::array<Shape, 6> kShapes = {{
    {'|', 0b0101, 2},
    {'-', 0b1010, 3},
    {'F', 0b0110, 5},
    {'7', 0b1100, 7},
    {'L', 0b0011, 11},
    {'J', 0b1001, 13},
}};

constexpr uint8_t kAllShapes = (1 << kShapes.size()) - 1;

struct Mainboard {
  std::vector<std::string> grid;
  int rows = 0;
  int cols = 0;
  // Bitmask of shapes (indices into kShapes) still possible for each tile.
  std::vector<std::vector<uint8_t>> domains;

  explicit Mainboard(std::vector<std::string> const &input) {
    for (auto const &row : input) {
      if (!row.empty()) {
        grid.push_back(row);
      }
    }
    if (grid.empty()) {
      throw std::runtime_error("Mainboard is empty");
    }
    rows = static_cast<int>(grid.size());
    cols = static_cast<int>(grid[0].size());
    if (!std::ranges::all_of(grid, [this](auto const &row) {
          return std::ssize(row) == cols;
        })) {
      throw std::runtime_error("Mainboard rows have different lengths");
    }

    domains.assign(rows, std::vector<uint8_t>(cols, 0));
    for (int r = 0; r < rows; ++r) {
      for (int c = 0; c < cols; ++c) {
        const char tile = grid[r][c];
        if (tile == '#') {
          continue;
        }
        if (tile == '.') {
          domains[r][c] = kAllShapes;
          continue;
        }
        for (const auto [s, shape] : std::views::enumerate(kShapes)) {
          if (shape.symbol == tile) {
            domains[r][c] = static_cast<uint8_t>(1 << s);
          }
        }
        if (domains[r][c] == 0) {
          std::println("Wrong tile!!! {}", tile);
        }
      }
    }
  }

  bool Inside(int r, int c) const {
    return r >= 0 && r < rows && c >= 0 && c < cols;
  }

  // Bit 0 - "may be unconnected" in direction d, bit 1 - "may be connected".
  static uint8_t PossibleLinks(uint8_t domain, int d) {
    uint8_t links = 0;
    for (; domain != 0; domain &= domain - 1) {
      const Shape &shape = kShapes.at(std::countr_zero(domain));
      links |= (shape.connections >> d) & 1 ? 0b10 : 0b01;
    }
    return links;
  }

  // Removes shapes whose connections cannot be matched by the neighbours.
  bool Revise(int r, int c) {
    uint8_t allowed = 0;
    for (uint8_t rest = domains[r][c]; rest != 0; rest &= rest - 1) {
      const int s = std::countr_zero(rest);
      const Shape &shape = kShapes.at(s);
      bool ok = true;
      for (int d = 0; d < 4 && ok; ++d) {
        const bool connects = (shape.connections >> d) & 1;
        const int nr = r + kDr[d];
        const int nc = c + kDc[d];
        const uint8_t neighbour_links =
            Inside(nr, nc) && grid[nr][nc] != '#'
                ? PossibleLinks(domains[nr][nc], (d + 2) % 4)
                : 0b01;
        ok = neighbour_links & (connects ? 0b10 : 0b01);
      }
      if (ok) {
        allowed |= 1 << s;
      }
    }
    const bool changed = allowed != domains[r][c];
    domains[r][c] = allowed;
    return changed;
  }

  void Deduce() {
    std::deque<std::pair<int, int>> queue;
    std::vector<std::vector<bool>> queued(rows, std::vector<bool>(cols, true));
    for (int r = 0; r < rows; ++r) {
      for (int c = 0; c < cols; ++c) {
        queue.emplace_back(r, c);
      }
    }
    while (!queue.empty()) {
      auto const [r, c] = queue.front();
      queue.pop_front();
      queued[r][c] = false;
      if (domains[r][c] == 0 || !Revise(r, c)) {
        continue;
      }
      for (int d = 0; d < 4; ++d) {
        const int nr = r + kDr[d];
        const int nc = c + kDc[d];
        if (Inside(nr, nc) && domains[nr][nc] != 0 && !queued[nr][nc]) {
          queued[nr][nc] = true;
          queue.emplace_back(nr, nc);
        }
      }
    }
  }

  uint64_t PrintTime() const {
    uint64_t total = 0;
    for (int r = 0; r < rows; ++r) {
      for (int c = 0; c < cols; ++c) {
        // Only tiles with exactly one possible shape are known.
        const uint8_t domain = domains[r][c];
        if (std::has_single_bit(domain)) {
          total += kShapes[std::countr_zero(domain)].base_time *
                   (1 + static_cast<uint64_t>(r) + 1000ULL * c);
        }
      }
    }
    return total;
  }
};

// Finds a single closed loop passing through every non-obstruction tile.
// Every edge between two adjacent tiles is either unknown, off or on; the
// solver propagates "each tile has exactly two on edges" and "no premature
// sub-loop" constraints and backtracks when propagation alone is not enough.
class LoopSolver {
 public:
  explicit LoopSolver(std::vector<std::string> const &grid) : grid_(grid) {
    rows_ = static_cast<int>(grid_.size());
    cols_ = rows_ > 0 ? static_cast<int>(grid_[0].size()) : 0;
    const int cells = rows_ * cols_;

    state_.assign(2 * cells, kOff);
    on_.assign(cells, 0);
    unknown_.assign(cells, 0);
    partner_.resize(cells);
    for (int id = 0; id < cells; ++id) {
      partner_[id] = id;
    }

    for (int r = 0; r < rows_; ++r) {
      for (int c = 0; c < cols_; ++c) {
        if (!Open(r, c)) {
          continue;
        }
        const int id = Id(r, c);
        ++cell_count_;
        if (Open(r, c + 1)) {
          state_[2 * id] = kUnknown;
          ++unknown_[id];
          ++unknown_[id + 1];
        }
        if (Open(r + 1, c)) {
          state_[2 * id + 1] = kUnknown;
          ++unknown_[id];
          ++unknown_[id + cols_];
        }
      }
    }

    for (int r = 0; r < rows_; ++r) {
      for (int c = 0; c < cols_; ++c) {
        if (!Open(r, c)) {
          continue;
        }
        queue_.push_back(Id(r, c));
        for (auto const &shape : kShapes) {
          if (shape.symbol != grid_[r][c]) {
            continue;
          }
          for (int d = 0; d < 4; ++d) {
            const bool connects = (shape.connections >> d) & 1;
            const int e = Edge(r, c, d);
            if (e < 0 ? connects : !SetEdge(e, connects ? kOn : kOff)) {
              consistent_ = false;
            }
          }
        }
      }
    }
  }

  bool Solve() { return consistent_ && Search(); }

  uint64_t PrintTime() const {
    uint64_t total = 0;
    for (int r = 0; r < rows_; ++r) {
      for (int c = 0; c < cols_; ++c) {
        if (!Open(r, c)) {
          continue;
        }
        uint8_t connections = 0;
        for (int d = 0; d < 4; ++d) {
          const int e = Edge(r, c, d);
          if (e >= 0 && state_[e] == kOn) {
            connections |= 1 << d;
          }
        }
        for (auto const &shape : kShapes) {
          if (shape.connections == connections) {
            total += shape.base_time *
                     (1 + static_cast<uint64_t>(r) + 1000ULL * c);
          }
        }
      }
    }
    return total;
  }

 private:
  static constexpr int kUnknown = -1;
  static constexpr int kOff = 0;
  static constexpr int kOn = 1;

  std::vector<std::string> grid_;
  int rows_ = 0;
  int cols_ = 0;
  int cell_count_ = 0;
  int on_total_ = 0;
  bool consistent_ = true;
  // Edge 2*id connects tile id with its right neighbour, 2*id+1 with the
  // tile below.
  std::vector<int> state_;
  std::vector<int> on_;
  std::vector<int> unknown_;
  // For an end of a path made of on edges: the other end of that path.
  std::vector<int> partner_;
  std::vector<std::pair<int *, int>> trail_;
  std::vector<int> queue_;

  int Id(int r, int c) const { return r * cols_ + c; }

  bool Open(int r, int c) const {
    return r >= 0 && r < rows_ && c >= 0 && c < cols_ && grid_[r][c] != '#';
  }

  int Edge(int r, int c, int d) const {
    const int nr = r + kDr[d];
    const int nc = c + kDc[d];
    if (nr < 0 || nr >= rows_ || nc < 0 || nc >= cols_) {
      return -1;
    }
    switch (d) {
      case 0:
        return 2 * Id(nr, nc) + 1;
      case 1:
        return 2 * Id(r, c);
      case 2:
        return 2 * Id(r, c) + 1;
      default:
        return 2 * Id(nr, nc);
    }
  }

  int EdgeBetween(int a, int b) const {
    if (a > b) {
      std::swap(a, b);
    }
    if (b == a + 1 && b % cols_ != 0) {
      return 2 * a;
    }
    if (b == a + cols_) {
      return 2 * a + 1;
    }
    return -1;
  }

  void Assign(int &ref, int value) {
    trail_.emplace_back(&ref, ref);
    ref = value;
  }

  void Undo(size_t mark) {
    while (trail_.size() > mark) {
      *trail_.back().first = trail_.back().second;
      trail_.pop_back();
    }
  }

  bool SetEdge(int e, int value) {
    if (state_[e] == value) {
      return true;
    }
    if (state_[e] != kUnknown) {
      return false;
    }
    const int a = e / 2;
    const int b = e % 2 == 0 ? a + 1 : a + cols_;
    int end_a = a;
    int end_b = b;
    bool closes_loop = false;
    if (value == kOn) {
      if (on_[a] == 2 || on_[b] == 2) {
        return false;
      }
      end_a = partner_[a];
      end_b = partner_[b];
      closes_loop = end_a == b;
      if (closes_loop && on_total_ + 1 != cell_count_) {
        return false;
      }
      if (!closes_loop) {
        Assign(partner_[end_a], end_b);
        Assign(partner_[end_b], end_a);
      }
      Assign(on_[a], on_[a] + 1);
      Assign(on_[b], on_[b] + 1);
      Assign(on_total_, on_total_ + 1);
    }
    Assign(state_[e], value);
    Assign(unknown_[a], unknown_[a] - 1);
    Assign(unknown_[b], unknown_[b] - 1);
    queue_.push_back(a);
    queue_.push_back(b);

    // Joining both ends of the new path would close a sub-loop too early.
    if (value == kOn && !closes_loop && on_total_ + 1 < cell_count_) {
      const int shortcut = EdgeBetween(end_a, end_b);
      if (shortcut >= 0 && state_[shortcut] == kUnknown &&
          !SetEdge(shortcut, kOff)) {
        return false;
      }
    }
    return true;
  }

  bool Propagate() {
    while (!queue_.empty()) {
      const int id = queue_.back();
      queue_.pop_back();
      const int on = on_[id];
      const int unknown = unknown_[id];
      if (on > 2 || on + unknown < 2) {
        queue_.clear();
        return false;
      }
      if (unknown == 0) {
        continue;
      }
      const int value = on == 2 ? kOff : (on + unknown == 2 ? kOn : kUnknown);
      if (value == kUnknown) {
        continue;
      }
      for (int d = 0; d < 4; ++d) {
        const int e = Edge(id / cols_, id % cols_, d);
        if (e >= 0 && state_[e] == kUnknown && !SetEdge(e, value)) {
          queue_.clear();
          return false;
        }
      }
    }
    return true;
  }

  // Prefers extending a path end with the fewest remaining options.
  int ChooseEdge() const {
    int best_cell = -1;
    int best_score = 0;
    for (int id = 0; id < rows_ * cols_; ++id) {
      if (unknown_[id] == 0 || on_[id] == 2) {
        continue;
      }
      const int score = (on_[id] == 1 ? 0 : 10) + unknown_[id];
      if (best_cell < 0 || score < best_score) {
        best_cell = id;
        best_score = score;
      }
    }
    if (best_cell < 0) {
      return -1;
    }
    for (int d = 0; d < 4; ++d) {
      const int e = Edge(best_cell / cols_, best_cell % cols_, d);
      if (e >= 0 && state_[e] == kUnknown) {
        return e;
      }
    }
    return -1;
  }

  bool Search() {
    if (!Propagate()) {
      return false;
    }
    if (on_total_ == cell_count_) {
      return true;
    }
    const int e = ChooseEdge();
    if (e < 0) {
      return false;
    }
    for (const int value : {kOn, kOff}) {
      const size_t mark = trail_.size();
      if (SetEdge(e, value) && Search()) {
        return true;
      }
      queue_.clear();
      Undo(mark);
    }
    return false;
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
  std::println("AoC 2026 - Day 9");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    auto mainboard = Mainboard(ReadInput(input_file));
    mainboard.Deduce();

    std::println("Part 1 - {}", mainboard.PrintTime());

    LoopSolver solver(mainboard.grid);
    if (solver.Solve()) {
      std::println("Part 2 - {}", solver.PrintTime());
    } else {
      std::println("Part 2 - no single loop found");
    }
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
