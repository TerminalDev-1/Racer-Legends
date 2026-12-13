import {region} from "./world.js";
import {lampLight} from "./facade.js";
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
    const value = 70 + 38 * dust + streak * 1.3 - track * 5 + (dust > .44 ? 17 : 0);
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
    shader.uniforms.roadWidth = {value: material.map.repeat.x * 16};
    shader.uniforms.tailLight = material.userData.vehicle;
    shader.uniforms.beacon = material.userData.beacon;
    shader.uniforms.mirrorMap = material.userData.reflection;
    shader.uniforms.mirrorProjection = material.userData.project;
    shader.uniforms.rainAmount = material.userData.rain;
    shader.uniforms.sunRay = material.userData.sun;
    shader.uniforms.roadTint = material.userData.tint;
    shader.fragmentShader =
      "uniform vec4 tailLight,beacon; uniform sampler2D mirrorMap; uniform mat4 mirrorProjection; uniform float rainAmount; uniform vec3 roadTint,sunRay;\n" + lampLight +
      shader.fragmentShader;
    shader.fragmentShader = shader.fragmentShader.replace(
      "#include <shadowmap_pars_fragment>",
      "#include <shadowmap_pars_fragment>\n#include <shadowmask_pars_fragment>",
    );
    shader.vertexShader =
      "uniform float roadWidth; varying float highwayOffset; varying vec3 streetPos;\n" +
      shader.vertexShader.replace(
        "#include <project_vertex>",
        "highwayOffset=uv.x*roadWidth; streetPos=(modelMatrix*vec4(transformed,1.)).xyz;\n#include <project_vertex>",
      );
    shader.fragmentShader =
      "varying float highwayOffset; varying vec3 streetPos;\n" +
      shader.fragmentShader.replace(
        "#include <color_fragment>",
        `
    #include <color_fragment>
    vec2 offsetGrid=abs(mod(streetPos.xz+60.,120.)-60.);
    float across=min(offsetGrid.x,offsetGrid.y), along=max(offsetGrid.x,offsetGrid.y);

    bool highway=streetPos.y<-.003;
    vec2 localRoad=mod(streetPos.xz+60.,120.)-60.;
    bool avenue=offsetGrid.x<offsetGrid.y;
    float side=avenue?localRoad.x:-localRoad.y;
    float advance=avenue?localRoad.y:localRoad.x;
    float approach=advance*sign(side)*${region==="us"?"1.":"-1."};
    if(highway){
      across=abs(highwayOffset);
      along=60.;
    }
    float aa=clamp(fwidth(across),.01,.35);
    float median=(1.-smoothstep(.055,.055+aa,abs(across-.16)))*step(13.,along);
    float lane=(1.-smoothstep(.065,.065+aa,abs(across-4.2)))*step(13.,along)*step(5.,mod(along,9.));
    float curb=(1.-smoothstep(.075,.075+aa,abs(across-8.45)))*step(9.,along);
    float zebra=step(9.5,along)*step(along,12.3)*step(across,8.)*step(.46,fract(across));
    float fade=1.-smoothstep(55.,160.,length(vViewPosition));
    if (${region==="uk"?"true":"false"}) curb+=(1.-smoothstep(.055,.055+aa,abs(across-8.17)))*step(9.,along);
    float stopBar=(1.-smoothstep(.17,.17+aa,abs(approach-13.2)))*step(.22,across)*step(across,8.);
    // Approach arrows face the local traffic direction on both street axes.
    // Stretched along the lane, so a driver sees them in proportion.
    float ax=abs(mod(across,4.2)-2.1), ay=approach-24.;
    float arrow=min(max(ax-.075,abs(ay-.65)-2.35),max((ax-(ay+3.)*.21)*.98,ay+1.1-ax*.45));
    float marking=(1.-smoothstep(0.,aa,arrow))*step(across,8.);
    float aggregate=texture2D(map,streetPos.xz*.37).r;
    float repair=texture2D(map,streetPos.xz*.018).r;
    float wear=clamp(.92+3.2*(aggregate-.06)+2.4*(repair-.06),.44,1.);
    float paint=highway?0.:clamp(lane+curb+zebra+median+stopBar+marking,0.,1.)*fade*wear;
    diffuseColor.rgb*=.82+aggregate*2.4+repair;
    if(!highway){
      float closeUp=1.-smoothstep(19.,48.,length(vViewPosition));
      vec2 lid=vec2(side-3.27,advance-34.);
      float radius=length(lid);
      float metal=step(radius,.46)*closeUp;
      float ribs=step(.5,fract((lid.x+lid.y)*13.))*step(radius,.35);
      diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.021+.029*ribs+.08*step(.38,radius)*step(radius,.41)),metal);
      float drain=step(abs(across-8.77),.17)*step(abs(mod(along,28.)-16.),.48);
      diffuseColor.rgb*=1.-drain*closeUp*(.38+.54*step(.42,fract(along*9.)));
      vec2 repairSize=abs(vec2(side+5.65,advance+41.));
      float seam=max(repairSize.x-1.12,repairSize.y-2.7)+.13*(repair-.06);
      diffuseColor.rgb*=1.-.18*step(seam,0.)-.25*(1.-smoothstep(.013,.013+aa,abs(seam)));
    }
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
      float curbShade=highway?1.:1.-.55*smoothstep(6.7,9.,across)*smoothstep(8.,11.,along);
      float wheelOffset=highway?mod(across-.8,3.6)-1.8:mod(across,4.2)-2.1;
      float wheelTracks=(1.-smoothstep(.04,.54,abs(abs(wheelOffset)-.81)))*smoothstep(7.,16.,along);
      outgoingLight*=curbShade*(1.-.19*wheelTracks*(1.-paint));
      if(!highway) outgoingLight+=lampGlow(streetPos)*(diffuseColor.rgb*6.+.03)*(1.-smoothstep(.05,.9,roadTint.r));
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
