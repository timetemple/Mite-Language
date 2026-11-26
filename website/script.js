'use strict';

// Minimal Mite/Luau syntax highlighter — no external dependencies.
const KEYWORDS = new Set([
  'and', 'break', 'continue', 'do', 'else', 'elseif', 'end', 'false',
  'for', 'function', 'if', 'in', 'local', 'nil', 'not', 'or', 'repeat',
  'return', 'then', 'true', 'until', 'while', 'export', 'type',
  'class', 'struct', 'public', 'private', 'protected', 'super'
]);
const TYPES = new Set(['string', 'number', 'boolean', 'any', 'unknown', 'never']);
const BUILTINS = new Set([
  'print', 'input', 'wait', 'require', 'pairs', 'ipairs', 'next', 'select',
  'setmetatable', 'getmetatable', 'rawget', 'rawset', 'rawequal', 'rawlen',
  'tonumber', 'tostring', 'type', 'typeof', 'pcall', 'xpcall', 'error',
  'assert', 'gcinfo', 'collectgarbage', 'unpack'
]);
const LIBS = new Set(['math', 'string', 'table', 'bit32', 'utf8', 'buffer', 'coroutine']);

const TOKEN_RE = /(--\[\[[\s\S]*?\]\]|--[^\n]*)|(`(?:\\.|[^`\\])*`|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(\b0[xX][0-9a-fA-F]+\b|\b\d+(?:\.\d+)?\b)|([A-Za-z_][A-Za-z0-9_]*)|(\.\.\.|[+\-*/%^#~=<>]=?|::|[.,:;(){}\[\]])/g;

function escapeHtml(text) {
  return text
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

function highlight(code) {
  let html = '';
  let last = 0;
  let prev = '';
  let match;

  TOKEN_RE.lastIndex = 0;
  while ((match = TOKEN_RE.exec(code)) !== null) {
    html += escapeHtml(code.slice(last, match.index));
    const full = match[0];
    const comment = match[1];
    const string = match[2];
    const number = match[3];
    const ident = match[4];
    const operator = match[5];

    if (comment) {
      html += '<span class="tok-com">' + escapeHtml(comment) + '</span>';
      prev = '';
    } else if (string) {
      html += '<span class="tok-str">' + escapeHtml(string) + '</span>';
      prev = '';
    } else if (number) {
      html += '<span class="tok-num">' + escapeHtml(number) + '</span>';
      prev = '';
    } else if (ident) {
      let cls = '';
      if (KEYWORDS.has(ident)) cls = 'tok-key';
      else if (TYPES.has(ident) || prev === 'class' || prev === 'struct') cls = 'tok-type';
      else if (BUILTINS.has(ident)) cls = 'tok-builtin';
      else if (LIBS.has(ident) || prev === 'function') cls = 'tok-fn';

      html += cls
        ? '<span class="' + cls + '">' + escapeHtml(ident) + '</span>'
        : escapeHtml(ident);
      prev = ident;
    } else if (operator) {
      html += '<span class="tok-op">' + escapeHtml(operator) + '</span>';
      prev = '';
    }

    last = match.index + full.length;
  }

  html += escapeHtml(code.slice(last));
  return html;
}

function setupCodeBlocks() {
  document.querySelectorAll('pre > code').forEach((code) => {
    const source = code.textContent;
    code.classList.add('lang');
    code.innerHTML = highlight(source);
  });
}

function setupTabs() {
  const tabs = Array.from(document.querySelectorAll('.tab'));
  const panels = Array.from(document.querySelectorAll('.tab-panel'));

  tabs.forEach((tab) => {
    tab.addEventListener('click', () => {
      const target = tab.dataset.tab;
      tabs.forEach((t) => {
        const active = t === tab;
        t.classList.toggle('active', active);
        t.setAttribute('aria-selected', String(active));
      });
      panels.forEach((panel) => {
        panel.classList.toggle('active', panel.id === 'panel-' + target);
      });
    });
  });
}

function setupCopyButtons() {
  document.querySelectorAll('.copy').forEach((button) => {
    button.addEventListener('click', async () => {
      const window = button.closest('.code-window');
      const code = window && window.querySelector('code');
      if (!code) return;
      try {
        await navigator.clipboard.writeText(code.textContent);
        button.textContent = 'Copied!';
        setTimeout(() => { button.textContent = 'Copy'; }, 1500);
      } catch (error) {
        button.textContent = 'Select text';
        setTimeout(() => { button.textContent = 'Copy'; }, 1500);
      }
    });
  });
}

document.addEventListener('DOMContentLoaded', () => {
  setupCodeBlocks();
  setupTabs();
  setupCopyButtons();
});
