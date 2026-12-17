#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <print>
#include <ranges>
#include <span>
#include <stdckdint.h>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

enum class FrequencyOrder { kMostCommon, kLeastCommon };

// Multiplies the three IDs that occur most (or least) often. IDs with equal
// frequency are ranked by value, so the result never depends on the iteration
// order of the hash map.
std::int64_t TopThreeProduct(const std::vector<int> &ids,
                             FrequencyOrder sort_order) {
  std::unordered_map<int, int> id_count;
  for (const int id : ids) {
    ++id_count[id];
  }

  std::vector<std::pair<int, int>> counts(id_count.begin(), id_count.end());
  static constexpr std::ptrdiff_t kTopN = 3;
  if (std::ssize(counts) < kTopN) {
    throw std::runtime_error("Required at least three different IDs");
  }

  const auto ranking = [sort_order](const auto &a, const auto &b) {
    if (a.second != b.second) {
      return sort_order == FrequencyOrder::kMostCommon ? a.second > b.second
                                                       : a.second < b.second;
    }
    return a.first < b.first;
  };
  std::ranges::partial_sort(counts, counts.begin() + kTopN, ranking);

  const auto multiply = [](std::int64_t product, int id) {
    if (ckd_mul(&product, product, std::int64_t{id})) {
      throw std::overflow_error("Product of the IDs does not fit in 64 bits");
    }
    return product;
  };
  auto top_ids = counts | std::views::take(kTopN) | std::views::keys;
  return std::ranges::fold_left(top_ids, std::int64_t{1}, multiply);
}

std::vector<int> ReadInput(const std::filesystem::path &input_file) {
  std::ifstream input_file_stream(input_file);
  if (!input_file_stream) {
    throw std::runtime_error("Could not open input file: " +
                             input_file.string());
  }

  std::vector<int> result;
  std::string line;
  while (std::getline(input_file_stream, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (!line.empty()) {
      result.push_back(std::stoi(line));
    }
  }
  return result;
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 1");

  try {
    const std::filesystem::path input_file =
        args.size() > 1 ? args[1] : "../input.txt";
    const std::vector<int> input_data = ReadInput(input_file);

    std::println("Part 1 - {}",
                 TopThreeProduct(input_data, FrequencyOrder::kMostCommon));
    std::println("Part 2 - {}",
                 TopThreeProduct(input_data, FrequencyOrder::kLeastCommon));
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }

  return 0;
}
