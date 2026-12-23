#include "crew.hpp"
#include <immintrin.h>

Crew::Crew(int people) {
  for (int i = 1; i < people; i++) threads.emplace_back([this] { loop(); });
}

Crew::~Crew() {
  {
    std::lock_guard hold(lock);
    over = true;
    round++;
  }
  wake.notify_all();
  for (auto& t : threads) t.join();
}

void Crew::help() {
  for (int i; (i = next.fetch_add(1, std::memory_order_relaxed)) < total;) call(work, i);
}

void Crew::start(int count, Call c, const void* w) {
  {
    std::lock_guard hold(lock);
    total = count;
    call = c;
    work = w;
    next.store(0, std::memory_order_relaxed);
    busy.store((int)threads.size(), std::memory_order_relaxed);
    round.fetch_add(1, std::memory_order_release);
  }
  wake.notify_all();
  help();
  // The others are on their last piece, so this is a very short wait.
  for (int spins = 0; busy.load(std::memory_order_acquire); spins++)
    if (spins < 4000)
      _mm_pause();
    else
      std::this_thread::yield();
}

void Crew::loop() {
  unsigned seen = 0;
  for (;;) {
    // One sum follows the next within microseconds, so look out for it a
    // moment before going to sleep.
    for (int spins = 0; round.load(std::memory_order_acquire) == seen && spins < 6000; spins++) _mm_pause();
    if (round.load(std::memory_order_acquire) == seen) {
      std::unique_lock hold(lock);
      wake.wait(hold, [&] { return round.load(std::memory_order_acquire) != seen; });
    }
    seen = round.load(std::memory_order_acquire);
    if (over) return;
    help();
    busy.fetch_sub(1, std::memory_order_release);
  }
}
