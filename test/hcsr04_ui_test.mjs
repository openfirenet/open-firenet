import assert from 'node:assert/strict';
import fs from 'node:fs';

const html = fs.readFileSync(new URL('../open-firenet/web/index.html', import.meta.url), 'utf8');
const langStart = html.indexOf('const I18N = {');
const langEnd = html.indexOf('\n};', langStart);
const translations = new Function(html.slice(langStart, langEnd + 3) + '\nreturn I18N;')();
for (const t of Object.values(translations)) {
  const labels = t.extTexts.hcsr04;
  for (const key of ['name', 'trigger_pin', 'echo_pin', 'empty_dist_cm', 'full_dist_cm', 'alert_percent', 'distance_cm', 'fill_percent', 'low_level']) {
    assert.ok(labels[key], key);
  }
  assert.ok(t.extMsg.waitingMeasurement && t.extMsg.noEcho);
}
const statusStart = html.indexOf('const EXT_MESSAGES = {');
const statusEnd = html.indexOf('function renderExtensionsList(', statusStart);
const start = html.indexOf('function renderExtensionDashboard(');
const end = html.indexOf('\napplyLang();', start);
assert(statusStart >= 0 && statusEnd > statusStart && start >= 0 && end > start);
const extensionCard = { style: {}, getBoundingClientRect: () => ({ height: 108 }) };
const host = { innerHTML: '', children: [extensionCard] };
const status = { textContent: '' };
const document = { getElementById: id => ({ extDashboardCards: host, extStatus_hcsr04: status }[id]) };
const gridStart = html.indexOf('function cardRows(');
const gridEnd = html.indexOf('function applyCardsGrid(', gridStart);
assert(gridStart >= 0 && gridEnd > gridStart);
const render = new Function(
  'document', 'I18N', 'curLang', '_extMeta', 'escHtml',
  'const CARD_GAP = 16, CARD_ROW = 2;' + html.slice(gridStart, gridEnd) +
  html.slice(statusStart, statusEnd) + html.slice(start, end) + '\nreturn renderExtensionDashboard;'
)(document, translations, 'fr', { extensions: [{
  id: 'hcsr04', name: 'HC-SR04 Hopper Level', values: [
    { key: 'fill_percent', label: 'Fill', unit: '%' },
    { key: 'low_level', label: 'Low pellet level', is_binary: true }
  ]
}] }, String);

const hopper = { enabled: true, running: true, status: 'ok', values: { fill_percent: 0, low_level: true } };
const state = { extensions: { hcsr04: hopper } };
render(state);
assert.match(host.innerHTML, /Niveau de la trémie \(HC-SR04\)/);
assert.match(host.innerHTML, /Niveau: <b>0\.0<\/b>/);
assert.match(host.innerHTML, /Niveau de pellets bas/);
assert.equal(extensionCard.style.gridRowEnd, 'span 62');

hopper.status = 'no valid echo';
hopper.values = { fill_percent: null, low_level: null };
render(state);
assert.equal(status.textContent, '(Aucun écho valide)');
assert.match(host.innerHTML, /Niveau: <b>--<\/b>/);
assert.doesNotMatch(host.innerHTML, /Niveau de pellets bas/);

hopper.status = 'ok';
hopper.values = { fill_percent: 100, low_level: false };
render(state);
assert.match(host.innerHTML, /Niveau: <b>100\.0<\/b>/);
assert.doesNotMatch(host.innerHTML, /Niveau de pellets bas/);

render({});
assert.equal(host.innerHTML, '');
console.log('HC-SR04 extension dashboard tests passed');
