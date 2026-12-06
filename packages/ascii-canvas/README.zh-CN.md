[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ascii-canvas

> 版本：`4.0.0` | 许可证：`Apache-2.0/MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple canvas for drawing box-drawing lines and ANSI-styled text with shifted/styled views in pure CP (ported 1:1 from Rust ascii-canvas 4.0.0)

## 安装与导入

```bash
cap add ascii-canvas
```

```cp
import { ansiFgCode } from "ascii-canvas";
```

## 核心导出 API

- `export enum TermColor`
- `export enum TermAttr`
- `export fn ansiFgCode(color: TermColor): &[]u8;`
- `export fn ansiBgCode(color: TermColor): &[]u8;`
- `export fn ansiAttrCode(a: TermAttr): &[]u8;`
- `export fn boxCharForDirs(dirs: u8): u21;`
- `export fn dirsForBoxChar(ch: u21): u8?;`
- `export fn addDirs(old_ch: u21, new_dirs: u8): u21;`
