(() => {
  'use strict';

  const THEMES = ['light', 'dark', 'sepia'];
  const THEME_LABELS = { light: 'Sáng', dark: 'Tối', sepia: 'Sepia' };
  const RECENT_KEY = 'xm.recentFiles.v1';
  const PREFS_KEY = 'xm.prefs.v1';
  const MAX_RECENT = 10;

  const ALERT_META = {
    NOTE: {
      label: 'Ghi chú (Note)',
      cls: 'note',
      icon: '<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor" aria-hidden="true"><path d="M0 8a8 8 0 1 1 16 0A8 8 0 0 1 0 8Zm8-6.5a6.5 6.5 0 1 0 0 13 6.5 6.5 0 0 0 0-13ZM6.5 7.75A.75.75 0 0 1 7.25 7h1a.75.75 0 0 1 .75.75v2.75h.25a.75.75 0 0 1 0 1.5h-2a.75.75 0 0 1 0-1.5h.25v-2h-.25a.75.75 0 0 1-.75-.75ZM8 6a1 1 0 1 1 0-2 1 1 0 0 1 0 2Z"/></svg>'
    },
    TIP: {
      label: 'Mẹo (Tip)',
      cls: 'tip',
      icon: '<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor" aria-hidden="true"><path d="M8 1.5c-2.363 0-4 1.69-4 3.75 0 .984.424 1.625.984 2.304l.214.253c.223.264.47.556.673.848.284.411.537.896.621 1.49a.75.75 0 0 1-1.484.211c-.04-.282-.163-.547-.37-.847a8.456 8.456 0 0 0-.542-.68c-.084-.1-.173-.205-.268-.32C3.201 7.75 2.5 6.766 2.5 5.25 2.5 2.31 4.863 0 8 0s5.5 2.31 5.5 5.25c0 1.516-.701 2.5-1.328 3.259-.095.115-.184.22-.268.319-.207.245-.383.453-.541.681-.208.3-.33.565-.37.847a.751.751 0 0 1-1.485-.212c.084-.593.337-1.078.621-1.489.203-.292.45-.584.673-.848.075-.088.147-.173.213-.253.561-.679.985-1.32.985-2.304 0-2.06-1.637-3.75-4-3.75ZM5.75 12h4.5a.75.75 0 0 1 0 1.5h-4.5a.75.75 0 0 1 0-1.5ZM6 15.25a.75.75 0 0 1 .75-.75h2.5a.75.75 0 0 1 0 1.5h-2.5a.75.75 0 0 1-.75-.75Z"/></svg>'
    },
    IMPORTANT: {
      label: 'Quan trọng (Important)',
      cls: 'important',
      icon: '<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor" aria-hidden="true"><path d="M0 1.75C0 .784.784 0 1.75 0h12.5C15.216 0 16 .784 16 1.75v9.5A1.75 1.75 0 0 1 14.25 13H8.06l-2.573 2.573A1.458 1.458 0 0 1 3 14.543V13H1.75A1.75 1.75 0 0 1 0 11.25Zm1.75-.25a.25.25 0 0 0-.25.25v9.5c0 .138.112.25.25.25h2a.75.75 0 0 1 .75.75v2.19l2.72-2.72a.749.749 0 0 1 .53-.22h6.5a.25.25 0 0 0 .25-.25v-9.5a.25.25 0 0 0-.25-.25Zm7 2.25v2.5a.75.75 0 0 1-1.5 0v-2.5a.75.75 0 0 1 1.5 0ZM9 9a1 1 0 1 1-2 0 1 1 0 0 1 2 0Z"/></svg>'
    },
    WARNING: {
      label: 'Cảnh báo (Warning)',
      cls: 'warning',
      icon: '<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor" aria-hidden="true"><path d="M6.457 1.047c.659-1.234 2.427-1.234 3.086 0l6.082 11.378A1.75 1.75 0 0 1 14.082 15H1.918a1.75 1.75 0 0 1-1.543-2.575Zm1.763.707a.25.25 0 0 0-.44 0L1.698 13.132a.25.25 0 0 0 .22.368h12.164a.25.25 0 0 0 .22-.368Zm.53 3.996v2.5a.75.75 0 0 1-1.5 0v-2.5a.75.75 0 0 1 1.5 0ZM9 11a1 1 0 1 1-2 0 1 1 0 0 1 2 0Z"/></svg>'
    },
    CAUTION: {
      label: 'Nguy hiểm (Caution)',
      cls: 'caution',
      icon: '<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor" aria-hidden="true"><path d="M4.47.22A.749.749 0 0 1 5 0h6c.199 0 .389.079.53.22l4.25 4.25c.141.14.22.331.22.53v6a.749.749 0 0 1-.22.53l-4.25 4.25A.749.749 0 0 1 11 16H5a.749.749 0 0 1-.53-.22L.22 11.53A.749.749 0 0 1 0 11V5c0-.199.079-.389.22-.53Zm.84 1.28L1.5 5.31v5.38l3.81 3.81h5.38l3.81-3.81V5.31L10.69 1.5ZM8 4a.75.75 0 0 1 .75.75v3.5a.75.75 0 0 1-1.5 0v-3.5A.75.75 0 0 1 8 4Zm0 8a1 1 0 1 1 0-2 1 1 0 0 1 0 2Z"/></svg>'
    }
  };

  // DOM References
  const elTabsList = document.getElementById('tabs-list');
  const elBtnNewTab = document.getElementById('btn-new-tab');
  const elBtnOpen = document.getElementById('btn-open');
  const elBtnWelcomeOpen = document.getElementById('btn-welcome-open');
  const elBtnToc = document.getElementById('btn-toc');
  const elBtnTocClose = document.getElementById('btn-toc-close');
  const elBtnSearch = document.getElementById('btn-search');
  const elBtnRaw = document.getElementById('btn-raw');
  const elBtnEdit = document.getElementById('btn-edit');
  const elBtnReload = document.getElementById('btn-reload');
  const elBtnWidth = document.getElementById('btn-width');
  const elWidthLabel = document.getElementById('width-label');
  const elBtnZoomOut = document.getElementById('btn-zoom-out');
  const elBtnZoomReset = document.getElementById('btn-zoom-reset');
  const elBtnZoomIn = document.getElementById('btn-zoom-in');
  const elBtnTheme = document.getElementById('btn-theme');
  const elThemeLabel = document.getElementById('theme-label');
  const elBtnPrint = document.getElementById('btn-print');
  const elBtnSettings = document.getElementById('btn-settings');

  const elTocSidebar = document.getElementById('toc-sidebar');
  const elTocList = document.getElementById('toc-list');
  const elViewport = document.getElementById('reader-viewport');
  const elWelcome = document.getElementById('welcome-view');
  const elRecentSection = document.getElementById('recent-section');
  const elRecentList = document.getElementById('recent-list');
  const elBtnClearRecent = document.getElementById('btn-clear-recent');
  const elDocStage = document.getElementById('doc-stage');
  const elEditorPane = document.getElementById('editor-pane');
  const elMdEditor = document.getElementById('md-editor');
  const elEditorStatus = document.getElementById('editor-status');
  const elBtnEditorSplit = document.getElementById('btn-editor-split');
  const elBtnEditorRevert = document.getElementById('btn-editor-revert');
  const elBtnEditorSave = document.getElementById('btn-editor-save');
  const elBtnEditorDone = document.getElementById('btn-editor-done');
  const elMarkdown = document.getElementById('markdown-content');
  const elRawView = document.getElementById('raw-view');
  const elRawCode = document.getElementById('raw-code');

  const elSearchBar = document.getElementById('search-bar');
  const elSearchInput = document.getElementById('search-input');
  const elSearchCount = document.getElementById('search-count');
  const elBtnSearchPrev = document.getElementById('btn-search-prev');
  const elBtnSearchNext = document.getElementById('btn-search-next');
  const elBtnSearchClose = document.getElementById('btn-search-close');

  const elStatusPath = document.getElementById('status-path');
  const elStatusStats = document.getElementById('status-stats');
  const elStatusSep = document.getElementById('status-sep');
  const elStatusPerf = document.getElementById('status-perf');
  const elLiveDot = document.getElementById('live-dot');
  const elDropOverlay = document.getElementById('drop-overlay');
  const elLightbox = document.getElementById('lightbox');
  const elLightboxImg = document.getElementById('lightbox-img');
  const elToast = document.getElementById('toast');
  const elLinkHover = document.getElementById('link-hover-preview');
  const elLinkPopover = document.getElementById('link-popover');
  const elLinkPopoverUrl = document.getElementById('link-popover-url');
  const elBtnLinkOpen = document.getElementById('btn-link-open');
  const elBtnLinkCopy = document.getElementById('btn-link-copy');
  const elBtnLinkZoomImg = document.getElementById('btn-link-zoom-img');

  const elSettingsModal = document.getElementById('settings-modal');
  const elBtnSettingsClose = document.getElementById('btn-settings-close');
  const elOptStartup = document.getElementById('opt-startup');
  const elOptTray = document.getElementById('opt-tray');
  const elDefaultMdBadge = document.getElementById('default-md-badge');
  const elBtnSetDefaultMd = document.getElementById('btn-set-default-md');
  const elBtnUnsetDefaultMd = document.getElementById('btn-unset-default-md');
  const elBtnWinDefaultApps = document.getElementById('btn-win-default-apps');

  const elHljsLight = document.getElementById('hljs-theme-light');
  const elHljsDark = document.getElementById('hljs-theme-dark');

  // Application State
  const state = {
    tabs: [],
    activeTabId: null,
    nextTabSeq: 1,
    theme: 'light',
    width: 'normal',
    zoom: 1,
    tocVisible: false,
    tocObserver: null,
    searchHits: [],
    searchIndex: -1,
    katexPromise: null,
    mermaidPromise: null,
    renderSeq: 0,
    previewTimer: null,
    toastTimer: null,
    pendingLinkUrl: '',
    pendingLinkImgSrc: '',
    pendingLinkImgAlt: ''
  };

  // --- Host Bridge ---
  function postHost(payload) {
    if (window.chrome && window.chrome.webview) {
      window.chrome.webview.postMessage(payload);
    }
  }

  function showToast(msg, isOk = false) {
    elToast.textContent = msg;
    elToast.classList.toggle('toast-ok', Boolean(isOk));
    elToast.classList.remove('hidden');
    clearTimeout(state.toastTimer);
    state.toastTimer = setTimeout(() => {
      elToast.classList.add('hidden');
    }, 3600);
  }

  // --- Preferences & Recent Files ---
  function loadPrefs() {
    try {
      const raw = localStorage.getItem(PREFS_KEY);
      if (raw) {
        const p = JSON.parse(raw);
        if (THEMES.includes(p.theme)) state.theme = p.theme;
        if (p.width === 'wide' || p.width === 'normal') state.width = p.width;
        if (typeof p.zoom === 'number' && p.zoom >= 0.6 && p.zoom <= 2.2) state.zoom = p.zoom;
        if (typeof p.tocVisible === 'boolean') state.tocVisible = p.tocVisible;
      }
    } catch (_) {
      // Ignore storage errors
    }
  }

  function savePrefs() {
    try {
      localStorage.setItem(PREFS_KEY, JSON.stringify({
        theme: state.theme,
        width: state.width,
        zoom: state.zoom,
        tocVisible: state.tocVisible
      }));
    } catch (_) {
      // Ignore storage errors
    }
  }

  function getRecentFiles() {
    try {
      const raw = localStorage.getItem(RECENT_KEY);
      const list = raw ? JSON.parse(raw) : [];
      return Array.isArray(list) ? list : [];
    } catch (_) {
      return [];
    }
  }

  function addRecentFile(path, name) {
    if (!path) return;
    const norm = path.toLowerCase();
    const list = getRecentFiles().filter((item) => item && item.path && item.path.toLowerCase() !== norm);
    list.unshift({ path, name });
    if (list.length > MAX_RECENT) list.length = MAX_RECENT;
    try {
      localStorage.setItem(RECENT_KEY, JSON.stringify(list));
    } catch (_) {
      // Ignore
    }
    renderRecentList();
  }

  function renderRecentList() {
    const list = getRecentFiles();
    elRecentList.innerHTML = '';
    if (list.length === 0) {
      elRecentSection.classList.add('hidden');
      return;
    }
    elRecentSection.classList.remove('hidden');
    for (const item of list) {
      const li = document.createElement('li');
      li.className = 'recent-item';
      const nameSpan = document.createElement('span');
      nameSpan.className = 'recent-name';
      nameSpan.textContent = item.name || item.path.split(/[\\/]/).pop();
      const pathSpan = document.createElement('span');
      pathSpan.className = 'recent-path';
      pathSpan.textContent = item.path;
      li.appendChild(nameSpan);
      li.appendChild(pathSpan);
      li.addEventListener('click', () => {
        postHost({ type: 'openFile', path: item.path });
      });
      elRecentList.appendChild(li);
    }
  }

  // --- Theme, Width, Zoom, TOC Controls ---
  function applyTheme(theme) {
    state.theme = theme;
    document.documentElement.setAttribute('data-theme', theme);
    elThemeLabel.textContent = THEME_LABELS[theme] || theme;
    const isDark = theme === 'dark';
    elHljsLight.disabled = isDark;
    elHljsDark.disabled = !isDark;
    postHost({ type: 'setTheme', dark: isDark });
    savePrefs();
    rerenderMermaidForTheme();
  }

  function cycleTheme() {
    const idx = THEMES.indexOf(state.theme);
    applyTheme(THEMES[(idx + 1) % THEMES.length]);
  }

  function applyWidth(width) {
    state.width = width;
    document.documentElement.setAttribute('data-width', width);
    elWidthLabel.textContent = width === 'wide' ? 'Rộng' : 'Chuẩn';
    savePrefs();
  }

  function applyZoom(zoom) {
    const clamped = Math.round(Math.min(2.2, Math.max(0.6, zoom)) * 100) / 100;
    state.zoom = clamped;
    document.documentElement.style.setProperty('--doc-zoom', String(clamped));
    elBtnZoomReset.textContent = Math.round(clamped * 100) + '%';
    savePrefs();
  }

  function applyTocVisibility(visible) {
    state.tocVisible = visible;
    const hasDoc = Boolean(getActiveTab());
    elTocSidebar.classList.toggle('hidden', !visible || !hasDoc);
    elBtnToc.setAttribute('aria-pressed', String(visible));
    savePrefs();
  }

  // --- Lazy Loaders (KaTeX & Mermaid) ---
  function loadScript(src) {
    return new Promise((resolve, reject) => {
      const s = document.createElement('script');
      s.src = src;
      s.onload = () => resolve();
      s.onerror = () => reject(new Error('Không thể tải ' + src));
      document.head.appendChild(s);
    });
  }

  function loadCss(href) {
    return new Promise((resolve, reject) => {
      const l = document.createElement('link');
      l.rel = 'stylesheet';
      l.href = href;
      l.onload = () => resolve();
      l.onerror = () => reject(new Error('Không thể tải ' + href));
      document.head.appendChild(l);
    });
  }

  function ensureKatex() {
    if (window.katex) return Promise.resolve();
    if (!state.katexPromise) {
      state.katexPromise = Promise.all([
        loadCss('vendor/katex.min.css'),
        loadScript('vendor/katex.min.js')
      ]);
    }
    return state.katexPromise;
  }

  function ensureMermaid() {
    if (window.mermaid) return Promise.resolve();
    if (!state.mermaidPromise) {
      state.mermaidPromise = loadScript('vendor/mermaid.min.js');
    }
    return state.mermaidPromise;
  }

  async function renderMermaidNodes(container) {
    const nodes = Array.from(container.querySelectorAll('.mermaid')).filter((n) => typeof n._mermaidSrc === 'string');
    if (nodes.length === 0) return;
    try {
      await ensureMermaid();
      if (!window.mermaid) {
        throw new Error('Không khởi tạo được thư viện Mermaid.');
      }
      const mermaidTheme = state.theme === 'dark' ? 'dark' : 'default';
      window.mermaid.initialize({
        startOnLoad: false,
        securityLevel: 'strict',
        theme: mermaidTheme
      });

      for (let i = 0; i < nodes.length; i++) {
        const node = nodes[i];
        const src = node._mermaidSrc || '';
        const id = 'xm-mermaid-' + Date.now() + '-' + i;
        try {
          const res = await window.mermaid.render(id, src);
          node.innerHTML = res.svg;
        } catch (err) {
          node.innerHTML = '';
          const pre = document.createElement('pre');
          pre.textContent = src + '\n\n[Lỗi Mermaid: ' + (err && err.message ? err.message : 'Cú pháp không hợp lệ') + ']';
          node.appendChild(pre);
        }
      }
    } catch (err) {
      const msg = err && err.message ? err.message : 'Lỗi tải Mermaid';
      for (const node of nodes) {
        node.textContent = '[Lỗi Mermaid: ' + msg + ']';
      }
      showToast(msg);
    }
  }

  function rerenderMermaidForTheme() {
    if (elMarkdown.classList.contains('hidden')) return;
    const hasMermaid = Array.from(elMarkdown.querySelectorAll('.mermaid')).some((n) => typeof n._mermaidSrc === 'string');
    if (hasMermaid) {
      renderMermaidNodes(elMarkdown);
    }
  }

  // --- Markdown Pre-processing (Code-safe Math & Footnotes) ---
  function stripUtf8Base64(b64) {
    const bin = atob(b64);
    const bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) {
      bytes[i] = bin.charCodeAt(i);
    }
    return new TextDecoder('utf-8').decode(bytes);
  }

  function encodeUtf8Base64(str) {
    const bytes = new TextEncoder().encode(str);
    let bin = '';
    const chunk = 0x8000;
    for (let i = 0; i < bytes.length; i += chunk) {
      bin += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk));
    }
    return btoa(bin);
  }

  function hasMathSyntax(text) {
    return /\$\$[\s\S]+?\$\$|\\\[[\s\S]+?\\\]|\\\([\s\S]+?\\\)|\$[^\s$][^$\n]*?\$/.test(text);
  }

  // Extract math expressions while skipping fenced code blocks and inline code spans
  function extractMathWithPlaceholders(src) {
    const slots = [];
    const pushSlot = (tex, displayMode) => {
      const idx = slots.length;
      slots.push({ tex, displayMode });
      return `\uE000XMMATH${idx}\uE001`;
    };

    let out = '';
    let i = 0;
    const len = src.length;
    let inFence = false;
    let fenceChar = '';
    let fenceLen = 0;

    while (i < len) {
      const atLineStart = i === 0 || src[i - 1] === '\n';

      // Handle fenced code blocks (``` or ~~~)
      if (atLineStart) {
        let j = i;
        while (j < len && (src[j] === ' ' || src[j] === '\t')) j++;
        const ch = src[j];
        if (ch === '`' || ch === '~') {
          let k = j;
          while (k < len && src[k] === ch) k++;
          const runLen = k - j;
          if (!inFence && runLen >= 3) {
            inFence = true;
            fenceChar = ch;
            fenceLen = runLen;
            const nl = src.indexOf('\n', i);
            const end = nl === -1 ? len : nl + 1;
            out += src.slice(i, end);
            i = end;
            continue;
          } else if (inFence && ch === fenceChar && runLen >= fenceLen) {
            const rest = src.slice(k, src.indexOf('\n', k) === -1 ? len : src.indexOf('\n', k));
            if (/^[ \t\r]*$/.test(rest)) {
              inFence = false;
              const nl = src.indexOf('\n', i);
              const end = nl === -1 ? len : nl + 1;
              out += src.slice(i, end);
              i = end;
              continue;
            }
          }
        }
      }

      if (inFence) {
        const nl = src.indexOf('\n', i);
        const end = nl === -1 ? len : nl + 1;
        out += src.slice(i, end);
        i = end;
        continue;
      }

      // Skip inline code spans (`...`)
      if (src[i] === '`') {
        let tickEnd = i;
        while (tickEnd < len && src[tickEnd] === '`') tickEnd++;
        const tickCount = tickEnd - i;
        const closeNeedle = '`'.repeat(tickCount);
        let searchPos = tickEnd;
        let foundClose = -1;
        while (searchPos < len) {
          const idx = src.indexOf(closeNeedle, searchPos);
          if (idx === -1) break;
          if (src[idx + tickCount] !== '`' && (idx === 0 || src[idx - 1] !== '`')) {
            foundClose = idx + tickCount;
            break;
          }
          searchPos = idx + 1;
        }
        if (foundClose !== -1) {
          out += src.slice(i, foundClose);
          i = foundClose;
          continue;
        }
      }

      // Escaped dollar \$ -> keep literal
      if (src[i] === '\\' && i + 1 < len && src[i + 1] === '$') {
        out += '\\$';
        i += 2;
        continue;
      }

      // Block math: $$ ... $$
      if (src[i] === '$' && src[i + 1] === '$') {
        const closeIdx = src.indexOf('$$', i + 2);
        if (closeIdx !== -1) {
          const tex = src.slice(i + 2, closeIdx).trim();
          out += pushSlot(tex, true);
          i = closeIdx + 2;
          continue;
        }
      }

      // Block math: \[ ... \]
      if (src[i] === '\\' && src[i + 1] === '[') {
        const closeIdx = src.indexOf('\\]', i + 2);
        if (closeIdx !== -1) {
          const tex = src.slice(i + 2, closeIdx).trim();
          out += pushSlot(tex, true);
          i = closeIdx + 2;
          continue;
        }
      }

      // Inline math: \( ... \)
      if (src[i] === '\\' && src[i + 1] === '(') {
        const closeIdx = src.indexOf('\\)', i + 2);
        if (closeIdx !== -1 && !src.slice(i + 2, closeIdx).includes('\n')) {
          const tex = src.slice(i + 2, closeIdx).trim();
          out += pushSlot(tex, false);
          i = closeIdx + 2;
          continue;
        }
      }

      // Inline math: $...$ (must not start/end with space, single line, not preceded by digit/alnum if ambiguous? allow $x$ after space/paren/start)
      if (src[i] === '$' && src[i + 1] !== '$') {
        const prev = i > 0 ? src[i - 1] : ' ';
        const next = i + 1 < len ? src[i + 1] : '';
        if (next && !/\s/.test(next) && !/[0-9a-zA-Z]/.test(prev)) {
          let closeIdx = i + 1;
          let matched = -1;
          while (closeIdx < len && src[closeIdx] !== '\n') {
            if (src[closeIdx] === '\\') {
              closeIdx += 2;
              continue;
            }
            if (src[closeIdx] === '$' && src[closeIdx + 1] !== '$') {
              if (!/\s/.test(src[closeIdx - 1])) {
                matched = closeIdx;
                break;
              }
            }
            closeIdx++;
          }
          if (matched !== -1) {
            const tex = src.slice(i + 1, matched);
            // Avoid mistaking two currency amounts in one line like "$10 and $20"
            if (!/^\d+([.,]\d+)?\b/.test(tex) || /[\\^_{}=+\-*/]/.test(tex)) {
              out += pushSlot(tex, false);
              i = matched + 1;
              continue;
            }
          }
        }
      }

      out += src[i++];
    }

    return { text: out, slots };
  }

  function extractFootnotes(src) {
    const lines = src.split(/\r?\n/);
    const defs = new Map();
    const keptLines = [];
    let inFence = false;
    let fenceChar = '';
    let fenceLen = 0;

    for (let i = 0; i < lines.length; i++) {
      const line = lines[i];
      const fenceMatch = line.match(/^[ \t]*(`{3,}|~{3,})/);
      if (fenceMatch) {
        const ch = fenceMatch[1][0];
        const flen = fenceMatch[1].length;
        if (!inFence) {
          inFence = true;
          fenceChar = ch;
          fenceLen = flen;
        } else if (ch === fenceChar && flen >= fenceLen) {
          inFence = false;
        }
        keptLines.push(line);
        continue;
      }

      if (!inFence) {
        const defMatch = line.match(/^\[\^([^\]]+)\]:[ \t]*(.*)$/);
        if (defMatch) {
          const id = defMatch[1].trim();
          const bodyLines = [defMatch[2]];
          while (i + 1 < lines.length && (/^(?: {2,}|\t)/.test(lines[i + 1]) || lines[i + 1].trim() === '')) {
            // Stop consuming blank lines if the next non-blank line isn't indented
            if (lines[i + 1].trim() === '') {
              if (i + 2 < lines.length && /^(?: {2,}|\t)/.test(lines[i + 2])) {
                bodyLines.push('');
                i++;
                continue;
              }
              break;
            }
            bodyLines.push(lines[i + 1].replace(/^(?: {2,4}|\t)/, ''));
            i++;
          }
          defs.set(id, bodyLines.join('\n').trim());
          continue;
        }
      }
      keptLines.push(line);
    }

    if (defs.size === 0) {
      return { text: src, defs };
    }

    // Replace [^id] references outside fenced code & inline code
    const order = [];
    const seenOrder = new Map();
    const getNum = (id) => {
      if (!seenOrder.has(id)) {
        order.push(id);
        seenOrder.set(id, order.length);
      }
      return seenOrder.get(id);
    };

    const refReplaced = keptLines.map((line) => {
      // Quick fence tracking on keptLines
      const fm = line.match(/^[ \t]*(`{3,}|~{3,})/);
      if (fm) {
        const ch = fm[1][0];
        const flen = fm[1].length;
        if (!inFence) {
          inFence = true;
          fenceChar = ch;
          fenceLen = flen;
        } else if (ch === fenceChar && flen >= fenceLen) {
          inFence = false;
        }
        return line;
      }
      if (inFence) return line;

      // Split by inline code spans so we don't replace inside `[^id]`
      return line.split(/(`+[^`]*`+)/g).map((seg, idx) => {
        if (idx % 2 === 1) return seg;
        return seg.replace(/\[\^([^\]]+)\](?!:)/g, (full, rawId) => {
          const id = rawId.trim();
          if (!defs.has(id)) return full;
          const num = getNum(id);
          const safeId = encodeURIComponent(id);
          return `<sup class="footnote-ref"><a href="#fn-${safeId}" id="fnref-${safeId}">[${num}]</a></sup>`;
        });
      }).join('');
    });

    return { text: refReplaced.join('\n'), defs, order };
  }

  function slugifyHeading(rawText, usedSlugs) {
    let base = rawText
      .toLowerCase()
      .trim()
      .replace(/<[^>]*>/g, '')
      .replace(/[^\p{L}\p{N}\s\-_]/gu, '')
      .replace(/\s+/g, '-')
      .replace(/-+/g, '-')
      .replace(/^-|-$/g, '');
    if (!base) base = 'section';
    const count = usedSlugs.get(base) || 0;
    usedSlugs.set(base, count + 1);
    return count === 0 ? base : `${base}-${count}`;
  }

  function buildMarkedInstance(usedSlugs, mermaidSlots) {
    const renderer = new window.marked.Renderer();

    renderer.heading = function (token) {
      const html = this.parser.parseInline(token.tokens);
      const id = slugifyHeading(token.text || '', usedSlugs);
      return `<h${token.depth} id="${id}">${html}</h${token.depth}>\n`;
    };

    renderer.code = function (token) {
      const codeText = token.text || '';
      const langRaw = (token.lang || '').trim();
      const lang = langRaw.split(/\s+/)[0].toLowerCase();

      if (lang === 'mermaid') {
        const idx = mermaidSlots.length;
        mermaidSlots.push(codeText);
        return `<div class="mermaid" data-mermaid-idx="${idx}">Đang vẽ sơ đồ Mermaid...</div>\n`;
      }

      let highlighted = '';
      let displayLang = lang || 'text';
      if (window.hljs) {
        if (lang && window.hljs.getLanguage(lang)) {
          highlighted = window.hljs.highlight(codeText, { language: lang, ignoreIllegals: true }).value;
        } else {
          const auto = window.hljs.highlightAuto(codeText);
          highlighted = auto.value;
          if (!lang && auto.language) displayLang = auto.language;
        }
      } else {
        highlighted = codeText.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
      }

      return `<div class="code-block-wrap">` +
        `<div class="code-block-header"><span>${displayLang}</span>` +
        `<button type="button" class="code-copy-btn" title="Sao chép mã">Copy</button></div>` +
        `<pre><code class="hljs language-${displayLang}">${highlighted}</code></pre>` +
        `</div>\n`;
    };

    renderer.table = function (token) {
      const html = window.marked.Renderer.prototype.table.call(this, token);
      return `<div class="table-wrap">${html}</div>\n`;
    };

    return new window.marked.Marked({
      gfm: true,
      breaks: false,
      renderer
    });
  }

  function transformGitHubAlerts(container) {
    const blockquotes = Array.from(container.querySelectorAll('blockquote'));
    for (const bq of blockquotes) {
      const firstP = bq.querySelector(':scope > p');
      if (!firstP) continue;
      const html = firstP.innerHTML.trim();
      const match = html.match(/^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\](?:\s*<br\s*\/?>|\s+)?([\s\S]*)$/i);
      if (!match) continue;

      const key = match[1].toUpperCase();
      const meta = ALERT_META[key];
      if (!meta) continue;

      const restHtml = match[2].trim();
      if (restHtml) {
        firstP.innerHTML = restHtml;
      } else {
        firstP.remove();
      }

      const alertDiv = document.createElement('div');
      alertDiv.className = `markdown-alert markdown-alert-${meta.cls}`;

      const titleDiv = document.createElement('div');
      titleDiv.className = 'markdown-alert-title';
      titleDiv.innerHTML = `${meta.icon}<span>${meta.label}</span>`;
      alertDiv.appendChild(titleDiv);

      while (bq.firstChild) {
        alertDiv.appendChild(bq.firstChild);
      }
      bq.replaceWith(alertDiv);
    }
  }

  function rewriteRelativeImages(container, reloadTick) {
    const imgs = container.querySelectorAll('img[src]');
    for (const img of imgs) {
      const rawSrc = (img.getAttribute('src') || '').trim();
      if (!rawSrc) continue;
      if (/^(https?:|data:|blob:)/i.test(rawSrc)) continue;

      const cleanRel = rawSrc.replace(/\\/g, '/').replace(/^\.\//, '').replace(/^\/+/, '');
      const [relPath, relQuery] = cleanRel.split('?');
      const encodedRel = relPath
        .split('/')
        .map((seg) => (seg === '.' || seg === '..' ? seg : encodeURIComponent(seg)))
        .join('/');
      const queryPart = relQuery ? `${relQuery}&xm_v=${reloadTick || 0}` : `xm_v=${reloadTick || 0}`;
      img.setAttribute('src', `https://local.xm/${encodedRel}?${queryPart}`);
    }
  }

  function buildToc(container) {
    elTocList.innerHTML = '';
    const headings = Array.from(container.querySelectorAll('h1, h2, h3, h4'));
    if (headings.length === 0) {
      const empty = document.createElement('div');
      empty.className = 'toc-empty';
      empty.textContent = 'Không có tiêu đề nào';
      elTocList.appendChild(empty);
      return;
    }

    const linkById = new Map();
    for (const h of headings) {
      const level = parseInt(h.tagName.slice(1), 10);
      const a = document.createElement('a');
      a.className = `toc-item toc-lvl-${level}`;
      a.href = `#${h.id}`;
      a.textContent = h.textContent.trim();
      a.title = a.textContent;
      a.addEventListener('click', (e) => {
        e.preventDefault();
        h.scrollIntoView({ behavior: 'smooth', block: 'start' });
      });
      elTocList.appendChild(a);
      linkById.set(h.id, a);
    }

    if (state.tocObserver) {
      state.tocObserver.disconnect();
    }
    state.tocObserver = new IntersectionObserver(
      (entries) => {
        for (const entry of entries) {
          if (entry.isIntersecting) {
            for (const link of linkById.values()) link.classList.remove('active');
            const activeLink = linkById.get(entry.target.id);
            if (activeLink) activeLink.classList.add('active');
            break;
          }
        }
      },
      { root: elViewport, rootMargin: '0px 0px -75% 0px', threshold: 0.1 }
    );
    for (const h of headings) {
      state.tocObserver.observe(h);
    }
  }

  function updateStats(tab) {
    if (!tab) {
      elStatusPath.textContent = 'Sẵn sàng';
      elStatusStats.textContent = '';
      elStatusSep.classList.add('hidden');
      elLiveDot.classList.add('hidden');
      return;
    }
    elStatusPath.textContent = (tab.path || tab.name) + (tab.dirty ? ' (Chưa lưu)' : '');
    elLiveDot.classList.toggle('hidden', Boolean(tab.isVirtual));
    const words = (tab.rawText.trim().match(/\S+/g) || []).length;
    const mins = Math.max(1, Math.ceil(words / 220));
    const lines = tab.rawText.split(/\r?\n/).length;
    elStatusStats.textContent = `${words.toLocaleString('vi-VN')} từ · ${lines.toLocaleString('vi-VN')} dòng · ~${mins} phút đọc`;
    elStatusSep.classList.remove('hidden');
  }

  function updateEditorHeader(tab) {
    if (!tab) return;
    elEditorStatus.textContent = tab.dirty ? 'Chưa lưu ●' : 'Đã lưu';
    elEditorStatus.classList.toggle('dirty', Boolean(tab.dirty));
    elBtnEditorSplit.setAttribute('aria-pressed', String(tab.splitPreview));
  }

  async function renderMarkdownContent(tab, preserveScrollTop = null) {
    const mySeq = ++state.renderSeq;
    const usedSlugs = new Map();
    const mermaidSlots = [];
    const markedInst = buildMarkedInstance(usedSlugs, mermaidSlots);

    // 1. Extract math if present
    let workingText = tab.rawText;
    let mathSlots = [];
    if (hasMathSyntax(workingText)) {
      const extracted = extractMathWithPlaceholders(workingText);
      workingText = extracted.text;
      mathSlots = extracted.slots;
    }

    // 2. Extract footnotes
    const fnData = extractFootnotes(workingText);
    workingText = fnData.text;

    // 3. Parse Markdown -> HTML & Sanitize
    let html = markedInst.parse(workingText);

    if (fnData.defs.size > 0 && fnData.order && fnData.order.length > 0) {
      const fnItems = fnData.order.map((id) => {
        const safeId = encodeURIComponent(id);
        const bodyHtml = markedInst.parseInline(fnData.defs.get(id) || '');
        return `<li id="fn-${safeId}">${bodyHtml} <a class="footnote-backref" href="#fnref-${safeId}" title="Quay lại">↩</a></li>`;
      }).join('\n');
      html += `\n<section class="footnotes"><ol>${fnItems}</ol></section>`;
    }

    let cleanHtml = window.DOMPurify.sanitize(html, {
      ADD_TAGS: ['details', 'summary', 'input'],
      ADD_ATTR: ['open', 'data-mermaid-idx', 'target', 'type', 'checked', 'disabled']
    });

    // 4. Lazy-load KaTeX if math placeholders exist and swap trusted KaTeX output
    if (mathSlots.length > 0) {
      try {
        await ensureKatex();
        if (mySeq !== state.renderSeq) return;
        cleanHtml = cleanHtml.replace(/\uE000XMMATH(\d+)\uE001/g, (_, idxStr) => {
          const slot = mathSlots[Number(idxStr)];
          if (!slot) return '';
          const rendered = window.katex.renderToString(slot.tex, {
            displayMode: slot.displayMode,
            throwOnError: false
          });
          return slot.displayMode ? `<div class="math-block">${rendered}</div>` : rendered;
        });
      } catch (err) {
        showToast(err.message || 'Không thể tải KaTeX');
      }
    }

    if (mySeq !== state.renderSeq) return;

    elMarkdown.innerHTML = cleanHtml;
    for (const node of elMarkdown.querySelectorAll('.mermaid[data-mermaid-idx]')) {
      const idx = Number(node.getAttribute('data-mermaid-idx'));
      if (Number.isInteger(idx) && idx >= 0 && idx < mermaidSlots.length) {
        node._mermaidSrc = mermaidSlots[idx];
      }
    }
    transformGitHubAlerts(elMarkdown);
    rewriteRelativeImages(elMarkdown, tab.reloadTick);
    buildToc(elMarkdown);

    if (preserveScrollTop !== null) {
      elViewport.scrollTop = preserveScrollTop;
    }

    // 5. Lazy-load and render Mermaid diagrams
    await renderMermaidNodes(elMarkdown);
    if (mySeq !== state.renderSeq) return;

    if (!elSearchBar.classList.contains('hidden')) {
      runSearch();
    }
  }

  async function renderActiveDocument(preserveScrollTop = null) {
    const tab = getActiveTab();

    if (!tab) {
      ++state.renderSeq;
      elWelcome.classList.remove('hidden');
      elDocStage.classList.add('hidden');
      elEditorPane.classList.add('hidden');
      elMarkdown.classList.add('hidden');
      elRawView.classList.add('hidden');
      elTocSidebar.classList.add('hidden');
      elBtnRaw.setAttribute('aria-pressed', 'false');
      elBtnEdit.setAttribute('aria-pressed', 'false');
      updateStats(null);
      return;
    }

    elWelcome.classList.add('hidden');
    applyTocVisibility(state.tocVisible);
    elBtnRaw.setAttribute('aria-pressed', String(tab.rawMode));
    elBtnEdit.setAttribute('aria-pressed', String(tab.editMode));
    updateStats(tab);

    if (tab.rawMode) {
      ++state.renderSeq;
      elDocStage.classList.add('hidden');
      elEditorPane.classList.add('hidden');
      elMarkdown.classList.add('hidden');
      elRawView.classList.remove('hidden');
      elRawCode.textContent = tab.rawText;
      elTocList.innerHTML = '<div class="toc-empty">Đang ở chế độ mã thô</div>';
      elViewport.scrollTop = preserveScrollTop !== null ? preserveScrollTop : (tab.scrollTop || 0);
      if (!elSearchBar.classList.contains('hidden')) runSearch();
      return;
    }

    elRawView.classList.add('hidden');
    elDocStage.classList.remove('hidden');
    elDocStage.classList.toggle('editing-split', Boolean(tab.editMode && tab.splitPreview));
    elDocStage.classList.toggle('editing-only', Boolean(tab.editMode && !tab.splitPreview));

    if (tab.editMode) {
      elEditorPane.classList.remove('hidden');
      if (elMdEditor.value !== tab.rawText) {
        elMdEditor.value = tab.rawText;
      }
      updateEditorHeader(tab);

      if (!tab.splitPreview) {
        ++state.renderSeq;
        elMarkdown.classList.add('hidden');
        elTocList.innerHTML = '<div class="toc-empty">Đang ở chế độ chỉ soạn thảo</div>';
        return;
      }
    } else {
      elEditorPane.classList.add('hidden');
    }

    elMarkdown.classList.remove('hidden');
    const targetScroll = preserveScrollTop !== null ? preserveScrollTop : (tab.scrollTop || 0);
    await renderMarkdownContent(tab, targetScroll);
  }

  // --- Multi-Tab Management ---
  function getActiveTab() {
    return state.tabs.find((t) => t.id === state.activeTabId) || null;
  }

  function renderTabs() {
    elTabsList.innerHTML = '';
    for (const tab of state.tabs) {
      const btn = document.createElement('div');
      btn.className = 'tab-item' + (tab.id === state.activeTabId ? ' active' : '');
      btn.setAttribute('role', 'tab');
      btn.setAttribute('aria-selected', String(tab.id === state.activeTabId));
      btn.title = tab.path || tab.name;

      const titleSpan = document.createElement('span');
      titleSpan.className = 'tab-title';
      titleSpan.textContent = tab.name;

      if (tab.dirty) {
        const dot = document.createElement('span');
        dot.className = 'tab-dirty-dot';
        dot.title = 'Có thay đổi chưa lưu';
        btn.appendChild(dot);
      }

      const closeBtn = document.createElement('button');
      closeBtn.className = 'tab-close';
      closeBtn.type = 'button';
      closeBtn.title = 'Đóng thẻ (Ctrl+W)';
      closeBtn.setAttribute('aria-label', 'Đóng ' + tab.name);
      closeBtn.textContent = '×';
      closeBtn.addEventListener('click', (e) => {
        e.stopPropagation();
        closeTab(tab.id);
      });

      btn.addEventListener('click', () => activateTab(tab.id));
      btn.addEventListener('auxclick', (e) => {
        if (e.button === 1) {
          e.preventDefault();
          closeTab(tab.id);
        }
      });

      btn.appendChild(titleSpan);
      btn.appendChild(closeBtn);
      elTabsList.appendChild(btn);

      if (tab.id === state.activeTabId) {
        btn.scrollIntoView({ block: 'nearest', inline: 'nearest' });
      }
    }
  }

  function activateTab(tabId) {
    const prev = getActiveTab();
    if (prev && prev.id !== tabId) {
      prev.scrollTop = elViewport.scrollTop;
    }

    const next = state.tabs.find((t) => t.id === tabId) || null;
    state.activeTabId = next ? next.id : null;
    renderTabs();

    if (next) {
      postHost({ type: 'setActiveTab', path: next.isVirtual ? '' : next.path });
    } else {
      postHost({ type: 'setActiveTab', path: '' });
    }

    renderActiveDocument();
  }

  function closeTab(tabId) {
    const idx = state.tabs.findIndex((t) => t.id === tabId);
    if (idx === -1) return;
    if (state.tabs[idx].dirty) {
      const ok = window.confirm(`"${state.tabs[idx].name}" có thay đổi chưa lưu. Bạn có chắc muốn đóng thẻ này?`);
      if (!ok) return;
    }
    const wasActive = state.tabs[idx].id === state.activeTabId;
    state.tabs.splice(idx, 1);

    if (state.tabs.length === 0) {
      state.activeTabId = null;
      renderTabs();
      postHost({ type: 'setActiveTab', path: '' });
      renderActiveDocument();
      return;
    }

    if (wasActive) {
      const nextIdx = Math.min(idx, state.tabs.length - 1);
      activateTab(state.tabs[nextIdx].id);
    } else {
      renderTabs();
    }
  }

  function cycleTab(direction) {
    if (state.tabs.length <= 1) return;
    const idx = state.tabs.findIndex((t) => t.id === state.activeTabId);
    const nextIdx = (idx + direction + state.tabs.length) % state.tabs.length;
    activateTab(state.tabs[nextIdx].id);
  }

  function openOrUpdateTab({ path, name, dir, rawText, isReload, isVirtual }) {
    const normPath = path ? path.toLowerCase() : '';
    const existing = normPath ? state.tabs.find((t) => t.normalizedPath === normPath) : null;

    if (existing) {
      if (isReload && existing.dirty) {
        if (existing.id === state.activeTabId) {
          showToast('Tệp vừa đổi trên đĩa — đang giữ bản chỉnh sửa chưa lưu.');
        }
        return;
      }

      existing.rawText = rawText;
      existing.savedText = rawText;
      existing.dirty = false;
      existing.name = name || existing.name;
      existing.dir = dir || existing.dir;
      existing.reloadTick = (existing.reloadTick || 0) + 1;

      if (isReload) {
        if (existing.id === state.activeTabId) {
          const savedScroll = elViewport.scrollTop;
          elLiveDot.classList.remove('pulse');
          void elLiveDot.offsetWidth;
          elLiveDot.classList.add('pulse');
          renderActiveDocument(savedScroll);
        }
      } else {
        activateTab(existing.id);
      }
      return;
    }

    if (isReload) return;

    const tab = {
      id: 'tab-' + state.nextTabSeq++,
      path: path || '',
      normalizedPath: normPath,
      name: name || 'Untitled.md',
      dir: dir || '',
      rawText,
      savedText: rawText,
      dirty: false,
      scrollTop: 0,
      rawMode: false,
      editMode: false,
      splitPreview: true,
      isVirtual: Boolean(isVirtual),
      reloadTick: 1
    };

    state.tabs.push(tab);
    if (!tab.isVirtual && tab.path) {
      addRecentFile(tab.path, tab.name);
    }
    activateTab(tab.id);
  }

  function saveActiveTab() {
    const tab = getActiveTab();
    if (!tab) return;
    postHost({
      type: 'saveFile',
      path: tab.isVirtual ? '' : tab.path,
      contentBase64: encodeUtf8Base64(tab.rawText)
    });
  }

  function toggleEditMode() {
    const tab = getActiveTab();
    if (!tab) return;
    tab.scrollTop = elViewport.scrollTop;
    tab.editMode = !tab.editMode;
    if (tab.editMode) tab.rawMode = false;
    renderActiveDocument(tab.scrollTop);
    if (tab.editMode) {
      elMdEditor.focus();
    }
  }

  // --- In-Document Search ---
  function clearSearchHighlights() {
    const marks = elViewport.querySelectorAll('mark.search-hit');
    for (const mark of marks) {
      const parent = mark.parentNode;
      if (!parent) continue;
      parent.replaceChild(document.createTextNode(mark.textContent), mark);
      parent.normalize();
    }
    state.searchHits = [];
    state.searchIndex = -1;
    elSearchCount.textContent = '0/0';
  }

  function runSearch() {
    clearSearchHighlights();
    const query = elSearchInput.value.trim();
    const tab = getActiveTab();
    if (!query || !tab) return;

    const root = tab.rawMode ? elRawCode : elMarkdown;
    const lowerQ = query.toLowerCase();
    const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT, {
      acceptNode(node) {
        if (!node.nodeValue || !node.nodeValue.trim()) return NodeFilter.FILTER_REJECT;
        const p = node.parentElement;
        if (!p || p.closest('.mermaid') || p.tagName === 'SCRIPT' || p.tagName === 'STYLE') {
          return NodeFilter.FILTER_REJECT;
        }
        return NodeFilter.FILTER_ACCEPT;
      }
    });

    const textNodes = [];
    let n;
    while ((n = walker.nextNode())) {
      textNodes.push(n);
    }

    for (const textNode of textNodes) {
      const text = textNode.nodeValue;
      const lower = text.toLowerCase();
      let pos = 0;
      let idx = lower.indexOf(lowerQ, pos);
      if (idx === -1) continue;

      const frag = document.createDocumentFragment();
      while (idx !== -1) {
        if (idx > pos) {
          frag.appendChild(document.createTextNode(text.slice(pos, idx)));
        }
        const mark = document.createElement('mark');
        mark.className = 'search-hit';
        mark.textContent = text.slice(idx, idx + query.length);
        frag.appendChild(mark);
        state.searchHits.push(mark);
        pos = idx + query.length;
        idx = lower.indexOf(lowerQ, pos);
      }
      if (pos < text.length) {
        frag.appendChild(document.createTextNode(text.slice(pos)));
      }
      textNode.parentNode.replaceChild(frag, textNode);
    }

    if (state.searchHits.length > 0) {
      jumpSearch(0, true);
    } else {
      elSearchCount.textContent = '0/0';
    }
  }

  function jumpSearch(delta, absolute = false) {
    const total = state.searchHits.length;
    if (total === 0) return;

    if (state.searchIndex >= 0 && state.searchHits[state.searchIndex]) {
      state.searchHits[state.searchIndex].classList.remove('active');
    }

    if (absolute) {
      state.searchIndex = delta;
    } else {
      state.searchIndex = (state.searchIndex + delta + total) % total;
    }

    const hit = state.searchHits[state.searchIndex];
    hit.classList.add('active');
    hit.scrollIntoView({ behavior: 'smooth', block: 'center' });
    elSearchCount.textContent = `${state.searchIndex + 1}/${total}`;
  }

  function openSearch() {
    if (!getActiveTab()) return;
    elSearchBar.classList.remove('hidden');
    elSearchInput.focus();
    elSearchInput.select();
    if (elSearchInput.value.trim()) runSearch();
  }

  function closeSearch() {
    elSearchBar.classList.add('hidden');
    clearSearchHighlights();
  }

  // --- Event Listeners ---
  elBtnNewTab.addEventListener('click', () => postHost({ type: 'openDialog' }));
  elBtnOpen.addEventListener('click', () => postHost({ type: 'openDialog' }));
  elBtnWelcomeOpen.addEventListener('click', () => postHost({ type: 'openDialog' }));
  elBtnToc.addEventListener('click', () => applyTocVisibility(!state.tocVisible));
  elBtnTocClose.addEventListener('click', () => applyTocVisibility(false));
  elBtnSearch.addEventListener('click', () => {
    if (elSearchBar.classList.contains('hidden')) openSearch();
    else closeSearch();
  });

  elBtnRaw.addEventListener('click', () => {
    const tab = getActiveTab();
    if (!tab) return;
    tab.scrollTop = elViewport.scrollTop;
    tab.rawMode = !tab.rawMode;
    if (tab.rawMode) tab.editMode = false;
    renderActiveDocument(0);
  });

  elBtnEdit.addEventListener('click', toggleEditMode);
  elBtnEditorDone.addEventListener('click', () => {
    const tab = getActiveTab();
    if (!tab || !tab.editMode) return;
    tab.editMode = false;
    renderActiveDocument(tab.scrollTop);
  });
  elBtnEditorSplit.addEventListener('click', () => {
    const tab = getActiveTab();
    if (!tab) return;
    tab.splitPreview = !tab.splitPreview;
    renderActiveDocument(0);
  });
  elBtnEditorSave.addEventListener('click', saveActiveTab);
  elBtnEditorRevert.addEventListener('click', () => {
    const tab = getActiveTab();
    if (!tab || !tab.dirty) return;
    if (!window.confirm('Hoàn tác toàn bộ thay đổi chưa lưu về bản gốc trên đĩa?')) return;
    tab.rawText = tab.savedText;
    tab.dirty = false;
    elMdEditor.value = tab.rawText;
    renderTabs();
    updateStats(tab);
    updateEditorHeader(tab);
    if (tab.splitPreview) renderMarkdownContent(tab);
  });

  elMdEditor.addEventListener('input', () => {
    const tab = getActiveTab();
    if (!tab) return;
    const wasDirty = tab.dirty;
    tab.rawText = elMdEditor.value;
    tab.dirty = tab.rawText !== tab.savedText;
    updateEditorHeader(tab);
    updateStats(tab);
    if (wasDirty !== tab.dirty) renderTabs();

    if (tab.splitPreview) {
      clearTimeout(state.previewTimer);
      state.previewTimer = setTimeout(() => {
        if (getActiveTab()?.id === tab.id && tab.editMode && tab.splitPreview) {
          renderMarkdownContent(tab);
        }
      }, 150);
    }
  });

  elMdEditor.addEventListener('keydown', (e) => {
    if (e.key === 'Tab') {
      e.preventDefault();
      const start = elMdEditor.selectionStart;
      const end = elMdEditor.selectionEnd;
      elMdEditor.setRangeText('  ', start, end, 'end');
      elMdEditor.dispatchEvent(new Event('input'));
    }
  });

  // Settings modal listeners
  function openSettingsModal() {
    elSettingsModal.classList.remove('hidden');
    postHost({ type: 'getSettings' });
  }
  function closeSettingsModal() {
    elSettingsModal.classList.add('hidden');
  }

  elBtnSettings.addEventListener('click', openSettingsModal);
  elBtnSettingsClose.addEventListener('click', closeSettingsModal);
  elSettingsModal.addEventListener('click', (e) => {
    if (e.target === elSettingsModal) closeSettingsModal();
  });
  elOptStartup.addEventListener('change', () => {
    postHost({ type: 'updateSettings', startWithWindows: elOptStartup.checked });
  });
  elOptTray.addEventListener('change', () => {
    postHost({ type: 'updateSettings', minimizeToTray: elOptTray.checked });
  });
  elBtnSetDefaultMd.addEventListener('click', () => {
    postHost({ type: 'setDefaultMd' });
    showToast('Đã đăng ký XM làm trình mở mặc định cho .md.', true);
  });
  elBtnUnsetDefaultMd.addEventListener('click', () => {
    postHost({ type: 'unregisterDefaultMd' });
    showToast('Đã gỡ đăng ký mặc định cho .md.', true);
  });
  elBtnWinDefaultApps.addEventListener('click', () => {
    postHost({ type: 'openWindowsDefaultApps' });
  });

  elBtnReload.addEventListener('click', () => postHost({ type: 'reload' }));
  elBtnWidth.addEventListener('click', () => applyWidth(state.width === 'normal' ? 'wide' : 'normal'));
  elBtnZoomOut.addEventListener('click', () => applyZoom(state.zoom - 0.1));
  elBtnZoomReset.addEventListener('click', () => applyZoom(1));
  elBtnZoomIn.addEventListener('click', () => applyZoom(state.zoom + 0.1));
  elBtnTheme.addEventListener('click', cycleTheme);
  elBtnPrint.addEventListener('click', () => window.print());

  elBtnClearRecent.addEventListener('click', () => {
    try {
      localStorage.removeItem(RECENT_KEY);
    } catch (_) {}
    renderRecentList();
  });

  elSearchInput.addEventListener('input', runSearch);
  elSearchInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      e.preventDefault();
      jumpSearch(e.shiftKey ? -1 : 1);
    } else if (e.key === 'Escape') {
      e.preventDefault();
      closeSearch();
    }
  });
  elBtnSearchPrev.addEventListener('click', () => jumpSearch(-1));
  elBtnSearchNext.addEventListener('click', () => jumpSearch(1));
  elBtnSearchClose.addEventListener('click', closeSearch);

  // Link hover preview & safe click popover
  function hideLinkPopover() {
    elLinkPopover.classList.add('hidden');
    state.pendingLinkUrl = '';
    state.pendingLinkImgSrc = '';
    state.pendingLinkImgAlt = '';
  }

  function showLinkPopover(clientX, clientY, url, imgEl) {
    state.pendingLinkUrl = url;
    state.pendingLinkImgSrc = imgEl ? imgEl.src : '';
    state.pendingLinkImgAlt = imgEl ? (imgEl.alt || '') : '';
    elLinkPopoverUrl.textContent = url;
    elBtnLinkZoomImg.classList.toggle('hidden', !imgEl);
    elLinkPopover.classList.remove('hidden');

    const pad = 12;
    const rect = elLinkPopover.getBoundingClientRect();
    let left = clientX + 8;
    let top = clientY + 12;
    if (left + rect.width + pad > window.innerWidth) {
      left = Math.max(pad, window.innerWidth - rect.width - pad);
    }
    if (top + rect.height + pad > window.innerHeight - 28) {
      top = Math.max(pad, clientY - rect.height - 10);
    }
    elLinkPopover.style.left = left + 'px';
    elLinkPopover.style.top = top + 'px';
  }

  elBtnLinkOpen.addEventListener('click', () => {
    const url = state.pendingLinkUrl;
    hideLinkPopover();
    if (url) postHost({ type: 'openExternal', url });
  });

  elBtnLinkCopy.addEventListener('click', () => {
    const url = state.pendingLinkUrl;
    if (!url) return;
    navigator.clipboard.writeText(url).then(() => {
      hideLinkPopover();
      showToast('Đã sao chép liên kết.', true);
    }).catch(() => {});
  });

  elBtnLinkZoomImg.addEventListener('click', () => {
    const src = state.pendingLinkImgSrc;
    const alt = state.pendingLinkImgAlt;
    hideLinkPopover();
    if (src) {
      elLightboxImg.src = src;
      elLightboxImg.alt = alt;
      elLightbox.classList.remove('hidden');
    }
  });

  document.addEventListener('click', (e) => {
    if (!elLinkPopover.classList.contains('hidden') &&
        !e.target.closest('#link-popover') &&
        !e.target.closest('#markdown-content a[href]')) {
      hideLinkPopover();
    }
  });

  elViewport.addEventListener('scroll', hideLinkPopover);

  elMarkdown.addEventListener('mouseover', (e) => {
    const link = e.target.closest('a[href]');
    if (!link) return;
    const href = (link.getAttribute('href') || '').trim();
    if (!href) return;
    elLinkHover.textContent = href;
    elLinkHover.classList.remove('hidden');
  });

  elMarkdown.addEventListener('mouseout', (e) => {
    const link = e.target.closest('a[href]');
    if (!link) return;
    const related = e.relatedTarget;
    if (related && link.contains(related)) return;
    elLinkHover.classList.add('hidden');
  });

  // Delegated clicks inside rendered markdown (copy buttons, links, image lightbox)
  elMarkdown.addEventListener('click', (e) => {
    const copyBtn = e.target.closest('.code-copy-btn');
    if (copyBtn) {
      const code = copyBtn.closest('.code-block-wrap')?.querySelector('pre code');
      if (code) {
        navigator.clipboard.writeText(code.textContent || '').then(() => {
          copyBtn.textContent = 'Đã chép';
          setTimeout(() => { copyBtn.textContent = 'Copy'; }, 1500);
        }).catch(() => {});
      }
      return;
    }

    const img = e.target.closest('img');
    const link = e.target.closest('a[href]');
    if (img && !link) {
      elLightboxImg.src = img.src;
      elLightboxImg.alt = img.alt || '';
      elLightbox.classList.remove('hidden');
      return;
    }

    if (!link) return;
    const href = (link.getAttribute('href') || '').trim();
    if (!href) return;

    if (href.startsWith('#')) {
      e.preventDefault();
      hideLinkPopover();
      const targetId = decodeURIComponent(href.slice(1));
      const target = document.getElementById(targetId);
      if (target) target.scrollIntoView({ behavior: 'smooth', block: 'start' });
      return;
    }

    if (/^(https?:|mailto:)/i.test(href)) {
      e.preventDefault();
      if (e.ctrlKey || e.metaKey) {
        hideLinkPopover();
        postHost({ type: 'openExternal', url: href });
      } else {
        showLinkPopover(e.clientX, e.clientY, href, img || link.querySelector('img'));
      }
      return;
    }

    e.preventDefault();
    hideLinkPopover();
    const tab = getActiveTab();
    postHost({
      type: 'openFile',
      path: href,
      baseDir: tab && !tab.isVirtual ? tab.dir : ''
    });
  });

  elLightbox.addEventListener('click', () => {
    elLightbox.classList.add('hidden');
    elLightboxImg.src = '';
  });

  // Drag & Drop files
  let dragDepth = 0;
  window.addEventListener('dragenter', (e) => {
    e.preventDefault();
    dragDepth++;
    elDropOverlay.classList.remove('hidden');
  });
  window.addEventListener('dragover', (e) => {
    e.preventDefault();
  });
  window.addEventListener('dragleave', (e) => {
    e.preventDefault();
    dragDepth = Math.max(0, dragDepth - 1);
    if (dragDepth === 0) elDropOverlay.classList.add('hidden');
  });
  window.addEventListener('drop', (e) => {
    e.preventDefault();
    dragDepth = 0;
    elDropOverlay.classList.add('hidden');

    const files = Array.from(e.dataTransfer?.files || []);
    if (files.length === 0) return;

    if (window.chrome?.webview?.postMessageWithAdditionalObjects) {
      window.chrome.webview.postMessageWithAdditionalObjects({ type: 'dropFiles' }, files);
      return;
    }

    // Fallback: read via FileReader
    for (const file of files) {
      const reader = new FileReader();
      reader.onload = () => {
        openOrUpdateTab({
          path: '',
          name: file.name,
          dir: '',
          rawText: String(reader.result || ''),
          isReload: false,
          isVirtual: true
        });
      };
      reader.readAsText(file, 'utf-8');
    }
  });

  // Global Keyboard Shortcuts
  window.addEventListener('keydown', (e) => {
    const ctrl = e.ctrlKey || e.metaKey;

    if (e.key === 'Escape') {
      if (!elLinkPopover.classList.contains('hidden')) {
        hideLinkPopover();
        return;
      }
      if (!elSettingsModal.classList.contains('hidden')) {
        closeSettingsModal();
        return;
      }
      if (!elLightbox.classList.contains('hidden')) {
        elLightbox.classList.add('hidden');
        elLightboxImg.src = '';
        return;
      }
      if (!elSearchBar.classList.contains('hidden')) {
        closeSearch();
        return;
      }
    }

    if (e.key === 'F5') {
      e.preventDefault();
      postHost({ type: 'reload' });
      return;
    }

    if (e.key === 'F11') {
      e.preventDefault();
      postHost({ type: 'toggleFullscreen' });
      return;
    }

    if (!ctrl) return;

    if (e.key === 'Tab') {
      e.preventDefault();
      cycleTab(e.shiftKey ? -1 : 1);
      return;
    }

    const lower = e.key.toLowerCase();
    if (lower === 'o') {
      e.preventDefault();
      postHost({ type: 'openDialog' });
    } else if (lower === 'w') {
      e.preventDefault();
      if (state.activeTabId) closeTab(state.activeTabId);
    } else if (lower === 'b') {
      e.preventDefault();
      applyTocVisibility(!state.tocVisible);
    } else if (lower === 'f') {
      e.preventDefault();
      openSearch();
    } else if (lower === 'u') {
      e.preventDefault();
      elBtnRaw.click();
    } else if (lower === 'e') {
      e.preventDefault();
      toggleEditMode();
    } else if (lower === 's') {
      e.preventDefault();
      saveActiveTab();
    } else if (lower === 'p') {
      e.preventDefault();
      window.print();
    } else if (e.key === '=' || e.key === '+') {
      e.preventDefault();
      applyZoom(state.zoom + 0.1);
    } else if (e.key === '-') {
      e.preventDefault();
      applyZoom(state.zoom - 0.1);
    } else if (e.key === '0') {
      e.preventDefault();
      applyZoom(1);
    }
  });

  // Host -> UI messages
  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.addEventListener('message', (event) => {
      const msg = event.data;
      if (!msg || typeof msg !== 'object') return;

      if (msg.type === 'fileLoaded') {
        const rawText = stripUtf8Base64(msg.contentBase64 || '');
        openOrUpdateTab({
          path: msg.path,
          name: msg.name,
          dir: msg.dir,
          rawText,
          isReload: Boolean(msg.isReload),
          isVirtual: false
        });
      } else if (msg.type === 'fileSaved') {
        if (msg.ok) {
          const norm = (msg.path || '').toLowerCase();
          const tab = state.tabs.find((t) => t.normalizedPath === norm) || getActiveTab();
          if (tab) {
            tab.path = msg.path;
            tab.normalizedPath = norm;
            tab.name = msg.name || tab.name;
            tab.dir = msg.dir || tab.dir;
            tab.isVirtual = false;
            tab.savedText = tab.rawText;
            tab.dirty = false;
            addRecentFile(tab.path, tab.name);
            renderTabs();
            updateStats(tab);
            if (tab.id === state.activeTabId) updateEditorHeader(tab);
          }
          showToast('Đã lưu tệp thành công.', true);
        } else if (!msg.cancelled) {
          showToast(msg.message || 'Không thể lưu tệp.');
        }
      } else if (msg.type === 'settingsState') {
        elOptStartup.checked = Boolean(msg.startWithWindows);
        elOptTray.checked = Boolean(msg.minimizeToTray);
        const isDef = Boolean(msg.isDefaultMd);
        elDefaultMdBadge.textContent = isDef ? 'Đã đặt mặc định' : 'Chưa đặt';
        elDefaultMdBadge.classList.toggle('active', isDef);
      } else if (msg.type === 'sysStats') {
        const cpu = typeof msg.cpu === 'number' ? msg.cpu.toFixed(1) : '--';
        const ram = typeof msg.ramMb === 'number' ? Math.round(msg.ramMb) : '--';
        elStatusPerf.textContent = `CPU ${cpu}% · RAM ${ram} MB`;
      } else if (msg.type === 'error') {
        showToast(msg.message || 'Đã xảy ra lỗi khi mở tệp.');
      }
    });
  }

  // Harden DOMPurify so <input> is strictly read-only task-list checkboxes
  if (window.DOMPurify) {
    window.DOMPurify.addHook('afterSanitizeAttributes', (node) => {
      if (node.tagName === 'INPUT') {
        if ((node.getAttribute('type') || '').toLowerCase() !== 'checkbox') {
          node.remove();
          return;
        }
        node.setAttribute('disabled', '');
      }
    });
  }

  // Initialization
  loadPrefs();
  applyTheme(state.theme);
  applyWidth(state.width);
  applyZoom(state.zoom);
  renderRecentList();
  renderTabs();
  postHost({ type: 'ready' });
})();
