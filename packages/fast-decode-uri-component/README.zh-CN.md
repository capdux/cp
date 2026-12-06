[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fast-decode-uri-component

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast and safe decodeURIComponent

## 安装与导入

```bash
cap add fast-decode-uri-component
```

```cp
import { hexCodeToInt } from "fast-decode-uri-component";
```

## 核心导出 API

- `export fn hexCodeToInt(c: u8, shift: u3): u8;`
- `export fn findPercent(uri: &[]u8, start: usize): usize?;`
- `export fn decodeURIComponent(allocator: std.mem.Allocator, uri: &[]u8): !([]u8)?;`
- `export fn fastDecodeURIComponent(allocator: std.mem.Allocator, uri: &[]u8): !([]u8)?;`
