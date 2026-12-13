[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# async-attributes

> 版本：`1.1.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Async Rust attribute polyfills (#[async_std::main], #[async_std::test], #[async_std::bench]) code generator (migrated from crates.io/async-attributes)

## 安装与导入

```bash
cap add async-attributes
```

```cp
import { expandMain } from "async-attributes";
```

## 核心导出 API

- `export class AsyncFnDecl`
- `export fn expandMain(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn expandTest(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn expandBench(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn compileErrorMessage(err_code: AsyncAttrError): &[]u8;`
- `export fn appendVis(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, vis: &[]u8): !void;`
- `export fn appendRet(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, ret: &[]u8): !void;`
- `export fn appendAttrs(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, attrs: &[]&[]u8, indent: &[]u8): !void;`
