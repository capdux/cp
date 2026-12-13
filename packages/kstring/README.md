[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# kstring

> Version: `2.0.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Key String: optimized for map keys (KString, KStringCow, KStringRef, StackString, backend) — 1:1 port of crates.io/kstring

## Install & Import

```bash
cap add kstring
```

```cp
import { kstringRefToOwned } from "kstring";
```

## Core Exported API

- `export fn kstringRefToOwned(r: KStringRef): KString;`
- `export fn kstringToCow(ks: KString): KStringCow;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`kstring@2.0.5`) (https://github.com/cobalt-org/kstring), License: MIT OR Apache-2.0
