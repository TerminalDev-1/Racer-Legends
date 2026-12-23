#include "fabric.hpp"
#include "glsl/fabric.hpp"

namespace {
// Light goes into skin and comes out again a little further on, mostly red.
const char* const through = R"(
 {float nl=dot(normal,way);vec3 w=vec3(.5,.2,.12),wrap=max((nl+w)/(1.+w),0.);
 wrap=wrap*wrap-vec3(max(nl,0.)*max(nl,0.));
 reflectedLight.directDiffuse+=max(wrap,0.)*light*lambert*vec3(.8,.55,.48);})";
// Two bands of shine that run across the strands.
const char* const sheen = R"(
 {vec3 h=normalize(way+toEye);float lit=smoothstep(-.1,.45,dot(normal,way));
 float a=dot(normalize(strands+normal*(jitter*.5-.12)),h),b=dot(normalize(strands+normal*(jitter*.8+.14)),h);
 reflectedLight.directSpecular+=light*lit*shine*(.03*pow(max(1.-a*a,0.),70.)+material.diffuseColor*.6*pow(max(1.-b*b,0.),18.)*(.4+.6*jitter));})";
struct Parts {
  T::Uniforms uniforms{};
  std::string head{}, colour{}, bump{}, light{};
  bool jaw = false, covered = false;
};
T::Mat dress(T::Mat m, const Parts& p) {
  m->uniforms = p.uniforms;
  m->uniforms.try_emplace("speak", T::ref(0.0));
  m->onBeforeCompile = [p](T::Shader& s) {
    T::patch(s.vertexShader, "#include <begin_vertex>", glsl::personVertex);
    s.vertexShader = std::string(p.jaw ? "#define JAW\n" : "") + (p.covered ? "#define COVERED\n" : "") + glsl::personVertexHead + s.vertexShader;
    T::patch(s.fragmentShader, "#include <color_fragment>", "float px=max(length(dFdx(vRest)),length(dFdy(vRest)));\n" + p.colour);
    T::patch(s.fragmentShader, "#include <roughnessmap_fragment>", "roughnessFactor=clamp(roughness*gloss,.04,1.);");
    T::patch(s.fragmentShader, "#include <metalnessmap_fragment>", "metalnessFactor=metal;");
    T::patch(s.fragmentShader, "#include <normal_fragment_maps>", "normal=normalize(normal-uphill(rise,normal));\n" + p.bump);
    T::patch(s.fragmentShader, "#include <lights_direct>", p.light);
    T::patch(s.fragmentShader, "#include <lights_fragment_end>",
             "float closed=clamp(vShade,0.,1.);reflectedLight.indirectDiffuse*=closed;reflectedLight.indirectSpecular*=closed*closed;"
             "reflectedLight.directDiffuse*=.45+.55*closed;reflectedLight.directSpecular*=closed;\n");
    T::patch(s.fragmentShader, "varying vec3 vNormal,vViewPosition;",
             std::string("varying vec3 vNormal,vViewPosition;varying vec3 vRest;varying vec3 vFace;varying float vShade;varying vec4 vMarks;varying float vArm;"
                         "float rise=0.,gloss=1.,metal=0.,shine=1.;\n") +
                 glsl::personTools + p.head);
  };
  return m;
}
T::Ref<double> number(double v) { return T::ref(v); }
T::Ref<T::Color> tint(int hex) { return T::ref(T::Color(hex)); }

// Words that are printed on things, one under the other.
const T::Tex& printed() {
  static const T::Tex print = [] {
    Canvas c(512, 512);
    c.fillStyle = "#fff";
    c.textAlign = "center";
    c.textBaseline = "middle";
    c.font = "900 112px Arial";
    util::each(Words{"POLICE", "PARAMEDIC", "PC 2217", "PRESS"}, [&](const char* w, double i) { c.fillText(w, 256, 66 + i * 128, 490); });
    return T::CanvasTexture(c, false, 8);
  }();
  return print;
}
// Everything that is sewn. One shader knows every garment, because a switch on a
// number costs next to nothing and another program costs a pause.
const char* const garments[] = {"slacks", "jacket", "coat", "polo", "tee", "shirt",  "suit",    "robe", "kurta", "jeans",  "cargo",  "vest",   "belt",    "radio",
                                "pack",   "apron",  "shoe", "boot", "cap", "peaked", "corners", "hood", "glove", "rubber", "hoodie", "puffer", "overcoat"};
std::vector<T::Mat>& yours() {
  static std::vector<T::Mat> list;
  return list;
}
T::Color chosen{0xca5321};
}

T::Mat skin(int colour, int hair, const Skin& how) {
  const bool speaks = !!how.speak;
  Parts p;
  p.light = through;
  p.jaw = speaks;
  p.uniforms = {{"hairColour", tint(hair)}, {"isHand", number(how.hand)}};
  if (speaks) p.uniforms["speak"] = how.speak;
  p.head = "uniform vec3 hairColour;uniform float isHand,speak;";
  p.colour = glsl::skinColor;
  // A moving lip can expose the reverse side of the crease between the lips.
  return dress(T::MeshStandardMaterial({.color = colour, .roughness = how.rough, .side = speaks ? T::DoubleSide : T::FrontSide}), p);
}
T::Mat eyeball(int iris) {
  Parts p;
  p.uniforms = {{"iris", tint(iris)}};
  p.head = "uniform vec3 iris;";
  p.colour = glsl::eyeColor;
  return dress(T::MeshStandardMaterial({.roughness = 0.09}), p);
}
T::Mat hairy(int colour, int kind, const Talk& speak) {
  Parts p;
  p.light = sheen;
  p.jaw = !!speak;
  p.uniforms = {{"kind", number(kind)}};
  if (speak) p.uniforms["speak"] = speak;
  p.head = "uniform float kind;vec3 strands=vec3(0.,1.,0.);float jitter=0.;\n";
  p.colour = glsl::hairColor;
  p.bump = glsl::hairBump;
  // The inside shows past the far edge of a hairline.
  return dress(T::MeshStandardMaterial({.color = colour, .roughness = kind == 3 || kind == 5 ? 0.95 : 0.62, .side = T::DoubleSide}), p);
}
T::Mat wearing(const std::string& part, const Cloth& o, bool woman, double cover) {
  static std::map<std::string, T::Mat> closet;
  std::string key = part;
  for (const double v : {double(o.color), double(o.second), double(o.third), double(o.pattern), double(o.word), o.rough, double(o.yours), double(woman), cover})
    key += "," + std::to_string(v);
  T::Mat& m = closet[key];
  if (m) return m;
  Parts p;
  p.uniforms = {{"partNumber", number(double(std::find(std::begin(garments), std::end(garments), part) - std::begin(garments)))},
                {"second", tint(o.second)},
                {"third", tint(o.third)},
                {"pattern", number(o.pattern)},
                {"word", number(o.word)},
                {"shoulder", number(woman ? 0.156 : 0.18)},
                {"inkMap", T::ref(printed())},
                {"cover", number(cover)}};
  p.head = T::replaced(glsl::clothHead, "uniform int part;", "uniform float partNumber;\n#define part int(partNumber+.5)\n");
  p.colour = glsl::clothColor;
  p.covered = true;
  m = dress(T::MeshStandardMaterial({.color = o.color, .roughness = o.rough}), p);
  if (o.yours) m->color = chosen, yours().push_back(m);
  return m;
}
const Jacket jackets[6] = {{"Orange", 0xca5321}, {"Black", 0x23262c}, {"Denim blue", 0x2f5f8f}, {"Forest green", 0x2f6b48}, {"Cream", 0xd9cdb4}, {"Red", 0xa32a2a}};
void changeJacket(int index) {
  chosen = T::Color(jackets[index % 6].color);
  for (auto& m : yours()) m->color = chosen;
}
