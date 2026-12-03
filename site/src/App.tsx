import { Layout } from './components/Layout';
import { HomePage } from './pages/HomePage';
import { LibrariesPage } from './pages/LibrariesPage';
import { NivPage } from './pages/NivPage';
import { PackagesPage } from './pages/PackagesPage';

export type PageId = 'home' | 'niv' | 'packages' | 'libraries';

const pages = {
  home: HomePage,
  niv: NivPage,
  packages: PackagesPage,
  libraries: LibrariesPage,
};

export function App({ page }: { page: PageId }) {
  const Page = pages[page];
  return <Layout active={page}><Page /></Layout>;
}