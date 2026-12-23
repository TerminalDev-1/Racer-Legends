// Port of interceptor.js.
#include "interceptor.hpp"
#include "models.hpp"
#include "world.hpp"

const CarSpec& interceptor = patrolModel.spec;
// Projects one picture in local coordinates, so the paint follows the wheel
// openings, creases, bonnet and tailgate.
T::Mat policePaint(const T::Mat& paint) {
  Canvas ctx(1024, 1024);
  const std::string blue = region == Region::pk ? "#13523e" : "#103c9d", hi = region == Region::in ? "#ffac27" : region == Region::pk ? "#f6f6ee" : "#dcff24", white = "#f4f7ff", dark = "#101722";
  const bool us = region == Region::us;
  auto rect = [&](const std::string& color, double x, double y, double w, double h) {
    ctx.fillStyle = color;
    ctx.fillRect(x, y, w, h);
  };
  auto label = [&](const std::string& text, const std::string& ink, double x, double y, int size, double width) {
    ctx.fillStyle = ink;
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.font = "900 " + std::to_string(size) + "px Arial";
    ctx.fillText(text, x, y, width);
  };
  rect(white, 0, 0, 1024, 1024);
  // Side strip, from belt line to sill.
  if (us) {
    rect(dark, 0, 0, 315, 256);
    rect(dark, 709, 0, 315, 256);
    rect(blue, 315, 159, 394, 13);
    label("POLICE", dark, 512, 106, 88, 360);
  } else {
    for (int i = 0; i < 10; i++)
      for (int j = 0; j < 2; j++) rect((i + j) % 2 ? blue : hi, i * 103, 58 + j * 72, 103, 72);
    rect(blue, 0, 43, 1024, 7);
    rect(hi, 0, 207, 1024, 8);
    rect(white, 409, 61, 206, 66);
    label("POLICE", blue, 512, 96, 51, 193);
    label(region == Region::in ? "112" : region == Region::pk ? "15" : "999", white, 878, 97, 37, 77);
  }
  for (double x : Each{313, 512, 711}) rect("#465460", x, 30, 2, 194);
  // Chevron tailgate with number plate and blue header.
  rect(us ? dark : hi, 0, 256, 512, 256);
  if (!us)
    for (int k = -6; k <= 7; k++) {
      ctx.lineWidth = 28;
      ctx.strokeStyle = "#ff3421";
      ctx.save();
      ctx.beginPath();
      ctx.rect(0, 256, 512, 256);
      ctx.clip();
      ctx.beginPath();
      ctx.moveTo(0, 320 + 61 * k);
      ctx.lineTo(256, 198 + 61 * k);
      ctx.lineTo(512, 320 + 61 * k);
      ctx.stroke();
      ctx.restore();
    }
  rect(blue, 142, 270, 228, 64);
  label("POLICE", white, 256, 304, 50, 208);
  rect(dark, 172, 366, 168, 44);
  rect("#ffdd45", 177, 370, 158, 36);
  label("RL  2217", dark, 256, 390, 31, 138);
  rect(us ? dark : white, 512, 256, 512, 256);
  label("POLICE", us ? white : blue, 768, 383, 102, 438);
  if (!us)
    for (double y : Each{274, 477}) rect(hi, 532, y, 472, 14);
  label("R 21", dark, 256, 724, 154, 402);
  label("\u2736", blue, 256, 880, 119, 146);
  // The picture is kept bottom row first; the shader below counts from the top.
  auto map = T::CanvasTexture(ctx, true, 8);
  auto mat = std::make_shared<T::Material>(*paint);
  mat->roughness = 0.26;
  mat->onBeforeCompile = [map](T::Shader& shader) {
    shader.uniforms["fleetAtlas"] = T::ref(map);
    shader.vertexShader = "varying vec3 panelPos;\n" + T::replaced(shader.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\npanelPos=position;");
    shader.fragmentShader = "varying vec3 panelPos; uniform sampler2D fleetAtlas;\n" + T::replaced(shader.fragmentShader, "#include <color_fragment>", R"~(
      #include <color_fragment>
      vec3 p=panelPos;
      vec2 panel=vec2(.78,.73);
      if(p.z>2.325 && p.y<1.0)
        panel=vec2(.25+p.x*.28,.25+.25*clamp((1.-p.y)/.82,.01,.99));
      else if(abs(p.x)>.78 && p.y<.98 && p.z>-2.23)
        panel=vec2(.5-sign(p.x)*p.z*.207,clamp((1.075-p.y)*.26,.002,.247));
      else if(p.z< -1.21 && p.z> -2.26 && p.y>.77 && abs(p.x)<.77)
        panel=vec2(.75-p.x*.318,.25+(-p.z-1.21)*.233);
      else if(p.y>1.49 && p.z>.49 && p.z<1.7 && abs(p.x)<.63)
        panel=vec2(.25+p.x*.39,.5+(1.7-p.z)*.4);
      diffuseColor.rgb*=texture2D(fleetAtlas,vec2(panel.x,1.-panel.y)).rgb;
    )~");
  };
  return mat;
}
Fittings fittings() {
  std::vector<T::Geometry> dark{
      boxAt(1.34, 0.044, 0.327, 0, 1.683, 0.135), boxAt(1.32, 0.022, 0.31, 0, 1.798, 0.135),  boxAt(1.41, 0.047, 0.23, 0, 1.582, 1.755), boxAt(0.024, 0.26, 0.024, 0, 1.697, 1.36, -0.35),
      boxAt(0.87, 0.208, 0.062, 0, 0.568, -2.365), boxAt(1.65, 0.09, 0.11, 0, 0.207, -2.33), boxAt(1.61, 0.103, 0.095, 0, 0.235, 2.32), boxAt(0.91, 0.05, 0.024, 0, 1.117, 2.136, 0.07, -0.065),
  };
  std::vector<T::Geometry> bright{boxAt(0.53, 0.125, 0.025, 0, 0.378, -2.394), boxAt(0.842, 0.018, 0.022, 0, 0.671, -2.4), tube(0.063, 0.025, 0, 0.579, -2.407, 24, 'z')};
  for (int i = -2; i <= 2; i++) bright.push_back(boxAt(0.79, 0.008, 0.016, 0, 0.567 + i * 0.033, -2.396));
  for (double s : Each{-1, 1}) {
    util::append(dark, std::vector{boxAt(0.094, 0.089, 0.2, s * 0.432, 1.637, 0.135), boxAt(0.042, 0.044, 1.68, s * 0.565, 1.566, 0.64), boxAt(0.4, 0.145, 0.102, s * 0.6, 0.665, -2.336),
                                 boxAt(0.44, 0.164, 0.071, s * 0.619, 0.87, 2.33), boxAt(0.264, 0.132, 0.069, s * 0.655, 0.363, -2.352), boxAt(0.045, 0.074, 2, s * 0.911, 0.225, 0),
                                 boxAt(0.038, 0.052, 0.26, s * 0.942, 1.035, -0.61)});
    for (double z : Each{-0.03, 0.846}) dark.push_back(boxAt(0.025, 0.038, 0.169, s * 0.94, 0.818, z));
    for (double z : interceptor.arches) dark.push_back(T::TorusGeometry(0.383, 0.025, 7, 30, PI).rotateY(PI / 2).translate(s * 0.922, 0.33, z));
    util::append(bright, std::vector{tube(0.05, 0.028, s * 0.614, 0.667, -2.399, 18, 'z'), tube(0.051, 0.11, s * 0.637, 0.219, 2.356, 16, 'z'), boxAt(0.155, 0.019, 0.028, s * 0.94, 0.827, -0.032)});
  }
  return {dark, merge(bright), wheel(0.33, 0.233, 12).rim};
}
T::Geometry cutDoor(const T::Geometry& geometry, double side, double low, double from, double to) {
  using V = std::array<double, 6>;
  const T::Geometry g = geometry->index.size() ? geometry.toNonIndexed() : geometry;
  std::vector<double> pts, nor;
  const std::function<double(const V&)> planes[] = {[=](const V& v) { return v[2] - from; }, [=](const V& v) { return to - v[2]; }, [=](const V& v) { return v[1] - low; }, [=](const V& v) { return v[0] * side - 0.5; }};
  for (int i = 0; i < g.count(); i += 3) {
    std::vector<V> shape;
    for (size_t k = size_t(i) * 3; k < size_t(i) * 3 + 9; k += 3) shape.push_back({g->position[k], g->position[k + 1], g->position[k + 2], g->normal[k], g->normal[k + 1], g->normal[k + 2]});
    for (auto& inside : planes) {
      std::vector<V> kept;
      for (size_t k = 0; k < shape.size(); k++) {
        const V &v = shape[k], &next = shape[(k + 1) % shape.size()];
        const double d = inside(v), e = inside(next);
        if (d >= 0) kept.push_back(v);
        if (d * e < 0) {
          V cut;
          for (size_t j = 0; j < 6; j++) cut[j] = v[j] + (next[j] - v[j]) * d / (d - e);
          kept.push_back(cut);
        }
      }
      shape = kept;
    }
    for (size_t k = 2; k < shape.size(); k++)
      for (const V* v : {&shape[0], &shape[k - 1], &shape[k]}) pts.insert(pts.end(), v->begin(), v->begin() + 3), nor.insert(nor.end(), v->begin() + 3, v->end());
  }
  return T::BufferGeometry(pts, {}, {}, nor);
}
