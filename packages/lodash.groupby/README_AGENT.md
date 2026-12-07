# lodash.groupby@4.6.0 (Agent Quickref)

> The lodash method _.groupBy exported as a module (supports function, property path, matchesProperty, and partial-object matches iteratees across arrays and objects). | License: MIT
> Import: `import { ... } from "lodash.groupby";` | Full types: `src/index.d.cp`

## Functions
- `export fn arrayAggregator(alloc: std.mem.Allocator, items: &[]&JsValue, iter: Iteratee): !GroupResult;`
- `export fn baseAggregator(alloc: std.mem.Allocator, collection: &JsValue, iter: Iteratee): !GroupResult;`
- `export fn groupBy(alloc: std.mem.Allocator, collection: &JsValue, iter: Iteratee): !GroupResult;`
- `export fn groupByFn(alloc: std.mem.Allocator, collection: &JsValue, f: GroupKeyFn): !GroupResult;`
- `export fn groupByProp(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8): !GroupResult;`
- `export fn groupByMatches(alloc: std.mem.Allocator, collection: &JsValue, source: &JsValue): !GroupResult;`
- `export fn groupByMatchesProperty(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8, src_val: &JsValue): !GroupResult;`
