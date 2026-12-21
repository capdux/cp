// Read-only binary FST v3 transducer, lookup, inverse getKey, CRC32C verify, and range/automaton streams.
// Mirrors fst/src/raw/mod.rs.
const std = @import("std");
import { readU32Le, readU64Le } from "./bytes.cp";
import { maskedCrc32c } from "./crc32.cp";
import { FstError } from "./error.cp";
import {
    VERSION,
    EMPTY_ADDRESS,
    NONE_ADDRESS,
    CompiledAddr,
    FstType,
    Output,
    Transition,
    Bound,
    BoundKind,
    StreamItem,
} from "./types.cp";
import { Node } from "./node.cp";
import { Automaton } from "./automaton.cp";

/// Minimum valid binary size for an FST v3 file:
/// 8 (version) + 8 (type) + 8 (len) + 8 (root_addr) + 4 (crc32c) = 36 bytes.
pub const MIN_FST_BYTES: usize = 36;

/// Canonical empty FST v3 byte image (0 keys, root_addr = NONE_ADDRESS, valid CRC32C).
pub fn emptyFstBytes(alloc: std.mem.Allocator): ![]u8 {
    let buf = try unsafe { alloc.alloc(u8, MIN_FST_BYTES) };
    std.mem.writeInt(u64, buf[0..8], VERSION, .little);
    std.mem.writeInt(u64, buf[8..16], 0, .little);
    std.mem.writeInt(u64, buf[16..24], 0, .little);
    std.mem.writeInt(u64, buf[24..32], @intCast(NONE_ADDRESS), .little);
    const sum = maskedCrc32c(buf[0..32]);
    std.mem.writeInt(u32, buf[32..36], sum, .little);
    return buf;
}

/// Parsed binary FST v3 metadata.
pub struct FstMeta {
    pub version: u64,
    pub root_addr: CompiledAddr,
    pub fst_type: FstType,
    pub len: usize,
    pub checksum: u32,
}

/// An acyclic deterministic finite state transducer backed by a byte slice.
pub struct RawFst {
    pub data: []const u8,
    pub meta: FstMeta,

    /// Validates and wraps a serialized binary FST v3 byte slice (zero-copy).
    pub static fn fromBytes(data: []const u8): FstError!RawFst {
        if (data.len < MIN_FST_BYTES) {
            return FstError.FormatInvalid;
        }
        const ver = readU64Le(data[0..8]);
        if (ver != VERSION) {
            return FstError.VersionMismatch;
        }
        const fst_type = readU64Le(data[8..16]);
        const end = data.len;
        const csum = readU32Le(data[end - 4 .. end]);
        const root_addr_u64 = readU64Le(data[end - 12 .. end - 4]);
        const len_u64 = readU64Le(data[end - 20 .. end - 12]);
        const root_addr: CompiledAddr = @intCast(root_addr_u64);

        if (len_u64 > 0 && root_addr >= end - 20 && root_addr != EMPTY_ADDRESS) {
            return FstError.FormatInvalid;
        }

        return RawFst {
            data: data,
            meta: FstMeta {
                version: ver,
                root_addr: root_addr,
                fst_type: fst_type,
                len: @intCast(len_u64),
                checksum: csum,
            },
        };
    }

    pub fn version(): u64 { return _.meta.version; }
    pub fn fstType(): FstType { return _.meta.fst_type; }
    pub fn rootAddr(): CompiledAddr { return _.meta.root_addr; }
    pub fn len(): usize { return _.meta.len; }
    pub fn isEmpty(): bool { return _.meta.len == 0; }
    pub fn size(): usize { return _.data.len; }
    pub fn asBytes(): []const u8 { return _.data; }
    pub fn checksum(): u32 { return _.meta.checksum; }

    /// Verifies the stored Snappy-masked Castagnoli CRC32C checksum over the entire FST image.
    pub fn verify(): FstError!void {
        const computed = maskedCrc32c(_.data[0 .. _.data.len - 4]);
        if (computed != _.meta.checksum) {
            return FstError.ChecksumMismatch;
        }
    }

    /// Returns the `Node` at `addr`.
    pub fn node(addr: CompiledAddr): Node {
        return Node.decode(_.data, addr);
    }

    /// Returns the root `Node` (only valid when `!_.isEmpty()`).
    pub fn root(): Node {
        return _.node(_.meta.root_addr);
    }

    /// Tests whether `key` exists in this FST in O(key.len) time with zero allocations.
    pub fn containsKey(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Looks up `key` and returns its accumulated `Output`, or `null` if absent.
    pub fn get(key: []const u8): Output? {
        if (_.isEmpty()) return null;
        let out = Output.zero();
        let cur = _.root();
        for (i of 0..key.len) {
            const ti = cur.findInput(key[i]) orelse return null;
            const t = cur.transition(ti);
            out = out.cat(t.out);
            cur = _.node(t.addr);
        }
        if (!cur.isFinal()) return null;
        return out.cat(cur.finalOutput());
    }

    /// Inverse lookup: finds a key whose output equals `target_val` (works best when outputs are monotonic).
    /// Appends the matched key bytes into `out_key` and returns `true` if found.
    pub fn getKeyInto(target_val: u64, out_key: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !bool {
        if (_.isEmpty()) return false;
        let cur = _.root();
        let rem = target_val;
        out_key.clearRetainingCapacity();

        while (true) {
            if (cur.isFinal() && cur.finalOutput().val == rem) {
                return true;
            }
            // Pick the last transition whose output <= rem (greedy prefix match for monotonic outputs)
            let best_idx: usize? = null;
            for (i of 0..cur.len()) {
                const t_out = cur.transitionOutput(i).val;
                if (t_out <= rem) {
                    best_idx = i;
                } else {
                    break;
                }
            }
            const bi = best_idx orelse return false;
            const t = cur.transition(bi);
            try out_key.append(alloc, t.inp);
            rem -= t.out.val;
            cur = _.node(t.addr);
        }
    }

    /// Inverse lookup allocating and returning the key matching `target_val`, or `null`.
    pub fn getKey(alloc: std.mem.Allocator, target_val: u64): !([]u8)? {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(alloc);
        const found = try _.getKeyInto(target_val, &buf, alloc);
        if (!found) {
            buf.deinit(alloc);
            return null;
        }
        return try buf.toOwnedSlice(alloc);
    }

    /// Creates a full lexicographical stream over all `(key, output)` pairs in this FST.
    pub fn stream(alloc: std.mem.Allocator): !RawStream {
        return RawStream.init(alloc, _, Automaton.always(), Bound.unbounded(), Bound.unbounded());
    }

    /// Creates a configurable `RawStreamBuilder` for range queries (`ge`/`gt`/`le`/`lt`).
    pub fn range(): RawStreamBuilder {
        return RawStreamBuilder.init(_, Automaton.always());
    }

    /// Creates a configurable `RawStreamBuilder` filtered by `aut`.
    pub fn search(aut: Automaton): RawStreamBuilder {
        return RawStreamBuilder.init(_, aut);
    }
}

/// Internal DFS stack frame for `RawStream`.
struct StreamNode {
    node: Node,
    trans_idx: usize,
    out: Output,
    aut_state: usize,
}

/// Lexicographical streaming iterator over an FST with optional range bounds and automaton filter.
pub struct RawStream {
    pub alloc: std.mem.Allocator,
    pub fst: RawFst,
    pub aut: Automaton,
    pub stack: std.ArrayListUnmanaged(StreamNode),
    pub inp: std.ArrayListUnmanaged(u8),
    pub end_at: Bound,
    pub empty_output: Output?,
    pub done: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        fst: RawFst,
        aut: Automaton,
        min_bound: Bound,
        max_bound: Bound,
    ): !RawStream {
        let s = RawStream {
            alloc: alloc,
            fst: fst,
            aut: aut,
            stack: .empty,
            inp: .empty,
            end_at: max_bound,
            empty_output: null,
            done: false,
        };
        errdefer s.deinit();
        if (fst.isEmpty()) {
            s.done = true;
            return s;
        }
        try s.seekMin(min_bound);
        return s;
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.alloc);
        _.inp.deinit(_.alloc);
    }

    fn seekMin(*_, min_bound: Bound): !void {
        const root_node = _.fst.root();
        const start_state = _.aut.start();
        if (!_.aut.canMatch(start_state)) {
            _.done = true;
            return;
        }

        if (min_bound.isUnbounded() || min_bound.isEmpty()) {
            if (min_bound.isUnbounded() || min_bound.isIncluded()) {
                if (root_node.isFinal() && _.aut.isMatch(start_state)) {
                    _.empty_output = root_node.finalOutput();
                }
            }
            try _.stack.append(_.alloc, StreamNode {
                node: root_node,
                trans_idx: 0,
                out: Output.zero(),
                aut_state: start_state,
            });
            return;
        }

        // Descend along `min_bound.key` pushing stack frames at the first transition >= key[i]
        let cur_node = root_node;
        let cur_out = Output.zero();
        let cur_state = start_state;

        for (i of 0..min_bound.key.len) {
            const b = min_bound.key[i];
            // Find first transition with inp >= b
            let idx: usize = 0;
            while (idx < cur_node.len() && cur_node.transitionInput(idx) < b) {
                idx += 1;
            }
            if (idx < cur_node.len() && cur_node.transitionInput(idx) == b) {
                const t = cur_node.transition(idx);
                // Push sibling continuation starting at idx + 1
                try _.stack.append(_.alloc, StreamNode {
                    node: cur_node,
                    trans_idx: idx + 1,
                    out: cur_out,
                    aut_state: cur_state,
                });
                try _.inp.append(_.alloc, b);
                cur_out = cur_out.cat(t.out);
                cur_state = _.aut.accept(cur_state, b);
                cur_node = _.fst.node(t.addr);
                if (!_.aut.canMatch(cur_state)) {
                    // Pop back to sibling
                    * = _.inp.pop();
                    return;
                }
            } else {
                // No exact byte match; resume DFS from first transition > b
                try _.stack.append(_.alloc, StreamNode {
                    node: cur_node,
                    trans_idx: idx,
                    out: cur_out,
                    aut_state: cur_state,
                });
                return;
            }
        }

        // Reached exact `min_bound.key` node
        if (min_bound.isIncluded() && cur_node.isFinal() && _.aut.isMatch(cur_state)) {
            _.empty_output = cur_out.cat(cur_node.finalOutput());
        }
        try _.stack.append(_.alloc, StreamNode {
            node: cur_node,
            trans_idx: 0,
            out: cur_out,
            aut_state: cur_state,
        });
    }

    /// Advances the stream and returns the next `(key, output)` item, or `null` when exhausted.
    /// The returned `key` slice borrows from `_.inp` and is valid until the next call to `next()`.
    pub fn next(*_): !StreamItem? {
        if (_.done) return null;

        if (eo := _.empty_output) {
            _.empty_output = null;
            if (_.end_at.exceededBy(_.inp.items)) {
                _.done = true;
                return null;
            }
            return StreamItem { key: _.inp.items, output: eo };
        }

        while (_.stack.items.len > 0) {
            const top_idx = _.stack.items.len - 1;
            const frame = _.stack.items[top_idx];

            if (frame.trans_idx >= frame.node.len()) {
                * = _.stack.pop();
                if (_.inp.items.len > 0) {
                    * = _.inp.pop();
                }
                continue;
            }

            const t = frame.node.transition(frame.trans_idx);
            _.stack.items[top_idx].trans_idx += 1;

            const next_state = _.aut.accept(frame.aut_state, t.inp);
            if (!_.aut.canMatch(next_state)) {
                continue;
            }

            try _.inp.append(_.alloc, t.inp);
            if (_.end_at.exceededBy(_.inp.items)) {
                // Since transitions are sorted ascending, all remaining siblings also exceed end_at
                * = _.inp.pop();
                _.stack.items[top_idx].trans_idx = frame.node.len();
                continue;
            }

            const next_out = frame.out.cat(t.out);
            const next_node = _.fst.node(t.addr);
            try _.stack.append(_.alloc, StreamNode {
                node: next_node,
                trans_idx: 0,
                out: next_out,
                aut_state: next_state,
            });

            if (next_node.isFinal() && _.aut.isMatch(next_state)) {
                return StreamItem {
                    key: _.inp.items,
                    output: next_out.cat(next_node.finalOutput()),
                };
            }
        }

        _.done = true;
        return null;
    }
}

/// Fluent builder for creating bounded / automaton-filtered `RawStream`s.
pub struct RawStreamBuilder {
    pub fst: RawFst,
    pub aut: Automaton,
    pub min_bound: Bound,
    pub max_bound: Bound,

    pub static fn init(fst: RawFst, aut: Automaton): RawStreamBuilder {
        return RawStreamBuilder {
            fst: fst,
            aut: aut,
            min_bound: Bound.unbounded(),
            max_bound: Bound.unbounded(),
        };
    }

    pub fn ge(key: []const u8): RawStreamBuilder {
        return RawStreamBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: Bound.included(key),
            max_bound: _.max_bound,
        };
    }

    pub fn gt(key: []const u8): RawStreamBuilder {
        return RawStreamBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: Bound.excluded(key),
            max_bound: _.max_bound,
        };
    }

    pub fn le(key: []const u8): RawStreamBuilder {
        return RawStreamBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: _.min_bound,
            max_bound: Bound.included(key),
        };
    }

    pub fn lt(key: []const u8): RawStreamBuilder {
        return RawStreamBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: _.min_bound,
            max_bound: Bound.excluded(key),
        };
    }

    pub fn intoStream(alloc: std.mem.Allocator): !RawStream {
        return RawStream.init(alloc, _.fst, _.aut, _.min_bound, _.max_bound);
    }
}
