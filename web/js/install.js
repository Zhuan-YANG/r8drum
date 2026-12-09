// The Install page: how R8DRUM gets onto an R8, the first time and after that. The launcher firmware is Zoom's firmware with three menu items
// added, so it cannot be handed out; it is made here, in the browser, from the visitor's own R8SYS.BIN with a patch (tools/mkwebpatch.py) that
// carries only our bytes. The file never leaves the computer. Facts from writeup/02-safety-and-recovery.md and 03-installing.md.
import { t, onLang } from './strings.js';

const FILES = new URL('../out/files/', import.meta.url), NEVER = ['R8BOOT.BIN', 'R8SUB.BIN', 'R8TEST.BIN'];
const source = () => document.querySelector('#source')?.getAttribute('href'), k = s => `<kbd>${s}</kbd>`, hex = b => [...new Uint8Array(b)].map(x => x.toString(16).padStart(2, '0')).join('');
export const sha256 = async b => hex(await crypto.subtle.digest('SHA-256', b));
// The factory pieces for the card (web/build.sh): the project FACTORY and the samples it uses, where R8DRUM looks for them. null: not in this copy
const PIECES = new URL('../out/factory/', import.meta.url), PROJECT = 'R8DRUM/PROJECTS/FACTORY.R8D';
async function factory() {
  try {
    const [list, gz] = await Promise.all([fetch(new URL('card.txt', PIECES)), fetch(new URL('FACTORY.R8D.gz', PIECES))]); if (!list.ok || !gz.ok) return null;
    const project = new Uint8Array(await new Response(gz.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()), paths = (await list.text()).split('\n').filter(p => p);
    const wavs = await Promise.all(paths.map(async p => { const r = await fetch(new URL('card/' + p.split('/').map(encodeURIComponent).join('/'), PIECES)); if (!r.ok) throw r.status; return [p, new Uint8Array(await r.arrayBuffer())]; }));
    return [[PROJECT, project], ...wavs];
  } catch { return null; }
}

export function apply(stock, patch) {                       // as tools/mkwebpatch.py's apply()
  const d = stock.slice(); for (const o of patch.ops) { if (o.length === 2) d.set(Uint8Array.from(atob(o[1]), c => c.charCodeAt(0)), o[0]); else d.set(stock.subarray(o[1], o[1] + o[2]), o[0]); }
  let s = 0; for (let i = 0x40; i < d.length; i++) s = (s + d[i]) >>> 0; new DataView(d.buffer).setUint32(patch.sum, s, true); return d;
}
// a zip that only stores, which is all that a card needs
const CRC = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ c >>> 1 : c >>> 1; return c >>> 0; });
export function zip(files) {
  const crc = b => { let c = ~0; for (const x of b) c = CRC[(c ^ x) & 255] ^ c >>> 8; return ~c >>> 0; }, parts = [], dir = []; let at = 0;
  for (const [name, data] of files) {
    const n = new TextEncoder().encode(name), h = new DataView(new ArrayBuffer(30)), c = new DataView(new ArrayBuffer(46)), sum = crc(data);
    [[0, 0x04034b50, 4], [4, 20, 2], [10, 0, 2], [12, 0x5A21, 2], [14, sum, 4], [18, data.length, 4], [22, data.length, 4], [26, n.length, 2]].forEach(([o, v, s]) => s === 4 ? h.setUint32(o, v, true) : h.setUint16(o, v, true));
    [[0, 0x02014b50, 4], [4, 20, 2], [6, 20, 2], [14, 0x5A21, 2], [16, sum, 4], [20, data.length, 4], [24, data.length, 4], [28, n.length, 2], [42, at, 4]].forEach(([o, v, s]) => s === 4 ? c.setUint32(o, v, true) : c.setUint16(o, v, true));
    parts.push(new Uint8Array(h.buffer), n, data); dir.push(new Uint8Array(c.buffer), n); at += 30 + n.length + data.length;
  }
  const size = dir.reduce((s, b) => s + b.length, 0), e = new DataView(new ArrayBuffer(22)); [[0, 0x06054b50, 4], [8, files.length, 2], [10, files.length, 2], [12, size, 4], [16, at, 4]].forEach(([o, v, s]) => s === 4 ? e.setUint32(o, v, true) : e.setUint16(o, v, true));
  const all = [...parts, ...dir, new Uint8Array(e.buffer)], out = new Uint8Array(all.reduce((s, b) => s + b.length, 0)); let o = 0; for (const b of all) { out.set(b, o); o += b.length; } return out;
}

export class Install {
  constructor(el) { this.el = el; this.made = null; this.got = { }; this.load(); onLang(() => this.draw()); }
  async load() {                                            // what this copy of the site brings along
    const get = async (n, json) => { try { const r = await fetch(new URL(n, FILES)); return r.ok ? json ? r.json() : new Uint8Array(await r.arrayBuffer()) : null; } catch { return null; } };
    [this.patch, this.drum, this.chooser] = await Promise.all([get('launcher.json', true), get('DRUM.BIN'), get('APP.BIN')]);
    this.sum = this.drum && crypto.subtle ? hex(await crypto.subtle.digest('SHA-256', this.drum)) : '';     // which firmware this is: the same sum as on the R8 it was tried on
    this.ready = true; this.draw();
    this.has = (await fetch(new URL('card.txt', PIECES), { method: 'HEAD' }).catch(() => null))?.ok; this.draw();
  }
  pieces() { return this.factory ??= factory(); }         // fetched when the files are made, about 3 MB
  draw() {
    const fsa = 'showDirectoryPicker' in window;
    this.el.innerHTML = `<article class="doc">
      <h1>${t('装到 R8 上', 'Put it on an R8')}</h1>
      <p class="lead">${t('R8DRUM 是一个在 R8 上运行的 app。第一次要先装一个“启动器”固件：就是 Zoom 的 1.17 固件，在 TOOL → SD CARD 里多了 RUN APP。之后更新 R8DRUM 只需要换卡上的一个文件。', 'R8DRUM is an app that runs on the R8. The first time, it needs a launcher firmware: Zoom’s firmware 1.17 with RUN APP added under TOOL → SD CARD. After that, updating R8DRUM means replacing one file on the card.')}</p>
      <div class="note"><b>${t('非官方，风险自负。', 'Unofficial, at your own risk.')}</b> ${t('这不是 Zoom 的软件，Zoom 也不会为它提供支持。我们在自己的 R8 上用了很多次，但不能保证在你的机器上没有问题。', 'This is not Zoom’s software and Zoom does not support it. We have used it many times on our own R8, but cannot promise that nothing goes wrong on yours.')}
        ${t('能放心试，是因为退路不依赖固件本身：开机时按住 PLAY，由 R8 的引导程序（不是固件）重新刷写。用同样的办法刷回 Zoom 的原版就回去了。', 'Trying it is safe because the way back does not depend on the firmware: holding PLAY at power-on is handled by the R8’s boot loader, not by the firmware. The same procedure with Zoom’s own file takes you back.')}</div>

      <h2><span>1</span>${t('准备', 'What you need')}</h2>
      <ul><li>${t(`在 R8 上查版本：${k('TOOL')} → SYSTEM → VERSION。必须是 <b>1.17</b>。`, `Check the version on the R8: ${k('TOOL')} → SYSTEM → VERSION. It has to be <b>1.17</b>.`)}</li>
        <li>${t('Zoom 官网下载的 R8 固件 1.17 里的 <code>R8SYS.BIN</code>。留一份在电脑上：退回原版就靠它。', 'The <code>R8SYS.BIN</code> of Zoom’s R8 firmware 1.17, from Zoom’s website. Keep a copy on your computer: it is your way back.')}</li>
        <li>${t('R8 的 SD 卡，和 R8 的电源适配器（刷固件时要接上，说明书这样要求）。', 'The R8’s SD card, and the R8’s AC adapter (connected while flashing, as the manual asks).')}</li></ul>

      <h2><span>2</span>${t('生成文件', 'Make the files')}</h2>
      <p>${t('把你的 <code>R8SYS.BIN</code> 拖到下面。浏览器先核对它确实是原版 1.17，再在本机打补丁，最后核对结果和我们的工具生成的完全一样。文件不会上传。', 'Drop your <code>R8SYS.BIN</code> below. The browser checks that it is exactly Zoom’s 1.17, patches it on this computer, and checks the result against what our own tool makes. Nothing is uploaded.')}</p>
      <label class="drop"><input type="file" accept=".BIN,.bin"><span>${t('拖进来，或点这里选择 R8SYS.BIN', 'Drop R8SYS.BIN here, or click to choose it')}</span></label>
      <ol class="checks" role="status"></ol>
      <div class="get" hidden><button type="button" class="zipit">${t('下载 zip', 'Download a zip')}</button>${fsa ? `<button type="button" class="card">${t('直接写进 SD 卡…', 'Write to the SD card…')}</button>` : ''}
        <p class="small">${t('zip 里是：', 'In it: ')}<code>R8SYS.BIN</code> ${t('（启动器固件）', '(the launcher firmware)')}, <code>APP.BIN</code> ${t('（选择 app 的菜单）', '(the menu that chooses an app)')}, <code>R8APPS/DRUM.BIN</code> ${t('（R8DRUM）', '(R8DRUM)')}${this.has ? `, <code>R8DRUM/</code> ${t('（示范曲目 FACTORY 和它们的采样）', '(the demo pieces, FACTORY, and their samples)')}` : ''}.${fsa ? '' : ' ' + t('直接写卡只有 Chrome 和 Edge 支持。', 'Writing to the card directly works in Chrome and Edge only.')}</p></div>

      <h2><span>3</span>${t('放到卡上', 'Onto the card')}</h2>
      <p>${t('把卡插到电脑上，按下面的样子放文件（zip 解开就是这样）。<code>ZOOM_R8</code> 文件夹是你的录音项目，不要动它。然后在电脑上正常“弹出”，再拔卡。', 'Put the card into the computer and the files on it like this (unpacking the zip gives exactly this). Leave the <code>ZOOM_R8</code> folder alone: it holds your recordings. Then eject the card properly before taking it out.')}</p>
      <pre class="tree">R8SYS.BIN\nAPP.BIN\nR8APPS/\n  DRUM.BIN\n${this.has ? `R8DRUM/\n  PROJECTS/FACTORY.R8D   ${t('← 示范曲目 Demo 1–8', '← the demo pieces, Demo 1–8')}\n  SAMPLES/FACTORY/…      ${t('← 它们的采样', '← their samples')}\n` : ''}ZOOM_R8/   ${t('← 你的录音项目，不要动', '← your recordings, leave alone')}</pre>
      <div class="note warn">${t('<b>卡上绝不能有 <code>R8BOOT.BIN</code>、<code>R8SUB.BIN</code> 或 <code>R8TEST.BIN</code>。</b>它们会改写引导程序或面板处理器，坏了没有任何办法修。本页不会写这些文件，发现卡上有就会停下。', '<b>Never have <code>R8BOOT.BIN</code>, <code>R8SUB.BIN</code> or <code>R8TEST.BIN</code> on the card.</b> They rewrite the boot loader or the panel processor, and nothing we know of recovers from a bad one. This page never writes them, and stops if it finds one.')}</div>

      <h2><span>4</span>${t('在 R8 上刷固件', 'Flash it on the R8')}</h2>
      <ol class="do"><li>${t('R8 关着，插卡，接上电源适配器。', 'With the R8 off, insert the card and connect the AC adapter.')}</li>
        <li>${t(`按住 ${k('PLAY')}，打开电源。`, `Hold ${k('PLAY')} and switch the power on.`)}</li>
        <li>${t(`屏幕问是否更新，默认选中的是取消：按 ${k('◀')} 选 OK，再按 ${k('ENTER')}。只按 ENTER 等于取消。`, `It asks whether to update, with cancel selected: press ${k('◀')} to select OK, then ${k('ENTER')}. ENTER alone cancels.`)}</li>
        <li>${t('写入时不要断电。写完会显示完成。', 'Don’t switch off while it writes. It says when it is done.')}</li>
        <li>${t('关机，再正常开机。R8 和平常一样启动，TOOL → SD CARD 的最后多了 RUN APP 和 RUN UTIL。R8SYS.BIN 可以留在卡上：只有开机时按住 PLAY 才会刷。', 'Switch off, then on again normally. The R8 starts as always; TOOL → SD CARD now ends with RUN APP and RUN UTIL. R8SYS.BIN may stay on the card: it is only flashed when PLAY is held at power-on.')}</li></ol>

      <h2><span>5</span>${t('打开 R8DRUM', 'Start R8DRUM')}</h2>
      <ol class="do"><li>${t(`${k('TOOL')} → SD CARD → RUN APP。出现 app 列表。`, `${k('TOOL')} → SD CARD → RUN APP. A list of apps appears.`)}</li>
        <li>${t(`用转轮或 ${k('▲')} ${k('▼')} 选 DRUM.BIN，按 ${k('ENTER')}。`, `Choose DRUM.BIN with the wheel or ${k('▲')} ${k('▼')}, and press ${k('ENTER')}.`)}</li>
        <li>${t('第一次在 PROJECT 页按一下 SAVE，之后都会自动保存。关机就回到普通的 R8。', 'The first time, press SAVE on the PROJECT page; from then on it saves by itself. Switching off returns to the normal R8.')}</li>
        ${this.has ? `<li>${t(`示范曲目在项目 FACTORY 里：音乐停着时按 ${k('PROJECT')}，用转轮选 FACTORY，按 ${k('ENTER')}（或屏幕下的 LOAD）。`, `The demo pieces are in the project FACTORY: with the music stopped, press ${k('PROJECT')}, choose FACTORY with the wheel and press ${k('ENTER')} (or LOAD under the display).`)}</li>` : ''}</ol>

      <h2><span>6</span>${t('更新 R8DRUM', 'Update R8DRUM')}</h2>
      <p>${t('不用再刷固件。只要把卡上的 <code>R8APPS/DRUM.BIN</code> 换成新的。', 'No flashing. Replace <code>R8APPS/DRUM.BIN</code> on the card with the new one.')} ${this.drum ? `<button type="button" class="drum">${t('下载 DRUM.BIN', 'Download DRUM.BIN')}</button>` : ''}${this.sum ? `<br><span class="sum">SHA-256 <code>${this.sum}</code></span>` : ''}</p>
      ${this.has ? `<p>${t('<b>示范曲目：</b>卡上没有 FACTORY（比如是以前装的），或者想把它恢复成出厂的样子，就只放 <code>R8DRUM</code> 这一部分。它会覆盖 FACTORY 和 <code>SAMPLES/FACTORY</code>：你在 FACTORY 里的改动会没有，你自己的项目和采样不受影响。', '<b>The demo pieces:</b> if the card has no FACTORY (it was set up before), or to get it back as it was made, put only the <code>R8DRUM</code> part on it. It replaces FACTORY and <code>SAMPLES/FACTORY</code>: changes you made in FACTORY are lost, your own projects and samples are not touched.')}
        <button type="button" class="pieces">${t('下载示范曲目（zip）', 'Download the demo pieces (zip)')}</button>${fsa ? `<button type="button" class="pieces-card">${t('写进 SD 卡…', 'Write them to the SD card…')}</button>` : ''}</p><ol class="checks more" role="status"></ol>` : ''}

      <h2><span>7</span>${t('退回原版', 'Back to Zoom’s firmware')}</h2>
      <p>${t('和第 4 步一样，只是卡上的 <code>R8SYS.BIN</code> 换成 Zoom 的原版。就算启动器出了问题、屏幕什么都不显示，这样也能回去：按住 PLAY 时运行的是引导程序，不是固件。', 'The same as step 4, with Zoom’s own <code>R8SYS.BIN</code> on the card. This works even if the launcher misbehaves or the screen stays dark: what runs while PLAY is held is the boot loader, not the firmware.')}</p>
      <h2>${t('出了问题', 'If something is wrong')}</h2>
      <ul><li>${t('“No Update File”：卡的根目录没有 R8SYS.BIN。关机，检查文件名和位置。', '“No Update File”: there is no R8SYS.BIN in the card’s root. Switch off, and check its name and place.')}</li>
        <li>${t('“Low Battery!”：没接电源适配器，或者电池不够。', '“Low Battery!”: the AC adapter is not connected, or the batteries are low.')}</li>
        <li>${t('列表里没有 DRUM.BIN，或者被拒绝：文件不在 <code>R8APPS</code> 里，或者没拷完整。重新拷一次，正常弹出卡。', 'DRUM.BIN is not in the list, or is refused: it is not in <code>R8APPS</code>, or was not copied completely. Copy it again and eject the card properly.')}</li></ul>
      <h2>${t('致谢', 'Thanks')}</h2>
      <p>${t('R8DRUM 建立在 Andrew Turley 的 <a href="https://github.com/aturley/zoom-r8-hardware-and-firmware">zoom-r8-hardware-and-firmware</a> 之上。是他弄清楚了 R8 的硬件和原厂固件怎样工作，以及怎样安全地在上面运行新的程序。启动器、R8DRUM 运行所依靠的核心和驱动、R8 处理器的模拟器，都是他写的。', 'R8DRUM is built on Andrew Turley’s <a href="https://github.com/aturley/zoom-r8-hardware-and-firmware">zoom-r8-hardware-and-firmware</a>. He worked out how the R8’s hardware and stock firmware work, and how to run new code on it safely. The launcher, the core and drivers R8DRUM runs on, and the simulator of the R8’s processor are his.')}${source() ? ` ${t(`R8DRUM 和这个网页的源代码在 <a href="${source()}">GitHub</a> 上。`, `The source of R8DRUM and of this page is on <a href="${source()}">GitHub</a>.`)}` : ''}</p>
      <p class="small">${t('R8DRUM 不是 Zoom 公司的产品，和 Zoom 没有关系。它是 MIT 许可的自由软件。DRUM.BIN、APP.BIN 和启动器里有几个 TI 编译器的运行库函数，按 TI 的 BSD 许可使用。全文见 <a href="LICENSES.txt">LICENSES.txt</a>。', 'R8DRUM is not a product of Zoom Corporation and has nothing to do with it. It is free software under the MIT licence. DRUM.BIN, APP.BIN and the launcher contain a few runtime functions of TI’s compiler, used under TI’s BSD licence. The full texts are in <a href="LICENSES.txt">LICENSES.txt</a>.')}</p>
    </article>`;
    const $ = s => this.el.querySelector(s), input = $('input[type=file]'), drop = $('.drop');
    input.onchange = () => input.files[0] && this.take(input.files[0]);
    drop.ondragover = e => { e.preventDefault(); drop.classList.add('over'); }; drop.ondragleave = () => drop.classList.remove('over'); drop.ondrop = e => { e.preventDefault(); drop.classList.remove('over'); const f = e.dataTransfer.files[0]; if (f) this.take(f); };
    $('.zipit').onclick = async () => this.save('R8DRUM-card.zip', await this.bundle()); if ($('.card')) $('.card').onclick = () => this.pick();
    if ($('.drum')) $('.drum').onclick = () => this.save('DRUM.BIN', this.drum);
    if ($('.pieces')) $('.pieces').onclick = async () => { const f = await this.pieces(); if (f) this.save('R8DRUM-factory.zip', zip(f)); else this.more([[0, t('示范曲目没能取到。', 'The demo pieces could not be fetched.')]]); };
    if ($('.pieces-card')) $('.pieces-card').onclick = () => this.pick(true);
    if (this.lines) this.show(this.lines, this.made);
  }
  show(lines, ok) { this.lines = lines; this.el.querySelector('.checks').innerHTML = lines.map(([good, s]) => `<li class="${good ? 'good' : 'bad'}">${s}</li>`).join(''); this.el.querySelector('.get').hidden = !ok; }
  async take(file) {
    const L = [], b = new Uint8Array(await file.arrayBuffer()), p = this.patch; this.made = null;
    if (!p) return this.show([[0, t('这份网站没有带启动器的补丁（要先生成，见 web/README.md）。', 'This copy of the site has no launcher patch (it has to be made first: see web/README.md).')]], false);
    const s = await sha256(b); L.push([1, t(`读了 ${file.name}：${b.length} 字节。`, `Read ${file.name}: ${b.length} bytes.`)]);
    if (s === p.result.sha256) return this.show([...L, [0, t('这已经是启动器固件了，不用再打补丁。', 'This is already the launcher firmware; it needs no patch.')]], false);
    if (s !== p.stock.sha256) return this.show([...L, [0, t(`这不是 Zoom 的 R8 固件 1.17（SHA-256 ${s.slice(0, 12)}…）。只有这个版本能打补丁。`, `This is not Zoom’s R8 firmware 1.17 (SHA-256 ${s.slice(0, 12)}…). Only that version can be patched.`)]], false);
    L.push([1, t('是 Zoom 的原版 1.17。', 'It is Zoom’s own 1.17.')]);
    const out = apply(b, p), r = await sha256(out);
    if (r !== p.result.sha256) return this.show([...L, [0, t('结果和我们的工具不一样，不给下载。请报告这个问题。', 'The result differs from what our tool makes, so it is not offered. Please report this.')]], false);
    this.made = out; L.push([1, t(`补丁打好了，结果和我们的工具生成的逐字节相同（${r.slice(0, 12)}…）。`, `Patched; the result is byte for byte what our tool makes (${r.slice(0, 12)}…).`)]);
    if (!this.drum || !this.chooser) L.push([0, t('这份网站没有带 DRUM.BIN 和 APP.BIN，zip 里只有固件。', 'This copy of the site has no DRUM.BIN and APP.BIN; the zip holds the firmware only.')]);
    this.show(L, true);
  }
  more(lines) { this.el.querySelector('.checks.more').innerHTML = lines.map(([good, s]) => `<li class="${good ? 'good' : 'bad'}">${s}</li>`).join(''); }
  async bundle() { return zip(await this.files()); }
  async files() { return [['R8SYS.BIN', this.made], ...(this.chooser ? [['APP.BIN', this.chooser]] : []), ...(this.drum ? [['R8APPS/DRUM.BIN', this.drum]] : []), ...(this.has && await this.pieces() || [])]; }
  save(name, data) { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([data])); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 1000); }
  async pick(only) {                                        // only: the demo pieces, onto a card that has R8DRUM already
    let root; try { root = await showDirectoryPicker({ id: 'r8card', mode: 'readwrite' }); } catch { return; }
    if (only) { const f = await this.pieces(); return this.more(f ? (await this.write(root, f)).lines : [[0, t('示范曲目没能取到。', 'The demo pieces could not be fetched.')]]); }
    const r = await this.write(root, await this.files()); this.show([...this.lines, ...r.lines], true);
  }
  // onto a card that the visitor chose: only the files above, never over one of the three that must not be there
  async write(root, files) {
    const names = []; for await (const [n] of root.entries()) names.push(n.toUpperCase());
    const bad = NEVER.filter(n => names.includes(n)); if (bad.length) return { ok: false, lines: [[0, t(`卡上有 ${bad.join('、')}。先把它删掉，再试一次。什么都没写。`, `The card holds ${bad.join(', ')}. Delete it first, then try again. Nothing was written.`)]] };
    if (!names.includes('ZOOM_R8') && !confirm(t('这张卡上没有 ZOOM_R8 文件夹，可能不是 R8 的卡。还是要写吗？', 'This card has no ZOOM_R8 folder; it may not be the R8’s card. Write anyway?'))) return { ok: false, lines: [[0, t('没写。', 'Nothing was written.')]] };
    const lines = [];
    for (const [path, data] of files) {
      const parts = path.split('/'); let d = root; for (const p of parts.slice(0, -1)) d = await d.getDirectoryHandle(p, { create: true });
      const h = await d.getFileHandle(parts.at(-1), { create: true }), w = await h.createWritable(); await w.write(data); await w.close();
      const back = new Uint8Array(await (await h.getFile()).arrayBuffer()), same = await sha256(back) === await sha256(data);
      if (!same || !path.startsWith('R8DRUM/SAMPLES/')) lines.push([same, same ? t(`写好了 ${path}，读回来核对过。`, `Wrote ${path} and read it back.`) : t(`${path} 读回来不一样！`, `${path} reads back differently!`)]);
    }
    const n = files.filter(([p]) => p.startsWith('R8DRUM/SAMPLES/')).length; if (n) lines.push([1, t(`写好了 ${n} 个采样到 R8DRUM/SAMPLES/FACTORY，都读回来核对过。`, `Wrote ${n} samples to R8DRUM/SAMPLES/FACTORY and read each one back.`)]);
    lines.push([1, files.some(([p]) => p === 'R8SYS.BIN') ? t('在电脑上正常弹出卡，然后做第 4 步。', 'Eject the card properly, then go on with step 4.') : t('在电脑上正常弹出卡。R8DRUM 的 PROJECT 页上就有 FACTORY 了。', 'Eject the card properly. FACTORY is then on R8DRUM’s PROJECT page.')]); return { ok: lines.every(l => l[0]), lines };
  }
}
