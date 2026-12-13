[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# connect

> Version: `3.7.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Extensible HTTP middleware dispatcher framework with route prefix mounting, URL stripping, and error middleware (migrated from npm/connect@3.7.0)

## Install & Import

```bash
cap add connect
```

```cp
import { getProtohost } from "connect";
```

## Core Exported API

- `export class Request`
- `export class Response`
- `export enum NextAction`
- `export class NextResult`
- `export enum LayerKind`
- `export class Layer`
- `export class ConnectApp`
- `export fn getProtohost(url: &[]u8): (&[]u8)?;`
- `export fn extractPathname(url: &[]u8): &[]u8;`
- `export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn createServer(): ConnectApp;`
