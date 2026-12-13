[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# image-size

> Version: `2.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Zero-decode image dimension detector for PNG, JPEG, GIF, WebP, BMP, TIFF, BigTIFF, SVG, ICO, CUR, ICNS, PSD, DDS, KTX, PNM, TGA, JP2, J2C, JXR, JXL, HEIF/AVIF. (npm image-size 1:1 port in pure CP)

## Install & Import

```bash
cap add image-size
```

```cp
import { validateByName } from "image-size";
```

## Core Exported API

- `export class ImageSizeOptions`
- `export fn validateByName(name: &[]u8, view: View): bool;`
- `export fn calculateByName(alloc: std.mem.Allocator, name: &[]u8, view: View): ImageResult ! ImageSizeError;`
- `export fn detector(input: &[]u8): (&[]u8)?;`
- `export fn isDisabled(disabled: &[]&[]u8, name: &[]u8): bool;`
- `export fn imageSizeWithOptions(alloc: std.mem.Allocator, input: &[]u8, opts: ImageSizeOptions): ImageResult ! ImageSizeError;`
- `export fn imageSize(alloc: std.mem.Allocator, input: &[]u8): ImageResult ! ImageSizeError;`
