// Port of the Texts page of apps.js: an inbox of conversations, and one
// conversation at a time.
#include "phone.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
// As much of a line as fits, with dots where it was cut off.
static std::string shorten(Canvas& c, std::string s, double wide) {
  if (c.measureText(s) <= wide) return s;
  while (!s.empty() && c.measureText(s + "…") > wide) {
    while (!s.empty() && (s.back() & 0xc0) == 0x80) s.pop_back();
    if (!s.empty()) s.pop_back();
  }
  return s + "…";
}
void face(Canvas& c, double x, double y, double size, const std::string& name, const char* color) {
  box(c, x, y, size, size, size / 2, color, {{false, 0, 2, 3, 0, "#0b12164d"}, {true, 0, 4, 5, -2, "#ffffff80"}, {true, 0, -4, 6, -2, "#00000059"}});
  c.font = "800 " + T::fixed(size * 0.42) + "px Barlow";
  c.fillStyle = "#ffffff";
  c.textAlign = "center";
  c.fillText(name == STRANGER ? "?" : name.substr(0, 1), x + size / 2, y + size * 0.645);
  c.textAlign = "start";
}
void Phone::openThread(const std::string& name) {
  thread = name;
  if (name == STRANGER)
    unseen = false;
  else
    gossip.read(name);
  scroll = 1e9;
  version++;
}
bool Phone::reading(const std::string& name) const { return open && page == "texts" && thread == name; }
// What decides whether the page has to be drawn again.
std::string Phone::textKey() const {
  if (thread != STRANGER && !thread.empty()) return thread + std::to_string(gossip.edits) + gossip.typing();
  return thread + std::to_string(gossip.edits) + stranger->typing() + std::to_string(stranger->log.size()) + (stranger->log.empty() ? "" : stranger->log.back().text) +
         std::to_string(int(stranger->stage())) + (unseen ? "!" : "");
}
void Phone::inbox(Canvas& c) {
  const double left = w * 0.05 + 0.3 * em, wide = w * 0.9 - 0.6 * em, high = 3.7 * em;
  struct Line {
    std::string name, last;
    bool unread;
    const char* color;
  };
  std::vector<Line> lines;
  // The stranger stays on top: that one can get you out of the country.
  const WayOut::Note* last = stranger->log.empty() ? nullptr : &stranger->log.back();
  const std::string says = !stranger->typing().empty() ? "typing…" : last ? last->text : "If the heat gets too high, text me.";
  lines.push_back({STRANGER, (last && last->from.empty() ? "You: " : "") + says, !stranger->typing().empty() || (last && !last->from.empty() && unseen), "#5a6b80"});
  for (auto& r : gossip.inbox()) lines.push_back({r.name, (r.last->from.empty() ? "You: " : "") + r.last->text, r.unread, r.color});
  double y = 0.4 * em - scroll;
  for (auto& l : lines) {
    if (y + high > -10 && y < tall() + 10) {
      button(c, left, y, wide, high, 0.8 * em, 0);
      face(c, left + 0.65 * em, y + 0.6 * em, 2.4 * em, l.name, l.color);
      const double in = left + 3.75 * em, room = wide - 4.5 * em - (l.unread ? 1.4 * em : 0);
      c.font = font(700, 1);
      c.fillStyle = INK;
      c.fillText(shorten(c, l.name, room), in, y + 1.6 * em);
      c.font = font(l.unread ? 700 : 600, 0.9);
      c.fillStyle = l.unread ? INK : INK2;
      c.fillText(shorten(c, l.last, room), in, y + 2.85 * em);
      if (l.unread) box(c, left + wide - 1.45 * em, y + (high - 0.7 * em) / 2, 0.7 * em, 0.7 * em, 0.35 * em, "#1b74ee");
      press(left, y, wide, high, [this, name = l.name] { openThread(name); });
    }
    y += high + 0.75 * em;
  }
  most = std::max(0., y + scroll - tall());
}
void Phone::texts(Canvas& c) {
  if (thread.empty()) return inbox(c);
  const double left = w * 0.05 + 0.3 * em, wide = w * 0.9 - 0.6 * em, size = em, lead = size * 1.38;
  const bool him = thread == STRANGER;
  // What can be sent back, along the bottom.
  std::vector<std::pair<std::string, std::string>> answers;
  if (him)
    for (auto& a : stranger->replies()) answers.push_back({a.id, a.text});
  else if (thread != "Claude" && gossip.idle())
    for (auto& a : Gossip::replies) answers.push_back({a.id, a.text});
  struct Key {
    double x, y, w;
    size_t which;
  };
  std::vector<Key> buttons;
  const double tallKey = 2.35 * em;
  double x = 0, row = 0;
  c.font = font(600, 1);
  size_t first = 0;
  auto right = [&] { // every row sits against the right
    for (size_t i = first; i < buttons.size(); i++) buttons[i].x += left + wide - (x - 0.5 * em);
    first = buttons.size();
  };
  for (size_t i = 0; i < answers.size(); i++) {
    const double b = std::min(wide, c.measureText(answers[i].second) + 1.84 * em);
    if (x > 0 && x + b > wide) right(), x = 0, row += tallKey + 0.65 * em;
    buttons.push_back({x, row, b, i});
    x += b + 0.5 * em;
  }
  right();
  const double keys = answers.empty() ? 0.7 * em : row + tallKey + 1.7 * em, room = tall() - keys;

  struct Bubble {
    std::vector<std::string> lines;
    std::string who;
    bool mine, faint;
    double high;
  };
  std::vector<Bubble> list;
  double all = 0.4 * em;
  std::string before;
  auto add = [&](const std::string& from, const std::string& text, bool faint = false) {
    c.font = font(600, 1);
    Bubble b{wrapText(c, text, wide * 0.84 - 1.7 * size), him && !from.empty() && from != before ? from : "", from.empty(), faint, 0};
    b.high = double(std::max<size_t>(1, b.lines.size())) * lead + 1.24 * size;
    before = from;
    all += b.high + 0.5 * em + (b.who.empty() ? 0 : 1.75 * em);
    list.push_back(std::move(b));
  };
  if (him) {
    for (auto& m : stranger->log) add(m.from, m.text);
    if (!stranger->typing().empty()) add(stranger->typing(), "typing…", true);
  } else if (const auto it = gossip.threads.find(thread); it != gossip.threads.end()) {
    for (auto& m : it->second) add(m.from, m.text);
    if (gossip.typing() == thread) add(thread, "typing…", true);
  }
  if (list.empty()) {
    c.fillStyle = INK2;
    c.textAlign = "center";
    c.font = font(600, 1);
    double y = room / 2 - 2 * em;
    for (auto& l : wrapText(c, "No messages yet. If the heat gets too high, you have a contact.", wide - 1.2 * em)) c.fillText(l, w / 2, y += 1.45 * em);
    c.textAlign = "start";
  }
  most = std::max(0., all - room);
  scroll = util::clamp(scroll, 0, most);
  c.save();
  c.beginPath();
  c.rect(0, 0, w, room);
  c.clip();
  double y = 0.4 * em - scroll;
  for (auto& b : list) {
    if (!b.who.empty()) {
      c.font = font(600, 0.87);
      c.fillStyle = INK2;
      c.fillText(b.who, left + 0.25 * em, y + 1.2 * em);
      y += 1.75 * em;
    }
    if (y + b.high > -10 && y < room + 10) {
      c.font = font(600, 1);
      double widest = 0;
      for (auto& l : b.lines) widest = std::max(widest, c.measureText(l));
      const double bw = widest + 1.7 * size, bx = b.mine ? left + wide - bw : left;
      bubble(c, bx, y, bw, b.high, size, b.mine);
      c.fillStyle = b.mine ? "#ffffff" : b.faint ? INK2 : INK;
      for (size_t n = 0; n < b.lines.size(); n++) c.fillText(b.lines[n], bx + 0.85 * size, y + 0.62 * size + (double(n) + 0.74) * lead);
    }
    y += b.high + 0.5 * em;
  }
  c.restore();
  for (auto& b : buttons) {
    const double at = room + 0.6 * em + b.y;
    button(c, b.x, at, b.w, tallKey, 0.8 * em, 0);
    c.font = font(600, 1);
    c.fillStyle = INK;
    c.textAlign = "center";
    c.fillText(answers[b.which].second, b.x + b.w / 2, at + 1.52 * em, b.w - em);
    c.textAlign = "start";
    press(b.x, at, b.w, tallKey, [this, him, id = answers[b.which].first] {
      if (!him) return void(gossip.reply(thread, id));
      stranger->send(id);
      scroll = 1e9;
      if (id == "show")
        show("maps");
      else if (id == "pickup")
        hide();
    });
  }
}
