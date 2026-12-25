const fs = require('node:fs');
const path = require('node:path');
const { defaults } = require('./graphic-options.mjs');

const directory = path.join(__dirname, 'locales');
const locales = {
    [defaults.language]: require(`./locales/${defaults.language}.json`),
};

// 默认语言排在首位，也用于补全其他语言缺少的文案。
for (const file of fs.readdirSync(directory)) {
    if (!file.endsWith('.json')) continue;
    try {
        const code = new Intl.Locale(path.basename(file, '.json')).toString();
        if (Object.hasOwn(locales, code)) continue;
        const messages = JSON.parse(fs.readFileSync(path.join(directory, file), 'utf8'));
        if (Object.values(messages).some(value => typeof value !== 'string') || !messages['language.name']?.trim()) {
            throw new Error('语言文件需要包含 language.name，且所有文案必须是字符串');
        }
        locales[code] = messages;
    } catch (error) {
        console.warn(`跳过无效语言文件 ${file}`, error);
    }
}

module.exports = locales;
