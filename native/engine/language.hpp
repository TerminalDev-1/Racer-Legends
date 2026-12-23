// Runs the language model that thinks for Ara, the police and everybody on the
// street: LFM3 1.7B by Liquid AI, straight from its GGUF file, on the
// processor and without any library.
#pragma once
#include <atomic>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What one character has read so far. A conversation goes on from here, so
// nothing is ever read twice.
class Memory {
public:
  Memory();
  Memory(Memory&&) noexcept;
  ~Memory();
  const std::vector<int>& tokens() const { return read; }

private:
  friend class Language;
  struct Notes;
  std::unique_ptr<Notes> notes;
  std::vector<int> read;
};

class Language {
public:
  // Throws a std::runtime_error with the reason when the file is no good.
  Language(const std::string& path, int threads);
  ~Language();
  static bool possible(); // whether this processor can do it at all

  // Text to the pieces of words that the model knows, and back. With `marks`
  // the text may also hold control marks, such as <|im_end|>.
  std::vector<int> cut(std::string_view text, bool marks) const;
  std::string spell(int token) const;
  int start() const;          // comes before everything else
  bool over(int token) const; // the model has nothing more to say

  // Makes a memory hold exactly these words. Whatever it shares with what
  // was read before stays. False if `stop` came first.
  bool read(Memory& memory, std::span<const int> tokens, const std::atomic<bool>* stop = nullptr);
  // How likely each word piece is to come next, before any scaling.
  std::span<float> chances();

  struct Taste {
    float temperature = 0;
    std::span<const int> never;  // pieces that may not be used
    std::span<const int> recent; // pieces that were just used, a bit less likely now
  };
  int pick(const Taste& taste);

  // Keeps what was read in a file, for the next time the game starts.
  bool keep(const Memory& memory, const std::string& path) const;
  bool recall(Memory& memory, const std::string& path, std::span<const int> tokens) const;

private:
  struct Model;
  std::unique_ptr<Model> model;
  std::mt19937 dice{std::random_device{}()};
};
