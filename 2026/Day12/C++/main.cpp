#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <flat_map>
#include <fstream>
#include <functional>
#include <limits>
#include <print>
#include <queue>
#include <regex>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

enum Side { kUp, kDown, kLeft, kRight };

constexpr std::array<int, 4> kRowStep{-1, 1, 0, 0};
constexpr std::array<int, 4> kColStep{0, 0, -1, 1};
constexpr std::array<Side, 4> kOpposite{kDown, kUp, kRight, kLeft};
constexpr int64_t kUnreachable = std::numeric_limits<int64_t>::max();

// A doorway on the outer wall of a block, `offset` cells along that wall.
struct Port {
  Side side;
  int64_t offset;
  bool operator==(Port const &) const = default;
};

// A square block of the workshop (a single mundane room or a recursively
// expanded one), reduced to its useful doorways and the distances between them.
struct Block {
  std::vector<Port> ports;
  std::vector<std::vector<int64_t>> distances;

  int FindPort(Port const &port) const {
    auto const it = std::find(ports.begin(), ports.end(), port);
    return it == ports.end() ? -1 : static_cast<int>(it - ports.begin());
  }

  // Drops doorways which lead nowhere else inside the block.
  void Prune() {
    std::vector<size_t> kept;
    for (size_t i = 0; i < ports.size(); ++i) {
      for (size_t j = 0; j < ports.size(); ++j) {
        if (i != j && distances[i][j] != kUnreachable) {
          kept.push_back(i);
          break;
        }
      }
    }
    Block pruned;
    for (size_t i : kept) {
      pruned.ports.push_back(ports[i]);
      pruned.distances.emplace_back();
      for (size_t j : kept) {
        pruned.distances.back().push_back(distances[i][j]);
      }
    }
    *this = std::move(pruned);
  }
};

// Weighted passages leading out of every node.
using Graph = std::vector<std::vector<std::pair<int, int64_t>>>;

// Labels every node with the number of its connected part; all passages work
// both ways.
std::vector<int> ConnectedParts(Graph const &edges) {
  std::vector<int> part(edges.size(), -1);
  int part_count = 0;
  for (size_t start = 0; start < edges.size(); ++start) {
    if (part[start] >= 0) {
      continue;
    }
    std::vector<size_t> stack{start};
    part[start] = part_count;
    while (!stack.empty()) {
      const size_t node = stack.back();
      stack.pop_back();
      for (auto const &[next, _] : edges[node]) {
        if (part[next] < 0) {
          part[next] = part_count;
          stack.push_back(static_cast<size_t>(next));
        }
      }
    }
    ++part_count;
  }
  return part;
}

// Shortest distances from `source` to every node.
std::vector<int64_t> Distances(Graph const &edges, int source) {
  std::vector<int64_t> dist(edges.size(), kUnreachable);
  using Entry = std::pair<int64_t, int>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
  dist[source] = 0;
  queue.emplace(0, source);
  while (!queue.empty()) {
    auto const [d, node] = queue.top();
    queue.pop();
    if (d > dist[node]) {
      continue;
    }
    for (auto const &[next, weight] : edges[node]) {
      if (d + weight < dist[next]) {
        dist[next] = d + weight;
        queue.emplace(dist[next], next);
      }
    }
  }
  return dist;
}

struct Room {
  std::vector<std::string> recursive;
  std::vector<std::string> mundane;
};

struct Workshop {
  std::flat_map<char, Room> rooms;
  int size = 0;

  explicit Workshop(std::vector<std::string> const &rows) {
    static const std::regex header_re(R"re(^Room "(.)":$)re");
    for (size_t i = 0; i < rows.size(); ++i) {
      std::smatch m;
      if (!std::regex_match(rows[i], m, header_re)) {
        continue;
      }
      Room &room = rooms[m.str(1)[0]];
      const auto read_grid = [&](std::vector<std::string> &grid) {
        while (i < rows.size() && rows[i].empty()) {
          ++i;
        }
        for (; i < rows.size() && !rows[i].empty(); ++i) {
          grid.push_back(rows[i]);
        }
      };
      ++i;
      read_grid(room.recursive);
      read_grid(room.mundane);
    }

    if (rooms.empty()) {
      throw std::runtime_error("Input contains no rooms");
    }
    size = static_cast<int>(rooms.begin()->second.mundane.size());
    Validate();
  }

  // Every room must be as large as the others and refer to known rooms only.
  void Validate() const {
    const auto is_square = [this](std::vector<std::string> const &grid) {
      return static_cast<int>(grid.size()) == size &&
             std::ranges::all_of(grid, [this](auto const &row) {
               return static_cast<int>(row.size()) == size;
             });
    };
    for (auto const &[name, room] : rooms) {
      if (size == 0 || !is_square(room.recursive) || !is_square(room.mundane)) {
        throw std::runtime_error(std::string("Room ") + name +
                                 " does not match the size of other rooms");
      }
      for (auto const &row : room.recursive) {
        for (const char sub_room : row) {
          if (!rooms.contains(sub_room)) {
            throw std::runtime_error(std::string("Room ") + name +
                                     " refers to unknown room " + sub_room);
          }
        }
      }
    }
  }

  // Every mundane room has its four doorways in the middle of its walls.
  Block MundaneBlock(Room const &room) const {
    auto const &grid = room.mundane;
    const int mid = size / 2;
    const std::array<std::pair<int, int>, 4> doors{
        {{0, mid}, {size - 1, mid}, {mid, 0}, {mid, size - 1}}};

    Block block;
    for (int side = 0; side < 4; ++side) {
      block.ports.push_back({static_cast<Side>(side), mid});
    }
    for (auto const &[start_row, start_col] : doors) {
      std::vector<std::vector<int64_t>> dist(
          size, std::vector<int64_t>(size, kUnreachable));
      std::queue<std::pair<int, int>> queue;
      // A walled-up doorway leads nowhere and gets pruned.
      if (grid[start_row][start_col] == '.') {
        dist[start_row][start_col] = 0;
        queue.emplace(start_row, start_col);
      }
      while (!queue.empty()) {
        auto const [row, col] = queue.front();
        queue.pop();
        for (int dir = 0; dir < 4; ++dir) {
          const int r = row + kRowStep[dir];
          const int c = col + kColStep[dir];
          if (r < 0 || r >= size || c < 0 || c >= size || grid[r][c] != '.' ||
              dist[r][c] != kUnreachable) {
            continue;
          }
          dist[r][c] = dist[row][col] + 1;
          queue.emplace(r, c);
        }
      }
      block.distances.emplace_back();
      for (auto const &[row, col] : doors) {
        block.distances.back().push_back(dist[row][col]);
      }
    }
    block.Prune();
    return block;
  }

  // Lays out sub-blocks (each `sub_size` cells wide) according to the
  // recursive diagram of `room` and computes distances between outer doorways.
  Block ExpandedBlock(Room const &room,
                      std::flat_map<char, Block> const &blocks,
                      int64_t sub_size) const {
    // Every doorway of every sub-block becomes a graph node.
    const int cells = size * size;
    std::vector<Block const *> sub_blocks(cells);
    std::vector<int> first_node(cells + 1, 0);
    for (int cell = 0; cell < cells; ++cell) {
      sub_blocks[cell] = &blocks.at(room.recursive[cell / size][cell % size]);
      first_node[cell + 1] =
          first_node[cell] + static_cast<int>(sub_blocks[cell]->ports.size());
    }
    const int node_count = first_node.back();

    Graph edges(node_count);
    std::vector<Port> outer_ports;
    std::vector<int> outer_nodes;
    for (int i = 0; i < size; ++i) {
      for (int j = 0; j < size; ++j) {
        Block const &sub = *sub_blocks[(i * size) + j];
        const int first = first_node[(i * size) + j];
        for (size_t a = 0; a < sub.ports.size(); ++a) {
          const int node = first + static_cast<int>(a);
          for (size_t b = 0; b < sub.ports.size(); ++b) {
            if (a != b && sub.distances[a][b] != kUnreachable) {
              edges[node].emplace_back(first + static_cast<int>(b),
                                       sub.distances[a][b]);
            }
          }

          auto const [side, offset] = sub.ports[a];
          const int ni = i + kRowStep[side];
          const int nj = j + kColStep[side];
          if (ni >= 0 && ni < size && nj >= 0 && nj < size) {
            const int other = sub_blocks[(ni * size) + nj]->FindPort(
                {kOpposite[side], offset});
            if (other >= 0) {
              edges[node].emplace_back(first_node[(ni * size) + nj] + other,
                                       1);
            }
          } else {
            const int64_t base = (side == kUp || side == kDown) ? j : i;
            outer_ports.push_back({side, (base * sub_size) + offset});
            outer_nodes.push_back(node);
          }
        }
      }
    }

    // An outer doorway leads somewhere iff its connected part of the graph
    // holds another outer doorway. Only such doorways are kept, which is what
    // Block::Prune would leave.
    const std::vector<int> part = ConnectedParts(edges);
    std::vector<int> outer_in_part(edges.size(), 0);
    for (const int node : outer_nodes) {
      ++outer_in_part[part[node]];
    }

    Block result;
    std::vector<int> kept_nodes;
    for (size_t k = 0; k < outer_nodes.size(); ++k) {
      if (outer_in_part[part[outer_nodes[k]]] > 1) {
        result.ports.push_back(outer_ports[k]);
        kept_nodes.push_back(outer_nodes[k]);
      }
    }

    for (const int source : kept_nodes) {
      const std::vector<int64_t> dist = Distances(edges, source);
      result.distances.emplace_back();
      for (const int target : kept_nodes) {
        result.distances.back().push_back(dist[target]);
      }
    }
    return result;
  }

  // Fewest steps from the leftmost to the rightmost column after deploying
  // `start` recursively, performing `expansions` recursive expansions and
  // deploying everything in mundane mode.
  int64_t ShortestCrossing(char start, int expansions) const {
    if (!rooms.contains(start)) {
      throw std::runtime_error(std::string("Unknown room ") + start);
    }
    std::flat_map<char, Block> blocks;
    for (auto const &[name, room] : rooms) {
      blocks[name] = MundaneBlock(room);
    }
    int64_t block_size = size;
    for (int level = 0; level <= expansions; ++level) {
      std::flat_map<char, Block> expanded;
      for (auto const &[name, room] : rooms) {
        expanded[name] = ExpandedBlock(room, blocks, block_size);
      }
      blocks = std::move(expanded);
      block_size *= size;
    }

    Block const &workshop = blocks.at(start);
    int64_t best = kUnreachable;
    for (size_t a = 0; a < workshop.ports.size(); ++a) {
      for (size_t b = 0; b < workshop.ports.size(); ++b) {
        if (workshop.ports[a].side == kLeft &&
            workshop.ports[b].side == kRight) {
          best = std::min(best, workshop.distances[a][b]);
        }
      }
    }
    return best;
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
  std::println("AoC 2026 - Day 12");

  try {
    const std::filesystem::path input =
        args.size() > 1 ? args[1] : "../input.txt";
    auto const workshop = Workshop(ReadInput(input));

    const int64_t steps = workshop.ShortestCrossing('T', 8);
    if (steps == kUnreachable) {
      std::println("Part 1 - no path");
    } else {
      std::println("Part 1 - {}", steps);
    }
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
