import { CodeBlock } from '../components/CodeBlock';
import { Icon } from '../components/Icons';

const base = import.meta.env.BASE_URL;
const repository = 'https://github.com/Amogrotex/Nova-Lang';

const example = `import "requests";

let response = get("https://example.com", nil, 10);
print(response.status);
print(response.body);`;

const installSteps = [
  ['Download', 'Get the complete package ZIP.'],
  ['Extract', <>Unzip it inside your project&apos;s <code>nova_pkg</code> folder.</>],
  ['Import', <>Use <code>import &quot;requests&quot;;</code> in your Nova file.</>],
];

export function LibrariesPage() {
  return (
    <>
      <section className="page-hero">
        <div className="breadcrumbs"><a href={base}>Home</a><span>/</span> Libraries</div>
        <div className="eyebrow"><span className="dot" />LIBRARY DOWNLOADS</div>
        <h1>Small libraries.<br /><span>Ready to build with.</span></h1>
        <p>Download Nova libraries as plain source files, place them in your project, and start creating. No registry account required.</p>
        <div className="actions" style={{ marginTop: 25 }}>
          <a className="button light" href="#requests-library">Browse downloads <Icon name="download" size={15} /></a>
          <a className="button outline" href={`${base}niv/`}>Use Niv instead</a>
        </div>
      </section>

      <div className="hero-bottom">
        <div><div className="meta-label">Available now</div><p>01 library</p></div>
        <div><div className="meta-label">Format</div><p>Plain Nova source</p></div>
        <div><div className="meta-label">Install location</div><p><code>./nova_pkg/</code></p></div>
      </div>

      <section className="section" id="requests-library">
        <div className="section-head">
          <div><div className="eyebrow"><span className="dot" />FEATURED LIBRARY / 01</div><h2>Start with requests.</h2></div>
          <p>A small HTTP helper for Nova with GET, POST, PUT, DELETE, and JSON helpers. Download the complete package or just the source file.</p>
        </div>

        <div className="library-grid">
          <article className="library-card">
            <div className="library-card-head">
              <div className="pkg-ident">
                <div className="pkg-icon"><Icon name="package" size={23} /></div>
                <div><h3>requests</h3><span className="pkg-version">v0.1.0 &nbsp;·&nbsp; NOVA SOURCE LIBRARY</span></div>
              </div>
              <span className="pill">HTTP</span>
            </div>
            <p className="library-description">Make HTTP requests through <code>curl</code> and work with a response dictionary containing the status, headers, and body.</p>
            <div className="library-facts">
              <div><span>VERSION</span><strong>0.1.0</strong></div>
              <div><span>PACKAGE SIZE</span><strong>3.7 KB</strong></div>
              <div><span>REQUIRES</span><strong>curl</strong></div>
            </div>
            <div className="library-actions">
              <a className="button light" href={`${base}downloads/requests/requests-0.1.0.zip`} download>
                Download package <Icon name="download" size={15} />
              </a>
              <a className="button outline" href={`${base}downloads/requests/requests.nv`} download>
                Source only <span className="file-type">.NV</span>
              </a>
            </div>
            <details className="checksum">
              <summary>Verify the package download</summary>
              <span>SHA-256</span>
              <code>d0b8ed8ec5732fea099684e96dedd72e396552cd481a4b622ce3287c77b8a885</code>
            </details>
          </article>

          <aside className="aside-card install-card">
            <div className="eyebrow"><span className="dot" />QUICK INSTALL</div>
            <h3>Three steps to your first request.</h3>
            <ol className="install-steps">
              {installSteps.map(([title, description], index) => (
                <li key={title.toString()}>
                  <span>{String(index + 1).padStart(2, '0')}</span>
                  <div><strong>{title}</strong><p>{description}</p></div>
                </li>
              ))}
            </ol>
            <a className="textlink" href={`${base}niv/`}>Prefer Git installs? Meet Niv <Icon name="arrow-right" className="arrow-icon" /></a>
          </aside>
        </div>
      </section>

      <section className="section-sm">
        <div className="section-head">
          <div><div className="eyebrow"><span className="dot" />TRY IT</div><h2>Make your first request.</h2></div>
          <a className="textlink" href={`${repository}/tree/main/nova_pkg/requests`}>View library source <Icon name="arrow-up-right" className="arrow-icon" /></a>
        </div>
        <CodeBlock terminal code={example} filename="example.nv" />
        <div className="note" style={{ marginTop: 18 }}><strong>Good to know:</strong> this example requires <code>curl</code> and a POSIX-compatible shell. Only fetch trusted URLs; it does not block private network addresses.</div>
      </section>

      <section className="section-sm">
        <div className="cta">
          <div><h2>Sharing your own library?</h2><p>Host it in a Git repository and bring it into any Nova project with Niv.</p></div>
          <div className="actions">
            <a className="button light" href={`${base}niv/`}>Read the Niv guide <Icon name="arrow-right" size={15} /></a>
            <a className="button outline" href={`${base}packages/`}>Explore packages</a>
          </div>
        </div>
      </section>
    </>
  );
}