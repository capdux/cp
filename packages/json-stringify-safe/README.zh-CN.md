[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# json-stringify-safe

> 版本：`5.0.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Like JSON.stringify, but doesn't blow up on circular references

## 安装与导入

```bash
cap add json-stringify-safe
```

```cp
import { getSerialize } from "json-stringify-safe";
```

## 核心导出 API

- `export enum JsonKind`
- `export enum ReplacementKind`
- `export fn getSerialize(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer;`
- `export fn stringify(alloc: std.mem.Allocator, root: &JsonNode, opts: StringifyOptions): ![]u8;`
- `export fn stringifyCompact(alloc: std.mem.Allocator, root: &JsonNode): ![]u8;`
- `export fn stringifyPretty(alloc: std.mem.Allocator, root: &JsonNode, spaces: usize): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`json-stringify-safe@5.0.1`)（https://github.com/isaacs/json-stringify-safe），许可证：ISC
