// The arcade milestones the browser page announces (web/shell.html): each at its
// moment, not before, and once. Runs the page's own block under Node.
'use strict';
const assert = require('assert');
const fs = require('fs');
const path = require('path');

const page = fs.readFileSync(path.join(__dirname, '..', 'web', 'shell.html'), 'utf8');
const block = page.split('// BEGIN milestones')[1].split('// END milestones')[0];

const sent = [];
const window = { dispatchEvent: (e) => sent.push(e.detail) };
class CustomEvent { constructor(type, init) { assert.strictEqual(type, 'arcade:reached'); this.detail = init.detail; } }
const milestones = new Function('window', 'CustomEvent', block + '; return milestones;')(window, CustomEvent);
const step = (st, divisions, kills, expected) => {
  milestones(st, divisions, kills);
  assert.deepStrictEqual(sent.splice(0), expected, `state ${st}, ${divisions} divisions, ${kills} kills`);
};

step(0, 0, 0, []);
step(1, 0, 0, ['became-cell']);
step(1, 1, 0, ['first-division']);
step(1, 1, 1, ['first-kill']);
step(1, 4, 1, []);
step(2, 4, 1, []);          // died, descendants left
step(1, 4, 1, ['lived-on']);
step(1, 5, 1, ['fifth-division']);
step(3, 5, 1, []);
step(0, 0, 0, []);
step(1, 5, 2, []);          // once a page load

console.log('ok   arcade milestones');
