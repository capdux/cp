[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# css-declaration-sorter

> 版本：`7.4.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sort CSS declarations fast and automatically in a certain order (alphabetical, smacss, concentric-css, frakto) with shorthand override safety (npm css-declaration-sorter 1:1 port in pure CP)

## 安装与导入

```bash
cap add css-declaration-sorter
```

```cp
import { parseOrder } from "css-declaration-sorter";
```

## 核心导出 API

- `export enum Order`
- `export enum NodeType`
- `export fn parseOrder(name: &[]u8): Order?;`
- `export fn removeVendorPrefix(property: &[]u8): &[]u8;`
- `export fn containsProp(list: &[]&[]u8, target: &[]u8): bool;`
- `export fn isShorthandOverride(a_in: &[]u8, b_in: &[]u8): bool;`
- `export fn getOrderProperties(order: Order): &[]&[]u8;`
- `export fn orderIndex(order: Order, prop: &[]u8): isize;`
- `export fn orderComparator(order: Order, a: &[]u8, b: &[]u8): i32;`
- `export fn compareProps(opts: SorterOptions, a_in: &[]u8, b_in: &[]u8): i32;`
- `export fn compareDifferentType(a: CssNode, b: CssNode): i32;`
- `export fn compareNodes(opts: SorterOptions, a: CssNode, b: CssNode): i32;`
- `export fn bubbleSort(nodes: []CssNode, opts: SorterOptions);`
- `export fn sortDeclarations(nodes: []CssNode, opts: SorterOptions);`
- `export fn sortCssBlock(allocator: std.mem.Allocator, block: &[]u8, opts: SorterOptions): ![]u8;`
