const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { loadGraphics, saveGraphics } = require('../graphic-store');
const locales = require('../locale-store');

function configPath(t) {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'agenthub-graphics-'));
    t.after(() => fs.rmSync(dir, { recursive: true }));
    return path.join(dir, 'graphic.json');
}

const defaults = { fontSize: 14, fontFamily: 'serif', theme: 'system', language: 'zh-CN' };

test('首次启动创建配置，仅保存并恢复四项图像偏好', t => {
    const file = configPath(t);
    assert.deepEqual(loadGraphics(file), defaults);
    assert.deepEqual(JSON.parse(fs.readFileSync(file, 'utf8')), defaults);

    const changed = { fontSize: 18, fontFamily: 'pingfang', theme: 'dark', language: 'en' };
    saveGraphics(file, { ...changed, draft: '不应写入' });
    assert.deepEqual(JSON.parse(fs.readFileSync(file, 'utf8')), changed);
    assert.deepEqual(loadGraphics(file), changed);
});

test('保留已选字体，缺失或不受支持时使用衬线', t => {
    const file = configPath(t);
    for (const fontFamily of ['system', 'sans', 'mono', 'serif', 'pingfang', 'heiti', 'hiragino', 'stsong', 'avenir', 'baskerville', 'courier']) {
        saveGraphics(file, { fontFamily });
        assert.equal(loadGraphics(file).fontFamily, fontFamily);
    }
    for (const fontFamily of [undefined, 'unknown', 'constructor', ['mono']]) {
        saveGraphics(file, { fontFamily });
        assert.equal(loadGraphics(file).fontFamily, 'serif');
    }
});

test('恢复已加载的语言，未知语言和无效类型回退到简体中文', t => {
    const file = configPath(t);
    for (const language of Object.keys(locales)) {
        saveGraphics(file, { language });
        assert.equal(loadGraphics(file).language, language);
    }
    for (const language of ['unknown', 'constructor', ['en'], null]) {
        saveGraphics(file, { language });
        assert.equal(loadGraphics(file).language, defaults.language);
    }
});

test('无效字段单独回退，损坏的配置在读取时保持原样', t => {
    const file = configPath(t);
    fs.writeFileSync(file, '{"fontSize":99,"fontFamily":null,"theme":"light"}');
    assert.deepEqual(loadGraphics(file), { ...defaults, theme: 'light' });

    fs.writeFileSync(file, '{"theme":');
    assert.deepEqual(loadGraphics(file), defaults);
    assert.equal(fs.readFileSync(file, 'utf8'), '{"theme":');
});
