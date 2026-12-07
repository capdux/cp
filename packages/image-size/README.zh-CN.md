[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# image-size

> 版本：`2.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Zero-decode image dimension detector for PNG, JPEG, GIF, WebP, BMP, TIFF, BigTIFF, SVG, ICO, CUR, ICNS, PSD, DDS, KTX, PNM, TGA, JP2, J2C, JXR, JXL, HEIF/AVIF. (npm image-size 1:1 port in pure CP)

## 安装与导入

```bash
cap add image-size
```

```cp
import { validateByName } from "image-size";
```

## 核心导出 API

- `export fn validateByName(name: &[]u8, view: View): bool;`
- `export fn calculateByName(alloc: std.mem.Allocator, name: &[]u8, view: View): ImageResult ! ImageSizeError;`
- `export fn detector(input: &[]u8): (&[]u8)?;`
- `export fn isDisabled(disabled: &[]&[]u8, name: &[]u8): bool;`
- `export fn imageSizeWithOptions(alloc: std.mem.Allocator, input: &[]u8, opts: ImageSizeOptions): ImageResult ! ImageSizeError;`
- `export fn imageSize(alloc: std.mem.Allocator, input: &[]u8): ImageResult ! ImageSizeError;`
