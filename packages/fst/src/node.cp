// BurntSushi FST v3 compact binary node representation, encoder, and decoder.
// Mirrors fst/src/raw/node.rs.
const std = @import("std");
import {
    packSize,
    packUintIn,
    unpackUint,
    packDelta,
    packDeltaIn,
    packDeltaSize,
    unpackDelta,
} from "./bytes.cp";
import { commonIdx, commonInput } from "./common_inputs.cp";
import {
    EMPTY_ADDRESS,
    NONE_ADDRESS,
    CompiledAddr,
    Output,
    Transition,
} from "./types.cp";

pub const TRANS_INDEX_THRESHOLD: usize = 32;

/// Mutable in-memory node used during FST construction before compilation.
pub struct BuilderNode {
    pub is_final: bool,
    pub final_output: Output,
    pub trans: std.ArrayListUnmanaged(Transition),

    pub static fn init(): BuilderNode {
        return BuilderNode {
            is_final: false,
            final_output: Output.zero(),
            trans: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.trans.deinit(alloc);
    }

    pub fn clear(*_) {
        _.is_final = false;
        _.final_output = Output.zero();
        _.trans.clearRetainingCapacity();
    }

    pub fn cloneFrom(*_, alloc: std.mem.Allocator, other: *const BuilderNode): !void {
        _.is_final = other.is_final;
        _.final_output = other.final_output;
        _.trans.clearRetainingCapacity();
        try _.trans.appendSlice(alloc, other.trans.items);
    }

    pub fn eql(other: *const BuilderNode): bool {
        if (_.is_final != other.is_final) return false;
        if (_.final_output.val != other.final_output.val) return false;
        if (_.trans.items.len != other.trans.items.len) return false;
        for (i of 0.._.trans.items.len) {
            if (!_.trans.items[i].eql(other.trans.items[i])) return false;
        }
        return true;
    }

    /// Computes a deterministic 64-bit FNV-1a hash of this node for suffix-sharing registry lookup.
    pub fn hashVal(): u64 {
        let h: u64 = 14695981039346656037;
        const f_byte: u64 = if (_.is_final) 1 else 0;
        h = (h ^ f_byte) *% 1099511628211;
        h = (h ^ _.final_output.val) *% 1099511628211;
        for (i of 0.._.trans.items.len) {
            const t = _.trans.items[i];
            h = (h ^ @as(u64, t.inp)) *% 1099511628211;
            h = (h ^ t.out.val) *% 1099511628211;
            h = (h ^ @as(u64, @intCast(t.addr))) *% 1099511628211;
        }
        return h;
    }
}

/// Packed transition address byte width (low 4 bits) and output byte width (high 4 bits).
pub struct PackSizes {
    pub raw: u8,

    pub static fn init(): PackSizes {
        return PackSizes { raw: 0 };
    }

    pub static fn decode(v: u8): PackSizes {
        return PackSizes { raw: v };
    }

    pub fn setTransitionPackSize(*_, size: u8) {
        std.debug.assert(size <= 8);
        _.raw = (_.raw & 0b1111_0000) | size;
    }

    pub fn transitionPackSize(): usize {
        return @as(usize, _.raw & 0b0000_1111);
    }

    pub fn setOutputPackSize(*_, size: u8) {
        std.debug.assert(size <= 8);
        _.raw = (_.raw & 0b0000_1111) | (size << 4);
    }

    pub fn outputPackSize(): usize {
        return @as(usize, (_.raw & 0b1111_0000) >> 4);
    }
}

/// Discriminator for the 4 binary node encodings in BurntSushi FST v3.
pub enum StateKind {
    OneTransNext,
    OneTrans,
    AnyTrans,
    EmptyFinal,
}

/// Decoded state tag byte at `data[addr]`.
pub struct State {
    pub kind: StateKind,
    pub byte: u8,

    pub static fn decode(data: []const u8, addr: CompiledAddr): State {
        if (addr == EMPTY_ADDRESS) {
            return State { kind: .EmptyFinal, byte: 0 };
        }
        const v = data[addr];
        const top2 = (v & 0b11_000000) >> 6;
        if (top2 == 0b11) {
            return State { kind: .OneTransNext, byte: v };
        }
        if (top2 == 0b10) {
            return State { kind: .OneTrans, byte: v };
        }
        return State { kind: .AnyTrans, byte: v };
    }

    pub fn commonInputOneTrans(): u8? {
        return commonInput(_.byte & 0b00_111111);
    }

    pub fn isFinalAny(): bool {
        return (_.byte & 0b01_000000) != 0;
    }

    pub fn ntransAnyShort(): usize {
        return @as(usize, _.byte & 0b00_111111);
    }
}

/// A read-only view over a single compiled node inside an FST byte buffer.
/// Nodes are stored backwards so `start` points to the node's state tag byte.
pub struct Node {
    pub data: []const u8,
    pub state: State,
    pub start: CompiledAddr,
    pub end_addr: usize,
    pub is_final_flag: bool,
    pub ntrans: usize,
    pub input_len: usize,
    pub output_size: usize,
    pub trans_size: usize,

    /// Decodes the node located at `node_addr` in `data`.
    pub static fn decode(data: []const u8, node_addr: CompiledAddr): Node {
        const state = State.decode(data, node_addr);
        switch (state.kind) {
            .EmptyFinal => {
                return Node {
                    data: data,
                    state: state,
                    start: EMPTY_ADDRESS,
                    end_addr: 0,
                    is_final_flag: true,
                    ntrans: 0,
                    input_len: 0,
                    output_size: 0,
                    trans_size: 0,
                };
            },
            .OneTransNext => {
                const has_common = state.commonInputOneTrans() != null;
                const inp_len: usize = if (has_common) 0 else 1;
                return Node {
                    data: data,
                    state: state,
                    start: node_addr,
                    end_addr: node_addr - inp_len,
                    is_final_flag: false,
                    ntrans: 1,
                    input_len: inp_len,
                    output_size: 0,
                    trans_size: 0,
                };
            },
            .OneTrans => {
                const has_common = state.commonInputOneTrans() != null;
                const inp_len: usize = if (has_common) 0 else 1;
                const ps = PackSizes.decode(data[node_addr - 1]);
                const tsize = ps.transitionPackSize();
                const osize = ps.outputPackSize();
                return Node {
                    data: data,
                    state: state,
                    start: node_addr,
                    end_addr: node_addr - 1 - inp_len - tsize - osize,
                    is_final_flag: false,
                    ntrans: 1,
                    input_len: inp_len,
                    output_size: osize,
                    trans_size: tsize,
                };
            },
            .AnyTrans => {
                const is_fin = state.isFinalAny();
                const short_n = state.ntransAnyShort();
                let ntrans: usize = short_n;
                let ntrans_bytes: usize = 0;
                if (short_n == 0) {
                    ntrans = 256;
                } else if (short_n == 1) {
                    ntrans = @as(usize, data[node_addr - 2]);
                    ntrans_bytes = 1;
                }
                const ps = PackSizes.decode(data[node_addr - 1]);
                const tsize = ps.transitionPackSize();
                const osize = ps.outputPackSize();
                const has_index = ntrans > TRANS_INDEX_THRESHOLD;
                const index_bytes: usize = if (has_index) 256 else 0;
                const fsize: usize = if (is_fin) osize else 0;
                const end_a = node_addr - 1 - ntrans_bytes - index_bytes - ntrans - (ntrans * tsize) - (ntrans * osize) - fsize;
                return Node {
                    data: data,
                    state: state,
                    start: node_addr,
                    end_addr: end_a,
                    is_final_flag: is_fin,
                    ntrans: ntrans,
                    input_len: ntrans_bytes,
                    output_size: osize,
                    trans_size: tsize,
                };
            },
        }
    }

    pub fn addr(): CompiledAddr {
        return _.start;
    }

    pub fn len(): usize {
        return _.ntrans;
    }

    pub fn isEmpty(): bool {
        return _.ntrans == 0;
    }

    pub fn isFinal(): bool {
        return _.is_final_flag;
    }

    /// Returns the offset immediately after the state/pack_sizes/ntrans header (moving backwards).
    fn anyHeaderEnd(): usize {
        return _.start - 1 - _.input_len;
    }

    /// Returns the slice of `ntrans` sorted input bytes for an `AnyTrans` node.
    fn anyInputsSlice(): []const u8 {
        const idx_bytes: usize = if (_.ntrans > TRANS_INDEX_THRESHOLD) 256 else 0;
        const inputs_end = _.anyHeaderEnd() - idx_bytes;
        return _.data[inputs_end - _.ntrans .. inputs_end];
    }

    /// Returns the 256-byte direct transition lookup table for an `AnyTrans` node with `ntrans > 32`.
    fn anyIndexSlice(): []const u8 {
        const end = _.anyHeaderEnd();
        return _.data[end - 256 .. end];
    }

    /// Returns the starting byte offset of the transition addresses array for `AnyTrans`.
    fn anyTransAddrsStart(): usize {
        const idx_bytes: usize = if (_.ntrans > TRANS_INDEX_THRESHOLD) 256 else 0;
        const inputs_start = _.anyHeaderEnd() - idx_bytes - _.ntrans;
        return inputs_start - (_.ntrans * _.trans_size);
    }

    /// Returns the starting byte offset of the transition outputs array for `AnyTrans`.
    fn anyOutputsStart(): usize {
        return _.anyTransAddrsStart() - (_.ntrans * _.output_size);
    }

    /// Returns the final output value emitted if this node is a final state.
    pub fn finalOutput(): Output {
        if (!_.is_final_flag || _.output_size == 0) {
            return Output.zero();
        }
        if (_.state.kind != .AnyTrans) {
            return Output.zero();
        }
        const fstart = _.anyOutputsStart() - _.output_size;
        return Output.new(unpackUint(_.data[fstart .. fstart + _.output_size], @intCast(_.output_size)));
    }

    /// Returns the input byte for transition index `i` (`0 <= i < _.ntrans`).
    pub fn transitionInput(i: usize): u8 {
        std.debug.assert(i < _.ntrans);
        switch (_.state.kind) {
            .EmptyFinal => unreachable,
            .OneTransNext => {
                if (c := _.state.commonInputOneTrans()) return c;
                return _.data[_.start - 1];
            },
            .OneTrans => {
                if (c := _.state.commonInputOneTrans()) return c;
                return _.data[_.start - 2];
            },
            .AnyTrans => {
                return _.anyInputsSlice()[i];
            },
        }
    }

    /// Returns the target `CompiledAddr` for transition index `i`.
    pub fn transitionAddr(i: usize): CompiledAddr {
        std.debug.assert(i < _.ntrans);
        switch (_.state.kind) {
            .EmptyFinal => unreachable,
            .OneTransNext => {
                return _.end_addr - 1;
            },
            .OneTrans => {
                const tstart = _.start - 1 - _.input_len - _.trans_size;
                return unpackDelta(_.data[tstart .. tstart + _.trans_size], @intCast(_.trans_size), _.end_addr);
            },
            .AnyTrans => {
                const base = _.anyTransAddrsStart();
                const off = base + i * _.trans_size;
                return unpackDelta(_.data[off .. off + _.trans_size], @intCast(_.trans_size), _.end_addr);
            },
        }
    }

    /// Returns the `Output` emitted by transition index `i`.
    pub fn transitionOutput(i: usize): Output {
        std.debug.assert(i < _.ntrans);
        if (_.output_size == 0) return Output.zero();
        switch (_.state.kind) {
            .EmptyFinal, .OneTransNext => return Output.zero(),
            .OneTrans => {
                const ostart = _.end_addr;
                return Output.new(unpackUint(_.data[ostart .. ostart + _.output_size], @intCast(_.output_size)));
            },
            .AnyTrans => {
                const base = _.anyOutputsStart();
                const off = base + i * _.output_size;
                return Output.new(unpackUint(_.data[off .. off + _.output_size], @intCast(_.output_size)));
            },
        }
    }

    /// Returns the full `Transition` at index `i`.
    pub fn transition(i: usize): Transition {
        return Transition {
            inp: _.transitionInput(i),
            out: _.transitionOutput(i),
            addr: _.transitionAddr(i),
        };
    }

    /// Finds the transition index for input byte `b`, or `null` if no such transition exists.
    /// Uses O(1) direct table lookup for large nodes (`ntrans > 32`) and binary search otherwise.
    pub fn findInput(b: u8): usize? {
        switch (_.state.kind) {
            .EmptyFinal => return null,
            .OneTransNext, .OneTrans => {
                if (_.transitionInput(0) == b) return 0;
                return null;
            },
            .AnyTrans => {
                if (_.ntrans > TRANS_INDEX_THRESHOLD) {
                    const idx_slice = _.anyIndexSlice();
                    const ti = @as(usize, idx_slice[@as(usize, b)]);
                    if (ti < _.ntrans && _.anyInputsSlice()[ti] == b) {
                        return ti;
                    }
                    return null;
                }
                const inputs = _.anyInputsSlice();
                let lo: usize = 0;
                let hi: usize = inputs.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const v = inputs[mid];
                    if (v == b) return mid;
                    if (v < b) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                return null;
            },
        }
    }

    /// Returns an iterator over all transitions of this node in sorted input-byte order.
    pub fn transitions(): Transitions {
        return Transitions { node: _, idx: 0 };
    }
}

/// Iterator over the `Transition`s of a compiled `Node`.
pub struct Transitions {
    pub node: Node,
    pub idx: usize,

    pub fn next(*_): Transition? {
        if (_.idx >= _.node.ntrans) return null;
        const t = _.node.transition(_.idx);
        _.idx += 1;
        return t;
    }
}

/// Compiles a `BuilderNode` into `out` (appending backwards-oriented BurntSushi FST v3 bytes)
/// and returns the `CompiledAddr` of the newly written node (the index of its state tag byte).
pub fn compileBuilderNode(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    last_addr: CompiledAddr,
    node: *const BuilderNode,
): !CompiledAddr {
    // Special case: empty final state is represented by sentinel EMPTY_ADDRESS (0)
    if (node.is_final && node.trans.items.len == 0 && node.final_output.isZero()) {
        return EMPTY_ADDRESS;
    }

    // Special case: single non-final transition
    if (!node.is_final && node.trans.items.len == 1) {
        const t = node.trans.items[0];
        if (t.out.isZero() && t.addr == last_addr && t.addr != EMPTY_ADDRESS) {
            // StateOneTransNext: 1 or 2 bytes!
            const cidx = commonIdx(t.inp, 0b11_1111);
            if (cidx == 0) {
                try out.append(alloc, t.inp);
            }
            const tag_byte: u8 = 0b11_000000 | cidx;
            try out.append(alloc, tag_byte);
            return out.items.len - 1;
        }

        // StateOneTrans
        const node_start = out.items.len;
        const osize: u8 = if (t.out.isZero()) 0 else packSize(t.out.val);
        if (osize > 0) {
            try packUintIn(out, alloc, t.out.val, osize);
        }
        const tsize = try packDelta(out, alloc, node_start, t.addr);
        const cidx = commonIdx(t.inp, 0b11_1111);
        if (cidx == 0) {
            try out.append(alloc, t.inp);
        }
        let ps = PackSizes.init();
        ps.setTransitionPackSize(tsize);
        ps.setOutputPackSize(osize);
        try out.append(alloc, ps.raw);
        const tag_byte: u8 = 0b10_000000 | cidx;
        try out.append(alloc, tag_byte);
        return out.items.len - 1;
    }

    // General case: StateAnyTrans
    const node_start = out.items.len;
    const ntrans = node.trans.items.len;

    // Determine max transition delta byte width and max output byte width
    let max_tsize: u8 = 0;
    let max_osize: u8 = if (node.is_final && !node.final_output.isZero()) packSize(node.final_output.val) else 0;
    for (i of 0..ntrans) {
        const t = node.trans.items[i];
        const ts = packDeltaSize(node_start, t.addr);
        if (ts > max_tsize) max_tsize = ts;
        if (!t.out.isZero()) {
            const os = packSize(t.out.val);
            if (os > max_osize) max_osize = os;
        }
    }

    // 1. Final output (if final and max_osize > 0)
    if (node.is_final && max_osize > 0) {
        try packUintIn(out, alloc, node.final_output.val, max_osize);
    }

    // 2. Transition outputs (if max_osize > 0)
    if (max_osize > 0) {
        for (i of 0..ntrans) {
            try packUintIn(out, alloc, node.trans.items[i].out.val, max_osize);
        }
    }

    // 3. Transition delta addresses
    if (max_tsize > 0) {
        for (i of 0..ntrans) {
            try packDeltaIn(out, alloc, node_start, node.trans.items[i].addr, max_tsize);
        }
    }

    // 4. Transition input bytes (sorted ascending)
    for (i of 0..ntrans) {
        try out.append(alloc, node.trans.items[i].inp);
    }

    // 5. Optional 256-byte direct transition lookup index when ntrans > TRANS_INDEX_THRESHOLD
    if (ntrans > TRANS_INDEX_THRESHOLD) {
        let idx_table: [256]u8 = undefined;
        for (k of 0..256) {
            idx_table[k] = 255;
        }
        for (i of 0..ntrans) {
            idx_table[@as(usize, node.trans.items[i].inp)] = @intCast(i);
        }
        try out.appendSlice(alloc, &idx_table);
    }

    // 6. Optional ntrans byte (when ntrans == 1 or ntrans >= 64 and ntrans < 256)
    let short_n: u8 = 0;
    if (ntrans == 256) {
        short_n = 0;
    } else if (ntrans >= 2 && ntrans <= 63) {
        short_n = @intCast(ntrans);
    } else if (ntrans == 0) {
        // 0 transitions with non-zero final_output: use extended ntrans byte = 0 with short_n = 1
        try out.append(alloc, 0);
        short_n = 1;
    } else {
        try out.append(alloc, @intCast(ntrans));
        short_n = 1;
    }

    // 7. PackSizes byte
    let ps = PackSizes.init();
    ps.setTransitionPackSize(max_tsize);
    ps.setOutputPackSize(max_osize);
    try out.append(alloc, ps.raw);

    // 8. StateAnyTrans tag byte (bit 7 = 0, bit 6 = is_final, bits 0..5 = short_n)
    let tag_byte: u8 = short_n & 0b00_111111;
    if (node.is_final) tag_byte |= 0b01_000000;
    try out.append(alloc, tag_byte);

    return out.items.len - 1;
}
