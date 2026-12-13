[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# y4m

> Version: `0.8.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

YUV4MPEG2 (.y4m) encoder and decoder — 1:1 port of crates.io/y4m

## Install & Import

```bash
cap add y4m
```

```cp
import { errorDescription } from "y4m";
```

## Core Exported API

- `export enum ParseError`
- `export class ByteReader`
- `export class VendorExtensionString`
- `export class Ratio`
- `export enum Colorspace`
- `export class PlaneSizes`
- `export class Limits`
- `export class Frame`
- `export class Decoder`
- `export class Encoder`
- `export class EncoderBuilder`
- `export fn errorDescription(e: Error): &[]u8;`
- `export fn parseBytes(buf: &[]u8): usize ! Error;`
- `export fn getPlaneSizes(width: usize, height: usize, colorspace: Colorspace): PlaneSizes;`
- `export fn decode(allocator: std.mem.Allocator, data: &[]u8): Decoder ! Error;`
- `export fn encode(allocator: std.mem.Allocator, width: usize, height: usize, framerate: Ratio): EncoderBuilder;`
