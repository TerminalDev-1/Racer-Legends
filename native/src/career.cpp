#include "career.hpp"
#include "navigation.hpp"
#include "world.hpp"

std::vector<Business> businesses;
std::vector<Venue> venues;
int BAR = 9;
std::string flats, homeName;
// The first nine are in every city.
static const std::vector<Business> common = {
    {"Station Coffee", "Barista", 65, 110, 0x155952, {"Latte", "Espresso", "Mocha"}, "", "", "", "", {}, "", R"()"},
    {"North Bank", "Teller", 90, 640, 0x203664, {"Deposit", "Transfer", "Withdrawal"}, "", "", "", "", {}, "", R"()"},
    {"Cedar Hotel", "Concierge", 80, 220, 0x79412c, {"Key card", "Wake-up call", "Taxi"}, "", "", "", "", {}, "", R"()"},
    {"Fresh Market", "Grocer", 55, 170, 0x9e3826, {"Apples", "Bread", "Milk"}, "", "", "", "", {}, "", R"()"},
    {"Atlas", "Stylist", 70, 190, 0x433d55, {"Jacket", "Jeans", "Scarf"}, "", "", "", "", {}, "", R"()"},
    {"Bay Pharmacy", "Cashier", 60, 180, 0x157069, {"Soap", "Toothbrush", "Sunscreen"}, "", "", "", "", {}, "", R"()"},
    {"Port Goods", "Dispatcher", 85, 260, 0x224373, {"Express", "Standard", "Overnight"}, "", "", "", "", {}, "", R"()"},
    {"Kino", "Usher", 60, 150, 0x963248, {"Screen 1", "Screen 2", "Screen 3"}, "", "", "", "", {}, "", R"()"},
    {"Crown Jewelers", "Jeweler", 100, 0, 0x1d2b4a, {"Ring", "Watch", "Necklace"}, "", "", "", "", {}, "", R"()"}};
// The British high street. Names are set in plain type and the colours are
// approximations; nothing here copies a logo. See THIRD_PARTY_NOTICES.md.
static const std::vector<Business> chains = {
    {"Woolworths", "Shop assistant", 70, 230, 0xc4161c, {"Pick 'n' mix", "School uniform", "Toy car"}, "#ffffff", "900 92px Arial", "WOOLWORTHS", "", {"sweets", "toys", "boxes", "toys"}, "sweets", R"(\bwool(?:worths|worth|ies)\b)"},
    {"Wilko", "Shelf stacker", 66, 200, 0xd5202b, {"Paint tin", "Garden seeds", "Storage box"}, "#ffffff", "900 104px Arial", "wilko", "", {"tins", "boxes", "bottles", "tins"}, "tubs", R"(\bwil[ck]o(?:'?s)?\b)"},
    {"Greggs", "Baker", 62, 160, 0x00539f, {"Sausage roll", "Steak bake", "Yum yum"}, "#ffffff", "900 98px Arial", "GREGGS", "", {"pastry", "pastry", "bottles", "boxes"}, "cafe", R"(\bgr[ei]gg'?s\b)"},
    {"Boots", "Pharmacist", 88, 260, 0x05054b, {"Prescription", "Shampoo", "Meal deal"}, "#ffffff", "italic 700 102px Georgia", "Boots", "", {"bottles", "tubes", "bottles", "boxes"}, "tubs", R"(\bboots\b)"},
    {"Tesco Express", "Checkout operator", 64, 210, 0x00539f, {"Meal deal", "Pint of milk", "Crisps"}, "#d5121e", "900 90px Arial", "TESCO  express", "#f4f6f8", {"fruit", "tins", "bottles", "boxes"}, "fruit", R"(\btesco(?:'?s)?\b)"},
    {"Primark", "Sales assistant", 68, 250, 0x0a8fc4, {"Hoodie", "Pyjamas", "Trainers"}, "#ffffff", "700 94px Arial", "PRIMARK", "", {"folded", "folded", "shoes", "folded"}, "rails", R"(\bprimark(?:'?s)?\b)"},
    {"Argos", "Collection assistant", 72, 220, 0xd42114, {"Order 214", "Order 215", "Order 216"}, "#ffffff", "900 104px Arial", "Argos", "", {"parcels"}, "catalogues", R"(\bargos\b)"},
    {"WHSmith", "Bookseller", 63, 170, 0x003b86, {"Newspaper", "Notebook", "Biro"}, "#ffffff", "700 94px Georgia", "WHSmith", "", {"books"}, "catalogues", R"(\bw ?h ?smith'?s?\b)"},
    {"HMV", "Record clerk", 67, 180, 0xd6006d, {"Vinyl", "Poster", "Headphones"}, "#ffffff", "italic 900 108px Arial", "hmv", "", {"records"}, "records", R"(\bh ?m ?v\b)"},
    {"Bentalls", "Personal shopper", 92, 420, 0x1d3b31, {"Handbag", "Perfume", "Winter coat"}, "#ecd3a0", "600 92px Georgia", "BENTALLS", "", {"bags", "tubes", "shoes", "folded"}, "rails", R"(\bbentall'?s?\b)"},
    {"Nando's", "Griller", 74, 190, 0x1a1714, {"Half chicken", "Peri chips", "Halloumi"}, "#e6402a", "900 98px Georgia", "Nando's", "", {"bottles", "bottles", "tins", "bottles"}, "cafe", R"(\bnando'?s?\b)"}};
// There is one in every city, and it goes last so nobody's job changes.
static const Business bars[] = {
    {"The Swan & Anchor", "Bartender", 75, 420, 0x16372b, {"Pint of bitter", "Gin and tonic", "Pork scratchings"}, "#e9c877", "700 92px Georgia", "The Swan & Anchor", "", {"bottles"}, "cafe", R"(\b(?:the |a )?(?:bar|pub|tavern|lounge)\b)"},
    {"Anarkali Lounge", "Bartender", 75, 420, 0x5a1f3a, {"Mint margarita", "Doodh patti", "Seekh kebab"}, "#e9c877", "700 92px Georgia", "Anarkali Lounge", "", {"bottles"}, "cafe", R"(\b(?:the |a )?(?:bar|pub|tavern|lounge)\b)"},
    {"Harbour Bar", "Bartender", 75, 420, 0x123f52, {"Rum and cola", "Lime soda", "Masala peanuts"}, "#e9c877", "700 92px Georgia", "Harbour Bar", "", {"bottles"}, "cafe", R"(\b(?:the |a )?(?:bar|pub|tavern|lounge)\b)"},
    {"McGinty's Bar", "Bartender", 75, 420, 0x1c3526, {"Draft beer", "Whiskey sour", "Hot wings"}, "#e9c877", "700 92px Georgia", "McGinty's", "", {"bottles"}, "cafe", R"(\b(?:the |a )?(?:bar|pub|tavern|lounge)\b)"}};
static const char* const blocksOfFlats[] = {"Canbury Court", "Gulberg Apartments", "Sea View Apartments", "Hudson Apartments"};
static const std::vector<Venue> buildings[] = {
  {
    {101, "Legends Motors", 180, 180, -1, R"(\b(?:car )?dealer(?:ship|s)?\b|\bcar (?:showroom|shop|lot)\b|\bshowroom\b|\blegends? motors?\b|\b(?:buy|get) (?:me )?(?:a |another )?(?:new |better |faster )*car\b)"},
    {102, "Crown Court", 300, 180, -1, R"(\b(?:(?:crown|criminal|sessions) court|court ?house|courtroom|the court)\b)"},
    {103, "RLN News", 60, 300, 1, R"(\brln\b|\bnews ?(?:station|room|studio|building|centre|center|desk)\b|\btv (?:station|studio)\b|\bbroadcasting\b)"},
    {104, "Apple Store", 780, -300, 1, R"(\bapple(?: store| shop)?\b|\b(?:buy|get) (?:me )?(?:a )?(?:mac(?:book)?|imac)\b)"},
    {105, "Microsoft Store", 900, -300, -1, R"(\bmicrosoft(?: store| shop)?\b|\b(?:buy|get) (?:me )?(?:a )?(?:surface|windows pc|gaming pc|pc)\b)"}},
  {
    {101, "Legends Motors", 180, 180, -1, R"(\b(?:car )?dealer(?:ship|s)?\b|\bcar (?:showroom|shop|lot)\b|\bshowroom\b|\blegends? motors?\b|\b(?:buy|get) (?:me )?(?:a |another )?(?:new |better |faster )*car\b)"},
    {102, "Sessions Court", 300, 180, -1, R"(\b(?:(?:crown|criminal|sessions) court|court ?house|courtroom|the court)\b)"},
    {103, "RLN News", 60, 300, 1, R"(\brln\b|\bnews ?(?:station|room|studio|building|centre|center|desk)\b|\btv (?:station|studio)\b|\bbroadcasting\b)"}},
  {
    {101, "Legends Motors", 180, 180, -1, R"(\b(?:car )?dealer(?:ship|s)?\b|\bcar (?:showroom|shop|lot)\b|\bshowroom\b|\blegends? motors?\b|\b(?:buy|get) (?:me )?(?:a |another )?(?:new |better |faster )*car\b)"},
    {102, "Sessions Court", 300, 180, -1, R"(\b(?:(?:crown|criminal|sessions) court|court ?house|courtroom|the court)\b)"},
    {103, "RLN News", 60, 300, 1, R"(\brln\b|\bnews ?(?:station|room|studio|building|centre|center|desk)\b|\btv (?:station|studio)\b|\bbroadcasting\b)"}},
  {
    {101, "Legends Motors", 180, 180, -1, R"(\b(?:car )?dealer(?:ship|s)?\b|\bcar (?:showroom|shop|lot)\b|\bshowroom\b|\blegends? motors?\b|\b(?:buy|get) (?:me )?(?:a |another )?(?:new |better |faster )*car\b)"},
    {102, "Criminal Court", 300, 180, -1, R"(\b(?:(?:crown|criminal|sessions) court|court ?house|courtroom|the court)\b)"},
    {103, "RLN News", 60, 300, 1, R"(\brln\b|\bnews ?(?:station|room|studio|building|centre|center|desk)\b|\btv (?:station|studio)\b|\bbroadcasting\b)"}}};
static std::vector<int> stalls;
void startCareer() {
  const int r = int(region);
  businesses = common;
  if (region == Region::uk) businesses.insert(businesses.end(), chains.begin(), chains.end());
  businesses.push_back(bars[r]);
  BAR = int(businesses.size()) - 1;
  flats = blocksOfFlats[r];
  homeName = region == Region::uk ? "Home" : "Bayview Apartments";
  venues = buildings[r];
  stalls.clear();
  for (int i = 0; i < int(businesses.size()); i++)
    if (i != JEWELER && i != BAR) stalls.push_back(i);
}
const Venue* venueAt(double x, double z) {
  for (auto& v : venues)
    if (v.x == x && v.z == z) return &v;
  return nullptr;
}
std::string venueName(int style) {
  if (style == HOME) return homeName;
  if (style == FLATS) return flats;
  if (style == HIDEOUT) return "Your brother’s place";
  if (style == HANGAR) return "Undisclosed location";
  if (style > HOME) {
    for (auto& v : venues)
      if (v.style == style) return v.name;
    return "";
  }
  return businesses[size_t(style)].name;
}
static int named(const std::string& name) {
  for (size_t i = 0; i < businesses.size(); i++)
    if (businesses[i].name == name) return int(i);
  return -1;
}
// The chains you pass first, up and down the avenue you start on. Side 1 is
// west of the road.
struct High {
  double z, side;
  const char* name;
};
static const High high[] = {{90, 1, "Woolworths"}, {90, -1, "Wilko"}, {-30, -1, "Greggs"}, {-60, 1, "Primark"}, {-90, 1, "Greggs"}, {-90, -1, "Boots"}, {150, 1, "Tesco Express"},
                            {180, 1, "Argos"}, {210, 1, "HMV"}, {-150, 1, "WHSmith"}, {-180, 1, "Bentalls"}, {-210, 1, "Nando's"}, {-180, -1, "Woolworths"}, {-210, -1, "Wilko"}};
static double around(double v, double n) { return std::fmod(std::fmod(v, n) + n, n); }
int shopStyle(double avenue, double z, double side) {
  if (avenue == 120 && z == 60) return side == 1 ? 0 : 2;
  // Across from each other on the first block: home and the jeweler. Kingston's
  // old Bayview Apartments are gone; people there live in houses now.
  if (avenue == 120 && z == 30) return side == 1 ? (region == Region::uk ? named("Tesco Express") : HOME) : JEWELER;
  // A bar down the avenue, and flats on the streets on both sides of it.
  if (avenue == 120 && z == -150 && side == -1) return BAR;
  if (z == 30 && ((avenue == 240 && side == 1) || (avenue == 0 && side == -1))) return FLATS;
  if (avenue == 120 && region == Region::uk)
    for (auto& h : high)
      if (h.z == z && h.side == side) return named(h.name);
  const double row = std::floor(z / 120) * 3 + util::round((around(z, 120) - 30) / 30);
  // A few more jewelers, spread over the city.
  if (around(row * 5 + avenue / 120 * 3 + (side == 1 ? 2 : 0), 19) == 4) return JEWELER;
  const double kind = around(row * 7 + avenue / 120 * 5 + (side == 1 ? 3 : 0), 17);
  if (kind == 6 || kind == 13) return FLATS;
  if (kind == 9) return BAR;
  return stalls[size_t(around(row * 3 + util::round(avenue / 120) * 5 + (side == 1 ? 4 : 0), double(stalls.size())))];
}
const Door* nearestShop(const std::vector<Door>& shops, P pos, int style) {
  const Door* best = nullptr;
  double dist = INF;
  for (auto& s : shops) {
    if (style >= 0 && s.style != style) continue;
    const double d = (s.x - pos.x) * (s.x - pos.x) + (s.z - pos.z) * (s.z - pos.z);
    if (d < dist) dist = d, best = &s;
  }
  return best;
}
