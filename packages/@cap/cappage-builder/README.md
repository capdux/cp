# `@cap/cappage-builder`

Pure-CP Strict-RAII declarative CapPage Card / Page / App scaffolder, static contract & sandbox auditor, zero-build ESM preview manifest builder, and installable SPA/PWA bundler for Dux / Capdux Container runtimes.

## Features

- **Multi-Tenant Virtual Workspace (`CapPageWorkspace`)**: Safe path-validated, tenant-isolated in-memory artifact store with deterministic `~init()` RAII cleanup.
- **Card & Page Scaffolding (`scaffoldCard`, `scaffoldPage`)**: Generates CapPage L1 JSON Cards, L2 ESM Code Cards (`defineCard` + scoped CSS), and routeable Pages (`definePage` + scoped CSS).
- **Static Contract & Sandbox Auditor (`checkCapPageArtifact`, `checkCapPageSource`)**: Validates artifact IDs, required `defineCard`/`definePage` exports, zero forbidden globals (`window.`, `document.cookie`, `localStorage`, `eval(`, `new Function`, `import(`), and scoped CSS isolation (`[data-cap-card="<id>"]` / `[data-cap-page="<id>"]`).
- **Declarative App Composition (`composeApp`)**: Emits `app.manifest.json` (`zero_vdom: true`) and `src/app.js` router bootstrap.
- **Zero-Build ESM Preview (`buildPreviewBundle`)**: Emits hot-swap delta manifests for live preview reload.
- **Installable SPA/PWA Bundler (`publishPwa`)**: Emits W3C `public/manifest.json`, offline `public/sw.js`, `public/index.html`, and `capdux-store.json` targeting `https://<user>.capdux.app/<app_id>` and `@<user>/<app_id>` on `https://capdux.org`.

## Usage

```cp
import {
    ArtifactKind,
    CardLevel,
    CardSpec,
    PageSpec,
    AppComposeSpec,
    CapPageWorkspace,
    scaffoldCard,
    scaffoldPage,
    checkCapPageArtifact,
    composeApp,
    buildPreviewBundle,
    publishPwa,
} from "@cap/cappage-builder";
```

## Testing

```bash
cap test cap/test/testCapcodeUpstreamPartB2.cp
```
