// What the page keeps in the browser between visits: project files in its own database, in the pieces that js/disk.js has them in, and a few
// settings. Shown from this computer (localhost), it keeps nothing, so that every visit is a first one, as a visitor sees it; ?keep keeps.
const DB = 'r8drum', S = 'pieces';
export const keeps = !['localhost', '127.0.0.1', '[::1]'].includes(location.hostname) || new URLSearchParams(location.search).has('keep');
const mem = new Map(), said = new Map();                   // in their place while nothing is kept, for as long as the page is open
let db;
function open() {
  return db ??= new Promise((ok, no) => {
    const r = indexedDB.open(DB, 1);
    r.onupgradeneeded = () => r.result.createObjectStore(S);
    r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error);
  });
}
const done = t => new Promise((ok, no) => { t.oncomplete = () => ok(); t.onerror = t.onabort = () => no(t.error); });
export async function putPiece(name, blocks, i, data) { if (!keeps) return void mem.set(name + '/' + i, { name, blocks, i, data }); const t = (await open()).transaction(S, 'readwrite'); t.objectStore(S).put({ name, blocks, i, data }, name + '/' + i); return done(t); }
// [[name, blocks, [[i, data], ..]], ..]
export async function load() {
  let all = [...mem.values()];
  if (keeps) { const t = (await open()).transaction(S), r = t.objectStore(S).getAll(); await done(t); all = r.result; }
  const m = new Map();
  for (const { name, blocks, i, data } of all) { if (!m.has(name)) m.set(name, [name, blocks, []]); m.get(name)[2].push([i, data]); }
  return [...m.values()];
}
export async function remove(name) { if (!keeps) { for (const k of mem.keys()) if (k.startsWith(name + '/')) mem.delete(k); return; } const t = (await open()).transaction(S, 'readwrite'); t.objectStore(S).delete(IDBKeyRange.bound(name + '/', name + '/￿')); return done(t); }
export const setting = {
  get(k) { if (!keeps) return said.get(k) ?? null; try { return localStorage.getItem(k); } catch { return null; } },
  set(k, v) { if (!keeps) return void said.set(k, String(v)); try { localStorage.setItem(k, v); } catch { /* a private window */ } },
};
