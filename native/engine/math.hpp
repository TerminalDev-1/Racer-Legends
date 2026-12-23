#pragma once
// Vectors, colours and matrices, with the names and conventions of three.js, so
// a translated file reads like the original.
#include "util.hpp"

namespace T {
struct Quaternion;
struct Matrix4;
struct Vector2 {
  double x = 0, y = 0;
  Vector2& set(double a, double b) { return x = a, y = b, *this; }
  double length() const { return std::hypot(x, y); }
  double distanceTo(const Vector2& v) const { return std::hypot(x - v.x, y - v.y); }
};
struct Vector4 {
  double x = 0, y = 0, z = 0, w = 0;
  Vector4& set(double a, double b, double c, double d) { return x = a, y = b, z = c, w = d, *this; }
};
struct Vector3 {
  double x = 0, y = 0, z = 0;
  Vector3& set(double a, double b, double c) { return x = a, y = b, z = c, *this; }
  Vector3& copy(const Vector3& v) { return *this = v; }
  Vector3 clone() const { return *this; }
  Vector3& setScalar(double s) { return set(s, s, s); }
  Vector3& crossVectors(const Vector3& a, const Vector3& b) { return *this = a.cross(b); }
  Vector3& add(const Vector3& v) { return x += v.x, y += v.y, z += v.z, *this; }
  Vector3& sub(const Vector3& v) { return x -= v.x, y -= v.y, z -= v.z, *this; }
  Vector3& multiply(const Vector3& v) { return x *= v.x, y *= v.y, z *= v.z, *this; }
  Vector3& multiplyScalar(double s) { return x *= s, y *= s, z *= s, *this; }
  Vector3& addScaledVector(const Vector3& v, double s) { return x += v.x * s, y += v.y * s, z += v.z * s, *this; }
  Vector3& lerp(const Vector3& v, double t) { return x += (v.x - x) * t, y += (v.y - y) * t, z += (v.z - z) * t, *this; }
  Vector3& subVectors(const Vector3& a, const Vector3& b) { return x = a.x - b.x, y = a.y - b.y, z = a.z - b.z, *this; }
  Vector3& negate() { return multiplyScalar(-1); }
  double dot(const Vector3& v) const { return x * v.x + y * v.y + z * v.z; }
  double length() const { return std::sqrt(dot(*this)); }
  double distanceTo(const Vector3& v) const { return std::sqrt((x - v.x) * (x - v.x) + (y - v.y) * (y - v.y) + (z - v.z) * (z - v.z)); }
  Vector3& normalize() {
    const double l = length();
    return multiplyScalar(1 / (l ? l : 1));
  }
  Vector3 cross(const Vector3& b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
  Vector3& applyQuaternion(const Quaternion& q);
  Vector3& applyMatrix4(const Matrix4& m); // as a point, divided by w
};
inline Vector3 operator+(Vector3 a, const Vector3& b) { return a.add(b); }
inline Vector3 operator-(Vector3 a, const Vector3& b) { return a.sub(b); }
inline Vector3 operator*(Vector3 a, double s) { return a.multiplyScalar(s); }

struct Euler {
  double x = 0, y = 0, z = 0;
  bool yawFirst = false; // the order YXZ instead of XYZ
  Euler& set(double a, double b, double c) { return x = a, y = b, z = c, *this; }
};
struct Quaternion {
  double x = 0, y = 0, z = 0, w = 1;
  Quaternion& set(double a, double b, double c, double d) { return x = a, y = b, z = c, w = d, *this; }
  Quaternion& setFromEuler(const Euler& e) {
    const double c1 = std::cos(e.x / 2), c2 = std::cos(e.y / 2), c3 = std::cos(e.z / 2), s1 = std::sin(e.x / 2), s2 = std::sin(e.y / 2), s3 = std::sin(e.z / 2);
    if (e.yawFirst) return set(s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 - s1 * s2 * c3, c1 * c2 * c3 + s1 * s2 * s3);
    return set(s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 + s1 * s2 * c3, c1 * c2 * c3 - s1 * s2 * s3);
  }
  Quaternion& setFromAxisAngle(const Vector3& a, double angle) {
    const double s = std::sin(angle / 2);
    return set(a.x * s, a.y * s, a.z * s, std::cos(angle / 2));
  }
  Quaternion& setFromUnitVectors(const Vector3& a, const Vector3& b) {
    const double r = a.dot(b) + 1;
    if (r < 1e-8) std::abs(a.x) > std::abs(a.z) ? set(-a.y, a.x, 0, 0) : set(0, -a.z, a.y, 0);
    else {
      const Vector3 c = a.cross(b);
      set(c.x, c.y, c.z, r);
    }
    return normalize();
  }
  Quaternion& normalize() {
    const double l = std::sqrt(x * x + y * y + z * z + w * w);
    return l ? set(x / l, y / l, z / l, w / l) : set(0, 0, 0, 1);
  }
  Quaternion operator*(const Quaternion& b) const {
    return {x * b.w + w * b.x + y * b.z - z * b.y, y * b.w + w * b.y + z * b.x - x * b.z, z * b.w + w * b.z + x * b.y - y * b.x, w * b.w - x * b.x - y * b.y - z * b.z};
  }
  Quaternion& slerp(Quaternion b, double t);
};
struct Matrix4 { // column by column
  double e[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  Matrix4& compose(const Vector3& p, const Quaternion& q, const Vector3& s);
  Matrix4 operator*(const Matrix4& b) const;
  Matrix4& invert();
  Matrix4& makeScale(double x, double y, double z) { return *this = Matrix4(), e[0] = x, e[5] = y, e[10] = z, *this; }
  Matrix4& makeTranslation(double x, double y, double z) { return *this = Matrix4(), e[12] = x, e[13] = y, e[14] = z, *this; }
  Matrix4& makeBasis(const Vector3& x, const Vector3& y, const Vector3& z) { return *this = {{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, 0, 0, 0, 1}}; }
  Matrix4& setPosition(const Vector3& p) { return e[12] = p.x, e[13] = p.y, e[14] = p.z, *this; }
  // Only the turn: z points from the target to the eye.
  Matrix4& lookAt(const Vector3& eye, const Vector3& target, const Vector3& up);
  Matrix4& makePerspective(double fovDegrees, double aspect, double near, double far);
  Matrix4& makeOrthographic(double left, double right, double top, double bottom, double near, double far);
  Vector3 position() const { return {e[12], e[13], e[14]}; }
  double maxScale() const;
  Quaternion turn() const; // of a matrix without scale
};
inline double toLinear(double c) { return c < 0.04045 ? c * 0.0773993808 : std::pow(c * 0.9478672986 + 0.0521327014, 2.4); }
inline double toSRGB(double c) { return c < 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 0.41666) - 0.055; }
// Kept in linear light. A hexadecimal colour is meant for the screen.
struct Color {
  double r = 1, g = 1, b = 1;
  Color() = default;
  Color(int hex) { setHex(hex); }
  Color(double red, double green, double blue) : r(red), g(green), b(blue) {}
  Color& setHex(int hex) { return r = toLinear((hex >> 16 & 255) / 255.0), g = toLinear((hex >> 8 & 255) / 255.0), b = toLinear((hex & 255) / 255.0), *this; }
  Color& setRGB(double x, double y, double z) { return r = x, g = y, b = z, *this; }
  Color& setHSL(double h, double s, double l);
  Color& setScalar(double s) { return setRGB(s, s, s); }
  Color& set(int hex) { return setHex(hex); }
  Color& copy(const Color& c) { return *this = c; }
  Color& add(const Color& c) { return r += c.r, g += c.g, b += c.b, *this; }
  Color& multiply(const Color& c) { return r *= c.r, g *= c.g, b *= c.b, *this; }
  Color& multiplyScalar(double s) { return r *= s, g *= s, b *= s, *this; }
  Color& lerp(const Color& c, double t) { return r += (c.r - r) * t, g += (c.g - g) * t, b += (c.b - b) * t, *this; }
};
struct Sphere {
  Vector3 center;
  double radius = 0;
};
struct Frustum {
  double plane[6][4];
  void from(const Matrix4& m);
  bool meets(const Vector3& c, double r) const {
    for (auto& p : plane)
      if (p[0] * c.x + p[1] * c.y + p[2] * c.z + p[3] < -r) return false;
    return true;
  }
};
}
