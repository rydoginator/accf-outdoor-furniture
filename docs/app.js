'use strict';
const $ = id => document.getElementById(id), HEADER = 32, BANK = 14368, SIZE = 28768, ROT1 = 0x524f5431;
const itemNames = new Map();
const itemName = id => itemNames.get(parseInt(id, 16) & 0xfffc) || 'Unknown item';
const escapeHtml = s => String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const hx = (n, w = 4) => '0x' + n.toString(16).toUpperCase().padStart(w, '0');
function crc32(bytes) { let c = 0xffffffff; for (const b of bytes) {
    c ^= b;
    for (let j = 0; j < 8; j++)
        c = (c >>> 1) ^ ((c & 1) ? 0xedb88320 : 0);
} return (c ^ 0xffffffff) >>> 0; }
function checksum(bytes, expected) { const c = crc32(bytes); return { stored: hx(expected, 8), standard_crc32: hx(c, 8), standard_match: c === expected }; }
function parseBank(v, n) {
    const o = HEADER + n * BANK, u16 = i => v.getUint16(o + i), u32 = i => v.getUint32(o + i), reserved = Array.from({ length: 6 }, (_, i) => u32(8 + i * 4)), modern = reserved[0] === ROT1, states = [], placements = [], warnings = [], keys = new Map(), matched = new Set();
    if (reserved[0] !== 0 && !modern)
        warnings.push('Unknown rotation marker; legacy interpretation provisional');
    for (let i = 0; i < 128; i++) {
        const p = 32 + i * 12, item = u16(p);
        if (!item)
            continue;
        const x = u16(p + 2), z = u16(p + 4), a = u16(p + 6), s = { slot: i, item: hx(item), item_name: itemName(hx(item)), x, z, angle: hx(a), rotation: a & 3, tv_flag: !!(a & 4), switch_flag: !!(a & 8), song: hx(u16(p + 8)), song_index: u16(p + 10) };
        states.push(s);
        const k = [item, x, z].join(',');
        if (!keys.has(k))
            keys.set(k, []);
        keys.get(k).push(s);
    }
    for (let i = 0; i < 6400; i++) {
        const raw = u16(1568 + i * 2);
        if (!raw)
            continue;
        const x = 16 + (Math.floor(i / 256) % 5) * 16 + i % 16, z = 16 + Math.floor(i / 1280) * 16 + Math.floor(i / 16) % 16, tagged = (raw & 0xfffc) | 3, records = keys.get([modern ? tagged : raw, x, z].join(',')) || [], rotation = modern ? raw & 3 : records[0]?.rotation || 0;
        if (raw < 0x9000 || raw > 0xcfff || (!modern && (raw & 3) !== 3))
            warnings.push(`Unexpected item ${hx(raw)} at (${x},${z})`);
        if (records.length > 1)
            warnings.push(`Duplicate state records at (${x},${z})`);
        records.forEach(s => matched.add(s.slot));
        placements.push({ cell: i, x, z, acre_x: Math.floor((x - 16) / 16) + 1, acre_z: Math.floor((z - 16) / 16) + 1, raw_id: hx(raw), base_id: hx(raw & 0xfffc), item_id: hx(tagged), item_name: itemName(hx(tagged)), native_id: hx((raw & 0xfffc) | rotation), rotation, state: records[0] || null });
    }
    for (const s of states)
        if (!matched.has(s.slot))
            warnings.push(`Unmatched state slot ${s.slot}: ${s.item} at (${s.x},${s.z})`);
    return { bank: n, land: hx(u32(0), 8), town_crc: hx(u32(4), 8), reserved: reserved.map(x => hx(x, 8)), rotation_format: modern ? 'ROT1' : 'legacy', count: placements.length, unique_items: new Set(placements.map(p => p.base_id)).size, state_count: states.length, placements, states, warnings };
}
function parse(buffer, name) { if (buffer.byteLength !== SIZE)
    throw Error(`Expected ${SIZE} bytes, got ${buffer.byteLength}`); const v = new DataView(buffer), active = v.getUint32(8); if (v.getUint32(0) !== 0x46474644 || v.getUint16(4) !== 2 || v.getUint16(6) !== 32 || active > 1)
    throw Error('Unsupported or damaged FGFD header'); const bytes = new Uint8Array(buffer); return { file: name, size: buffer.byteLength, version: 2, active, reserved: [16, 20, 24].map(i => hx(v.getUint32(i), 8)), header_crc: checksum(bytes.subarray(0, 28), v.getUint32(28)), body_crc: checksum(bytes.subarray(32), v.getUint32(12)), banks: [parseBank(v, 0), parseBank(v, 1)] }; }
let book = null, sortKey = 'cell', reverse = false;
const selected = b => $('bank').value === 'active' ? b.active : Number($('bank').value), current = () => book.banks[selected(book)];
const fields = ['cell', 'item_name', 'item_id', 'raw_id', 'x', 'z', 'acre_x', 'acre_z', 'rotation', 'state'];
const value = (p, k) => k === 'state' ? (p.state ? JSON.stringify(p.state) : '') : p[k];
for (const k of fields) {
    const th = document.createElement('th');
    th.textContent = k;
    th.onclick = () => { reverse = sortKey === k ? !reverse : false; sortKey = k; renderTable(); };
    $('head').append(th);
}
function renderTable() { if (!book)
    return; const q = $('search').value.toLowerCase(), ps = current().placements.filter(p => fields.some(k => String(value(p, k)).toLowerCase().includes(q))); ps.sort((a, b) => { const x = value(a, sortKey), y = value(b, sortKey); return (typeof x === 'number' ? x - y : String(x).localeCompare(String(y))) * (reverse ? -1 : 1); }); const frag = document.createDocumentFragment(); for (const p of ps) {
    const tr = document.createElement('tr');
    for (const k of fields) {
        const td = document.createElement('td');
        td.textContent = value(p, k);
        tr.append(td);
    }
    frag.append(tr);
} $('rows').replaceChildren(frag); $('count').textContent = `${ps.length} placements`; }
function draw() { const c = $('canvas'), ctx = c.getContext('2d'); ctx.clearRect(0, 0, 640, 640); ctx.fillStyle = '#e6ebdf'; ctx.fillRect(0, 0, 640, 640); ctx.strokeStyle = '#b9c3b3'; for (let i = 0; i <= 80; i++) {
    ctx.lineWidth = i % 16 === 0 ? 2 : 0.3;
    ctx.beginPath();
    ctx.moveTo(i * 8, 0);
    ctx.lineTo(i * 8, 640);
    ctx.moveTo(0, i * 8);
    ctx.lineTo(640, i * 8);
    ctx.stroke();
} if (!book)
    return; for (const p of current().placements) {
    const x = (p.x - 16) * 8, z = (p.z - 16) * 8;
    ctx.fillStyle = '#227cba';
    ctx.fillRect(x, z, 8, 8);
    ctx.save();
    ctx.translate(x + 4, z + 4);
    ctx.rotate(p.rotation * Math.PI / 2);
    ctx.strokeStyle = 'white';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(0, 2);
    ctx.lineTo(0, -3);
    ctx.lineTo(-2, -1);
    ctx.moveTo(0, -3);
    ctx.lineTo(2, -1);
    ctx.stroke();
    ctx.restore();
} }
$('canvas').onclick = e => { if (!book)
    return; const r = e.currentTarget.getBoundingClientRect(), x = 16 + Math.floor((e.clientX - r.left) / r.width * 80), z = 16 + Math.floor((e.clientY - r.top) / r.height * 80), p = current().placements.find(p => p.x === x && p.z === z); $('detail').textContent = p ? JSON.stringify(p, null, 2) : `Empty anchor (${x}, ${z})`; };
function render() { for (const id of ['csv', 'json', 'html'])
    $(id).disabled = !book; if (!book) {
    $('summary').textContent = 'Open a save to begin.';
    $('rows').replaceChildren();
    $('count').textContent = '';
    draw();
    return;
} const b = current(), counts = Array.from({ length: 5 }, () => Array(5).fill(0)), items = new Map(); for (const p of b.placements) {
    counts[p.acre_z - 1][p.acre_x - 1]++;
    items.set(p.item_id, (items.get(p.item_id) || 0) + 1);
} const lines = [`${book.file} | ${book.size} bytes | fg_furniture.dat or fg_furn.dat`, `Header active bank: ${book.active} | Selected: ${b.bank}`, 'CRC32 checks are provisional, not proof of native validity.']; for (const k of ['header_crc', 'body_crc'])
    lines.push(`${k}: ${JSON.stringify(book[k])}`); for (const a of book.banks)
    lines.push(`\nBank ${a.bank}: ${a.count} placements, ${a.unique_items} unique IDs, ${a.state_count}/128 states; ${a.rotation_format}\nLand: ${a.land} | Town CRC: ${a.town_crc}`, ...a.warnings.map(w => 'WARNING: ' + w)); lines.push('\nPlacements per acre:', ...counts.map(r => r.map(n => String(n).padStart(4)).join(' ')), '\nItem counts:', ...[...items].sort((a, b) => b[1] - a[1]).map(([k, n]) => `${itemName(k)} (${k}): ${n}`)); $('summary').textContent = lines.join('\n'); renderTable(); draw(); $('detail').textContent = 'Click a tile to inspect it.'; }
$('file').onchange = async e => {
    const f = e.target.files[0];
    if (!f) return;
    try {
        book = parse(await f.arrayBuffer(), f.name);
        $('error').textContent = '';
    } catch (err) {
        book = null;
        $('error').textContent = err.message;
    }
    render();
};
$('bank').onchange = render;
$('search').oninput = renderTable;
for (const btn of $('nav').querySelectorAll('button'))
    btn.onclick = () => { for (const b of $('nav').querySelectorAll('button')) {
        const active = b === btn;
        b.setAttribute('aria-pressed', active);
        $(b.dataset.tab).hidden = !active;
    } };
function download(name, content, type) { const url = URL.createObjectURL(new Blob([content], { type })), a = document.createElement('a'); a.href = url; a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(url), 1000); }
$('csv').onclick = () => { const cols = ['cell', 'x', 'z', 'acre_x', 'acre_z', 'raw_id', 'base_id', 'item_id', 'item_name', 'native_id', 'rotation', 'state'], quote = v => '"' + String(v).replaceAll('"', '""') + '"'; download('furniture.csv', [cols.join(','), ...current().placements.map(p => cols.map(k => quote(k === 'state' ? JSON.stringify(p.state) : p[k])).join(','))].join('\r\n'), 'text/csv'); };
$('json').onclick = () => download('furniture.json', JSON.stringify({ ...book, selected: selected(book) }, null, 2), 'application/json');
$('html').onclick = () => { const grid = Array.from({ length: 6 }, (_, i) => `<path d="M${i * 160} 0V800 M0 ${i * 160}H800" stroke="#777"/>`).join(''), tiles = current().placements.map(p => { const x = (p.x - 16) * 10, z = (p.z - 16) * 10; return `<g><title>${escapeHtml(p.item_name)} — ${p.item_id} (${p.x},${p.z}) rotation ${p.rotation}</title><rect x="${x}" y="${z}" width="10" height="10" fill="#227cba"/><path d="M${x + 5} ${z + 5}v-4" transform="rotate(${p.rotation * 90} ${x + 5} ${z + 5})" stroke="white"/></g>`; }).join(''); download('town.html', `<!doctype html><meta charset="utf-8"><title>ACCF town map</title><h1>Furniture anchors</h1><p>Hover for details. Relative rotations; footprints not shown.</p><svg viewBox="0 0 800 800" width="800" style="max-width:100%;background:#e6ebdf">${grid}${tiles}</svg>`, 'text/html'); };

async function loadItems() {
    try {
        const response = await fetch('items.csv');
        if (!response.ok) throw Error(`HTTP ${response.status}`);
        const csv = await response.text();
        for (const line of csv.replace(/^\uFEFF/, '').split(/\r?\n/).slice(1)) {
            if (!line.trim()) continue;
            const match = /^([0-9a-f]{4}),(.*)$/i.exec(line);
            if (!match) throw Error('Invalid item CSV row');
            let name = match[2];
            if (name.startsWith('"') && name.endsWith('"')) name = name.slice(1, -1).replaceAll('""', '"');
            itemNames.set(parseInt(match[1], 16), name);
        }
        if (!itemNames.size) throw Error('Item database is empty');
        if (book) {
            for (const bank of book.banks) {
                for (const p of bank.placements) p.item_name = itemName(p.item_id);
                for (const state of bank.states) state.item_name = itemName(state.item);
            }
            render();
        }
    } catch (error) {
        $('db-status').textContent = `Item names unavailable: ${error.message}`;
    }
}
loadItems();
