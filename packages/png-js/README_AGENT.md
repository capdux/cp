# png-js@3.0.0 (Agent Quickref)

> A PNG and APNG decoder in CP with chunk parsing, Adam7 interlacing, palette/transparency decoding, and RGBA compositing | License: MIT
> Import: `import { ... } from "png-js";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ColorSpace`

## Functions
- `export fn decodeBuffer(alloc: std.mem.Allocator, data: &[]u8): []u8 ! PngJsError;`
- `export fn readU32BE(buf: &[]u8, pos: usize): u32;`
- `export fn paethPredictor(a: u8, b: u8, c: u8): u8;`
- `export fn unfilterPass(alloc: std.mem.Allocator, raw: &[]u8, pos_ptr: &mut usize, pixels: []u8, width: u32, height: u32, bpp: usize, pixel_bitlength: u16, x0: u32, y0: u32, dx: u32, dy: u32, single_pass: bool): void ! PngJsError;`
