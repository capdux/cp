[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# youch

> Version: `4.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pretty error reporting for Node.js and CP (HTML, ANSI, JSON) built on youch-core

## Install & Import

```bash
cap add youch
```

```cp
import { replaceOnce } from "youch";
```

## Core Exported API

- `export class StyleBucket`
- `export class AssetTags`
- `export class Templates`
- `export class HeaderEntry`
- `export class RequestInfo`
- `export class YouchOptions`
- `export class Youch`
- `export fn replaceOnce(allocator: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): ![]u8;`
