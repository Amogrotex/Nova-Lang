import { useEffect, useMemo, useRef, useState } from 'react';
import { CodeBlock } from '../components/CodeBlock';
import { Icon } from '../components/Icons';

const base = import.meta.env.BASE_URL;
const repository = 'https://github.com/Amogrotex/Nova-Lang';

const packages = [
  {
    name: 'requests',
    version: '0.1.0',
    category: 'HTTP',
    description: 'A small HTTP helper for Nova, with functions for requests and response handling. Uses curl through the shell.',
    source: 'Nova project / requests.nv',
    tags: 'requests http client curl get post bundled',
  },
];

const example = `import "requests";

let response = get("https://example.com", nil, 10);
print(response.status);
print(response.body);`;

export function PackagesPage() {
  const [query, setQuery] = useState('');
  const search = useRef<HTMLInputElement>(null);

  useEffect(() => {
    const onKeyDown = (event: KeyboardEvent) => {
      const target = event.target as HTMLElement | null;
      const isEditing = target && (['INPUT', 'TEXTAREA'].includes(target.tagName) || target.isContentEditable);
      if (event.key === '/' && !event.ctrlKey && !event.metaKey && !event.altKey && !isEditing) {
        event.preventDefault();
        search.current?.focus();
      }
    };
    document.addEventListener('keydown', onKeyDown);
    return () => document.removeEventListener('keydown', onKeyDown);
  }, []);

  const visiblePackages = useMemo(() => {
    const normalized = query.trim().toLowerCase();
    if (!normalized) return packages;
    return packages.filter((item) => `${item.name} ${item.description} ${item.tags}`.toLowerCase().includes(normalized));
  }, [query]);

  return (
    <>
      <section className="page-hero">
        <div className="breadcrumbs"><a href={base}>Home</a><span>/</span> Packages</div>
        <div className="eyebrow"><span className="dot" />THE PACKAGE INDEX</div>
        <h1>Find your next<br /><span>building block.</span></h1>
        <p>A small, curated look at packages in the Nova project. Explore what is here and see how it works.</p>
        <form className="searchbar" role="search" style={{ marginTop: 29 }} onSubmit={(event) => event.preventDefault()}>
          <Icon name="search" size={18} />
          <label htmlFor="package-search" className="visually-hidden">Search packages</label>
          <input
            ref={search}
            type="search"
            id="package-search"
            value={query}
            onChange={(event) => setQuery(event.target.value)}
            placeholder="Search packages by name or description..."
            autoComplete="off"
          />
          <span className="kbd">/</span>
        </form>
      </section>

      <section className="catalog-section">
        <div className="catalog-head">
          <h2>Explore packages</h2>
          <span className="catalog-count" id="result-count" aria-live="polite">
            {String(visiblePackages.length).padStart(2, '0')} {visiblePackages.length === 1 ? 'PACKAGE' : 'PACKAGES'}
          </span>
        </div>
        <div className="package-grid">
          {visiblePackages.map((item) => (
            <article className="pkg" key={item.name}>
              <div className="pkg-top">
                <div className="pkg-ident">
                  <div className="pkg-icon"><Icon name="package" size={23} /></div>
                  <div><h3><a href="#requests">{item.name}</a></h3><span className="pkg-version">v{item.version} &nbsp;·&nbsp; BUNDLED EXAMPLE</span></div>
                </div>
                <span className="pill">{item.category}</span>
              </div>
              <p>{item.description}</p>
              <div className="pkg-bottom"><span>{item.source}</span><a className="textlink" href="#requests">View details <Icon name="arrow-right" className="arrow-icon" /></a></div>
            </article>
          ))}
          <aside className="aside-card">
            <div className="eyebrow"><span className="dot" />ABOUT THIS INDEX</div>
            <h3 style={{ marginTop: 16 }}>Small, on purpose.</h3>
            <p>This is a curated static index, not a package registry. Niv installs from Git repositories directly; the bundled example is included with the Nova source.</p>
            <a className="textlink" href={`${base}niv/`}>How Niv works <Icon name="arrow-right" className="arrow-icon" /></a>
          </aside>
          {visiblePackages.length === 0 && <div className="empty visible">No packages matched your search. Try “requests” or “HTTP”.</div>}
        </div>
      </section>

      <hr className="divider" />

      <section className="section detail" id="requests">
        <div className="section-head">
          <div><div className="eyebrow"><span className="dot" />FEATURED PACKAGE / 01</div><h2>Meet requests.</h2></div>
          <a className="textlink" href={`${repository}/tree/main/nova_pkg/requests`}>View source on GitHub <Icon name="arrow-up-right" className="arrow-icon" /></a>
        </div>
        <div className="detail-grid">
          <div>
            <p>The bundled <code>requests</code> example provides <code>get</code>, <code>post</code>, <code>put</code>, and <code>delete</code> helpers. It returns a dictionary with status, headers, and body.</p>
            <p>Run it from a Nova checkout with <code>nova_pkg/requests</code> present and <code>curl</code> installed.</p>
            <div className="note"><strong>Good to know:</strong> This bundled example uses curl and accepts HTTP(S) URLs. It is not a standalone Niv package or an SSRF-safe client for untrusted URLs.</div>
          </div>
          <CodeBlock code={example} filename="example.nv" />
        </div>
      </section>

      <section className="section-sm">
        <div className="cta">
          <div><h2>Building a package?</h2><p>Niv works with Git repositories. Start with the source and make something useful.</p></div>
          <div className="actions">
            <a className="button light" href={`${base}libraries/`}>Download requests <Icon name="download" size={15} /></a>
            <a className="button outline" href={`${base}niv/`}>Meet Niv</a>
          </div>
        </div>
      </section>
    </>
  );
}