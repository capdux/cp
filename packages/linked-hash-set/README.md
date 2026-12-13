[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# linked-hash-set

> Version: `0.1.6` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

HashSet with insertion ordering (pure CP 1:1 port of crates.io/linked_hash_set).

## Install & Import

```bash
cap add linked-hash-set
```

```cp
import { LinkedHashSetWithContext } from "linked-hash-set";
```

## Core Exported API

- `export fn LinkedHashSetWithContext(comptime T: type, comptime Context: type): type;`
- `export fn LinkedHashSet(comptime T: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`linked_hash_set@0.1.6`) (https://github.com/alexheretic/linked-hash-set), License: Apache-2.0
