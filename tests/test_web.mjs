// Exercise the page and the built WebAssembly module without network access or npm dependencies.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { setTimeout as delay } from 'node:timers/promises';
import vm from 'node:vm';

const read = path => readFileSync(new URL(path, import.meta.url));
const fixture = v => read(`verified-saves/MrKat-Save/v${v}/${v === 7 ? 'Polished Crystal' : 'patched_save'}.sav`);
const build = name => read('../build/' + name);
const downloads = [];
const blobs = new Map();
const readers = [];

// Only the controls used by the page are needed. Keep file reads pending to
// simulate a second selection or reset before the first read completes.
class Element {
	files = [];
	style = {};
	dataset = {};
	children = [];
	classList = { add() {}, remove() {} };
	set value(v) { this._value = v; if (!v) this.files = []; }
	get value() { return this._value; }
	get selectedOptions() { return this.children.slice(0, 1); }
	setAttribute(key, value) { this.dataset[key.replace('data-', '')] = String(value); }
	addEventListener(type, handler) { this['on' + type] = handler; }
	replaceChildren() { this.children = []; }
	appendChild(child) { this.children.push(child); }
	querySelector() { return new Element(); }
	click() { downloads.push([this.download, blobs.get(this.href)]); }
}
const controls = new Map();
function control(id) {
	if (!controls.has(id)) controls.set(id, new Element());
	return controls.get(id);
}
const input = control('oldSave');
const target = control('targetVersion');
const manual = control('manualDownloadButton');
function select(version, name = 'player.srm', data = fixture(version)) {
	input.files = [{ name, size: data.length, data }];
	input.onchange();
}
const location = new URL('https://localhost/polished-save-patcher/');
const document = {
	body: new Element(), baseURI: location.href,
	currentScript: { src: new URL('polished_save_patcher.js', location).href },
	getElementById: control, querySelector: control, createElement: () => new Element()
};
// Exercise the loader's actual URL and streaming path without network access.
// Newer Emscripten builds can omit support for Module.wasmBinary.
async function fetchBuildAsset(url) {
	const name = 'polished_save_patcher.wasm';
	assert.equal(new URL(url, location).href, new URL(name, location).href);
	return new Response(build(name), { headers: { 'Content-Type': 'application/wasm' } });
}
const page = vm.createContext({
	document, location, fetch: fetchBuildAsset, console, TextEncoder, TextDecoder, setTimeout, clearTimeout, performance, Blob,
	URL: class extends URL {
		static createObjectURL(blob) { const url = super.createObjectURL(blob); blobs.set(url, blob); return url; }
		static revokeObjectURL(url) { blobs.delete(url); super.revokeObjectURL(url); }
	},
	FileReader: class {
		readAsArrayBuffer(file) { readers.push(() => this.onload({ target: { result: file.data } })); }
	}
});
page.window = page;
const html = build('index.html').toString();
assert.doesNotMatch(html, /developerCode|testingUnlocked|testing only/i);
for (const [, script] of html.matchAll(/<script>([\s\S]*?)<\/script>/g)) {
	vm.runInContext(script, page);
}
select(7); // The file picker can finish before WebAssembly loads.
assert.equal(control('patchButton').disabled, true);
assert.equal(readers.length, 0);
const module = page.Module;
const ready = new Promise((resolve, reject) => {
	const initialized = module.onRuntimeInitialized;
	module.onRuntimeInitialized = () => { initialized(); resolve(); };
	module.onAbort = reject;
});
vm.runInContext(build('polished_save_patcher.js').toString(), page, { filename: 'patcher.js' });
await ready;
readers.shift()();
const targets = () => target.children.map(o => o.value);
assert.deepEqual(control('supportedVersions').children.at(-1).children.map(td => td.textContent), ['11', '3.3.0']);
assert.deepEqual(targets(), ['11', '10', '9', '8']);
page.patchSave();
await delay(5);
assert.equal(downloads.length, 1);
assert.equal(downloads[0][0], 'patched_save.srm');
const upgraded = Buffer.from(await downloads[0][1].arrayBuffer());
assert.deepEqual(upgraded, upgrade(fixture(7), 11));
assert.equal(manual.disabled, false);

select(9);
assert.equal(manual.disabled, true);
assert.equal(blobs.size, 0);
page.manualDownload();
select(10);
readers.pop()();
readers.pop()(); // The late v9 read must not replace v10.
assert.deepEqual(targets(), ['11']);
assert.equal(target.children[0].textContent, 'Version 11 (3.3.0)');
assert.equal(target.disabled, false);
assert.equal(control('patchButton').disabled, false);
page.patchSave();
await delay(5);
assert.equal(downloads.length, 2);
assert.deepEqual(Buffer.from(await downloads[1][1].arrayBuffer()), upgrade(fixture(10), 11));

select(11, 'already-patched.sav', upgraded);
readers.pop()();
assert.match(control('currentVersion').textContent, /11 \(3\.3\.0\)/);
assert.equal(target.disabled, true);
assert.equal(control('patchButton').disabled, true);
assert.match(target.children[0].textContent, /latest save version/);
page.patchSave();

for (const [version, normal, repairs] of [[9, ['11', '10'], [2, 3, 4, 5, 6]], [8, ['11', '10', '9'], [1]]]) {
	select(version);
	readers.pop()();
	assert.deepEqual(targets(), normal);
	control('advancedToggle').checked = true;
	page.toggleAdvancedMode();
	assert.deepEqual(target.children.map(o => Number(o.dataset.devtype)), [...normal.map(() => 0), ...repairs]);
	assert.equal(target.children[0].value, '11');
	control('advancedToggle').checked = false;
	page.toggleAdvancedMode();
	assert.deepEqual(targets(), normal);
}
page.patchSave();
control('resetButton').onclick();
await delay(5);
assert.equal(downloads.length, 2);
assert.equal(control('patchButton').disabled, true);
assert.equal(module.FS.analyzePath('/old_save.sav').exists, false);

// Use the same expected bytes as the native CLI, then compare each direct
// upgrade to v11 with one staged through the historical target.
function upgrade(input, version) {
	module.FS.writeFile('/in.sav', input);
	assert.equal(module.patch_save_js('/in.sav', '/out.sav', version, 0).success, true);
	assert.equal(module.get_save_version('/out.sav'), version);
	assert.deepEqual(Buffer.from(module.FS.readFile('/in.sav')), input);
	return Buffer.from(module.FS.readFile('/out.sav'));
}
for (const test of JSON.parse(read('verified_save_manifest.json'))) {
	const source = read('../' + test.input);
	const expected = read('../' + test.expected);
	assert.deepEqual(upgrade(source, test.target_version), expected, test.name);
	assert.deepEqual(upgrade(source, 11), upgrade(expected, 11), test.name + ' then v11');
}

// Exercise the public bindings directly, including the six one-off repairs.
function gameData(save, version, prefix) {
	const symbols = read(`../resources/version${version}/version${version}.sym`).toString();
	function address(name) {
		const [, bank, address] = symbols.match(new RegExp(`^([a-f0-9]+):([a-f0-9]+) ${name}$`, 'mi'));
		return parseInt(bank, 16) * 0x2000 + parseInt(address, 16) - 0xa000;
	}
	const data = save.subarray(address(prefix + 'GameData'), address(prefix + 'GameDataEnd'));
	const checksum = address(prefix + 'Checksum');
	const player = name => address(prefix + 'PlayerData') + address(name) - address('wPlayerData');
	return { data, checksum, player };
}
const sum = data => data.reduce((total, byte) => total + byte, 0) & 0xffff;
function checkCopies(result, version) {
	const [primary, backup] = ['s', 'sBackup'].map(prefix => {
		const { data, checksum } = gameData(result, version, prefix);
		assert.equal(result.readUInt16LE(checksum), sum(data));
		return data;
	});
	assert.deepEqual(primary, backup);
}
checkCopies(upgraded, 11);

// Simulate losing all three fossils at Pewter. Recovery should produce the
// same save as upgrading the untouched fixture with all pickups available.
const lost = fixture(10);
for (const prefix of ['s', 'sBackup']) {
	const { data, checksum, player } = gameData(lost, 10, prefix);
	for (const bit of [1936, 1937, 123]) lost[player('wEventFlags') + (bit >> 3)] |= 1 << (bit & 7);
	lost.writeUInt16LE(sum(data), checksum);
}
const normal = upgrade(fixture(10), 11);
const log = control('output').children;
const start = log.length;
assert.deepEqual(upgrade(lost, 11), normal);
const messages = log.slice(start).map(line => line.textContent).join('\n');
assert.match(messages, /Helix Fossil.*Mt\. Moon B2F/);
assert.match(messages, /Dome Fossil.*Mt\. Moon B2F/);
assert.match(messages, /Old Amber.*Pewter City/);

for (const [version, type] of [[7, 0], [8, 1], [9, 2], [9, 3], [9, 4], [9, 5], [9, 6]]) {
	const dest = type ? version : 11;
	const inputSave = fixture(version);
	// Even a repair with nothing to change must replace stale, checksum-valid recovery data.
	const backup = gameData(inputSave, version, 'sBackup');
	backup.data[0] ^= 0xff;
	inputSave.writeUInt16LE(sum(backup.data), backup.checksum);
	module.FS.writeFile('/in.sav', inputSave);
	assert.equal(module.patch_save_js('/in.sav', '/out.sav', dest, type).success, true);
	const result = Buffer.from(module.FS.readFile('/out.sav'));
	assert.equal(module.get_save_version('/out.sav'), dest);
	checkCopies(result, dest);
	assert.equal(gameData(result, dest, 's').data[0], gameData(inputSave, version, 's').data[0]);
	assert.deepEqual(Buffer.from(module.FS.readFile('/in.sav')), inputSave);
	assert.equal(module.patch_save_js('/in.sav', '/', dest, type).success, false);
}
console.log('WebAssembly, download lifecycle, target visibility and repairs passed.');
