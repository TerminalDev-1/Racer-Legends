#pragma once
// Port of main.js: one life in the city, from the moment it is built until
// another one is picked.
#include "computer.hpp"
#include "activities.hpp"
#include "ambulance.hpp"
#include "ara.hpp"
#include "asphalt.hpp"
#include "broadcast.hpp"
#include "cabin.hpp"
#include "car.hpp"
#include "cinema.hpp"
#include "city.hpp"
#include "citychase.hpp"
#include "clouds.hpp"
#include "commands.hpp"
#include "cops.hpp"
#include "crowd.hpp"
#include "engine.hpp"
#include "escape.hpp"
#include "duty.hpp"
#include "environment.hpp"
#include "fleet.hpp"
#include "flight.hpp"
#include "guide.hpp"
#include "gunfire.hpp"
#include "heist.hpp"
#include "hud.hpp"
#include "lobby.hpp"
#include "menu.hpp"
#include "phone.hpp"
#include "placards.hpp"
#include "room.hpp"
#include "sirens.hpp"
#include "storm.hpp"
#include "strangers.hpp"
#include "summons.hpp"
#include "terminal.hpp"
#include "world.hpp"
#include "wreck.hpp"

// What the command line can ask for, for tests and pictures.
struct Options {
  std::string shot, region, sky, time, car, life, saves;
  std::vector<double> view; // where the camera is, where it looks and the lens
  double at[3] = {UNSET, 0, 0};
  int w = 1440, h = 810, from = 0, every = 0, frames = 0, bench = 0, menu = -1, again = 0; // how often to build the city again
  std::vector<std::pair<int, Key>> presses;                                                // which key goes down in which frame
  std::vector<std::pair<int, std::string>> hears;                                          // recordings for the microphone
  std::vector<std::pair<int, std::string>> says;                                           // to Ara, and in which frame
  int enter = -1;                                                                          // walk into the nearest place of this kind
  double stand[2] = {UNSET, 0};                                                            // and go to this spot in there
  std::string page;                                                                        // of the phone, to look at
  bool talk = false;                                                                       // wake her up, even in a test
  bool forward = false, plain = false;                                                     // without the dashboard
  double turn = 0;
  std::vector<std::string> cast;                          // people to stand in a row, by name or number in the wardrobe
  int pose = 0;                                           // what they are doing
  bool testing() const { return !shot.empty() || bench; } // leaves the saves alone
};
extern Options options;

struct Game {
  Game();
  void frame(double dt);
  void still(double dt);            // paused: the same picture again
  void hall(double dt, Menu& menu); // behind the menu
  void begin();                     // once the menu is gone
  bool switching = false;           // the player wants to pick another life
  bool elsewhere = false;           // the player has left for another country
  void key(Key k);                  // for everything but driving
  void type(unsigned letter);
  void wheel(double x, double y, double by);
  void click(double x, double y);
  bool typing() const { return desktop.open || guide.open || phone->typing || cops->panel.typing || strangers->panel.typing; } // the keyboard is not for driving
  bool busy() const {
    return desktop.open || guide.open || phone->open || card || ordering || games->reading() || strangers->open() || tickets.open || reel || cab || terminal->boarded;
  } // Escape closes that first
  void browse(const std::string& page) { phone->show(page); }
  void tell(const std::string& text) { ara->submit(text); }
  void overhear(const std::string& text); // what somebody said to the microphone
  ~Game();
  void turn(double dx, double dy);    // of the camera
  std::shared_ptr<Canvas> postcard(); // of the city as it is now
  void warm();                        // has every shader built at once
  void hover(double x, double y) { desktop.hover(x, y); }
  MovementKeys keys;
  bool paused = false, away = false; // away: somebody is looking at another window
  Cinema& film() { return cinema; }

private:
  friend struct Passenger; // who tests the orders
  T::Scene scene;
  T::Camera cam;
  Atmosphere sky{scene};
  Lightning lightning;
  Bolts bolts{scene};
  Clouds clouds{sky.uniforms};
  Skylight relight{scene, sky};
  PlayerCar ride{scene};
  Pavement pavement = asphalt();
  City town = city(scene, pavement.material, sky.uniforms.phase, sky.uniforms.sunDir, sky.uniforms.time);
  Ocean water{scene};
  Cabin cabin{scene.root};
  std::shared_ptr<T::Lamp> lamp = std::make_shared<T::Lamp>();
  Cinema cinema{scene, cam, town.street, pavement, ride.car, cabin.root, sky, water};
  Lobby lobby{scene, sky, lamp, pavement.beacon};
  Ledger ledger;
  Traffic traffic{scene};
  RoadRules rules;
  std::unique_ptr<Patrol> police;
  std::unique_ptr<Cops> cops;
  std::unique_ptr<Summons> summons;
  std::unique_ptr<Rescue> rescue; // whoever is hurt in a crash
  std::unique_ptr<Paramedics> medics;
  size_t rant = 0;
  std::unique_ptr<CityChase> run; // only in City Chase
  std::unique_ptr<Duty> duty;     // only for the police
  std::unique_ptr<Activities> games;
  double nitro = 0; // seconds of race fuel left

  P vehicle{120 + laneSign * 2.2, 60, 0};
  Model model;
  Gears gears;
  double speed = 0, steer = 0, look = 0, pitch = 0, chase = 0; // km/h
  bool reverse = false, dragged = false;
  bool third = true, footThird = true; // whether the camera is behind the car, and behind somebody on foot
  std::optional<Walker> walker;        // the player, when out of the car
  Pedestrian avatar{scene.root};
  Crowd crowd{scene.root};
  Placards placards; // over their heads, in Anthropic mode
  Drive action = Drive::none;
  std::string doing = "Parked"; // what the dial says
  Damage damage;
  Aftermath scars{scene};
  Hud hud;
  Guide guide;
  EngineSound motor;
  Sirens sound;
  WeatherSound weather;
  // What the player has asked for: a trip, a speed, and whatever comes after it.
  struct Task {
    Order order;
    double elapsed = 0;
    bool reported = false;
  };
  Trip nav;
  std::optional<Task> task;
  Conversation talk;
  double held = 0, backing = 0, patience = 0; // seconds that something is in the way, to make room for it, and to look before pulling out
  double creep = 0;                           // metres to drive on before turning round, or to go back
  bool leaving = false;                       // out of the car as soon as it stands still
  std::optional<bool> beams;                  // when somebody has switched the headlights
  std::optional<P> gaze;                      // where the driver's eyes are drawn, as look and pitch
  std::unique_ptr<Ara> ara;
  std::unique_ptr<Phone> phone;
  void company(double dt); // the two of them, also while the game is paused
  int lampsLeft = 2;
  std::map<const T::Node*, T::Vector3> homes; // of the indicators
  std::optional<Motion> motion;               // sliding after a crash, out of control
  double recovery = 0, impactTimer = 0, shake = 0, slew = 0, smoking = 0, repairing = 0, seconds = 0, black = 0, helping = 16;
  std::string night, lastTrip; // lastTrip: where they were going until a moment ago
  double tripAge = 0, lastHour = 0;
  std::optional<T::Vector3> watching; // where an arrest is seen from
  bool walking = false, attending = false;
  std::vector<std::pair<std::unique_ptr<Pedestrian>, Person>> lineup; // for pictures

  double mph() const { return speed / KM; }
  Body body() const;
  // On duty with the siren on: the road belongs to the police car.
  bool pursuing() const { return duty && !walker && duty->beat.urgent(); }
  bool blaring() const { return duty && duty->beat.siren; }
  bool dashing() const { return duty && !shown() && duty->beat.onFoot(); } // after somebody who runs away
  void startDuty();
  P here() const { return shop ? outside.at() : walker && !shown() ? walker->at() : vehicle; }
  // The police, in custody.cpp.
  void startPolice();
  void startRescue();
  Room* shown() const; // the room the player is in: a shop, a cell or the court
  bool jailed() const;
  bool arrested() const; // and not free to walk
  void attend();
  void courtDates();
  void letter(const std::string& from, const std::string& text);
  std::string courtCard() const;
  void surrender();
  void bail();
  void watchArrest(double dt);
  void watchTalk();
  // On the street and in other people's tills, in crimes.cpp.
  Heist heist;
  std::unique_ptr<Strangers> strangers;
  T::Object3D beacon;
  bool fleeing = false;              // sprinting for the exit by itself
  double payoff = 0, frightened = 0; // frightened: until when people nearby keep their distance
  int plea = 0;
  double swing = 0; // seconds into a punch, or 0
  bool landed = false;
  struct Theft { // a car being broken into
    Car* car;
    double t = 0;
    bool glass = false;
  };
  std::optional<Theft> theft;
  std::map<int, int> stopped; // how often each person has been talked to
  struct Meet {
    std::optional<Crowd::Passer> person;
    Car* car = nullptr;
  };
  void startStreet();
  bool atLarge() const;
  Meet met() const;
  void talkTo(const Crowd::Passer& p);
  bool punch();
  void blow();
  void breakIn(Car& c);
  void hands(double dt);
  void robbed(Heist::News what, const Door& at);
  void bolt();
  void crime();
  void robbing(double dt);
  std::vector<Phone::Row> scores();
  // Out of the country, in getaway.cpp.
  std::unique_ptr<WayOut> escape;
  std::vector<Alley> gaps;
  std::optional<Alley> pinned; // on the map
  std::optional<P> waiting;    // the brother's taxi
  struct Pickup {
    P start, end;
  };
  std::optional<Pickup> pickup;
  struct Cab { // the player is in it
    Route plan;
    double s = 0, speed = 0;
    P at;
    bool done = false;
  };
  std::optional<Cab> cab;
  PlayerCar van{scene}, taxi{scene};
  Pedestrian cabbieLook{scene.root, "cabbie"};
  Pedestrian contactLook{scene.root, "criminal"}; // who comes along in the cab
  Person cabbie, sidekick;
  std::unique_ptr<Film> reel; // a flight
  double filmed = 0;
  bool secret = false; // the one nobody knows about
  static bool flown;   // into this city, on a ticket
  Tickets tickets;
  Ribbon ribbon;
  std::unique_ptr<Terminal> terminal;
  Gunfire guns;
  Ballistics tracers{scene};
  double health = 100, cooling = 0, aiming = 0, hurt = 0;
  void startGetaway();
  void arrive();
  bool spawnPickup();
  const Alley* closestAlley() const;
  void fled(WayOut::News what, const std::string& text);
  static P alleySpot(const Alley& a);
  void guideAlley();
  bool cabNear() const;
  bool vanNear() const;
  bool carNear() const;
  bool boardCab();
  void hail();
  void dropOff();
  void goUnder();
  void climbIn();
  void hide();
  bool conspire(const std::string& what);
  void pickCountry();
  void takeOff();
  bool flying(double dt);
  void skipFilm();
  void touchDown();
  void getaway(double dt);
  bool shoot();
  void gunfight(double dt);
  // On the water, in afloat.cpp.
  Fleet boats{scene, water};
  Voyage sea{[this](Voyage::News what, const Voyage::Event& event) { onWater(what, event); }};
  Marine marine{[this](Marine::News what, const Marine::Shove& shove) { boarded(what, shove); }};
  Patrol::Story known;   // what the police knew before the dive
  double talked = 0;     // until the radio says something about a bump again
  bool dripping = false; // came out of the river and has not reached the street yet
  double knots() const;
  void onWater(Voyage::News what, const Voyage::Event& event);
  void boating(double dt, double forward, double turn);
  void bumped(double closing, const Touch& touch, bool quiet = false);
  void boarded(Marine::News what, const Marine::Shove& shove);
  void ashore();
  void riverPolice(double dt);
  void dryDock();
  bool seaNear() const;
  void cross();
  // Behind a door, in life.cpp. While the player is in there, `walker` walks
  // about in the room and `outside` is where they came in.
  std::map<std::string, Rooms> rooms;
  std::optional<Door> shop;
  Room* room = nullptr;
  Walker outside;
  T::Mat television;
  int progress = 0, wanted = -1; // orders filled, and what the customer wants
  bool ordering = false;
  struct Shown {
    const Model* car;
    const Computer* computer;
    int tint; // a colour they are only looking at
  };
  std::optional<Shown> card;
  struct Fade { // the lift, or a night's sleep
    std::string title, detail;
    double seconds, t;
    std::function<void()> then, after;
  };
  std::optional<Fade> fade;
  std::string subtitle;
  bool within = false; // the last picture was of a room
  static std::string doorName(const Door& d);
  Room& roomFor(int style);
  void dim(const std::string& title, const std::string& detail, double seconds, std::function<void()> then, std::function<void()> after = {});
  void fading(double dt);
  void enter(const Door& target);
  void leave();
  void work();
  void serve(int item);
  void lookAt(const Chance& c);
  void closeCard();
  void choose();
  void tint(int i);
  void sleep();
  void lieDown(const Room& where, const std::string& title, std::function<void()> then);
  void interact();
  const Door* doorNear() const;
  struct Keys {
    std::string hint, offer; // for F and for X
    char key = 'F';
  };
  Keys chances() const;
  void indoors(double dt);
  void enact(const Hud::Hit& hit);
  void inside(Situation& s) const;
  // RLN News, in coverage.cpp.
  Newsroom news;
  Desktop desktop;
  void useComputer(const Computer& pc);
  void goHome(); // from wherever they are, after buying a house
  std::unique_ptr<Broadcast> tv;
  std::optional<std::pair<Report, double>> unfiled;   // a story that still needs its picture, and when to take it
  bool patrolled = false;                             // a police car is near
  bool tuned = false, onTv = false, storming = false; // somebody is watching, and the TV at home is on
  std::string hourNow() const, skyNow() const;
  void startNews();
  void report(Newsroom::Kind kind, const Newsroom::Facts& facts = {});
  void read();
  void chased();
  void film(double dt);
  // Orders, in orders.cpp.
  Ara::Hands hands();
  Phone::Hands buttons();
  void act(const Order& next);
  void execute(std::optional<Order> action, bool chain);
  void perform(Order next);
  void proceed(); // with whatever is next
  void interrupt();
  void setTrip(Route plan);
  void walkTo(const Door& door);
  void travel(int style, std::optional<P> close = {});
  void accept(int style, std::optional<P> close = {});
  bool swap(const std::string& id);
  void chauffeur(double dt);
  void obey(double dt);
  bool hunted() const;
  static bool muted();
  void mute(bool on);
  // Out of the car, or back into it.
  void seat(bool out);
  void board();
  void walk(double dt);
  void setOff(bool back);
  bool allowed(double x, double z) const; // for somebody on foot
  bool hurried() const;
  void follow(double dt); // with the camera, on foot
  void drive(const std::string& id, int color);
  void restart();
  void advance(double dt);
  void showDamage();
  void listen(double dt, bool quiet);                    // to all of it
  void streets(double dt);                               // everybody else
  void heard(const std::string& what, const News& news); // from the police
  std::optional<Unit> sighted(P me, bool foot);
  bool yieldAtJunction(P from, P to) const;
  bool impact(Car* other, const Touch& touch, Rival* rival = nullptr);
  bool rub(Rival* rival, const Touch& touch, double closing);
  std::optional<Sweep> blocked(P from, P to, bool lead = false) const; // whatever is in the way
  void startGames();
  void place(P at);
  bool nudge(Car* other, const Touch& touch, const Rebound& hit, P theirs);
  void skidding(double dt);
  void wearAndTear(double dt);
  void move(double dt);
  void aim(double dt);
  void render();
  static void screenSize();
  void dashboard(double dt);
  Situation situation();
};
