[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hastscript

> 版本：`9.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

hast utility to create HTML and SVG virtual trees (hastscript 1:1 port in pure CP)

## 安装与导入

```bash
cap add hastscript
```

```cp
import { serializeStyle } from "hastscript";
```

## 核心导出 API

- `export enum SchemaSpace`
- `export enum PropValueTag`
- `export enum HastNodeType`
- `export enum ChildTag`
- `export fn serializeStyle(alloc: std.mem.Allocator, entries: &[]StyleEntry): ![]u8;`
- `export fn adjustTagName(alloc: std.mem.Allocator, raw_tag: &[]u8, case_sensitive: &[]&[]u8): !struct { name: []const u8, owned: bool };`
- `export fn parseF64Slice(raw: &[]u8): f64?;`
- `export fn parsePrimitive(info: PropInfo, name: &[]u8, value: &[]u8): PropValue;`
- `export fn parseTokensOwned(alloc: std.mem.Allocator, value: &[]u8, comma: bool): ![]&[]u8;`
- `export fn mergeClassNames(alloc: std.mem.Allocator, existing: &[]&[]u8, added: &[]&[]u8): ![]&[]u8;`
- `export fn findPropInfo(schema: Schema, key: &[]u8): PropInfo;`
- `export fn addProperty(alloc: std.mem.Allocator, schema: Schema, node: &mut HastNode, key: &[]u8, value: PropValue): !void;`
- `export fn addChild(alloc: std.mem.Allocator, children: &mut std.ArrayList(HastNode), child: ChildInput): !void;`
- `export fn createH(schema: Schema): HastFactory;`
- `export fn createAutomaticRuntime(factory: HastFactory): AutomaticRuntime;`
- `export fn h(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;`
- `export fn s(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`hastscript@9.0.3`)，许可证：MIT
