[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# graphql-introspection-query

> Version: `0.3.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

GraphQL introspection response schema types and JSON parser (crates.io/graphql-introspection-query@0.3.0)

## Install & Import

```bash
cap add graphql-introspection-query
```

```cp
import { getOptStr } from "graphql-introspection-query";
```

## Core Exported API

- `export enum DirectiveLocationKind`
- `export class DirectiveLocation`
- `export enum TypeKindTag`
- `export class TypeKind`
- `export class TypeRef`
- `export class InputValue`
- `export class FullTypeField`
- `export class FullTypeEnumValue`
- `export class FullType`
- `export class SchemaDirective`
- `export class SchemaTypeName`
- `export class Schema`
- `export class SchemaContainer`
- `export class IntrospectionResponse`
- `export fn getOptStr(obj: std.json.ObjectMap, key: &[]u8): (&[]u8)?;`
- `export fn getOptBool(obj: std.json.ObjectMap, key: &[]u8): bool?;`
- `export fn parseTypeRef(allocator: std.mem.Allocator, val: std.json.Value): !TypeRef;`
- `export fn parseFullType(allocator: std.mem.Allocator, val: std.json.Value): !FullType;`
- `export fn parseSchemaContainer(allocator: std.mem.Allocator, obj: std.json.ObjectMap): !SchemaContainer;`
- `export fn parseIntrospectionJson(allocator: std.mem.Allocator, rawJson: &[]u8): !IntrospectionResponse;`
