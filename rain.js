import * as T from "three";

// Falling rain and the splashes it makes. Where every drop is at a moment is
// worked out on the graphics card, so a downpour costs the game nothing.
const DROPS = 9000,
  SPLASHES = 1500,
  BOX = [34, 17, 34];
const quad = (count, shape) => {
  const g = new T.InstancedBufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(shape, 3));
  g.setIndex([0, 1, 2, 2, 1, 3]);
  const seeds = new Float32Array(count * 4);
  for (let i = 0; i < seeds.length; i++) seeds[i] = Math.random();
  g.setAttribute("seed", new T.InstancedBufferAttribute(seeds, 4));
  return g;
};
export function rainfall(scene) {
  const uniforms = {
    time: { value: 0 },
    amount: { value: 0 },
    wind: { value: new T.Vector2() },
    light: { value: new T.Color() },
    hole: { value: 2.6 },
    eye: { value: new T.Vector3() },
  };
  const falling = new T.Mesh(
    quad(DROPS, [-1, 0, 0, 1, 0, 0, -1, 1, 0, 1, 1, 0]),
    new T.ShaderMaterial({
      uniforms,
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      vertexShader: `
        attribute vec4 seed;uniform float time,amount,hole;uniform vec2 wind;uniform vec3 eye;centroid varying vec3 at;
        const vec3 box=vec3(${BOX.map((v) => v.toFixed(1)).join()});
        void main(){
          float fast=17.+5.*seed.w;
          vec3 fall=vec3(wind.x,-fast,wind.y);
          // Every drop stays in a box that moves along with the eye.
          vec3 p=seed.xyz*box+fall*time;
          p=mod(p-eye,box)-box*vec3(.5,.3,.5);
          vec3 along=normalize(fall)*(.34+.3*seed.w);
          vec3 tip=p+eye-along*position.y;
          vec3 wide=normalize(cross(along,p+1e-4));
          float far=length(p);
          // A drop is a few millimetres wide, but never thinner than a pixel.
          tip+=wide*position.x*max(.0022,far*.00052);
          at=vec3(position.x,position.y,(1.-smoothstep(9.,17.,far))*smoothstep(hole*.7,hole,length(p.xz)));
          gl_Position=projectionMatrix*viewMatrix*vec4(tip,1.);
          if(fract(seed.w*91.7)>amount)gl_Position=vec4(2.,2.,2.,1.);
        }`,
      fragmentShader: `
        uniform vec3 light;centroid varying vec3 at;
        // A drop is thinner than a pixel, so a sample can lie outside it. Without
        // the limit its opacity goes below zero there, and the drop is black.
        void main(){gl_FragColor=vec4(light,.34*at.z*max(0.,1.-at.x*at.x)*smoothstep(1.,.5,at.y)*smoothstep(0.,.1,at.y));}`,
    }),
  );
  // Little crowns of water, over in a fifth of a second.
  const hitting = new T.Mesh(
    quad(SPLASHES, [-1, 0, 0, 1, 0, 0, -1, 1, 0, 1, 1, 0]),
    new T.ShaderMaterial({
      uniforms,
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      vertexShader: `
        attribute vec4 seed;uniform float time,amount;uniform vec3 eye;varying vec3 at;
        float hash(vec2 p){return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453);}
        void main(){
          float beat=time*(2.6+seed.w)+seed.z*7.,turn=floor(beat),age=fract(beat)*2.2;
          vec2 spot=vec2(hash(vec2(turn,seed.x)),hash(vec2(turn+3.,seed.y)))*26.;
          spot=mod(spot-eye.xz,26.)-13.+eye.xz;
          vec3 p=vec3(spot.x,.03,spot.y);
          vec3 toward=normalize(eye-p);vec3 wide=normalize(vec3(toward.z,0.,-toward.x));
          float size=.026+.03*seed.w;
          p+=wide*position.x*size*(.5+age)+vec3(0.,position.y*size*1.5,0.);
          at=vec3(position.x,position.y,age);
          gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);
          if(age>1.||fract(seed.w*37.1)>amount)gl_Position=vec4(2.,2.,2.,1.);
        }`,
      fragmentShader: `
        uniform vec3 light;varying vec3 at;
        void main(){
          float x=at.x,y=at.y,t=at.z;
          float arch=(1.-x*x*.8)*(.25+.75*sin(t*3.1416))*(.45+.55*abs(sin(x*9.)));
          float edge=smoothstep(.22,.0,abs(y-arch))+.35*step(y,arch);
          gl_FragColor=vec4(light,edge*.5*(1.-t)*(1.-smoothstep(.7,1.,abs(x))));
        }`,
    }),
  );
  for (const m of [falling, hitting]) {
    m.frustumCulled = false;
    m.visible = false;
    m.renderOrder = 600;
    m.userData.noReflection = true;
    scene.add(m);
  }
  return {
    // `light` is the colour of the sky near the ground.
    update(time, climate, light, gale) {
      const { rain, storm } = climate;
      uniforms.time.value = time % 1000;
      uniforms.amount.value = rain * (0.55 + 0.45 * storm);
      uniforms.wind.value.set(1.2 + 6.5 * gale, 0.5 + 2.6 * gale);
      uniforms.light.value.copy(light).multiplyScalar(1.5).addScalar(0.03 + climate.flash * 0.9);
      falling.visible = hitting.visible = rain > 0.015;
    },
    // Nothing falls right next to the eye while that is inside a car.
    follow(camera, inside) {
      uniforms.eye.value.copy(camera);
      uniforms.hole.value = inside ? 2.6 : 0.5;
    },
  };
}
