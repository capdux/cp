# image-size@2.3.0 (Agent Quickref)

> Zero-decode image dimension detector for PNG, JPEG, GIF, WebP, BMP, TIFF, BigTIFF, SVG, ICO, CUR, ICNS, PSD, DDS, KTX, PNM, TGA, JP2, J2C, JXR, JXL, HEIF/AVIF. (npm image-size 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "image-size";` | Full types: `src/index.d.cp`

## Functions
- `export fn validateByName(name: &[]u8, view: View): bool;`
- `export fn calculateByName(alloc: std.mem.Allocator, name: &[]u8, view: View): ImageResult ! ImageSizeError;`
- `export fn detector(input: &[]u8): (&[]u8)?;`
- `export fn isDisabled(disabled: &[]&[]u8, name: &[]u8): bool;`
- `export fn imageSizeWithOptions(alloc: std.mem.Allocator, input: &[]u8, opts: ImageSizeOptions): ImageResult ! ImageSizeError;`
- `export fn imageSize(alloc: std.mem.Allocator, input: &[]u8): ImageResult ! ImageSizeError;`
