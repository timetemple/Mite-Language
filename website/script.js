'use strict';

// Minimal Mite/Luau syntax highlighter — no external dependencies and no build step.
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

    if (match[1]) {
      html += '<span class="tok-com">' + escapeHtml(match[1]) + '</span>';
      prev = '';
    } else if (match[2]) {
      html += '<span class="tok-str">' + escapeHtml(match[2]) + '</span>';
      prev = '';
    } else if (match[3]) {
      html += '<span class="tok-num">' + escapeHtml(match[3]) + '</span>';
      prev = '';
    } else if (match[4]) {
      const ident = match[4];
      let cls = '';
      if (KEYWORDS.has(ident)) cls = 'tok-key';
      else if (TYPES.has(ident) || prev === 'class' || prev === 'struct') cls = 'tok-type';
      else if (BUILTINS.has(ident)) cls = 'tok-builtin';
      else if (LIBS.has(ident) || prev === 'function') cls = 'tok-fn';

      html += cls ? '<span class="' + cls + '">' + escapeHtml(ident) + '</span>' : escapeHtml(ident);
      prev = ident;
    } else if (match[5]) {
      html += '<span class="tok-op">' + escapeHtml(match[5]) + '</span>';
      prev = '';
    }

    last = match.index + full.length;
  }

  return html + escapeHtml(code.slice(last));
}

function setupCodeBlocks() {
  document.querySelectorAll('pre > code').forEach((code) => {
    code.classList.add('lang');
    code.innerHTML = highlight(code.textContent);
  });
}

function setupTabs() {
  const tabs = Array.from(document.querySelectorAll('[role="tab"]'));
  if (!tabs.length) return;

  function select(tab) {
    tabs.forEach((t) => {
      const active = t === tab;
      t.setAttribute('aria-selected', String(active));
      t.tabIndex = active ? 0 : -1;
      const panel = document.getElementById(t.getAttribute('aria-controls'));
      if (panel) panel.hidden = !active;
    });
  }

  tabs.forEach((tab, index) => {
    tab.addEventListener('click', () => select(tab));
    tab.addEventListener('keydown', (event) => {
      let next = null;
      if (event.key === 'ArrowRight') next = tabs[(index + 1) % tabs.length];
      else if (event.key === 'ArrowLeft') next = tabs[(index - 1 + tabs.length) % tabs.length];
      else if (event.key === 'Home') next = tabs[0];
      else if (event.key === 'End') next = tabs[tabs.length - 1];
      if (next) {
        event.preventDefault();
        select(next);
        next.focus();
      }
    });
  });

  const initial = tabs.find((tab) => tab.getAttribute('aria-selected') === 'true') || tabs[0];
  select(initial);
}

function setupCopyButtons() {
  document.querySelectorAll('.copy').forEach((button) => {
    button.addEventListener('click', async () => {
      const codeWindow = button.closest('.code-window');
      const code = codeWindow && codeWindow.querySelector('code');
      if (!code) return;

      const original = 'Copy';
      try {
        await navigator.clipboard.writeText(code.textContent);
        button.textContent = 'Copied!';
      } catch (error) {
        button.textContent = 'Select text';
        const range = document.createRange();
        range.selectNodeContents(code);
        const selection = globalThis.getSelection ? globalThis.getSelection() : null;
        if (selection) {
          selection.removeAllRanges();
          selection.addRange(range);
        }
      }
      setTimeout(() => { button.textContent = original; }, 1500);
    });
  });
}

function setupTheme() {
  const button = document.getElementById('theme-toggle');
  if (!button) return;

  function sync() {
    const theme = document.documentElement.dataset.theme === 'light' ? 'light' : 'dark';
    const label = theme === 'light' ? 'Switch to dark mode' : 'Switch to light mode';
    button.setAttribute('aria-label', label);
    button.setAttribute('title', label);
  }

  sync();
  button.addEventListener('click', () => {
    const next = document.documentElement.dataset.theme === 'light' ? 'dark' : 'light';
    document.documentElement.dataset.theme = next;
    try { localStorage.setItem('mite-theme', next); } catch (error) { /* private mode */ }
    sync();
  });

  window.matchMedia('(prefers-color-scheme: light)').addEventListener('change', (event) => {
    let stored = null;
    try { stored = localStorage.getItem('mite-theme'); } catch (error) { /* ignore */ }
    if (!stored) {
      document.documentElement.dataset.theme = event.matches ? 'light' : 'dark';
      sync();
    }
  });
}

function setupNav() {
  const toggle = document.getElementById('nav-toggle');
  const header = document.querySelector('.site-header');
  if (!toggle || !header) return;

  toggle.addEventListener('click', () => {
    const open = header.classList.toggle('nav-open');
    toggle.setAttribute('aria-expanded', String(open));
  });

  header.querySelectorAll('.nav-links a').forEach((link) => {
    link.addEventListener('click', () => {
      header.classList.remove('nav-open');
      toggle.setAttribute('aria-expanded', 'false');
    });
  });
}

function setupToc() {
  const links = Array.from(document.querySelectorAll('.guide-toc a[href^="#"]'));
  if (!links.length || !('IntersectionObserver' in window)) return;

  const sections = links
    .map((link) => document.getElementById(link.getAttribute('href').slice(1)))
    .filter(Boolean);

  const observer = new IntersectionObserver((entries) => {
    entries.forEach((entry) => {
      if (!entry.isIntersecting) return;
      links.forEach((link) => {
        const active = link.getAttribute('href') === '#' + entry.target.id;
        if (active) link.setAttribute('aria-current', 'true');
        else link.removeAttribute('aria-current');
      });
    });
  }, { rootMargin: '-80px 0px -70% 0px' });

  sections.forEach((section) => observer.observe(section));
}

document.addEventListener('DOMContentLoaded', () => {
  setupCodeBlocks();
  setupTabs();
  setupCopyButtons();
  setupTheme();
  setupNav();
  setupToc();
});
