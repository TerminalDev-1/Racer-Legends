// Opens the window, shows the menu and hands the keys to whoever needs them.
#include "../engine/gl.hpp"
#include "../engine/synth.hpp"
#include "../platform/platform.hpp"
#include "../platform/web.hpp"
#include "game.hpp"
#include "microphone.hpp"
#include "navigation.hpp"
#include "thinking.hpp"
#include "updates.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <thread>

static void read(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    auto next = [&] { return ++i < argc ? argv[i] : ""; };
    if (a == "--shot")
      options.shot = next();
    else if (a == "--region")
      options.region = next();
    else if (a == "--life")
      options.life = next();
    else if (a == "--saves") // another file, so that a test leaves the real one alone
      options.saves = next();
    else if (a == "--menu")
      options.menu = std::atoi(next());
    else if (a == "--sky")
      options.sky = next();
    else if (a == "--time")
      options.time = next();
    else if (a == "--car")
      options.car = next();
    else if (a == "--size")
      options.w = std::atoi(next()), options.h = std::atoi(next());
    else if (a == "--frames")
      options.frames = std::atoi(next());
    else if (a == "--reel") // also save every so many frames, from this one on
      options.from = std::atoi(next()), options.every = std::atoi(next());
    else if (a == "--again")
      options.again = std::atoi(next());
    else if (a == "--bench")
      options.bench = std::atoi(next());
    else if (a == "--forward")
      options.forward = true;
    else if (a == "--turn")
      options.turn = std::atof(next());
    else if (a == "--cast")
      while (i + 1 < argc && std::strncmp(argv[i + 1], "--", 2)) options.cast.push_back(next());
    else if (a == "--pose")
      options.pose = std::atoi(next());
    else if (a == "--plain")
      options.plain = true;
    else if (a == "--press") { // like 30Q: that key, in that frame
      char* key = nullptr;
      const int frame = int(std::strtol(next(), &key, 10));
      if (*key >= 'A' && *key <= 'Z') options.presses.push_back({frame, Key(int(Key::A) + *key - 'A')});
      if (*key == '+') options.presses.push_back({frame, Key::Enter});
      if (*key == '_') options.presses.push_back({frame, Key::Space});
      if (*key == '#') options.presses.push_back({frame, Key(int(Key::D0) + key[1] - '0')});
    } else if (a == "--say") // something for Ara, in that frame
      options.says.push_back({std::atoi(next()), ""}), options.says.back().second = next();
    else if (a == "--hear") // a recording for the microphone, in that frame
      options.hears.push_back({std::atoi(next()), ""}), options.hears.back().second = next();
    else if (a == "--enter") // a kind of shop, from its number in career.hpp, or 99 for the pub
      options.enter = std::atoi(next());
    else if (a == "--stand") // where in there
      for (double& v : options.stand) v = std::atof(next());
    else if (a == "--feed") // where to look for updates, for a test
      updates.feed = next();
    else if (a == "--page") // of the phone, open from the start
      options.page = next();
    else if (a == "--talk") // with the real model and the real voice
      options.talk = true;
    else if (a == "--at")
      for (double& v : options.at) v = std::atof(next());
    else if (a == "--view")
      while (i + 1 < argc && std::strncmp(argv[i + 1], "--", 2)) options.view.push_back(std::atof(next()));
  }
}
static void savePicture(const std::string& file) {
  const int w = platform::width, h = platform::height;
  std::vector<uint8_t> p(size_t(w) * size_t(h) * 3);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glPixelStorei(0x0D05, 1); // GL_PACK_ALIGNMENT
  glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, p.data());
  if (FILE* f = std::fopen(file.c_str(), "wb")) {
    std::fprintf(f, "P6 %d %d 255\n", w, h);
    for (int y = h; y--;) std::fwrite(&p[size_t(y) * size_t(w) * 3], 3, size_t(w), f);
    std::fclose(f);
  }
}

static std::unique_ptr<Game> game;
static Menu menu;
static Loading loading;
static double veil = 0; // how much of the loading screen is left
static void cover() {
  screen.scale = platform::density;
  screen.w = platform::width / screen.scale;
  screen.h = platform::height / screen.scale;
  T::renderer.width = platform::width, T::renderer.height = platform::height;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, platform::width, platform::height);
  loading.draw(platform::now());
  platform::swap(true);
}
// Builds the city around whichever life the store names.
static void build() {
  if (!options.testing()) loading.remember(game ? game->postcard().get() : nullptr);
  game.reset();
  startMode();
  const std::string where = options.region.empty() ? Ledger::of(mode).region : options.region;
  Region r = Region::uk;
  for (int i = 0; i < 4; i++)
    if (where == worlds[i].key) r = Region(i);
  startWorld(r);
  useSignColors();
  if (!options.testing()) {
    loading.what = std::string("Building ") + world->city;
    cover();
  }
  startWardrobe();
  startCareer();
  startHouses();
  startModels();
  game = std::make_unique<Game>();
  game->warm();
  if (options.testing()) return;
  for (const double from = platform::now(); !T::renderer.ready() && platform::now() - from < 20;)
    if (platform::pump())
      cover();
    else
      break;
  veil = 1;
}
static void choose(Menu::Choice c) {
  if (c == Menu::Choice::none) return;
  if (c == Menu::Choice::resume) return menu.close(), game->begin();
  if (c == Menu::Choice::wipe) {
    wipe();
    build();
    return menu.show();
  }
  local.set(MODE, nameOf(Mode(menu.on)));
  menu.close();
  build();
  game->begin();
}
// The threads that think, speak and listen finish before anything they use goes.
static void close() {
  platform::events = {};
  web::stop();
  updates.finish();
  game.reset();
  microphone.close();
  voices.close();
  thinking.close();
}
// One frame of a recording, for the microphone.
static void playBack(const std::string& file, size_t frame) {
  static std::map<std::string, std::vector<float>> recordings;
  auto& s = recordings[file];
  if (s.empty()) {
    std::ifstream in(file, std::ios::binary);
    const std::string raw(std::istreambuf_iterator<char>(in), {});
    s.resize(raw.size() / 4 + 1);
    std::memcpy(s.data(), raw.data(), raw.size());
  }
  const size_t from = std::min(s.size(), frame * 16000 / 30), to = std::min(s.size(), (frame + 1) * 16000 / 30);
  microphone.pour(s.data() + from, int(to - from));
}
int main(int argc, char** argv) {
  read(argc, argv);
  const double begin = platform::now();
  auto lap = [&](const char* what) {
    if (options.testing()) std::printf("%6.2f s  %s\n", platform::now() - begin, what), std::fflush(stdout);
  };
  if (!platform::open("Racer Legends", options.w, options.h, options.shot.empty())) return 1;
  if (!loadGL(platform::gl)) {
    platform::message("Racer Legends", "This computer's graphics driver has no OpenGL 3.3.");
    return 1;
  }
  T::renderer.start();
  lap("window");
  if (!options.testing()) local.open(options.saves.empty() ? platform::saves() + "\\saves" : options.saves);
  if (!options.life.empty()) local.set(MODE, options.life);
  if (!options.testing() || options.talk) {
    // Ara wakes up in the background. Without her files the game still works,
    // and she still understands orders.
    const std::string kokoro = "data/models/kokoro/onnx-community/Kokoro-82M-v1.0-ONNX/onnx/model.onnx";
    // The installer puts these next to the game, npm in a folder of its own.
    auto either = [](const char* a, const char* b) {
      const std::string found = platform::installed(a);
      return found.empty() ? platform::installed(b) : found;
    };
    const std::string runtime = either("onnxruntime.dll", "node_modules/onnxruntime-node/bin/napi-v3/win32/x64/onnxruntime.dll");
    thinking.start(platform::installed("data/models/LFM3-1.7B-QAD-Q4_0.gguf"));
    voices.start(runtime, platform::installed(kokoro), either("voices", "node_modules/kokoro-js/voices"));
    microphone.install(runtime, platform::installed("data/models/whisper-base.en"));
    microphone.pretend = options.testing(); // nobody is listened to in a test
  }
  // New versions, when somebody asks for them.
  updates.get = [](const std::string& url, std::string& text) {
    const web::Page page = web::get(url);
    text = page.text;
    return page.status;
  };
  updates.fetch = [](const Release& r, const std::function<void(double)>& share) {
    return web::save(r.url, platform::updateFile(), r.fingerprint, [&](uint64_t n) { share(r.size > 0 ? std::min(1., double(n) / r.size) : 0); });
  };
  build();
  lap("city");
  for (int i = 0; i < options.again; i++) {
    for (int k = 0; k < 5; k++) game->frame(0.03), platform::swap(false);
    local.set(MODE, nameOf(Mode((i + 1) % 5)));
    build();
    lap("another life");
  }
  if (options.menu >= 0 || (!options.testing() && options.life.empty())) {
    menu.show();
    if (options.menu > 0) menu.mark(options.menu - 1);
  } else if (!options.testing())
    game->begin();
  auto step = [&](double dt) {
    if (std::exchange(game->switching, false)) {
      game->keys.clear();
      menu.show();
    }
    if (menu.open)
      game->hall(dt, menu);
    else if (game->paused)
      game->still(dt);
    else
      game->frame(dt);
  };
  if (!options.shot.empty()) {
    for (int i = 0; i < std::max(2, options.frames); i++) {
      for (auto& [frame, key] : options.presses)
        if (frame == i) menu.open ? choose(menu.key(key)) : game->key(key);
      if (i == 5 && !options.page.empty()) game->browse(options.page);
      for (auto& [frame, text] : options.says)
        if (frame == i) game->tell(text);
      for (auto& [frame, file] : options.hears)
        if (i >= frame) playBack(file, size_t(i - frame));
      step(1.0 / 30);
      if (options.talk) // her thoughts take real time
        while (platform::now() - begin < i / 30. + 6) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      if (options.every && i >= options.from && (i - options.from) % options.every == 0)
        savePicture(options.shot.substr(0, options.shot.rfind('.')) + "-" + std::to_string((i - options.from) / options.every) + ".ppm");
    }
    lap("frames");
    savePicture(options.shot);
    std::printf("%d draws, %lld triangles, %d programs, GL error %x\n", T::renderer.draws, T::renderer.triangles, T::renderer.programs, glGetError());
    close();
    lap("tidied up");
    platform::close();
    lap("closed");
    return 0;
  }
  // Real pages on the computer at home.
  internet.show = [](const std::string& url, double x, double y, double w, double h) {
    const double k = platform::density;
    return platform::browse(url, int(std::lround(x * k)), int(std::lround(y * k)), int(std::lround(w * k)), int(std::lround(h * k)));
  };
  internet.hide = [] { platform::stopBrowsing(); };
  internet.outside = [](const std::string& url) { platform::openOutside(url); };
  // What was picked in the menu happens between two frames.
  Menu::Choice choice = Menu::Choice::none;
  bool dragging = false;
  double mouseX = 0, mouseY = 0;
  bool opened = false; // the key that opens Ara's chat is not the first letter in it
  platform::events.key = [&](Key k, bool down, bool again) {
    const bool edits = k == Key::Backspace || k == Key::Delete || k == Key::Enter || (k >= Key::Up && k <= Key::Right);
    if (again && !(edits && !menu.open && game->typing())) return;
    if (k == Key::F11 && down) return platform::fullscreen(!platform::isFullscreen());
    if (!down) return game->keys.release(k);
    const bool typed = menu.open || game->typing();
    opened = false;
    if (menu.open)
      choice = menu.key(k);
    else if (game->typing())
      game->key(k);
    else {
      game->keys.press(k);
      game->key(k);
    }
    if (!typed && !menu.open && game->typing()) opened = true;
  };
  platform::events.character = [&](unsigned letter) {
    if (!menu.open && !opened) game->type(letter);
  };
  platform::events.wheel = [&](double by) {
    if (!menu.open) game->wheel(mouseX, mouseY, by);
  };
  platform::events.button = [&](int button, bool down, double x, double y) {
    dragging = down && !menu.open;
    if (!down || button) return;
    x /= platform::density, y /= platform::density;
    menu.open ? void(choice = menu.click(x, y)) : game->click(x, y);
  };
  platform::events.move = [&](double x, double y, double dx, double dy) {
    mouseX = x / platform::density, mouseY = y / platform::density;
    if (menu.open)
      menu.hover(x / platform::density, y / platform::density);
    else if (dragging)
      game->turn(dx, dy);
    else
      game->hover(mouseX, mouseY);
  };
  platform::events.focus = [&](bool on) {
    game->away = !on;
    if (on) return;
    game->keys.clear();
    dragging = false;
    if (!menu.open && !options.bench) game->paused = true;
  };
  if (!options.bench) platform::startAudio([](float* out, int frames) { synth::mixer.render(out, frames); });
  double last = platform::now(), first = 0;
  int count = 0;
  while (platform::pump()) {
    // The installer waits for this program to end and starts the new one.
    if (updates.state() == Updates::State::ready) {
      if (platform::startUpdate()) break;
      updates.failed();
    }
    if (choice != Menu::Choice::none) {
      choose(choice);
      choice = Menu::Choice::none;
      last = platform::now();
    }
    if (game->elsewhere) { // through the clouds and into the next country
      options.region.clear();
      build();
      last = platform::now();
    }
    const double now = platform::now(), dt = std::min(0.18, now - last);
    last = now;
    if (options.bench) { // the same things to do as for a picture
      if (count == 5 && !options.page.empty()) game->browse(options.page);
      for (auto& [frame, text] : options.says)
        if (frame == count) game->tell(text);
    }
    step(dt);
    if (veil > 0 && !options.bench) loading.draw(now, veil), veil -= dt / 0.6;
    platform::swap(!options.bench);
    if (!options.bench) continue;
    if (++count == 60) first = platform::now(), T::renderer.draws = 0, T::renderer.triangles = 0;
    if (count == 60 + options.bench) {
      std::printf("%.1f fps, %.1f ms on the graphics card, %d draws and %lld triangles per frame\n", options.bench / (platform::now() - first), game->film().cost,
                  T::renderer.draws / options.bench, T::renderer.triangles / options.bench);
      break;
    }
  }
  // A window still talks while it closes, and by then nobody is there.
  close();
  platform::close();
}
