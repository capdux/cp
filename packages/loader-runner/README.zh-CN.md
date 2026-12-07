[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# loader-runner

> 版本：`4.3.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Runs (webpack) loaders with pitching, normal execution, identifier parsing, and dependency tracking (migrated from npm/loader-runner@4.3.2)

## 安装与导入

```bash
cap add loader-runner
```

```cp
import { utf8BufferToString } from "loader-runner";
```

## 核心导出 API

- `export fn utf8BufferToString(buf: &[]u8): &[]u8;`
- `export fn escapeHash(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn parseIdentifier(allocator: std.mem.Allocator, identifier: &[]u8): !ParsedIdentifier;`
- `export fn dirname(path: &[]u8): &[]u8;`
- `export fn getContext(allocator: std.mem.Allocator, resource: &[]u8): ![]u8;`
- `export fn createLoaderObject(allocator: std.mem.Allocator, spec: LoaderSpec): !LoaderObject;`
- `export fn formatLoaderRequest(allocator: std.mem.Allocator, obj: &LoaderObject): ![]u8;`
- `export fn convertArgs(val: &mut LoaderValue, raw: bool);`
- `export fn joinRequests(allocator: std.mem.Allocator, loaders: &[]LoaderObject, start: usize, end: usize, resource: &[]u8): ![]u8;`
- `export fn iterateNormalLoaders(ctx: &mut LoaderContext, initial: LoaderValue): LoaderExecResult;`
- `export fn defaultReadResource(path: &[]u8): (&[]u8)?;`
- `export fn runLoaders(allocator: std.mem.Allocator, options: RunLoadersOptions): !RunLoadersResult;`
