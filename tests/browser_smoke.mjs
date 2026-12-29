// Dependency-free CDP regression. Invoked by make test ARGS=--web.
import { writeFile, readFile, mkdir } from 'node:fs/promises';
import assert from 'node:assert/strict';

const [debugPort, url, output] = process.argv.slice(2);
const downloadDirectory = `${output}/downloads-${Date.now()}`;
await mkdir(downloadDirectory, { recursive: true });
const targets = await (await fetch(`http://127.0.0.1:${debugPort}/json/list`)).json();
const socket = new WebSocket(targets.find(target => target.type === 'page').webSocketDebuggerUrl);
await new Promise((resolve, reject) => { socket.onopen = resolve; socket.onerror = reject; });
let sequence = 0;
const pending = new Map(), errors = [];
socket.onmessage = event => {
  const message = JSON.parse(event.data);
  if (message.method === 'Runtime.exceptionThrown') errors.push(message.params.exceptionDetails.text);
  if (message.id) {
    const request = pending.get(message.id);
    pending.delete(message.id);
    message.error ? request.reject(message.error) : request.resolve(message.result);
  }
};
function send(method, params = {}) {
  return new Promise((resolve, reject) => {
    const id = ++sequence;
    if (method !== 'Runtime.evaluate') console.log(`BROWSER / ${method}`);
    const timer = setTimeout(() => reject(new Error(`CDP timeout: ${method}`)), 15000);
    pending.set(id, { resolve: result => { clearTimeout(timer); resolve(result); }, reject: error => { clearTimeout(timer); reject(error); } });
    socket.send(JSON.stringify({ id, method, params }));
  });
}
async function evaluate(expression) {
  const result = await send('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
  if (result.exceptionDetails) throw new Error(JSON.stringify(result.exceptionDetails));
  return result.result.value;
}
async function until(expression) {
  const deadline = Date.now() + 20000;
  while (Date.now() < deadline) {
    if (await evaluate(expression)) return;
    await new Promise(resolve => setTimeout(resolve, 100));
  }
  throw new Error(`Browser condition timed out: ${expression}`);
}
try {
  const catalogue = await (await fetch(`${url}/profiles.json`, { signal: AbortSignal.timeout(15000) })).json();
  const profileCount = catalogue.profiles.length;
  const forge = catalogue.profiles.find(profile => profile.id === 'forge');
  assert.ok(forge, 'the workshop declares Forge');
  await send('Runtime.enable');
  await send('Page.enable');
  await send('Browser.setDownloadBehavior', { behavior: 'allow', downloadPath: downloadDirectory });
  await send('Emulation.setDeviceMetricsOverride', { width: 1440, height: 1000, deviceScaleFactor: 1, mobile: false });
  await send('Page.navigate', { url });
  await until(`document.querySelectorAll('[data-profile]').length === ${profileCount}`);
  assert.match(await evaluate(`document.querySelector('#catalogue-status').textContent`), new RegExp(`${profileCount} declared profiles`));
  assert.equal(await evaluate(`new RegExp(document.querySelector('#fork-id').pattern, 'v').test('my-workshop')`), true);
  assert.equal(await evaluate(`getComputedStyle(document.querySelector('.metric-table tbody tr')).display`), 'table-row');
  assert.equal(await evaluate(`getComputedStyle(document.querySelector('.fork-form')).display`), 'grid');
  await evaluate(`document.querySelector('[data-profile="forge"]').click()`);
  assert.equal(await evaluate(`document.querySelector('#build-command').textContent`), 'make iso PROFILE=forge');
  assert.equal(await evaluate(`document.querySelector('#profile-stats .stat-value').textContent`), String(forge.manifest.packages.length));
  const machineValues = await evaluate(`Array.from(document.querySelectorAll('#profile-stats .stat-value'), item => item.textContent)`);
  for (const value of Object.values(forge.manifest.machine)) assert.ok(machineValues.includes(value), `machine policy is visible: ${value}`);
  await evaluate(`document.querySelector('[data-filter="console"]').click()`);
  assert.equal(await evaluate(`document.querySelectorAll('[data-profile]').length`), catalogue.profiles.filter(profile => !profile.manifest.desktop).length);
  await evaluate(`document.querySelector('[data-filter="all"]').click(); const search = document.querySelector('#profile-search'); search.value = 'studio'; search.dispatchEvent(new Event('input'))`);
  assert.equal(await evaluate(`document.querySelectorAll('[data-profile]').length`), 3, 'search retains ancestors');
  assert.equal(await evaluate('document.compatMode'), 'CSS1Compat', 'landing page needs a standards-mode doctype');
  await evaluate(`document.querySelector('#profile-search').value = ''; document.querySelector('#profile-search').dispatchEvent(new Event('input')); document.querySelector('[data-profile="pixel"]').click()`);
  // Capture the exact exported Monad file while retaining normal Blob behavior.
  await evaluate(`const original = URL.createObjectURL; URL.createObjectURL = blob => { blob.text().then(text => { window.exportedSource = text; }); return original(blob); }; document.querySelector('#fork-name').value = 'Browser test'; document.querySelector('#fork-id').value = 'browser-test'; document.querySelector('#fork-packages').value = 'gdb strace'; document.querySelector('#fork-form').requestSubmit()`);
  await until(`Boolean(window.exportedSource)`);
  assert.match(await evaluate(`document.querySelector('#fork-feedback').textContent`), /Exported profiles.mon/);
  assert.equal(await evaluate(`document.querySelectorAll('[data-profile]').length`), profileCount + 1);
  let downloaded;
  const downloadDeadline = Date.now() + 10000;
  while (Date.now() < downloadDeadline) {
    try { downloaded = await readFile(`${downloadDirectory}/profiles.mon`, 'utf8'); break; }
    catch { await new Promise(resolve => setTimeout(resolve, 100)); }
  }
  assert.equal(downloaded, await evaluate('window.exportedSource'), 'browser download matches exported Monad');
  await writeFile(`${output}/exported-profiles.mon`, downloaded);
  const desktop = await send('Page.captureScreenshot', { captureBeyondViewport: true });
  await writeFile(`${output}/website-desktop.png`, Buffer.from(desktop.data, 'base64'));
  await send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true });
  assert.equal(await evaluate('document.documentElement.scrollWidth <= window.innerWidth'), true, 'mobile page overflows');
  const mobile = await send('Page.captureScreenshot', { captureBeyondViewport: true });
  await writeFile(`${output}/website-mobile.png`, Buffer.from(mobile.data, 'base64'));
  assert.deepEqual(errors, [], 'uncaught browser errors');
  console.log('PASS / catalogue, selection, filters, search, fork export, desktop and mobile');
} finally {
  socket.close();
}
