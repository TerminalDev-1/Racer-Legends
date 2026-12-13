import * as T from "three";

// Light every surface from the real sky: capture it above a street canyon
// and blur it for rough materials. Recaptured when the light has changed.
export function skylight(renderer, scene, uniforms, material) {
  const pm = new T.PMREMGenerator(renderer);
  const stage = new T.Scene();
  const dome = new T.Mesh(new T.SphereGeometry(900, 32, 16), material);
  const ground = new T.MeshBasicMaterial(),
    walls = new T.MeshBasicMaterial({ side: T.DoubleSide });
  const floor = new T.Mesh(new T.CircleGeometry(300, 24), ground);
  floor.rotation.x = -Math.PI / 2;
  floor.position.y = -4;
  stage.add(dome, floor);
  // Broken skyline, open to the north, south and the sea.
  for (let i = 0; i < 18; i++) {
    const a = (i / 18) * Math.PI * 2;
    if (Math.abs(Math.sin(a)) > 0.86) continue;
    const h = 24 + ((i * 37) % 23);
    const tower = new T.Mesh(new T.PlaneGeometry(26, h), walls);
    tower.position.set(Math.cos(a) * 90, h / 2 - 5, Math.sin(a) * 90);
    tower.lookAt(0, h / 2 - 5, 0);
    stage.add(tower);
  }
  const city = new T.Color();
  let target,
    last = [-9, 0, 0, 0],
    at = -100;
  return (seconds) => {
    const now = [
      uniforms.day.value,
      uniforms.warm.value,
      uniforms.cover.value,
      uniforms.mist.value,
    ];
    const change = now.reduce((s, v, i) => s + Math.abs(v - last[i]), 0);
    if (change < 0.05 || (seconds - at < 1.2 && change < 0.5)) return;
    last = now;
    at = seconds;
    const [day, warm, cover] = now;
    ground.color.setRGB(0.13, 0.125, 0.12).multiplyScalar(0.08 + day * (1.05 - cover * 0.5));
    walls.color.setRGB(0.2 + warm * 0.12, 0.19, 0.18).multiplyScalar(0.1 + day * (1 - cover * 0.4));
    // After dark, lit shops and street lamps take over from the sky.
    const lamps = Math.max(0, 1 - day * 1.6);
    walls.color.add(city.setRGB(0.34, 0.24, 0.13).multiplyScalar(lamps));
    ground.color.add(city.setRGB(0.05, 0.04, 0.03).multiplyScalar(lamps));
    // The directional light already stands for the disc.
    uniforms.disc.value = 0.1;
    const next = pm.fromScene(stage, 0, 1, 1000, { size: 128 });
    uniforms.disc.value = 1;
    scene.environment = next.texture;
    target?.dispose();
    target = next;
  };
}
