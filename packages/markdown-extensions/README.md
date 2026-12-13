[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# markdown-extensions

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

List of Markdown file extensions and lookup helpers.

## Install & Import

```bash
cap add markdown-extensions
```

```cp
import { isMarkdownExtension } from "markdown-extensions";
```

## Core Exported API

- `export fn isMarkdownExtension(ext: string): bool;`
- `export fn isMarkdownPath(path: string): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`markdown-extensions@2.0.0`) (https://github.com/sindresorhus/markdown-extensions), License: MIT
