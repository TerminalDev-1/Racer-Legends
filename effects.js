import {region} from "./world.js";
import * as T from "three";
export function lights(car) {
  const tex = document.createElement("canvas");
  tex.width = tex.height = 128;
  const ctx = tex.getContext("2d"),
    gradient = ctx.createRadialGradient(64, 64, 0, 64, 64, 64);
  gradient.addColorStop(0, "#fff");
  gradient.addColorStop(0.23, "#ffffff91");
  gradient.addColorStop(1, "#ffffff00");
  ctx.fillStyle = gradient;
  ctx.fillRect(0, 0, 128, 128);
  const map = new T.CanvasTexture(tex);
  const brake = new T.SpriteMaterial({
    map,
    color: 0xff1022,
    depthWrite: false,
    blending: T.AdditiveBlending,
  });
  const nitro = new T.SpriteMaterial({
    map,
    color: 0x28beff,
    depthWrite: false,
    blending: T.AdditiveBlending,
  });
  for (let side of [-1, 1]) {
    let lamp = new T.Sprite(brake);
    lamp.position.set(0.64 * side, 0.66, 2.31);
    lamp.scale.set(1.3, 0.56, 1);
    car.add(lamp);
    for (let x of [0.596, 0.796]) {
      let jet = new T.Sprite(nitro);
      jet.position.set(x * side, 0.32, 2.42);
      jet.scale.set(0.46, 0.52, 1);
      car.add(jet);
    }
  }
  return (action) => {
    brake.opacity = action === "Brake" ? 1 : 0.19;
    nitro.opacity = action === "Boost" ? 1 : 0;
  };
}
export function asphalt() {
  const n = 1024;
  const data = new Uint8Array(n * n * 4);
  const grain = new Uint8Array(n * n * 4);
  for (let i = 0; i < n * n; i++) {
    const x = i % n,
      y = Math.floor(i / n);
    const track = Math.pow(Math.sin(((x - 512) * Math.PI) / 160), 8);
    const dust = Math.random() - 0.5;
    const streak =
      Math.sin(x * 0.19) + Math.sin(x * 0.37) + Math.cos(x * 0.71 + y * 0.018);
    const value = 72 + 26 * dust + streak * 1.6 - track * 7;
    data.set([value + 2, value, value - 2, 255], 4 * i);
    grain.set(
      [128 + dust * 35, 128 + (Math.random() - 0.5) * 33, 255, 255],
      4 * i,
    );
  }
  function texture(array) {
    const map = new T.DataTexture(array, n, n);
    map.wrapT = map.wrapS = T.RepeatWrapping;
    map.magFilter = T.LinearFilter;
    map.minFilter = T.LinearMipmapLinearFilter;
    map.generateMipmaps = true;
    map.anisotropy = 4;
    map.needsUpdate = true;
    return map;
  }
  const map = texture(data);
  map.colorSpace = T.SRGBColorSpace;
  const material = new T.MeshStandardMaterial({
    map,
    normalMap: texture(grain),
    normalScale: new T.Vector2(0.3, 0.3),
    roughness: 0.72,
    envMapIntensity: 0.18,
  });
  material.userData.vehicle = { value: new T.Vector4() };
  material.userData.reflection = { value: null };
  material.userData.beacon = { value: new T.Vector4(0, 0, 0, 0) };
  material.userData.project = { value: new T.Matrix4() };
  material.userData.rain = { value: 0 };
  material.userData.sun = { value: new T.Vector3() };
  material.userData.tint = { value: new T.Vector3(1, 1, 1) };
  material.onBeforeCompile = (shader) => {
    shader.uniforms.tailLight = material.userData.vehicle;
    shader.uniforms.beacon = material.userData.beacon;
    shader.uniforms.mirrorMap = material.userData.reflection;
    shader.uniforms.mirrorProjection = material.userData.project;
    shader.uniforms.rainAmount = material.userData.rain;
    shader.uniforms.sunRay = material.userData.sun;
    shader.uniforms.roadTint = material.userData.tint;
    shader.fragmentShader =
      "uniform vec4 tailLight,beacon; uniform sampler2D mirrorMap; uniform mat4 mirrorProjection; uniform float rainAmount; uniform vec3 roadTint,sunRay;\n" +
      shader.fragmentShader;
    shader.fragmentShader = shader.fragmentShader.replace(
      "#include <shadowmap_pars_fragment>",
      "#include <shadowmap_pars_fragment>\n#include <shadowmask_pars_fragment>",
    );
    shader.vertexShader =
      "varying vec3 streetPos;\n" +
      shader.vertexShader.replace(
        "#include <project_vertex>",
        "streetPos=(modelMatrix*vec4(transformed,1.)).xyz;\n#include <project_vertex>",
      );
    shader.fragmentShader =
      "varying vec3 streetPos;\n" +
      shader.fragmentShader.replace(
        "#include <color_fragment>",
        `
    #include <color_fragment>
    vec2 offsetGrid=abs(mod(streetPos.xz+60.,120.)-60.);
    float across=min(offsetGrid.x,offsetGrid.y), along=max(offsetGrid.x,offsetGrid.y);
    float aa=clamp(fwidth(across),.01,.35);
    float median=(1.-smoothstep(.055,.055+aa,abs(across-.16)))*step(13.,along);
    float lane=(1.-smoothstep(.065,.065+aa,abs(across-4.2)))*step(13.,along)*step(5.,mod(along,9.));
    float curb=(1.-smoothstep(.075,.075+aa,abs(across-8.45)))*step(9.,along);
    float zebra=step(9.5,along)*step(along,12.3)*step(across,8.)*step(.46,fract(across));
    float fade=1.-smoothstep(55.,160.,length(vViewPosition));
    float paint=clamp(lane+curb+zebra+median,0.,1.)*fade;
    diffuseColor.rgb=mix(diffuseColor.rgb,mix(vec3(.78),vec3(.98,.54,.075),${region==="us"?"median":"curb"}),paint*(.69+diffuseColor.r*3.));
    `,
      );
    // View-dependent sunset reflections with rougher, lighter stone between tire paths.
    shader.fragmentShader = shader.fragmentShader.replace(
      "#include <opaque_fragment>",
      `
      vec3 eyeRay=normalize((vec4(-vViewPosition,0.)*viewMatrix).xyz);
      vec3 worldN=normalize((vec4(normal,0.)*viewMatrix).xyz);
      vec3 bounce=reflect(eyeRay,worldN);
      float horizon=pow(1.-clamp(-eyeRay.y,0.,1.),4.);
      float glare=max(dot(bounce,sunRay),0.);
      vec2 coord=streetPos.xz;
      // Different aggregate scales vary roughness over the whole block.
      float wash=texture2D(map,coord*.0123).r;
      float patches=sin(.66*coord.x+.23*coord.y)+sin(.82*coord.y-.51*coord.x)+
        .56*sin(dot(coord,vec2(1.84,1.64)))+36.*(wash-.055);
      float pool=smoothstep(-.7,1.6,patches);
      float wetness=mix(.08+.16*pool,.64+.36*pool,rainAmount);
      float curbShade=1.-.55*smoothstep(6.7,9.,across)*smoothstep(8.,11.,along);
      float wheelTracks=pow(.5+.5*cos((across-1.22)*3.14159),3.);
      outgoingLight*=curbShade*(1.-.19*wheelTracks*(1.-paint));
      float pools=length(vec2(abs(offsetGrid.x-7.6),mod(streetPos.z,40.)-20.));
      pools=min(pools,length(vec2(abs(offsetGrid.y-7.6),mod(streetPos.x,40.)-20.)));
      outgoingLight+=vec3(1.,.66,.36)*exp(-.035*pools*pools)*(.089+paint*.38)*(1.-smoothstep(.05,.9,roadTint.r));
      float sunlight=mix(.08,1.,getShadowMask());
      vec4 projected=mirrorProjection*vec4(streetPos,1.);
      vec2 uv=projected.xy/projected.w*.5+.5;
      vec2 ripple=worldN.xz*vec2(.022,.044);
      ripple.y+=.002*patches;
      uv+=ripple*(1.-.65*wetness);
      vec2 spread=vec2(.001,.013)*(1.1-wetness);
      vec3 reflectedColor=.4*texture2D(mirrorMap,uv).rgb;
      reflectedColor+=.2*(texture2D(mirrorMap,uv+spread).rgb+texture2D(mirrorMap,uv-spread).rgb);
      reflectedColor+=.1*(texture2D(mirrorMap,uv+2.4*spread).rgb+texture2D(mirrorMap,uv-2.4*spread).rgb);
      float film=(.045+.69*horizon)*wetness*(1.-.64*paint)*smoothstep(.02,.14,uv.y);
      outgoingLight*=1.-.35*wetness;
      outgoingLight=mix(outgoingLight,reflectedColor,film);
      vec2 rel=streetPos.xz-tailLight.xy;
      vec2 back=vec2(sin(tailLight.z),cos(tailLight.z));
      float rear=dot(rel,back)-2.21;
      float lateral=abs(dot(rel,vec2(back.y,-back.x)));
      float spill=exp(-3.4*abs(lateral-.63)-1.15*abs(rear-.35));
      float streak=exp(-7.*abs(lateral-.68-.06*rear+.043*patches)-.55*abs(rear-1.2));
      outgoingLight+=vec3(1.,.012,.006)*tailLight.w*smoothstep(.0,.38,rear)*
        (.17*spill+wetness*.63*streak)*(.95-.75*smoothstep(.12,.89,roadTint.r));
      // Red and blue sweep the street around the nearest cruiser.
      if(beacon.w>.01){
        vec2 toward=streetPos.xz-beacon.xy;float reach=length(toward);
        float turn=atan(toward.y,toward.x);
        float red=pow(max(0.,cos(turn-beacon.z*5.2)),5.),blue=pow(max(0.,cos(turn-beacon.z*5.2+3.1416)),5.);
        outgoingLight+=(vec3(1.,.02,.05)*red+vec3(.04,.16,1.)*blue)*beacon.w*(.2+.8*wetness)*exp(-reach*.11)*(1.-.72*smoothstep(.12,.89,roadTint.r));
      }
      outgoingLight+=roadTint*sunlight*(.13+.74*wetness)*vec3(1.,.67,.36)*(pow(glare,95.)*.74+pow(glare,540.)*2.4);
      #include <opaque_fragment>
    `,
    );
  };
  return material;
}
