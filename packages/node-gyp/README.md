[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# node-gyp

> Version: `13.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Node.js native addon build tool (configure, build, install, Python/VS toolchain discovery, config.gypi) in pure CP

## Install & Import

```bash
cap add node-gyp
```

```cp
import { resolveCommand } from "node-gyp";
```

## Core Exported API

- `export enum GypCommand`
- `export class GypOpts`
- `export class TodoItem`
- `export class Gyp`
- `export fn resolveCommand(name: string): GypCommand;`
- `export fn commandName(cmd: GypCommand): string;`
- `export fn parseFlagValue(arg: string, prefix: string): string?;`
- `export fn formatErrorMessage(alloc: std.mem.Allocator, errName: string, detail: string): ![]u8;`
- `export fn formatIssueMessage(alloc: std.mem.Allocator, nodeVersion: string, osName: string): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`node-gyp@13.1.0`) (https://github.com/nodejs/node-gyp), License: MIT
