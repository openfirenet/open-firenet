import assert from 'node:assert/strict';
import fs from 'node:fs';

const html = fs.readFileSync(new URL('../open-firenet/web/index.html', import.meta.url), 'utf8');
const start = html.indexOf('function renderHopperReading(');
const end = html.indexOf('let _hcsrSaveTimer', start);
assert(start >= 0 && end > start);

const nodes = Object.fromEntries(
  ['hopperCard', 'hopperPercent', 'hopperBar', 'hopperStatus', 'hcsrReading'].map(id => [
    id, { textContent: '', style: {}, classList: { toggle(name, enabled) { this[name] = enabled; } } }
  ])
);
const messages = { hcsrAlertActive: 'Low level', hcsrUnavailable: 'Reading unavailable', netError: 'Network error' };
let reading = { task_ready: true, enabled: true, valid: true, fill_percent: 0, alert: true };
let offline = false;
const load = new Function(
  'fetch', 'document', 'I18N', 'curLang', 'renderCards',
  html.slice(start, end) + '\nreturn loadHcsr04;'
)(async () => {
  if (offline) throw new Error('offline');
  return { ok: true, json: async () => reading };
}, { getElementById: id => nodes[id] }, { en: messages }, 'en', () => {});

await load(false);
assert.equal(nodes.hopperPercent.textContent, '0');
assert.equal(nodes.hopperBar.style.width, '0%');
assert.equal(nodes.hopperStatus.textContent, messages.hcsrAlertActive);

reading = { ...reading, fill_percent: 75, alert: false };
await load(false);
assert.equal(nodes.hopperPercent.textContent, '75');
assert.equal(nodes.hopperStatus.textContent, '');

offline = true;
await load(false);
assert.equal(nodes.hopperPercent.textContent, '--');
assert.equal(nodes.hopperBar.style.width, '0%');
assert.equal(nodes.hopperStatus.textContent, messages.netError);

offline = false;
reading = { ...reading, valid: false, fill_percent: null };
await load(false);
assert.equal(nodes.hopperPercent.textContent, '--');
assert.equal(nodes.hopperStatus.textContent, messages.hcsrUnavailable);

reading = { ...reading, valid: true, fill_percent: 100 };
await load(false);
assert.equal(nodes.hopperPercent.textContent, '100');
assert.equal(nodes.hopperStatus.textContent, '');

console.log('HC-SR04 UI tests passed');
