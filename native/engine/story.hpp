#pragma once
// A scene written from top to bottom, that waits in between: for a line to be
// spoken, for an answer, for a door to open. It can be dropped at any moment,
// and whatever it was still waiting for is forgotten.
#include <coroutine>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

class Story {
public:
  struct promise_type {
    bool running = false, dropped = false;
    Story get_return_object() { return Story(std::coroutine_handle<promise_type>::from_promise(*this)); }
    std::suspend_always initial_suspend() noexcept { return {}; }
    struct End {
      bool gone;
      bool await_ready() noexcept { return gone; }
      void await_suspend(std::coroutine_handle<promise_type> h) noexcept { h.promise().running = false; }
      void await_resume() noexcept {}
    };
    // Dropped while it was busy: nobody else is going to clean this one up.
    End final_suspend() noexcept { return {dropped}; }
    void return_void() {}
    void unhandled_exception() { std::abort(); }
  };
  using Handle = std::coroutine_handle<promise_type>;
  Story() = default;
  Story(Story&& o) noexcept : h(std::exchange(o.h, nullptr)) {}
  Story& operator=(Story&& o) noexcept {
    if (this != &o) drop(), h = std::exchange(o.h, nullptr);
    return *this;
  }
  ~Story() { drop(); }
  // Plays until the first thing it has to wait for.
  void start() { go(h); }
  // Over, wherever it is. A story may drop itself: then it plays on until it has
  // to wait again, and ends there.
  void drop() {
    const Handle it = std::exchange(h, nullptr);
    if (!it) return;
    if (it.promise().running)
      it.promise().dropped = true;
    else
      it.destroy();
  }
  bool playing() const { return h && !h.done(); }
  static void go(Handle h) {
    h.promise().running = true;
    h.resume();
  }

private:
  explicit Story(Handle h) : h(h) {}
  Handle h;
};
// Waits for an answer. `ask` gets a function to call with it, right away or later,
// once. Calling it after the story was dropped does nothing.
template <class X>
class Answered {
public:
  using Give = std::function<void(X)>;
  explicit Answered(std::function<void(Give)> ask) : ask(std::move(ask)) {}
  Answered(const Answered&) = delete;
  ~Answered() { note->story = nullptr; }
  bool await_ready() const noexcept { return false; }
  bool await_suspend(Story::Handle h) {
    if (h.promise().dropped) {
      h.destroy();
      return true;
    }
    const auto n = note;
    ask([n](X x) {
      if (n->answer) return;
      n->answer = std::move(x);
      if (n->story) Story::go(std::exchange(n->story, nullptr));
    });
    if (n->answer) return false;
    // Asking may have been the end of it.
    if (h.promise().dropped) {
      h.destroy();
      return true;
    }
    n->story = h;
    h.promise().running = false;
    return true;
  }
  X await_resume() { return std::move(*note->answer); }

private:
  struct Note {
    std::optional<X> answer;
    Story::Handle story;
  };
  std::shared_ptr<Note> note = std::make_shared<Note>();
  std::function<void(Give)> ask;
};
