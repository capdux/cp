[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# caniuse-api

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Browser feature support query engine: isSupported, getSupport, find, setBrowserScope, getLatestStableBrowsers

## 安装与导入

```bash
cap add caniuse-api
```

```cp
import { contains } from "caniuse-api";
```

## 核心导出 API

- `export fn contains(haystack: &[]u8, needle: &[]u8): bool;`
- `export fn parseLeftVersion(ver: &[]u8): f64?;`
- `export fn parseMajorMinor(ver: &[]u8): struct { maj: u32, min: u32 };`
- `export fn parseCaniuseData(allocator: std.mem.Allocator, feat: FeatureData, scope: &[]&[]u8): ![]BrowserSupport;`
- `export fn getLatestStableBrowsers(): [4]&[]u8;`
