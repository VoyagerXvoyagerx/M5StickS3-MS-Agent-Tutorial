// Run from the repository root after compiling native.cpp (see README).
import { readFileSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import assert from 'node:assert/strict';

const bytes = Buffer.from(readFileSync('demo/public/catmail.b64', 'ascii'), 'base64');
const module = new WebAssembly.Module(bytes);
const reference = process.argv[2];
assert.ok(reference, 'Pass the native executable path as the first argument');
let ticks = 0;

function compare(name, events) {
  // Reboot both targets. initGame resets the level, not the LCD buffer.
  const w = new WebAssembly.Instance(module, {}).exports;
  w._initialize();
  const result = spawnSync(reference, [], { input: events, encoding: 'utf8' });
  if (result.error) throw result.error;
  assert.equal(result.status, 0, result.stderr);
  const rows = result.stdout.trim().split(/\r?\n/).map(row => row.split(' ').map(Number));
  assert.equal(rows.length, events.length);
  w.init();
  for (let i = 0; i < events.length; ++i) {
    w.step(Number(events[i]));
    const pixels = new Uint16Array(w.memory.buffer, w.pixels(), 240 * 135);
    let hash = 2166136261;
    for (let p = 0; p < pixels.length; ++p) hash = Math.imul(hash ^ pixels[p], 16777619);
    const actual = [w.state(), w.frame(), w.camera(), w.footY(), w.fish(), w.score(), hash >>> 0];
    assert.deepEqual(actual, rows[i], name + ' frame ' + i);
    ticks++;
  }
  return rows;
}
const idle = n => '0'.repeat(n);
const t = compare('buttons', '0' + '1' + idle(3) + '2' + '1' + idle(10) + '2' + '11' + idle(38));
assert.equal(t[0][0], 0);                 // title
assert.equal(t[1][0], 1);                 // start
assert.equal(t[5][0], 2);                 // pause
assert.deepEqual(t[5], t[16]);            // even A cannot move the paused character
assert.equal(t[17][0], 1);
assert.ok(t[18][3] < 96);
assert.equal(t.at(-1)[3], 96);            // second press does not stack jumps
const lost = compare('fall', '1' + idle(280) + '1');
assert.equal(lost.at(-2)[0], 3);
assert.deepEqual(lost.at(-1).slice(0,6), [1,1,2,96,0,0]);

// Roof gaps are 378 px apart. The cat runs two pixels per tick.
for (const delay of [0, 10]) {
  const events = Array(1100).fill('0');
  events[0] = '1';
  for (let i = 0; i < 5; ++i) events[211 + i * 189 + delay] = '1';
  const win = compare('delivery +' + delay, events.join('') + '1');
  assert.equal(win[1075][0], 1);
  assert.equal(win[1076][0], 4);
  assert.deepEqual(win.at(-2).slice(4,6), [10, 200]);
  assert.deepEqual(win.at(-1).slice(0,6), [1,1,2,96,0,0]);
}
console.log('PASS:', ticks, 'native / WebAssembly frame pairs, including RGB565 checksums');
