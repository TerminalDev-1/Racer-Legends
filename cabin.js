import { laneSign, region, world } from "./world.js";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import * as T from "three";
export function cockpit(scene) {
  const root = new T.Group();
  scene.add(root);
  root.scale.x = laneSign;
  const leather = new T.MeshStandardMaterial({
    color: 0x151620,
    roughness: 0.62,
  });
  // A fine pebbled hide, shared by the dashboard and steering wheel.
  const grain = new Uint8Array(256 * 256);
  for (let i = 0; i < grain.length; i++) grain[i] = Math.random() * 255;
  const hide = new T.DataTexture(grain, 256, 256, T.RedFormat);
  hide.wrapS = hide.wrapT = T.RepeatWrapping;
  hide.minFilter = T.LinearMipmapLinearFilter;
  hide.magFilter = T.LinearFilter;
  hide.generateMipmaps = true;
  hide.repeat.set(7, 2);
  hide.needsUpdate = true;
  leather.bumpMap = hide;
  leather.bumpScale = 0.19;
  leather.color.setHex(0x222630);
  const trim = new T.MeshStandardMaterial({
    color: 0x666b78,
    metalness: 0.85,
    roughness: 0.23,
  });
  const gold = new T.MeshStandardMaterial({
    color: 0xffae19,
    metalness: 0.52,
    roughness: 0.22,
  });
  function part(parent, g, m, x, y, z) {
    const o = new T.Mesh(g, m);
    o.position.set(x, y, z);
    parent.add(o);
    return o;
  }
  const box = (parent, m, x, y, z, w, h, d) =>
    part(parent, new T.BoxGeometry(w, h, d), m, x, y, z);
  part(
    root,
    new RoundedBoxGeometry(2.22, 0.34, 0.61, 4, 0.075),
    leather,
    0.28,
    -0.41,
    -0.78,
  );
  const dashLight = new T.MeshBasicMaterial({ color: 0xff9b39 });
  box(root, dashLight, 0.28, -0.324, -0.455, 2.2, 0.002, 0.008);
  // Recessed instrument binnacle with an aluminum edge.
  part(
    root,
    new RoundedBoxGeometry(0.388, 0.143, 0.144, 4, 0.032),
    leather,
    0,
    -0.22,
    -0.625,
  );
  part(
    root,
    new RoundedBoxGeometry(0.344, 0.12, 0.024, 3, 0.01),
    trim,
    0,
    -0.214,
    -0.563,
  );
  part(
    root,
    new RoundedBoxGeometry(0.337, 0.116, 0.027, 3, 0.009),
    leather,
    0,
    -0.214,
    -0.562,
  );
  const inset = new T.MeshStandardMaterial({
    color: 0x06080b,
    roughness: 0.83,
  });
  for (const s of [-1, 1]) {
    part(
      root,
      new RoundedBoxGeometry(0.129, 0.065, 0.028, 3, 0.012),
      trim,
      s * 0.345,
      -0.267,
      -0.48,
    );
    part(
      root,
      new RoundedBoxGeometry(0.122, 0.06, 0.031, 3, 0.011),
      inset,
      s * 0.345,
      -0.267,
      -0.479,
    );
    box(root, trim, s * 0.345, -0.265, -0.45, 0.016, 0.02, 0.01);
  }
  box(root, trim, 0.28, -0.305, -0.466, 2.22, 0.012, 0.01);
  box(root, gold, 0.28, -0.323, -0.462, 2.22, 0.004, 0.01);
  part(
    root,
    new RoundedBoxGeometry(2, 0.09, 1.1, 4, 0.043),
    gold,
    0.27,
    -0.33,
    -1.53,
  ).rotation.x = -0.08;
  for (const s of [-1, 1]) {
    part(
      root,
      new RoundedBoxGeometry(0.13, 0.066, 0.98, 4, 0.031),
      gold,
      0.27 + s * 0.61,
      -0.282,
      -1.52,
    ).rotation.x = -0.08;
    box(
      root,
      inset,
      0.27 + s * 0.49,
      -0.281,
      -1.48,
      0.003,
      0.007,
      0.94,
    ).rotation.x = -0.08;
  }
  for (const s of [-1, 1]) {
    const x = 0.3 + s * 0.98;
    const pillar = box(root, leather, x, 0.09, -0.69, 0.071, 1.14, 0.092);
    pillar.rotation.x = 0.68;
    pillar.rotation.z = s * 0.19;
    box(root, leather, x, -0.44, 0, 0.09, 0.55, 1.9);
    box(root, trim, x, -0.17, 0, 0.095, 0.01, 1.9);
    for (let i = 0; i < 6; i++)
      box(root, trim, s * 0.345, -0.28 + i * 0.006, -0.464, 0.09, 0.002, 0.01);
  }
  box(root, leather, 0.3, 0.52, 0, 2.1, 0.07, 1.12);
  const wheel = new T.Group();
  root.add(wheel);
  wheel.position.set(0, -0.274, -0.441);
  wheel.rotation.x = -0.22;
  part(wheel, new T.TorusGeometry(0.166, 0.017, 16, 72), leather, 0, 0, 0);
  part(wheel, new T.TorusGeometry(0.146, 0.0025, 8, 72), trim, 0, 0, 0);
  part(
    wheel,
    new T.TorusGeometry(0.166, 0.0177, 12, 8, 0.083),
    gold,
    0,
    0,
    0,
  ).rotation.z = Math.PI / 2 - 0.0415;
  const seam = new T.LineDashedMaterial({
    color: 0xbb7639,
    dashSize: 0.004,
    gapSize: 0.003,
  });
  const stitch = new T.Line(
    new T.BufferGeometry().setFromPoints(
      Array.from(
        { length: 181 },
        (_, i) =>
          new T.Vector3(
            0.155 * Math.cos((i * Math.PI) / 90),
            0.155 * Math.sin((i * Math.PI) / 90),
            0.0135,
          ),
      ),
    ),
    seam,
  );
  stitch.computeLineDistances();
  wheel.add(stitch);
  for (const side of [-1, 1]) {
    part(
      root,
      new RoundedBoxGeometry(0.029, 0.092, 0.009, 3, 0.004),
      trim,
      side * 0.116,
      -0.23,
      -0.478,
    );
    part(
      wheel,
      new RoundedBoxGeometry(0.049, 0.032, 0.016, 3, 0.005),
      inset,
      side * 0.093,
      -0.02,
      0.015,
    );
    for (let j = -1; j <= 1; j++)
      box(
        wheel,
        trim,
        side * 0.093 + j * 0.012,
        -0.02,
        0.024,
        0.007,
        0.012,
        0.003,
      );
  }
  box(wheel, trim, 0, -0.02, 0, 0.314, 0.039, 0.014);
  box(wheel, leather, 0, -0.02, 0.009, 0.31, 0.032, 0.012);
  box(wheel, trim, 0, -0.098, 0, 0.036, 0.12, 0.014);
  part(
    wheel,
    new T.CylinderGeometry(0.062, 0.067, 0.043, 8),
    leather,
    0,
    -0.013,
    0.014,
  ).rotation.x = Math.PI / 2;
  part(
    wheel,
    new T.CylinderGeometry(0.018, 0.018, 0.006, 6),
    gold,
    0,
    -0.013,
    0.039,
  ).rotation.x = Math.PI / 2;
  const panel = document.createElement("canvas");
  panel.width = 768;
  panel.height = 256;
  const tex = new T.CanvasTexture(panel);
  tex.colorSpace = T.SRGBColorSpace;
  const ctx = panel.getContext("2d");
  part(
    root,
    new T.PlaneGeometry(0.32, 0.107),
    new T.MeshBasicMaterial({ map: tex }),
    0,
    -0.212,
    -0.547,
  ).scale.x = laneSign;
  let last;
  return {
    root,
    update(speed, bend) {
      wheel.rotation.z = laneSign * bend;
      if (last === speed) return;
      last = speed;
      const dial = ctx.createLinearGradient(0, 0, 0, 256);
      dial.addColorStop(0, "#182330");
      dial.addColorStop(0.7, "#030609");
      dial.addColorStop(1, "#10151b");
      ctx.fillStyle = dial;
      ctx.fillRect(0, 0, 768, 256);
      ctx.textAlign = "center";
      ctx.font = "bold 112px Arial";
      ctx.fillStyle = "white";
      ctx.fillText(speed, 384, 144);
      ctx.fillStyle = "#caff73";
      ctx.font = "bold 25px Arial";
      ctx.fillText("M P H", 384, 185);
      for (let i = 0; i < 40; i++) {
        ctx.fillStyle = i < speed / 3 ? "#caff73" : "#3b4653";
        ctx.fillRect(64 + 16 * i, 211, 11, 13);
      }
      for (const x of [123, 645]) {
        for (let i = 0; i <= 32; i++) {
          const a = 2.36 + (4.69 * i) / 32;
          ctx.lineWidth = i % 4 ? 2 : 4;
          ctx.strokeStyle = i > 27 ? "#ff5147" : "#c2d2e2";
          const inner = i % 4 ? 77 : 71;
          ctx.beginPath();
          ctx.moveTo(x + inner * Math.cos(a), 106 + inner * Math.sin(a));
          ctx.lineTo(x + 83 * Math.cos(a), 106 + 83 * Math.sin(a));
          ctx.stroke();
        }
        ctx.lineWidth = 6;
        ctx.strokeStyle = "#ffae35";
        ctx.beginPath();
        ctx.arc(x, 106, 66, 2.36, 7.05);
        ctx.stroke();
        ctx.fillStyle = "white";
        ctx.fillText(x === 123 ? (speed ? "D" : "P") : "HD", x, 115);
      }
      tex.needsUpdate = true;
    },
  };
}
export function ocean(scene) {
  const mat = new T.ShaderMaterial({
    uniforms: {
      clock: { value: 0 },
      light: { value: 1 },
      horizon: { value: new T.Color() },
      direction: { value: new T.Vector3() },
    },
    vertexShader: `varying vec3 p;void main(){p=(modelMatrix*vec4(position,1.)).xyz;gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}`,
    fragmentShader: `varying vec3 p;uniform float clock,light;uniform vec3 horizon,direction;
 float h2(vec2 q){vec3 a=fract(q.xyx*.1031);a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);}
 float n2(vec2 q){vec2 i=floor(q),f=fract(q);f=f*f*(3.-2.*f);
  return mix(mix(h2(i),h2(i+vec2(1.,0.)),f.x),mix(h2(i+vec2(0.,1.)),h2(i+vec2(1.,1.)),f.x),f.y);}
 // Swell, chop and ripples travel in different directions, so no pattern repeats.
 float waves(vec2 q,float d){
  float v=.62*n2(q*.11+vec2(clock*.16,clock*.05));
  v+=.3*n2(mat2(.8,.6,-.6,.8)*q*.31-vec2(clock*.32,-clock*.11));
  if(d<240.)v+=.15*n2(mat2(.28,.96,-.96,.28)*q*.94+vec2(clock*.52,clock*.6));
  if(d<90.)v+=.06*n2(q*2.9-vec2(clock*.9,clock*.5));
  return v;
 }
 void main(){
 vec3 ray=p-cameraPosition;float d=length(ray);ray/=d;
 float e=.08+d*.006;
 float w=waves(p.xz,d);
 vec2 slope=vec2(waves(p.xz+vec2(e,0.),d)-w,waves(p.xz+vec2(0.,e),d)-w)/e;
 vec3 n=normalize(vec3(-slope.x*.62,1.,-slope.y*.62));
 n=normalize(mix(n,vec3(0.,1.,0.),smoothstep(60.,700.,d)*.82));
 vec3 r=reflect(ray,n);r.y=abs(r.y);
 float f=.025+.975*pow(1.-max(dot(-ray,n),0.),5.);
 vec3 skyTone=mix(horizon,horizon*vec3(.5,.69,.96),smoothstep(0.,.65,r.y));
 float shore=smoothstep(-64.,-15.,p.x);
 vec3 deep=mix(vec3(.012,.105,.17),vec3(.04,.31,.33),shore);
 deep+=vec3(.02,.13,.115)*smoothstep(.5,.85,w);
 float sun=max(dot(r,direction),0.);
 vec3 glint=vec3(1.,.82,.55)*(pow(sun,90.)*.5+pow(sun,700.)*5.)*step(-.05,direction.y);
 vec3 c=mix(deep*light,skyTone,f*.9);
 // Foam laps at the sea wall and breaks on the tallest crests.
 float lap=-15.2-1.5*n2(vec2(p.z*.23,clock*.3))-1.1*sin(clock*.6+p.z*.05);
 float foam=smoothstep(lap-2.6,lap,p.x)*smoothstep(.32,.62,n2(p.xz*2.1+clock*.35));
 foam+=smoothstep(.82,.94,w)*smoothstep(.45,.7,n2(p.xz*1.6-clock*.2))*.55*(1.-smoothstep(60.,220.,d));
 c=mix(c,vec3(.93,.97,.98)*light,clamp(foam,0.,.85));
 c=mix(c,horizon,smoothstep(160.,1500.,d)*.8);
 gl_FragColor=vec4(pow(max(c,vec3(0.)),vec3(2.2))*1.15+glint*light,1.);
 }`,
  });
  const sea = new T.Mesh(new T.PlaneGeometry(2600, 5200), mat);
  sea.rotation.x = -Math.PI / 2;
  sea.position.set(0, -1.25, -1500);
  scene.add(sea);
  return mat.uniforms;
}
