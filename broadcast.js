import * as T from "three";
import { world } from "./world.js";
import { COURT, DEALER, venues } from "./career.js";
import { studio } from "./studio.js";

const W = 960,
  H = 540,
  SMALL = [480, 270];
// Puts the programme together: studio cameras, the helicopter, photos, the
// lower third and the ticker. One canvas goes to the big screen on the RLN
// building, the TV at home, the studio monitors and the phone.
export function broadcast({ renderer, scene, news, info, reveal }) {
  const air = Object.assign(document.createElement("canvas"), { width: W, height: H }),
    wall = Object.assign(document.createElement("canvas"), { width: 1536, height: 448 }),
    feed = Object.assign(document.createElement("canvas"), { width: SMALL[0], height: SMALL[1] });
  const c = air.getContext("2d"),
    b = wall.getContext("2d"),
    f = feed.getContext("2d");
  // Built the first time a camera in there is needed.
  let built;
  const set = () => (built ??= studio({ wall, air, program: () => news.program }));
  // Stories without a picture get one of the place from the air.
  const site = (style) => venues.find((v) => v.style === style);
  const river = { x: -34, z: 30 },
    street = { x: 180, z: 120 };
  const filed = { "pad-motors": site(DEALER), trial: site(COURT), "pad-river": river, dive: river, boats: river, fire: river, escape: river };
  const photos = new Map(); // story id → canvas
  const raw = new T.WebGLRenderTarget(...SMALL, { type: T.HalfFloatType, samples: 4 }),
    out = new T.WebGLRenderTarget(...SMALL);
  const tone = new T.Mesh(
    new T.PlaneGeometry(2, 2),
    new T.ShaderMaterial({
      depthTest: false,
      depthWrite: false,
      uniforms: { map: { value: raw.texture }, gain: { value: 1 } },
      vertexShader: "varying vec2 st;void main(){st=uv;gl_Position=vec4(position.xy,0.,1.);}",
      // The same filmic curve as the game, then to display values.
      fragmentShader: `uniform sampler2D map;uniform float gain;varying vec2 st;
        void main(){vec3 x=min(texture2D(map,st).rgb,12.)*gain;x=(x*(2.51*x+.03))/(x*(2.43*x+.59)+.14);
        gl_FragColor=vec4(pow(clamp(x,0.,1.),vec3(1./2.2)),1.);}`,
    }),
  );
  tone.frustumCulled = false;
  const flat = new T.Scene();
  flat.add(tone);
  const plain = new T.Camera(),
    chopper = new T.PerspectiveCamera(34, 16 / 9, 1, 900),
    aim = new T.Vector3();
  const pixels = new Uint8Array(SMALL[0] * SMALL[1] * 4),
    image = f.createImageData(...SMALL);
  let reading = false,
    wait = 0,
    swing = 0.6,
    first = true;
  const shown = new T.CanvasTexture(air);
  shown.colorSpace = T.SRGBColorSpace;
  shown.anisotropy = 4;

  function shoot(what, eye, gain) {
    const was = renderer.getRenderTarget(),
      shadows = renderer.shadowMap.autoUpdate,
      mapping = renderer.toneMapping;
    renderer.shadowMap.autoUpdate = what !== scene;
    renderer.toneMapping = T.NoToneMapping;
    renderer.setRenderTarget(raw);
    renderer.render(what, eye);
    tone.material.uniforms.gain.value = gain;
    renderer.setRenderTarget(out);
    renderer.render(flat, plain);
    renderer.setRenderTarget(was);
    renderer.shadowMap.autoUpdate = shadows;
    renderer.toneMapping = mapping;
    reading = true;
    renderer
      .readRenderTargetPixelsAsync(out, 0, 0, ...SMALL, pixels)
      .then(() => {
        const row = SMALL[0] * 4;
        for (let y = 0; y < SMALL[1]; y++) image.data.set(pixels.subarray((SMALL[1] - 1 - y) * row, (SMALL[1] - y) * row), y * row);
        f.putImageData(image, 0, 0);
      })
      .catch(() => {})
      .finally(() => (reading = false));
  }
  // ---- Graphics --------------------------------------------------------------------
  const font = (size, weight = 800) => `${weight} ${size}px "Barlow Condensed","Arial Narrow",Arial,sans-serif`;
  function fit(ctx, text, width, size, weight) {
    do ctx.font = font(size, weight);
    while (ctx.measureText(text).width > width && --size > 12);
    return size;
  }
  function lines(ctx, text, width) {
    const all = [];
    let line = "";
    for (const word of text.split(" ")) {
      if (line && ctx.measureText(line + " " + word).width > width) {
        all.push(line);
        line = word;
      } else line = line ? line + " " + word : word;
    }
    return [...all, line];
  }
  const cover = (ctx, pic, x, y, w, h, zoom = 1, px = 0.5) => {
    const k = Math.max(w / pic.width, h / pic.height) * zoom,
      sw = w / k,
      sh = h / k;
    ctx.drawImage(pic, (pic.width - sw) * px, (pic.height - sh) / 2, sw, sh, x, y, w, h);
  };
  // A backdrop for stories nobody has a picture of.
  function backdrop(ctx, x, y, w, h, time, word) {
    const g = ctx.createLinearGradient(x, y, x + w, y + h);
    g.addColorStop(0, "#14223f");
    g.addColorStop(0.6, "#0c1426");
    g.addColorStop(1, "#4a0f1c");
    ctx.save();
    ctx.beginPath();
    ctx.rect(x, y, w, h);
    ctx.clip();
    ctx.fillStyle = g;
    ctx.fillRect(x, y, w, h);
    // Slanted bands that drift across.
    for (let i = 0; i < 9; i++) {
      const p = x - h + ((i * w * 0.21 + time * 14) % (w + h * 2));
      ctx.fillStyle = i % 3 ? "#ffffff08" : "#e0243c22";
      ctx.beginPath();
      ctx.moveTo(p, y + h);
      ctx.lineTo(p + h * 0.5, y);
      ctx.lineTo(p + h * 0.5 + w * 0.07, y);
      ctx.lineTo(p + w * 0.07, y + h);
      ctx.fill();
    }
    if (word) {
      ctx.textAlign = "center";
      fit(ctx, word, w * 0.8, h * 0.42, 900);
      ctx.fillStyle = "#ffffff";
      ctx.fillText(word, x + w / 2, y + h * 0.6);
      ctx.textAlign = "left";
    }
    ctx.restore();
  }
  function third(program, time) {
    const { story, shot } = program,
      live = !!news.live,
      slide = Math.min(1, program.t * 3),
      y = H - 148;
    const title = live ? (shot === "live" ? news.live.title : story.headline) : shot === "weather" ? world.city + " · " + info.weather() : story.headline;
    c.save();
    c.translate(-W * (1 - slide) ** 3, 0);
    c.fillStyle = live ? "#d3152c" : "#c81e33";
    c.fillRect(44, y, live ? 190 : 150, 34);
    c.fillStyle = "#fff";
    c.font = font(25, 900);
    c.fillText(live ? "BREAKING NEWS" : shot === "weather" ? "WEATHER" : story.kicker, 56, y + 26);
    c.fillStyle = "#f7f8fa";
    c.fillRect(44, y + 34, W - 88, 62);
    c.fillStyle = "#0d1524";
    fit(c, title, W - 124, 42, 800);
    c.fillText(title, 60, y + 79);
    c.restore();
    // The ticker along the bottom.
    c.fillStyle = "#0b1220";
    c.fillRect(0, H - 44, W, 44);
    c.save();
    c.beginPath();
    c.rect(118, H - 44, W - 118, 44);
    c.clip();
    c.font = font(24, 700);
    const text = news.rundown.map((s) => s.headline.toUpperCase()).join("     •     ") + "     •     ";
    const width = c.measureText(text).width,
      x = 130 - ((time * 78) % width);
    c.fillStyle = "#dfe6ee";
    for (let i = 0; i * width < W * 2; i++) c.fillText(text, x + i * width, H - 14);
    c.restore();
    c.fillStyle = "#c81e33";
    c.fillRect(0, H - 44, 112, 44);
    c.fillStyle = "#fff";
    c.font = font(26, 900);
    c.fillText(info.clock(), 24, H - 13);
    // Corner: the station, and whether it is live.
    c.font = "italic " + font(34, 900);
    c.fillStyle = "#c81e33";
    c.fillRect(W - 132, 26, 92, 42);
    c.fillStyle = "#fff";
    c.fillText("RLN", W - 116, 60);
    if (live) {
      c.fillStyle = Math.sin(time * 5) > -0.3 ? "#e3162f" : "#7c0d1b";
      c.fillRect(40, 26, 84, 38);
      c.fillStyle = "#fff";
      c.font = font(28, 900);
      c.fillText("LIVE", 56, 55);
      if (shot === "live") {
        c.font = font(22, 700);
        c.fillStyle = "#000a";
        c.fillRect(124, 26, 190, 38);
        c.fillStyle = "#fff";
        c.fillText("RLN SKY 1  " + info.clock(), 138, 53);
      }
    }
  }
  function compose(program, time) {
    const { story, shot, who, t } = program,
      photo = story && photos.get(story.id);
    if (shot === "photo") {
      if (photo) cover(c, photo, 0, 0, W, H, 1.05 + t * 0.012, 0.5 + 0.04 * Math.sin(t * 0.3));
      else c.drawImage(feed, 0, 0, W, H);
    } else {
      c.drawImage(feed, 0, 0, W, H);
      if (shot === "anchor") {
        // The picture over the shoulder.
        const x = who ? 70 : W - 70 - 350;
        c.fillStyle = "#fff";
        c.fillRect(x - 4, 92, 358, 206);
        if (photo) cover(c, photo, x, 96, 350, 198);
        else backdrop(c, x, 96, 350, 198, time, story.kicker);
      } else if (shot === "weather") {
        c.fillStyle = "#0d1524d8";
        c.fillRect(W - 330, 96, 270, 250);
        c.fillStyle = "#fff";
        c.font = font(34, 800);
        c.fillText(world.city, W - 308, 140, 226);
        c.font = font(84, 800);
        c.fillText(info.clock(), W - 308, 226);
        c.font = font(44, 700);
        c.fillStyle = "#ffd25e";
        c.fillText(info.weather(), W - 308, 286);
        c.fillStyle = "#b9c6d8";
        c.font = font(24, 600);
        c.fillText("Next: " + info.forecast(), W - 308, 326);
      }
    }
    third(program, time);
  }
  // Behind the anchors: the story, very large.
  function backwall(program, time) {
    const story = program.story ?? news.rundown[0],
      photo = photos.get(story.id);
    if (photo) {
      cover(b, photo, 0, 0, wall.width, wall.height, 1.1, 0.5);
      b.fillStyle = "#07102a8c";
      b.fillRect(0, 0, wall.width, wall.height);
    } else backdrop(b, 0, 0, wall.width, wall.height, time);
    b.fillStyle = "#ffffff";
    b.font = "italic " + font(120, 900);
    b.textAlign = "center";
    b.globalAlpha = 0.92;
    for (const x of [256, 1280]) {
      b.fillText("RLN", x, 200);
      b.fillStyle = "#e0243c";
      b.fillRect(x - 130, 232, 260, 10);
      b.fillStyle = "#fff";
    }
    b.font = font(54, 700);
    for (const x of [256, 1280]) b.fillText(news.live ? "LIVE" : "NEWS", x, 300);
    b.globalAlpha = 1;
    b.textAlign = "left";
  }
  return {
    air,
    texture: shown,
    get room() {
      return set();
    },
    // Kept for whoever is about to look at it.
    picture: (story) => photos.get(story.id),
    // Called right after the game has drawn a frame that should be kept.
    photograph(story, canvas) {
      const p = Object.assign(document.createElement("canvas"), { width: 640, height: 360 });
      cover(p.getContext("2d"), canvas, 0, 0, 640, 360);
      photos.set(story.id, p);
      for (const id of photos.keys()) if (!news.stories.some((s) => s.id === id)) photos.delete(id);
    },
    // `rate` is how many pictures a second somebody needs, 0 for none.
    update(dt, time, rate, target) {
      if (!rate && !first) return;
      wait -= dt;
      if (wait > 0) return;
      wait = 1 / (rate || 1);
      first = false;
      const { program } = news;
      swing += wait * 0.05;
      if (!reading) {
        if (program.shot === "photo" && !photos.has(program.story.id)) {
          const at = program.story.at ?? filed[program.story.kind ?? program.story.id] ?? street,
            a = 0.9 + program.t * 0.035,
            far = at === street || at === river ? 78 : 118;
          chopper.position.set(at.x + Math.sin(a) * far, far * 0.55, at.z + Math.cos(a) * far);
          chopper.lookAt(aim.set(at.x, 4, at.z));
          reveal(chopper.position);
          shoot(scene, chopper, 0.72);
        } else if (program.shot === "live" && target) {
          // Slowly round them, high enough to clear the roofs.
          const wide = 34 + 5 * Math.sin(swing * 2);
          chopper.position.set(target.x + Math.sin(swing) * wide, target.y + 40, target.z + Math.cos(swing) * wide);
          chopper.lookAt(aim.set(target.x + 0.5 * Math.sin(time * 1.1), target.y + 0.5, target.z + 0.4 * Math.sin(time * 0.8)));
          target.show(true);
          shoot(scene, chopper, 0.72);
          target.show(false);
        } else if (program.shot === "anchor" || program.shot === "weather") {
          backwall(program, time);
          const room = set();
          room.hideVisitor();
          room.people(time, program);
          shoot(room.scene, room.camera(program), 0.95);
        }
      }
      compose(program, time);
      shown.needsUpdate = true;
    },
  };
}
