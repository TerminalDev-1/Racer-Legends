// Shaders, compiled before they are needed.
//
// Left alone, three.js compiles each shader the first time something is drawn
// with it, one after another, and the frame waits for every one. On some
// machines that is seconds. Here one frame is run without drawing anything:
// every draw it would make, shadow maps and reflections included, is noted
// instead. Then all of their shaders are started at once, so that the driver
// compiles them side by side on its own threads (KHR_parallel_shader_compile),
// and the promise settles once they are all ready.
export async function precompile(renderer, run, { limit = 20000 } = {}) {
  const draw = renderer.renderBufferDirect,
    render = renderer.render,
    seen = new Map();
  let scene = null;
  renderer.render = function (s, camera) {
    const outer = scene;
    scene = s;
    try {
      return render.call(this, s, camera);
    } finally {
      scene = outer;
    }
  };
  renderer.renderBufferDirect = (camera, own, geometry, material, object) => {
    if (!material || !object) return;
    const target = renderer.getRenderTarget(),
      // Everything a shader depends on that does not come from the material.
      key = [material.id, material.side, !!material.map, !!material.alphaMap, material.alphaTest > 0, object.isSkinnedMesh, object.isInstancedMesh, object.isBatchedMesh, !!object.morphTargetInfluences, Object.keys(geometry?.attributes ?? {}).join(), target?.id, (own ?? scene)?.id].join("|");
    if (seen.has(key)) return;
    // Shadow maps share one depth material and change it for every object, so
    // keep a copy as it is for this one.
    const shared = (material.isMeshDepthMaterial || material.isMeshDistanceMaterial) && !Object.hasOwn(material, "onBeforeCompile");
    seen.set(key, { camera, scene: own ?? scene, material: shared ? material.clone() : material, object, target, bare: !own });
  };
  try {
    run();
  } finally {
    renderer.render = render;
    renderer.renderBufferDirect = draw;
  }
  const before = renderer.getRenderTarget();
  for (const { camera, scene, material, object, target, bare } of seen.values()) {
    if (!scene) continue;
    // Shadow maps and other passes without a scene of their own are drawn with
    // the lights of the scene around them, but without its fog.
    const fog = scene.fog;
    if (bare) scene.fog = null;
    // compile() reads the material off the object, so lend it this one.
    const own = object.material,
      children = object.children;
    object.material = material;
    object.children = [];
    try {
      renderer.setRenderTarget(target);
      renderer.compile(object, camera, scene);
    } catch {
    } finally {
      object.material = own;
      object.children = children;
      scene.fog = fog;
    }
  }
  renderer.setRenderTarget(before);
  // Wait for the driver.
  const start = performance.now();
  await new Promise((done) => {
    const check = () => {
      if (renderer.info.programs.every((p) => p.isReady()) || performance.now() - start > limit) done();
      else setTimeout(check, 16);
    };
    check();
  });
  return seen.size;
}
