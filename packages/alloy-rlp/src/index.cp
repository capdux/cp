// Source: crates.io/alloy-rlp@0.3.17 (https://github.com/alloy-rs/rlp, MIT OR Apache-2.0) | Upstream LOC: 1145 -> CP LOC: 1094 (95.5%)
// Fast Ethereum RLP (Recursive Length Prefix) encoder and decoder in pure CP.

export {
    RlpErrorKind,
    RlpError,
    RlpResult,
} from "./error.cp";

export {
    EMPTY_STRING_CODE,
    EMPTY_LIST_CODE,
    lengthOfLength,
    u64ToBeBytesTrimmed,
    u128ToBeBytesTrimmed,
    PayloadView,
    SliceCursor,
    Header,
} from "./header.cp";

export {
    RlpBuf,
    bytesEncodedLen,
    boolEncodedLen,
    u8EncodedLen,
    u16EncodedLen,
    u32EncodedLen,
    u64EncodedLen,
    usizeEncodedLen,
    u128EncodedLen,
    maxEncodedLenBytes,
    bytesListLength,
    u64ListLength,
    payloadLengthFromLength,
    encodeBytes,
    encodeU64,
    encodeU128,
    encodeBytesList,
} from "./encode.cp";

export {
    Rlp,
    staticLeftPad,
    decodeUint,
    decodeU8,
    decodeU16,
    decodeU32,
    decodeU64,
    decodeUsize,
    decodeU128,
    decodeNonZeroU64,
    decodeBool,
    decodeBytes,
    decodeStr,
    decodeFixedBytes,
    decodeIpv4,
    decodeIpv6,
    decodeAppendBytes,
    decodeAppendU64,
    decodeExactBytes,
    decodeExactU64,
    decodeExactU128,
    decodeExactBool,
} from "./decode.cp";
