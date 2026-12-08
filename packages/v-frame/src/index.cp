// Source: crates.io/v_frame@0.7.0 (https://github.com/rust-av/v_frame, BSD-2-Clause) | Upstream LOC: 1669 -> CP LOC: 1350 (80.9%)
//
// Video frame data structures (`Frame<T>`, `FrameBuilder`, `Plane<T>`, `PlaneGeometry`,
// `AlignedData<T>`, `ChromaSubsampling`, and 8-bit/16-bit `Pixel` utilities) ported to pure CP.

export {
    ChromaSubsampling,
    ChromaDimensions,
    SubsampleRatio,
} from "./chroma.cp";

export {
    PixelError,
    isPixelType,
    assertPixelType,
    pixelByteWidth,
    isValidBitDepth,
    matchesBitDepth,
    bitDepthMax,
    bitDepthMidpoint,
    pixelToU16,
    pixelFromU8,
    pixelTryToU8,
    pixelTryFromU16,
    clampToBitDepth,
    pixelAbsDiff,
    pixelToLeBytes,
    pixelFromLeBytes,
    convertBitDepth,
} from "./pixel.cp";

export {
    DATA_ALIGNMENT,
    effectiveAlignment,
    AlignedData,
    PlaneGeometry,
    CopyError,
    CopyErrorDetail,
    SubsamplingError,
    MinMax,
    RowIter,
    RowIterMut,
    PixelIter,
    ByteDataIter,
    Plane,
} from "./plane/index.cp";

export {
    FrameError,
    describeFrameError,
    Frame,
    FrameBuilder,
} from "./frame/index.cp";
