import Nav from "./components/Nav";
import Hero from "./components/Hero";
import Stats from "./components/Stats";
import Features from "./components/Features";
import Showcase from "./components/Showcase";
import Tooling from "./components/Tooling";
import Install from "./components/Install";
import FinalCta from "./components/FinalCta";
import Footer from "./components/Footer";

export default function App() {
  return (
    <div className="min-h-screen bg-ink text-zinc-100">
      <Nav />
      <main>
        <Hero />
        <Stats />
        <Features />
        <Showcase />
        <Tooling />
        <Install />
        <FinalCta />
      </main>
      <Footer />
    </div>
  );
}
