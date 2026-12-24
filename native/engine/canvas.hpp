#pragma once
// The 2D canvas of the browser, drawn by the processor: paths, strokes,
// gradients and text straight from the outlines in the system's font files.
#include "util.hpp"
#include <map>
#include <memory>

struct Paint {
  // Straight sRGB, from 0 to 1.
  struct Stop {
    double at, c[4];
  };
  double c[4] = {0, 0, 0, 1};
  enum { flat, linear, radial } kind = flat;
  double x0 = 0, y0 = 0, r0 = 0, x1 = 0, y1 = 0, r1 = 0;
  std::vector<Stop> stops;
  Paint() = default;
  Paint(const char* css);
  Paint(const std::string& css) : Paint(css.c_str()) {}
  Paint(int hex);
  void addColorStop(double at, const std::string& css);
};
// Red, green and blue from 0 to 255.
inline Paint rgba(double r, double g, double b, double a = 1) {
  Paint p;
  p.c[0] = r / 255, p.c[1] = g / 255, p.c[2] = b / 255, p.c[3] = a;
  return p;
}
struct Glyphs; // a font file

struct Canvas {
  int width, height;
  std::vector<uint8_t> pixels; // RGBA, straight alpha, top row first
  Canvas(int w, int h);

  struct State {
    double m[6] = {1, 0, 0, 1, 0, 0};
    Paint fill, stroke;
    double lineWidth = 1, alpha = 1, letterSpacing = 0;
    std::string font = "10px Arial", align = "start", baseline = "alphabetic";
    bool roundJoin = false, roundCap = false, lighter = false, erase = false;
    Paint shadow{"#0000"};
    double shadowBlur = 0, shadowX = 0, shadowY = 0;
    std::vector<double> dash;
    std::shared_ptr<std::vector<uint8_t>> clip;
  } s;
  // The names from the browser, so translated drawing code can stay as it is.
  Paint &fillStyle = s.fill, &strokeStyle = s.stroke;
  double &lineWidth = s.lineWidth, &globalAlpha = s.alpha;
  std::string &font = s.font, &textAlign = s.align, &textBaseline = s.baseline;

  void save();
  void restore();
  void translate(double x, double y);
  void rotate(double a);
  void scale(double x, double y);
  void setTransform(double a, double b, double c, double d, double e, double f);
  void beginPath();
  void moveTo(double x, double y);
  void lineTo(double x, double y);
  void quadraticCurveTo(double cx, double cy, double x, double y);
  void bezierCurveTo(double ax, double ay, double bx, double by, double x, double y);
  void arc(double x, double y, double r, double from, double to, bool back = false);
  void ellipse(double x, double y, double rx, double ry, double turn, double from, double to, bool back = false);
  void arcTo(double x1, double y1, double x2, double y2, double r);
  void rect(double x, double y, double w, double h);
  void roundRect(double x, double y, double w, double h, double r);
  void closePath();
  void fill();
  void stroke();
  void clip();
  void fillRect(double x, double y, double w, double h);
  void strokeRect(double x, double y, double w, double h);
  void clearRect(double x, double y, double w, double h);
  void fillText(const std::string& text, double x, double y, double most = 0);
  void strokeText(const std::string& text, double x, double y, double most = 0);
  double measureText(const std::string& text);
  void drawImage(const Canvas& from, double x, double y, double w, double h);
  static Paint createLinearGradient(double x0, double y0, double x1, double y1);
  static Paint createRadialGradient(double x0, double y0, double r0, double x1, double y1, double r1);
  Canvas(const Canvas&) = delete;

private:
  struct Dot {
    double x, y;
  };
  struct Line {
    std::vector<Dot> dots;
    bool closed = false;
  };
  std::vector<Line> path; // already in pixels
  std::vector<State> stack;
  Dot to(double x, double y) const { return {s.m[0] * x + s.m[2] * y + s.m[4], s.m[1] * x + s.m[3] * y + s.m[5]}; }
  std::vector<float> cover;
  int left = 0, top = 0, right = 0, bottom = 0;
  void edge(Dot a, Dot b);
  void begin(const std::vector<Line>& lines);
  void paint(const Paint& p);
  void flood(const std::vector<Line>& lines, const Paint& p);
  std::vector<Line> outline(const std::vector<Line>& lines) const;
  std::vector<Line> letters(const std::string& text, double x, double y, double most, std::vector<std::pair<Paint, std::vector<Line>>>* bright = nullptr);
};
std::string hsl(double h, double s, double l, double a = 1);
// Every character of a UTF-8 text.
std::vector<unsigned> codepoints(const std::string& text);
