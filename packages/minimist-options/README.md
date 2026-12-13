[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# minimist-options

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Ergonomic option schema normalizer for minimist (string, boolean, number, array, alias, default, stopEarly, arguments).

## Install & Import

```bash
cap add minimist-options
```

```cp
import { isAvailableType } from "minimist-options";
```

## Core Exported API

- `export enum DefaultKind`
- `export class DefaultValue`
- `export class OptionSpec`
- `export class BuildOptionsInput`
- `export class ArrayOption`
- `export class DefaultEntry`
- `export class AliasEntry`
- `export class MinimistOptions`
- `export fn isAvailableType(t: string): bool;`
- `export fn isArrayType(t: string): bool;`
- `export fn resolveDefaultType(v: DefaultValue): string;`
- `export fn normalizeExpectedType(type_name: string, default_val: DefaultValue): string;`
- `export fn buildOptions(alloc: std.mem.Allocator, input: BuildOptionsInput): !MinimistOptions;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`minimist-options@4.1.0`) (https://github.com/vadimdemedes/minimist-options), License: MIT
