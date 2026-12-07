// Source: crates.io/fax@0.3.0 (https://github.com/pdf-rs/fax, MIT) | Upstream LOC: 2652 -> CP LOC: 2528 (95.3%)

//! # fax
//!
//! Pure CP 1:1 port of `crates.io/fax@0.3.0` — CCITT Group 3 (T.4) and
//! Group 4 (T.6) bi-level fax encoder, decoder, Huffman lookup tables, and
//! TIFF container wrapper.

export {
    Color,
    Bits,
    Mode,
    EDFB_HALF,
    EOL,
    VecWriter,
    ByteReader,
    SliceBits,
    Transitions,
    sliceReader,
    sliceBits,
} from "./types.cp";

export {
    RunPair,
    ModeEntry,
    RunCodeEntry,
    ModeCodeEntry,
    RunLeaf,
    RunPrefixEntry,
    MODE_ENTRIES,
    BLACK_ENTRIES,
    WHITE_ENTRIES,
    modeDecode,
    modeEncode,
    blackDecode,
    blackEncode,
    whiteDecode,
    whiteEncode,
} from "./bitmaps.cp";

export {
    PelIter,
    pels,
    DecodeStatus,
    Line,
    Group3Decoder,
    decodeG3Lines,
    Group4Decoder,
    decodeG4Lines,
} from "./decoder.cp";

export {
    Encoder,
    encodeColor,
} from "./encoder.cp";

export {
    wrapTiff,
} from "./tiff.cp";
