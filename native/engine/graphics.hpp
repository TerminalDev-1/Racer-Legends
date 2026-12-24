#pragma once
// A small 3D library: the same objects under the same names, drawn
// with OpenGL 3.3. Only what the game uses.
#include "canvas.hpp"
#include "geometry.hpp"
#include <functional>
#include <map>
#include <string>
#include <variant>

namespace T {
// A number, colour or picture that shaders and game code share.
template <class X>
struct Value {
  X value;
};
template <class X>
using Ref = std::shared_ptr<Value<X>>;
template <class X>
Ref<X> ref(X v) {
  return std::make_shared<Value<X>>(Value<X>{std::move(v)});
}

struct Texture {
  enum Format { rgba, srgb, red, half, half3, floats, depth };
  int width = 0, height = 0, layers = 1;
  Format format = rgba;
  std::vector<uint8_t> pixels; // bytes, or half floats
  bool repeatX = false, repeatY = false, mipmaps = true, nearest = false, cube = false, volume = false, compare = false;
  double anisotropy = 1;
  Vector2 repeat{1, 1}, offset;
  unsigned id = 0;
  bool dirty = true, changing = false; // changing: written again and again, so the data stays
  void use(int unit);                  // uploads first, when it has to
  ~Texture();
};
using Tex = std::shared_ptr<Texture>;
Tex CanvasTexture(const Canvas& c, bool srgb = true, double anisotropy = 1);
Tex DataTexture(std::vector<uint8_t> pixels, int w, int h, Texture::Format format = Texture::rgba);
uint16_t toHalfFloat(double v);

struct Target {
  int width = 0, height = 0, samples = 0;
  Tex texture, depthTexture;
  unsigned fbo = 0, soft = 0, softColor = 0, softDepth = 0;
  bool depth = false;
  Target(int w, int h, Texture::Format format, bool withDepth = false, int samples = 0, bool readDepth = false);
  // One side of a cube, or one slice of a block, as something to draw into.
  Target(const Tex& whole, int part, int level = 0, bool withDepth = false);
  void setSize(int w, int h);
  void resolve() const; // from the smoothed copy into the textures
  ~Target();
  Target(const Target&) = delete;

private:
  Texture::Format format;
  bool readDepth;
  void build();
  void drop();
};

using Uniform = std::variant<Ref<double>, Ref<Vector2>, Ref<Vector3>, Ref<Vector4>, Ref<Matrix4>, Ref<Color>, Ref<Tex>>;
using Uniforms = std::map<std::string, Uniform>;
struct Shader {
  std::string vertexShader, fragmentShader;
  Uniforms uniforms;
};
// Puts something in place of the only `from`. Complains when it is not there.
void patch(std::string& text, const std::string& from, const std::string& to);
// Fills in the @{...} that the copied shaders leave open.
std::string fillIn(std::string text, const std::vector<std::pair<std::string, std::string>>& values);
std::string fixed(double v, int digits = 2);
inline std::string replaced(std::string text, const std::string& from, const std::string& to) { return patch(text, from, to), text; }

enum Side { FrontSide, BackSide, DoubleSide };
enum Blending { NormalBlending, AdditiveBlending };
struct Program;
struct Material {
  enum Kind { standard, physical, lambert, basic, shader, sprite } kind = basic;
  struct Look {
    Color color{1, 1, 1};
    Tex map{};
    double metalness = 0, roughness = 1, clearcoat = 0, clearcoatRoughness = 0;
    Color emissive{0, 0, 0};
    double emissiveIntensity = 1, envMapIntensity = 1;
    double opacity = 1, alphaTest = 0;
    Side side = FrontSide;
    bool transparent = false, depthWrite = true, depthTest = true, fog = true, vertexColors = false, flat = false;
    Blending blending = NormalBlending;
    double polygonOffset = 0;
  };
  Color color{1, 1, 1};
  Tex map;
  double metalness = 0, roughness = 1, clearcoat = 0, clearcoatRoughness = 0;
  Color emissive{0, 0, 0};
  double emissiveIntensity = 1, envMapIntensity = 1;
  double opacity = 1, alphaTest = 0;
  Side side = FrontSide;
  bool transparent = false, depthWrite = true, depthTest = true, fog = true, vertexColors = false, flat = false;
  Blending blending = NormalBlending;
  double polygonOffset = 0;
  std::string vertexShader, fragmentShader; // of a shader material
  Uniforms uniforms;
  std::function<void(Shader&)> onBeforeCompile;
  std::function<void(Shader&)> onBeforeShadow; // the same for the shadow maps
  std::shared_ptr<Program> programs[2][3];
  int order = 0; // keeps equal materials together
};
using Mat = std::shared_ptr<Material>;
Mat MeshStandardMaterial(const Material::Look& look);
Mat MeshPhysicalMaterial(const Material::Look& look);
Mat MeshLambertMaterial(const Material::Look& look = {});
Mat MeshBasicMaterial(const Material::Look& look = {});
Mat SpriteMaterial(const Material::Look& look);
Mat ShaderMaterial(const std::string& vertex, const std::string& fragment, Uniforms uniforms, const Material::Look& look = {});

struct Node;
using Object3D = std::shared_ptr<Node>;
// The joints that a soft shape hangs on, twelve at most.
struct Skeleton {
  std::vector<Node*> bones;
  std::vector<Matrix4> inverses; // of where they were while the shape was made
  Sphere reach;                  // around the whole body, seen from the shape
  float rows[36][4];
  int seen = -1;
};
struct Node : std::enable_shared_from_this<Node> {
  std::string name;
  Vector3 position, scale{1, 1, 1};
  Euler rotation;
  Quaternion quaternion;
  bool turned = false; // use the quaternion instead of the angles
  Matrix4 matrixWorld;
  bool visible = true, castShadow = false, receiveShadow = false, frustumCulled = true, detail = false, small = false, noReflection = false;
  // Never moves again once placed, so its matrix is worked out only once.
  bool still = false, placed = false;
  int renderOrder = 0;
  Node* parent = nullptr;
  std::vector<Object3D> children;
  Geometry geometry;
  std::vector<Mat> materials;
  std::vector<unsigned> only; // draws just these corners of the shape
  unsigned some = 0;
  bool instanced = false;
  std::vector<float> instances; // twelve for the matrix, three for the colour
  int count = 0;
  bool instancesDirty = true;
  void setMatrixAt(int i, const Matrix4& m);
  void setColorAt(int i, const Color& c);

  void add(const Object3D& o);
  void remove(const Object3D& o);
  void lookAt(double x, double y, double z);
  Matrix4 matrix; // only after updateMatrix, for placing copies
  void updateMatrix() { matrix = local(); }
  void translateZ(double d) { position.add(Vector3{0, 0, d}.applyQuaternion(turned ? quaternion : Quaternion().setFromEuler(rotation))); }
  void updateMatrixWorld();
  Matrix4 local() const;
  void traverse(const std::function<void(Node&)>& each);
  const Mat& material() const { return materials[0]; }
  // The sphere around everything it draws, in the world.
  Sphere around();
  std::shared_ptr<Skeleton> skeleton;
  int copies = 0; // drawn this many times, each placed by the shader itself
  // Works out where this is now, and first whatever it is fixed to.
  Matrix4& updateWorldMatrix();
  Vector3 localToWorld(const Vector3& p) const { return p.clone().applyMatrix4(matrixWorld); }
  Vector3 worldToLocal(const Vector3& p) const { return p.clone().applyMatrix4(Matrix4(matrixWorld).invert()); }
  Quaternion facing() const { return turned ? quaternion : Quaternion().setFromEuler(rotation); }
  void face(const Quaternion& q) { quaternion = q, turned = true; }
  unsigned buffer = 0, array = 0;
  ~Node();

private:
  Sphere spread;
};
Object3D Group();
inline Object3D Dummy() { return Group(); }
Object3D Mesh(const Geometry& g, const Mat& m);
Object3D Mesh(const Geometry& g, const std::vector<Mat>& m);
Object3D InstancedMesh(const Geometry& g, const Mat& m, int count);
Object3D Sprite(const Mat& m);

struct Camera {
  Vector3 position, up{0, 1, 0};
  Quaternion quaternion;
  double fov = 54, aspect = 1, near = 0.09, far = 1500;
  Matrix4 matrixWorld, matrixWorldInverse, projectionMatrix;
  void lookAt(const Vector3& target);
  void updateProjectionMatrix() { projectionMatrix.makePerspective(fov, aspect, near, far); }
  void updateMatrixWorld();
  Vector3 direction() const { return Vector3{0, 0, -1}.applyQuaternion(quaternion); }
};
// Point lights, and spots when the cone is above zero.
struct Lamp {
  Vector3 position, direction{0, -1, 0};
  Color color;
  double intensity = 0, distance = 0, decay = 2, angle = 0, penumbra = 0;
  bool shadows = false; // instead of the sun, and only one of them
};
struct Scene {
  Object3D root = Group();
  Color fogColor{0, 0, 0};
  double fogDensity = 0;
  bool foggy = false; // fills the picture with fog where there is nothing, instead of black
  Color sky, ground;  // light from above and from below
  double ambient = 1;
  Color sunColor;
  double sunIntensity = 0;
  Vector3 sunDirection{0, 1, 0};
  bool shadows = false;
  Tex environment;
  double environmentIntensity = 1;
  std::vector<std::shared_ptr<Lamp>> lamps;
  void add(const Object3D& o) { root->add(o); }
  void remove(const Object3D& o) { root->remove(o); }
};
// One layer of the sun's shadows.
struct Cascade {
  std::shared_ptr<Target> map;
  Matrix4 view, projection, matrix;
  double normalBias = 0, bias = 0, radius = 1;
  bool needsUpdate = true;
};
struct Renderer {
  int draws = 0, programs = 0, frame = 0;
  long long triangles = 0;
  double exposure = 1.12;
  Cascade cascades[3];
  void start();
  // Works out where everything stands, once per frame, then the shadow maps.
  void prepare(Scene& scene, const Camera& camera);
  void render(Scene& scene, const Camera& camera, const Target* target, bool clear = true);
  // One triangle over the whole picture.
  // `box` keeps it to a part of the picture: x, y, width, height.
  void pass(const Mat& m, const Target* target, const int* box = nullptr);
  void quad(const Mat& m, const Target* target = nullptr); // a square from -1 to 1
  std::shared_ptr<Canvas> read(const Target& from);        // back from the graphics card
  std::shared_ptr<Canvas> read();                          // what is in the window, before it is swapped
  void clear(const Target* target, const Color& c);
  // Port of warmup.js. While this is on, nothing is drawn. Every shader that is
  // asked for goes to the graphics driver at once, which builds them side by
  // side, and not one after another inside the first frame. `ready` tells when
  // they are all done. Whoever keeps a picture for later has to make it again.
  bool warming = false;
  bool ready() const;
  int width = 1, height = 1; // of the window
};
extern Renderer renderer;
}
