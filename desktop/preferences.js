import { locales, setLanguage, t } from './language.js';
import { defaults, fonts } from './graphic-options.mjs';

const root = document.documentElement;
const systemDark = matchMedia('(prefers-color-scheme: dark)');
const smaller = document.querySelector('#smaller');
const larger = document.querySelector('#larger');
const family = document.querySelector('#font-family');
const language = document.querySelector('#language');
const themes = document.querySelectorAll('input[name="theme"]');
const error = document.querySelector('#storage-error');

function applyTheme(theme) {
    root.dataset.theme = theme;
    root.classList.toggle('dark', theme === 'dark' || (theme === 'system' && systemDark.matches));
    for (const radio of themes) radio.checked = radio.value === theme;
}

export async function initPreferences(refreshLabels) {
    let settings;
    try {
        settings = await window.graphics.load();
    } catch {
        settings = { ...defaults };
        error.hidden = false;
    }

    for (const [code, messages] of Object.entries(locales)) {
        const option = new Option(messages['language.name'], code);
        option.lang = code;
        language.add(option);
    }

    function apply() {
        if (root.lang !== settings.language) {
            setLanguage(settings.language);
            family.replaceChildren(...Object.keys(fonts).map(id => new Option(t('font.' + id), id)));
            refreshLabels();
        }
        root.style.fontSize = settings.fontSize + 'px';
        family.value = settings.fontFamily;
        root.style.fontFamily = fonts[settings.fontFamily];
        document.querySelector('#font-size').value = settings.fontSize + ' px';
        smaller.disabled = settings.fontSize <= 12;
        larger.disabled = settings.fontSize >= 18;
        applyTheme(settings.theme);
        language.value = settings.language;
    }

    async function change(key, value) {
        settings[key] = value;
        apply();
        try {
            await window.graphics.save(settings);
            error.hidden = true;
        } catch {
            error.hidden = false;
        }
    }

    smaller.addEventListener('click', () => change('fontSize', settings.fontSize - 1));
    larger.addEventListener('click', () => change('fontSize', settings.fontSize + 1));
    family.addEventListener('change', () => change('fontFamily', family.value));
    language.addEventListener('change', () => change('language', language.value));
    for (const radio of themes) {
        radio.addEventListener('change', () => change('theme', radio.value));
    }
    systemDark.addEventListener('change', () => applyTheme(settings.theme));
    document.querySelector('#theme').addEventListener('click', () => {
        change('theme', root.classList.contains('dark') ? 'light' : 'dark');
    });
    document.querySelector('#graphics-tab').addEventListener('click', () => {
        document.querySelector('#graphics').scrollTop = 0;
        document.querySelector('#graphics-heading').focus();
    });
    apply();
}
