/* NOU Firmware website: shows the current build and decides whether the install button can work.
   No third-party code, no storage, no cookies, no tracking. All page text is set with textContent. */
(function () {
  'use strict';
  var doc = document;

  function $(id) { return doc.getElementById(id); }
  function setHidden(id, hidden) { var el = $(id); if (el) el.hidden = hidden; }
  function setText(id, text) { var el = $(id); if (el) el.textContent = text; }

  function fmtSize(n) {
    if (typeof n !== 'number' || !isFinite(n) || n <= 0) return '';
    if (n < 1024 * 1024) return (n / 1024).toFixed(0) + ' KB';
    return (n / (1024 * 1024)).toFixed(2) + ' MB';
  }

  var supported = typeof navigator !== 'undefined' && 'serial' in navigator;
  var secure = typeof window !== 'undefined' && window.isSecureContext === true;

  setHidden('notice-unsupported', supported);
  setHidden('notice-insecure', secure);

  function showInstaller() {
    setHidden('install-area', false);
    var ce = window.customElements;
    if (!ce || typeof ce.whenDefined !== 'function') { setHidden('notice-noloader', false); return; }
    var timeout = new Promise(function (resolve) { setTimeout(resolve, 4000); });
    Promise.race([ce.whenDefined('esp-web-install-button'), timeout]).then(function () {
      if (!ce.get('esp-web-install-button')) {
        setHidden('install-area', true);
        setHidden('notice-noloader', false);
      }
    });
  }

  function applyRelease(rel) {
    var ok = !!rel && rel.available === true && /^[A-Za-z0-9._-]+\.bin$/.test(String(rel.file || ''));
    if (!ok) {
      setText('release-line', 'No firmware build has been published yet.');
      setHidden('notice-nobuild', false);
      setHidden('install-area', true);
      setHidden('facts', true);
      return;
    }
    var size = fmtSize(rel.size);
    setText('release-line', 'Version ' + rel.version + (size ? ' \u00b7 ' + size : '') + (rel.built ? ' \u00b7 built ' + rel.built : ''));
    setText('fact-version', String(rel.version));
    setText('fact-size', size);
    setText('fact-built', String(rel.built || ''));
    setText('fact-commit', String(rel.commit || '').slice(0, 12));
    setText('fact-sha', String(rel.sha256 || ''));
    setHidden('facts', false);
    var link = $('bin-link');
    if (link) {
      link.setAttribute('href', 'firmware/' + rel.file);
      link.setAttribute('download', rel.file);
      setHidden('manual-bin', false);
    }
    setText('manual-file', rel.file);
    setHidden('notice-nobuild', true);
    if (supported && secure) showInstaller();
    else setHidden('install-area', true);
  }

  function loadRelease() {
    if (typeof fetch !== 'function') { applyRelease(null); return; }
    fetch('firmware/release.json', { cache: 'no-store', credentials: 'omit' })
      .then(function (r) { if (!r.ok) throw new Error('http ' + r.status); return r.json(); })
      .then(applyRelease)
      .catch(function () { applyRelease(null); });
  }

  var copy = $('copy-sha');
  if (copy) {
    copy.addEventListener('click', function () {
      var sha = ($('fact-sha') || {}).textContent || '';
      if (!sha || !navigator.clipboard) return;
      navigator.clipboard.writeText(sha).then(function () {
        copy.textContent = 'Copied';
        setTimeout(function () { copy.textContent = 'Copy'; }, 1600);
      }, function () { /* clipboard refused: nothing to do */ });
    });
  }

  loadRelease();
})();
