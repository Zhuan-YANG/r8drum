// Project files in the browser's own database, in the pieces that js/disk.js has them in.
const DB = 'r8drum', S = 'pieces';
let db;
function open() {
  return db ??= new Promise((ok, no) => {
    const r = indexedDB.open(DB, 1);
    r.onupgradeneeded = () => r.result.createObjectStore(S);
    r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error);
  });
}
const done = t => new Promise((ok, no) => { t.oncomplete = () => ok(); t.onerror = t.onabort = () => no(t.error); });
export async function putPiece(name, blocks, i, data) { const t = (await open()).transaction(S, 'readwrite'); t.objectStore(S).put({ name, blocks, i, data }, name + '/' + i); return done(t); }
// [[name, blocks, [[i, data], ..]], ..]
export async function load() {
  const t = (await open()).transaction(S), r = t.objectStore(S).getAll(); await done(t);
  const m = new Map();
  for (const { name, blocks, i, data } of r.result) { if (!m.has(name)) m.set(name, [name, blocks, []]); m.get(name)[2].push([i, data]); }
  return [...m.values()];
}
export async function remove(name) { const t = (await open()).transaction(S, 'readwrite'); t.objectStore(S).delete(IDBKeyRange.bound(name + '/', name + '/￿')); return done(t); }
