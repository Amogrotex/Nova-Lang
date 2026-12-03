import { CodeBlock } from '../components/CodeBlock';
import { Icon } from '../components/Icons';

const base = import.meta.env.BASE_URL;
const repository = 'https://github.com/Amogrotex/Nova-Lang';

const steps = [
  { number: '01', title: 'Initialize your project', description: <>Create a <code>nova.json</code> file with <code>niv init</code>.</> },
  { number: '02', title: 'Install from Git', description: <>Use <code>owner/repository</code> or a full Git URL.</> },
  { number: '03', title: 'Import your package', description: <>Nova looks for the package&apos;s entry file in <code>nova_pkg</code>.</> },
];

const commands = [
  ['niv init', 'Create a project configuration.'],
  ['niv install owner/repository', 'Clone a package from GitHub.'],
  ['niv install <git-url>', 'Install from a full Git URL.'],
  ['niv list', 'List installed packages.'],
  ['niv remove <name>', 'Remove an installed package.'],
];

export function NivPage() {
  return (
    <>
      <section className="page-hero">
        <div className="breadcrumbs"><a href={base}>Home</a><span>/</span> Niv</div>
        <div className="eyebrow"><span className="dot" />THE PACKAGE MANAGER</div>
        <h1>Good code is<br /><span>better shared.</span></h1>
        <p>Niv brings Git-based packages into your Nova projects. Keep your workflow small and your ideas moving.</p>
        <div className="actions" style={{ marginTop: 25 }}>
          <a className="button light" href="#getting-started">Get started <Icon name="arrow-right" size={15} /></a>
          <a className="button outline" href={`${base}packages/`}>Explore packages</a>
          <a className="button outline" href={`${base}libraries/`}>Download libraries</a>
        </div>
      </section>

      <div className="hero-bottom">
        <div><div className="meta-label">Package source</div><p>Git repositories</p></div>
        <div><div className="meta-label">Installed in</div><p><code>./nova_pkg/</code></p></div>
        <div><div className="meta-label">Runtime</div><p>Included with Nova</p></div>
      </div>

      <section className="section" id="getting-started">
        <div className="section-head">
          <div><div className="eyebrow"><span className="dot" />GETTING STARTED</div><h2>From repo to project.</h2></div>
          <p>Niv uses Git under the hood. Install Git first, then run these commands in your project directory.</p>
        </div>
        <div className="split">
          <div className="steps">
            {steps.map((step) => (
              <div className="step-row" key={step.number}>
                <div className="step-num">{step.number} /</div>
                <div><h3>{step.title}</h3><p>{step.description}</p></div>
              </div>
            ))}
          </div>
          <CodeBlock
            terminal
            language="shell"
            filename="Terminal"
            code={'niv init\nniv install owner/repository\nniv list'}
          />
        </div>
        <div className="note" style={{ marginTop: 18 }}>
          <strong>On the experimental Windows installer:</strong> use <code>nova niv ...</code>. Niv requires Git and suitable shell tools. Only install trusted sources: Niv does not yet pin commits or provide a lockfile.
        </div>
      </section>

      <hr className="divider" />

      <section className="section">
        <div className="section-head">
          <div><div className="eyebrow"><span className="dot" />THE ESSENTIALS</div><h2>A few commands go a long way.</h2></div>
          <a className="textlink" href={`${repository}#imports-and-packages`}>Full documentation <Icon name="arrow-up-right" className="arrow-icon" /></a>
        </div>
        <div className="commands">
          {commands.map(([command, description]) => (
            <div className="command-row" key={command}><code>{command}</code><span>{description}</span></div>
          ))}
        </div>
      </section>

      <section className="section-sm">
        <div className="cta">
          <div><h2>Looking for a starting point?</h2><p>See the package currently bundled with the project.</p></div>
          <a className="button light" href={`${base}packages/`}>Browse packages <Icon name="arrow-right" size={15} /></a>
        </div>
      </section>
    </>
  );
}