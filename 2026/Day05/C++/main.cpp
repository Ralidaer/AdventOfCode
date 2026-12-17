#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <optional>
#include <print>
#include <span>
#include <stdckdint.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

enum class ButtonType { Append, Multiply, Divide, Replace, Octal, Backspace };

struct Button {
  ButtonType type;
  std::uint64_t value = 0;
  // Append: 10^(number of appended digits); Replace: source and target digits.
  std::uint64_t shift = 1;
  std::uint8_t from = 0;
  std::uint8_t to = 0;
};

using Value = std::uint64_t;
using MaybeValue = std::optional<Value>;

// std::nullopt when the result does not fit in Value.
MaybeValue CheckedMul(Value a, Value b) {
  Value result = 0;
  return ckd_mul(&result, a, b) ? std::nullopt : MaybeValue(result);
}

MaybeValue CheckedAdd(Value a, Value b) {
  Value result = 0;
  return ckd_add(&result, a, b) ? std::nullopt : MaybeValue(result);
}

Value ParseNumber(const std::string &text) {
  if (text.empty() ||
      !std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; })) {
    throw std::runtime_error("Invalid number in button definition: " + text);
  }
  Value value = 0;
  for (const char digit : text) {
    if (ckd_mul(&value, value, Value{10}) ||
        ckd_add(&value, value, static_cast<Value>(digit - '0'))) {
      throw std::overflow_error("Number in button definition is too large");
    }
  }
  return value;
}

Button ParseButton(const std::string &token) {
  using enum ButtonType;
  if (token.size() < 3 || token.front() != '[' || token.back() != ']') {
    throw std::runtime_error("Invalid button definition: " + token);
  }
  const std::string label = token.substr(1, token.size() - 2);

  if (label == "oct") {
    return {.type = Octal};
  }
  if (label == "bksp") {
    return {.type = Backspace};
  }
  if (label.front() == '*') {
    return {.type = Multiply, .value = ParseNumber(label.substr(1))};
  }
  if (label.front() == '/') {
    const Value divisor = ParseNumber(label.substr(1));
    if (divisor == 0) {
      throw std::runtime_error("Division button cannot divide by zero");
    }
    return {.type = Divide, .value = divisor};
  }

  const std::size_t arrow = label.find("->");
  if (arrow != std::string::npos) {
    const std::string from = label.substr(0, arrow);
    const std::string to = label.substr(arrow + 2);
    if (from.size() != 1 || to.size() != 1 || from[0] < '0' || from[0] > '9' ||
        to[0] < '0' || to[0] > '9') {
      throw std::runtime_error("Invalid digit replacement button: " + token);
    }
    return {.type = Replace,
            .from = static_cast<std::uint8_t>(from[0] - '0'),
            .to = static_cast<std::uint8_t>(to[0] - '0')};
  }

  Button button{.type = Append, .value = ParseNumber(label)};
  for (std::size_t i = 0; i < label.size(); ++i) {
    if (ckd_mul(&button.shift, button.shift, Value{10})) {
      throw std::overflow_error("Appended number is too long");
    }
  }
  return button;
}

std::vector<Button> ReadButtons(const std::string &input_path) {
  std::ifstream input(input_path);
  if (!input) {
    throw std::runtime_error("Unable to open input file: " + input_path);
  }

  std::vector<Button> buttons;
  std::string token;
  while (input >> token) {
    buttons.push_back(ParseButton(token));
  }
  if (buttons.empty()) {
    throw std::runtime_error("Input contains no buttons");
  }
  return buttons;
}

// Writes the digits of `value` in `base`, each passed through `map_digit`, as
// a decimal number. Returns std::nullopt when the result does not fit in Value.
template <std::invocable<Value> DigitMap>
MaybeValue RewriteDigits(Value value, Value base, DigitMap map_digit) {
  Value result = 0;
  Value place = 1;
  do {
    Value term = 0;
    if (ckd_mul(&term, map_digit(value % base), place) ||
        ckd_add(&result, result, term)) {
      return std::nullopt;
    }
    value /= base;
    if (value != 0 && ckd_mul(&place, place, Value{10})) {
      return std::nullopt;
    }
  } while (value != 0);
  return result;
}

// Returns std::nullopt when the result does not fit in Value.
MaybeValue Press(Value value, const Button &button) {
  using enum ButtonType;
  switch (button.type) {
  case Append:
    if (value == 0) {
      return button.value;
    }
    return CheckedMul(value, button.shift).and_then([&button](Value shifted) {
      return CheckedAdd(shifted, button.value);
    });
  case Multiply:
    return CheckedMul(value, button.value);
  case Divide:
    return value / button.value;
  case Replace:
    return RewriteDigits(value, 10, [&button](Value digit) {
      return digit == button.from ? Value{button.to} : digit;
    });
  case Octal:
    return RewriteDigits(value, 8, [](Value digit) { return digit; });
  case Backspace:
    return value / 10;
  }
  throw std::runtime_error("Unsupported button type");
}

Value SumReachableInThreePresses(const std::vector<Button> &buttons) {
  std::vector<Value> reachable{0};
  std::vector<Value> current{0};

  for (int presses = 0; presses < 3; ++presses) {
    std::vector<Value> next;
    next.reserve(current.size() * buttons.size());
    for (const Value value : current) {
      for (const Button &button : buttons) {
        const auto result = Press(value, button);
        if (!result) {
          throw std::overflow_error("Displayed value overflowed");
        }
        next.push_back(*result);
      }
    }
    std::ranges::sort(next);
    next.erase(std::ranges::unique(next).begin(), next.end());
    reachable.insert(reachable.end(), next.begin(), next.end());
    current = std::move(next);
  }

  std::ranges::sort(reachable);
  reachable.erase(std::ranges::unique(reachable).begin(), reachable.end());

  Value sum = 0;
  for (const Value value : reachable) {
    if (ckd_add(&sum, sum, value)) {
      throw std::overflow_error("Sum of reachable values overflowed");
    }
  }
  return sum;
}

Value SumAllReachable(const std::vector<Button> &buttons) {
  constexpr Value max_display_value = 9999;
  std::vector<bool> visited(max_display_value + 1, false);
  std::vector<Value> pending{0};
  visited[0] = true;
  Value sum = 0;

  while (!pending.empty()) {
    const Value value = pending.back();
    pending.pop_back();
    sum += value;
    for (const Button &button : buttons) {
      const auto pressed = Press(value, button);
      const Value result =
          pressed && *pressed <= max_display_value ? *pressed : value;
      if (!visited[result]) {
        visited[result] = true;
        pending.push_back(result);
      }
    }
  }
  return sum;
}

int main(int argc, char *argv[]) {
  const std::span<char *> args(argv, static_cast<std::size_t>(argc));
  std::println("AoC 2026 - Day 5");
  try {
    const std::string input_path = args.size() > 1 ? args[1] : "../input.txt";
    const std::vector<Button> buttons = ReadButtons(input_path);
    std::println("Part 1 - {}", SumReachableInThreePresses(buttons));
    std::println("Part 2 - {}", SumAllReachable(buttons));
  } catch (const std::exception &error) {
    std::println(stderr, "Error: {}", error.what());
    return 1;
  }
  return 0;
}
