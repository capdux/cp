# graphql-client@0.16.1 (Agent Quickref)

> Typed GraphQL query builder, response parser, error location/path types, and JSON wire codec (migrated from crates.io/graphql_client) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "graphql-client";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PathFragmentKind`

## Functions
- `export fn Response(comptime Data: type): type;`
- `export fn buildPostRequest(allocator: std.mem.Allocator, url: &[]u8, spec: QuerySpec, variables_json: &[]u8): !HttpGraphQLRequest;`
- `export fn errorToJson(allocator: std.mem.Allocator, err_val: Error): ![]u8;`
- `export fn validateResponseJson(raw_json: &[]u8): bool;`
- `export fn appendJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;`
