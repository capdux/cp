[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# avif-serialize

> 版本：`0.8.9` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minimal writer for AVIF header structure (MPEG/HEIF/MIAF/ISO-BMFF) — 1:1 port of crates.io/avif-serialize

## 安装与导入

```bash
cap add avif-serialize
```

```cp
import { exifIlocItem } from "avif-serialize";
```

## 核心导出 API

- `export fn exifIlocItem(exif_id: u16, exif: &[]u8): IlocItem;`
- `export fn looksLikeHeifExifItem(exif: &[]u8): bool;`
- `export fn looksLikeTiffHeader(data: &[]u8): bool;`
- `export fn serialize(out: &mut []u8, color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifError;`
- `export fn serializeToVec(color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifVecResult;`
- `export fn emptyAvifFile(): AvifFile;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`avif-serialize@0.8.9`)，许可证：BSD-3-Clause
