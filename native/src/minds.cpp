#include "minds.hpp"
#include "../engine/canvas.hpp"
#include "../engine/pattern.hpp"
#include "minds-data.hpp"
#include <cstring>
using namespace pattern;

const Mind& mindOf(const std::string& name) {
  return *util::find(minds, [&](auto& m) { return m.name == name; });
}

namespace phrase {
std::string nova(const std::string& text, const std::string& now, const std::string& fact) {
  return text + "\n[Now: " + now + "]" + (fact.empty() ? "" : "\n[Fact: " + fact + "]");
}
std::string tell(const std::string& now, const std::string& fact) { return nova("(The player is quiet. Speak first.)", now, fact); }
static std::string joined(const std::vector<std::string>& list, const char* between) {
  std::string out;
  for (auto& s : list) out += (out.empty() ? "" : between) + s;
  return out;
}
std::string officer(const Stop& s) {
  return (s.open.empty() ? "" : "New case. " + s.open + "\n") + "Reyes asked: " + s.asked + "\nDriver: " + s.said + "\n[" + s.note +
         (s.options.empty() ? "" : " Decide: " + joined(s.options, " or ") + ".") + "]";
}
std::string listener(const std::string& asked, const std::string& said) { return "Officer: " + asked + "\nDriver: " + said; }
std::string stranger(const std::string& who, const std::string& why, const std::string& now, const std::string& said) {
  return "[You: " + who + ". You came over to " + why + ". Now: " + now + "]\n" + (said.empty() ? "(You walk up to the player. Speak first.)" : "Player: " + said);
}
std::string dispatch(int mph, int range, const std::vector<std::string>& available, const std::string& results) {
  return "Suspect at " + std::to_string(mph) + " mph, cruiser " + std::to_string(range) + " m behind.\nReady: " + joined(available, ", ") + ".\nResults so far: " + results;
}
}

// Little pictures and markup are for reading, not for saying.
static std::string plain(const std::string& text) {
  std::string out;
  for (size_t i = 0; i < text.size();) {
    const unsigned char c = (unsigned char)text[i];
    const size_t n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    if (n == 1) {
      if (!std::strchr("*_#`\"", c)) out += char(c);
    } else {
      const auto code = codepoints(text.substr(i, n));
      const unsigned u = code.empty() ? 0 : code[0];
      const bool picture = u == 0xa9 || u == 0xae || u == 0x2122 || (u >= 0x2194 && u <= 0x21aa) || (u >= 0x231a && u <= 0x23ff) || (u >= 0x25aa && u <= 0x27bf) ||
                           (u >= 0x2934 && u <= 0x2b55) || (u >= 0x1f000 && u <= 0x1faff);
      if (!picture) out += text.substr(i, n);
    }
    i += n;
  }
  return out;
}
static std::string trimmed(const std::string& text) { return replaceAll(replaceAll(text, "\\s+", " "), "^ | $", ""); }

Parsed parse(const Mind& mind, const std::string& output) {
  Parsed out;
  std::string say = output.substr(0, output.find("</think>"));
  for (size_t at = output.find("<function="); at != std::string::npos; at = output.find("<function=", at + 1)) {
    const size_t close = output.find('>', at);
    if (close == std::string::npos) break;
    const std::string name = output.substr(at + 10, close - at - 10);
    const Tool* tool = util::find(mind.tools, [&](auto& t) { return t.name == name; });
    if (!tool) continue;
    const std::string body = output.substr(close + 1, std::min(output.find("</function>", close), output.size()) - close - 1);
    Call call{name, {}};
    for (auto& g : every(body, "<parameter=([a-z_]+)>\\s*([^<]*?)\\s*</parameter>")) {
      const auto* rule = util::find(tool->params, [&](auto& p) { return p.name == g[1]; });
      if (!rule) continue;
      if (rule->kind == Tool::choice) {
        for (auto& o : rule->options)
          if (util::lower(o) == util::lower(g[2])) call.args[g[1]] = o;
      } else if (rule->kind == Tool::text)
        call.args[g[1]] = g[2].substr(0, 60);
      else if (const auto n = match(g[2], "^\\s*([+-]?\\d+)"))
        call.args[g[1]] = (*n)[1];
    }
    if (call.args.size() == tool->params.size()) out.calls.push_back(call);
  }
  for (size_t at; (at = say.find("<tool_call>")) != std::string::npos;) {
    const size_t end = say.find("</tool_call>", at);
    say = say.substr(0, at) + " " + (end == std::string::npos ? "" : say.substr(end + 12));
  }
  out.say = trimmed(plain(say));
  return out;
}
static const char* const SENTENCE = ".*?(?:[.!?]|…)+(?=\\s|$)";
int sentencesIn(const std::string& text) { return int(every(text, SENTENCE).size()); }
std::string spoken(const std::string& raw, bool done) {
  std::string text = replaceAll(raw.substr(0, raw.find('<')), "\\s*(?:—|–|\xef\xbf\xbd)+\\s*", ", ");
  text = replace(replaceAll(plain(text), "\\s+", " "), "^ ", "");
  if (!done) text = text.substr(0, text.rfind(' ') + 1);
  const auto sentences = every(text, SENTENCE);
  if (done || sentences.size() >= 3) {
    text.clear();
    for (size_t i = 0; i < std::min<size_t>(3, sentences.size()); i++) text += sentences[i][0];
  }
  return trimmed(text);
}
static std::vector<std::string> numbers(const std::string& text) {
  std::vector<std::string> out;
  for (auto& g : every(text, "\\d[\\d,.:]*")) out.push_back(replaceAll(replace(g[0], "[,.:]+$", ""), ",", ""));
  return out;
}
bool grounded(const std::string& say, const std::string& source) {
  const auto known = numbers(source);
  return util::every(numbers(say), [&](auto& n) { return util::has(known, n); }) &&
         util::every(spots, [&](auto& s) { return s == "Home" || say.find(s) == std::string::npos || source.find(s) != std::string::npos; });
}
std::string question(const std::string& fact) { return fact.starts_with("Ask: ") ? fact.substr(5, fact.find('\n') - 5) : ""; }
bool answers(const std::string& say, const std::string& fact, bool tell) {
  if (const std::string wanted = question(fact); !wanted.empty()) {
    const auto last = match(util::lower(say), "[^.!?]*\\?$");
    const auto words = every(util::lower(wanted), "[a-z]{4,}");
    double kept = 0;
    for (auto& w : words) kept += last && (*last)[0].find(w[0]) != std::string::npos;
    if (kept < double(words.size()) * 0.6) return false;
  }
  const auto needed = numbers(fact);
  if (!tell && !needed.empty() && !util::some(numbers(say), [&](auto& n) { return util::has(needed, n); })) return false;
  const auto role = match(fact, "looking for a ([^.]+)");
  return !role || util::lower(say).find(util::lower((*role)[1])) != std::string::npos;
}
std::string spotIn(const std::string& text) {
  for (auto& s : spots)
    if (text.find(s) != std::string::npos) return s;
  return "";
}
