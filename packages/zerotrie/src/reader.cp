// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Internal layout reader, stepwise traversal primitives, and DFS iterator for `ZeroTrie`.
// Mirrors Rust `zerotrie-0.2.4/src/reader.rs`.
//
// Node header encoding (top bits of lead byte):
// 1. ASCII  (`0xxxxxxx`): literal 7-bit ASCII byte, no varint.
// 2. Value  (`100xxxxx`): 3-bit metadata varint storing the associated `usize` value.
// 3. Span   (`101xxxxx`): 3-bit metadata varint storing length of raw non-ASCII span.
// 4. Branch (`11xxxxxx`): 2-bit metadata varint encoding `(w << 8) | (n & 0xFF)`.

const FEATURE_ALLOC: bool = true;
import {
    AsciiMode,
    CapacityMode,
    CaseSensitivity,
    PhfMode,
    ZeroTrieBuilderOptions,
    binarySearchByte,
    binarySearchByteIgnoreCase,
    bytesEqual,
    debugGetByteOr,
    debugSplitAt,
    debugSubslice,
    eqIgnoreAsciiCase,
    getByteChecked,
    splitAtChecked,
    splitFirstByte,
} from "./error.cp";
import { PerfectByteHashMap } from "./byte_phf.cp";
import { readVarintMeta2, readVarintMeta3 } from "./varint.cp";

/// Information about a probed edge during stepwise cursor traversal.
///
/// Mirrors Rust `zerotrie::cursor::AsciiProbeResult`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AsciiProbeResult {
    /// The character's byte value between this node and its parent.
    pub byte: u8,
    /// The number of siblings of this node, *including itself*.
    /// Note: `0` represents `256` siblings when cast to `u8`.
    pub total_siblings: u8,

    /// Returns the true sibling count as `usize` (mapping `0` to `256`).
    pub fn totalSiblingsUsize(): usize {
        if (_.total_siblings == 0) {
            return 256;
        }
        return _.total_siblings as usize;
    }
}

/// The node type encoded in the top bits of a `ZeroTrie` lead byte.
///
/// Mirrors Rust `zerotrie::reader::NodeType`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NodeType {
    /// An ASCII node (`0xxxxxxx`). Contains a single literal ASCII byte and no varint.
    Ascii,
    /// A span node (`101xxxxx`). Contains a 3-bit metadata varint indicating span length.
    Span,
    /// A value node (`100xxxxx`). Contains a 3-bit metadata varint representing the value.
    Value,
    /// A branch node (`11xxxxxx`). Contains a 2-bit metadata varint of `(w << 8) | (n & 0xFF)`.
    Branch,

    /// Returns the single-letter debug tag (`"a"`, `"s"`, `"v"`, `"m"`),
    /// matching Rust `impl Debug for NodeType`.
    pub fn debugTag(): string {
        match (_) {
            NodeType.Ascii => {
                return "a";
            }
            NodeType.Span => {
                return "s";
            }
            NodeType.Value => {
                return "v";
            }
            NodeType.Branch => {
                return "m";
            }
        }
    }

    /// Returns `true` if this node is an ASCII literal node.
    pub fn isAscii(): bool {
        return _ == NodeType.Ascii;
    }

    /// Returns `true` if this node is a binary span node.
    pub fn isSpan(): bool {
        return _ == NodeType.Span;
    }

    /// Returns `true` if this node is a value node.
    pub fn isValue(): bool {
        return _ == NodeType.Value;
    }

    /// Returns `true` if this node is a branch node.
    pub fn isBranch(): bool {
        return _ == NodeType.Branch;
    }
}

/// Classifies a `ZeroTrie` lead byte into its `NodeType`.
///
/// Mirrors Rust `zerotrie::reader::byte_type`.
pub fn byteType(b: u8): NodeType {
    let top: u8 = b & 0b11100000;
    if (top == 0b10000000) {
        return NodeType.Value;
    }
    if (top == 0b10100000) {
        return NodeType.Span;
    }
    if (top == 0b11000000 || top == 0b11100000) {
        return NodeType.Branch;
    }
    return NodeType.Ascii;
}

/// Given a slice starting with an offset table, returns the sub-trie for branch index `i`.
///
/// Arguments:
/// - `trie_in`: trie slice pointing at the offset table (after branch head & search table)
/// - `i`: desired index within the offset table (`0..n`)
/// - `n`: number of edges in the branch (`1..=256`)
/// - `w_in`: byte width of each offset entry minus one (`0`, `1`, `2`, `3`, ...)
///
/// Mirrors Rust `zerotrie::reader::get_branch`.
pub fn getBranch(trie_in: []const u8, i: usize, n: usize, w_in: usize): []const u8 {
    let offset: usize = 0;
    let w: usize = w_in;
    let p: usize = 0;
    let q: usize = 0;
    while (true) {
        let rem = debugSubslice(trie_in, offset, trie_in.len);
        let split = debugSplitAt(rem, n - 1);
        let indices: []const u8 = split.left;
        offset = offset + split.left.len;
        let p_byte: usize = if (i == 0) {
            0
        } else {
            debugGetByteOr(indices, i - 1, 0) as usize
        };
        p = (p << 8) + p_byte;
        let q_opt: u8? = getByteChecked(indices, i);
        if (x := q_opt) {
            q = (q << 8) + (x as usize);
        } else {
            q = trie_in.len - offset;
        }
        if (w == 0) {
            break;
        }
        w = w - 1;
    }
    return debugSubslice(trie_in, offset + p, offset + q);
}

/// Fast-path version of `getBranch` specialized for `w == 0`.
///
/// Mirrors Rust `zerotrie::reader::get_branch_w0`.
pub fn getBranchW0(trie_in: []const u8, i: usize, n: usize): []const u8 {
    let split = debugSplitAt(trie_in, n - 1);
    let indices: []const u8 = split.left;
    let offset: usize = split.left.len;
    let p: usize = if (i == 0) {
        0
    } else {
        debugGetByteOr(indices, i - 1, 0) as usize
    };
    let q_opt: u8? = getByteChecked(indices, i);
    let q: usize = if (x := q_opt) {
        x as usize
    } else {
        trie_in.len - offset
    };
    return debugSubslice(trie_in, offset + p, offset + q);
}

/// Core parameterized lookup over a `ZeroTrie` byte buffer.
///
/// Supports all four `ZeroTrie` flavors (`SimpleAscii`, `AsciiIgnoreCase`,
/// `PerfectHash`, `ExtendedCapacity`) via `options`.
///
/// Mirrors Rust `zerotrie::reader::get_parameterized`.
pub fn getParameterized(options: ZeroTrieBuilderOptions, trie_in: []const u8, key_in: []const u8): usize? {
    let trie: []const u8 = trie_in;
    let key: []const u8 = key_in;
    while (true) {
        let head = splitFirstByte(trie);
        if (!head.ok) {
            return null;
        }
        let b: u8 = head.first;
        trie = head.rest;
        let bt: NodeType = byteType(b);
        let x: usize = 0;

        if (bt == NodeType.Span) {
            if (options.ascii_mode == AsciiMode.BinarySpans) {
                let vr = readVarintMeta3(b, trie);
                x = vr.value;
                trie = vr.remainder;
            } else {
                return null;
            }
        } else if (bt == NodeType.Value) {
            let vr = readVarintMeta3(b, trie);
            x = vr.value;
            trie = vr.remainder;
        } else if (bt == NodeType.Branch) {
            let vr = readVarintMeta2(b, trie);
            x = vr.value;
            trie = vr.remainder;
        }

        let key_head = splitFirstByte(key);
        if (key_head.ok) {
            let c: u8 = key_head.first;
            let temp: []const u8 = key_head.rest;

            if (bt == NodeType.Ascii) {
                let is_match: bool = if (options.case_sensitivity == CaseSensitivity.IgnoreCase) {
                    eqIgnoreAsciiCase(b, c)
                } else {
                    b == c
                };
                if (is_match) {
                    key = temp;
                    continue;
                } else {
                    return null;
                }
            }

            if (bt == NodeType.Value) {
                // Value node, but not at end of input key: skip it
                continue;
            }

            if (options.ascii_mode == AsciiMode.BinarySpans && bt == NodeType.Span) {
                let trie_split = debugSplitAt(trie, x);
                let trie_span: []const u8 = trie_split.left;
                trie = trie_split.right;
                let key_split_opt = splitAtChecked(key, x);
                if (key_split := key_split_opt) {
                    if (bytesEqual(trie_span, key_split.left)) {
                        key = key_split.right;
                        continue;
                    }
                }
                return null;
            }

            // Branch node
            let branch_n: usize = if (x >= 256) { x & 0xFF } else { x };
            let raw_w: usize = if (x >= 256) { x >> 8 } else { 0 };
            let w: usize = if (options.capacity_mode == CapacityMode.Extended) {
                raw_w
            } else {
                raw_w & 0x3
            };
            let edge_count: usize = if (branch_n == 0) { 256 } else { branch_n };
            let matched_idx: usize = 0;

            if (options.phf_mode == PhfMode.BinaryOnly || edge_count < 16) {
                let search_split = debugSplitAt(trie, edge_count);
                let search: []const u8 = search_split.left;
                trie = search_split.right;
                let bsearch_res: usize? = if (options.case_sensitivity == CaseSensitivity.IgnoreCase) {
                    binarySearchByteIgnoreCase(search, c)
                } else {
                    binarySearchByte(search, c)
                };
                if (idx := bsearch_res) {
                    matched_idx = idx;
                } else {
                    return null;
                }
            } else {
                let phf_split = debugSplitAt(trie, edge_count * 2 + 1);
                let search: []const u8 = phf_split.left;
                trie = phf_split.right;
                let phf_res: usize? = PerfectByteHashMap.fromStore(search).get(c);
                if (idx := phf_res) {
                    matched_idx = idx;
                } else {
                    return null;
                }
            }

            trie = if (w == 0) {
                getBranchW0(trie, matched_idx, edge_count)
            } else {
                getBranch(trie, matched_idx, edge_count, w)
            };
            key = temp;
            continue;
        } else {
            if (bt == NodeType.Value) {
                return x;
            }
            return null;
        }
    }
}

/// Convenience lookup for `ZeroTrieSimpleAscii`.
pub fn getSimpleAscii(trie: []const u8, key: []const u8): usize? {
    return getParameterized(ZeroTrieBuilderOptions.simpleAscii(), trie, key);
}

/// Convenience lookup for `ZeroAsciiIgnoreCaseTrie`.
pub fn getAsciiIgnoreCase(trie: []const u8, key: []const u8): usize? {
    return getParameterized(ZeroTrieBuilderOptions.asciiIgnoreCase(), trie, key);
}

/// Convenience lookup for `ZeroTriePerfectHash`.
pub fn getPerfectHash(trie: []const u8, key: []const u8): usize? {
    return getParameterized(ZeroTrieBuilderOptions.perfectHash(), trie, key);
}

/// Convenience lookup for `ZeroTrieExtendedCapacity`.
pub fn getExtendedCapacity(trie: []const u8, key: []const u8): usize? {
    return getParameterized(ZeroTrieBuilderOptions.extendedCapacity(), trie, key);
}

// ============================================================================
// Stepwise Traversal Primitives (step_parameterized, probe_parameterized, take_value)
// ============================================================================

/// Result of stepping one byte into a trie.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StepResult {
    /// Sub-trie reachable after stepping `c` (empty slice if unmatched).
    pub trie: []const u8,
    /// The matched byte from the trie (may differ in ASCII case for ignore-case tries),
    /// or `null` if unmatched.
    pub matched: u8?,
}

/// Result of probing edge `index` of a trie node.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ProbeStepResult {
    /// Sub-trie reachable through edge `index` (empty slice if out of range).
    pub trie: []const u8,
    /// Edge byte and total sibling count, or `null` if out of range.
    pub probe: AsciiProbeResult?,
}

/// Result of consuming a leading value node from a trie.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TakeValueResult {
    /// Remaining sub-trie after consuming the value node (unchanged if head is not a value node).
    pub trie: []const u8,
    /// The extracted value, or `null` if the head node is not a value node.
    pub value: usize?,
}

/// Steps one node into the trie assuming all branch nodes are binary search and
/// there are no span nodes.
///
/// Mirrors Rust `zerotrie::reader::step_parameterized`.
pub fn stepParameterized(options: ZeroTrieBuilderOptions, trie_in: []const u8, c: u8): StepResult {
    let trie: []const u8 = trie_in;
    let x: usize = 0;

    while (true) {
        let head = splitFirstByte(trie);
        if (!head.ok) {
            return StepResult {
                trie: trie,
                matched: null,
            };
        }
        let b: u8 = head.first;
        trie = head.rest;
        let bt: NodeType = byteType(b);

        if (bt == NodeType.Ascii) {
            let is_match: bool = if (options.case_sensitivity == CaseSensitivity.IgnoreCase) {
                eqIgnoreAsciiCase(b, c)
            } else {
                b == c
            };
            if (is_match) {
                return StepResult {
                    trie: trie,
                    matched: b,
                };
            } else {
                return StepResult {
                    trie: trie[0..0],
                    matched: null,
                };
            }
        } else if (bt == NodeType.Branch) {
            let vr = readVarintMeta2(b, trie);
            x = vr.value;
            trie = vr.remainder;
            break;
        } else if (bt == NodeType.Span) {
            return StepResult {
                trie: trie[0..0],
                matched: null,
            };
        } else {
            // NodeType.Value: skip and advance to next node
            let vr = readVarintMeta3(b, trie);
            trie = vr.remainder;
            continue;
        }
    }

    // Branch node
    let branch_n: usize = if (x >= 256) { x & 0xFF } else { x };
    let w: usize = if (x >= 256) { (x >> 8) & 0x3 } else { 0 };
    let edge_count: usize = if (branch_n == 0) { 256 } else { branch_n };

    let search_split = debugSplitAt(trie, edge_count);
    let search: []const u8 = search_split.left;
    trie = search_split.right;

    let bsearch_res: usize? = if (options.case_sensitivity == CaseSensitivity.IgnoreCase) {
        binarySearchByteIgnoreCase(search, c)
    } else {
        binarySearchByte(search, c)
    };

    if (idx := bsearch_res) {
        let next_trie: []const u8 = if (w == 0) {
            getBranchW0(trie, idx, edge_count)
        } else {
            getBranch(trie, idx, edge_count, w)
        };
        return StepResult {
            trie: next_trie,
            matched: search[idx],
        };
    }

    return StepResult {
        trie: trie[0..0],
        matched: null,
    };
}

/// Steps one node into the trie using an edge `index` (`0..total_siblings`),
/// assuming all branch nodes are binary search and there are no span nodes.
///
/// Mirrors Rust `zerotrie::reader::probe_parameterized`.
pub fn probeParameterized(options: ZeroTrieBuilderOptions, trie_in: []const u8, index: usize): ProbeStepResult {
    let _opts = options;
    let trie: []const u8 = trie_in;
    let x: usize = 0;

    while (true) {
        let head = splitFirstByte(trie);
        if (!head.ok) {
            return ProbeStepResult {
                trie: trie,
                probe: null,
            };
        }
        let b: u8 = head.first;
        trie = head.rest;
        let bt: NodeType = byteType(b);

        if (bt == NodeType.Ascii) {
            if (index > 0) {
                return ProbeStepResult {
                    trie: trie[0..0],
                    probe: null,
                };
            }
            return ProbeStepResult {
                trie: trie,
                probe: AsciiProbeResult {
                    byte: b,
                    total_siblings: 1,
                },
            };
        } else if (bt == NodeType.Branch) {
            let vr = readVarintMeta2(b, trie);
            x = vr.value;
            trie = vr.remainder;
            break;
        } else if (bt == NodeType.Span) {
            return ProbeStepResult {
                trie: trie[0..0],
                probe: null,
            };
        } else {
            // NodeType.Value: skip and continue
            let vr = readVarintMeta3(b, trie);
            trie = vr.remainder;
            continue;
        }
    }

    // Branch node
    let branch_n: usize = if (x >= 256) { x & 0xFF } else { x };
    let total_siblings: u8 = (branch_n & 0xFF) as u8;
    let w: usize = if (x >= 256) { (x >> 8) & 0x3 } else { 0 };
    let edge_count: usize = if (branch_n == 0) { 256 } else { branch_n };

    if (index >= edge_count) {
        return ProbeStepResult {
            trie: trie[0..0],
            probe: null,
        };
    }

    let search_split = debugSplitAt(trie, edge_count);
    let search: []const u8 = search_split.left;
    trie = search_split.right;

    let next_trie: []const u8 = if (w == 0) {
        getBranchW0(trie, index, edge_count)
    } else {
        getBranch(trie, index, edge_count, w)
    };

    return ProbeStepResult {
        trie: next_trie,
        probe: AsciiProbeResult {
            byte: search[index],
            total_siblings: total_siblings,
        },
    };
}

/// Steps one node into the trie if the head node is a value node, returning the value.
/// If the head node is not a value node, no change is made to `trie_in`.
///
/// Mirrors Rust `zerotrie::reader::take_value`.
pub fn takeValue(trie_in: []const u8): TakeValueResult {
    let head = splitFirstByte(trie_in);
    if (!head.ok) {
        return TakeValueResult {
            trie: trie_in,
            value: null,
        };
    }
    let bt: NodeType = byteType(head.first);
    if (bt == NodeType.Value) {
        let vr = readVarintMeta3(head.first, head.rest);
        return TakeValueResult {
            trie: vr.remainder,
            value: vr.value,
        };
    }
    return TakeValueResult {
        trie: trie_in,
        value: null,
    };
}

// ============================================================================
// ZeroTrieIterator & ZeroTrieStringIterator (reader.rs:622-731)
// ============================================================================

/// A single key/value pair yielded by `ZeroTrieIterator`.
@cfg(FEATURE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroTrieEntry {
    /// Borrowed key slice (valid until the next call to `ZeroTrieIterator.next()`).
    pub key: []const u8,
    /// Associated `usize` value stored in the trie.
    pub value: usize,
}

/// Stack frame used internally by `ZeroTrieIterator` during DFS traversal.
@cfg(FEATURE_ALLOC)
@[Copy, Clone, Debug]
struct IterFrame {
    /// Sub-trie slice at this branch/continuation point.
    trie: []const u8,
    /// Prefix byte length in the iterator's scratch key buffer.
    key_len: usize,
    /// Next branch index to evaluate if `trie` starts with a branch node.
    branch_idx: usize,
}

/// Trait for iterators yielding `(key, value)` pairs from a `ZeroTrie`.
@cfg(FEATURE_ALLOC)
pub trait TrieIterator {
    /// Advances the iterator and returns the next `(key, value)` pair, or `null` when exhausted.
    fn next(*_, alloc: std.mem.Allocator): ZeroTrieEntry?;

    /// Counts all remaining entries in the iterator.
    fn count(*_, alloc: std.mem.Allocator): usize;
}

/// Iterator type for walking all byte sequences and values contained in a `ZeroTrie`.
///
/// Mirrors Rust `zerotrie::ZeroTrieIterator<'a>`.
/// Uses a single reusable key buffer plus an explicit DFS frame stack for zero per-step
/// key cloning overhead.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieIterator {
    /// Original root trie slice (for `reset()`).
    root: []const u8,
    /// Whether PHF branch nodes are enabled on this trie (`N >= 16`).
    use_phf: bool,
    /// Explicit DFS stack of pending `(sub_trie, key_prefix_len, branch_idx)` frames.
    state: std.ArrayListUnmanaged(IterFrame),
    /// Reusable key byte buffer for the current traversal path.
    key_buf: std.ArrayListUnmanaged(u8),
    /// Whether the root frame has been seeded into `state`.
    initialized: bool,

    /// Creates a new `ZeroTrieIterator` over `store`.
    pub static fn new(store: []const u8, use_phf: bool): ZeroTrieIterator {
        return ZeroTrieIterator {
            root: store,
            use_phf: use_phf,
            state: std.ArrayListUnmanaged(IterFrame).empty,
            key_buf: std.ArrayListUnmanaged(u8).empty,
            initialized: false,
        };
    }

    /// Creates an iterator for a PHF-enabled trie (`ZeroTriePerfectHash` / `ZeroTrieExtendedCapacity`).
    /// Mirrors Rust `reader::get_iter_phf`.
    pub static fn newPhf(store: []const u8): ZeroTrieIterator {
        return ZeroTrieIterator.new(store, true);
    }

    /// Creates an iterator for a binary-only ASCII trie (`ZeroTrieSimpleAscii` / `ZeroAsciiIgnoreCaseTrie`).
    /// Mirrors Rust `reader::get_iter_ascii_or_panic`.
    pub static fn newAscii(store: []const u8): ZeroTrieIterator {
        return ZeroTrieIterator.new(store, false);
    }

    /// Releases all heap memory allocated by this iterator.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.state.deinit(alloc);
        _.key_buf.deinit(alloc);
    }

    /// Resets the iterator to the beginning of the trie.
    pub fn reset(*_) {
        _.state.clearRetainingCapacity();
        _.key_buf.clearRetainingCapacity();
        _.initialized = false;
    }

    /// Advances the iterator and returns the next `(key, value)` pair, or `null` when done.
    ///
    /// Note: The returned `entry.key` slice borrows from the iterator's internal buffer
    /// and remains valid until the next call to `next()`, `reset()`, or `deinit()`.
    pub fn next(*_, alloc: std.mem.Allocator): ZeroTrieEntry? {
        if (!_.initialized) {
            _.initialized = true;
            if (_.root.len > 0) {
                _.state.append(alloc, IterFrame {
                    trie: _.root,
                    key_len: 0,
                    branch_idx: 0,
                }) catch {
                    return null;
                };
            }
        }

        if (_.state.items.len == 0) {
            return null;
        }

        let top_frame: IterFrame = _.state.pop() orelse return null;
        let trie: []const u8 = top_frame.trie;
        let branch_idx: usize = top_frame.branch_idx;
        _.key_buf.shrinkRetainingCapacity(top_frame.key_len);

        while (true) {
            let return_trie: []const u8 = trie;
            let head = splitFirstByte(trie);
            if (!head.ok) {
                // End of current branch; pop next pending branch frame.
                if (_.state.items.len == 0) {
                    return null;
                }
                let next_frame: IterFrame = _.state.pop() orelse return null;
                trie = next_frame.trie;
                branch_idx = next_frame.branch_idx;
                _.key_buf.shrinkRetainingCapacity(next_frame.key_len);
                continue;
            }

            let b: u8 = head.first;
            trie = head.rest;
            let bt: NodeType = byteType(b);

            if (bt == NodeType.Ascii) {
                _.key_buf.append(alloc, b) catch {
                    return null;
                };
                continue;
            }

            let x: usize = 0;
            if (bt == NodeType.Span || bt == NodeType.Value) {
                let vr = readVarintMeta3(b, trie);
                x = vr.value;
                trie = vr.remainder;
            } else {
                let vr = readVarintMeta2(b, trie);
                x = vr.value;
                trie = vr.remainder;
            }

            if (bt == NodeType.Span) {
                let span_split = debugSplitAt(trie, x);
                _.key_buf.appendSlice(alloc, span_split.left) catch {
                    return null;
                };
                trie = span_split.right;
                continue;
            }

            if (bt == NodeType.Value) {
                // Push continuation after this value node so deeper keys are visited next.
                _.state.append(alloc, IterFrame {
                    trie: trie,
                    key_len: _.key_buf.items.len,
                    branch_idx: 0,
                }) catch {
                    return null;
                };
                return ZeroTrieEntry {
                    key: _.key_buf.items,
                    value: x,
                };
            }

            // Branch node
            let branch_n: usize = if (x >= 256) { x & 0xFF } else { x };
            let w: usize = if (x >= 256) { x >> 8 } else { 0 };
            let edge_count: usize = if (branch_n == 0) { 256 } else { branch_n };

            if (branch_idx + 1 < edge_count) {
                _.state.append(alloc, IterFrame {
                    trie: return_trie,
                    key_len: _.key_buf.items.len,
                    branch_idx: branch_idx + 1,
                }) catch {
                    return null;
                };
            }

            let edge_byte_opt: u8? = null;
            if (edge_count < 16 || !_.use_phf) {
                let search_split = debugSplitAt(trie, edge_count);
                trie = search_split.right;
                edge_byte_opt = getByteChecked(search_split.left, branch_idx);
            } else {
                let phf_split = debugSplitAt(trie, edge_count * 2 + 1);
                trie = phf_split.right;
                edge_byte_opt = getByteChecked(phf_split.left, branch_idx + edge_count + 1);
            }

            if (edge_byte := edge_byte_opt) {
                _.key_buf.append(alloc, edge_byte) catch {
                    return null;
                };
            } else {
                return null;
            }

            trie = if (w == 0) {
                getBranchW0(trie, branch_idx, edge_count)
            } else {
                getBranch(trie, branch_idx, edge_count, w)
            };
            branch_idx = 0;
        }
    }

    /// Consumes the remaining entries and returns their count.
    pub fn count(*_, alloc: std.mem.Allocator): usize {
        let total: usize = 0;
        while (true) {
            if (_e := _.next(alloc)) {
                total = total + 1;
            } else {
                break;
            }
        }
        return total;
    }
}

@cfg(FEATURE_ALLOC)
impl TrieIterator for ZeroTrieIterator {
    fn next(*_, alloc: std.mem.Allocator): ZeroTrieEntry? {
        return _.next(alloc);
    }

    fn count(*_, alloc: std.mem.Allocator): usize {
        return _.count(alloc);
    }
}

/// Iterator over ASCII string keys and `usize` values in a `ZeroTrieSimpleAscii`
/// or `ZeroAsciiIgnoreCaseTrie`.
///
/// Mirrors Rust `zerotrie::ZeroTrieStringIterator<'a>`.
@cfg(FEATURE_ALLOC)
pub struct ZeroTrieStringIterator {
    /// Underlying byte-level iterator configured with `use_phf = false`.
    inner: ZeroTrieIterator,

    /// Creates a new `ZeroTrieStringIterator` from an ASCII trie byte slice.
    pub static fn new(store: []const u8): ZeroTrieStringIterator {
        return ZeroTrieStringIterator {
            inner: ZeroTrieIterator.newAscii(store),
        };
    }

    /// Releases heap memory owned by the iterator.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Resets the iterator to the start of the trie.
    pub fn reset(*_) {
        _.inner.reset();
    }

    /// Returns the next `(key, value)` entry, or `null` when exhausted.
    pub fn next(*_, alloc: std.mem.Allocator): ZeroTrieEntry? {
        return _.inner.next(alloc);
    }

    /// Counts all remaining entries.
    pub fn count(*_, alloc: std.mem.Allocator): usize {
        return _.inner.count(alloc);
    }
}

@cfg(FEATURE_ALLOC)
impl TrieIterator for ZeroTrieStringIterator {
    fn next(*_, alloc: std.mem.Allocator): ZeroTrieEntry? {
        return _.next(alloc);
    }

    fn count(*_, alloc: std.mem.Allocator): usize {
        return _.count(alloc);
    }
}

/// Returns a `ZeroTrieIterator` configured for PHF tries.
/// Mirrors Rust `reader::get_iter_phf`.
@cfg(FEATURE_ALLOC)
pub fn getIterPhf(store: []const u8): ZeroTrieIterator {
    return ZeroTrieIterator.newPhf(store);
}

/// Returns a `ZeroTrieStringIterator` configured for ASCII tries.
/// Mirrors Rust `reader::get_iter_ascii_or_panic`.
@cfg(FEATURE_ALLOC)
pub fn getIterAscii(store: []const u8): ZeroTrieStringIterator {
    return ZeroTrieStringIterator.new(store);
}
