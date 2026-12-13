[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cheerio-select

> Version: `2.1.0` | License: `BSD-2-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CSS selector engine supporting jQuery positional pseudo-selectors (:first, :last, :eq, :gt, :lt, :even, :odd, :not)

## Install & Import

```bash
cap add cheerio-select
```

```cp
import { isFilterName } from "cheerio-select";
```

## Core Exported API

- `export class DomNode`
- `export class GroupedSelectors`
- `export enum Combinator`
- `export class SelectorStep`
- `export fn isFilterName(name: string): bool;`
- `export fn findMatchingParen(s: string, open_idx: usize): usize;`
- `export fn hasPositionalFilter(selector: string): bool;`
- `export fn parseIntArg(data: string): i64?;`
- `export fn getLimit(filter_name: string, data: string, part_limit: usize): usize;`
- `export fn getDocumentRoot(nodes: &[]DomNode, node_idx: usize): usize;`
- `export fn groupSelectors(alloc: std.mem.Allocator, selector_list: string): !GroupedSelectors;`
- `export fn collectSubtreeTags(alloc: std.mem.Allocator, nodes: &[]DomNode, root_idx: usize, out: &mut std.ArrayListUnmanaged(usize)): !void;`
- `export fn prevElementSibling(nodes: &[]DomNode, node_idx: usize): usize?;`
- `export fn matchesSingleStep(nodes: &[]DomNode, node_idx: usize, compound: string): bool;`
- `export fn parseSteps(alloc: std.mem.Allocator, sel: string): !std.ArrayListUnmanaged(SelectorStep);`
- `export fn matchesStepChain(nodes: &[]DomNode, node_idx: usize, steps: &[]SelectorStep, step_idx: usize): bool;`
- `export fn filterByPosition(alloc: std.mem.Allocator, filter_name: string, data: string, nodes: &[]DomNode, elems: &[]usize): ![]usize;`
- `export fn evalSingleSelector(alloc: std.mem.Allocator, selector: string, nodes: &[]DomNode, candidates: &[]usize, limit: usize): ![]usize;`
- `export fn appendUnique(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(usize), val: usize): !void;`
- `export fn filterWithLimit(alloc: std.mem.Allocator, selector: string, nodes: &[]DomNode, elements: &[]usize, limit: usize): ![]usize;`
- `export fn selectElements(alloc: std.mem.Allocator, selector: string, nodes: &[]DomNode, root_idx: usize, limit: usize): ![]usize;`
- `export fn filter(alloc: std.mem.Allocator, selector: string, nodes: &[]DomNode, elements: &[]usize): ![]usize;`
- `export fn some(alloc: std.mem.Allocator, elements: &[]usize, selector: string, nodes: &[]DomNode): !bool;`
- `export fn is(alloc: std.mem.Allocator, elem_idx: usize, selector: string, nodes: &[]DomNode): !bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`cheerio-select@2.1.0`) (https://github.com/cheeriojs/cheerio-select), License: BSD-2-Clause
