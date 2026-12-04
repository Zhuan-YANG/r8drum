// Chinese and English. t(zh, en) picks one; elements with data-zh and data-en are filled by translate().
const saved = (() => { try { return localStorage.getItem('lang'); } catch { return null; } })();
export let lang = new URLSearchParams(location.search).get('lang') || saved || (navigator.language?.startsWith('zh') ? 'zh' : 'en');
export const t = (zh, en) => lang === 'zh' ? zh : en;
export const pick = p => Array.isArray(p) ? p[lang === 'zh' ? 0 : p.length - 1] : p;
const watchers = [];
export const onLang = f => { watchers.push(f); f(); };
export function translate(root = document) { for (const e of root.querySelectorAll('[data-zh]')) e.innerHTML = e.dataset[lang]; for (const e of root.querySelectorAll('[data-title-zh]')) e.title = e.dataset[lang === 'zh' ? 'titleZh' : 'titleEn']; }
export function setLang(l) { lang = l; try { localStorage.setItem('lang', l); } catch { /* private window */ } document.documentElement.lang = l === 'zh' ? 'zh-CN' : 'en'; translate(); for (const f of watchers) f(); }
