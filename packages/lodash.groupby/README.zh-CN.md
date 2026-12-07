[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lodash.groupby

> 版本：`4.6.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The lodash method _.groupBy exported as a module (supports function, property path, matchesProperty, and partial-object matches iteratees across arrays and objects).

## 安装与导入

```bash
cap add lodash.groupby
```

```cp
import { arrayAggregator } from "lodash.groupby";
```

## 核心导出 API

- `export fn arrayAggregator(alloc: std.mem.Allocator, items: &[]&JsValue, iter: Iteratee): !GroupResult;`
- `export fn baseAggregator(alloc: std.mem.Allocator, collection: &JsValue, iter: Iteratee): !GroupResult;`
- `export fn groupBy(alloc: std.mem.Allocator, collection: &JsValue, iter: Iteratee): !GroupResult;`
- `export fn groupByFn(alloc: std.mem.Allocator, collection: &JsValue, f: GroupKeyFn): !GroupResult;`
- `export fn groupByProp(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8): !GroupResult;`
- `export fn groupByMatches(alloc: std.mem.Allocator, collection: &JsValue, source: &JsValue): !GroupResult;`
- `export fn groupByMatchesProperty(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8, src_val: &JsValue): !GroupResult;`
