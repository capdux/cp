[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pkg-up

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Find the closest package.json file by walking up parent directories (reuses find-up)

## Install & Import

```bash
cap add pkg-up
```

```cp
import { pkgUp } from "pkg-up";
```

## Core Exported API

- `export fn pkgUp(opts: FindUpOptions, existing_paths: []string, out: []u8): usize?;`
- `export fn pkgUpSync(cwd: string, existing_paths: []string, out: []u8): usize?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`pkg-up@5.0.0`) (https://github.com/sindresorhus/pkg-up), License: MIT
