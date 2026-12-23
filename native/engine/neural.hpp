// Runs a neural network out of a file. ONNX Runtime does the sums, the same
// engine the original game installs. It is opened while the game runs, so
// without it the game only goes without voices and hearing.
#pragma once
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <vector>

class Neural {
public:
  // `find` gives a function out of a program library. Everything here throws a
  // std::runtime_error with the reason when something is missing.
  using Find = void* (*)(const std::string& library, const char* name);
  Neural(Find find, const std::string& library, const std::string& model, int threads);
  ~Neural();
  Neural(const Neural&) = delete;
  Neural& operator=(const Neural&) = delete;

  // A block of numbers. The ones that go in only borrow them.
  using Value = std::shared_ptr<void>;
  using Shape = std::initializer_list<int64_t>;
  Value wrap(std::span<const float> numbers, Shape shape) const { return wrap(numbers.data(), numbers.size_bytes(), shape, 1); }
  Value wrap(std::span<const int64_t> numbers, Shape shape) const { return wrap(numbers.data(), numbers.size_bytes(), shape, 7); }
  Value wrap(std::span<const bool> numbers, Shape shape) const { return wrap(numbers.data(), numbers.size_bytes(), shape, 9); }
  std::vector<Value> run(std::span<const char* const> names, std::span<const Value> in, std::span<const char* const> results) const;
  std::span<const float> read(const Value& value) const;

private:
  template <int INDEX, class... Values>
  void call(Values... values) const;
  void check(void* status) const;
  Value wrap(const void* numbers, size_t bytes, Shape shape, int kind) const;
  const void* const* api = nullptr;
  void *world = nullptr, *settings = nullptr, *session = nullptr, *memory = nullptr;
};
