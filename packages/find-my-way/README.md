[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# find-my-way

> Version: `9.10.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fastify radix-tree HTTP router supporting static, parametric, optional, multi-parametric, pattern, wildcard, and constrained routes

## Install & Import

```bash
cap add find-my-way
```

```cp
import { commonPrefixLen } from "find-my-way";
```

## Core Exported API

- `export class RouterOptions`
- `export class RouteOptions`
- `export class ParamEntry`
- `export class FindResult`
- `export class ParsedParamSegment`
- `export class Router`
- `export fn commonPrefixLen(a: &[]u8, b: &[]u8): usize;`
- `export fn isParamNameChar(c: u8): bool;`
- `export fn parseParametricSegment(alloc: std.mem.Allocator, seg: &[]u8): !ParsedParamSegment;`
- `export fn insertStaticChunk(alloc: std.mem.Allocator, parent: &mut Node, chunk: &[]u8): !&mut Node;`
- `export fn lowercaseStaticPortions(alloc: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn removeRouteInTree(node: &mut Node, path: &[]u8, constraints: &[]ConstraintPair, constrainer: &Constrainer, removed_any: &mut bool): !void;`
