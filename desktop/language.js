import { defaults } from './graphic-options.mjs';

export const locales = await window.graphics.loadLocales();

export function t(key) {
    const messages = locales[document.documentElement.lang];
    return messages?.[key] ?? locales[defaults.language][key] ?? key;
}

// 只更新标记过的文字和属性，保留搜索词和消息草稿。
export function setLanguage(language) {
    document.documentElement.lang = language;
    for (const el of document.querySelectorAll('[data-i18n]')) {
        el.textContent = t(el.dataset.i18n);
    }
    for (const name of ['aria-label', 'title', 'placeholder']) {
        const attribute = 'data-i18n-' + name;
        for (const el of document.querySelectorAll('[' + attribute + ']')) {
            el.setAttribute(name, t(el.getAttribute(attribute)));
        }
    }
}
