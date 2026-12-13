[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tabbable

> Version: `6.5.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Find all tabbable and focusable DOM elements (CP port of focus-trap/tabbable)

## Install & Import

```bash
cap add tabbable
```

```cp
import { getTabIndex } from "tabbable";
```

## Core Exported API

- `export enum DisplayCheck`
- `export class TabbableOptions`
- `export class CandidateEntry`
- `export class OrderedSlot`
- `export fn getTabIndex(tree: &DomTree, node_id: usize): i32;`
- `export fn getSortOrderTabIndex(tree: &DomTree, node_id: usize, is_scope: bool): i32;`
- `export fn isInput(node: &DomNode): bool;`
- `export fn isHiddenInput(node: &DomNode): bool;`
- `export fn isRadio(node: &DomNode): bool;`
- `export fn isDetailsWithSummary(tree: &DomTree, node_id: usize): bool;`
- `export fn findCheckedRadioInSubtree(tree: &DomTree, root_id: usize, name: &[]u8, form_id: usize?): usize?;`
- `export fn isTabbableRadio(tree: &DomTree, node_id: usize): bool;`
- `export fn isNonTabbableRadio(tree: &DomTree, node_id: usize): bool;`
- `export fn isZeroArea(node: &DomNode): bool;`
- `export fn isHidden(tree: &DomTree, node_id: usize, options: TabbableOptions): bool;`
- `export fn isInsideDisabledFieldsetAncestor(tree: &DomTree, fieldset_id: usize): bool;`
- `export fn isDisabledFromFieldset(tree: &DomTree, node_id: usize): bool;`
- `export fn isNodeMatchingSelectorFocusable(tree: &DomTree, options: TabbableOptions, node_id: usize): bool;`
- `export fn isNodeMatchingSelectorTabbable(tree: &DomTree, options: TabbableOptions, node_id: usize): bool;`
- `export fn isShadowRootTabbable(tree: &DomTree, host_id: usize): bool;`
- `export fn collectLightDomCandidates(allocator: std.mem.Allocator, tree: &DomTree, node_id: usize, include_self: bool, tabbable_only: bool, options: TabbableOptions, out: &mut std.ArrayList(CandidateEntry)): !void;`
- `export fn collectShadowCandidates(allocator: std.mem.Allocator, tree: &DomTree, roots: &[]usize, include_container: bool, tabbable_only: bool, flatten: bool, options: TabbableOptions): ![]CandidateEntry;`
- `export fn sortOrderedSlots(items: []OrderedSlot);`
- `export fn sortByOrder(allocator: std.mem.Allocator, tree: &DomTree, entries: &[]CandidateEntry): ![]usize;`
- `export fn tabbable(allocator: std.mem.Allocator, tree: &DomTree, container_id: usize, options: TabbableOptions): ![]usize;`
- `export fn focusable(allocator: std.mem.Allocator, tree: &DomTree, container_id: usize, options: TabbableOptions): ![]usize;`
- `export fn isTabbable(tree: &DomTree, node_id: usize, options: TabbableOptions): bool;`
- `export fn isFocusable(tree: &DomTree, node_id: usize, options: TabbableOptions): bool;`
