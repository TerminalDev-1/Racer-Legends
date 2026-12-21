import { buildSite, siteAt } from "./sites.js";
import {entrance, aisle, terminalFloor} from "./travel.js";
import { region, world, laneSign } from "./world.js";
import { board, countryside } from "./countryside.js";
import { FLATS, HOME, JEWELER, businesses, flats, isChain, shopStyle } from "./career.js";
import { crown as makeCrown, palm as makePalm } from "./greenery.js";
import { grass } from "./grass.js";
import { waterfront } from "./waterfront.js";
import { civic } from "./venues.js";
import { bridgeAt, slipAt } from "./river.js";
import { garage, limits, signs, skyline } from "./landmarks.js";
import { facade, hip, masonry } from "./facade.js";
import * as T from "three";
import { roastBoard, spot as roastSpot, extra as roastExtra } from "./billboard.js";
import { anthropic } from "./mode.js";
import { grids, block, east, north, south, places, parkAt, inside, hoodBlock } from "./navigation.js";
import { buildHouses } from "./houses.js";
import { kingstonEye } from "./eye.js";
import { lakes, names as quarterNames, quarter as quarterBlocks, quarterAt, yards } from "./districts.js";
import { southQuarter } from "./quarter.js";
import { speedwayScene } from "./speedway.js";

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
  street.receiveShadow = true;
  scene.add(street);
  const walls = facade(phase, sunDir, clock),
    stone = masonry(phase, sunDir),
    roof = hip(),
    bulb = new T.MeshBasicMaterial(),
    cube = new T.BoxGeometry(),
    canopy = makeCrown(random, clock, phase),
    palms = makePalm(random, clock),
    leaves = new Set([canopy.material, palms.material]),
    round = new T.CylinderGeometry(0.5, 0.5, 1, 14);
  const shops = [],
    homes = [];
  const chunks = [],
    lawns = [],
    obstacles = [],
    dummy = new T.Object3D();
  const palette = [0xa89985, 0x7b868f, 0xaaa698, 0x465667, 0xb48368, 0x687b85];
  // `gates` are the openings in the pavement of a yard; nothing stands there.
  // A group called "tall" can be seen from the other side of town.
  function group(x, z, name="", { gates } = {}) {
    const inGate = (u, v) => gates.some(([side, at]) => {
      const out = side === "e" ? u : side === "w" ? -u : side === "s" ? v : -v;
      return out > 47 && Math.abs((side === "e" || side === "w" ? v : u) - at) < 7.4;
    });
    const root = new T.Group();
    root.name=name;
    root.position.set(x, 0, z);
    scene.add(root);
    chunks.push(root);
    const batches = new Map();
    function box(color, u, y, v, w, h, l, m = stone, geo = cube, rotation = 0) {
      if (root.clearing && inGate(u, v)) return;
      const key = m.uuid + geo.uuid;
      if (!batches.has(key)) batches.set(key, { m, geo, items: [] });
      batches.get(key).items.push({ color, u, y, v, w, h, l, rotation });
    }
    function tree(u, v, ground = 0) {
      const height = 3.3 + random() * 2.1;
      box(0x6b5a49, u, ground, v, 1, height, 1, stone, canopy.trunk, random() * 6.28);
      if (!ground) {
        box(0x393d39, u, 0.125, v, 1.64, 0.035, 1.64);
        box(0x443a2b, u, 0.147, v, 1.29, 0.03, 1.29);
      }
      const spread = 5.7 + random() * 1.9;
      box(
        [0xffffff, 0xe6f0cf, 0xfff0d2, 0xd5e6c6][Math.floor(random() * 4)],
        u,
        ground + height + spread * 0.33,
        v,
        spread,
        spread * (0.92 + random() * 0.2),
        spread,
        canopy.material,
        canopy.geometry,
        random() * 6.28,
      );
    }
    function bush(u, v, size, ground = -0.09) {
      box([0xd9e6bd, 0xc7d8a8, 0xe9efcf][Math.floor(random() * 3)], u, ground + size * 0.36, v, size, size * 0.95, size, canopy.material, canopy.geometry, random() * 6.28);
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
    const house = (u, v, h) => box(world.stone, u, h / 2, v, 30, h, 35, walls);
    return { root, bulb, box, tree, bush, palmTree, furniture, lamp, house, finish };
  }
  // Child surfaces share the wet road shader and hide with the reflection plane.
  for (const g of grids.slice(1)) {
    const w=g.east-g.west+20, h=g.south-g.north+20;
    const geo=new T.PlaneGeometry(w,h);
    const uv=geo.attributes.uv;
    for(let i=0;i<uv.count;i++) uv.setXY(i,uv.getX(i)*w/(east+20),uv.getY(i)*h/(south-north+20));
    const surface=new T.Mesh(geo,pavement);
    surface.position.set((g.east+g.west)/2-street.position.x,street.position.z-(g.south+g.north)/2,0);
    surface.receiveShadow=true;
    street.add(surface);
  }
  countryside(scene,group,random,street);
  if(region==="uk"){
    // Terminal 1 is on Terminal Way, east along the street you start beside.
    // Each sign stands on the near kerb of the traffic it faces: `yaw` 0 is
    // read by drivers heading north, -π/2 heading east, π heading south.
    for(const [x,z,label,yaw] of [[111,34,"✈  Airport   →",0],[790,-9.5,"✈  Terminal 1   ↘",-Math.PI/2],[849.5,-110,"✈  Terminal 1   ↑",Math.PI],[830.5,190,"✈  Terminal 1   ↑",0]]){
      const g=group(x,z);
      g.box(0x465963,0,2.6,0,.16,5.2,.16);
      board(scene,label,x+Math.sin(yaw)*.12,5.95,z+Math.cos(yaw)*.12,7.8,1.45,yaw,"#16478a");
      g.finish();
    }
  }
  const updateTower=skyline(scene,group,round,region,board,phase);
  if (region !== "in" && region !== "pk") {
    board(scene,world.city+"    •    "+world.country,120+laneSign*5.5,5.7,12,9,1.25,0,"#163f39");
  const welcome=group(120,12);
  welcome.box(0x374141,laneSign*10,2.85,0,.18,5.7,.18);
  welcome.box(0x374141,laneSign*5.5,5.7,-.18,9,.18,.18);
  welcome.finish();
  } else {
    board(scene,world.city+"    •    "+world.country,109,3.4,19,5,.84,.28,"#163f39");
    const welcome=group(109,19);
    for(const dx of [-1.6,1.6]) welcome.box(0x374141,dx,1.7,-dx*.29,.09,3.4,.09);
    welcome.finish();
  }
  const quay = waterfront(scene, { group, random, street, board, stone, round });
  for (const {west,east,north,south} of grids) for (let z=north+60; z<south; z+=block) {
    for (let x = west+60; x < east; x += block) {
      const kind = quarterAt(x, z), yard = kind && yards.find((y) => y.x === x && y.z === z);
      const { root, box, tree, bush, palmTree, furniture, lamp, finish } = group(x, z, "", yard || (kind === "market" ? { gates: [["e", 0]] } : kind === "fair" ? { gates: [["w", 0]] } : kind === "coaster" ? { gates: [["e", 14]] } : {}));
      root.clearing = !!yard || ["market", "fair", "coaster"].includes(kind);
      const hood = region === "uk" && hoodBlock(x, z);
      const workshop = x === 180 && z === -60;
      const park = parkAt(x,z), site = kind === "stadium" ? "stadium" : kind || siteAt(x,z);
      if(site==="terminal"){
        buildSite(site,box,round);
        for(const side of [-1,1])for(let k=0;k<4;k++)lamp(-49,side*(22+k*8),-1);
        finish();
        continue;
      }
      if(site==="lodge")board(scene,"RUNWAY   /   HOTEL",x+33.2,27,z,22,3.6,Math.PI/2,"#10445b");
      if(site==="station")board(scene,"SOUTH   STATION",x,9.8,z+33.4,23,2.1,0,"#0f4253");
      if(site==="museum")board(scene,"KINGSTON   •   AVIATION MUSEUM",x,11,z+5.8,33,2.9,0,"#123857");
      if (!yard) {
        root.clearing = false;
        box(0x958d83, 0, 0.01, 0, 102, 0.2, 102);
        root.clearing = !!kind && kind !== "stadium";
      }
      for (let side of [-1, 1]) {
        for (let k = -40; k <= 40; k += 40) {
          // Keep the central promenade clear in front of landmark buildings.
          const post = site && k===0 ? 18 : k;
          box(0x354049, post, 3.6, side * 50, 0.135, 7.2, 0.135);
          box(0x384454, post, 7.22, side * 51.25, 0.24, 0.13, 2.65);
          box(0xffefbf, post, 7.12, side * 52.25, 0.33, 0.09, 1, bulb);
          if (!workshop || side === 1 || k !== 0) {
            // Cast-iron lamp bases and slatted benches along the boulevard.
            box(0x303639, side * 50, 0.39, k === 0 ? 5 : k, 0.31, 0.62, 0.31);
            if (k === 0 && !hood) {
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
            } else {
              tree(side * 48, k + 7);
              if (k) tree(side * 48, k - 13);
            }
            if (!hood) furniture(side, k);
          }
          if (!site || k) tree(k + 4, side * 48);
        }
        if (yard) continue;
        root.clearing = false;
        box(0xded6c7, side * 50.8, 0.12, 0, 0.35, 0.04, 102);
        box(0xded6c7, 0, 0.12, side * 50.8, 102, 0.04, 0.35);
        root.clearing = !!kind && kind !== "stadium";
      }
      if (site) {
        if (site !== "civic" && (!kind || kind === "stadium")) buildSite(site,box,round,(u,v,w,l)=>obstacles.push({x:x+u,z:z+v,w:w/2+.3,l:l/2+.3}));
      } else if (hood) {
        homes.push(...buildHouses(scene, x, z, { box, tree, bush }, { stone, roof, bulb, round }, (u, v, w, l) => obstacles.push({ x: x + u, z: z + v, w: w / 2 + 0.3, l: l / 2 + 0.3 })));
      } else if (park) {
        const lake = lakes.some((l) => l.x === x && l.z === z);
        for (let u of [-23, 23])
          for (let v of [-23, 23]) {
            box(0x3d4f26, u, 0.12, v, 43, 0.05, 43);
            lawns.push({ x: x + u, z: z + v, w: 43, l: 43, y: 0.145, pond: lake && { x, z } });
          }
        if (lake) {
          pond(root, box, round);
          for (const v of [-11, 0, 11]) obstacles.push({ x, z: z + v, w: v ? 48 : 60, l: 17 });
        }
        for (let j = 0; j < 48; j++) {
          const u = random() * 84 - 42, v = random() * 84 - 42;
          if (!lake || Math.hypot(u / 36, v / 27) > 1.06) tree(u, v);
        }
      } else {
        const historic = region==="uk" ? (x<300 || (z>0 && x<720)) && !(x<-600 && z<-900 && (x+z)%240===0) : region==="pk" ? x<420 : Math.hypot(x - 600, z - 120) < 112;
        // Kingston has a second cluster of towers on the east side, at Eden Walk.
        const density = Math.max(Math.exp(-Math.hypot(x - 360, z + 360) / 210), region === "uk" ? 0.8 * Math.exp(-Math.hypot(x - 1080, z + 180) / 190) : 0);
        for (let i = -1; i <= 1; i++)
          for (let j = -1; j <= 1; j++) {
            if (i === 0 && j === 0) continue;
            if(region==="uk" && x===60 && z===-60 && i===1 && j===1){
              obstacles.push({x:90,z:-30,w:6,l:6});
              continue;
            }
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
            const lived = i ? shopStyle(x + i * 60, z + v, i) : 0,
              residence = lived === HOME || lived === FLATS;
            const floors = lived === HOME ? 12 : 7;
            if (residence) {
              h = 3.45 * floors;
              color = lived === HOME ? 0xd9cdb8 : [0xa8684c, 0xc7b79a, 0x8d9aa2][Math.abs((x + z) / 60 + j) % 3];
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
            if (x === roastSpot.block[0] && z === roastSpot.block[1] && i === roastSpot.corner[0] && j === roastSpot.corner[1])
              roastBoard(root, { x: u, z: v + l / 2 - 4.5, y: h + 0.32 });
            else if (anthropic && i === roastSpot.corner[0] && j === roastSpot.corner[1] && roastExtra(x, z) > 0)
              roastBoard(root, { x: u, z: v + l / 2 - 4.5, y: h + 0.32 }, roastExtra(x, z), 0);
            if(region==="in" && !residence) {
              // Projecting sunshades and stepped pastel parapets along the sea.
              const accent=[0x28787b,0xc16c46,0x6278a4,0xb18844][Math.abs((x+z)/120+i+j)%4];
              for(let floor=1;floor<=Math.min(9,h/3.45);floor+=2){
                const y=floor*3.45;
                box(0xffefd2,u,y,v,w+1.4,.26,l+1.4);
                box(accent,u,y-.19,v,w+1.1,.14,l+1.1);
              }
              if(i) for(const a of [-1,0,1])box(accent,u+i*(w/2+.26),h*.5+2.6,v+a*1.2,.45,h-2,.52);
              box(0x37393c,u+5,h+1.6,v-5,3.2,3.2,3.2,stone,round);
            }
            if (historic && region==="pk") {
              // Lahori brick terraces with shaded timber bays and pierced parapets.
              const wood=0x49322a;
              for(let a=-10;a<=10;a+=2)box(world.stone,u+a,h+.96,v,1.2,1.6,l);
              for(let y=3.45;y<h;y+=3.45){
                box(0xe8be83,u,y,v,w+.9,.3,l+.9);
                if(i)for(const a of [-7,7]){
                  const front=u+i*(w/2+.54);
                  box(wood,front,y+1.3,v+a,1.4,2.4,4.6);
                  for(let k=-1;k<=1;k++)box(0x47726d,front+i*.72,y+1.4,v+a+k*1.4,.1,1.6,1.1);
                  box(0x743a2a,front,y+2.6,v+a,2.1,.3,5.2);
                }
              }
            } else if (historic) {
              if (region==="uk") {
                for (const side of [-1,1]){
                  box(0x804734,u+side*8,h+2,v,1.6,5.6,1.7);
                  box(0x543a2e,u+side*8,h+4.9,v,1.85,.23,2);
                }
                for(let y=6.9;y<=h;y+=3.45)box(0xf2dfbb,u,y,v,w+.52,.24,l+.52);
              }
              if (region!=="pk") box(0x4a4d55, u, h + 0.3, v, w + 0.9, 4.1, l + 0.9, stone, roof);
              else
                for (let tier = 0; tier < 6; tier++)
                  box(
                    0x8d483a,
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
              if (isChain(style)) {
                // A painted band across the whole front, lit windows with the
                // stock in them, posters and a sign that sticks out.
                const { color, band } = businesses[style],
                  tone = band ? parseInt(band.slice(1), 16) : color,
                  face = u + i * (w / 2 + 0.94);
                box(tone, face, 3.62, v, 0.14, 1.28, l + 1.7);
                box(0xe9ecef, face + i * 0.05, 2.95, v, 0.12, 0.07, l + 1.7);
                box(color, face + i * 0.75, 4.75, v + l * 0.42, 1.5, 1.2, 0.16);
                box(0xf2f4f5, face + i * 0.75, 4.75, v + l * 0.42, 1.28, 0.98, 0.18);
                box(color, face + i * 0.75, 4.75, v + l * 0.42, 1.05, 0.5, 0.2);
                // Something on the pavement to walk past.
                box(color, front + i * 3.1, 0.62, v + 3.6, 0.07, 1, 0.66);
                box(0xf4f1ea, front + i * 3.1, 0.66, v + 3.6, 0.08, 0.72, 0.54);
              }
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
                // A pale ceiling with six small lamps let into it.
                box(0xd8cdb6, front + i * 1.6, 3.02, v, 3, 0.03, 6);
                for (const out of [0.8, 2.4]) for (const along of [-2, 0, 2]) box(0xffd79a, front + i * out, 3, v + along, 0.2, 0.03, 0.2, bulb);
                for (const sign of [-1, 1]) {
                  box(0xc9a25a, front + i * 3.05, 1.52, v + sign * 2.95, 0.1, 3.04, 0.1);
                  box(0x3a4145, front + i * 0.75, 0.42, v + sign * 2.35, 0.8, 0.62, 0.8);
                  box(0x55793f, front + i * 0.75, 1.02, v + sign * 2.35, 0.8, 0.72, 0.8, stone, round);
                  box(0xffe3b0, front + i * 0.14, 1.6, v + sign * 2.2, 0.06, 1.9, 0.5, bulb);
                }
                for (let floor = 2; floor < floors; floor++)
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
              if (!historic && !residence && style % 3 === 0) {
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
              } else if (!historic && !residence && style % 3 === 1) {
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
              for (const s of [-1, 1])
                box(
                  historic ? 0xb9a98c : 0x596066,
                  u + i * (w / 2 + 0.02),
                  1.7,
                  v + s * (l / 2 - 0.25),
                  0.3,
                  3.4,
                  0.56,
                );
            }
            if (j !== 0) {
              for (const s of [-1, 1])
                box(
                  historic ? 0xb9a98c : 0x596066,
                  u + s * (w / 2 - 0.25),
                  1.7,
                  v + j * (l / 2 + 0.02),
                  0.56,
                  3.4,
                  0.3,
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
  const town = civic(scene, { group, board, stone, round });
  obstacles.push(...town.solid);
  const solid = (x, z, w, l) => obstacles.push({ x, z, w: w / 2 + 0.3, l: l / 2 + 0.3 });
  const quarter = southQuarter(scene, { group, board, stone, round, walls, bulb, phase, solid });
  const track = speedwayScene(scene, { group, board, round, bulb, solid, clock, phase });
  // One instanced draw for fascia lettering across all the shops.
  const fascia = document.createElement("canvas"),
    rows = businesses.length + 2;
  fascia.width = 1024;
  fascia.height = 128 * rows;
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
  // Homes sit in the tenth row, between the jeweler and the chains.
  const rowOf = (style) => (style === FLATS ? rows - 1 : style === HOME ? 9 : isChain(style) ? style + 1 : style);
  for (let i = names.length; i < rows - 1; i++) names[i] = "";
  names.push(flats.toUpperCase().replace(" ", "   "));
  colors[rows - 1] = "#2a3640";
  names.forEach((name, i) => {
    if (!name) return;
    pen.fillStyle = colors[i];
    pen.fillRect(0, i * 128, 1024, 128);
    pen.font = i % 2 ? "600 66px Arial" : "bold 70px Georgia";
    pen.fillStyle = i % 3 ? "#f7f0df" : "#ffd697";
    pen.textAlign = "center";
    pen.fillText(name, 512, i * 128 + 88, 925);
  });
  businesses.forEach(({ sign, ink, font, color, band }, style) => {
    if (!isChain(style)) return;
    const y = rowOf(style) * 128;
    pen.fillStyle = band ?? "#" + color.toString(16).padStart(6, "0");
    pen.fillRect(0, y, 1024, 128);
    pen.save();
    pen.beginPath();
    pen.rect(0, y, 1024, 128);
    pen.clip();
    // Their panels are wider than the rest, so the type is drawn narrower.
    pen.translate(512, y + 101);
    pen.scale(0.94, 1.12);
    pen.font = font;
    pen.fillStyle = ink;
    pen.fillText(sign, 0, 0, 1040);
    pen.restore();
  });
  const map = new T.CanvasTexture(fascia);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  const panels = new T.PlaneGeometry(8.56, 1);
  panels.setAttribute(
    "row",
    new T.InstancedBufferAttribute(
      Float32Array.from(shops, (item) => rows - 1 - rowOf(item.style)),
      1,
    ),
  );
  const lettering = new T.MeshBasicMaterial({ map });
  lettering.onBeforeCompile = (shader) => {
    shader.vertexShader =
      "attribute float row;\n" +
      shader.vertexShader.replace(
        "#include <uv_vertex>",
        "#include <uv_vertex>\n vMapUv.y=(row+.035+.93*vMapUv.y)/" + rows.toFixed(1) + ";",
      );
  };
  const fronts = new T.InstancedMesh(panels, lettering, shops.length);
  shops.forEach(({ x, z, side, style }, k) => {
    const chain = isChain(style);
    dummy.position.set(x + (chain ? side * 0.02 : 0), chain ? 3.64 : 3.6, z);
    dummy.rotation.y = (side * Math.PI) / 2;
    dummy.scale.set(chain ? 1.42 : 1, chain ? 1.14 : 1, 1);
    dummy.updateMatrix();
    fronts.setMatrixAt(k, dummy.matrix);
  });
  scene.add(fronts);
  // These have signs of their own.
  shops.push(...town.doors, ...homes);
  const eye = region === "uk" ? kingstonEye(scene, { x: 1020, z: -540 }, phase) : null;
  signs(scene);
  // The new quarter has its names on the buildings.
  const signed = new Set([...quarterBlocks.map((q) => q.name), quarterNames.speedway]);
  limits(scene);
  for (const [name, { x, z }] of Object.entries(places)) {
    if (name === "Garage" || name==="Airport" || name==="Big Ben" || signed.has(name)) continue;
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
  const blades = grass(scene, lawns, clock);
  const lots = new Map();
  const lot = (x, z) => Math.floor(x / block) * 1000 + Math.floor(z / block);
  for (const b of obstacles) {
    const id = lot(b.x, b.z);
    if (!lots.has(id)) lots.set(id, []);
    lots.get(id).push(b);
  }
  // Streets, pavements, the promenades on both banks, bridges and the upper
  // part of every ramp.
  function dry(x, z) {
    if (x > -14.2) return inside(Math.max(x, -8), z, 0.35);
    if (x > -225.8) return !!bridgeAt(x, z, 0.35) || (slipAt(x, z, 0.4)?.along ?? 99) < 11;
    return inside(Math.min(x, -232), z, 0.35);
  }
  return {
    street,
    shops,
    quay,
    screen: town.screen,
    track,
    quarter,
    buildings: obstacles,
    walkable: (x, z) =>
      (region==="uk" ? x>=entrance && x<entrance+96 && Math.abs(z-aisle)<48 : x>=entrance-8)
        ? terminalFloor(x,z) : dry(x, z) &&
      !lots
        .get(lot(x, z))
        ?.some((b) => Math.abs(x - b.x) < b.w && Math.abs(z - b.z) < b.l),
    update: (camera, economy = false, hour=10) => {
      blades(camera, !economy);
      town.update(camera);
      eye?.update(performance.now() / 1000);
      quarter.update(camera, performance.now() / 1000);
      updateTower?.(camera,hour,economy);
      bulb.color.setScalar(1.1 + Math.max(0, -phase.value) * 3.25);
      lettering.color.setScalar(0.8 + Math.max(0, -phase.value) * 0.56);
      for (const root of chunks) {
        const distance = Math.hypot(
          root.position.x - camera.x,
          root.position.z - camera.z,
        );
        const tall = root.name === "tall";
        root.visible = distance < (tall ? 1500 : economy ? 264 : 540);
        if (!root.visible) continue;
        for (const batch of root.children) {
          batch.visible =
            tall || !batch.userData.detail ||
            distance < (economy ? 154 : batch.userData.small ? 240 : 290);
          // Small things only throw a shadow in the sharp layer near the camera.
          batch.castShadow = batch.material !== bulb && distance < (batch.userData.detail ? (batch.userData.small ? 210 : 128) : 330);
        }
      }
    },
  };
}

// A park lake with a stone edge, lily pads and a little jetty.
const PEBBLE = new T.SphereGeometry(0.5, 9, 6);
const POND = new T.MeshStandardMaterial({ color: 0x1d4a4c, roughness: 0.05, metalness: 0.35 });
function pond(root, box, round) {
  const shore = (a, grow = 0) => {
    const k = 1 + 0.07 * Math.sin(a * 3 + 0.6) + 0.05 * Math.sin(a * 5 + 2);
    return [Math.cos(a) * (31 * k + grow), Math.sin(a) * (22 * k + grow)];
  };
  const shape = new T.Shape();
  for (let i = 0; i < 96; i++) shape[i ? "lineTo" : "moveTo"](...shore((i / 96) * Math.PI * 2));
  const water = new T.Mesh(new T.ShapeGeometry(shape).rotateX(Math.PI / 2).rotateX(Math.PI), POND);
  water.position.y = 0.21;
  water.receiveShadow = true;
  root.add(water);
  for (let i = 0; i < 110; i++) {
    const a = (i / 110) * Math.PI * 2,
      [u, v] = shore(-a, 0.35),
      s = 1.5 + 0.5 * Math.sin(i * 7.3);
    box([0x8f8a7e, 0x9d978a, 0x7f7b71][i % 3], u, 0.2, v, s * 1.15, 0.62, s, undefined, PEBBLE);
  }
  for (let i = 0; i < 26; i++) {
    const a = i * 2.4,
      [u, v] = shore(-a, -3.2 - (i % 4) * 0.9);
    box(i % 5 ? 0x4d8a3c : 0x5f9c48, u, 0.225, v, 0.9 + (i % 3) * 0.25, 0.02, 0.9 + (i % 3) * 0.25, undefined, round);
    if (i % 5 === 0) box(0xf2c6d8, u, 0.3, v, 0.24, 0.14, 0.24, undefined, round);
  }
  for (let i = 0; i < 26; i++) box(i % 2 ? 0x8a6a48 : 0x7d5f40, 0, 0.62, 30 - i * 0.62, 3, 0.09, 0.56);
  for (const s of [-1.45, 1.45]) for (let i = 0; i < 6; i++) box(0x5c4630, s, 0.7, 29.6 - i * 3, 0.2, 1.5, 0.2, undefined, round);
}
