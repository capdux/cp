[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-bidi-mirroring

> 版本：`0.4.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode Bidi Mirroring property detection (Unicode 16.0.0)

## 安装与导入

```bash
cap add unicode-bidi-mirroring
```

```cp
import { binarySearchFirst } from "unicode-bidi-mirroring";
```

## 核心导出 API

- `export fn binarySearchFirst(c: u21): usize?;`
- `export fn binarySearchSecond(c: u21): usize?;`
- `export fn binarySearchOther(c: u21): bool;`
- `export fn getMirrored(c: u21): u21?;`
- `export fn isMirroring(c: u21): bool;`
- `export fn get_mirrored(c: u21): u21?;`
- `export fn is_mirroring(c: u21): bool;`
