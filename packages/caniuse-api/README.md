[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# caniuse-api

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Browser feature support query engine: isSupported, getSupport, find, setBrowserScope, getLatestStableBrowsers

## Install & Import

```bash
cap add caniuse-api
```

```cp
import { contains } from "caniuse-api";
```

## Core Exported API

- `export class BrowserStat`
- `export class FeatureData`
- `export class BrowserSupport`
- `export class CaniuseApi`
- `export fn contains(haystack: &[]u8, needle: &[]u8): bool;`
- `export fn parseLeftVersion(ver: &[]u8): f64?;`
- `export fn parseMajorMinor(ver: &[]u8): struct { maj: u32, min: u32 };`
- `export fn parseCaniuseData(allocator: std.mem.Allocator, feat: FeatureData, scope: &[]&[]u8): ![]BrowserSupport;`
- `export fn getLatestStableBrowsers(): [4]&[]u8;`
