/* bandit-world-size.js
 * Measure all unpacked MAP%20 resources.
 * They have a fixed header, so in theory you could get this from the file sizes alone.
 * But let's do it right.
 */
 
const fs = require("fs");

const srcpath = "unpacked/bandit-maps/MAP%20";

console.log(`examining maps in ${srcpath}...`);
let total = 0;
for (const base of fs.readdirSync(srcpath)) {
  if (base.startsWith(".")) continue;
  const src = fs.readFileSync(srcpath + "/" + base);
  if (src.length < 26) {
    console.log(`${base}:ERROR: Improbable length ${src.length} for MAP resource`);
    continue;
  }
  const h = (src[22] << 8) | src[23];
  const w = (src[24] << 8) | src[25];
  const cellc = w * h;
  if (26 + cellc*4 !== src.length) {
    console.log(`${base}: unexpected length ${src.length} for dimensions ${w}x${h}`);
  }
  total += cellc;
  console.log(`  ${base}: ${w} x ${h}`);
}
const screenc = Math.round(total / (13 * 9));
console.log(`...total ${total} m**2, about ${screenc} screenfuls.`);
