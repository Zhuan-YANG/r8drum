// Chinese and English. t(zh, en) picks one; elements with data-zh and data-en are filled by translate(). The page is in English unless the
// visitor asks for Chinese (the 中文 button, kept like any setting, or ?lang=zh), whatever the browser's own language.
import { setting } from './store.js';
const saved = setting.get('lang');
export let lang = new URLSearchParams(location.search).get('lang') || saved || 'en';
export const t = (zh, en) => lang === 'zh' ? zh : en;
export const pick = p => Array.isArray(p) ? p[lang === 'zh' ? 0 : p.length - 1] : p;
const watchers = [];
export const onLang = f => { watchers.push(f); f(); };
export function translate(root = document) { for (const e of root.querySelectorAll('[data-zh]')) e.innerHTML = e.dataset[lang]; for (const e of root.querySelectorAll('[data-title-zh]')) e.title = e.dataset[lang === 'zh' ? 'titleZh' : 'titleEn']; }
export function setLang(l) { lang = l; setting.set('lang', l); document.documentElement.lang = l === 'zh' ? 'zh-CN' : 'en'; translate(); for (const f of watchers) f(); }
