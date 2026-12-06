# avif-serialize@0.8.9 (Agent Quickref)

> Minimal writer for AVIF header structure (MPEG/HEIF/MIAF/ISO-BMFF) — 1:1 port of crates.io/avif-serialize | License: BSD-3-Clause
> Import: `import { ... } from "avif-serialize";` | Full types: `src/index.d.cp`

## Functions
- `export fn exifIlocItem(exif_id: u16, exif: &[]u8): IlocItem;`
- `export fn looksLikeHeifExifItem(exif: &[]u8): bool;`
- `export fn looksLikeTiffHeader(data: &[]u8): bool;`
- `export fn serialize(out: &mut []u8, color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifError;`
- `export fn serializeToVec(color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifVecResult;`
- `export fn emptyAvifFile(): AvifFile;`
