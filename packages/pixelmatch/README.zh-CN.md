[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pixelmatch

> 版本：`8.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The smallest, simplest and fastest pixel-level image comparison library

## 安装与导入

```bash
cap add pixelmatch
```

```cp
import { ensureTables } from "pixelmatch";
```

## 核心导出 API

- `export fn ensureTables();`
- `export fn pixelmatch(allocator: std.mem.Allocator, img1: &[]u8, img2: &[]u8, output: ([]u8)?, width: usize, height: usize, options: Options): usize ! PixelmatchError;`
- `export fn maxWindowDiff(allocator: std.mem.Allocator, mask: &[]u8, width: usize, height: usize, window_size: usize, first_diff_y: usize, last_diff_y: usize): !usize;`
- `export fn readU32(img: &[]u8, pos: usize): u32;`
- `export fn antialiased(img: &[]u8, x1: usize, y1: usize, width: usize, height: usize, a_img: &[]u8, b_img: &[]u8): bool;`
- `export fn hasManySiblings(img: &[]u8, x1: usize, y1: usize, width: usize, height: usize): bool;`
- `export fn linLUT(x: f64): f64;`
- `export fn cbrtLUT(x: f64): f64;`
- `export fn colorDelta(img1: &[]u8, img2: &[]u8, k: usize, checkerboard: bool, max_delta: f64): i8;`
- `export fn colorDeltaOpaque(r1: u8, g1: u8, b1: u8, r2: u8, g2: u8, b2: u8, max_delta: f64): i8;`
- `export fn colorDeltaTransparent(r1_u: u8, g1_u: u8, b1_u: u8, a1_u: u8, r2_u: u8, g2_u: u8, b2_u: u8, a2_u: u8, k: usize, checkerboard: bool, max_delta: f64): i8;`
- `export fn oklabHyabDelta(dLr: f64, dl: f64, dm: f64, ds: f64, max_delta: f64): i8;`
- `export fn lightness(l: f64, m: f64, s: f64): f64;`
- `export fn brightnessDelta(img: &[]u8, m: usize, r1_u: u8, g1_u: u8, b1_u: u8, a1_u: u8): f64;`
- `export fn drawPixel(output: []u8, pos: usize, r: u8, g: u8, b: u8);`
- `export fn drawGrayPixel(output: []u8, i: usize, img: &[]u8, alpha: f64);`
