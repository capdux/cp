[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# kuler

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Color your terminal using CSS/hex color codes — 1:1 port of npm/kuler

## 安装与导入

```bash
cap add kuler
```

```cp
import { hexDigit } from "kuler";
```

## 核心导出 API

- `export fn hexDigit(ch: u8): u8;`
- `export fn parseHexByte(hi: u8, lo: u8): u8;`
- `export fn parseHex(color: &[]u8): [3]u8;`
- `export fn ansiCode(r: f64, g: f64, b: f64): u8;`
- `export fn rgbToAnsi(r: u8, g: u8, b: u8): u8;`
- `export fn kuler(text: &[]u8): Kuler;`
- `export fn kulerStyle(allocator: std.mem.Allocator, text: &[]u8, color: &[]u8): ![]u8;`
