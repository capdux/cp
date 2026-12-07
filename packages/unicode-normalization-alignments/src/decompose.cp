// packages/unicode-normalization-alignments/src/decompose.cp — Canonical & compatibility decomposition iterator with alignment tracking
const std = @import("std");
import { canonicalCombiningClass } from "./lookups.cp";
import { decomposeCanonical, decomposeCompatible } from "./normalize.cp";
import { StreamSafe } from "./stream_safe.cp";

/// A normalized Unicode codepoint paired with its alignment delta (`isize`)
/// relative to the original input stream (`0` for first char, `+1` per extra decomposed char,
/// negative when recomposition merges characters).
pub struct AlignedChar {
    pub ch: u21,
    pub delta: isize,
}

pub enum DecompositionType {
    Canonical,
    Compatible,
}

struct BufferedItem {
    ccc: u8,
    ch: u21,
    delta: isize,
}

/// External iterator for canonical (NFD) or compatibility (NFKD) decomposition
/// yielding `AlignedChar` pairs.
pub struct Decompositions {
    allocator: std.mem.Allocator,
    kind: DecompositionType,
    use_stream_safe: bool,
    bytes: []const u8,
    pos: usize,
    ss: StreamSafe,
    exhausted: bool,
    buffer: std.ArrayListUnmanaged(BufferedItem),
    ready_start: usize,
    ready_end: usize,

    pub static fn initCanonical(allocator: std.mem.Allocator, s: []const u8): Decompositions {
        return Decompositions {
            allocator: allocator,
            kind: DecompositionType.Canonical,
            use_stream_safe: false,
            bytes: s,
            pos: 0,
            ss: StreamSafe.init(s),
            exhausted: false,
            buffer: .empty,
            ready_start: 0,
            ready_end: 0,
        };
    }

    pub static fn initCompatible(allocator: std.mem.Allocator, s: []const u8): Decompositions {
        return Decompositions {
            allocator: allocator,
            kind: DecompositionType.Compatible,
            use_stream_safe: false,
            bytes: s,
            pos: 0,
            ss: StreamSafe.init(s),
            exhausted: false,
            buffer: .empty,
            ready_start: 0,
            ready_end: 0,
        };
    }

    pub static fn initStreamSafeCanonical(allocator: std.mem.Allocator, s: []const u8): Decompositions {
        return Decompositions {
            allocator: allocator,
            kind: DecompositionType.Canonical,
            use_stream_safe: true,
            bytes: s,
            pos: 0,
            ss: StreamSafe.init(s),
            exhausted: false,
            buffer: .empty,
            ready_start: 0,
            ready_end: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    fn nextInputChar(*_): u21? {
        if (_.exhausted) return null;
        if (_.use_stream_safe) {
            const c = _.ss.next();
            if (c == null) _.exhausted = true;
            return c;
        }
        if (_.pos >= _.bytes.len) {
            _.exhausted = true;
            return null;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(_.bytes[_.pos]) catch {
            _.pos += 1;
            return 0xFFFD;
        };
        if (_.pos + seq_len > _.bytes.len) {
            _.pos = _.bytes.len;
            return 0xFFFD;
        }
        const cp = std.unicode.utf8Decode(_.bytes[_.pos .. _.pos + seq_len]) catch 0xFFFD;
        _.pos += seq_len;
        return cp;
    }

    fn pushBack(*_, ch: u21, first: bool): !void {
        const ccc = canonicalCombiningClass(ch);
        if (ccc == 0) {
            _.sortPending();
        }
        const d: isize = if (first) 0 else 1;
        try _.buffer.append(_.allocator, BufferedItem { ccc: ccc, ch: ch, delta: d });
    }

    fn sortPending(*_) {
        // Stable insertion sort over `buffer[ready_end..]` by `ccc` to preserve original order within equal CCC.
        const n = _.buffer.items.len;
        let i: usize = _.ready_end + 1;
        while (i < n) {
            const key = _.buffer.items[i];
            let j: usize = i;
            while (j > _.ready_end && _.buffer.items[j - 1].ccc > key.ccc) {
                _.buffer.items[j] = _.buffer.items[j - 1];
                j -= 1;
            }
            _.buffer.items[j] = key;
            i += 1;
        }
        _.ready_end = n;
    }

    fn resetBuffer(*_) {
        const pending = _.buffer.items.len - _.ready_end;
        for (i of 0..pending) {
            _.buffer.items[i] = _.buffer.items[i + _.ready_end];
        }
        _.buffer.shrinkRetainingCapacity(pending);
        _.ready_start = 0;
        _.ready_end = 0;
    }

    fn incrementNextReady(*_) {
        const next_idx = _.ready_start + 1;
        if (next_idx == _.ready_end) {
            _.resetBuffer();
        } else {
            _.ready_start = next_idx;
        }
    }

    /// Advances the iterator and returns the next `(ch, delta)` pair, or `null` when finished.
    pub fn next(*_): !AlignedChar? {
        while (_.ready_end == 0) {
            if (ch := _.nextInputChar()) {
                const decomp = switch (_.kind) {
                    .Canonical => decomposeCanonical(ch),
                    .Compatible => decomposeCompatible(ch),
                };
                const sl = decomp.slice();
                for (idx of 0..sl.len) {
                    try _.pushBack(sl[idx], idx == 0);
                }
            } else {
                if (_.buffer.items.len == 0) {
                    return null;
                }
                _.sortPending();
                break;
            }
        }
        const item = _.buffer.items[_.ready_start];
        _.incrementNextReady();
        return AlignedChar { ch: item.ch, delta: item.delta };
    }
}
