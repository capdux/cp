// Incremental minimal FST builder (mirroring fst/src/raw/build.rs and counting_writer.rs).
const std = @import("std");
import { ManagedVec } from "cap:col";

import { appendU32Le, appendU64Le, commonPrefixLen } from "./bytes.cp";
import { CheckSummer } from "./crc32.cp";
import { FstError } from "./error.cp";
import {
    VERSION,
    EMPTY_ADDRESS,
    NONE_ADDRESS,
    CompiledAddr,
    FstType,
    Output,
    Transition,
} from "./types.cp";
import { BuilderNode, compileBuilderNode } from "./node.cp";
import { Registry } from "./registry.cp";

/// Tracks the last pending transition on an unfinished node in the builder stack.
struct LastTransition {
    inp: u8,
    out: Output,
}

/// One level on the builder's unfinished prefix-path stack.
struct BuilderNodeUnfinished {
    node: BuilderNode,
    last: LastTransition?,

    pub static fn init(): BuilderNodeUnfinished {
        return BuilderNodeUnfinished {
            node: BuilderNode.init(),
            last: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.node.deinit(alloc);
    }

    pub fn lastCompiled(*_, alloc: std.mem.Allocator, addr: CompiledAddr): !void {
        if (lt := _.last) {
            try _.node.trans.append(alloc, Transition {
                inp: lt.inp,
                out: lt.out,
                addr: addr,
            });
            _.last = null;
        }
    }

    pub fn addOutputPrefix(*_, prefix: Output) {
        if (_.node.is_final) {
            _.node.final_output = prefix.cat(_.node.final_output);
        }
        for (i of 0.._.node.trans.items.len) {
            _.node.trans.items[i].out = prefix.cat(_.node.trans.items[i].out);
        }
        if (lt := _.last) {
            _.last = LastTransition {
                inp: lt.inp,
                out: prefix.cat(lt.out),
            };
        }
    }
}

/// Stack of unfinished prefix nodes representing the current lexicographical frontier.
struct UnfinishedNodes {
    stack: std.ArrayListUnmanaged(BuilderNodeUnfinished),
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): !UnfinishedNodes {
        let s = ManagedVec<BuilderNodeUnfinished>.init(alloc);
        try s.push(BuilderNodeUnfinished.init());
        return UnfinishedNodes { stack: s, alloc: alloc };
    }

    pub fn deinit(*_) {
        for (i of 0.._.stack.items.len) {
            _.stack.items[i].deinit(_.alloc);
        }
        _.stack.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.stack.items.len;
    }

    pub fn pushEmpty(*_, is_final: bool): !void {
        let u = BuilderNodeUnfinished.init();
        u.node.is_final = is_final;
        try _.stack.append(_.alloc, u);
    }

    pub fn popRoot(*_): BuilderNode {
        std.debug.assert(_.stack.items.len == 1);
        std.debug.assert(_.stack.items[0].last == null);
        const item = _.stack.pop().?;
        return item.node;
    }

    pub fn popFreeze(*_, addr: CompiledAddr): !BuilderNode {
        let popped = _.stack.pop().?;
        try popped.lastCompiled(_.alloc, addr);
        return popped.node;
    }

    pub fn popEmpty(*_): BuilderNode {
        let popped = _.stack.pop().?;
        std.debug.assert(popped.last == null);
        return popped.node;
    }

    pub fn setRootOutput(*_, out: Output) {
        _.stack.items[0].node.is_final = true;
        _.stack.items[0].node.final_output = out;
    }

    pub fn topLastFreeze(*_, addr: CompiledAddr): !void {
        const last_idx = _.stack.items.len - 1;
        try _.stack.items[last_idx].lastCompiled(_.alloc, addr);
    }

    pub fn addSuffix(*_, bs: []const u8, out: Output): !void {
        if (bs.len == 0) return;
        const top_idx = _.stack.items.len - 1;
        std.debug.assert(_.stack.items[top_idx].last == null);
        _.stack.items[top_idx].last = LastTransition {
            inp: bs[0],
            out: out,
        };
        for (i of 1..bs.len) {
            let u = BuilderNodeUnfinished.init();
            u.last = LastTransition {
                inp: bs[i],
                out: Output.zero(),
            };
            try _.stack.append(_.alloc, u);
        }
        try _.pushEmpty(true);
    }

    /// Distributes `out` along the common prefix of length `prefix_len`, pushing remainder down.
    pub fn findCommonPrefixAndSetOutput(*_, prefix_len: usize, out_in: Output): Output {
        let out = out_in;
        for (i of 0..prefix_len) {
            const lt = _.stack.items[i].last.?;
            const common_pre = lt.out.prefix(out);
            const add_prefix = lt.out.sub(common_pre);
            out = out.sub(common_pre);
            _.stack.items[i].last = LastTransition {
                inp: lt.inp,
                out: common_pre,
            };
            if (!add_prefix.isZero()) {
                _.stack.items[i + 1].addOutputPrefix(add_prefix);
            }
        }
        return out;
    }
}

/// Counting + CRC32C-checksumming byte writer for streaming FST v3 serialization.
pub struct CountingWriter {
    pub buf: std.ArrayListUnmanaged(u8),
    pub alloc: std.mem.Allocator,
    pub checksum: CheckSummer,

    pub static fn init(alloc: std.mem.Allocator): CountingWriter {
        return CountingWriter {
            buf: .empty,
            alloc: alloc,
            checksum: CheckSummer.init(),
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn count(): usize {
        return _.buf.items.len;
    }

    pub fn writeSlice(*_, data: []const u8): !void {
        try _.buf.appendSlice(_.alloc, data);
        _.checksum.update(data);
    }

    pub fn writeU32Le(*_, n: u32): !void {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, n, .little);
        try _.writeSlice(&b);
    }

    pub fn writeU64Le(*_, n: u64): !void {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, n, .little);
        try _.writeSlice(&b);
    }

    pub fn maskedChecksum(): u32 {
        return _.checksum.masked();
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.alloc);
    }
}

/// Streaming builder for constructing minimal binary FST v3 transducers in sorted key order.
pub struct RawBuilder {
    pub alloc: std.mem.Allocator,
    pub wtr: CountingWriter,
    unfinished: UnfinishedNodes,
    pub registry: Registry,
    last_key: std.ArrayListUnmanaged(u8),
    has_last: bool,
    last_addr: CompiledAddr,
    key_count: usize,
    finished: bool,

    /// Create an in-memory FST builder with default type tag 0 and 10,000x2 suffix registry.
    pub static fn memory(alloc: std.mem.Allocator): !RawBuilder {
        return RawBuilder.withTypeAndRegistry(alloc, 0, 1024, 2);
    }

    /// Create an FST builder with custom `fst_type` and registry cache geometry.
    pub static fn withTypeAndRegistry(
        alloc: std.mem.Allocator,
        fst_type: FstType,
        registry_size: usize,
        mru_size: usize,
    ): !RawBuilder {
        let wtr = CountingWriter.init(alloc);
        errdefer wtr.deinit();
        // Header bytes 0..8 = VERSION, bytes 8..16 = fst_type
        try wtr.writeU64Le(VERSION);
        try wtr.writeU64Le(fst_type);

        let unfinished = try UnfinishedNodes.init(alloc);
        errdefer unfinished.deinit();
        let reg = try Registry.init(alloc, registry_size, mru_size);
        errdefer reg.deinit();

        return RawBuilder {
            alloc: alloc,
            wtr: wtr,
            unfinished: unfinished,
            registry: reg,
            last_key: .empty,
            has_last: false,
            last_addr: NONE_ADDRESS,
            key_count: 0,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.wtr.deinit();
        _.unfinished.deinit();
        _.registry.deinit();
        _.last_key.deinit(_.alloc);
    }

    pub fn bytesWritten(): usize {
        return _.wtr.count();
    }

    pub fn len(): usize {
        return _.key_count;
    }

    fn checkLastKey(*_, bs: []const u8, check_dupe: bool): FstError!bool {
        if (_.has_last) {
            const ord = std.mem.order(u8, bs, _.last_key.items);
            if (ord == .lt) return FstError.OutOfOrder;
            if (ord == .eq) {
                if (check_dupe) return FstError.DuplicateKey;
                return false;
            }
        }
        _.last_key.clearRetainingCapacity();
        _.last_key.appendSlice(_.alloc, bs) catch return FstError.OutOfMemory;
        _.has_last = true;
        return true;
    }

    /// Adds a key with zero output (for Sets). Duplicate keys are silently ignored.
    pub fn add(*_, bs: []const u8): !void {
        const is_new = try _.checkLastKey(bs, false);
        if (!is_new) return;
        try _.insertOutput(bs, Output.zero());
    }

    /// Inserts a key with a `u64` output value (for Maps). Duplicate or out-of-order keys fail.
    pub fn insert(*_, bs: []const u8, val: u64): !void {
        * = try _.checkLastKey(bs, true);
        try _.insertOutput(bs, Output.new(val));
    }

    fn insertOutput(*_, bs: []const u8, out_in: Output): !void {
        if (bs.len == 0) {
            _.key_count = 1;
            _.unfinished.setRootOutput(out_in);
            return;
        }
        const prefix_len = _.unfinishedCommonPrefix(bs);
        try _.compileFrom(prefix_len);
        const rem_out = _.unfinished.findCommonPrefixAndSetOutput(prefix_len, out_in);
        try _.unfinished.addSuffix(bs[prefix_len..], rem_out);
        _.key_count += 1;
    }

    fn unfinishedCommonPrefix(bs: []const u8): usize {
        let i: usize = 0;
        while (i < bs.len && i < _.unfinished.stack.items.len) {
            const lt_opt = _.unfinished.stack.items[i].last;
            if (lt := lt_opt) {
                if (lt.inp != bs[i]) break;
                i += 1;
            } else {
                break;
            }
        }
        return i;
    }

    fn compileFrom(*_, istate: usize): !void {
        let addr = NONE_ADDRESS;
        while (istate + 1 < _.unfinished.len()) {
            let node = if (addr == NONE_ADDRESS)
                _.unfinished.popEmpty()
            else
                try _.unfinished.popFreeze(addr);
            defer node.deinit(_.alloc);
            addr = try _.compileNode(&node);
        }
        if (addr != NONE_ADDRESS) {
            try _.unfinished.topLastFreeze(addr);
        }
    }

    fn compileNode(*_, node: *const BuilderNode): !CompiledAddr {
        if (node.is_final && node.trans.items.len == 0 && node.final_output.isZero()) {
            return EMPTY_ADDRESS;
        }
        const entry = _.registry.entry(node);
        if (entry.isFound()) {
            return entry.addr;
        }
        const before_len = _.wtr.buf.items.len;
        const compiled_addr = try compileBuilderNode(&_.wtr.buf, _.alloc, _.last_addr, node);
        // Feed newly written node bytes into rolling CRC32C checksum
        _.wtr.checksum.update(_.wtr.buf.items[before_len..]);
        _.last_addr = compiled_addr;
        if (entry.kind == .NotFound) {
            try _.registry.insertAt(entry.slot_index, node, compiled_addr);
        }
        return compiled_addr;
    }

    /// Finalizes the FST binary footer (`len`, `root_addr`, masked `crc32c`) and returns owned bytes.
    pub fn finishBytes(*_): ![]u8 {
        if (!_.finished) {
            try _.compileFrom(0);
            let root_node = _.unfinished.popRoot();
            defer root_node.deinit(_.alloc);
            const root_addr: CompiledAddr = if (_.key_count == 0)
                NONE_ADDRESS
            else
                try _.compileNode(&root_node);

            // Footer: len (u64 LE) + root_addr (u64 LE) + masked CRC32C (u32 LE)
            try _.wtr.writeU64Le(@intCast(_.key_count));
            try _.wtr.writeU64Le(@intCast(root_addr));
            const sum = _.wtr.maskedChecksum();
            try appendU32Le(&_.wtr.buf, _.alloc, sum);
            _.finished = true;
        }
        return _.wtr.toOwnedSlice();
    }
}
