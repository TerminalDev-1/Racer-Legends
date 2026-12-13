import * as T from "three";
import { billows } from "./clouds.js";

// A tornado always goes through the same life, in seconds: the cloud starts to
// turn, a funnel comes down, it touches the ground, travels, and ropes out.
export const stages = { alarm: 3, funnel: 7, touchdown: 19, rope: 72, gone: 88 };
export const HEIGHT = 330,
  CORE = 15,
  REACH = 130;
const smooth = T.MathUtils.smoothstep;

export class Twister {
  x = 0;
  z = 0;
  age = -1;
  ending = 0;
  get alive() {
    return this.age >= 0 && this.ending < 1;
  }
  // The funnel is coming down and everybody can see it: time to take cover.
  get alarm() {
    return this.alive && this.age >= stages.alarm;
  }
  // It forms ahead of the player and passes close by, never over somebody who
  // simply stays where they are.
  start({ x, z, yaw }) {
    const s = Math.sin(yaw),
      c = Math.cos(yaw);
    this.age = 0;
    this.ending = 0;
    this.x = x - s * 250 + c * 70;
    this.z = z - c * 250 - s * 70;
    const goal = { x: x + c * 44, z: z - s * 44 },
      far = Math.hypot(goal.x - this.x, goal.z - this.z);
    this.dx = (goal.x - this.x) / far;
    this.dz = (goal.z - this.z) / far;
  }
  // `on` is whether the weather still wants it. Returns the stage it enters.
  update(dt, on) {
    if (!this.alive) return;
    const before = this.age;
    this.age += dt;
    if (!on || this.age > stages.rope) this.ending = Math.min(1, this.ending + dt / (on ? stages.gone - stages.rope : 7));
    const pace = 7.5 * smooth(this.age, stages.touchdown, stages.touchdown + 6) * (1 - 0.6 * this.ending);
    // A slow weave, so the track is not a ruler line.
    const weave = 0.45 * Math.sin(this.age * 0.21);
    this.x += (this.dx - this.dz * weave) * pace * dt;
    this.z += (this.dz + this.dx * weave) * pace * dt;
    for (const name of ["funnel", "touchdown"]) if (before < stages[name] && this.age >= stages[name]) return name;
    if (before === 0) return "start";
    if (this.ending >= 1) return "gone";
  }
  // How far down the funnel has come, and how firmly it stands on the ground.
  get drop() {
    return smooth(this.age, stages.funnel - 4, stages.touchdown);
  }
  get grip() {
    return smooth(this.age, stages.touchdown - 1, stages.touchdown + 5) * (1 - smooth(this.ending, 0.1, 0.7));
  }
  // The wind at a place: round the funnel and in towards it, in metres per
  // second, and whether the place is inside the funnel itself.
  wind({ x, z }) {
    const ox = x - this.x,
      oz = z - this.z,
      d = Math.max(0.5, Math.hypot(ox, oz));
    if (!this.alive || d > REACH) return { x: 0, z: 0, force: 0, inside: false };
    const force = this.grip * (1 - d / REACH) ** 2;
    return {
      x: ((-oz * 0.8 - ox * 0.6) / d) * force * 9,
      z: ((ox * 0.8 - oz * 0.6) / d) * force * 9,
      force,
      inside: this.grip > 0.5 && d < CORE,
    };
  }
  // "north", "south-east"... from a place.
  heading({ x, z }) {
    const a = Math.atan2(this.x - x, -(this.z - z));
    return ["north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"][(Math.round(a / (Math.PI / 4)) + 8) % 8];
  }
}

// ---- What it looks like -------------------------------------------------------
const PIECES = 190;
export function tornado(scene, sky) {
  const twister = new Twister();
  const uniforms = {
    volume: billows,
    foot: { value: new T.Vector3() },
    seconds: { value: 0 },
    drop: { value: 0 },
    grip: { value: 0 },
    ending: { value: 0 },
    day: sky.uniforms.day,
    warm: sky.uniforms.warm,
    sunDir: sky.uniforms.sunDir,
    air: { value: new T.Color() },
    thick: { value: 0 },
  };
  // A card that always faces the viewer, with the storm marched inside it.
  const funnel = new T.Mesh(
    new T.PlaneGeometry(2, 1).translate(0, 0.5, 0),
    new T.ShaderMaterial({
      uniforms,
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      blending: T.CustomBlending,
      blendSrc: T.OneFactor,
      blendDst: T.OneMinusSrcAlphaFactor,
      vertexShader: `
        uniform vec3 foot;varying vec3 spot;
        void main(){
          vec2 away=normalize(cameraPosition.xz-foot.xz+1e-4);
          spot=foot+vec3(-away.y*position.x*190.,position.y*${(HEIGHT * 2.4).toFixed(1)},away.x*position.x*190.);
          gl_Position=projectionMatrix*viewMatrix*vec4(spot,1.);
        }`,
      fragmentShader: `
        uniform highp sampler3D volume;
        uniform vec3 foot,sunDir,air;
        uniform float seconds,drop,grip,ending,day,warm,thick;
        varying vec3 spot;
        const float H=${HEIGHT.toFixed(1)};
        // The column sways and leans, more so once it starts to die.
        vec2 axis(float h){
          float loose=1.+2.2*ending;
          return vec2(sin(h*3.1+seconds*.37),cos(h*2.6+seconds*.29))*h*(1.2-h)*30.*loose+vec2(34.,-20.)*h*h;
        }
        float width(float h){
          float tip=1.-1.33*drop;
          float r=(9.+17.*h+20.*h*h)*(1.-.62*ending*(1.-h))+88.*pow(h,6.);
          return r*smoothstep(tip-.03,tip+.3,h);
        }
        // x: cloud, y: dust from the ground.
        vec3 storm(vec3 p,out float edge){
          float h=p.y/H;
          vec2 o=p.xz-axis(h);
          float d=length(o),r=width(h);
          edge=d-max(r*1.25,46.*grip*(1.-smoothstep(.05,.17,h)));
          if(edge>max(4.,r*.35))return vec3(0.);
          // Everything turns together, wound up like a screw.
          float turn=seconds*2.3+h*7.-log(d+6.)*1.3,c=cos(turn),s=sin(turn);
          vec2 w=mat2(c,-s,s,c)*o;
          // Sampled on a slant, so the block's own layers never line up as rings.
          float lift=p.y/170.-seconds*.07,fine=p.y/64.-seconds*.16;
          vec4 a=texture(volume,vec3(w.x/92.+lift*.5,w.y/92.-lift*.37,lift*.8+(w.x+w.y)*.006)),
               b=texture(volume,vec3(w.x/31.+fine*.41,w.y/31.+fine*.53,fine*.75-(w.x-w.y)*.014));
          float rough=a.r*.6+b.g*.4;
          float q=d/max(r,.5)+(.52-rough)*1.15;
          float cloud=r>.4?smoothstep(1.12,.82,q)*(1.-smoothstep(.8,.99,h+.1*(a.g-.5))):0.;
          float skirt=length(vec2(d/(44.*(.35+.65*grip)),p.y/(17.+20.*a.r)))+(.5-rough)*1.3;
          float dust=grip*smoothstep(1.02,.5,skirt)*smoothstep(.2,.62,a.g*.5+b.r*.5);
          // z: ropes of darker cloud twisting up the column.
          return vec3(cloud,dust,smoothstep(.3,.68,a.r*.55+b.g*.45));
        }
        void main(){
          vec3 ray=normalize(spot-cameraPosition),eye=cameraPosition-foot;
          // Only the stretch of the ray inside the storm's own cylinder.
          float A=dot(ray.xz,ray.xz),B=dot(eye.xz,ray.xz),C=dot(eye.xz,eye.xz)-178.*178.,D=B*B-A*C;
          if(D<=0.)discard;
          float from=max(0.,(-B-sqrt(D))/A),to=(-B+sqrt(D))/A;
          if(ray.y>0.)to=min(to,(H-eye.y)/ray.y);
          else if(ray.y<0.)to=min(to,-eye.y/ray.y);
          // Uneven steps, different on every pixel, or the steps show up as rings.
          float jitter=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
          float t=from+2.*jitter;
          float through=1.,edge;vec3 light=vec3(0.);
          vec3 sun=normalize(vec3(sunDir.x,max(abs(sunDir.y),.25),sunDir.z));
          vec3 bright=mix(vec3(.1,.085,.075),mix(vec3(.62,.64,.62),vec3(.95,.5,.28),warm),day);
          vec3 dim=mix(vec3(.02,.022,.03),vec3(.095,.11,.115),day);
          vec3 soil=mix(vec3(.07,.055,.045),vec3(.31,.235,.165),day);
          for(int i=0;i<64;i++){
            if(t>to||through<.02)break;
            vec3 p=eye+ray*t;
            vec3 m=storm(p,edge);
            float density=m.x*.15+m.y*.075,stride=edge>0.?clamp(edge*.7,1.4,120.):2.7;
            if(density>.0008){
              // How much of the storm stands between here and the sun.
              vec2 side=p.xz-axis(p.y/H);
              float deep=1.-clamp((length(side+sun.xz*9.)-width(p.y/H)*.55)/(width(p.y/H)*.5+1.),0.,1.);
              float shade=exp(-(deep*1.3+.6*(1.-m.z)*m.x+m.y*.5));
              float facing=.5+.5*dot(normalize(side+1e-3),normalize(sun.xz));
              float h=p.y/H;
              vec3 cloud=(dim*(1.1-.35*h)+bright*(shade*.15+.16*facing*facing)*(1.-.62*smoothstep(.15,.8,h)))*mix(.36,1.25,m.z);
              vec3 dust=soil*(.22+.6*shade+.2*facing)*mix(.55,1.15,m.z);
              float w=1.-exp(-density*stride);
              light+=through*w*mix(cloud,dust,m.y*.075/density);
              through*=1.-w;
            }
            jitter=fract(jitter+.618034);
            t+=stride*(.8+.4*jitter);
          }
          float alpha=1.-through,far=length(spot-cameraPosition)*thick;
          if(alpha<.004)discard;
          float clear=exp(-far*far);
          gl_FragColor=vec4(light*clear+air*alpha*(1.-clear),alpha);
        }`,
    }),
  );
  funnel.frustumCulled = false;
  funnel.renderOrder = 600;
  scene.add(funnel);

  // Dust racing over the ground towards the foot of it, so the street fades
  // into the storm.
  const sheet = new T.Mesh(
    new T.CircleGeometry(74, 48).rotateX(-Math.PI / 2),
    new T.ShaderMaterial({
      uniforms,
      transparent: true,
      depthWrite: false,
      polygonOffset: true,
      polygonOffsetFactor: -2,
      polygonOffsetUnits: -2,
      vertexShader: `
        uniform vec3 foot;varying vec2 at;
        void main(){at=position.xz;gl_Position=projectionMatrix*viewMatrix*vec4(position+foot+vec3(0.,.09,0.),1.);}`,
      fragmentShader: `
        uniform highp sampler3D volume;uniform float seconds,grip,day;varying vec2 at;
        void main(){
          float d=length(at),turn=seconds*1.9-log(d+6.)*1.6,c=cos(turn),s=sin(turn);
          vec2 w=mat2(c,-s,s,c)*at;
          float puff=texture(volume,vec3(w/58.,seconds*.05)).r*.55+texture(volume,vec3(w/17.,seconds*.11)).g*.45;
          float near=1.-smoothstep(8.,74.,d);
          float alpha=grip*smoothstep(.75,.2,(1.-near)+(.5-puff)*.75)*.94;
          gl_FragColor=vec4(mix(vec3(.07,.055,.045),vec3(.31,.235,.165),day)*(.4+.5*puff),alpha);
        }`,
    }),
  );
  sheet.frustumCulled = false;
  sheet.renderOrder = 500;
  scene.add(sheet);

  // Planks, sheets and branches going round with it.
  const scraps = new T.InstancedMesh(new T.BoxGeometry(), new T.MeshLambertMaterial(), PIECES);
  scraps.frustumCulled = false;
  const spin = new T.Object3D(),
    tones = [0x5b4632, 0x7a6a55, 0x3c4a2c, 0x8d8f90, 0x2d2f31, 0x9a5a3c].map((c) => new T.Color(c));
  const pieces = Array.from({ length: PIECES }, (_, i) => {
    const f = (n) => Math.abs(Math.sin(i * 12.9898 + n * 78.233) * 43758.5453) % 1;
    scraps.setColorAt(i, tones[i % tones.length]);
    return { r: 9 + 40 * f(1) ** 1.6, rise: 3 + 9 * f(2), at: f(3), turn: f(4) * 6.28, top: 26 + 110 * f(5), w: 0.12 + 1.5 * f(6) ** 3, l: 0.3 + 2.4 * f(7) ** 2, tumble: 2 + 7 * f(8) };
  });
  scene.add(scraps);
  funnel.visible = scraps.visible = sheet.visible = false;

  return {
    twister,
    // Moves and draws it. Returns the stage it has just entered, if any.
    update(dt, seconds, on) {
      const stage = twister.update(dt, on);
      funnel.visible = twister.alive;
      scraps.visible = sheet.visible = twister.grip > 0.02;
      if (!funnel.visible) return stage;
      const { grip } = twister;
      uniforms.foot.value.set(twister.x, 0, twister.z);
      uniforms.seconds.value = twister.age;
      uniforms.drop.value = twister.drop * (1 - 0.55 * smooth(twister.ending, 0.45, 1));
      uniforms.grip.value = grip;
      uniforms.ending.value = twister.ending;
      uniforms.air.value.copy(scene.fog.color);
      uniforms.thick.value = scene.fog.density * 0.42;
      if (scraps.visible) {
        pieces.forEach((p, i) => {
          const way = (p.at * p.top + seconds * p.rise) % p.top,
            h = way / p.top,
            r = p.r * (0.75 + 0.6 * h),
            a = p.turn + (seconds * 46) / (r + 9);
          spin.position.set(twister.x + Math.cos(a) * r, 0.4 + way * grip, twister.z + Math.sin(a) * r);
          spin.rotation.set(seconds * p.tumble, a, seconds * p.tumble * 0.7);
          const size = grip * Math.min(1, 6 * h, 6 * (1 - h));
          spin.scale.set(p.w * size, 0.05 * size + 0.01, p.l * size);
          spin.updateMatrix();
          scraps.setMatrixAt(i, spin.matrix);
        });
        scraps.instanceMatrix.needsUpdate = true;
      }
      return stage;
    },
  };
}

// A freight train that never passes: deep rumble with a howl on top.
export function roar(ctx) {
  const buffer = ctx.createBuffer(1, ctx.sampleRate * 3, ctx.sampleRate),
    data = buffer.getChannelData(0);
  for (let i = 0; i < data.length; i++) data[i] = Math.random() * 2 - 1;
  const source = ctx.createBufferSource(),
    low = ctx.createBiquadFilter(),
    howl = ctx.createBiquadFilter(),
    rumble = ctx.createGain(),
    whistle = ctx.createGain(),
    out = ctx.createGain();
  source.buffer = buffer;
  source.loop = true;
  low.type = "lowpass";
  low.frequency.value = 130;
  howl.type = "bandpass";
  howl.Q.value = 5;
  rumble.gain.value = 1.5;
  whistle.gain.value = 0.22;
  out.gain.value = 0;
  source.connect(low).connect(rumble).connect(out);
  source.connect(howl).connect(whistle).connect(out);
  out.connect(ctx.destination);
  source.start();
  return (level) => {
    const t = ctx.currentTime;
    out.gain.setTargetAtTime(level * 0.5, t, 0.25);
    howl.frequency.setTargetAtTime(360 + 260 * level + 70 * Math.sin(t * 1.7) + 40 * Math.sin(t * 4.1), t, 0.15);
  };
}
