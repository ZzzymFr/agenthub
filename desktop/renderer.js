import { t } from './language.js';
import { initPreferences } from './preferences.js';

const root = document.documentElement;
const message = document.querySelector('#message');
const search = document.querySelector('#search');
const notice = document.querySelector('#notice');
const send = document.querySelector('#send');
const sidebarToggle = document.querySelector('#toggle-sidebar');
const compact = matchMedia('(max-width: 880px)');
const mac = navigator.platform.startsWith('Mac');
root.classList.toggle('mac', mac);

function updateSidebarTitle() {
    sidebarToggle.title = t(document.body.classList.contains('sidebar-open') ? 'sidebar.hide' : 'sidebar.show');
}

function setSidebar(open, animate = true) {
    document.body.classList.toggle('sidebar-animated', animate);
    document.body.classList.toggle('sidebar-open', open);
    document.querySelector('#sidebar').inert = !open;
    document.querySelector('main').inert = compact.matches && open;
    sidebarToggle.setAttribute('aria-expanded', String(open));
    updateSidebarTitle();
}

function toggleSidebar() {
    setSidebar(!document.body.classList.contains('sidebar-open'));
}

compact.addEventListener('change', () => setSidebar(!compact.matches, false));
setSidebar(!compact.matches, false);
sidebarToggle.addEventListener('click', toggleSidebar);
document.querySelector('#scrim').addEventListener('click', () => setSidebar(false));

document.querySelector('#shortcuts').addEventListener('click', () => {
    document.querySelector('#keys').showModal();
});

// 界面预览只在当前页面内保留选择，名称与 include/models.h 中的系列一致。
const families = {
    Claude: ['Haiku', 'Sonnet', 'Opus', 'Fable'],
    GPT: ['Sol', 'Astra', 'Luna', 'Terra'],
};
const selected = ['Sonnet', 'Astra'];

function modelPicker(current, index) {
    const label = document.createElement('label');
    label.className = current ? 'model' : 'model add';
    label.title = t(current ? 'models.switch' : 'models.add');
    if (current) label.append(current);
    label.insertAdjacentHTML('beforeend', current
        ? '<svg><use href="#chevron"/></svg>'
        : '<svg><use href="#plus"/></svg>');

    const select = document.createElement('select');
    select.setAttribute('aria-label', current ? t('models.label') + ' ' + (index + 1) : t('models.add'));
    if (!current) {
        const placeholder = new Option(t('models.add'), '');
        placeholder.disabled = true;
        select.add(placeholder);
    }
    for (const [family, models] of Object.entries(families)) {
        const group = document.createElement('optgroup');
        group.label = family;
        for (const name of models) {
            const option = new Option(name, name);
            option.disabled = name !== current && selected.includes(name);
            group.append(option);
        }
        select.append(group);
    }
    if (current && selected.length > 1) select.add(new Option(t('models.remove'), ''));
    select.value = current || '';
    select.addEventListener('change', () => {
        if (select.value) selected[index] = select.value;
        else selected.splice(index, 1);
        renderModels();
        message.focus();
    });
    label.append(select);
    return label;
}

function renderModels() {
    const pickers = selected.map(modelPicker);
    if (selected.length < 3) pickers.push(modelPicker(null, selected.length));
    document.querySelector('#models').replaceChildren(...pickers);
}

function updateDraft() {
    send.disabled = !message.value.trim();
    notice.textContent = '';
}

message.addEventListener('input', updateDraft);
message.addEventListener('keydown', event => {
    if (event.key === 'Enter' && !event.shiftKey && !event.isComposing) {
        event.preventDefault();
        if (!send.disabled) message.form.requestSubmit();
    }
});
const offlineMessage = 'message.offline';
message.form.addEventListener('submit', event => {
    event.preventDefault();
    notice.textContent = t(offlineMessage);
    message.focus();
});

for (const button of document.querySelectorAll('[data-prompt]')) {
    button.addEventListener('click', () => {
        message.setRangeText(t(button.dataset.prompt), 0, 0, 'end');
        updateDraft();
        message.focus();
    });
}

function updateSearch() {
    document.querySelector('#empty-label').textContent = t(search.value.trim() ? 'chat.noResults' : 'chat.empty');
}

search.addEventListener('input', updateSearch);
document.querySelector('#new-chat').addEventListener('click', () => {
    if (compact.matches) setSidebar(false);
    search.value = '';
    message.value = '';
    updateSearch();
    updateDraft();
    message.focus();
});

document.addEventListener('keydown', event => {
    if (event.isComposing || document.querySelector('dialog[open]')) return;
    if (event.key === 'Escape' && compact.matches) setSidebar(false);
    if (!(mac ? event.metaKey : event.ctrlKey) || event.altKey || event.shiftKey) return;
    switch (event.key.toLowerCase()) {
        case 'n': document.querySelector('#new-chat').click(); break;
        case 'b': toggleSidebar(); break;
        case 'k': setSidebar(true); search.focus(); break;
        case ',': document.querySelector('#settings').click(); break;
        default: return;
    }
    event.preventDefault();
});

initPreferences(() => {
    updateSidebarTitle();
    renderModels();
    updateSearch();
    if (notice.textContent) notice.textContent = t(offlineMessage);
});
