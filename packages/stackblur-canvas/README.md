[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stackblur-canvas

> Version: `3.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast and almost Gaussian blur by Mario Klingemann

## Install & Import

```bash
cap add stackblur-canvas
```

```cp
import { clampU8Int } from "stackblur-canvas";
```

## Core Exported API

- `export error StackBlurError { InvalidDimensions, OutOfBounds }`
- `export class BlurStack`
- `export class ImageData`
- `export class ImageSource`
- `export class Canvas`
- `export fn clampU8Int(v: u64): u8;`
- `export fn clampU8Float(v: f64): u8;`
- `export fn normalizeRadius(radius: f64): usize?;`
- `export fn initBlurRing(stacks: &mut [512]BlurStack, div: usize);`
- `export fn processImage(img: ImageSource, canvas: &mut Canvas, radius: f64, blurAlphaChannel: bool, useOffset: bool, skipStyles: bool): !void;`
- `export fn processCanvasRGBA(canvas: &mut Canvas, topX: usize, topY: usize, width: usize, height: usize, radius: f64): !void;`
- `export fn processImageDataRGBA(imageData: &mut ImageData, topX: usize, topY: usize, width: usize, height: usize, radius: f64): &mut ImageData;`
- `export fn processCanvasRGB(canvas: &mut Canvas, topX: usize, topY: usize, width: usize, height: usize, radius: f64): !void;`
- `export fn processImageDataRGB(imageData: &mut ImageData, topX: usize, topY: usize, width: usize, height: usize, radius: f64): &mut ImageData;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`stackblur-canvas@3.0.1`) (https://github.com/flozz/StackBlur), License: MIT
