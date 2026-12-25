const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const locales = require('../locale-store');
const { fonts } = require('../graphic-options.mjs');

test('内置中英文的翻译键一致，文案均非空', () => {
    const chinese = locales['zh-CN'];
    assert.deepEqual(Object.keys(locales.en).sort(), Object.keys(chinese).sort());
    for (const messages of [chinese, locales.en]) {
        for (const [key, value] of Object.entries(messages)) assert.ok(value.trim(), key);
    }
});

test('默认语言覆盖页面标签、属性、快捷提示和字体选项', () => {
    const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8');
    const keys = html.matchAll(/data-(?:i18n[\w-]*|prompt)="([^"]+)"/g);
    const messages = locales['zh-CN'];
    for (const [, key] of keys) assert.ok(messages[key], key);
    for (const id of Object.keys(fonts)) assert.ok(messages['font.' + id], id);
});
