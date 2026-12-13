[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# loop9

> Version: `0.1.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tiny helper function to visit every pixel in an image together with its 8 neighboring pixels, duplicating pixels on the edges

## Install & Import

```bash
cap add loop9
```

```cp
import { saturatingSub } from "loop9";
```

## Core Exported API

- `export class Triple`
- `export fn saturatingSub(a: usize, b: usize): usize;`
- `export fn minUsize(a: usize, b: usize): usize;`
- `export fn getRowSlice(comptime Pixel: type, data: &[]Pixel, start: usize, end: usize): (&[]Pixel)?;`
- `export fn loop9Img(comptime Pixel: type, img: ImgRef<Pixel>, cb: (usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);`
- `export fn loop9(comptime Pixel: type, img: ImgRef<Pixel>, left: usize, top: usize, width: usize, height: usize, cb: (usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);`
- `export fn loop9ImgCtx(comptime Pixel: type, comptime Ctx: type, img: ImgRef<Pixel>, ctx: &mut Ctx, cb: (&mut Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);`
- `export fn loop9Ctx(comptime Pixel: type, comptime Ctx: type, img: ImgRef<Pixel>, left: usize, top: usize, width: usize, height: usize, ctx: &mut Ctx, cb: (&mut Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);`
