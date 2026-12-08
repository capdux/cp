// Source: crates.io/ravif@0.13.0 (https://github.com/kornelski/cavif-rs, BSD-3-Clause) | Upstream LOC: 1065 -> CP LOC: 1194 (112.1%)
//
// High-level AVIF image encoder with dirty-alpha cleaning, YCbCr/GBR color conversion,
// SpeedTweaks preset tuning, AV1 OBU framing, and ISO-BMFF muxing via `avif-serialize`.

export { Img, ImgRef, ImgVec } from "imgref";

export {
    EncodingErrorDetail,
    ErrorKind,
    RavifError,
} from "./error.cp";

export {
    RGB8,
    RGBA8,
    MinMax,
    WeighedPixel,
    weighedPixel,
    clampU8,
    premultipliedMinmax,
    bleedOpaqueColor,
    blurTransparentPixels,
    blurredDirtyAlpha,
} from "./dirtyalpha.cp";

export {
    ColorModel,
    ColorSpace,
    AlphaColorMode,
    BitDepth,
    PixelRange,
    MatrixCoefficients,
    ChromaSampling,
    BlockSize,
    SGRComplexityLevel,
    PredictionModesSetting,
    PartitionRange,
    SpeedSettings,
    BlockRangeU8,
    SpeedTweaks,
    EncodedImage,
    EncodeResult,
    Av1EncodeConfig,
    toTen,
    BT601,
    REC709,
    qualityToQuantizer,
    YCbCrF32,
    rgbToYcbcr,
    rgbTo8BitYcbcr,
    rgbTo10BitYcbcr,
    rgbTo8BitGbr,
    rgbTo10BitGbr,
    Encoder,
} from "./av1encoder.cp";
