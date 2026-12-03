import { CodeBlock } from '../components/CodeBlock';
import { Icon, type IconName } from '../components/Icons';

const base = import.meta.env.BASE_URL;
const repository = 'https://github.com/Amogrotex/Nova-Lang';

const example = `fn greet(name) {
  return "Hello, " + name + "!";
}

print(greet("world"));
// Hello, world!`;

const features: Array<{ icon: IconName; title: string; description: string }> = [
  {
    icon: 'code',
    title: 'Nova language',
    description: 'A concise, approachable language with functions, arrays, dictionaries, and a bytecode VM.',
  },
  {
    icon: 'package',
    title: 'Niv package manager',
    description: 'Bring in packages directly from Git repositories. No separate registry required.',
  },
  {
    icon: 'cpu',
    title: 'Built to understand',
    description: "Explore the C implementation alongside Nova's compiler and VM, written in Nova.",
  },
];

export function HomePage() {
  return (
    <>
      <section className="hero">
        <div className="hero-copy">
          <div className="eyebrow"><span className="dot" />A SMALL LANGUAGE. BUILT FROM SCRATCH.</div>
          <h1>A little language.<br /><span>Big ideas.</span></h1>
          <p>Meet Nova: a small programming language with its own bytecode VM, a self-hosted toolchain, and room to explore.</p>
          <div className="actions">
            <a className="button light" href={`${repository}/releases/latest`}>
              Get started <Icon name="arrow-right" size={15} />
            </a>
            <a className="button outline" href={`${repository}#readme`}>
              Read the docs <Icon name="arrow-up-right" className="arrow-icon" />
            </a>
          </div>
        </div>
        <div className="hero-art" role="img" aria-label="A planet with an orbital ring">
          <img src={`${base}assets/nova-orbit.svg`} alt="" />
        </div>
        <div className="hero-meta">C11 <b>·</b> BYTECODE VM <b>·</b> SELF-HOSTED</div>
      </section>

      <div className="hero-bottom">
        <div><div className="meta-label">Implementation</div><p>C11 + Nova</p></div>
        <div><div className="meta-label">Package source</div><p>Git repositories</p></div>
        <div><div className="meta-label">Project spirit</div><p>Learn by building</p></div>
      </div>

      <section className="section" id="explore">
        <div className="section-head">
          <div><div className="eyebrow"><span className="dot" />THE NOVA SYSTEM</div><h2>Everything in its orbit.</h2></div>
          <p>From writing your first line to exploring packages, Nova is designed to be understandable from the inside out.</p>
        </div>
        <div className="cards">
          {features.map((feature) => (
            <article className="card" key={feature.title}>
              <div className="card-icon"><Icon name={feature.icon} size={22} /></div>
              <h3>{feature.title}</h3>
              <p>{feature.description}</p>
            </article>
          ))}
        </div>
      </section>

      <hr className="divider" />

      <section className="section feature">
        <div className="feature-copy">
          <div className="eyebrow"><span className="dot" />A QUICK TASTE</div>
          <h2>Simple to start.<br />Interesting to explore.</h2>
          <p>Write familiar code, run it through Nova&apos;s VM, then peek under the hood. From variables to recursion, the basics are yours to play with.</p>
          <a className="textlink" href={`${repository}#language-tour`}>
            Explore the language <Icon name="arrow-up-right" className="arrow-icon" />
          </a>
        </div>
        <CodeBlock code={example} filename="hello.nv" />
      </section>

      <section className="section-sm">
        <div className="cta">
          <div><h2>Ready to make something?</h2><p>Start with Nova, find a package, or explore the source.</p></div>
          <div className="actions">
            <a className="button light" href={`${repository}/releases/latest`}>Get Nova <Icon name="arrow-right" size={15} /></a>
            <a className="button outline" href={`${base}packages/`}>Explore packages</a>
          </div>
        </div>
      </section>
    </>
  );
}