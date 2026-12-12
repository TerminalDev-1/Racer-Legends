import {terminalFloor} from "./travel.js";
import { region, world, laneSign } from "./world.js";
import { board, countryside } from "./countryside.js";
import { HOME, JEWELER, shopStyle } from "./career.js";
import { crown as makeCrown, palm as makePalm } from "./greenery.js";
import { garage, limits, signs, skyline } from "./landmarks.js";
import * as T from "three";
import { block, east, north, south, places, parkAt, inside } from "./navigation.js";

// Project metre-sized bays on each wall, independent of the tower dimensions.
function facade(phase, sunDir) {
  const mat = new T.MeshStandardMaterial({
    roughness: 0.55,
    envMapIntensity: 0.28,
  });
  mat.onBeforeCompile = (s) => {
    s.uniforms.phase = phase;
    s.uniforms.sunDir = sunDir;
    s.vertexShader =
      "varying vec3 world;\n" +
      s.vertexShader.replace(
        "#include <project_vertex>",
        `
 world=(modelMatrix*instanceMatrix*vec4(transformed,1.)).xyz;
 #include <project_vertex>`,
      );
    s.fragmentShader =
      `varying vec3 world;
 uniform float phase;uniform vec3 sunDir;
 float randCell(vec2 p){vec3 q=fract(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
 ` +
      s.fragmentShader.replace(
        "#include <opaque_fragment>",
        `
 vec3 N=normalize((vec4(normal,0.)*viewMatrix).xyz);
 vec3 R=reflect(normalize(world-cameraPosition),N);
 vec2 bay=vec2(abs(N.x)>.5?world.z:world.x,world.y)/vec2(2.32,3.45);
 vec2 cell=floor(bay);
 vec2 edge=abs(fract(bay)-.5);
 float seed=randCell(cell+floor(dot(world,N))*7.);
 float style=randCell(vec2(floor(dot(world,N)+.5),12.));
 vec2 frame=vec2(.46-.09*style,.42-.14*style);
 if(world.y<3.45)frame=vec2(.475,.45);
 vec2 windowMask=1.-smoothstep(frame-fwidth(bay),frame+fwidth(bay),edge);
 float pane=windowMask.x*windowMask.y*(1.-abs(N.y));
 // Trace reflected rays to a second row of buildings across the street.
 float facing=max(.08,dot(R,N));
 vec3 hit=world+R*(33./facing);
 vec2 opposite=vec2(abs(N.x)>.5?hit.z:hit.x,hit.y);
 float height=8.+42.*randCell(vec2(floor(opposite.x/27.),style));
 float skyline=smoothstep(height-.25,height+.25,hit.y);
 vec2 reflectedBay=opposite/vec2(2.4,3.5);
 vec2 mask=abs(fract(reflectedBay)-.5);
 float reflection=(1.-smoothstep(.34,.41,max(mask.x,mask.y)))*(1.-smoothstep(.08,.75,length(fwidth(reflectedBay))));
 float fresnel=pow(1.-clamp(facing,0.,1.),4.);
 float daylight=smoothstep(-.95,.8,phase);
 vec3 skyColor=mix(vec3(.025,.047,.1),vec3(.34,.56,.8),daylight);skyColor=mix(skyColor,vec3(.94,.48,.27),(1.-smoothstep(0.,.7,abs(phase)))*(1.-smoothstep(.0,.63,R.y)));
 vec3 oppositeGlass=mix(vec3(.15,.145,.14),vec3(.042,.068,.091),reflection)*(.58+.35*style);

 oppositeGlass=mix(oppositeGlass*.09+reflection*step(.74,randCell(floor(reflectedBay)))*vec3(.16,.11,.055),oppositeGlass,daylight);
 vec3 glass=mix(oppositeGlass,skyColor,skyline)*(.44+seed*.22+fresnel*.32);
 float blinds=step(.55,seed)*smoothstep(.45,.49,fract(bay.y*15.))*step(.52,fract(bay.y));
 glass+=vec3(.043,.036,.026)*blinds*(1.-fresnel)*(1.-smoothstep(.01,.08,fwidth(bay.y)));
 glass+=vec3(1.,.63,.32)*pow(max(dot(R,sunDir),0.),140.)*step(0.,phase);
 float lit=smoothstep(.51+.49*daylight,.56+.49*daylight,seed);
 // Interior surfaces sit behind the glass. The apparent position of
 // partitions, shelving and ceiling lights moves with the viewing angle.
 vec3 eye=normalize(world-cameraPosition);
 vec2 parallax=vec2(abs(N.x)>.5?eye.z:eye.x,eye.y)/max(.22,facing);
 vec2 inside=fract(bay+parallax*vec2(.44,.29));
 float shade=1.-smoothstep(.37,.49,abs(inside.x-.5));
 float ceiling=smoothstep(.72,.78,inside.y);
 float lightStrip=1.-smoothstep(.018,.045,abs(inside.y-.83));
 float shop=1.-step(3.45,world.y);
 float furniture=step(.20,inside.y)*step(inside.y,.39)*step(.24,inside.x);
 float brightness=(.14+.36*seed)*(.52+.48*shade)*(1.-.56*furniture)+ceiling*.09;
 brightness+=1.8*lightStrip*shade;
 vec3 indoor=mix(vec3(.62,.78,1.),vec3(1.,.59,.26),smoothstep(.19,.69,style+.18*seed));
 glass+=indoor*brightness*mix(lit,(.52+.4*lit)*(1.-.66*daylight),shop)*(1.-.55*fresnel);
 float crossBar=1.-smoothstep(.009,.017,abs(fract(bay.y)-.76));
 float upright=1.-smoothstep(.005,.018,abs(fract(bay.x)-.5));
 glass*=1.-.69*max(crossBar,upright*step(.55,style));
 glass*=.8+.2*smoothstep(0.,.043,frame.x-edge.x);
 glass*=.68+.32*smoothstep(.0,.16,frame.y-edge.y);
 // Stone relief, sill shadows, fluted metal spandrels and vertical dirt.
 float rib=1.-smoothstep(.008,.042,.5-edge.x);
 float sill=smoothstep(.42,.46,edge.y);
 float wear=randCell(floor(vec2(bay.x*24.,bay.y*.31)));
 outgoingLight*=.86+.13*wear-.21*rib-.15*sill;
 // Warm façades are laid brick, the rest are cast panels with form joints.
 float near=1.-smoothstep(18.,60.,length(world-cameraPosition));
 vec2 wallUV=vec2(abs(N.x)>.5?world.z:world.x,world.y);
 if(diffuseColor.r>diffuseColor.b*1.3){
  vec2 bricks=wallUV*vec2(4.2,12.5);bricks.x+=.5*step(1.,mod(bricks.y,2.));
  vec2 joint=abs(fract(bricks)-.5);
  float mortar=max(smoothstep(.43,.48,joint.y),smoothstep(.46,.49,joint.x));
  outgoingLight*=1.+near*((randCell(floor(bricks))-.5)*.34-.3*mortar);
 }else{
  vec2 form=abs(fract(wallUV/vec2(1.16,1.725))-.5);
  outgoingLight*=1.-near*.2*smoothstep(.482,.495,max(form.x,form.y));
 }
 outgoingLight+=vec3(.14,.16,.17)*rib*daylight*step(.5,fract(bay.x));
 float baseShade=.48+.52*smoothstep(0.,2.4,world.y);
 outgoingLight*=baseShade*(.65+.35*smoothstep(0.,1.2,abs(world.y-3.45)));
 outgoingLight=mix(outgoingLight*(.7+.3*smoothstep(.0,.09,abs(fract(bay.y)-.5))),glass,pane);
 #include <opaque_fragment>`,
      );
  };
  return mat;
}
export function city(scene, pavement, phase, sunDir, clock) {
  let seed = {uk:37,pk:89,in:54,us:173}[region];
  const random = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  const street = new T.Mesh(
    new T.PlaneGeometry(east + 20, south - north + 20),
    pavement,
  );
  street.rotation.x = -Math.PI / 2;
  street.position.set(east / 2, 0, (south + north) / 2);
  pavement.map.repeat.set((east + 20) / 16, (south - north + 20) / 16);
  pavement.normalMap.repeat.copy(pavement.map.repeat);
  street.receiveShadow = true;
  scene.add(street);
  const walls = facade(phase, sunDir),
    stone = new T.MeshLambertMaterial(),
    bulb = new T.MeshBasicMaterial(),
    cube = new T.BoxGeometry(),
    canopy = makeCrown(random, clock),
    palms = makePalm(random, clock),
    leaves = new Set([canopy.material, palms.material]),
    round = new T.CylinderGeometry(0.5, 0.5, 1, 14);
  stone.onBeforeCompile = (s) => {
    s.vertexShader =
      "varying vec3 world;\n" +
      s.vertexShader.replace(
        "#include <project_vertex>",
        `
 world=(modelMatrix*instanceMatrix*vec4(transformed,1.)).xyz;
 #include <project_vertex>`,
      );
    s.fragmentShader =
      "varying vec3 world;\n" +
      s.fragmentShader.replace(
        "#include <color_fragment>",
        `
 #include <color_fragment>
 if(world.y<.17){
 vec2 seam=abs(fract(world.xz*.5)-.5);
 float joint=smoothstep(.485,.5,max(seam.x,seam.y));
 float grit=fract(sin(dot(floor(world.xz*42.),vec2(27.1,83.3)))*2453.);
 diffuseColor.rgb*=.84+.17*grit-joint*.32;
 }`,
      );
  };
  const shops = [];
  const chunks = [],
    obstacles = [],
    dummy = new T.Object3D();
  const palette = [0xa89985, 0x7b868f, 0xaaa698, 0x465667, 0xb48368, 0x687b85];
  function group(x, z) {
    const root = new T.Group();
    root.position.set(x, 0, z);
    scene.add(root);
    chunks.push(root);
    const batches = new Map();
    function box(color, u, y, v, w, h, l, m = stone, geo = cube, rotation = 0) {
      const key = m.uuid + geo.uuid;
      if (!batches.has(key)) batches.set(key, { m, geo, items: [] });
      batches.get(key).items.push({ color, u, y, v, w, h, l, rotation });
    }
    function tree(u, v) {
      const height = 3.1 + random() * 1.9;
      box(0x5d4a3b, u, height / 2, v, 0.26, height, 0.26, stone, round);
      box(0x393d39, u, 0.125, v, 1.64, 0.035, 1.64);
      box(0x443a2b, u, 0.147, v, 1.29, 0.03, 1.29);
      const spread = 5 + random() * 1.7;
      box(
        [0xffffff, 0xe6f0cf, 0xfff0d2, 0xd5e6c6][Math.floor(random() * 4)],
        u,
        height + spread * 0.33,
        v,
        spread,
        spread * (0.92 + random() * 0.2),
        spread,
        canopy.material,
        canopy.geometry,
        random() * 6.28,
      );
    }
    function palmTree(u, v) {
      const height = 7.4 + random() * 3.4,
        turn = random() * 6.28,
        lean = 0.55;
      box(0x393d39, u, 0.125, v, 1.5, 0.035, 1.5);
      box(0x443a2b, u, 0.147, v, 1.2, 0.03, 1.2);
      box(0x9a8468, u, 0, v, 1, height, 1, stone, palms.trunk, turn);
      const size = 3.5 + random() * 0.8;
      box(
        random() > 0.5 ? 0xffffff : 0xeaf2d2,
        u + lean * Math.cos(turn),
        height - 0.05,
        v - lean * Math.sin(turn),
        size,
        size,
        size,
        palms.material,
        palms.geometry,
        random() * 6.28,
      );
    }
    // Planters, bins, hydrants and post boxes between the trees.
    function furniture(side, k) {
      const u = side * 49.1;
      if (k === 0) {
        box(0x2c3a35, u, 0.52, 14, 0.5, 0.84, 0.5, stone, round);
        box(0x11181a, u, 0.97, 14, 0.56, 0.08, 0.56, stone, round);
        if(region==="uk"){
          box(0xb81520,u,.78,-15,.64,1.34,.64,stone,round);
          box(0xb81520,u,1.49,-15,.75,.12,.75,stone,round);
          box(0x171e25,u,.23,-15,.67,.29,.67,stone,round);
          box(0x151821,u+side*.32,1.21,-15,.04,.09,.36);
          box(0xffefdb,u+side*.32,.93,-15,.04,.26,.21);
          return;
        }
        box(0xb3261c, u + side * 0.5, 0.4, -15, 0.24, 0.6, 0.24, stone, round);
        box(0xb3261c, u + side * 0.5, 0.74, -15, 0.17, 0.12, 0.17, stone, round);
        box(0xd8d2c2, u + side * 0.5, 0.5, -15, 0.42, 0.1, 0.11);
        return;
      }
      for (const v of [k - 5.6, k - 3.4]) {
        box(0xa9a297, side * 47.6, 0.36, v, 0.86, 0.5, 1.7);
        box(0x3a2c20, side * 47.6, 0.62, v, 0.74, 0.03, 1.58);
        for (const j of [-0.5, 0, 0.5])
          box(0xf4ffe0, side * 47.6, 0.9, v + j, 1.0, 0.95, 1.0, canopy.material, canopy.geometry, random() * 6);
      }
    }
    function lamp(u, v, side) {
      box(0x354049, u, 3.6, v, 0.135, 7.2, 0.135);
      box(0x384454, u + side * 1.25, 7.22, v, 2.65, 0.13, 0.24);
      box(0xffefc5, u + side * 2.25, 7.12, v, 1, 0.09, 0.33, bulb);
    }
    function finish() {
      for (const { m, geo, items } of batches.values()) {
        const mesh = new T.InstancedMesh(geo, m, items.length);
        items.forEach(({ color, u, y, v, w, h, l, rotation }, i) => {
          dummy.position.set(u, y, v);
          dummy.rotation.y = rotation;
          dummy.scale.set(w, h, l);
          dummy.updateMatrix();
          mesh.setMatrixAt(i, dummy.matrix);
          mesh.setColorAt(i, new T.Color(color));
        });
        mesh.castShadow = mesh.receiveShadow = m !== bulb;
        mesh.userData.detail = m !== walls;
        mesh.userData.small = leaves.has(m);
        root.add(mesh);
      }
    }
    return { box, tree, palmTree, furniture, lamp, finish };
  }
  countryside(scene,group,random);
  skyline(scene,group,round,region,board);
  if(region!=="in") {
    for(let z=north+60;z<south;z+=120){
      const bank=group(-180,z);
      bank.box(0x798951,-70,-1,0,165,2,120);
      for(let j=-55;j<60;j+=12)bank.tree(-1+random()*7,j);
      for(let j=-40;j<60;j+=40)bank.box(world.stone,-39,6,j,30,12+random()*15,35,walls);
      bank.finish();
    }
  }
  board(scene,world.city+"    •    "+world.country,120+laneSign*5.5,5.7,12,9,1.25,0,"#163f39");
  const welcome=group(120,12);
  welcome.box(0x374141,laneSign*10,2.85,0,.18,5.7,.18);
  welcome.box(0x374141,laneSign*5.5,5.7,-.18,9,.18,.18);
  welcome.finish();
  for (let z = north + 60; z < south; z += block) {
    const coast = group(0, z);
    // Timber landings and moored sailboats on either side of the marina.
    if (
      Math.abs(z - places.Marina.z) === 60 ||
      z === places["North Pier"].z + 60
    ) {
      const pier = z === places["North Pier"].z + 60;
      const length = pier ? 92 : 46;
      const end = -15 - length;
      coast.box(0x816552, -15 - length / 2, -0.18, -39, length, 0.45, 5);
      for (let i = -17; i > end; i -= 5)
        for (let side of [-1, 1]) {
          coast.box(0x584739, i, -0.32, -39 + side * 2.23, 0.25, 2.6, 0.25);
          coast.box(0xf1ead3, i, 1, -39 + side * 2.23, 0.29, 0.13, 0.29);
        }
      if (pier) {
        coast.box(0xb1b9bc, end, 1.5, -39, 7, 3.2, 6);
        coast.box(0x426273, end, 3.25, -39, 8, 0.45, 7);
        coast.box(0x26495c, end + 3.55, 1.7, -39, 0.2, 1.2, 5.8);
      } else
        for (let i = -24; i > end; i -= 10) {
          for (let side of [-1, 1]) {
            const v = -39 + side * 10;
            coast.box(0x1c3043, i, -1, v, 3, 0.65, 10);
            coast.box(0xe3e5e4, i, -0.53, v, 3.3, 0.45, 11);
            coast.box(0xd4d9d6, i, 0.03, v, 2.4, 0.7, 4.1);
            coast.box(0x243d4a, i, 0.28, v, 2.45, 0.28, 3.5);
            coast.box(0xa9b6b7, i, 5.4, v, 0.09, 11, 0.09);
            coast.box(0xe5ded5, i, 2.1, v + 1.9, 0.2, 0.2, 4);
          }
        }
    }
    coast.box(0xa5998a, -12, 0.025, 0, 6, 0.14, 120);
    for (let j = -60; j < 60; j += 4)
      coast.box(0x444951, -14.6, 0.6, j, 0.09, 1.2, 0.09);
    for (let y of [0.45, 0.8, 1.2])
      coast.box(0x535766, -14.6, y, 0, 0.09, 0.07, 120);
    for (let j = -40; j <= 40; j += 40) {
      coast.lamp(-9.6, j, 1);
      (region==="in"?coast.palmTree:coast.tree)(-13, j + 8);
      (region==="in"?coast.palmTree:coast.tree)(-13, j - 12);
    }
    coast.finish();
    for (let x = 60; x < east; x += block) {
      const { box, tree, palmTree, furniture, lamp, finish } = group(x, z);
      const workshop = x === 180 && z === -60;
      const park = parkAt(x,z);
      box(0x958d83, 0, 0.01, 0, 102, 0.2, 102);
      for (let side of [-1, 1]) {
        for (let k = -40; k <= 40; k += 40) {
          // Cross-street lamps face into the avenue.
          box(0x354049, k, 3.6, side * 50, 0.135, 7.2, 0.135);
          box(0x384454, k, 7.22, side * 51.25, 0.24, 0.13, 2.65);
          box(0xffefbf, k, 7.12, side * 52.25, 0.33, 0.09, 1, bulb);
          if (!workshop || side === 1 || k !== 0) {
            // Cast-iron lamp bases and slatted benches along the boulevard.
            box(0x303639, side * 50, 0.39, k === 0 ? 5 : k, 0.31, 0.62, 0.31);
            if (k === 0) {
              for (let j = 0; j < 4; j++)
                box(
                  0x83543a,
                  side * (47.1 + 0.14 * j),
                  0.57,
                  -6,
                  0.124,
                  0.07,
                  2.3,
                );
              for (let j = 0; j < 3; j++)
                box(
                  0x906044,
                  side * 47.05,
                  0.75 + 0.13 * j,
                  -6,
                  0.06,
                  0.1,
                  2.3,
                );
              for (let z0 of [-6.9, -5.1]) {
                box(0x252c30, side * 47.32, 0.33, z0, 0.51, 0.43, 0.08);
                box(0x252c30, side * 47.02, 0.74, z0, 0.07, 0.72, 0.08);
              }
            }
            lamp(side * 50, k === 0 ? 5 : k, side);
            // Palms line the two avenues nearest the sea.
            if (region==="in" || (region==="pk" && x+side*60<=120)) {
              palmTree(side * 48, k + 7);
              palmTree(side * 48, k - 13);
            } else tree(side * 48, k + 7);
            furniture(side, k);
          }
          tree(k + 4, side * 48);
        }
        box(0xded6c7, side * 50.8, 0.12, 0, 0.35, 0.04, 102);
        box(0xded6c7, 0, 0.12, side * 50.8, 102, 0.04, 0.35);
      }
      if (park) {
        for (let u of [-23, 23])
          for (let v of [-23, 23]) box(0x628149, u, 0.12, v, 43, 0.05, 43);
        for (let j = 0; j < 48; j++)
          tree(random() * 84 - 42, random() * 84 - 42);
      } else {
        const historic = region==="uk" ? (x<300 || z>0) : region==="pk" ? x<420 : Math.hypot(x - 600, z - 120) < 112;
        const density = Math.exp(-Math.hypot(x - 360, z + 360) / 210);
        for (let i = -1; i <= 1; i++)
          for (let j = -1; j <= 1; j++) {
            if (i === 0 && j === 0) continue;
            if (workshop && i === -1 && j === 0) {
              garage(scene, box, bulb);
              obstacles.push({ x: 151, z: -60, w: 13, l: 14.5 });
              continue;
            }
            let u = i * 30,
              v = j * 30,
              w = 22 + random() * 7,
              l = 23 + random() * 6;
            let h = historic
              ? 3.45 * (3 + Math.floor(random()*2))
              : 3.45 * Math.floor(2 + random() ** 2 * (8 + density * 32));
            let color = historic
              ? [world.stone,0xad7252,0x944936,0xd5b594][Math.floor(random()*4)]
              : palette[Math.floor(random() * palette.length)];
            if(region==="us")h*=2.6;
            if(region==="in"){ h*=1.45; color=random()<.5?world.stone:0xe8e1d3; }
            // The player's own building: twelve pale floors with balconies.
            const residence =
              i !== 0 && shopStyle(x + i * 60, z + v, i) === HOME;
            if (residence) {
              h = 3.45 * 12;
              color = 0xd9cdb8;
            }
            box(
              color,
              u,
              h / 2,
              v,
              w,
              h,
              l,
              walls,
            );
            obstacles.push({
              x: x + u,
              z: z + v,
              w: w / 2 + 0.38,
              l: l / 2 + 0.38,
            });
            box(0x51565e, u, h + 0.16, v, w + 0.5, 0.32, l + 0.5);
            if (historic) {
              if (region==="uk") {
                for (const side of [-1,1]){
                  box(0x804734,u+side*8,h+2,v,1.6,5.6,1.7);
                  box(0x543a2e,u+side*8,h+4.9,v,1.85,.23,2);
                }
                for(let y=6.9;y<=h;y+=3.45)box(0xf2dfbb,u,y,v,w+.52,.24,l+.52);
              }
              for (let tier = 0; tier < 6; tier++)
                box(
                  region==="uk"?0x43434a:0x8d483a,
                  u,
                  h + 0.55 + tier * 0.45,
                  v,
                  w - tier * 1.7,
                  0.48,
                  l - tier * 2,
                );
            } else {
              box(0x737c81, u, h + 1, v, w * 0.4, 2, l * 0.36);
              // Parapet, plant and ducting keep skylines from ending flat.
              for (const s of [-1, 1]) {
                box(0x6d7276, u + s * (w / 2 + 0.1), h + 0.62, v, 0.3, 0.95, l + 0.5);
                box(0x6d7276, u, h + 0.62, v + s * (l / 2 + 0.1), w + 0.5, 0.95, 0.3);
              }
              const units = 2 + Math.floor(random() * 3);
              for (let q = 0; q < units; q++) {
                const a = u + (random() - 0.5) * w * 0.74,
                  b = v + (random() - 0.5) * l * 0.74;
                box(0xaeb4b7, a, h + 0.95, b, 1.9, 1.2, 1.5);
                box(0x3b4145, a, h + 1.57, b, 1.2, 0.1, 1.2, stone, round);
              }
              if (h < 32 && random() < 0.4) {
                const a = u + w * 0.3,
                  b = v - l * 0.28;
                box(0x7b573c, a, h + 4, b, 2.6, 3, 2.6, stone, round);
                box(0x4f4137, a, h + 5.65, b, 2.8, 0.3, 2.8, stone, round);
                for (const [p, q] of [[-0.8, -0.8], [0.8, -0.8], [-0.8, 0.8], [0.8, 0.8]])
                  box(0x2f3437, a + p, h + 1.4, b + q, 0.12, 2.6, 0.12);
              }
            }
            box(0x313e49, u, 3.56, v, w + 1.8, 0.32, l + 1.8);
            box(0xffd69b, u, 3.38, v, w + 1.45, 0.06, l + 1.45, bulb);
            if (i !== 0) {
              const avenue = x + i * 60;
              const style = shopStyle(avenue, z + v, i);
              // Recessed glass doors, aluminum jambs and projecting canopies.
              const front = u + i * (w / 2 + 0.13);
              box(0x142b38, front, 1.43, v, 0.22, 2.72, 2.96);
              for (const sign of [-1, 1]) {
                box(
                  0x8b939a,
                  front + i * 0.13,
                  1.41,
                  v + sign * 1.45,
                  0.12,
                  2.66,
                  0.08,
                );
                box(
                  0xbec6c6,
                  front + i * 0.18,
                  1.3,
                  v + sign * 0.15,
                  0.08,
                  0.76,
                  0.045,
                );
                box(
                  0x3b4b55,
                  front + i * 0.15,
                  1.42,
                  v + sign * 0.034,
                  0.08,
                  2.7,
                  0.04,
                );
              }
              box(0x263039, front + i * 1.03, 2.99, v, 2.18, 0.18, 4.9);
              box(0xffc986, front + i * 2.08, 2.9, v, 0.05, 0.046, 4.8, bulb);
              shops.push({
                avenue,
                x: x + u + i * (w / 2 + 1.01),
                z: z + v,
                side: i,
                style,
              });
              box(0x202830, u + i * (w / 2 + 0.92), 3.6, v, 0.16, 1.03, 8.6);
              if (style === JEWELER) {
                // Brass around the door, and two lit windows full of gold.
                for (const sign of [-1, 1]) {
                  box(0xd2a64c, front + i * 0.16, 1.45, v + sign * 1.62, 0.16, 2.9, 0.2);
                  box(0x0d1420, front, 1.5, v + sign * 3.1, 0.24, 1.9, 2.2);
                  box(0xffdf9a, front + i * 0.14, 0.78, v + sign * 3.1, 0.05, 0.07, 2, bulb);
                  for (let q = -2; q <= 2; q++) {
                    // Necks of velvet with a chain of gold, between ring stands.
                    const at = v + sign * 3.1 + q * 0.4,
                      out = front + i * 0.2;
                    if (q % 2 === 0) {
                      box(0xe9dfca, out, 1.06, at, 0.1, 0.4, 0.2, stone, round);
                      box(0xe9dfca, out, 1.32, at, 0.07, 0.16, 0.09, stone, round);
                      box(0xf2c14e, out + i * 0.03, 1.2, at, 0.1, 0.035, 0.2, stone, round);
                      box(0x9fe8ff, out + i * 0.06, 1.1, at, 0.05, 0.07, 0.05, bulb);
                    } else {
                      box(0xe9dfca, out, 0.93, at, 0.09, 0.2, 0.09, stone, round);
                      box(0xf2c14e, out, 1.06, at, 0.1, 0.06, 0.1, stone, round);
                    }
                  }
                }
                box(0xd2a64c, front + i * 0.16, 2.86, v, 0.16, 0.14, 3.5);
              }
              if (residence) {
                // A wider canopy over a warm lobby, planters, and balconies.
                for (const sign of [-1, 1]) {
                  box(0x6b5330, front + i * 0.12, 1.5, v + sign * 0.74, 0.02, 2.3, 1.2, bulb);
                  box(0x2d4a3a, front + i * 0.135, 0.95, v + sign * 0.95, 0.02, 1.1, 0.22);
                }
                box(0x17464a, front + i * 1.6, 3.12, v, 3.3, 0.16, 6.4);
                box(0xffd79a, front + i * 1.6, 3.02, v, 3, 0.03, 6, bulb);
                for (const sign of [-1, 1]) {
                  box(0xc9a25a, front + i * 3.05, 1.52, v + sign * 2.95, 0.1, 3.04, 0.1);
                  box(0x3a4145, front + i * 0.75, 0.42, v + sign * 2.35, 0.8, 0.62, 0.8);
                  box(0x55793f, front + i * 0.75, 1.02, v + sign * 2.35, 0.8, 0.72, 0.8, stone, round);
                  box(0xffe3b0, front + i * 0.14, 1.6, v + sign * 2.2, 0.06, 1.9, 0.5, bulb);
                }
                for (let floor = 2; floor < 12; floor++)
                  for (const q of [-1, 0, 1]) {
                    const bay = v + q * l * 0.3,
                      deck = floor * 3.45 + 0.08;
                    box(0xeae4d8, front + i * 0.75, deck, bay, 1.5, 0.16, l * 0.24);
                    box(0x8fb0b8, front + i * 1.46, deck + 0.55, bay, 0.05, 0.86, l * 0.24);
                    box(0x4b4f52, front + i * 1.46, deck + 1.01, bay, 0.08, 0.06, l * 0.24);
                    if ((floor + q) % 3 === 0)
                      box(0x55793f, front + i * 1.05, deck + 0.42, bay + l * 0.08, 0.5, 0.65, 0.5, stone, round);
                  }
              }
              // Vary the depth and profile of the street-facing elevations.
              if (!residence && style % 3 === 0) {
                for (let floor = 2; floor * 3.45 < h; floor += 2)
                  box(
                    0x737b80,
                    u + i * (w / 2 + 0.32),
                    floor * 3.45,
                    v,
                    0.72,
                    0.18,
                    l - 0.4,
                  );
              } else if (!residence && style % 3 === 1) {
                for (let q = -2; q <= 2; q++)
                  box(
                    0x58616b,
                    u + i * (w / 2 + 0.18),
                    h * 0.5 + 1.9,
                    v + q * l * 0.18,
                    0.4,
                    h - 3.6,
                    0.18,
                  );
              }
              for (const offset of [-0.44, 0, 0.44])
                box(
                  0x45484b,
                  u + i * (w / 2 + 0.1),
                  1.8,
                  v + offset * l,
                  0.25,
                  3.45,
                  0.39,
                );
            }
            if (j !== 0) {
              for (const offset of [-0.44, 0, 0.44])
                box(
                  0x45484b,
                  u + offset * w,
                  1.8,
                  v + j * (l / 2 + 0.1),
                  0.39,
                  3.45,
                  0.25,
                );
            }
            if (h > 15 && j !== 0) {
              const count = Math.min(9, Math.floor(h / 6.9));
              for (let tier = 1; tier < count; tier++) {
                const fy = tier * 6.9;
                const bz = v + j * (l / 2 + 0.57);
                box(0x9a9fa1, u, fy, bz, w * 0.68, 0.21, 1.23);
                box(
                  0x354957,
                  u,
                  fy + 0.59,
                  bz + j * 0.54,
                  w * 0.68,
                  0.87,
                  0.055,
                );
                box(
                  0xb4b9be,
                  u,
                  fy + 1.04,
                  bz + j * 0.54,
                  w * 0.7,
                  0.064,
                  0.075,
                );
              }
            }
            if (h > 38) {
              box(0x465366, u, h + 5, v, 0.18, 10, 0.18);
              box(0xff4427, u, h + 10, v, 0.36, 0.4, 0.36, bulb);
            }
          }
      }
      finish();
    }
  }
  // One instanced draw for fascia lettering across all the shops.
  const fascia = document.createElement("canvas");
  fascia.width = 1024;
  fascia.height = 1280;
  const pen = fascia.getContext("2d");
  const names = [
    "STATION  COFFEE",
    "N O R T H   B A N K",
    "CEDAR  HOTEL",
    "FRESH  MARKET",
    "A T L A S",
    "BAY  PHARMACY",
    "PORT   GOODS",
    "K I N O",
    "CROWN  JEWELERS",
    "BAYVIEW  APARTMENTS",
  ];
  const colors = [
    "#193c37",
    "#192a41",
    "#44312b",
    "#763027",
    "#282b32",
    "#14534e",
    "#243a55",
    "#633632",
    "#0e1524",
    "#17464a",
  ];
  names.forEach((name, i) => {
    pen.fillStyle = colors[i];
    pen.fillRect(0, i * 128, 1024, 128);
    pen.font = i % 2 ? "600 66px Arial" : "bold 70px Georgia";
    pen.fillStyle = i % 3 ? "#f7f0df" : "#ffd697";
    pen.textAlign = "center";
    pen.fillText(name, 512, i * 128 + 88, 925);
  });
  const map = new T.CanvasTexture(fascia);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  const panels = new T.PlaneGeometry(8.56, 1);
  panels.setAttribute(
    "row",
    new T.InstancedBufferAttribute(
      Float32Array.from(shops, (item) => 9 - item.style),
      1,
    ),
  );
  const lettering = new T.MeshBasicMaterial({ map });
  lettering.onBeforeCompile = (shader) => {
    shader.vertexShader =
      "attribute float row;\n" +
      shader.vertexShader.replace(
        "#include <uv_vertex>",
        "#include <uv_vertex>\n vMapUv.y=(row+.035+.93*vMapUv.y)/10.;",
      );
  };
  const fronts = new T.InstancedMesh(panels, lettering, shops.length);
  shops.forEach(({ x, z, side }, k) => {
    dummy.position.set(x, 3.6, z);
    dummy.rotation.y = (side * Math.PI) / 2;
    dummy.scale.setScalar(1);
    dummy.updateMatrix();
    fronts.setMatrixAt(k, dummy.matrix);
  });
  scene.add(fronts);
  signs(scene);
  limits(scene);
  for (const [name, { x, z }] of Object.entries(places)) {
    if (name === "Garage" || name==="Airport") continue;
    const canvas = document.createElement("canvas");
    canvas.width = 512;
    canvas.height = 100;
    const ctx = canvas.getContext("2d");
    ctx.fillStyle = "#"+world.paint.toString(16).padStart(6,"0");
    ctx.fillRect(0, 0, 512, 100);
    ctx.strokeStyle = "#fff";
    ctx.lineWidth = 4;
    ctx.strokeRect(5, 5, 502, 90);
    ctx.font = "bold 62px Arial";
    ctx.fillStyle = "white";
    ctx.textAlign = "center";
    ctx.fillText(name, 256, 72, 475);
    const map = new T.CanvasTexture(canvas);
    map.colorSpace = T.SRGBColorSpace;
    const sign = new T.Mesh(
      new T.BoxGeometry(6, 1.18, 0.12),
      new T.MeshBasicMaterial({ map }),
    );
    sign.position.set(x + laneSign * 7, 5, z - 10);
    scene.add(sign);
    const pole = new T.Mesh(
      new T.BoxGeometry(0.13, 5, 0.13),
      new T.MeshLambertMaterial({ color: 0x525659 }),
    );
    pole.position.set(x + laneSign * 9.6, 2.5, z - 10);
    scene.add(pole);
  }
  const lots = new Map();
  const lot = (x, z) => Math.floor(x / block) * 1000 + Math.floor(z / block);
  for (const b of obstacles) {
    const id = lot(b.x, b.z);
    if (!lots.has(id)) lots.set(id, []);
    lots.get(id).push(b);
  }
  return {
    street,
    shops,
    buildings: obstacles,
    walkable: (x, z) =>
      x>=4320 ? terminalFloor(x,z) : inside(Math.max(x, -8), z, 0.35) &&
      x > -14.2 &&
      !lots
        .get(lot(x, z))
        ?.some((b) => Math.abs(x - b.x) < b.w && Math.abs(z - b.z) < b.l),
    update: (camera, economy = false) => {
      bulb.color.setScalar(1.1 + Math.max(0, -phase.value) * 3.25);
      lettering.color.setScalar(0.8 + Math.max(0, -phase.value) * 0.56);
      for (const root of chunks) {
        const distance = Math.hypot(
          root.position.x - camera.x,
          root.position.z - camera.z,
        );
        root.visible = distance < (economy ? 264 : 410);
        if (!root.visible) continue;
        for (const batch of root.children) {
          batch.visible =
            !batch.userData.detail ||
            distance < (economy ? 154 : batch.userData.small ? 240 : 290);
          batch.castShadow = batch.material !== bulb && distance < 128;
        }
      }
    },
  };
}
