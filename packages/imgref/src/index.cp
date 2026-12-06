// Source: crates.io/imgref@1.12.3 (https://github.com/kornelski/imgref, CC0-1.0 OR Apache-2.0) | Upstream LOC: 1432 -> CP LOC: 1922 (134.2%)
//
// In graphics code it's very common to pass `width` and `height` along with a buffer of pixels,
// all as separate arguments. This package provides lightweight 2D image structs (`Img`, `ImgRef`,
// `ImgRefMut`, `ImgVec`, `ImgCow`) that bundle dimensions and row `stride` with the pixel storage.
//
// Features:
// - Zero-copy sub-image slicing via `subImage` / `subImageMut` / `intoSubImageMut`
// - Row and pixel iterators (`RowsIter`, `RowsIterMut`, `PixelsIter`, `PixelsRefIter`, `PixelsIterMut`)
// - Padded row iterators (`RowsPaddedIter`, `RowsPaddedIterMut`)
// - In-place and copy-on-write contiguous buffer conversion (`toContiguousBuf`, `asContiguousBuf`, `intoContiguousBuf`)
// - Checked dimension & stride overflow protection (`computeValidMinLen`)
// - Stride-independent equality (`imgRefEql`, `imgVecEql`, ...) and deterministic hashing (`imgRefHash`, ...)

export {
    SizeHint,
    RowsIter,
    RowsIterMut,
    RowsPaddedIter,
    RowsPaddedIterMut,
    PixelsRefIter,
    PixelsIter,
    PixelsIterMut,
} from "./iter.cp";

export {
    MAX_DIMENSION,
    SubImageBounds,
    CowBuf,
    ContiguousBuf,
    OwnedContiguousBuf,
    Img,
    ImgRef,
    ImgRefMut,
    ImgVec,
    ImgCow,
    imgrefInvalidSize,
    computeValidMinLen,
    computeSubImageBounds,
} from "./img.cp";

export {
    indexFail,
    indexPixel,
    indexPixelU32,
    indexPixelMut,
    indexPixelU32Mut,
    indexRow,
    indexRowMut,
    getPixelChecked,
    getRowChecked,
    imgRefEql,
    imgRefMutEql,
    imgVecEql,
    imgVecEqlRef,
    imgRefEqlVec,
    imgRefMutEqlRef,
    imgRefEqlMut,
    ImgHasher,
    imgRefHash,
    imgRefMutHash,
    imgVecHash,
} from "./ops.cp";
