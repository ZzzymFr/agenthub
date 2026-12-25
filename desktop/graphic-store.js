const fs = require('node:fs');
const { defaults, fonts } = require('./graphic-options.mjs');
const locales = require('./locale-store');

// 只允许保存界面偏好，未识别的选项单独回退到默认值。
function preferences(data) {
    const { fontSize, fontFamily, theme, language } = data ?? {};
    return {
        fontSize: Number.isInteger(fontSize) && fontSize >= 12 && fontSize <= 18 ? fontSize : defaults.fontSize,
        fontFamily: typeof fontFamily === 'string' && Object.hasOwn(fonts, fontFamily) ? fontFamily : defaults.fontFamily,
        theme: ['light', 'dark', 'system'].includes(theme) ? theme : defaults.theme,
        language: typeof language === 'string' && Object.hasOwn(locales, language) ? language : defaults.language,
    };
}

function loadGraphics(file) {
    try {
        return preferences(JSON.parse(fs.readFileSync(file, 'utf8')));
    } catch (error) {
        if (error.code === 'ENOENT') return saveGraphics(file, {});
        // 保留无法解析的文件，用户主动修改偏好时再写入。
        if (error instanceof SyntaxError) return preferences();
        throw error;
    }
}

function saveGraphics(file, data) {
    const settings = preferences(data);
    const temporary = file + '.' + process.pid + '.tmp';
    fs.writeFileSync(temporary, JSON.stringify(settings, null, 2) + '\n', 'utf8');
    fs.renameSync(temporary, file);
    return settings;
}

module.exports = { loadGraphics, saveGraphics };
