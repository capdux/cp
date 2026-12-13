[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sys-locale

> Version: `0.3.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Obtain the current system or application BCP 47 locale(s) across Unix, Apple, Windows, Android — 1:1 port of crates.io/sys-locale

## Install & Import

```bash
cap add sys-locale
```

```cp
import { getLocales } from "sys-locale";
```

## Core Exported API

- `export fn getLocales(): LocaleList;`
- `export fn getLocale(): LocaleString?;`
- `export fn getLocaleOr(fallback: &[]u8): LocaleString;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sys-locale@0.3.2`) (https://github.com/1Password/sys-locale), License: MIT OR Apache-2.0
