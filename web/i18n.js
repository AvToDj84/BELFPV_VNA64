// The language of the web pages: English or Ukrainian, chosen with the [data-lang] buttons and remembered.
// SPDX-License-Identifier: GPL-3.0-or-later

/** TXT is { en: {key: text}, uk: {...} }. Fills every [data-t], [data-alt], [data-label] and
 *  [data-title] (icon buttons: tooltip and name) element.
 *  onChange() runs after that, for text the page sets itself. Call apply() once the page is ready. */
export function startLang(TXT, onChange = () => {}) {
  let lang = 'en';
  try { const s = localStorage.getItem('lang'); lang = s in TXT ? s : (navigator.language || '').toLowerCase().startsWith('uk') ? 'uk' : 'en'; } catch { /* storage blocked */ }
  const t = (k) => TXT[lang][k];
  const all = (sel, f) => document.querySelectorAll(sel).forEach(f);
  function apply() {
    document.documentElement.lang = lang;
    all('[data-t]', (e) => { e.textContent = t(e.dataset.t); });
    all('[data-alt]', (e) => { e.alt = t(e.dataset.alt); });
    all('[data-label]', (e) => { e.setAttribute('aria-label', t(e.dataset.label)); });
    all('[data-title]', (e) => { e.title = t(e.dataset.title); e.setAttribute('aria-label', e.title); });
    all('[data-lang]', (b) => b.setAttribute('aria-pressed', String(b.dataset.lang === lang)));
    onChange();
  }
  all('[data-lang]', (b) => b.addEventListener('click', () => {
    lang = b.dataset.lang; try { localStorage.setItem('lang', lang); } catch { /* storage blocked */ }
    apply();
  }));
  return { t, apply, lang: () => lang };
}
