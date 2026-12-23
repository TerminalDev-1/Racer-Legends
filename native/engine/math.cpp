#include "math.hpp"

namespace T {
Color& Color::setHSL(double h, double s, double l) {
  h = h - std::floor(h);
  if (s == 0) return setRGB(toLinear(l), toLinear(l), toLinear(l));
  const double p = l <= 0.5 ? l * (1 + s) : l + s - l * s, q = 2 * l - p;
  auto part = [&](double t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    return toLinear(t < 1.0 / 6 ? q + (p - q) * 6 * t : t < 0.5 ? p : t < 2.0 / 3 ? q + (p - q) * 6 * (2.0 / 3 - t) : q);
  };
  return setRGB(part(h + 1.0 / 3), part(h), part(h - 1.0 / 3));
}
Vector3& Vector3::applyQuaternion(const Quaternion& q) {
  const Vector3 u{q.x, q.y, q.z}, t = u.cross(*this) * 2, c = u.cross(t);
  return set(x + q.w * t.x + c.x, y + q.w * t.y + c.y, z + q.w * t.z + c.z);
}
Vector3& Vector3::applyMatrix4(const Matrix4& m) {
  const double* e = m.e;
  const double w = 1 / (e[3] * x + e[7] * y + e[11] * z + e[15]);
  return set((e[0] * x + e[4] * y + e[8] * z + e[12]) * w, (e[1] * x + e[5] * y + e[9] * z + e[13]) * w, (e[2] * x + e[6] * y + e[10] * z + e[14]) * w);
}
Quaternion& Quaternion::slerp(Quaternion b, double t) {
  double c = x * b.x + y * b.y + z * b.z + w * b.w;
  if (c < 0) b = {-b.x, -b.y, -b.z, -b.w}, c = -c;
  double p = 1 - t, q = t;
  if (c < 0.9995) {
    const double a = std::acos(c), s = std::sin(a);
    p = std::sin(p * a) / s;
    q = std::sin(q * a) / s;
  }
  set(x * p + b.x * q, y * p + b.y * q, z * p + b.z * q, w * p + b.w * q);
  return normalize();
}
Matrix4& Matrix4::compose(const Vector3& p, const Quaternion& q, const Vector3& s) {
  const double x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z, xx = q.x * x2, xy = q.x * y2, xz = q.x * z2, yy = q.y * y2, yz = q.y * z2, zz = q.z * z2, wx = q.w * x2, wy = q.w * y2, wz = q.w * z2;
  const double m[16] = {(1 - yy - zz) * s.x, (xy + wz) * s.x, (xz - wy) * s.x, 0, (xy - wz) * s.y, (1 - xx - zz) * s.y, (yz + wx) * s.y, 0, (xz + wy) * s.z, (yz - wx) * s.z, (1 - xx - yy) * s.z, 0, p.x, p.y, p.z, 1};
  std::copy(m, m + 16, e);
  return *this;
}
Matrix4 Matrix4::operator*(const Matrix4& b) const {
  Matrix4 r;
  for (int c = 0; c < 4; c++)
    for (int i = 0; i < 4; i++) r.e[c * 4 + i] = e[i] * b.e[c * 4] + e[4 + i] * b.e[c * 4 + 1] + e[8 + i] * b.e[c * 4 + 2] + e[12 + i] * b.e[c * 4 + 3];
  return r;
}
Matrix4& Matrix4::invert() {
  double a[4][8];
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) a[i][j] = e[j * 4 + i], a[i][j + 4] = i == j;
  for (int c = 0; c < 4; c++) {
    int best = c;
    for (int i = c + 1; i < 4; i++)
      if (std::abs(a[i][c]) > std::abs(a[best][c])) best = i;
    if (a[best][c] == 0) return *this = Matrix4();
    for (int j = 0; j < 8; j++) std::swap(a[c][j], a[best][j]);
    const double d = 1 / a[c][c];
    for (int j = 0; j < 8; j++) a[c][j] *= d;
    for (int i = 0; i < 4; i++)
      if (i != c) {
        const double f = a[i][c];
        for (int j = 0; j < 8; j++) a[i][j] -= f * a[c][j];
      }
  }
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) e[j * 4 + i] = a[i][j + 4];
  return *this;
}
Matrix4& Matrix4::lookAt(const Vector3& eye, const Vector3& target, const Vector3& up) {
  Vector3 z = eye - target;
  if (z.length() == 0) z.z = 1;
  z.normalize();
  Vector3 x = up.cross(z);
  if (x.length() == 0) {
    if (std::abs(up.z) == 1) z.x += 0.0001;
    else z.z += 0.0001;
    z.normalize();
    x = up.cross(z);
  }
  x.normalize();
  const Vector3 y = z.cross(x);
  const double m[16] = {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, 0, 0, 0, 1};
  std::copy(m, m + 16, e);
  return *this;
}
Matrix4& Matrix4::makePerspective(double fov, double aspect, double near, double far) {
  const double f = 1 / std::tan(fov * PI / 360), m[16] = {f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (far + near) / (near - far), -1, 0, 0, 2 * far * near / (near - far), 0};
  std::copy(m, m + 16, e);
  return *this;
}
Matrix4& Matrix4::makeOrthographic(double l, double r, double t, double b, double n, double f) {
  const double m[16] = {2 / (r - l), 0, 0, 0, 0, 2 / (t - b), 0, 0, 0, 0, -2 / (f - n), 0, -(r + l) / (r - l), -(t + b) / (t - b), -(f + n) / (f - n), 1};
  std::copy(m, m + 16, e);
  return *this;
}
double Matrix4::maxScale() const {
  double s = 0;
  for (int i = 0; i < 12; i += 4) s = std::max(s, e[i] * e[i] + e[i + 1] * e[i + 1] + e[i + 2] * e[i + 2]);
  return std::sqrt(s);
}
Quaternion Matrix4::turn() const {
  const double a = e[0], b = e[4], c = e[8], d = e[1], f = e[5], g = e[9], h = e[2], i = e[6], j = e[10], t = a + f + j;
  Quaternion q;
  if (t > 0) {
    const double s = 0.5 / std::sqrt(t + 1);
    return q.set((i - g) * s, (c - h) * s, (d - b) * s, 0.25 / s);
  }
  if (a > f && a > j) {
    const double s = 2 * std::sqrt(1 + a - f - j);
    return q.set(0.25 * s, (b + d) / s, (c + h) / s, (i - g) / s);
  }
  if (f > j) {
    const double s = 2 * std::sqrt(1 + f - a - j);
    return q.set((b + d) / s, 0.25 * s, (g + i) / s, (c - h) / s);
  }
  const double s = 2 * std::sqrt(1 + j - a - f);
  return q.set((c + h) / s, (g + i) / s, 0.25 * s, (d - b) / s);
}
void Frustum::from(const Matrix4& m) {
  for (int k = 0; k < 6; k++) {
    const int axis = k / 2;
    const double sign = k % 2 ? -1 : 1;
    for (int j = 0; j < 4; j++) plane[k][j] = m.e[j * 4 + 3] + sign * m.e[j * 4 + axis];
    const double l = std::sqrt(plane[k][0] * plane[k][0] + plane[k][1] * plane[k][1] + plane[k][2] * plane[k][2]);
    for (double& v : plane[k]) v /= l;
  }
}
}
