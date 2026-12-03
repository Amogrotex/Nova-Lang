(() => {
  'use strict';
  const topbar = document.querySelector('.topbar');
  if (topbar) {
    let scrollTicking = false;
    const updateTopbar = () => {
      topbar.classList.toggle('is-scrolled', window.scrollY > 16);
      scrollTicking = false;
    };
    updateTopbar();
    window.addEventListener('scroll', () => {
      if (scrollTicking) return;
      scrollTicking = true;
      window.requestAnimationFrame(updateTopbar);
    }, { passive: true });
  }
  const toggle = document.querySelector('.menu-toggle');
  const nav = document.getElementById('nav');
  if (toggle && nav) {
    toggle.addEventListener('click', () => {
      const open = nav.classList.toggle('open');
      toggle.setAttribute('aria-expanded', String(open));
    });
    document.addEventListener('keydown', event => {
      if (event.key === 'Escape' && nav.classList.contains('open')) {
        nav.classList.remove('open'); toggle.setAttribute('aria-expanded', 'false');
        toggle.focus();
      }
    });
  }
  document.querySelectorAll('[data-copy]').forEach(button => {
    button.addEventListener('click', async () => {
      const container = button.closest('.terminal, .code-window');
      const source = container && container.querySelector('[data-copy-source]');
      if (!source) return;
      const text = source.textContent;
      try {
        if (navigator.clipboard && window.isSecureContext) await navigator.clipboard.writeText(text);
        else {
          const field = document.createElement('textarea');
          field.value = text; field.style.position = 'fixed'; field.style.opacity = '0';
          document.body.appendChild(field); field.select();
          const copied = document.execCommand('copy'); field.remove();
          if (!copied) throw new Error('Copy unavailable');
        }
        button.textContent = 'Copied!';
      } catch (_) { button.textContent = 'Select to copy'; }
      window.setTimeout(() => { button.textContent = 'Copy'; }, 2000);
    });
  });
  const search = document.getElementById('package-search');
  if (search) {
    const items = Array.from(document.querySelectorAll('[data-package]'));
    const count = document.getElementById('result-count');
    const empty = document.getElementById('empty');
    function filter() {
      const query = search.value.trim().toLowerCase();
      let visible = 0;
      items.forEach(item => {
        const match = item.dataset.package.toLowerCase().includes(query);
        item.hidden = !match; if (match) visible++;
      });
      count.textContent = String(visible).padStart(2, '0') + (visible === 1 ? ' PACKAGE' : ' PACKAGES');
      empty.classList.toggle('visible', visible === 0);
    }
    search.addEventListener('input', filter);
    document.addEventListener('keydown', event => {
      if (event.key === '/' && !event.ctrlKey && !event.metaKey && !event.altKey && !['INPUT','TEXTAREA'].includes(document.activeElement.tagName)) {
        event.preventDefault(); search.focus();
      }
    });
  }
})();
