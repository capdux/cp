[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# graphql-client

> Version: `0.16.1` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Typed GraphQL query builder, response parser, error location/path types, and JSON wire codec (migrated from crates.io/graphql_client)

## Install & Import

```bash
cap add graphql-client
```

```cp
import { Response } from "graphql-client";
```

## Core Exported API

- `export class Location`
- `export enum PathFragmentKind`
- `export class PathFragment`
- `export class ExtensionEntry`
- `export class Error`
- `export class QueryBody`
- `export class QuerySpec`
- `export class HttpGraphQLRequest`
- `export fn Response(comptime Data: type): type;`
- `export fn buildPostRequest(allocator: std.mem.Allocator, url: &[]u8, spec: QuerySpec, variables_json: &[]u8): !HttpGraphQLRequest;`
- `export fn errorToJson(allocator: std.mem.Allocator, err_val: Error): ![]u8;`
- `export fn validateResponseJson(raw_json: &[]u8): bool;`
- `export fn appendJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;`
