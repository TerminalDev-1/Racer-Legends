import { save } from "./mode.js";
// World coordinates are metres. A positive lane sign means right-hand traffic.
export const worlds = {
  uk: {
    city: "Kingston upon Thames",
    country: "UK",
    code: "LHR",
    road: "M25",
    river: "River Thames",
    money: "£",
    cashName: "pounds",
    sky: "Cloudy",
    paint: 0x164b41,
    stone: 0xad5d41,
    police: 0xd8fa37,
    shirt: 0xe5ebf0,
    sights: ["Market Place", "Kingston Bridge", "Richmond Park", "Canbury Gardens", "High Street"],
  },
  pk: {
    city: "Lahore",
    country: "Pakistan",
    code: "LHE",
    road: "M2",
    river: "River Ravi",
    money: "Rs ",
    cashName: "rupees",
    sky: "Sunny",
    paint: 0x00684c,
    stone: 0xb76642,
    police: 0x3266ab,
    shirt: 0x415439,
    sights: ["Liberty Market", "Ravi Bridge", "Jilani Park", "Delhi Gate", "Mall Road"],
  },
  in: {
    city: "Mumbai",
    country: "India",
    code: "BOM",
    road: "Western Express",
    river: "Arabian Sea",
    money: "₹",
    cashName: "rupees",
    sky: "Rain",
    paint: 0x274d98,
    stone: 0xf5dbac,
    police: 0xffb41c,
    shirt: 0xb89c69,
    sights: ["Colaba", "Marine Drive", "Shivaji Park", "Fort", "Bandra"],
  },
  us: {
    city: "New York",
    country: "USA",
    code: "JFK",
    road: "I-678",
    river: "Hudson River",
    money: "$",
    cashName: "dollars",
    sky: "Evening",
    paint: 0x1b4471,
    stone: 0x79685b,
    police: 0x1c419a,
    shirt: 0x22365c,
    sights: ["Times Square", "Battery Park", "Broadway", "SoHo", "West Street"],
  },
};
export function currentWorld() {
  try {
    const key =
      JSON.parse(save.getItem("pacific-career-v1"))?.region ?? sessionStorage.getItem("racer-world");
    if (Object.hasOwn(worlds, key)) return key;
  } catch {}
  return "uk";
}
export const region = currentWorld(),
  world = worlds[region],
  laneSign = region === "us" ? 1 : -1;
export const currency = world.money,
  money = (n) => currency + n.toLocaleString("en");
