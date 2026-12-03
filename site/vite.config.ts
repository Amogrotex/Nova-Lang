import { resolve } from 'node:path';
import react from '@vitejs/plugin-react';
import { defineConfig } from 'vite';

const repositoryBase = process.env.SITE_BASE || '/Nova-Lang/';

export default defineConfig({
  plugins: [react()],
  base: repositoryBase,
  server: {
    host: '0.0.0.0',
    allowedHosts: ['.e2b.app'],
  },
  preview: {
    host: '0.0.0.0',
    allowedHosts: ['.e2b.app'],
  },
  build: {
    outDir: resolve(__dirname, '../docs'),
    emptyOutDir: true,
    rollupOptions: {
      input: {
        home: resolve(__dirname, 'index.html'),
        niv: resolve(__dirname, 'niv/index.html'),
        packages: resolve(__dirname, 'packages/index.html'),
        libraries: resolve(__dirname, 'libraries/index.html'),
      },
    },
  },
});