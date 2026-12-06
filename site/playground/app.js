// Verifier playground: pick or write a protocol, edit its files, run the
// WebAssembly build of ftec-verify in a worker.

(() => {
  'use strict';

  // In the browser the verifier runs about 2.6 times slower than natively
  // (CB18 [[17,1,5]]: 121 s native, 310 s in WebAssembly).
  const WASM_SLOWDOWN = 2.6;
  const STORE_KEY = 'fpv-playground-v1';
  // The largest decision tree the playground draws, in tree nodes.
  const TREE_LIMIT = 1000;

  const $ = id => document.getElementById(id);
  const plist = $('plist'), tabs = $('tabs'), editor = $('editor'), entrySel = $('entry');
  const runBtn = $('run'), stopBtn = $('stop'), statusEl = $('status'), out = $('console');

  let bundled = [];                 // from protocols.json
  const workspaces = new Map();     // name -> { files, entry, custom, origin }
  let current = null;               // workspace name
  let currentFile = null;
  let worker = null, workerReady = false, running = false, timer = null;
  const treeView = $('tree-view');
  const outTabs = $('out-tabs'), cexView = $('cex-view'), cexSelect = $('cex-select');
  let cex = null;                   // the last run's --json-out, with its list of counterexamples

  // --- persistence (best effort; the page works without it) --------------------
  function load() {
    try { return JSON.parse(localStorage.getItem(STORE_KEY) || '{}'); } catch (_) { return {}; }
  }
  function save() {
    const data = {};
    for (const [name, ws] of workspaces) {
      if (ws.custom || ws.edited) data[name] = { files: ws.files, entry: ws.entry, custom: ws.custom };
    }
    try { localStorage.setItem(STORE_KEY, JSON.stringify(data)); } catch (_) { /* full or blocked */ }
  }

  // --- helpers ---------------------------------------------------------------------
  function human(seconds) {
    if (seconds < 1) return 'under a second';
    if (seconds < 90) return `about ${Math.round(seconds)} s`;
    if (seconds < 5400) return `about ${Math.round(seconds / 60)} min`;
    return `about ${(seconds / 3600).toFixed(1)} h`;
  }
  // The three verdicts of the results page's table run, worded as there:
  // circuit validity, protocol validity, correctability. Each is
  // [text, good]; a protocol without a run falls back to tests/expected.txt.
  function verdictsOf(p) {
    const v = p.verdicts;
    if (!v) { const e = verdictOf(p); return e ? [[e.text, e.good]] : []; }
    if (v.status && v.status !== 'ok' && v.failures === undefined) return [[v.status.replace(/\s*\(.*$/, ''), false]];
    const out = [];
    const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;
    if (v.circuit_valid !== undefined) {
      out.push(v.circuit_valid
        ? [v.circuit_warnings ? `circuits valid (${plural(v.circuit_warnings, 'sign warning')})` : 'circuits valid', true]
        : [`circuits: ${plural(v.circuit_problems, 'problem')}`, false]);
    }
    if (v.invalid_paths !== undefined && v.flag_bugs !== undefined) {
      const bugs = [];
      if (v.invalid_paths) bugs.push(plural(v.invalid_paths, 'control-flow bug path'));
      if (v.flag_bugs) bugs.push(plural(v.flag_bugs, 'flag bug'));
      out.push(bugs.length ? [`protocol not valid (${bugs.join(', ')})`, false] : ['protocol valid', true]);
    }
    if (v.failures !== undefined) {
      out.push(v.failures === 0 ? ['correctable', true]
        : [`not correctable (${plural(v.failures, 'path')} fail, t = ${v.min_t})`, false]);
    }
    return out;
  }
  function circuitsInvalid(p) { return !!(p.verdicts && p.verdicts.circuit_valid === false); }
  function outOfMemory(p) { return !!(p.verdicts && /memory/.test(p.verdicts.status || '')); }
  function verdictOf(p) {
    if (!p.expected) return null;
    const failures = /failures=(\d+)/.exec(p.expected);
    const minT = /min_t=(-?\d+)/.exec(p.expected);
    if (!failures) return null;
    const invalid = /invalid=(\d+)/.exec(p.expected);
    if (failures[1] !== '0') return { good: false, text: `not correctable at t = ${minT ? minT[1] : '?'}` };
    if (!invalid) return { good: true, text: 'correctable' };
    if (invalid[1] !== '0') return { good: false, text: 'control-flow bugs' };
    const flagBugs = /flagbugs=(\d+)/.exec(p.expected);
    if (flagBugs && flagBugs[1] !== '0') return { good: false, text: 'flag bugs' };
    return { good: true, text: 'fault tolerant' };
  }
  function codeOf(files, entry) {
    const m = /\[\[\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\]\]/.exec(files[entry] || '');
    return m ? `[[${m[1]},${m[2]},${m[3]}]]` : '';
  }
  function el(tag, props, ...children) {
    const e = document.createElement(tag);
    Object.assign(e, props || {});
    for (const c of children) e.append(c);
    return e;
  }

  // --- protocol list -------------------------------------------------------------
  function renderList() {
    plist.textContent = '';
    const groups = [
      ['Distance 3, instant', bundled.filter(p => p.d <= 3)],
      ['Distance 5 and 7, minutes to hours', bundled.filter(p => p.d > 3)],
    ];
    for (const [title, items] of groups) {
      plist.append(el('h3', { textContent: title }));
      for (const p of items) plist.append(listButton(p.name, p));
    }
    const mine = [...workspaces.values()].filter(ws => ws.custom);
    plist.append(el('h3', { textContent: 'Your protocols' }));
    if (!mine.length) {
      plist.append(el('p', { className: 'notice', textContent: 'Choose New or Add files to bring your own .fpdl and .qasm files.' }));
    }
    for (const ws of mine) {
      const item = el('div', { className: 'plist-item' });
      const del = el('button', { type: 'button', className: 'plist-del', textContent: '×', title: 'Delete this protocol' });
      del.setAttribute('aria-label', 'Delete ' + ws.name);
      del.addEventListener('click', () => deleteCustom(ws.name));
      item.append(listButton(ws.name, null), del);
      plist.append(item);
    }
  }

  // Remove one of the user's own protocols from this browser.
  function deleteCustom(name) {
    const ws = workspaces.get(name);
    if (!ws || !ws.custom) return;
    if (!confirm(`Delete ${name}? Its files are removed from this browser and cannot be recovered.`)) return;
    flushEditor();
    workspaces.delete(name);
    save();
    if (current === name) {
      const next = bundled[0] ? bundled[0].name : [...workspaces.keys()][0];
      if (next) select(next); else { current = null; renderList(); }
    } else {
      renderList();
    }
  }

  function listButton(name, p) {
    const ws = workspaces.get(name);
    const b = el('button', { type: 'button' });
    b.setAttribute('aria-pressed', String(name === current));
    b.append(name);
    const meta = el('span', { className: 'meta' });
    if (p) {
      meta.append(`[[${p.n},${p.k},${p.d}]]`);
      for (const [text, good] of verdictsOf(p)) {
        meta.append(', ');
        meta.append(el('span', { className: good ? 'good' : 'bad', textContent: text }));
      }
      if (p.native_seconds === null) meta.append(outOfMemory(p) ? '' : p.verdicts ? ', did not finish natively' : ', not run with the current checks');
      else if (p.native_seconds >= 1) meta.append(`, ${human(p.native_seconds * WASM_SLOWDOWN)} here`);
      if (ws && ws.edited) meta.append(', edited');
    } else {
      meta.append(codeOf(ws.files, ws.entry) || 'your files');
    }
    b.append(meta);
    b.addEventListener('click', () => select(name));
    return b;
  }

  // --- workspace -----------------------------------------------------------------
  function select(name) {
    flushEditor();
    current = name;
    const ws = workspaces.get(name);
    const names = Object.keys(ws.files);
    currentFile = names.includes(ws.entry) ? ws.entry : names[0] || null;
    $('ws-title').textContent = name;
    $('reset').hidden = ws.custom;
    renderList();
    renderTabs();
    renderEntry();
    renderEstimate();
    lastTree = '';
    scheduleTree(0);
    try { history.replaceState(null, '', '?p=' + encodeURIComponent(name)); } catch (_) { /* file:// */ }
  }

  function renderTabs() {
    const ws = workspaces.get(current);
    tabs.textContent = '';
    const names = Object.keys(ws.files).sort((a, b) =>
      (b.endsWith('.fpdl') - a.endsWith('.fpdl')) || a.localeCompare(b));
    for (const name of names) {
      const t = el('button', { type: 'button', title: 'Double-click to rename' });
      t.setAttribute('role', 'tab');
      t.setAttribute('aria-selected', String(name === currentFile));
      t.append(name);
      const x = el('span', { className: 'close', textContent: '×', title: 'Remove ' + name });
      x.setAttribute('aria-label', 'Remove ' + name);
      x.addEventListener('click', ev => { ev.stopPropagation(); removeFile(name); });
      t.append(x);
      t.addEventListener('click', () => { flushEditor(); currentFile = name; renderTabs(); });
      t.addEventListener('dblclick', () => renameFile(t, name));
      tabs.append(t);
    }
    editor.value = currentFile ? ws.files[currentFile] : '';
    editor.disabled = !currentFile;
    editor.placeholder = currentFile ? '' : 'No files yet. Add files or create a new one.';
  }

  function renderEntry() {
    const ws = workspaces.get(current);
    entrySel.textContent = '';
    const fpdls = Object.keys(ws.files).filter(n => n.endsWith('.fpdl')).sort();
    for (const n of fpdls) entrySel.append(el('option', { value: n, textContent: n }));
    if (!fpdls.includes(ws.entry)) ws.entry = fpdls[0] || null;
    if (ws.entry) entrySel.value = ws.entry;
    updateRunButton();
    scheduleTree();
  }

  function renderEstimate() {
    const p = bundled.find(b => b.name === current);
    const note = $('estimate');
    note.className = 'notice';
    if (!p) { note.textContent = 'Files stay in this browser. The .fpdl file’s relative paths resolve against the files listed here.'; return; }
    if (circuitsInvalid(p)) {
      note.className = 'notice warn';
      note.textContent = 'These circuits are not valid, so the verifier stops after the circuit check. Run it to see why; tick “Skip the circuit check” to verify the circuits as written anyway (that is how the protocol validity and correctability listed for it were found).';
    } else if (p.native_seconds === null) {
      note.className = 'notice warn';
      note.textContent = outOfMemory(p)
        ? `This protocol ran out of memory natively (${p.verdicts.status}). It will run out of memory here too.`
        : p.verdicts ? 'This protocol did not finish natively. It will very likely run out of time or memory here.'
        : 'This protocol has not been run with the current checks. Natively it took about an hour, so it is very likely too large for the browser.';
    } else if (p.native_seconds >= 60) {
      note.className = 'notice warn';
      note.textContent = `Expect ${human(p.native_seconds * WASM_SLOWDOWN)} in the browser (${human(p.native_seconds)} natively). The page stays usable; Stop ends the run.`;
    } else {
      note.textContent = 'This protocol verifies in well under a second.';
    }
  }

  function flushEditor() {
    if (!current || !currentFile) return;
    const ws = workspaces.get(current);
    if (ws.files[currentFile] !== editor.value) {
      ws.files[currentFile] = editor.value;
      ws.edited = !ws.custom;
      save();
    }
  }

  function addFiles(list) {
    const ws = workspaces.get(current);
    const reads = [...list].map(f => f.text().then(text => [f.name, text]));
    Promise.all(reads).then(pairs => {
      flushEditor();
      let target = ws;
      if (!ws.custom) target = makeCustom();
      for (const [name, text] of pairs) target.files[name] = text;
      const fpdl = pairs.find(([n]) => n.endsWith('.fpdl'));
      if (fpdl) target.entry = fpdl[0];
      save();
      select(target.name);
      if (fpdl) { currentFile = fpdl[0]; renderTabs(); }
    });
  }

  function makeCustom() {
    let i = 1;
    while (workspaces.has(`my-protocol-${i}`)) i++;
    const ws = { name: `my-protocol-${i}`, files: {}, entry: null, custom: true };
    workspaces.set(ws.name, ws);
    return ws;
  }

  function newFile() {
    flushEditor();
    const ws = workspaces.get(current);
    const hasFpdl = Object.keys(ws.files).some(n => n.endsWith('.fpdl'));
    let base = hasFpdl ? 'circuit' : 'protocol', ext = hasFpdl ? '.qasm' : '.fpdl', i = 1;
    let name = base + ext;
    while (ws.files[name] !== undefined) name = `${base}${++i}${ext}`;
    ws.files[name] = ext === '.fpdl' ? FPDL_TEMPLATE : QASM_TEMPLATE;
    if (!ws.custom) ws.edited = true;
    currentFile = name;
    save();
    renderTabs(); renderEntry();
  }

  function removeFile(name) {
    flushEditor();
    const ws = workspaces.get(current);
    delete ws.files[name];
    if (!ws.custom) ws.edited = true;
    if (currentFile === name) currentFile = Object.keys(ws.files)[0] || null;
    save();
    renderTabs(); renderEntry(); renderList();
  }

  function renameFile(tab, oldName) {
    const input = el('input', { type: 'text', value: oldName });
    input.setAttribute('aria-label', 'New file name');
    tab.replaceWith(input);
    input.focus(); input.select();
    let done = false;
    const finish = commit => {
      if (done) return; done = true;
      const ws = workspaces.get(current);
      const name = input.value.trim();
      if (commit && name && name !== oldName && ws.files[name] === undefined && !name.includes('/')) {
        flushEditor();
        ws.files[name] = ws.files[oldName];
        delete ws.files[oldName];
        if (ws.entry === oldName) ws.entry = name;
        if (currentFile === oldName) currentFile = name;
        if (!ws.custom) ws.edited = true;
        save();
      }
      renderTabs(); renderEntry();
    };
    input.addEventListener('keydown', e => { if (e.key === 'Enter') finish(true); if (e.key === 'Escape') finish(false); });
    input.addEventListener('blur', () => finish(true));
  }

  function resetWorkspace() {
    const p = bundled.find(b => b.name === current);
    if (!p) return;
    workspaces.set(p.name, { name: p.name, files: { ...p.files }, entry: p.entry, custom: false });
    save();
    // select() first flushes the editor into the workspace, which would write
    // the discarded edit straight back: there is no open file to flush now.
    currentFile = null;
    select(p.name);
  }

  // --- running ---------------------------------------------------------------------
  function spawnWorker() {
    workerReady = false;
    worker = new Worker('worker.js');
    worker.onmessage = onWorkerMessage;
    worker.onerror = e => {
      line('error: ' + (e.message || 'the verifier failed to load'), 'err');
      finishRun('failed');
    };
  }

  function onWorkerMessage({ data }) {
    if (data.type === 'ready') {
      workerReady = true;
      if (statusEl.textContent.startsWith('Loading')) statusEl.textContent = 'Ready';
      updateRunButton();
    } else if (data.type === 'out') {
      let cls = data.err ? 'err' : '';
      if (/^\d+ unprotected path/.test(data.text) || /^(control-flow bugs|flag bugs\s*):\s*[1-9]/.test(data.text) || /^FTEC\s*: rejected/.test(data.text)) cls = 'bad';
      else if (/^no unprotected path found/.test(data.text) || /^(control-flow bugs|flag bugs\s*):\s*0 /.test(data.text) || /^FTEC\s*: accepted/.test(data.text)) cls = 'good';
      line(data.text, cls);
    } else if (data.type === 'done') {
      if (data.result) loadCounterexamples(data.result);
      line(`\n[exit ${data.rc}, ${(data.ms / 1000).toFixed(2)} s in the browser]`, 'sys');
      finishRun(data.rc === 0 ? 'Done' : 'Finished with errors');
    }
  }

  // --- the live decision tree -----------------------------------------------------
  // The tree of the protocol being edited (ftec-verify --tree), redrawn a moment
  // after every change. Each request gets a worker of its own (the verifier's
  // main is not re-entrant); a newer request supersedes an older one.
  let treeWorker = null, treeSeq = 0, treeTimer = null, lastTree = '';
  const treeNote = $('tree-note');
  function scheduleTree(delay = 450) {
    clearTimeout(treeTimer);
    treeTimer = setTimeout(updateTree, delay);
  }
  function snapshot() {
    const ws = current && workspaces.get(current);
    if (!ws) return null;
    const files = { ...ws.files };
    if (currentFile) files[currentFile] = editor.value;
    return { ws, files };
  }
  function updateTree() {
    const snap = snapshot();
    if (!snap || !snap.ws.entry) { showTreeNote('Add an .fpdl file to see its decision tree.'); return; }
    const seq = ++treeSeq;
    if (treeWorker) treeWorker.terminate();
    const w = treeWorker = new Worker('worker.js');
    const lines = [], errs = [];
    treeNote.dataset.state = 'busy';
    w.onerror = () => { if (seq === treeSeq) showTreeNote('The decision tree could not be drawn (the verifier failed to load).'); };
    w.onmessage = ({ data }) => {
      if (seq !== treeSeq) { w.terminate(); return; }
      if (data.type === 'ready') {
        w.postMessage({ files: snap.files, args: ['ftec-verify', '/w/' + snap.ws.entry, '--tree=' + TREE_LIMIT] });
      } else if (data.type === 'out') {
        (data.err ? errs : lines).push(data.text);
      } else if (data.type === 'done') {
        w.terminate();
        if (treeWorker === w) treeWorker = null;
        const text = lines.join('\n');
        let tree = null;
        if (data.rc === 0) { try { tree = JSON.parse(text); } catch (_) { /* not JSON */ } }
        if (!tree) {
          const why = (errs.concat(lines).find(l => /error/i.test(l)) || errs[0] || 'the protocol could not be read').replace(/^error:\s*/, '');
          showTreeNote('Not redrawn: ' + why, true);
          return;
        }
        treeNote.dataset.state = '';
        treeNote.textContent = '';
        treeNote.hidden = true;
        treeView.classList.remove('stale');
        if (text === lastTree && treeView.querySelector('svg')) return;   // unchanged: keep the view
        lastTree = text;
        window.DecisionTree.render(treeView, tree);
      }
    };
  }
  function showTreeNote(message, stale) {
    treeNote.hidden = false;
    treeNote.dataset.state = stale ? 'error' : '';
    treeNote.textContent = message;
    treeView.classList.toggle('stale', !!stale);
  }

  function line(text, cls) {
    const span = el('span', { textContent: text + '\n' });
    if (cls) span.className = cls;
    out.append(span);
    out.scrollTop = out.scrollHeight;
  }

  function updateRunButton() {
    const ws = current && workspaces.get(current);
    runBtn.disabled = running || !workerReady || !ws || !ws.entry;
  }

  function run() {
    flushEditor();
    const ws = workspaces.get(current);
    if (!ws || !ws.entry) return;
    const sat = $('backend').value === 'sat';
    const args = ['ftec-verify', '/w/' + ws.entry, sat ? '--backend=sat' : '--fqcv=' + $('fqcv').value];
    if ($('first').checked) args.push('--first');
    args.push('--json-out=/w/.result.json');
    if ($('skip-se').checked) args.push('--skip-circuit-check');
    if ($('no-input').checked) args.push('--no-input-errors');

    out.textContent = '';
    clearCounterexamples();
    setOutView('console');
    line('$ ' + args.filter(a => !a.startsWith('--json-out')).map(a => /[\s\[\]^]/.test(a) ? `"${a}"` : a).join(' ').replace('/w/', ''), 'sys');
    running = true;
    updateRunButton();
    stopBtn.disabled = false;
    const started = performance.now();
    statusEl.className = 'status running';
    const tick = () => { statusEl.textContent = `Running, ${((performance.now() - started) / 1000).toFixed(0)} s`; };
    tick();
    timer = setInterval(tick, 1000);
    worker.postMessage({ files: ws.files, args });
  }

  function finishRun(message) {
    clearInterval(timer);
    running = false;
    stopBtn.disabled = true;
    statusEl.className = 'status';
    statusEl.textContent = message;
    // Every run gets a fresh instance: start the next one now.
    if (worker) worker.terminate();
    spawnWorker();
    updateRunButton();
  }

  // The protocol's own files, .fpdl and .qasm, as one .zip (stored, no
  // compression), in a folder named after the protocol.
  const CRC_TABLE = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
    return t;
  })();
  const crc32 = bytes => { let c = 0xFFFFFFFF; for (const b of bytes) c = CRC_TABLE[(c ^ b) & 0xFF] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; };
  function zip(entries) {
    const enc = new TextEncoder(), parts = [], central = [];
    let offset = 0;
    const now = new Date();
    const time = (now.getHours() << 11) | (now.getMinutes() << 5) | (now.getSeconds() >> 1);
    const date = ((now.getFullYear() - 1980) << 9) | ((now.getMonth() + 1) << 5) | now.getDate();
    for (const [path, text] of entries) {
      const name = enc.encode(path), data = enc.encode(text), crc = crc32(data);
      const local = new DataView(new ArrayBuffer(30));
      local.setUint32(0, 0x04034b50, true); local.setUint16(4, 20, true); local.setUint16(6, 0x0800, true);
      local.setUint16(10, time, true); local.setUint16(12, date, true);
      local.setUint32(14, crc, true); local.setUint32(18, data.length, true); local.setUint32(22, data.length, true);
      local.setUint16(26, name.length, true);
      parts.push(local, name, data);
      const cen = new DataView(new ArrayBuffer(46));
      cen.setUint32(0, 0x02014b50, true); cen.setUint16(4, 20, true); cen.setUint16(6, 20, true); cen.setUint16(8, 0x0800, true);
      cen.setUint16(12, time, true); cen.setUint16(14, date, true);
      cen.setUint32(16, crc, true); cen.setUint32(20, data.length, true); cen.setUint32(24, data.length, true);
      cen.setUint16(28, name.length, true); cen.setUint32(42, offset, true);
      central.push(cen, name);
      offset += 30 + name.length + data.length;
    }
    const size = central.reduce((n, p) => n + p.byteLength, 0);
    const end = new DataView(new ArrayBuffer(22));
    end.setUint32(0, 0x06054b50, true); end.setUint16(8, entries.length, true); end.setUint16(10, entries.length, true);
    end.setUint32(12, size, true); end.setUint32(16, offset, true);
    return new Blob([...parts, ...central, end], { type: 'application/zip' });
  }
  function download(blob, filename) {
    const a = el('a', { href: URL.createObjectURL(blob), download: filename });
    document.body.append(a);
    a.click();
    setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
  }
  function exportProtocol() {
    flushEditor();
    const ws = workspaces.get(current);
    if (!ws) return;
    const base = (current || 'protocol').replace(/[^\w\[\],.^-]+/g, '_');
    const files = Object.keys(ws.files).filter(f => /\.(fpdl|qasm)$/i.test(f)).sort((a, b) => /\.fpdl$/i.test(b) - /\.fpdl$/i.test(a) || a.localeCompare(b));
    if (!files.length) { line('error: this protocol has no .fpdl or .qasm files to export', 'err'); return; }
    download(zip(files.map(f => [`${base}/${f}`, ws.files[f]])), base + '.zip');
  }

  // The protocol as one OpenQASM 3 program (ftec-verify --export-qasm), made
  // by a worker of its own so that it never waits for, or stops, a run.
  function exportQasm() {
    flushEditor();
    const ws = workspaces.get(current);
    if (!ws || !ws.entry) return;
    const btn = $('export-qasm');
    btn.disabled = true;
    btn.textContent = 'Exporting…';
    const w = new Worker('worker.js');
    const done = message => {
      w.terminate();
      btn.disabled = false;
      btn.textContent = 'Export QASM';
      if (message) line(message, 'err');
    };
    const logs = [];
    w.onerror = e => done('error: the exporter failed to load (' + (e.message || 'unknown') + ')');
    w.onmessage = ({ data }) => {
      if (data.type === 'ready') {
        w.postMessage({ files: ws.files, args: ['ftec-verify', '/w/' + ws.entry, '--export-qasm=/w/.export.qasm'] });
      } else if (data.type === 'out') {
        logs.push(data.text);
      } else if (data.type === 'done') {
        if (data.rc !== 0 || !data.exported) { done(logs.join('\n') || 'error: the export failed'); return; }
        const blob = new Blob([data.exported], { type: 'text/plain' });
        const a = el('a', { href: URL.createObjectURL(blob), download: (current || 'protocol').replace(/[^\w\[\],.^-]+/g, '_') + '.qasm' });
        document.body.append(a);
        a.click();
        setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
        done();
      }
    };
  }

  function stop() {
    if (!running) return;
    line('\n[stopped]', 'sys');
    finishRun('Stopped');
  }

  // --- counterexamples ---------------------------------------------------------------
  // After a run, every failure the verifier traced back (--json-out) can be
  // picked from a list: its path is lit up in the decision tree, and the
  // executions behind it are spelled out, with their faults drawn on the
  // circuits. A flag bug shows its circuit instead.
  const esc = t => String(t).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
  const subs = t => esc(t).replace(/\b([mf])(\d+)\b/g, '$1<sub>$2</sub>');
  const code = t => `<code>${esc(t)}</code>`;

  function clearCounterexamples() {
    cex = null;
    $('cex-tab').hidden = true;
    $('cex-visual').textContent = '';
    $('cex-detail').textContent = '';
    cexSelect.textContent = '';
  }

  function setOutView(view) {
    for (const b of outTabs.querySelectorAll('button')) b.setAttribute('aria-selected', String(b.dataset.view === view));
    out.hidden = view !== 'console';
    cexView.hidden = view !== 'cex';
    $('tree-pane').hidden = view !== 'tree';
    if (view === 'cex' && cex && !$('cex-visual').firstChild) showCounterexample(cexSelect.value);
  }
  outTabs.addEventListener('click', e => { const b = e.target.closest('button'); if (b) setOutView(b.dataset.view); });
  cexSelect.addEventListener('change', () => showCounterexample(cexSelect.value));

  function loadCounterexamples(text) {
    let data;
    try { data = JSON.parse(text); } catch (_) { return; }
    const items = [];
    (data.correctability || []).forEach((c, i) => items.push([`c${i}`, `Correctability · path ${c.path} · t = ${c.t}`]));
    (data.validity || []).forEach((v, i) => items.push([`v${i}`, `Control-flow bug · path ${v.path} (${v.action})`]));
    (data.flags || []).forEach((f, i) => items.push([`f${i}`, `Flag bug · ${f.se} is not ${f.k}-flag`]));
    if (!items.length) return;
    cex = data;
    for (const [value, label] of items) cexSelect.append(el('option', { value, textContent: label }));
    $('cex-count').textContent = `(${items.length})`;
    $('cex-tab').hidden = false;
  }

  function highlightOf(item, witnesses) {
    const nodes = new Set(item.chain);
    const values = new Map(), marks = new Map();
    for (const e of item.record) values.set(e.node, `m${e.step}=${e.s}` + (e.f ? ` f${e.step}=${e.f}` : ''));
    for (const [w, label, cls] of witnesses) {
      for (const f of (w && w.faults) || []) {
        const e = item.record[f.step - 1];
        if (!e) continue;
        const list = marks.get(e.node) || [];
        if (!list.some(m => m.label === label)) list.push({ label, cls });
        marks.set(e.node, list);
      }
    }
    return { nodes, values, marks };
  }

  function showTreeFor(item, title, witnesses) {
    const box = el('div', { className: 'tree-view inner' });
    $('cex-visual').append(box);
    const tree = cex.tree && !cex.tree.too_large ? cex.tree : item.chain_tree;
    if (!tree) { box.textContent = 'No decision tree to show.'; return; }
    window.DecisionTree.render(box, tree, {
      title: title + (tree.chain ? ' · the whole tree is too large to draw, so only this path is shown' : ''),
      highlight: highlightOf(item, witnesses),
      legend: witnesses.filter(([w]) => w && w.found && w.faults.length).map(([w, label, cls]) => ({ cls, label })),
    });
  }

  // One execution in a line: where its faults are and what they leave.
  const weight = p => [...p].filter(c => c !== 'I').length;
  function execLine(label, w, record, cls, single) {
    if (!w || !w.found) return `<li class="exec ${cls}"><span class="sw ${cls}">${esc(label)}</span> could not be traced back</li>`;
    const parts = [];
    if (/[XYZ]/.test(w.input_error)) parts.push(`input error ${code(w.input_error)}`);
    for (const f of w.faults) {
      const se = single || (record[f.step - 1] || {}).se || '?';
      parts.push(`fault ${code(f.pauli)} on ${esc(f.qubits.join(', '))} after ${esc(f.gate)} #${f.instruction + 1} in ${esc(se)}`);
    }
    if (!parts.length) parts.push('no fault');
    return `<li class="exec ${cls}"><span class="sw ${cls}">${esc(label)}</span> ${parts.join(' + ')} <span class="arrow">leaves</span> ${code(w.residual)}</li>`;
  }
  const recordLine = record => `<p class="record">Outcomes: ${recordHtml(record)}</p>`;

  // One drawing per circuit run that holds a fault of any of the witnesses.
  function faultCircuits(detail, record, witnesses) {
    const bySteps = new Map();
    for (const [w, label, cls] of witnesses) {
      for (const f of (w && w.found && w.faults) || []) {
        const list = bySteps.get(f.step) || [];
        list.push({ instruction: f.instruction, pauli: f.pauli, qubits: f.qubits, cls, label, title: `${label}: ${f.pauli} on ${f.qubits.join(', ')}` });
        bySteps.set(f.step, list);
      }
    }
    for (const step of [...bySteps.keys()].sort((a, b) => a - b)) {
      const e = record[step - 1];
      const circuit = e && cex.circuits[e.se];
      if (!circuit) continue;
      const card = el('div', { className: 'tree-view circuit-card' });
      detail.append(card);
      window.CircuitView.render(card, circuit, { title: `Circuit ${step}: ${e.se} (${circuit.file}), m${step} = ${e.s}` + (e.f ? `, f${step} = ${e.f}` : ''), faults: bySteps.get(step) });
    }
  }

  // The circuits of a record (or of some of its steps) run one after
  // another as one drawing: data wires shared, each step's ancillas on wires
  // by role, every measurement showing what the record read. `index` maps
  // "step:instruction" to the operation in the drawing.
  function pathCircuit(record, steps) {
    const ROLE = { data: 'data', syndrome: 'syn', flag: 'flag' };
    const width = { data: 0, syndrome: 0, flag: 0 };
    const chosen = record.filter(e => !steps || steps.includes(e.step));
    for (const e of chosen) {
      const c = cex.circuits[e.se];
      if (!c) continue;
      for (const r of c.registers) if (r.role in width) width[r.role] = Math.max(width[r.role], r.width);
    }
    const registers = Object.keys(width).filter(k => width[k]).map(k => ({ name: ROLE[k], width: width[k], role: k }));
    const ops = [], index = new Map();
    for (const e of chosen) {
      const c = cex.circuits[e.se];
      if (!c) continue;
      const roleOf = new Map(c.registers.map(r => [r.name, r.role]));
      const rename = q => { const [reg, rest] = q.split('['); return (ROLE[roleOf.get(reg)] || reg) + '[' + rest; };
      ops.push({ kind: 'step', label: `circuit ${e.step}: ${e.se}`, sub: `m${e.step}=${e.s}` + (e.f ? ` f${e.step}=${e.f}` : '') });
      c.ops.forEach((op, i) => {
        const o = { ...op, qubits: op.qubits.map(rename) };
        if (op.kind === 'measure') {
          const role = roleOf.get(op.qubits[0].split('[')[0]);
          const bit = +op.target.split('[')[1].replace(']', '');
          const bits = role === 'syndrome' ? e.s : role === 'flag' ? e.f : '';
          if (bits && bit < bits.length) o.value = bits[bit] === '1';
        }
        index.set(`${e.step}:${i}`, ops.length);
        ops.push(o);
      });
    }
    return { file: 'record', registers, ops, index, rename: (step, q) => {
      const e = record[step - 1], c = e && cex.circuits[e.se];
      const roleOf = new Map(((c && c.registers) || []).map(r => [r.name, r.role]));
      const [reg, rest] = q.split('[');
      return (ROLE[roleOf.get(reg)] || reg) + '[' + rest;
    } };
  }

  // One figure: the record's circuits with the given executions marked.
  function recordFigure(container, record, title, witnesses, steps) {
    const circuit = pathCircuit(record, steps);
    if (!circuit.ops.length) return;
    const faults = [], inputs = [];
    witnesses.forEach(([w, label, cls], k) => {
      if (!w || !w.found) return;
      const slot = witnesses.length > 1 ? (k ? 1 : -1) : 0;
      if (/[XYZ]/.test(w.input_error)) inputs.push({ pauli: w.input_error, cls });
      for (const f of w.faults) {
        const at = circuit.index.get(`${f.step}:${f.instruction}`);
        if (at === undefined) continue;
        faults.push({ instruction: at, pauli: f.pauli, qubits: f.qubits.map(q => circuit.rename(f.step, q)), cls, slot,
                      label: witnesses.length > 1 ? label : '', title: `${label}: ${f.pauli} on ${f.qubits.join(', ')} after ${f.gate} #${f.instruction + 1}` });
      }
    });
    const card = el('div', { className: 'tree-view circuit-card' });
    container.append(card);
    window.CircuitView.render(card, circuit, { title, faults, inputs });
  }

  function recordHtml(record) {
    return record.map(e => `m<sub>${e.step}</sub>=${esc(e.s)}` + (e.f ? ` f<sub>${e.step}</sub>=${esc(e.f)}` : '')).join(', ');
  }

  function showCounterexample(value) {
    const visual = $('cex-visual'), detail = $('cex-detail');
    visual.textContent = '';
    detail.textContent = '';
    if (!cex || !value) return;
    const kind = value[0], item = { c: cex.correctability, v: cex.validity, f: cex.flags }[kind][+value.slice(1)];
    const html = [];

    if (kind === 'c') {
      const ws = [[item.witnesses[0], 'E1', 'w1'], [item.witnesses[1], 'E2', 'w2']];
      showTreeFor(item, `Path ${item.path}, with the outcomes both executions give`, ws);
      html.push(`<h3>Not correctable on path ${item.path}</h3>`,
        `<p class="lead">Two executions with at most ${item.t} fault${item.t === 1 ? '' : 's'} give exactly the same outcomes, but the errors they leave differ by a logical operator. Whatever the decoder does, one of them ends wrong.</p>`,
        `<ul class="execs">${execLine('E1', item.witnesses[0], item.record, 'w1')}${execLine('E2', item.witnesses[1], item.record, 'w2')}</ul>`,
        recordLine(item.record));
      detail.innerHTML = html.join('');
      faultCircuits(detail, item.record, ws);
    } else if (kind === 'v') {
      // Per path (Algorithm 1, the default), each condition fails on an
      // execution of its own; per record (--by-record), one record fails all.
      const perPath = cex.per_path !== undefined ? cex.per_path : cex.backend === 'sat';
      const ends = item.action !== 'decode';
      const r1 = item.record1 || item.record, r3 = item.record3 || item.record;
      const split = item.split || [];
      const ws = [];
      split.forEach((w, i) => ws.push([w, `E${i + 1}`, i ? 'w2' : 'w1']));
      if (item.heavy) ws.push([item.heavy, 'E', 'w0']);
      showTreeFor(item, `Path ${item.path}: no condition holds`, ws);
      const differ = /differ on (\S+)/.exec(item.why1 || '');
      let why1;
      if (ends) why1 = 'Does not apply: the path ends without decoding.';
      else if (split.length) why1 = `These two executions give the same outcomes but leave errors that ${differ ? code(differ[1]) : 'a generator'} tells apart, so one correction cannot fit both.`;
      else why1 = `The outcomes reveal only ${item.detected} of the t = ${item.t} faults this path must see.`;
      const why2 = ends ? 'Does not apply: the path ends without decoding.'
        : 'The path does not end in enough identical, unflagged rounds to know the faults have stopped.';
      const h = item.heavy;
      const why3 = !h ? esc(item.why3) : h.s
        ? `With ${h.s} fault${h.s === 1 ? '' : 's'}, the error left may weigh at most ${h.s}, up to stabilizers; this execution leaves a heavier one.`
        : 'With no fault, no error may be left, up to stabilizers; this execution leaves one.';
      const cond = (n, title, why, extra) =>
        `<section class="cond" id="cond-${n}"><h4><span class="no" aria-label="fails">✕</span> Condition ${n}: ${title}</h4><p>${why}</p>${extra || ''}</section>`;
      html.push(`<h3>Control-flow bug on path ${item.path} (${esc(item.action)})</h3>`,
        `<p class="lead">The protocol stops here, but ${perPath ? 'none of the three conditions holds for every execution that reaches this point' : 'this record satisfies none of the three conditions'}, so stopping is not known to be safe.</p>`,
        cond(1, 'every fault is seen, and one correction fits', why1,
          split.length ? `<ul class="execs">${split.map((w, i) => execLine(`E${i + 1}`, w, r1, i ? 'w2' : 'w1')).join('')}</ul>${recordLine(r1)}`
            : (!ends && r1 && r1.length ? recordLine(r1) : '')),
        cond(2, 'repeated rounds show the faults have stopped', why2),
        cond(3, 'the error left is small enough', why3,
          h ? `<ul class="execs">${execLine('E', h, r3, 'w0')}</ul>${recordLine(r3)}` : ''));
      detail.innerHTML = html.join('');
      if (split.length) recordFigure($('cond-1'), r1, 'Condition 1: where the two executions’ faults are', split.map((w, i) => [w, `E${i + 1}`, i ? 'w2' : 'w1']));
      if (h) recordFigure($('cond-3'), r3, 'Condition 3: where this execution’s faults are', [[h, 'E', 'w0']]);
    } else {
      const circuit = cex.circuits[item.se];
      const w = item.witness;
      const box = el('div', { className: 'tree-view inner' });
      visual.append(box);
      if (circuit) {
        window.CircuitView.render(box, circuit, {
          title: `${item.se} (${circuit.file})`,
          faults: ((w && w.faults) || []).map(f => ({ instruction: f.instruction, pauli: f.pauli, qubits: f.qubits, cls: 'w0', title: `${f.pauli} on ${f.qubits.join(', ')}` })),
        });
      }
      html.push(`<h3>Flag bug: ${esc(item.se)} is not ${item.k}-flag</h3>`,
        `<p class="lead">This circuit ends a run of repeated rounds, so up to ${item.k} fault${item.k === 1 ? '' : 's'} in it must either raise a flag or leave an error no heavier than the faults. ${w && w.found ? `These ${w.faults.length} fault${w.faults.length === 1 ? '' : 's'} raise no flag and leave a heavier error.` : esc(item.problem)}</p>`,
        w && w.found ? `<ul class="execs">${execLine('E', w, [], 'w0', item.se)}</ul>` : '',
        `<p class="record">Needed on path ${item.path}${item.paths > 1 ? ` and ${item.paths - 1} more` : ''}.</p>`);
      detail.innerHTML = html.join('');
    }
  }

  // --- resizable splits ---------------------------------------------------------------
  // The border between the files and the output, and the one between a
  // counterexample's drawing and its explanation, can be dragged (or moved with
  // the arrow keys); a double click puts them back. Sizes are remembered.
  const SPLIT_KEY = 'fpv-playground-splits';
  const splits = (() => { try { return JSON.parse(localStorage.getItem(SPLIT_KEY) || '{}'); } catch (_) { return {}; } })();
  const saveSplits = () => { try { localStorage.setItem(SPLIT_KEY, JSON.stringify(splits)); } catch (_) { /* blocked */ } };

  function draggable(handle, onMove, onReset, onKey) {
    handle.addEventListener('pointerdown', e => {
      if (e.button !== 0) return;
      e.preventDefault();
      handle.setPointerCapture(e.pointerId);
      handle.classList.add('active');
      document.body.classList.add('resizing');
      const move = ev => onMove(ev.clientX, ev.clientY);
      const up = () => {
        handle.releasePointerCapture(e.pointerId);
        handle.classList.remove('active');
        document.body.classList.remove('resizing');
        handle.removeEventListener('pointermove', move);
        handle.removeEventListener('pointerup', up);
        handle.removeEventListener('pointercancel', up);
        saveSplits();
      };
      handle.addEventListener('pointermove', move);
      handle.addEventListener('pointerup', up);
      handle.addEventListener('pointercancel', up);
    });
    handle.addEventListener('dblclick', () => { onReset(); saveSplits(); });
    handle.addEventListener('keydown', e => {
      const step = e.shiftKey ? 60 : 20;
      const d = { ArrowLeft: -step, ArrowUp: -step, ArrowRight: step, ArrowDown: step }[e.key];
      if (d === undefined) return;
      e.preventDefault();
      onKey(d);
      saveSplits();
    });
  }

  const main = $('main'), visual = $('cex-visual');
  function setOutWidth(px) {
    if (px == null) { main.style.removeProperty('--out-width'); delete splits.out; return; }
    const r = main.getBoundingClientRect();
    const w = Math.max(280, Math.min(px, r.width - 17 * 16 - 300));
    main.style.setProperty('--out-width', w + 'px');
    splits.out = w;
  }
  function setVisualHeight(px) {
    if (px == null) { visual.style.flex = ''; delete splits.visual; return; }
    const h = Math.max(120, Math.min(px, cexView.getBoundingClientRect().height - 160));
    visual.style.flex = `0 0 ${h}px`;
    splits.visual = h;
  }
  draggable($('col-resizer'),
    x => setOutWidth(main.getBoundingClientRect().right - x),
    () => setOutWidth(null),
    d => setOutWidth($('col-resizer').parentElement.getBoundingClientRect().width - d));
  draggable($('row-resizer'),
    (x, y) => setVisualHeight(y - visual.getBoundingClientRect().top),
    () => setVisualHeight(null),
    d => setVisualHeight(visual.getBoundingClientRect().height + d));
  if (splits.out) setOutWidth(splits.out);
  if (splits.visual) visual.style.flex = `0 0 ${splits.visual}px`;

  // --- templates -------------------------------------------------------------------
  // A new protocol starts as one unflagged round of the [[5,1,3]] code, which
  // a single fault already breaks: verify it to see what a failure looks like.
  const FPDL_TEMPLATE = `protocol my_protocol:

    code:
        [[5,1,3]]

        [[X,Z,Z,X,I],
         [I,X,Z,Z,X],
         [X,I,X,Z,Z],
         [Z,X,I,X,Z]]

    se:
        FSE_b {
            file: "./circuit.qasm"
            qd: data
            qm: syn
            g: [[X,Z,Z,X,I],
                [I,X,Z,Z,X],
                [X,I,X,Z,Z],
                [Z,X,I,X,Z]]
        }

    gvar:
        bit[4] s = ⊥;

    tc:
        1: (s != ⊥)

    af:
        while(!tc) {
            (s,) = FSE_b();
        }

    ta:
        1: { decode(mr[s]); }
`;
  const QASM_TEMPLATE = `OPENQASM 3.0;
include "stdgates.inc";

// One unflagged round of the [[5,1,3]] code: for each check, prepare the
// syndrome qubit in |+>, apply controlled Paulis onto the data, measure in X.

qubit[5] data;
qubit syn;
bit[4] m;

// g0 = XZZXI
reset syn; h syn;
cx syn,data[0]; cz syn,data[1]; cz syn,data[2]; cx syn,data[3];
h syn; m[0] = measure syn;

// g1 = IXZZX
reset syn; h syn;
cx syn,data[1]; cz syn,data[2]; cz syn,data[3]; cx syn,data[4];
h syn; m[1] = measure syn;

// g2 = XIXZZ
reset syn; h syn;
cx syn,data[0]; cx syn,data[2]; cz syn,data[3]; cz syn,data[4];
h syn; m[2] = measure syn;

// g3 = ZXIXZ
reset syn; h syn;
cz syn,data[0]; cx syn,data[1]; cx syn,data[3]; cz syn,data[4];
h syn; m[3] = measure syn;

`;

  // --- start -----------------------------------------------------------------------
  editor.addEventListener('input', () => scheduleTree());   // saved on blur/switch
  editor.addEventListener('blur', flushEditor);
  editor.addEventListener('keydown', e => {
    if (e.key === 'Tab' && !e.shiftKey && !e.ctrlKey && !e.metaKey) {
      e.preventDefault();
      editor.setRangeText('    ', editor.selectionStart, editor.selectionEnd, 'end');
    }
    if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') { e.preventDefault(); if (!runBtn.disabled) run(); }
  });
  for (const zone of [editor, tabs]) {
    zone.addEventListener('dragover', e => { e.preventDefault(); editor.classList.add('drop-hint'); });
    zone.addEventListener('dragleave', () => editor.classList.remove('drop-hint'));
    zone.addEventListener('drop', e => {
      e.preventDefault(); editor.classList.remove('drop-hint');
      if (e.dataTransfer.files.length) addFiles(e.dataTransfer.files);
    });
  }
  $('add-files').addEventListener('change', e => { addFiles(e.target.files); e.target.value = ''; });
  $('new-file').addEventListener('click', newFile);
  $('new-protocol').addEventListener('click', () => {
    flushEditor();
    const ws = makeCustom();
    ws.files = { 'protocol.fpdl': FPDL_TEMPLATE, 'circuit.qasm': QASM_TEMPLATE };
    ws.entry = 'protocol.fpdl';
    save();
    select(ws.name);
  });
  $('reset').addEventListener('click', resetWorkspace);
  // The four-step guide: opened once on a first visit, then from the bar.
  const guide = $('guide');
  $('help').addEventListener('click', () => guide.showModal());
  $('guide-close').addEventListener('click', () => guide.close());
  guide.addEventListener('click', e => { if (e.target === guide) guide.close(); });
  try {
    if (!localStorage.getItem('fpv-guide-seen')) { guide.showModal(); localStorage.setItem('fpv-guide-seen', '1'); }
  } catch (_) { /* storage blocked: no first-visit guide */ }
  $('export-qasm').addEventListener('click', exportQasm);
  $('export-protocol').addEventListener('click', exportProtocol);
  entrySel.addEventListener('change', () => { workspaces.get(current).entry = entrySel.value; save(); scheduleTree(0); });
  runBtn.addEventListener('click', run);
  stopBtn.addEventListener('click', stop);
  // The E1E2 method belongs to the BDD backend; the SAT backend has no such step.
  const syncBackend = () => { $('fqcv').disabled = $('backend').value === 'sat'; };
  $('backend').addEventListener('change', syncBackend);
  syncBackend();

  spawnWorker();

  fetch('protocols.json', { cache: 'no-cache' }).then(r => r.json()).then(list => {
    bundled = list;
    for (const p of list) workspaces.set(p.name, { name: p.name, files: { ...p.files }, entry: p.entry, custom: false });
    const saved = load();
    for (const [name, ws] of Object.entries(saved)) {
      if (ws.custom) workspaces.set(name, { name, files: ws.files, entry: ws.entry, custom: true });
      else if (workspaces.has(name)) Object.assign(workspaces.get(name), { files: ws.files, entry: ws.entry, edited: true });
    }
    const wanted = new URLSearchParams(location.search).get('p');
    select(workspaces.has(wanted) ? wanted : 'CR17_[[5,1,3]]');
  }).catch(err => {
    plist.textContent = '';
    plist.append(el('p', { className: 'notice warn', textContent: 'Could not load the bundled protocols (' + err.message + '). You can still add your own files.' }));
    const ws = makeCustom();
    select(ws.name);
  });
})();
