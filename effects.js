import {region} from "./world.js";
import {lampLight} from "./facade.js";
import * as T from "three";
import { stones, swell, wear, TILE } from "./asphalt.js";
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
  for (let i = 0; i < n * n; i++) {
    const x = i % n,
      y = Math.floor(i / n);
    const track = Math.pow(Math.sin(((x - 512) * Math.PI) / 160), 8);
    const dust = Math.random() - 0.5;
    const streak =
      Math.sin(x * 0.19) + Math.sin(x * 0.37) + Math.cos(x * 0.71 + y * 0.018);
    const value = 70 + 38 * dust + streak * 1.3 - track * 5 + (dust > .44 ? 17 : 0);
    data.set([value + 2, value, value - 2, 255], 4 * i);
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
    roughness: 0.82,
  });
  material.userData.vehicle = { value: new T.Vector4() };
  material.userData.reflection = { value: null };
  material.userData.beacon = { value: new T.Vector4(0, 0, 0, 0) };
  material.userData.project = { value: new T.Matrix4() };
  material.userData.rain = { value: 0 };
  material.userData.sun = { value: new T.Vector3() };
  material.userData.tint = { value: new T.Vector3(1, 1, 1) };
  const relief = { stoneMap: { value: stones() }, wearMap: { value: wear() }, swellMap: { value: swell() } };
  material.onBeforeCompile = (shader) => {
    Object.assign(shader.uniforms, relief);
    shader.uniforms.roadWidth = {value: material.map.repeat.x * 16};
    shader.uniforms.tailLight = material.userData.vehicle;
    shader.uniforms.beacon = material.userData.beacon;
    shader.uniforms.mirrorMap = material.userData.reflection;
    shader.uniforms.mirrorProjection = material.userData.project;
    shader.uniforms.rainAmount = material.userData.rain;
    shader.uniforms.sunRay = material.userData.sun;
    shader.uniforms.roadTint = material.userData.tint;
    shader.fragmentShader =
      "uniform vec4 tailLight,beacon; uniform sampler2D mirrorMap,stoneMap,wearMap,swellMap; uniform mat4 mirrorProjection; uniform float rainAmount; uniform vec3 roadTint,sunRay;\n" + lampLight +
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
    // A bridge is one long stretch between junctions.
    bool bridge=streetPos.x<-9.2&&streetPos.x>-230.8;
    if(bridge)offsetGrid.x=30.+mod(-streetPos.x,27.);
    float across=min(offsetGrid.x,offsetGrid.y), along=max(offsetGrid.x,offsetGrid.y);

    bool highway=streetPos.y<-.003;
    vec2 localRoad=mod(streetPos.xz+60.,120.)-60.;
    if(bridge)localRoad.x=1000.;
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
    vec2 ground=streetPos.xz;
    // Single stones only show close up. Further out they average away.
    vec2 bed=ground/${TILE.stones.toFixed(2)},bedX=dFdx(bed),bedY=dFdy(bed);
    float dist=length(vViewPosition),close=1.-smoothstep(7.,30.,dist);
    vec4 stone=vec4(.5,.5,.5,.48);
    if(dist<34.)stone=mix(stone,textureGrad(stoneMap,bed,bedX,bedY),1.-smoothstep(24.,34.,dist));
    vec4 coarse=texture2D(stoneMap,mat2(.8,.6,-.6,.8)*ground/7.9);
    vec4 worn=texture2D(wearMap,mat2(.94,.342,-.342,.94)*ground/${TILE.wear.toFixed(2)});
    vec4 lie=texture2D(swellMap,ground/${TILE.swell.toFixed(2)});
    float wheel=highway?mod(across-.8,3.6)-1.8:mod(across,4.2)-2.1;
    float rut=abs(abs(wheel)-.81),driven=smoothstep(7.,16.,along)*step(across,highway?12.:8.2);
    float tracks=(1.-smoothstep(.1,.5,rut))*driven;
    float tar=worn.g,crack=worn.r*(1.-tar);
    // Paint goes first from the tops of the stones and in the wheel tracks.
    float wear=clamp(1.04-close*.5*smoothstep(.62,.95,stone.a)-.2*smoothstep(0.,.5,lie.a)-.14*tracks-.6*crack,.3,1.);
    float paint=highway?0.:clamp(lane+curb+zebra+median+stopBar+marking,0.,1.)*fade*wear;
    // Black binder with grey, brown and blue stone showing through it.
    float bare=smoothstep(.18,.6,stone.a)*(.75+.25*tracks);
    vec3 grit=mix(vec3(.052,.05,.047),vec3(.172,.164,.152),stone.b*stone.b);
    grit=mix(grit,grit*vec3(1.16,.97,.78),step(.8,fract(stone.b*7.)));
    vec3 surface=mix(vec3(.03,.0305,.033),grit,bare);
    surface*=1.+.5*lie.a+.35*(coarse.a-.5);
    surface*=mix(1.,.84,tracks)*(1.-.3*worn.b);
    // Oil drips along the middle of every lane.
    surface*=1.-.2*driven*exp(-wheel*wheel*5.)*smoothstep(-.35,.5,lie.a);
    surface=mix(surface,vec3(.011,.011,.013),tar*.9);
    surface*=1.-.78*crack;
    // Dry tarmac bleaches in the sun. Rain turns it black again.
    surface*=mix(1.75,1.,rainAmount);
    // The joint between two passes of the paver.
    float joint=highway?0.:(1.-smoothstep(.012,.02+aa,abs(across-4.36)))*step(13.,along)*close;
    surface*=1.-.5*joint;
    diffuseColor.rgb=surface;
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
      float seam=max(repairSize.x-1.12,repairSize.y-2.7)+.05*lie.a;
      diffuseColor.rgb*=1.-.18*step(seam,0.)-.25*(1.-smoothstep(.013,.013+aa,abs(seam)));
    }
    diffuseColor.rgb=mix(diffuseColor.rgb,mix(vec3(.78),vec3(.98,.54,.075),${region==="us"?"median":"curb"}),paint*(.78+.22*stone.a));
    `,
      );
    // The slope of the ground under this pixel: crown, swells, wheel ruts and
    // stones. Everything the sun and the headlights do follows from it.
    shader.fragmentShader = shader.fragmentShader
      .replace(
        "#include <normal_fragment_maps>",
        `
      vec2 outward=highway?vec2(0.,sign(highwayOffset)):avenue?vec2(sign(localRoad.x),0.):vec2(0.,sign(localRoad.y));
      float groove=abs(wheel)-.81;
      float camber=-.035*smoothstep(0.,1.,across)*step(13.,along)+sign(wheel)*groove*.42*exp(-groove*groove*9.)*driven;
      vec2 broad=lie.xy+outward*camber;
      vec2 fine=(stone.rg*2.-1.)*.4*(1.-.45*paint)*(1.-.7*tar)+(coarse.rg*2.-1.)*.1;
      vec2 slope=broad+fine;
      vec3 level=normalize(vec3(-broad.x,1.,-broad.y));
      normal=normalize((viewMatrix*vec4(-slope.x,1.,-slope.y,0.)).xyz);
      roughnessFactor=clamp(roughnessFactor+.1*(1.-bare)-.16*tracks-.12*tar-.12*paint,.2,1.);`,
      )
      .replace(
        "#include <lights_fragment_end>",
        `#include <lights_fragment_end>
      // Stones throw their own little shadows, longer as the sun goes down.
      vec2 lean=sunRay.xz/max(sunRay.y,.14);
      float ahead=stone.a;
      if(dist<22.)ahead=textureGrad(stoneMap,bed+lean*${(0.0065 / TILE.stones).toFixed(6)},bedX,bedY).a;
      float lee=clamp((ahead-stone.a)*1.2-.12*length(lean),0.,1.)*smoothstep(0.,.06,sunRay.y);
      reflectedLight.directDiffuse*=1.-.8*lee;
      reflectedLight.directSpecular*=1.-lee;
      float hollow=mix(1.,.62+.38*smoothstep(0.,.5,stone.a),close);
      reflectedLight.indirectDiffuse*=hollow;reflectedLight.indirectSpecular*=hollow*hollow;`,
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
      // Water gathers in the dips and the ruts. A dry road hardly mirrors.
      float patches=-9.*lie.z+1.5*tracks+.5*lie.a;
      float pool=smoothstep(-.5,1.1,patches);
      // Tyres polish the stones in the wheel tracks, and bitumen always shines.
      float wetness=mix(.2+.16*tracks+.22*tar-.1*bare*close,.6+.4*pool,rainAmount);
      float curbShade=highway?1.:1.-.3*smoothstep(7.3,9.,across)*smoothstep(8.,11.,along);
      outgoingLight*=curbShade;
      if(!highway) outgoingLight+=lampGlow(streetPos)*(diffuseColor.rgb*6.+.03)*(1.-smoothstep(.05,.9,roadTint.r));
      float sunlight=mix(.08,1.,getShadowMask());
      vec4 projected=mirrorProjection*vec4(streetPos,1.);
      vec2 uv=projected.xy/projected.w*.5+.5;
      vec2 ripple=(level.xz*2.+worldN.xz*.12)*vec2(.022,.044);
      ripple.y+=.002*patches;
      uv+=ripple*(1.-.65*wetness);
      vec2 spread=vec2(.0012,.017)*(1.1-wetness);
      vec3 reflectedColor=.4*texture2D(mirrorMap,uv).rgb;
      reflectedColor+=.2*(texture2D(mirrorMap,uv+spread).rgb+texture2D(mirrorMap,uv-spread).rgb);
      reflectedColor+=.1*(texture2D(mirrorMap,uv+2.4*spread).rgb+texture2D(mirrorMap,uv-2.4*spread).rgb);
      float film=(.045+.69*horizon)*wetness*(1.-.64*paint)*smoothstep(.02,.14,uv.y);
      outgoingLight*=1.-.35*wetness*rainAmount-.1*wetness;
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
      // Low sun lies along the road as a broad sheen that breaks up on the stones.
      float sheen=pow(max(dot(reflect(eyeRay,normalize(mix(level,worldN,.45))),sunRay),0.),14.);
      outgoingLight+=roadTint*sunlight*(1.-.6*lee)*vec3(1.,.78,.5)*(
        sheen*(.02+.3*horizon)*(1.+bare)*(1.-.4*paint)+(.05+.74*wetness)*(pow(glare,95.)*.74+pow(glare,540.)*2.4));
      #include <opaque_fragment>
    `,
    );
  };
  return material;
}
