[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# builtin-modules

> Version: `5.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

List of the Node.js builtin modules (1:1 port of sindresorhus/builtin-modules@5.5.0)

## Install & Import

```bash
cap add builtin-modules
```

```cp
import { builtinModules } from "builtin-modules";
```

## Core Exported API

- `export fn builtinModules(): &[]&[]u8;`
- `export fn isBuiltin(name: &[]u8): bool;`
- `export fn isNodePrefixOnly(name: &[]u8): bool;`
