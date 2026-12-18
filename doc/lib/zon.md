# `cap:zon` — 零依赖 ZON（Zig Object Notation）解析、校验与格式化引擎

> 源码：[lib/zon/index.cp](file:///data/dev/cp/lib/zon/index.cp)  
> 定位：零外部依赖的 ZON（Zig Object Notation，如 `build.zig.zon`）轻量配置格式解析器、嵌套深度保护校验器与美化/紧凑格式化引擎。

## 核心导出

### 错误集、常量与类型
- `ZonError`：词法/语法错误、非法转义、超深度限制或内存分配失败错误集。
- `DEFAULT_MAX_DEPTH` (`64`)：默认最大嵌套深度上限。
- `ZonTag`：ZON 值类型标签枚举（null / bool / int / float / string / enum / struct / list 等）。
- `ZonField`：结构体字段名与值对。

### `ZonValue` 与 `ZonDocument`
- `ZonValue`：强类型取值视图，提供：
  - `isNull(): bool`、`asBool(): bool?`、`asInt(): i64?`、`asFloat(): f64?`、`asString(): ([]const u8)?`、`asEnum(): ([]const u8)?`；
  - `len(): usize`、`get(key: []const u8): ZonValue?`、`at(index: usize): ZonValue?`。
- `ZonDocument`：拥有解析树所有权的文档容器，提供 `ZonDocument.parse(allocator, src): ZonDocument!`、`deinit(*_)`、`get(key: []const u8): ZonValue?`。

### 顶层便捷函数
- `parseZon(allocator: std.mem.Allocator, src: []const u8): ZonDocument!`
- `validateZon(src: []const u8): bool`
- `formatZon(allocator: std.mem.Allocator, val: ZonValue, indent: usize): ([]u8)!`
- `formatZonCompact(allocator: std.mem.Allocator, val: ZonValue): ([]u8)!`

## 最小示例

```typescript
import { parseZon, validateZon, formatZonCompact } from "cap:zon";

pub fn readConfig(alloc: std.mem.Allocator, src: []const u8) !void {
    if (!validateZon(src)) return;
    let doc = parseZon(alloc, src)?;
    defer doc.deinit();
    if (name := doc.get("name")) {
        if (s := name.asString()) {
            @print("pkg={s}\n", s);
        }
    }
    const compact = formatZonCompact(alloc, doc.root)?;
    defer alloc.free(compact);
}
```
