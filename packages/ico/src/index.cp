// Source: crates.io/ico@0.6.0 (https://github.com/mdsteele/rust-ico, MIT) | Upstream LOC: 1304 -> CP LOC: 1205 (92.4%)
//
// A library for encoding and decoding ICO and CUR image files.
// Supports both BMP (1/4/8/16/24/32 bpp with AND alpha mask) and PNG (via `cap:png`) entries.

export { IcoError, ByteReader, ByteWriter } from "./errors.cp";
export { BmpDepth } from "./bmpdepth.cp";
export { ResourceType } from "./restype.cp";
export {
    Hotspot,
    Dimensions,
    Rgb,
    BmpEncodeResult,
    PngEncodeResult,
    ImageStats,
    IconImage,
} from "./image.cp";
export { IconDir, IconDirEntry } from "./icondir.cp";
