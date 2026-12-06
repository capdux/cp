// Source: crates.io/gix-hash@0.29.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1772 -> CP LOC: 1575 (88.9%)
//
// Borrowed and owned git hash digests (`Oid`, `ObjectId`, `Kind`, `Prefix`,
// `ChangeId`, `Hasher`, `io`) used to identify Git objects.
//
// 1:1 port of `crates.io/gix-hash@0.29.0`.

export {
    SIZE_OF_SHA1_DIGEST,
    SIZE_OF_SHA1_HEX_DIGEST,
    SIZE_OF_SHA256_DIGEST,
    SIZE_OF_SHA256_HEX_DIGEST,
    HEX_ALPHABET,
    REVERSE_HEX_ALPHABET,
    EMPTY_BLOB_SHA1,
    EMPTY_TREE_SHA1,
    EMPTY_BLOB_SHA256,
    EMPTY_TREE_SHA256,
    NULL_SHA1_BYTES,
    NULL_SHA256_BYTES,
    HashErrorKind,
    Ordering,
    Kind,
    compareBytes,
    hashDigestBytes,
    hexCharToNibble,
    hexEncode,
    hexDecode,
    reverseHexToHex,
    encodeReverseHex,
} from "./kind.cp";

export {
    HexDisplay,
    Oid,
    oid,
} from "./oid.cp";

export {
    DecodeObjectIdResult,
    ObjectId,
} from "./objectId.cp";

export {
    DecodeChangeIdResult,
    ReverseHexDisplay,
    ChangeId,
} from "./changeId.cp";

export {
    PREFIX_MIN_HEX_LEN,
    PrefixResult,
    Prefix,
} from "./prefix.cp";

export {
    Hasher,
    hasher,
} from "./hasher.cp";

export {
    HashProgress,
    IoHashResult,
    bytes,
    bytesWithHasher,
    HashWriter,
} from "./io.cp";
