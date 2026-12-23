#pragma once
// Port of hearing.js: runs a trial. The cast says its lines, the camera cuts to
// whoever speaks, and the defendant answers with a button, by typing or out loud.
#include "../engine/story.hpp"
#include "dialog.hpp"
#include "trial.hpp"

struct Hearing {
  // What happens in the room: begin and end, and cut, say, hush and gavel.
  using Stage = std::function<void(const std::string& what, const std::string& who)>;
  Hearing(Dialog& panel, Stage stage, std::function<void(const Patrol::Sentence&)> finish);
  void begin(const Trial::About& about);
  void close();
  bool open() const { return trial.has_value(); }
  void skip(); // on to the next line
  bool hear(const std::string& text);
  void answer(const std::string& said);

private:
  using Take = std::function<std::string(const std::string&)>; // empty: that was no answer
  Dialog& panel;
  Stage stage;
  std::function<void(const Patrol::Sentence&)> finish;
  std::optional<Trial> trial;
  std::string record;
  Story story;
  std::function<void()> next;
  Take take;
  std::function<void(std::string)> done;
  Answered<bool> line(std::string who, std::string text, std::string shot = "");
  Answered<std::string> reply(std::vector<std::string> options, Take take);
  Story hold();
};
