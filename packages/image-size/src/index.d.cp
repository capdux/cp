// Type definitions for CP

import { bytesEq } from "cap:bin";
import { ImageSizeError, ImageDim, ImageResult, View } from "./view.cp";
import { validateBmp, calcBmp, validateGif, calcGif, validatePng, calcPng, validateJpg, calcJpg, validateWebp, calcWebp, validatePsd, calcPsd, validateDds, calcDds, validateKtx, calcKtx, validateTga, calcTga, validateJ2c, calcJ2c, validateJp2, calcJp2, validateJxr, calcJxr } from "./formats_raster.cp";
import { validateIco, validateCur, calcIco, validateIcns, calcIcns, validatePnm, calcPnm, validateSvg, calcSvg, validateJxlStream, calcJxlStream, validateJxl, calcJxl } from "./formats_vector_multi.cp";
import { validateTiff, calcTiff, validateHeif, calcHeif } from "./formats_tiff_heif.cp";
export class ImageSizeOptions {
    disabled_types: &[]&[]u8,
}

export fn validateByName(name: &[]u8, view: View): bool;
export fn calculateByName(alloc: std.mem.Allocator, name: &[]u8, view: View): ImageResult ! ImageSizeError;
export fn detector(input: &[]u8): (&[]u8)?;
export fn isDisabled(disabled: &[]&[]u8, name: &[]u8): bool;
export fn imageSizeWithOptions(alloc: std.mem.Allocator, input: &[]u8, opts: ImageSizeOptions): ImageResult ! ImageSizeError;
export fn imageSize(alloc: std.mem.Allocator, input: &[]u8): ImageResult ! ImageSizeError;
