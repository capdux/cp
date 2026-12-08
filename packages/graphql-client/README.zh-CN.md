[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# graphql-client

> 版本：`0.16.1` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Typed GraphQL query builder, response parser, error location/path types, and JSON wire codec (migrated from crates.io/graphql_client)

## 安装与导入

```bash
cap add graphql-client
```

```cp
import { Response } from "graphql-client";
```

## 核心导出 API

- `export enum PathFragmentKind`
- `export fn Response(comptime Data: type): type;`
- `export fn buildPostRequest(allocator: std.mem.Allocator, url: &[]u8, spec: QuerySpec, variables_json: &[]u8): !HttpGraphQLRequest;`
- `export fn errorToJson(allocator: std.mem.Allocator, err_val: Error): ![]u8;`
- `export fn validateResponseJson(raw_json: &[]u8): bool;`
- `export fn appendJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;`
