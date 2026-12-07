# y4m@0.8.0 (Agent Quickref)

> YUV4MPEG2 (.y4m) encoder and decoder — 1:1 port of crates.io/y4m | License: MIT
> Import: `import { ... } from "y4m";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ParseError`
- `export enum Colorspace`

## Functions
- `export fn errorDescription(e: Error): &[]u8;`
- `export fn parseBytes(buf: &[]u8): usize ! Error;`
- `export fn getPlaneSizes(width: usize, height: usize, colorspace: Colorspace): PlaneSizes;`
- `export fn decode(allocator: std.mem.Allocator, data: &[]u8): Decoder ! Error;`
- `export fn encode(allocator: std.mem.Allocator, width: usize, height: usize, framerate: Ratio): EncoderBuilder;`
