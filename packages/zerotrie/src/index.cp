// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// @cap/zerotrie — Zero-copy compact prefix trie for byte and ASCII strings.
// 1:1 parity port of Rust `zerotrie 0.2.4` (`lib.rs`) + backward-compatible legacy wrappers.

// ============================================================================
// Official Rust `zerotrie` Public API Re-exports (`lib.rs`)
// ============================================================================

export {
    DisplayMessage,
    TrieError,
    ZeroTrieBuildError,
    PhfMode,
    AsciiMode,
    CapacityMode,
    CaseSensitivity,
    ZeroTrieBuilderOptions,
    FLAGS_SIMPLE_ASCII,
    FLAGS_PERFECT_HASH,
    FLAGS_EXTENDED_CAPACITY,
    FLAGS_ASCII_IGNORE_CASE,
    ZeroTrieWithOptions,
    ByteSliceSplit,
    ByteSplitFirst,
    MaybeSplitAt,
    DebugUnwrapOrUsize,
    debugSplitAt,
    splitAtChecked,
    splitFirstByte,
    debugSubslice,
    debugUnwrapUsize,
    debugUnwrapByte,
    debugGetByteOr,
    getByteChecked,
    MAX_USIZE_LEN_AS_DIGITS,
    FmtIntBuffer,
    constFmtInt,
    isAsciiByte,
    isAsciiAlphabetic,
    toAsciiLowercase,
    eqIgnoreAsciiCase,
    isAllAsciiBytes,
    bytesEqual,
    cmpBytesLex,
    cmpBytesIgnoreAsciiCase,
    binarySearchByte,
    binarySearchByteIgnoreCase,
    leadingZerosUsize,
    computeOffsetWidth,
} from "./error.cp";

export {
    MAX_VARINT_LENGTH,
    VARINT_META2_VALUE_MASK,
    VARINT_META2_EXTENDER_BIT,
    VARINT_META2_LATENT,
    VARINT_META3_VALUE_MASK,
    VARINT_META3_EXTENDER_BIT,
    VARINT_META3_LATENT,
    VARINT_TRAIL_VALUE_MASK,
    VARINT_TRAIL_EXTENDER_BIT,
    VarintReadResult,
    VarintBuffer,
    VarintCodec,
    Meta2VarintCodec,
    Meta3VarintCodec,
    readVarintMeta2,
    readVarintMeta3,
    readVarintMeta2At,
    readVarintMeta3At,
    writeVarintMeta2,
    writeVarintMeta3,
    writeVarintReference,
    encodedLenMeta2,
    encodedLenMeta3,
    latentValueMeta2,
    latentValueMeta3,
    VarintFrontPopper,
    tryReadVarintMeta3FromSlice,
} from "./varint.cp";

export {
    P_FAST_MAX,
    Q_FAST_MAX,
    P_REAL_MAX,
    Q_REAL_MAX,
    MAX_L2_SEARCH_MISSES,
    MAX_PHF_BYTES,
    f1,
    f2,
    PhfDiagnostics,
    PhfCheckErrorKind,
    PhfCheckError,
    ByteHashMap,
    PerfectByteHashMap,
    PhfFindResult,
    findPhf,
    PerfectByteHashMapFixed,
    PerfectByteHashMapCacheOwned,
} from "./byte_phf.cp";

export {
    AsciiProbeResult,
    NodeType,
    byteType,
    getBranch,
    getBranchW0,
    getParameterized,
    getSimpleAscii,
    getAsciiIgnoreCase,
    getPerfectHash,
    getExtendedCapacity,
    StepResult,
    ProbeStepResult,
    TakeValueResult,
    stepParameterized,
    probeParameterized,
    takeValue,
    ZeroTrieEntry,
    TrieIterator,
    ZeroTrieIterator,
    ZeroTrieStringIterator,
    getIterPhf,
    getIterAscii,
} from "./reader.cp";

export {
    CursorWriteError,
    CursorPrefixMatch,
    NormalizedLookupResult,
    CursorWrite,
    ZeroTrieSimpleAsciiCursor,
    ZeroAsciiIgnoreCaseTrieCursor,
    ZeroTrieCursor,
} from "./cursor.cp";

export {
    BranchMeta,
    KeyValuePair,
    isLessThanBytes,
    prefixEqOrPanic,
    ByteSliceWithIndices,
    CONST_BUILDER_CAPACITY,
    CONST_LENGTHS_STACK_CAPACITY,
    ConstByteSlice,
    ConstBranchMetaArray,
    ConstByteArray256,
    ConstByteArrayBuilder,
    constForEachSum,
    ConstLengthsStack,
    ConstBuildResult,
    ZeroTrieBuilderConst,
    TrieBuilderStore,
    ByteRingDeque,
    NonConstLengthsStack,
    cmpKeysValues,
    sortKeyValuePairs,
    NonConstBuildResult,
    ZeroTrieBuilder,
    LiteMap,
    DENSE_SENTINEL,
    ZeroAsciiDenseSparse2dTrieBorrowed,
    ZeroAsciiDenseSparse2dTrieOwned,
    Dense2dEntry,
    findDenseRowWindow,
    containsDelimiter,
} from "./builder.cp";

export {
    ZeroTrieLike,
    VarUleValidatable,
    ZeroFromBytes,
    SimpleAsciiBuildResult,
    IgnoreCaseBuildResult,
    PerfectHashBuildResult,
    ExtendedCapacityBuildResult,
    ZeroTrieBuildResult,
    ZeroTrieSimpleAscii,
    ZeroTrieSimpleAsciiOwned,
    ZeroAsciiIgnoreCaseTrie,
    ZeroAsciiIgnoreCaseTrieOwned,
    ZeroTriePerfectHash,
    ZeroTriePerfectHashOwned,
    ZeroTrieExtendedCapacity,
    ZeroTrieExtendedCapacityOwned,
    ZeroTrieFlavor,
    ZeroTrieFlavorTag,
    ZeroTrie,
    ZeroTrieOwned,
    SerdeByteStrOwned,
    validateSerdeSubtypeTag,
} from "./zerotrie.cp";

// ============================================================================
// Backward-Compatible Legacy Thin Wrappers (`TrieNode`, `PrefixMatch`, `LegacyZeroTrie`)
// ============================================================================

/// Legacy left-child right-sibling trie node retained for backward compatibility.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TrieNode {
    /// Edge byte value.
    pub ch: u8,
    /// Whether this node terminates a stored key.
    pub has_value: bool,
    /// Stored 32-bit value.
    pub value: u32,
    /// Index of first child node, or `-1` if none.
    pub first_child: i32,
    /// Index of next sibling node, or `-1` if none.
    pub next_sibling: i32,

    /// Creates an empty `TrieNode`.
    pub static fn empty(): TrieNode {
        return TrieNode {
            ch: 0,
            has_value: false,
            value: 0,
            first_child: -1,
            next_sibling: -1,
        };
    }
}

/// Legacy longest-prefix match result retained for backward compatibility.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixMatch {
    /// Byte length of the longest matched prefix.
    pub matched_len: usize,
    /// Stored value at the matched prefix.
    pub value: u32,
    /// `true` if a match was found.
    pub found: bool,
}

/// Legacy child lookup helper over a flat `TrieNode` slice.
pub fn findChild(nodes: []const TrieNode, parent: usize, ch: u8): i32 {
    let cur: i32 = nodes[parent].first_child;
    while (cur >= 0) {
        let idx: usize = cur as usize;
        if (nodes[idx].ch == ch) {
            return cur;
        }
        cur = nodes[idx].next_sibling;
    }
    return -1;
}

/// Legacy arena-backed mutable prefix trie wrapper retained for backward compatibility.
/// New code should use `ZeroTrie`, `ZeroTrieSimpleAscii`, or `ZeroTriePerfectHash`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LegacyZeroTrie {
    /// Number of allocated nodes in the caller's `TrieNode` slice.
    pub node_count: usize,
    /// Number of distinct keys stored.
    pub key_count: usize,

    /// Creates an uninitialized `LegacyZeroTrie`.
    pub static fn new(): LegacyZeroTrie {
        return LegacyZeroTrie { node_count: 0, key_count: 0 };
    }

    /// Initializes the root node in `nodes`.
    pub fn init(*_, nodes: []TrieNode): bool {
        if (nodes.len == 0) {
            _.node_count = 0;
            _.key_count = 0;
            return false;
        }
        nodes[0] = TrieNode.empty();
        _.node_count = 1;
        _.key_count = 0;
        return true;
    }

    /// Looks up `key` in `nodes`, returning its value or `-1` if not found.
    pub fn get(nodes: []const TrieNode, key: string): i64 {
        if (_.node_count == 0 || nodes.len == 0) {
            return -1;
        }
        let cur: usize = 0;
        let i: usize = 0;
        while (i < key.len) {
            let child: i32 = findChild(nodes, cur, key[i]);
            if (child < 0) {
                return -1;
            }
            cur = child as usize;
            i = i + 1;
        }
        if (!nodes[cur].has_value) {
            return -1;
        }
        return nodes[cur].value as i64;
    }
}
