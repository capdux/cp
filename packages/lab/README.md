[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lab

> Version: `0.11.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tools for converting RGB colors to CIE L*a*b* and LCh color spaces with portable 8-lane SIMD acceleration

## Install & Import

```bash
cap add lab
```

```cp
import { approxRelativeF32 } from "lab";
```

## Core Exported API

- `export class Lab`
- `export class LCh`
- `export fn approxRelativeF32(a: f32, b: f32, eps: f32, max_relative: f32): bool;`
- `export fn mul3(a0: f32, a1: f32, a2: f32, b0: f32, b1: f32, b2: f32): f32;`
- `export fn rgbToLab(r: u8, g: u8, b: u8): Lab;`
- `export fn rgbToXyz(r: u8, g: u8, b: u8): [3]f32;`
- `export fn rgbToXyzNormalized(rgb: [3]f32): [3]f32;`
- `export fn rgbToXyzMap(c: f32): f32;`
- `export fn rgbToXyzInner(r_in: f32, g_in: f32, b_in: f32): [3]f32;`
- `export fn xyzToLabMap(c: f32): f32;`
- `export fn xyzToLab(xyz: [3]f32): Lab;`
- `export fn labToXyz(lab: Lab): [3]f32;`
- `export fn xyzToRgbMap(c: f32): f32;`
- `export fn xyzToRgbNormalized(xyz: [3]f32): [3]f32;`
- `export fn xyzToRgb(xyz: [3]f32): [3]u8;`
- `export fn rgbsToLabs(allocator: std.mem.Allocator, rgbs: &[][3]u8): ![]Lab;`
- `export fn rgbBytesToLabs(allocator: std.mem.Allocator, bytes: &[]u8): ![]Lab;`
- `export fn labsToRgbs(allocator: std.mem.Allocator, labs: &[]Lab): ![][3]u8;`
- `export fn labsToRgbBytes(allocator: std.mem.Allocator, labs: &[]Lab): ![]u8;`
- `export fn scalarRgbsToLabs(allocator: std.mem.Allocator, rgbs: &[][3]u8): ![]Lab;`
- `export fn scalarRgbBytesToLabs(allocator: std.mem.Allocator, bytes: &[]u8): ![]Lab;`
- `export fn scalarLabsToRgbs(allocator: std.mem.Allocator, labs: &[]Lab): ![][3]u8;`
- `export fn scalarLabsToRgbBytes(allocator: std.mem.Allocator, labs: &[]Lab): ![]u8;`
- `export fn rgbaBytesToLabs(allocator: std.mem.Allocator, bytes: &[]u8): ![]Lab;`
- `export fn labsToRgbaBytes(allocator: std.mem.Allocator, labs: &[]Lab, alpha: u8): ![]u8;`
- `export fn rgbsToLchs(allocator: std.mem.Allocator, rgbs: &[][3]u8): ![]LCh;`
- `export fn lchsToRgbs(allocator: std.mem.Allocator, lchs: &[]LCh): ![][3]u8;`
- `export fn labsToLchs(allocator: std.mem.Allocator, labs: &[]Lab): ![]LCh;`
- `export fn lchsToLabs(allocator: std.mem.Allocator, lchs: &[]LCh): ![]Lab;`
