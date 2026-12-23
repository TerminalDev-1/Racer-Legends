#include "thinking.hpp"
#include "../engine/language.hpp"
#include "../engine/pattern.hpp"
#include "../engine/util.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <optional>
#include <thread>

Thinking thinking;
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string safe(std::string text) {
  for (const char* mark : {"<|", "<tool"})
    for (size_t at; (at = text.find(mark)) != std::string::npos;) text.erase(at, std::string(mark).size());
  return text;
}
static const char* const ASK = "<|im_end|>\n<|im_start|>assistant\n<think></think>";

struct Thinking::Inside {
  using Stop = std::shared_ptr<std::atomic<bool>>;
  struct Job {
    int id;
    bool aside; // small talk, which makes room for anything else
    Stop stop;
    std::function<Answer(Job&)> run;
    Write write;
    Done done;
  };
  std::thread worker;
  std::mutex lock;
  std::condition_variable news;
  std::deque<std::shared_ptr<Job>> line;
  std::shared_ptr<Job> current;
  struct Event {
    std::shared_ptr<Job> job;
    std::optional<Answer> answer;
    std::string text;
  };
  std::vector<Event> events;
  int ids = 0;
  std::string path;
  std::atomic<bool> closing = false, awake = false, broken = false;

  // Only for the worker from here on.
  std::unique_ptr<Language> language;
  struct Head {
    std::vector<int> tokens;
    std::optional<Memory> memory;
  };
  std::map<std::string, Head> heads;
  std::vector<int> bias, modest, plain;

  void work() {
    try {
      language = std::make_unique<Language>(path, 4);
      // Answers come straight away; the long reasoning mode stays off.
      bias = language->cut("<think>", true);
      // Ara talks about the player and the city, never about herself. Those
      // words are simply not available to her.
      modest = bias;
      for (const char* word : {"I", "me", "my", "mine", "myself", "My", "Me"})
        for (const std::string& form : {std::string(word), " " + std::string(word)})
          if (const auto t = language->cut(form, false); t.size() == 1) modest.push_back(t[0]);
      // With a fact at hand there is nothing to look up or to operate.
      plain = modest;
      util::append(plain, language->cut("<tool_call>", true));
      head("nova");
      awake = true;
    } catch (const std::exception& e) {
      std::fprintf(stderr, "Ara: %s\n", e.what());
      broken = true;
    }
    while (!closing) {
      std::shared_ptr<Job> job;
      {
        std::unique_lock hold(lock);
        news.wait(hold, [&] { return closing || !line.empty(); });
        if (closing) return;
        current = job = line.front();
        line.pop_front();
      }
      Answer answer;
      if (!broken && !*job->stop) try {
          answer = job->run(*job);
        } catch (const std::exception& e) {
          std::fprintf(stderr, "Ara: %s\n", e.what());
        }
      std::lock_guard hold(lock);
      current.reset();
      events.push_back({job, answer, ""});
    }
  }
  // Reads the fixed instructions of a character once. Each question then only
  // costs its own few words.
  Head& head(const std::string& name) {
    Head& h = heads[name];
    if (h.memory) return h;
    h.tokens = {language->start()};
    util::append(h.tokens, language->cut(mindOf(name).prefix(), true));
    Memory fresh;
    const std::string file = path.substr(0, path.find_last_of('/') + 1) + "ara-" + name + ".mind";
    if (!language->recall(fresh, file, h.tokens)) {
      if (!language->read(fresh, h.tokens, &closing)) throw std::runtime_error("closing");
      if (!language->keep(fresh, file)) std::fprintf(stderr, "Ara: could not write %s\n", file.c_str());
    }
    h.memory.emplace(std::move(fresh));
    return h;
  }
  std::vector<int> talk(const Head& h, const Turns& turns) const {
    auto out = h.tokens;
    for (auto& [user, reply] : turns) {
      util::append(out, language->cut(safe(user), false));
      util::append(out, language->cut(ASK, true));
      util::append(out, language->cut(safe(reply), false));
      util::append(out, language->cut("<|im_end|>\n<|im_start|>user\n", true));
    }
    return out;
  }
  struct Manner {
    double temperature = 0.1;
    int most = 90;
    std::string start = "";
    const std::vector<int>* never = nullptr;
    std::function<bool(const std::string&)> text = {}; // false when that is enough
  };
  struct Thought : Parsed {
    std::string raw;
    int rate = 0;
  };
  struct Stopped : std::runtime_error {
    Stopped() : std::runtime_error("") {}
  };
  Thought think(Job& job, const std::string& name, const std::string& ask, const Turns& turns, const Manner& how) {
    Head& h = head(name);
    auto tokens = talk(h, turns);
    util::append(tokens, language->cut(safe(ask), false));
    util::append(tokens, language->cut(ASK + how.start, true));
    const double limit = now() + 25;
    Thought out;
    std::vector<int> made;
    double began = 0;
    while (int(made.size()) < how.most && now() < limit) {
      if (!language->read(*h.memory, tokens, job.stop.get()) || *job.stop || closing) return {};
      const std::span<const int> recent(made.end() - std::min<ptrdiff_t>(64, std::ssize(made)), made.end());
      const int t = language->pick({float(how.temperature), how.never ? *how.never : bias, recent});
      if (language->over(t)) break;
      if (made.empty()) began = now();
      made.push_back(t);
      tokens.push_back(t);
      out.raw += language->spell(t);
      size_t end = std::string::npos;
      for (const char* mark : {"<|im_end|>", "<|im_start|>", "</think>"}) end = std::min(end, out.raw.find(mark));
      if (end != std::string::npos) {
        out.raw.resize(end);
        break;
      }
      if (how.text && !how.text(out.raw)) break;
    }
    static_cast<Parsed&>(out) = parse(mindOf(name), how.start + out.raw);
    if (made.size() > 3) out.rate = int(util::round(double(made.size() - 1) / (now() - began)));
    return out;
  }
  int ask(bool aside, std::function<Answer(Job&)> run, Write write, Done done) {
    std::lock_guard hold(lock);
    auto job = std::make_shared<Job>(Job{++ids, aside, std::make_shared<std::atomic<bool>>(false), std::move(run), std::move(write), std::move(done)});
    const size_t waiting = line.size() + (current ? 1 : 0);
    // Anything else goes before small talk.
    if (!aside) {
      if (current && current->aside) *current->stop = true;
      for (auto& j : line)
        if (j->aside) *j->stop = true;
    }
    if (path.empty() || broken || waiting > 3 || (aside && (waiting || !awake)))
      events.push_back({job, Answer{}, ""});
    else
      line.push_back(job), news.notify_one();
    return job->id;
  }
  void write(const std::string& text) {
    std::lock_guard hold(lock);
    events.push_back({current, std::nullopt, text});
  }
};

Thinking::Thinking() : in(std::make_unique<Inside>()) {}
Thinking::~Thinking() { close(); }
void Thinking::close() {
  forget();
  {
    std::lock_guard hold(in->lock);
    in->closing = true;
  }
  in->news.notify_one();
  if (in->worker.joinable()) in->worker.join();
}
void Thinking::start(const std::string& model) {
  if (model.empty() || !Language::possible() || in->worker.joinable()) return;
  in->path = model;
  in->worker = std::thread([this] { in->work(); });
}
bool Thinking::possible() const { return !in->path.empty() && !in->broken; }
bool Thinking::ready() const { return in->awake; }

int Thinking::nova(Question q, Write write, Done done) {
  const bool tell = q.tell;
  return in->ask(
      tell,
      [this, q = std::move(q)](Inside::Job& job) {
        const bool sure = !q.fact.empty();
        const std::string ask = q.tell ? phrase::tell(q.state, q.fact) : phrase::nova(q.text, q.state, q.fact);
        std::string source = ask + "\n";
        for (auto& [user, reply] : q.turns) source += user + "\n" + reply + "\n";
        if (!sure) source += mindOf("nova").system;
        Answer out;
        for (int attempt = 0; attempt < (sure ? 2 : 3); attempt++) {
          std::string shown;
          const auto thought =
              in->think(job, "nova", ask, q.turns, {.temperature = 0.2 + attempt * 0.3, .never = sure ? &in->plain : &in->modest, .text = [&](const std::string& soFar) {
                                                      const std::string line = spoken(soFar);
                                                      if (!grounded(line, source)) return false;
                                                      if (line.size() > shown.size()) in->write(shown = line);
                                                      return sentencesIn(line) < 3;
                                                    }});
          if (*job.stop || in->closing) return Answer{};
          // A line that went wrong halfway still has its finished sentences.
          const std::string whole = spoken(thought.raw, true), reply = grounded(whole, source) ? whole : spoken(shown, true);
          out = {{}, reply, thought.rate, false, false};
          if (!thought.calls.empty() && !sure) {
            out.calls.assign(thought.calls.begin(), thought.calls.begin() + std::min<ptrdiff_t>(3, std::ssize(thought.calls)));
            return out;
          }
          if (!reply.empty() && (!sure || answers(reply, q.fact, q.tell))) {
            // Announcing a trip has to start one.
            if (const std::string place = spotIn(reply); !sure && !place.empty() && pattern::has(util::lower(reply), "\\b(?:let's go|on (?:the|our) way|heading|off to)\\b"))
              out.calls = {{"drive_to", {{"place", place}}}};
            return out;
          }
          if (!shown.empty()) in->write("");
        }
        const std::string asked = question(q.fact);
        out.say = asked.empty() ? q.fact : asked;
        return out;
      },
      std::move(write), std::move(done));
}
int Thinking::officer(Officer q, Done done) {
  return in->ask(
      false,
      [this, q = std::move(q)](Inside::Job& job) {
        if (q.ahead) {
          auto& h = in->head("officer");
          in->language->read(*h.memory, in->talk(h, q.turns), job.stop.get());
          return Answer{{}, "", 0, false, false};
        }
        const bool deciding = !q.options.empty();
        auto thought =
            in->think(job, "officer", phrase::officer(q), q.turns, {.temperature = 0.15, .most = deciding ? 80 : 48, .start = deciding ? "<tool_call>\n<function=" : ""});
        std::erase_if(thought.calls, [&](auto& c) { return !util::has(q.options, c.name); });
        return Answer{thought.calls, deciding && thought.calls.empty() ? "" : thought.say, thought.rate, false, false};
      },
      {}, std::move(done));
}
int Thinking::tone(std::string asked, std::string said, Done done) {
  return in->ask(
      false,
      [this, ask = phrase::listener(asked, said)](Inside::Job& job) {
        const auto word = pattern::match(util::lower(in->think(job, "listener", ask, {}, {.temperature = 0, .most = 4}).say), "panic|mistake|calm|joking|rude");
        return Answer{{}, word ? (*word)[0] : "", 0, false, false};
      },
      {}, std::move(done));
}
int Thinking::stranger(Stranger q, Done done) {
  return in->ask(
      false,
      [this, q = std::move(q)](Inside::Job& job) {
        const std::string ask = phrase::stranger(q.who, q.why, q.now, q.said);
        std::string source = ask + "\n";
        for (auto& [user, reply] : q.turns) source += user + "\n" + reply + "\n";
        for (int attempt = 0; attempt < 2 && !*job.stop; attempt++) {
          const auto thought = in->think(job, "stranger", ask, q.turns, {.temperature = 0.3 + attempt * 0.3, .most = 64});
          std::string raw = thought.raw;
          for (size_t at; (at = raw.find("<tool_call>")) != std::string::npos;) {
            const size_t end = raw.find("</tool_call>", at);
            raw = raw.substr(0, at) + " " + (end == std::string::npos ? "" : raw.substr(end + 12));
          }
          // A small model sometimes writes its tool out loud: "Walk away. See you."
          const bool left = pattern::has(util::lower(raw), "\\bwalk[_ ]away\\b");
          const std::string say = spoken(pattern::replace(raw, "^\\s*\\(?[Ww]alk[_ ]away\\)?[.!:,]?\\s*", ""), true);
          if (!say.empty() && grounded(say, source)) return Answer{{}, say, thought.rate, false, left || util::some(thought.calls, [](auto& c) { return c.name == "walk_away"; })};
        }
        return Answer{{}, "", 0, false, false};
      },
      {}, std::move(done));
}
int Thinking::dispatch(Chase q, Done done) {
  // The reply starts inside a tool call, so dispatch always picks a tactic.
  return in->ask(
      false,
      [this, q = std::move(q)](Inside::Job& job) {
        auto calls =
            in->think(job, "dispatch", phrase::dispatch(q.mph, q.range, q.available, q.results), {}, {.temperature = 0, .most = 20, .start = "<tool_call>\n<function="}).calls;
        std::erase_if(calls, [&](auto& c) { return !util::has(q.available, c.name); });
        return Answer{calls, "", 0, false, false};
      },
      {}, std::move(done));
}
void Thinking::stop(int id) {
  std::lock_guard hold(in->lock);
  auto end = [&](auto& job) {
    if (job && job->id == id) *job->stop = true, job->write = {}, job->done = {};
  };
  end(in->current);
  for (auto& j : in->line) end(j);
  for (auto& e : in->events) end(e.job);
}
void Thinking::forget() {
  std::lock_guard hold(in->lock);
  auto end = [](auto& job) { *job->stop = true, job->write = {}, job->done = {}; };
  if (in->current) end(in->current);
  for (auto& j : in->line) end(j);
  for (auto& e : in->events) end(e.job);
}
void Thinking::update() {
  std::vector<Inside::Event> events;
  {
    std::lock_guard hold(in->lock);
    events.swap(in->events);
  }
  // Whatever one of them does may stop another, so ask again every time.
  for (auto& e : events) {
    if (e.answer ? !e.job->done : !e.job->write || *e.job->stop) continue;
    if (e.answer) {
      const Done done = std::move(e.job->done);
      done(*e.answer);
    } else {
      const Write write = e.job->write;
      write(e.text);
    }
  }
}
