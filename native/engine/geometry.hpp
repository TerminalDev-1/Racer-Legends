#pragma once
// Shapes, vertex for vertex the ones three.js makes, so parts that are placed or
// bent by their vertices come out the same.
#include "math.hpp"
#include <memory>

namespace T {
struct GeometryData {
  std::vector<float> position, normal, uv, color;
  // Anything else a shader asks for by name.
  struct Attribute {
    std::string name;
    int size;
    std::vector<float> data;
    bool instanced = false;
    unsigned buffer = 0;
    bool dirty = false; // new numbers, while the shape stays the same
  };
  std::vector<Attribute> extra;
  std::vector<unsigned> index;
  struct Group {
    int start, count, material;
  };
  std::vector<Group> groups;
  Sphere sphere;
  bool measured = false;
  unsigned buffers[5] = {}, array = 0; // in the graphics card
  bool dirty = true;
  ~GeometryData();
};
// A handle: copies share the same vertices.
struct Geometry {
  std::shared_ptr<GeometryData> data;
  GeometryData* operator->() const { return data.get(); }
  explicit operator bool() const { return !!data; }
  int count() const { return int(data->position.size() / 3); }
  Vector3 at(int i) const { return {data->position[size_t(i) * 3], data->position[size_t(i) * 3 + 1], data->position[size_t(i) * 3 + 2]}; }
  void setAt(int i, double x, double y, double z) const;
  Geometry clone() const;
  Geometry apply(const Matrix4& m) const;
  Geometry translate(double x, double y, double z) const;
  Geometry scale(double x, double y, double z) const;
  Geometry rotateX(double a) const;
  Geometry rotateY(double a) const;
  Geometry rotateZ(double a) const;
  Geometry applyQuaternion(const Quaternion& q) const;
  Geometry computeVertexNormals() const;
  Geometry toNonIndexed() const;
  const Sphere& bounds() const;
};
Geometry BufferGeometry(std::vector<double> position, std::vector<unsigned> index = {}, std::vector<double> uv = {}, std::vector<double> normal = {});
Geometry BoxGeometry(double w = 1, double h = 1, double d = 1, int sw = 1, int sh = 1, int sd = 1);
Geometry RoundedBoxGeometry(double w, double h, double d, int segments = 2, double radius = 0.1);
Geometry PlaneGeometry(double w = 1, double h = 1, int sw = 1, int sh = 1);
Geometry CylinderGeometry(double top = 1, double bottom = 1, double height = 1, int radial = 32, int rows = 1, bool open = false, double start = 0, double sweep = 2 * PI);
Geometry ConeGeometry(double radius = 1, double height = 1, int radial = 32, int rows = 1, bool open = false);
Geometry SphereGeometry(double r = 1, int w = 32, int h = 16, double phi = 0, double phiSweep = 2 * PI, double theta = 0, double thetaSweep = PI);
Geometry OctahedronGeometry(double r = 1); // with flat faces
Geometry CapsuleGeometry(double r = 1, double height = 1, int cap = 4, int radial = 8);
Geometry TorusGeometry(double r = 1, double tube = 0.4, int radial = 12, int tubular = 48, double arc = 2 * PI);
Geometry CircleGeometry(double r = 1, int segments = 32, double start = 0, double sweep = 2 * PI);
Geometry RingGeometry(double inner = 0.5, double outer = 1, int segments = 32, int rows = 1, double start = 0, double sweep = 2 * PI);
Geometry LatheGeometry(const std::vector<Vector2>& points, int segments = 12);
// An outline of straight pieces, filled or pulled out along z.
Geometry ShapeGeometry(const std::vector<Vector2>& outline, const std::vector<std::vector<Vector2>>& holes = {});
Geometry ExtrudeGeometry(const std::vector<Vector2>& outline, double depth, const std::vector<std::vector<Vector2>>& holes = {});
// An outline drawn with a pen.
struct Shape {
  std::vector<Vector2> points;
  std::vector<Shape> holes;
  int divisions = 12;
  Shape() = default;
  Shape(std::vector<Vector2> p) : points(std::move(p)) {}
  void moveTo(double x, double y) { points = {{x, y}}; }
  void lineTo(double x, double y);
  void quadraticCurveTo(double cx, double cy, double x, double y);
  void bezierCurveTo(double ax, double ay, double bx, double by, double x, double y);
  void absarc(double x, double y, double r, double from, double to, bool clockwise = false) { absellipse(x, y, r, r, from, to, clockwise); }
  void absellipse(double x, double y, double rx, double ry, double from, double to, bool clockwise = false);
  void closePath() { lineTo(points[0].x, points[0].y); }
};
struct Extrusion {
  double depth = 1;
  bool bevelEnabled = true;
  double bevelThickness = 0.2, bevelSize = 0.1;
  int bevelSegments = 3;
  int curveSegments = 12;
};
Geometry ShapeGeometry(const Shape& shape);
Geometry ExtrudeGeometry(const Shape& shape, const Extrusion& how);
struct CatmullRomCurve3 {
  CatmullRomCurve3() = default;
  CatmullRomCurve3(std::vector<Vector3> p, bool loop = false, int fine = 200) : points(std::move(p)), closed(loop), divisions(fine) {}
  std::vector<Vector3> points;
  bool closed = false;
  int divisions = 200; // how finely its length is measured
  Vector3 getPoint(double t) const;
  // Evenly spread over the length.
  Vector3 getPointAt(double u) const;
  Vector3 getTangentAt(double u) const;
  double getLength() const { return lengths().back(); }

private:
  mutable std::vector<double> known;
  const std::vector<double>& lengths() const;
  double spread(double u) const;
};
Geometry TubeGeometry(const CatmullRomCurve3& path, int tubular = 64, double radius = 1, int radial = 8, bool closed = false);
Geometry mergeGeometries(const std::vector<Geometry>& list);
std::vector<unsigned> triangulate(const std::vector<Vector2>& points, const std::vector<int>& holes = {});
}
