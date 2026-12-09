// The projects on the browser's card, as the files that the R8 has on its own: out of the browser, into the browser, open, delete. While the
// instrument runs its card lives in the audio thread (js/worklet.js); otherwise the files are in the browser's database (js/store.js).
import * as store from './store.js';
import { Disk, PIECE } from './disk.js';
import { t, onLang } from './strings.js';

export const BLOCKS = 32289, SIZE = BLOCKS * 512;           // of a project file; project.c has the arithmetic
export function check(d) {                                  // '' or what is wrong with a file that somebody brings
  if (String.fromCharCode(...d.subarray(0, 4)) !== 'R8DP') return t('这不是 R8DRUM 的项目文件。', 'This is not a project of R8DRUM.');
  if (d.length < SIZE / 2 || d.length % 512) return t('文件不完整。', 'The file is not complete.');
  return '';
}
export const free = names => { for (let i = 1; i < 100; i++) { const n = 'P' + String(i).padStart(2, '0'); if (!names.includes(n)) return n; } return null; };

export class Files {
  constructor(el, machine) {
    this.el = el; this.m = machine; this.list = []; this.open = ''; this.note = ''; onLang(() => this.draw());
    el.addEventListener('dragover', e => { e.preventDefault(); el.classList.add('over'); }); el.addEventListener('dragleave', () => el.classList.remove('over')); el.addEventListener('drop', e => { e.preventDefault(); el.classList.remove('over'); this.bring([...e.dataTransfer.files]); });
    machine.addEventListener('power', () => { if (el.open) this.refresh(); });
  }
  ask(msg, type = 'files') { return new Promise(ok => { this.m.addEventListener(type, e => ok(e.detail), { once: true }); this.m.send(msg); }); }
  take(r) { this.list = r.list; this.open = r.open; this.draw(); return r; }
  async refresh(save = false) {
    if (this.m.on) return this.take(await this.ask({ t: save ? 'save' : 'files' }));
    this.take({ list: (await store.load().catch(() => [])).map(([n, b, p]) => [n, b, p.length]), open: '' });
  }
  async show() { this.note = ''; this.el.showModal(); await this.refresh(true); }
  async bytes(name) {
    if (this.m.on) { const f = await this.ask({ t: 'file', name }, 'file'), d = new Disk(); d.add(name, f.blocks, f.pieces); return d.get(name); }
    const d = new Disk(); for (const [n, b, p] of await store.load()) if (n === name) d.add(n, b, p); return d.get(name);
  }
  async save(name) { if (this.m.on) await this.refresh(true); const u = URL.createObjectURL(new Blob([await this.bytes(name)])), a = document.createElement('a'); a.href = u; a.download = name + '.R8D'; a.click(); setTimeout(() => URL.revokeObjectURL(u), 10000); }
  async bring(files) {
    for (const f of files) {
      const d = new Uint8Array(await f.arrayBuffer()), bad = check(d); if (bad) { this.note = `${f.name}: ${bad}`; this.draw(); continue; }
      const names = this.list.map(l => l[0]), own = f.name.toUpperCase().replace(/\.R8D$/, ''), name = /^[A-Z0-9_-]{1,8}$/.test(own) && !names.includes(own) ? own : free(names); if (!name) { this.note = t('已经有 99 个项目了。', 'There are 99 projects already.'); this.draw(); continue; }
      const k = new Disk(), p = k.put(name, d); for (const [i, b] of p.pieces) await store.putPiece(name, p.blocks, i, b);
      if (this.m.on) this.take(await this.ask({ t: 'add', name, blocks: p.blocks, pieces: [...p.pieces] })); else await this.refresh(); this.note = t(`${f.name} 放进来了，叫 ${name}。`, `${f.name} is here now, as ${name}.`); this.draw();
    }
  }
  async load(name) { const r = this.take(await this.ask({ t: 'open', name })); this.note = r.ok ? t(`机器现在用的是 ${name}。`, `The machine now plays ${name}.`) : t(`${name} 打不开。可能是更新版本做的。`, `${name} cannot be opened. A newer version may have made it.`); this.draw(); }
  async drop(name) { if (this.m.on) await this.ask({ t: 'drop', name }).then(r => this.take(r)); if (!this.m.on || !this.list.some(l => l[0] === name)) await store.remove(name); if (!this.m.on) await this.refresh(); }
  draw() {
    const row = ([n, , p]) => `<tr data-name="${n}"><th>${n}</th><td>${n === this.open ? t('正在用', 'In use') : ''}</td><td>${(p * PIECE / 1048576).toFixed(1)} MB</td><td><button type="button" data-do="load" ${!this.m.on || n === this.open ? 'disabled' : ''}>${t('打开', 'Open')}</button><button type="button" data-do="save">${t('下载', 'Download')}</button><button type="button" data-do="drop" ${n === this.open ? 'disabled' : ''}>${t('删除', 'Delete')}</button></td></tr>`;
    this.el.innerHTML = `<h2>${t('项目文件', 'Project files')}</h2><p>${t('网页里的项目和 R8 用的是同一种文件。下载后放进 SD 卡的 <b>R8DRUM/PROJECTS</b>，R8 就能打开；反过来也一样。', 'Projects in the browser are the same files as on the R8. Put a downloaded one into <b>R8DRUM/PROJECTS</b> on the SD card and the R8 opens it, and the other way round.')}</p>
      ${this.list.length ? `<table>${this.list.map(row).join('')}</table>` : `<p class="none">${t('还没有项目。开机后会自动建一个。', 'There is no project yet. Switching the machine on makes one.')}</p>`}
      <p class="note" aria-live="polite">${this.note}</p>
      <div class="foot"><label class="go">${t('放入 .R8D 文件…', 'Bring in a .R8D file…')}<input type="file" accept=".R8D,.r8d" multiple hidden></label><span>${t('也可以拖到这里', 'or drop it here')}</span><form method="dialog"><button>${t('关闭', 'Close')}</button></form></div>`;
    this.el.querySelector('input').onchange = e => this.bring([...e.target.files]);
    for (const b of this.el.querySelectorAll('[data-do]')) b.onclick = () => { const n = b.closest('tr').dataset.name; if (b.dataset.do === 'drop' && !b.dataset.sure) { b.dataset.sure = 1; b.textContent = t('真的删？', 'Really?'); setTimeout(() => { delete b.dataset.sure; b.textContent = t('删除', 'Delete'); }, 2500); return; } this[b.dataset.do](n); };
  }
}
