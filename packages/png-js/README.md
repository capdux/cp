[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# png-js

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A PNG and APNG decoder in CP with chunk parsing, Adam7 interlacing, palette/transparency decoding, and RGBA compositing

## Install & Import

```bash
cap add png-js
```

```cp
import { decodeBuffer } from "png-js";
```

## Core Exported API

- `export error PngJsError { InvalidSignature, CorruptPng, InvalidChunkCrc, InvalidHeader, InvalidFilter, DecompressionFailed, UnsupportedColorType, NoAnimation, FrameOutOfRange, OutOfMemory }`
- `export enum ColorSpace`
- `export class TextEntry`
- `export class RgbKey`
- `export class Transparency`
- `export class ApngFrame`
- `export class Animation`
- `export class ImageSurface`
- `export class ParseOptions`
- `export class PNG`
- `export fn decodeBuffer(alloc: std.mem.Allocator, data: &[]u8): []u8 ! PngJsError;`
- `export fn readU32BE(buf: &[]u8, pos: usize): u32;`
- `export fn paethPredictor(a: u8, b: u8, c: u8): u8;`
- `export fn unfilterPass(alloc: std.mem.Allocator, raw: &[]u8, pos_ptr: &mut usize, pixels: []u8, width: u32, height: u32, bpp: usize, pixel_bitlength: u16, x0: u32, y0: u32, dx: u32, dy: u32, single_pass: bool): void ! PngJsError;`
