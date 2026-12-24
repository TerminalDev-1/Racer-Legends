#pragma once
// Port of Ara's part of apps.js: she listens, looks things up, does what she is
// asked, and starts talking when it is quiet. How she looks is up to the phone.
#include "companion.hpp"
#include "directions.hpp"
#include "patrol.hpp"
#include "thinking.hpp"

struct Ara {
  struct Status {
    Trip trip;
    P at;
    bool walking = false, afloat = false, paused = false;
    bool calm = false; // nothing is chasing anyone and nothing is in the way
    int mph = 0;
    double hour = 12;
    bool indoors = false;
    std::string room;        // which building they are in
    std::string sky, notice; // "10:26 · Sunny", and what the game said last
  };
  // What she can do in the game.
  struct Hands {
    std::function<Status()> status;
    std::function<void(const Order&)> act;
    std::function<void(int style, std::optional<P> near)> travel, accept;
    std::function<void(const std::string& page)> open; // of the phone; nothing closes it
    std::function<bool()> watched;                     // whether her chat is on the screen
    std::function<const Model&()> car;
    std::function<void()> enter, leave; // the building in front of them
    std::function<void()> next;         // on duty, whoever is up next
    std::function<bool()> loaded;       // there is a bag with money in it
  };
  struct Offer {
    std::string label;
    std::function<void()> run;
  };
  // The chat, from the top down.
  struct Message {
    enum Kind { hers, mine, suggestion, proposal } kind = hers;
    std::string text;
    bool typing = false;
    std::function<void()> run;
  };
  using Bubble = std::shared_ptr<Message>;
  std::vector<Bubble> chat;
  int edits = 0; // counts every change
  // Her last words, for as long as they stay on the screen.
  struct Caption {
    std::string text;
    std::optional<Offer> offer;
    double left = 0, shown = 0;
    bool on = false;
  } caption;
  bool unread = false;
  bool wondering() const { return bool(request); }
  std::string engine; // what the line above the chat says
  int rate = 0;       // words a second, or nearly

  Ara(Ledger& ledger, Patrol& police, const std::vector<Door>& shops, Hands hands);
  ~Ara();
  // Something typed, or spoken and then answered out loud.
  void submit(const std::string& text, bool aloud = false);
  // For the microphone: false when it was not meant for her.
  bool hear(const std::string& text);
  void tick(double dt, bool typing);
  // She says something without having to think about it.
  void announce(const std::string& text, bool aloud = true, std::optional<Offer> next = {});
  std::vector<Job> jobs(std::optional<P> from = {}) const;
  void silence(); // the caption goes away

  std::string answer(const std::string& question); // what she knows without thinking

private:
  struct Line { // one message while it is being written
    Bubble bubble;
    std::string told; // out loud so far
    bool open = false, aloud = true;
  };
  struct Request {
    int id = 0;
    bool tell = false, over = false;
    std::shared_ptr<Line> line;
  };
  struct Ask {
    std::string text, fact;
    bool tell = false;
    std::optional<Offer> next;
    std::function<void(const std::vector<Call>&)> done;
    std::function<void()> failed;
  };
  Ledger& ledger;
  Patrol& police;
  const std::vector<Door>& shops;
  Hands hands;
  std::map<std::string, std::function<void()>> tools;
  Companion agent;
  TripReporter reporter;
  Turns turns; // the last things said, so a "why?" makes sense to her
  std::shared_ptr<Request> request;
  std::optional<Job> last; // the one she mentioned
  std::optional<P> lastNear;
  double clock = 0, asked = 0, warned = 0, clean = 0, rant = 12;
  int roasted = 0;

  std::shared_ptr<Line> line(bool aloud);
  void write(Line& l, const std::string& text);
  void end(Line& l, const std::string& text, std::optional<Offer> next);
  void drop();
  void converse(Ask ask, bool aloud);
  std::string snapshot(bool brief) const;
  void speakUp();
  void scout(const Route& plan);
  void tip(const std::string& fact, std::optional<Offer> next = {});
  void heed(const Status& s, double dt);
  void execute(const std::function<void()>& what, bool aloud);
  void run(const Order& order);
  std::function<void()> tool(const std::string& name) const;
  void searchJobs(const std::string& text, bool aloud);
  void takeJob(const Job& job, bool aloud, std::optional<P> near = {});
  void use(const Call& call, bool aloud);
  std::string nextRoast();
};
