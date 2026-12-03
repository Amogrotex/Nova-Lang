import { useEffect, useRef, useState, type ReactNode } from 'react';
import type { PageId } from '../App';
import { Icon } from './Icons';

const base = import.meta.env.BASE_URL;
const repository = 'https://github.com/Amogrotex/Nova-Lang';

const navigation: Array<{ id: PageId; label: string; path: string }> = [
  { id: 'home', label: 'Language', path: '' },
  { id: 'niv', label: 'Niv', path: 'niv/' },
  { id: 'packages', label: 'Packages', path: 'packages/' },
  { id: 'libraries', label: 'Libraries', path: 'libraries/' },
];

function Brand() {
  return (
    <a className="brand" href={base} aria-label="Nova home">
      <img className="brand-mark" src={`${base}assets/nova-mark.svg`} alt="" width="36" height="36" />
      <span>NOVA</span>
    </a>
  );
}

function ExternalArrow() {
  return <Icon name="arrow-up-right" className="arrow-icon" />;
}

export function Layout({ active, children }: { active: PageId; children: ReactNode }) {
  const [menuOpen, setMenuOpen] = useState(false);
  const [scrolled, setScrolled] = useState(false);
  const menuButton = useRef<HTMLButtonElement>(null);

  useEffect(() => {
    let frame = 0;
    const update = () => {
      setScrolled(window.scrollY > 16);
      frame = 0;
    };
    const onScroll = () => {
      if (!frame) frame = window.requestAnimationFrame(update);
    };
    update();
    window.addEventListener('scroll', onScroll, { passive: true });
    return () => {
      window.removeEventListener('scroll', onScroll);
      window.cancelAnimationFrame(frame);
    };
  }, []);

  useEffect(() => {
    const onKeyDown = (event: KeyboardEvent) => {
      if (event.key === 'Escape' && menuOpen) {
        setMenuOpen(false);
        menuButton.current?.focus();
      }
    };
    document.addEventListener('keydown', onKeyDown);
    return () => document.removeEventListener('keydown', onKeyDown);
  }, [menuOpen]);

  return (
    <>
      <a className="skip-link" href="#main-content">Skip to content</a>
      <div className="shell">
        <header className={`topbar${scrolled ? ' is-scrolled' : ''}`}>
          <Brand />
          <nav className={`nav${menuOpen ? ' open' : ''}`} id="nav" aria-label="Main navigation">
            {navigation.map((item) => (
              <a
                key={item.id}
                className={active === item.id ? 'active' : undefined}
                aria-current={active === item.id ? 'page' : undefined}
                href={`${base}${item.path}`}
                onClick={() => setMenuOpen(false)}
              >
                {item.label}
              </a>
            ))}
          </nav>
          <div className="nav-right">
            <a className="nav-github" href={repository}>GitHub <ExternalArrow /></a>
            <a className="button outline small" href={`${repository}/releases/latest`}>
              Get Nova <Icon name="arrow-right" size={15} />
            </a>
          </div>
          <button
            ref={menuButton}
            className="menu-toggle"
            type="button"
            aria-label="Toggle navigation"
            aria-expanded={menuOpen}
            aria-controls="nav"
            onClick={() => setMenuOpen((open) => !open)}
          >
            <Icon name={menuOpen ? 'close' : 'menu'} size={20} />
          </button>
        </header>
        <main id="main-content">{children}</main>
      </div>
      <footer className="footer">
        <div className="shell footer-inner">
          <div className="footer-left">
            <Brand />
            <span>A little language with big ideas.</span>
          </div>
          <div className="footer-links">
            <a href={`${base}libraries/`}>Libraries</a>
            <a href={repository}>GitHub <ExternalArrow /></a>
            <a href={`${repository}#readme`}>Documentation <ExternalArrow /></a>
            <a href={`${repository}/issues`}>Issues <ExternalArrow /></a>
          </div>
        </div>
      </footer>
    </>
  );
}