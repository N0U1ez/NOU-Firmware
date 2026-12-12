// Runs site/assets/js/app.js against a tiny fake DOM. Usage: node tools/site/test_app.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const code = fs.readFileSync(path.join(__dirname, '..', '..', 'site', 'assets', 'js', 'app.js'), 'utf8');

const IDS = ['notice-unsupported', 'notice-insecure', 'notice-nobuild', 'notice-noloader', 'install-area', 'facts', 'release-line',
  'fact-version', 'fact-size', 'fact-built', 'fact-commit', 'fact-sha', 'bin-link', 'manual-bin', 'manual-file', 'copy-sha'];

function run(opts) {
  const els = {};
  IDS.forEach(id => { els[id] = { id, hidden: true, textContent: '', attrs: {}, listeners: {},
    setAttribute(k, v) { this.attrs[k] = v; }, addEventListener(t, f) { this.listeners[t] = f; } }; });
  els['release-line'].hidden = false;
  const defined = opts.elementDefined;
  const sandbox = {
    document: { getElementById: id => els[id] || null },
    navigator: Object.assign({}, opts.serial ? { serial: {} } : {}, { clipboard: { writeText: () => Promise.resolve() } }),
    window: { isSecureContext: opts.secure, customElements: {
      whenDefined: () => defined ? Promise.resolve() : new Promise(() => {}),
      get: () => defined ? function () {} : undefined } },
    fetch: () => opts.release === 'fail' ? Promise.reject(new Error('x')) : Promise.resolve({ ok: true, json: () => Promise.resolve(opts.release) }),
    setTimeout: (f, ms) => { if (ms === 4000 && !defined) f(); return 0; },
    Promise, isFinite, String, RegExp, Object, Error,
  };
  sandbox.window.customElements.whenDefined = sandbox.window.customElements.whenDefined;
  sandbox.customElements = sandbox.window.customElements;
  vm.runInNewContext(code, sandbox);
  return new Promise(res => setImmediate(() => setImmediate(() => res(els))));
}

const REL = { available: true, version: '0.2.0-dev', file: 'nou-firmware-0.2.0-dev-esp32s3.bin', size: 1572864, sha256: 'ab'.repeat(32), built: '2026-12-10', commit: '0123456789abcdef' };
let failed = 0;
function expect(name, cond) { if (!cond) { failed++; console.log('FAIL  ' + name); } else console.log('ok    ' + name); }

(async () => {
  let e = await run({ serial: true, secure: true, elementDefined: true, release: REL });
  expect('supported + build: installer visible', e['install-area'].hidden === false);
  expect('supported + build: no warnings', e['notice-unsupported'].hidden && e['notice-insecure'].hidden && e['notice-nobuild'].hidden && e['notice-noloader'].hidden);
  expect('release line text', e['release-line'].textContent.indexOf('0.2.0-dev') >= 0 && e['release-line'].textContent.indexOf('1.50 MB') >= 0);
  expect('facts shown with sha', e['facts'].hidden === false && e['fact-sha'].textContent === REL.sha256);
  expect('commit shortened', e['fact-commit'].textContent === '0123456789ab');
  expect('manual link set', e['bin-link'].attrs.href === 'firmware/' + REL.file && e['manual-bin'].hidden === false);

  e = await run({ serial: false, secure: true, elementDefined: true, release: REL });
  expect('no Web Serial: warning shown, installer hidden', e['notice-unsupported'].hidden === false && e['install-area'].hidden === true);

  e = await run({ serial: true, secure: false, elementDefined: true, release: REL });
  expect('insecure context: warning shown, installer hidden', e['notice-insecure'].hidden === false && e['install-area'].hidden === true);

  e = await run({ serial: true, secure: true, elementDefined: true, release: { available: false } });
  expect('no build: notice shown, installer hidden', e['notice-nobuild'].hidden === false && e['install-area'].hidden === true && e['facts'].hidden === true);

  e = await run({ serial: true, secure: true, elementDefined: true, release: 'fail' });
  expect('release.json unreachable behaves like "no build"', e['notice-nobuild'].hidden === false);

  e = await run({ serial: true, secure: true, elementDefined: true, release: Object.assign({}, REL, { file: '../../evil.bin' }) });
  expect('path-traversal file name rejected', e['notice-nobuild'].hidden === false && !e['bin-link'].attrs.href);

  e = await run({ serial: true, secure: true, elementDefined: true, release: Object.assign({}, REL, { file: 'x.bin"><script>' }) });
  expect('markup in file name rejected', e['notice-nobuild'].hidden === false);

  e = await run({ serial: true, secure: true, elementDefined: false, release: REL });
  expect('installer component missing: error shown, installer hidden', e['notice-noloader'].hidden === false && e['install-area'].hidden === true);

  process.exit(failed ? 1 : 0);
})();
