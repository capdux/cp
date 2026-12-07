[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-bom

> 版本：`2.0.3` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode byte-order mark detection for files and byte arrays

## 安装与导入

```bash
cap add unicode-bom
```

```cp
import { compareTailWithLen } from "unicode-bom";
```

## 核心导出 API

- `export enum Bom`
- `export fn compareTailWithLen(slice: &[]u8, min_len: usize, expected: &[]u8, from_idx: usize): bool;`
- `export fn compareTailFrom(slice: &[]u8, expected: &[]u8, from_idx: usize): bool;`
- `export fn compareTail(slice: &[]u8, expected: &[]u8): bool;`
- `export fn detectBom(slice: &[]u8): Bom;`
- `export fn detectBomFromPath(path: &[]u8): !Bom;`
- `export fn stripBom(slice: &[]u8): &[]u8;`
