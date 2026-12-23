#include "cabin.hpp"
#include "../engine/util.hpp"
#include "world.hpp"

Cabin::Cabin(const T::Object3D& scene) : root(T::Group()) {
  scene->add(root);
  root->scale.x = laneSign;
  // A fine pebbled hide, shared by the dashboard and steering wheel.
  auto leather = T::MeshStandardMaterial({.color = 0x222630, .roughness = 0.62});
  leather->onBeforeCompile = [](T::Shader& s) {
    s.vertexShader = "varying vec3 hide;\n" + s.vertexShader;
    T::patch(s.vertexShader, "#include <begin_vertex>", "hide=position;");
    s.fragmentShader = R"(varying vec3 hide;
float pebble(vec3 p){vec3 i=floor(p),f=fract(p);float near=1.;
 for(int x=-1;x<2;x++)for(int y=-1;y<2;y++)for(int z=-1;z<2;z++){vec3 c=vec3(x,y,z),q=i+c;
  vec3 r=fract(sin(vec3(dot(q,vec3(127.1,311.7,74.7)),dot(q,vec3(269.5,183.3,246.1)),dot(q,vec3(113.5,271.9,124.6))))*43758.5453);
  near=min(near,length(c+r*.8-f));}
 return near;}
)" + s.fragmentShader;
    T::patch(s.fragmentShader, "#include <normal_fragment_maps>",
             R"({float fine=1.-smoothstep(.15,.5,fwidth(hide.x*420.)+fwidth(hide.y*420.)+fwidth(hide.z*420.));
 if(fine>0.){float h=pebble(hide*420.)*.0004*fine;vec3 a=dFdx(-vViewPosition),b=dFdy(-vViewPosition),c=cross(b,normal),d=cross(normal,a);float t=dot(a,c);
 normal=normalize(abs(t)*normal-sign(t)*(dFdx(h)*c+dFdy(h)*d));}})");
  };
  const auto trim = T::MeshStandardMaterial({.color = 0x666b78, .metalness = 0.85, .roughness = 0.23}),
             gold = T::MeshStandardMaterial({.color = 0xffae19, .metalness = 0.52, .roughness = 0.22}), inset = T::MeshStandardMaterial({.color = 0x06080b, .roughness = 0.83}),
             glow = T::MeshBasicMaterial({.color = 0xff9b39}), thread = T::MeshStandardMaterial({.color = 0xbb7639, .roughness = 0.8});
  auto part = [](const T::Object3D& parent, const T::Geometry& g, const T::Mat& m, double x = 0, double y = 0, double z = 0) {
    auto o = T::Mesh(g, m);
    o->position.set(x, y, z);
    parent->add(o);
    return o;
  };
  auto box = [&](const T::Object3D& parent, const T::Mat& m, double x, double y, double z, double w, double h, double d) {
    return part(parent, T::BoxGeometry(w, h, d), m, x, y, z);
  };
  auto soft = [&](const T::Object3D& parent, const T::Mat& m, double x, double y, double z, double w, double h, double d, int n, double r) {
    return part(parent, T::RoundedBoxGeometry(w, h, d, n, r), m, x, y, z);
  };
  soft(root, leather, 0.28, -0.455, -0.78, 2.22, 0.34, 0.61, 4, 0.075);
  box(root, glow, 0.28, -0.369, -0.455, 2.2, 0.002, 0.008);
  // Recessed instrument binnacle with an aluminum edge.
  soft(root, leather, 0, -0.22, -0.625, 0.388, 0.143, 0.144, 4, 0.032);
  soft(root, trim, 0, -0.214, -0.563, 0.344, 0.12, 0.024, 3, 0.01);
  soft(root, leather, 0, -0.214, -0.562, 0.337, 0.116, 0.027, 3, 0.009);
  for (const double s : {-1., 1.}) {
    soft(root, trim, s * 0.345, -0.312, -0.48, 0.129, 0.065, 0.028, 3, 0.012);
    soft(root, inset, s * 0.345, -0.312, -0.479, 0.122, 0.06, 0.031, 3, 0.011);
    box(root, trim, s * 0.345, -0.31, -0.45, 0.016, 0.02, 0.01);
  }
  box(root, trim, 0.28, -0.35, -0.466, 2.22, 0.012, 0.01);
  box(root, gold, 0.28, -0.368, -0.462, 2.22, 0.004, 0.01);
  for (const double s : {-1., 1.}) {
    const double x = 0.3 + s * 0.98;
    auto pillar = box(root, leather, x, 0.09, -0.69, 0.071, 1.14, 0.092);
    pillar->rotation.x = 0.68;
    pillar->rotation.z = s * 0.19;
    box(root, leather, x, -0.44, 0, 0.09, 0.55, 1.9);
    box(root, trim, x, -0.17, 0, 0.095, 0.01, 1.9);
    for (int i = 0; i < 6; i++) box(root, trim, s * 0.345, -0.325 + i * 0.006, -0.464, 0.09, 0.002, 0.01);
  }
  box(root, leather, 0.3, 0.52, 0, 2.1, 0.07, 1.12);
  wheel = T::Group();
  root->add(wheel);
  wheel->position.set(0, -0.274, -0.441);
  wheel->rotation.x = -0.22;
  part(wheel, T::TorusGeometry(0.166, 0.017, 16, 72), leather);
  part(wheel, T::TorusGeometry(0.146, 0.0025, 8, 72), trim);
  part(wheel, T::TorusGeometry(0.166, 0.0177, 12, 8, 0.083), gold)->rotation.z = PI / 2 - 0.0415;
  // Stitches all the way round the rim.
  constexpr int STITCHES = 139;
  auto seam = T::InstancedMesh(T::BoxGeometry(0.0008, 0.004, 0.0008), thread, STITCHES);
  for (int i = 0; i < STITCHES; i++) {
    const double a = i * 2 * PI / STITCHES;
    seam->setMatrixAt(i, T::Matrix4().compose({0.155 * std::cos(a), 0.155 * std::sin(a), 0.0135}, T::Quaternion().setFromEuler({0, 0, a}), {1, 1, 1}));
  }
  wheel->add(seam);
  for (const double s : {-1., 1.}) {
    soft(root, trim, s * 0.116, -0.23, -0.478, 0.029, 0.092, 0.009, 3, 0.004);
    soft(wheel, inset, s * 0.093, -0.02, 0.015, 0.049, 0.032, 0.016, 3, 0.005);
    for (int j = -1; j <= 1; j++) box(wheel, trim, s * 0.093 + j * 0.012, -0.02, 0.024, 0.007, 0.012, 0.003);
  }
  box(wheel, trim, 0, -0.02, 0, 0.314, 0.039, 0.014);
  box(wheel, leather, 0, -0.02, 0.009, 0.31, 0.032, 0.012);
  box(wheel, trim, 0, -0.098, 0, 0.036, 0.12, 0.014);
  part(wheel, T::CylinderGeometry(0.062, 0.067, 0.043, 8), leather, 0, -0.013, 0.014)->rotation.x = PI / 2;
  part(wheel, T::CylinderGeometry(0.018, 0.018, 0.006, 6), gold, 0, -0.013, 0.039)->rotation.x = PI / 2;
  update(0, 0);
  part(root, T::PlaneGeometry(0.32, 0.107), T::MeshBasicMaterial({.map = dial}), 0, -0.212, -0.547)->scale.x = laneSign;
}
void Cabin::fit(const T::Object3D& hood, double eye) {
  if (bonnet) root->remove(bonnet);
  bonnet = hood;
  if (!bonnet) return;
  bonnet->position.set(0.31, -eye, 0);
  bonnet->scale.x = laneSign;
  root->add(bonnet);
}
void Cabin::update(int speed, double bend) {
  wheel->rotation.z = laneSign * bend;
  if (last == speed) return;
  last = speed;
  Canvas& c = panel;
  Paint back = Canvas::createLinearGradient(0, 0, 0, 256);
  back.addColorStop(0, "#182330");
  back.addColorStop(0.7, "#030609");
  back.addColorStop(1, "#10151b");
  c.fillStyle = back;
  c.fillRect(0, 0, 768, 256);
  c.textAlign = "center";
  c.font = "bold 112px Arial";
  c.fillStyle = "#ffffff";
  c.fillText(std::to_string(speed), 384, 144);
  c.fillStyle = "#caff73";
  c.font = "bold 25px Arial";
  c.fillText("M P H", 384, 185);
  for (int i = 0; i < 40; i++) {
    c.fillStyle = i < speed / 3. ? "#caff73" : "#3b4653";
    c.fillRect(64 + 16 * i, 211, 11, 13);
  }
  for (const double x : {123., 645.}) {
    for (int i = 0; i <= 32; i++) {
      const double a = 2.36 + 4.69 * i / 32, inner = i % 4 ? 77 : 71;
      c.lineWidth = i % 4 ? 2 : 4;
      c.strokeStyle = i > 27 ? "#ff5147" : "#c2d2e2";
      c.beginPath();
      c.moveTo(x + inner * std::cos(a), 106 + inner * std::sin(a));
      c.lineTo(x + 83 * std::cos(a), 106 + 83 * std::sin(a));
      c.stroke();
    }
    c.lineWidth = 6;
    c.strokeStyle = "#ffae35";
    c.beginPath();
    c.arc(x, 106, 66, 2.36, 7.05);
    c.stroke();
    c.fillStyle = "#ffffff";
    c.fillText(x < 200 ? (speed ? "D" : "P") : "HD", x, 115);
  }
  const auto fresh = T::CanvasTexture(c, true, 1);
  if (!dial)
    dial = fresh;
  else
    dial->pixels = fresh->pixels, dial->dirty = true;
}
