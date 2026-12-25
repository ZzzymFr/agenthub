// 主进程校验配置和设置页生成下拉列表共用同一组预设。
export const defaults = Object.freeze({
    fontSize: 14,
    fontFamily: 'serif',
    theme: 'system',
    language: 'zh-CN',
});

export const fonts = {
    serif: 'Georgia, "Songti SC", SimSun, serif',
    system: 'system-ui, sans-serif',
    sans: '"Helvetica Neue", Arial, "Hiragino Sans GB", "Microsoft YaHei", sans-serif',
    mono: 'ui-monospace, Menlo, Consolas, monospace',
    pingfang: '"PingFang SC", "Microsoft YaHei", "Noto Sans CJK SC", sans-serif',
    heiti: '"Heiti SC", SimHei, "Noto Sans CJK SC", sans-serif',
    hiragino: '"Hiragino Sans GB", "Microsoft YaHei", sans-serif',
    stsong: 'STSong, "Songti SC", SimSun, "Noto Serif CJK SC", serif',
    avenir: '"Avenir Next", "Segoe UI", "PingFang SC", sans-serif',
    baskerville: 'Baskerville, "Palatino Linotype", "Songti SC", SimSun, serif',
    courier: '"Courier New", "Liberation Mono", "Heiti SC", monospace',
};
