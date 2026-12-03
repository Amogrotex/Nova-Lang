import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App, type PageId } from './App';
import './styles.css';

const rootElement = document.getElementById('root');
if (!rootElement) throw new Error('Missing #root element');

const page = rootElement.dataset.page as PageId | undefined;
if (!page || !['home', 'niv', 'packages', 'libraries'].includes(page)) {
  throw new Error(`Unknown page: ${page ?? 'undefined'}`);
}

createRoot(rootElement).render(
  <StrictMode>
    <App page={page} />
  </StrictMode>,
);