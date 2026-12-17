// demo_console.js
(function () {
    'use strict';

    const MAX_ENTRIES = 500;
    const MAX_DOM_ENTRIES = 300;

    const entries = [];
    const original = {};

    let panel = null, list = null, clearButton = null, pauseButton = null, hideButton = null, showButton = null;
    let paused = false;

    function truncate(text, max) {
        if (typeof text !== 'string') text = String(text);
        return text.length > max ? text.slice(0, max) + '…' : text;
    }

    function formatValue(value, depth, seen) {
        try {
            if (value === null) return 'null';
            if (value === undefined) return 'undefined';
            const type = typeof value;
            if (type === 'string') return value;
            if (type === 'number' || type === 'boolean') return String(value);
            if (type === 'bigint') return value.toString() + 'n';
            if (type === 'symbol') return value.toString();
            if (type === 'function') return `[Function ${value.name || 'anonymous'}]`;
            if (value instanceof Error) return `${value.name}: ${value.message}${value.stack ? '\n' + value.stack : ''}`;
            if (typeof Node !== 'undefined' && value instanceof Node) return `[${value.nodeName}]`;
            if (depth >= 3) return Array.isArray(value) ? '[Array]' : '[Object]';
            if (seen.has(value)) return '[Circular]';
            seen.add(value);

            if (Array.isArray(value)) {
                const limit = Math.min(value.length, 20);
                const parts = [];
                for (let i = 0; i < limit; ++i) parts.push(formatValue(value[i], depth + 1, seen));
                if (value.length > 20) parts.push('…');
                return `[${parts.join(', ')}]`;
            }

            const keys = Object.keys(value);
            const limit = Math.min(keys.length, 20);
            const parts = [];
            for (let i = 0; i < limit; ++i) {
                const key = keys[i];
                try { parts.push(`${key}: ${formatValue(value[key], depth + 1, seen)}`); } 
                catch { parts.push(`${key}: [Unreadable]`); }
            }
            if (keys.length > 20) parts.push('…');
            return `{ ${parts.join(', ')} }`;
        } catch { return String(value); }
    }

    function formatArgs(args) {
        return Array.from(args).map((arg) => truncate(formatValue(arg, 0, new WeakSet()), 8000)).join(' ');
    }

    function timestamp(date) {
        const ms = String(date.getMilliseconds()).padStart(3, '0');
        return `${date.toTimeString().split(' ')[0]}.${ms}`;
    }

    function injectStyles() {
        const style = document.createElement('style');
        style.textContent = `
            #demo_console {
                position: fixed;
                left: calc(10px + env(safe-area-inset-left));
                right: calc(10px + env(safe-area-inset-right));
                bottom: calc(10px + env(safe-area-inset-bottom));
                height: 35vh;
                max-height: 300px;
                z-index: 2147483646;
                display: flex;
                flex-direction: column;
                overflow: hidden;
                background: rgba(5, 7, 12, 0.92);
                color: #d9e3ff;
                border: 1px solid rgba(110, 150, 255, 0.35);
                border-radius: 12px;
                font: 12px/1.35 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
                box-shadow: 0 18px 50px rgba(0, 0, 0, 0.45);
                backdrop-filter: blur(10px);
                -webkit-backdrop-filter: blur(10px);
            }
            #demo_console.hidden { display: none; }
            .demo_console_bar {
                display: flex;
                align-items: center;
                gap: 8px;
                padding: 8px 12px;
                border-bottom: 1px solid rgba(110, 150, 255, 0.22);
                background: rgba(20, 26, 42, 0.65);
            }
            .demo_console_title { font-weight: 600; opacity: 0.85; margin-right: auto; }
            .demo_console_bar button {
                border: 1px solid rgba(110, 150, 255, 0.35);
                background: rgba(10, 14, 24, 0.9);
                color: #d9e3ff;
                border-radius: 8px;
                padding: 8px 14px;
                cursor: pointer;
                font: inherit;
                font-size: 13px;
                min-height: 36px; /* Touch target */
            }
            .demo_console_bar button:active { background: rgba(45, 60, 95, 0.9); }
            #demo_console_list {
                margin: 0; padding: 8px; overflow: auto; white-space: pre-wrap;
                word-break: break-word; flex: 1; -webkit-overflow-scrolling: touch;
            }
            .demo_console_entry { padding: 3px 0; border-bottom: 1px solid rgba(255, 255, 255, 0.05); }
            .demo_console-log { color: #c8d7ff; }
            .demo_console-warn { color: #ffd166; }
            .demo_console-error { color: #ff7b7b; }

            #demo_console_show {
                position: fixed;
                right: calc(16px + env(safe-area-inset-right));
                bottom: calc(16px + env(safe-area-inset-bottom));
                z-index: 2147483647;
                padding: 12px 18px;
                border-radius: 999px;
                border: 1px solid rgba(110, 150, 255, 0.35);
                background: rgba(10, 14, 24, 0.92);
                color: #d9e3ff;
                font: 14px/1 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
                font-weight: bold;
                cursor: pointer;
                box-shadow: 0 12px 30px rgba(0, 0, 0, 0.35);
                min-height: 44px; /* iOS standard touch target */
                display: flex;
                align-items: center;
            }
            #demo_console_show:active { background: rgba(45, 60, 95, 0.9); }
        `;
        document.head.appendChild(style);
    }

    function makeEntryElement(entry) {
        const div = document.createElement('div');
        div.className = `demo_console_entry demo_console-${entry.level}`;
        div.textContent = `[${timestamp(entry.time)}] ${entry.level.toUpperCase()} ${entry.text}`;
        return div;
    }

    function trimDom() {
        if (!list) return;
        while (list.children.length > MAX_DOM_ENTRIES) list.removeChild(list.firstChild);
    }

    function renderEntry(entry) {
        if (!list || paused) return;
        const nearBottom = list.scrollHeight - list.scrollTop - list.clientHeight < 48;
        list.appendChild(makeEntryElement(entry));
        trimDom();
        if (nearBottom || entry.level === 'error') list.scrollTop = list.scrollHeight;
    }

    function renderAll() {
        if (!list) return;
        list.innerHTML = '';
        const visible = entries.slice(-MAX_DOM_ENTRIES);
        for (const entry of visible) list.appendChild(makeEntryElement(entry));
        trimDom();
        list.scrollTop = list.scrollHeight;
    }

    function clear() {
        entries.length = 0;
        if (list) list.innerHTML = '';
    }

    function show() {
        if (panel) panel.classList.remove('hidden');
        if (showButton) showButton.style.display = 'none';
    }

    function hide() {
        if (panel) panel.classList.add('hidden');
        if (showButton) showButton.style.display = 'flex';
    }

    function togglePause() {
        paused = !paused;
        if (pauseButton) pauseButton.textContent = paused ? 'Resume' : 'Pause';
        if (!paused) renderAll();
    }

    function addEntry(level, args) {
        const entry = { level, time: new Date(), text: formatArgs(args) };
        entries.push(entry);
        if (entries.length > MAX_ENTRIES) entries.splice(0, entries.length - MAX_ENTRIES);
        renderEntry(entry);
    }

    function capture(level, args) {
        try { if (typeof original[level] === 'function') original[level](...args); } catch {}
        try { addEntry(level, args); } catch {}
    }

    function createUI() {
        if (panel || !document.body) return;
        injectStyles();

        panel = document.createElement('div');
        panel.id = 'demo_console';
        panel.innerHTML = `
            <div class="demo_console_bar">
                <span class="demo_console_title">Console</span>
                <button type="button" data-action="clear">Clear</button>
                <button type="button" data-action="pause">Pause</button>
                <button type="button" data-action="hide">Hide</button>
            </div>
            <pre id="demo_console_list"></pre>
        `;
        document.body.appendChild(panel);

        list = panel.querySelector('#demo_console_list');
        clearButton = panel.querySelector('[data-action="clear"]');
        pauseButton = panel.querySelector('[data-action="pause"]');
        hideButton = panel.querySelector('[data-action="hide"]');

        clearButton.addEventListener('click', clear);
        pauseButton.addEventListener('click', togglePause);
        hideButton.addEventListener('click', hide);

        showButton = document.createElement('button');
        showButton.id = 'demo_console_show';
        showButton.type = 'button';
        showButton.textContent = 'Show Console';
        showButton.style.display = 'none';
        showButton.addEventListener('click', show);
        document.body.appendChild(showButton);

        renderAll();
    }

    const methods = ['log', 'warn', 'error'];
    for (const method of methods) {
        original[method] = typeof console[method] === 'function' ? console[method].bind(console) : function () {};
        console[method] = function (...args) { capture(method, args); };
    }

    window.addEventListener('error', (event) => {
        console.error('Uncaught error:', event.message, `${event.filename}:${event.lineno}:${event.colno}`, event.error || '');
    });
    window.addEventListener('unhandledrejection', (event) => {
        console.error('Unhandled promise rejection:', event.reason);
    });

    if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', createUI);
    else createUI();

    window.demoConsole = { clear, show, hide, togglePause };
})();