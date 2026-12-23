#include "neural.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string_view>

// ONNX Runtime hands out one long table of functions, always in this order.
enum { MESSAGE = 2, WORLD = 3, SESSION = 8, RUN = 9, SETTINGS = 10, EFFORT = 23, THREADS = 24, WRAP = 49, CONTENT = 51, COUNT = 64, SHAPE = 65, MEMORY = 69 };
enum { FREE_WORLD = 92, FREE_STATUS, FREE_MEMORY, FREE_SESSION, FREE_VALUE, FREE_SHAPE = 99, FREE_SETTINGS };
constexpr uint32_t VERSION = 21; // of that table

static void drop(const void* const* api, int index, void* what) {
  if (what) ((void (*)(void*))api[index])(what);
}
template <int INDEX, class... Values>
void Neural::call(Values... values) const {
  check(((void* (*)(Values...))api[INDEX])(values...));
}
void Neural::check(void* status) const {
  if (!status) return;
  const std::string text = ((const char* (*)(const void*))api[MESSAGE])(status);
  drop(api, FREE_STATUS, status);
  throw std::runtime_error(text);
}

// A model file is a tree of numbered fields, each with its size in front.
namespace {
struct Field {
  int number = 0;
  size_t from = 0, to = 0; // of what is in it
};
class Fields {
public:
  Fields(std::string& file, size_t from, size_t to) : file(file), at(from), end(to) {}
  std::optional<Field> next() {
    if (at >= end) return {};
    const uint64_t key = whole();
    Field f{int(key >> 3), at, at};
    switch (key & 7) {
      case 0:
        whole();
        break;
      case 1:
        at += 8;
        break;
      case 2: {
        const uint64_t size = whole();
        f.from = at;
        if (size > end - at) throw std::runtime_error("the model file is damaged");
        at += size;
        break;
      }
      case 5:
        at += 4;
        break;
      default:
        throw std::runtime_error("the model file is damaged");
    }
    if (at > end) throw std::runtime_error("the model file is damaged");
    f.to = at;
    return f;
  }

private:
  uint64_t whole() {
    uint64_t n = 0;
    for (int shift = 0; at < end && shift < 64; shift += 7) {
      const uint8_t c = uint8_t(file[at++]);
      n |= uint64_t(c & 127) << shift;
      if (c < 128) return n;
    }
    throw std::runtime_error("the model file is damaged");
  }
  std::string& file;
  size_t at, end;
};
}
// This ONNX Runtime can only do sound filters with weights from 0 to 255, and
// some models count from -128 to 127. Adding 128 to every weight and to what
// counts as zero gives exactly the same answers.
static void unsign(std::string& file) {
  enum { GRAPH = 7, NODE = 1, TENSOR = 5, INPUT = 1, KIND = 4, TYPE = 2, SMALL = 5, NAME = 8, RAW = 9, SIGNED = 3, UNSIGNED = 2 };
  std::vector<std::string> weights, zeros;
  std::vector<Field> tensors;
  Fields all(file, 0, file.size());
  while (const auto g = all.next()) {
    if (g->number != GRAPH) continue;
    Fields graph(file, g->from, g->to);
    while (const auto f = graph.next()) {
      if (f->number == TENSOR) tensors.push_back(*f);
      if (f->number != NODE) continue;
      std::vector<std::string> in;
      std::string kind;
      Fields node(file, f->from, f->to);
      while (const auto n = node.next()) {
        if (n->number == INPUT) in.push_back(file.substr(n->from, n->to - n->from));
        if (n->number == KIND) kind = file.substr(n->from, n->to - n->from);
      }
      if (kind == "ConvInteger" && in.size() > 3) weights.push_back(in[1]), zeros.push_back(in[3]);
    }
  }
  auto listed = [](const std::vector<std::string>& list, const std::string& name) {
    for (auto& n : list)
      if (n == name) return true;
    return false;
  };
  for (const Field& t : tensors) {
    std::string name;
    Field type, small, raw;
    Fields parts(file, t.from, t.to);
    while (const auto p = parts.next()) {
      if (p->number == NAME) name = file.substr(p->from, p->to - p->from);
      if (p->number == TYPE) type = *p;
      if (p->number == SMALL) small = *p;
      if (p->number == RAW) raw = *p;
    }
    const bool zero = listed(zeros, name);
    if ((!zero && !listed(weights, name)) || !type.to || file[type.from] != SIGNED) continue;
    file[type.from] = UNSIGNED;
    for (size_t i = raw.from; i < raw.to; i++) file[i] = char(uint8_t(file[i]) ^ 128);
    // A zero can be written as a number instead, which leaves no room for 128
    // unless it becomes a raw byte.
    if (zero && small.to - small.from == 1 && file[small.from] == 0) file[small.from - 2] = char(RAW << 3 | 2), file[small.from] = char(128);
  }
}

Neural::Neural(Find find, const std::string& library, const std::string& model, int threads) {
  struct Base {
    const void* const* (*table)(uint32_t);
    const char* (*version)();
  };
  const auto open = (const Base* (*)())find(library, "OrtGetApiBase");
  if (!open) throw std::runtime_error("cannot open " + library);
  api = open()->table(VERSION);
  if (!api) throw std::runtime_error("ONNX Runtime is too old");
  std::ifstream in(std::filesystem::path((const char8_t*)model.c_str()), std::ios::binary);
  std::string file(std::istreambuf_iterator<char>(in), {});
  if (file.empty()) throw std::runtime_error("no model at " + model);
  if (file.find("ConvInteger") != std::string::npos) unsign(file);
  try {
    call<WORLD>(3 /* only errors */, "game", &world);
    call<SETTINGS>(&settings);
    call<EFFORT>(settings, 99);
    call<THREADS>(settings, threads);
    call<SESSION>((const void*)world, (const void*)file.data(), file.size(), (const void*)settings, &session);
    call<MEMORY>(1, 0, &memory);
  } catch (...) {
    drop(api, FREE_SESSION, session);
    drop(api, FREE_SETTINGS, settings);
    drop(api, FREE_WORLD, world);
    throw;
  }
}
Neural::~Neural() {
  drop(api, FREE_MEMORY, memory);
  drop(api, FREE_SESSION, session);
  drop(api, FREE_SETTINGS, settings);
  drop(api, FREE_WORLD, world);
}
Neural::Value Neural::wrap(const void* numbers, size_t bytes, Shape shape, int kind) const {
  static const char nothing[8] = {};
  void* v = nullptr;
  call<WRAP>((const void*)memory, const_cast<void*>(numbers ? numbers : nothing), bytes, shape.begin(), shape.size(), kind, &v);
  return Value(v, [api = api](void* p) { drop(api, FREE_VALUE, p); });
}
std::vector<Neural::Value> Neural::run(std::span<const char* const> names, std::span<const Value> in, std::span<const char* const> results) const {
  std::vector<void*> from(in.size()), to(results.size());
  for (size_t i = 0; i < in.size(); i++) from[i] = in[i].get();
  call<RUN>(session, (const void*)nullptr, names.data(), (void* const*)from.data(), from.size(), results.data(), results.size(), to.data());
  std::vector<Value> out;
  for (void* v : to) out.emplace_back(v, [api = api](void* p) { drop(api, FREE_VALUE, p); });
  return out;
}
std::span<const float> Neural::read(const Value& value) const {
  void* shape = nullptr;
  size_t count = 0;
  float* data = nullptr;
  call<SHAPE>((const void*)value.get(), &shape);
  const Value held(shape, [api = api](void* p) { drop(api, FREE_SHAPE, p); });
  call<COUNT>((const void*)shape, &count);
  call<CONTENT>(value.get(), (void**)&data);
  return {data, count};
}
