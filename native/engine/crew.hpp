// A few helpers that share one big sum between processor cores.
#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

class Crew {
public:
  explicit Crew(int people);
  ~Crew();
  Crew(const Crew&) = delete;
  Crew& operator=(const Crew&) = delete;

  int size() const { return (int)threads.size() + 1; }

  // Calls work(i) for every i below `count`, on all cores, and waits for
  // the last one. Whoever is done first takes the next number.
  template <class Work>
  void share(int count, const Work& work) {
    if (count <= 1 || threads.empty()) {
      for (int i = 0; i < count; i++) work(i);
      return;
    }
    start(count, [](const void* w, int i) { (*(const Work*)w)(i); }, &work);
  }

private:
  using Call = void (*)(const void*, int);
  void start(int count, Call call, const void* work);
  void help();
  void loop();

  std::vector<std::thread> threads;
  std::mutex lock;
  std::condition_variable wake;
  std::atomic<unsigned> round{0};
  std::atomic<int> next{0}, busy{0};
  std::atomic<bool> over{false};
  int total = 0;
  Call call = nullptr;
  const void* work = nullptr;
};
