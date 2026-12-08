// Source: crates.io/sval_buffer@2.22.0 (https://github.com/sval-rs/sval, Apache-2.0 OR MIT) | Upstream LOC: 3948 -> CP LOC: 3191 (80.8%)
//
// Value and fragment buffering support for `sval` (`TextBuf`, `BinaryBuf`, `ValueBuf`,
// `BufferedValue`) with compact binary skip-list encoding and owned materialization.
// Ported 1:1 from crates.io/sval_buffer@2.22.0 to pure CP.

export {
    BufferErrorKind,
    BufferError,
} from "./error.cp";

export {
    FragmentStorageMode,
    TextBuf,
    BinaryBuf,
    TextCollector,
    BinaryCollector,
} from "./fragments.cp";

export {
    TAG_OWNED_BIT,
    TAG_BORROWED_BIT,
    TAG_KIND_MASK,
    PartKind,
    TagByte,
    MetaEntry,
    RawParts,
    makeRawPartsOwned,
    streamRawParts,
} from "./raw_encoding.cp";

export {
    OpenFrame,
    BufferingState,
    ValueBuf,
    BufferedValue,
} from "./value_buf.cp";

export {
    collectValue,
    collectTokenBuf,
    replayToTokenBuf,
    collectText,
    collectBinary,
    PartSpan,
    PartsCursor,
    inspectIsNull,
    inspectAsBool,
    inspectAsI64,
    inspectAsF64,
    inspectAsStr,
    inspectAsBinary,
    FixedByteBuf,
} from "./streaming.cp";

export {
    ValueBufWriter,
} from "./direct_api.cp";

export {
    RawStats,
    validateRawParts,
    bufferedValueEql,
    formatBufferedValue,
} from "./inspect.cp";
