# Nova website

The Nova website is a static multi-page site built with **React**, **TypeScript**,
**Vite**, and **Node.js**. It has no runtime server dependency, so the production
output can be hosted directly by GitHub Pages.

## Requirements

- Node.js 20 or newer
- npm 10 or newer

## Develop

```bash
cd site
npm install
npm run dev
```

Vite prints the local development URL. The default GitHub Pages base path is
`/Nova-Lang/`.

## Build

```bash
cd site
npm run build
```

The build type-checks the React source and writes the production site to
`../docs`. That directory is the GitHub Pages artifact. It includes all four
pages, `.nojekyll`, static artwork, and the files in `public/downloads/`.

For a different repository name or a custom deployment path, set `SITE_BASE`
before building:

```bash
SITE_BASE=/your-repository/ npm run build
```

The value must start and end with `/`.

## Project layout

```text
index.html             Language page entry
niv/index.html         Niv page entry
packages/index.html    Package index entry
libraries/index.html   Library downloads entry
src/components/        Shared React components and icons
src/pages/             Page-level React components
src/styles.css         Visual system, light/dark themes, and responsive styles
public/                 Files copied unchanged into the Pages artifact
vite.config.ts         Multi-page build and GitHub Pages base path
```

The workflow in `.github/workflows/pages.yml` installs dependencies with
`npm ci`, rebuilds `docs/`, and deploys that directory to GitHub Pages.