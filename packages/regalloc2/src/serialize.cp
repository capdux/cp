// Binary and structured text serialization/deserialization for regalloc2 IR, MachineEnv, and Output.
// Ported from `crates.io/regalloc2@0.15.4/src/serialize.rs` and serde derives across `lib.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Block, Inst, InstRange } from "./entity_index.cp";
import {
    Allocation,
    DebugLocation,
    DebugValueLabel,
    Edit,
    Function,
    IonStats,
    MachineEnv,
    Operand,
    Output,
    PReg,
    PRegSet,
    ProgPoint,
    ProgPointEdit,
    RegClass,
    VReg,
} from "./types.cp";
import { Func, InstData, InstOpcode, SerializableFunction } from "./func_builder.cp";

pub const SERIALIZE_MAGIC: [4]u8 = [0x52, 0x41, 0x32, 0x00]; // "RA2\0"
pub const SERIALIZE_VERSION: u32 = 1;

/// Error returned during binary deserialization of regalloc2 structures.
pub enum DeserializeErrorKind: u8 {
    None = 0,
    UnexpectedEof = 1,
    InvalidMagic = 2,
    UnsupportedVersion = 3,
    InvalidEnumTag = 4,
    InvalidData = 5,
    OutOfMemory = 6,
}

pub struct DeserializeError {
    pub kind: DeserializeErrorKind = DeserializeErrorKind.None,
    pub offset: usize = 0,

    pub static fn ok(): DeserializeError {
        return DeserializeError { kind: DeserializeErrorKind.None, offset: 0 };
    }

    pub fn isOk(): bool {
        return _.kind == DeserializeErrorKind.None;
    }

    pub static fn fail(kind: DeserializeErrorKind, offset: usize): DeserializeError {
        return DeserializeError { kind: kind, offset: offset };
    }
}

/// Little-endian binary writer appending into a byte buffer.
pub struct BinaryWriter {
    pub buf: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator),

    pub static fn init(): BinaryWriter {
        return BinaryWriter {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn bytes(): []const u8 {
        return _.buf.items;
    }

    pub fn writeU8(*_, alloc: std.mem.Allocator, v: u8): !void {
        if (_.buf.buf.len == 0) {
            _.buf.alloc = alloc;
        }
        try _.buf.push(v);
    }

    pub fn writeBool(*_, alloc: std.mem.Allocator, v: bool): !void {
        if (_.buf.buf.len == 0) {
            _.buf.alloc = alloc;
        }
        try _.buf.push(if (v) @as(u8, 1) else @as(u8, 0));
    }

    pub fn writeU32(*_, alloc: std.mem.Allocator, v: u32): !void {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, std.builtin.Endian.little);
        if (_.buf.buf.len == 0) {
            _.buf.alloc = alloc;
        }
        try _.buf.appendSlice(&tmp);
    }

    pub fn writeU64(*_, alloc: std.mem.Allocator, v: u64): !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, std.builtin.Endian.little);
        if (_.buf.buf.len == 0) {
            _.buf.alloc = alloc;
        }
        try _.buf.appendSlice(&tmp);
    }

    pub fn writeSlice(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (_.buf.buf.len == 0) {
            _.buf.alloc = alloc;
        }
        try _.buf.appendSlice(data);
    }

    pub fn writePRegSet(*_, alloc: std.mem.Allocator, set: PRegSet): !void {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            try _.writeU64(alloc, set.bits[i]);
        }
    }

    pub fn writeMachineEnv(*_, alloc: std.mem.Allocator, env: *const MachineEnv): !void {
        let i: usize = 0;
        while (i < 3) : (i += 1) {
            try _.writePRegSet(alloc, env.preferred_regs_by_class[i]);
        }
        i = 0;
        while (i < 3) : (i += 1) {
            try _.writePRegSet(alloc, env.non_preferred_regs_by_class[i]);
        }
        i = 0;
        while (i < 3) : (i += 1) {
            if (sc := env.scratch_by_class[i]) {
                try _.writeBool(alloc, true);
                try _.writeU8(alloc, sc.bits);
            } else {
                try _.writeBool(alloc, false);
            }
        }
        try _.writeU32(alloc, @intCast(env.fixed_stack_slots.items.len));
        for (slot of env.fixed_stack_slots.items) {
            try _.writeU8(alloc, slot.bits);
        }
    }

    pub fn writeFunc(*_, alloc: std.mem.Allocator, f: *const Func): !void {
        try _.writeU32(alloc, f.entry_block_id.raw);
        try _.writeU32(alloc, @intCast(f.num_vregs));
        try _.writeU32(alloc, @intCast(f.spillslot_sizes[0]));
        try _.writeU32(alloc, @intCast(f.spillslot_sizes[1]));
        try _.writeU32(alloc, @intCast(f.spillslot_sizes[2]));
        try _.writeBool(alloc, f.multi_spillslot_last);
        try _.writeBool(alloc, f.allow_multi_defs);

        try _.writeU32(alloc, @intCast(f.insts.items.len));
        for (inst of f.insts.items) {
            try _.writeU8(alloc, @intFromEnum(inst.op));
            try _.writeU32(alloc, @intCast(inst.operands.items.len));
            for (op of inst.operands.items) {
                try _.writeU64(alloc, op.bits);
            }
            try _.writePRegSet(alloc, inst.clobbers);
        }

        try _.writeU32(alloc, @intCast(f.blocks.items.len));
        let bi: usize = 0;
        while (bi < f.blocks.items.len) : (bi += 1) {
            const r = f.blocks.items[bi];
            try _.writeU32(alloc, r.start.raw);
            try _.writeU32(alloc, r.end.raw);

            const preds = f.block_preds.items[bi].items;
            try _.writeU32(alloc, @intCast(preds.len));
            for (p of preds) {
                try _.writeU32(alloc, p.raw);
            }

            const succs = f.block_succs.items[bi].items;
            try _.writeU32(alloc, @intCast(succs.len));
            for (s of succs) {
                try _.writeU32(alloc, s.raw);
            }

            const pin = f.block_params_in.items[bi].items;
            try _.writeU32(alloc, @intCast(pin.len));
            for (vr of pin) {
                try _.writeU32(alloc, vr.bits);
            }

            const pout = f.block_params_out.items[bi].items;
            try _.writeU32(alloc, @intCast(pout.len));
            for (slist of pout) {
                try _.writeU32(alloc, @intCast(slist.items.len));
                for (vr of slist.items) {
                    try _.writeU32(alloc, vr.bits);
                }
            }

            const is_cold = bi < f.cold_blocks.items.len and f.cold_blocks.items[bi];
            try _.writeBool(alloc, is_cold);
        }

        try _.writeU32(alloc, @intCast(f.debug_value_labels.items.len));
        for (lbl of f.debug_value_labels.items) {
            try _.writeU32(alloc, lbl.vreg.bits);
            try _.writeU32(alloc, lbl.start.raw);
            try _.writeU32(alloc, lbl.end.raw);
            try _.writeU32(alloc, lbl.label);
        }
    }

    pub fn writeOutput(*_, alloc: std.mem.Allocator, out: *const Output): !void {
        try _.writeSlice(alloc, &SERIALIZE_MAGIC);
        try _.writeU32(alloc, SERIALIZE_VERSION);
        try _.writeU32(alloc, @intCast(out.num_spillslots));

        try _.writeU32(alloc, @intCast(out.edits.items.len));
        for (pe of out.edits.items) {
            try _.writeU32(alloc, pe.pos.toIndex());
            try _.writeU32(alloc, pe.edit.src.rawBits());
            try _.writeU32(alloc, pe.edit.dst.rawBits());
        }

        try _.writeU32(alloc, @intCast(out.allocs.items.len));
        for (a of out.allocs.items) {
            try _.writeU32(alloc, a.rawBits());
        }

        try _.writeU32(alloc, @intCast(out.inst_alloc_offsets.items.len));
        for (off of out.inst_alloc_offsets.items) {
            try _.writeU32(alloc, off);
        }

        try _.writeU32(alloc, @intCast(out.debug_locations.items.len));
        for (dl of out.debug_locations.items) {
            try _.writeU32(alloc, dl.label);
            try _.writeU32(alloc, dl.start.toIndex());
            try _.writeU32(alloc, dl.end.toIndex());
            try _.writeU32(alloc, dl.alloc.rawBits());
        }
    }
}

/// Little-endian binary reader over an immutable byte slice.
pub struct BinaryReader {
    pub data: []const u8 = &.{},
    pub pos: usize = 0,

    pub static fn init(data: []const u8): BinaryReader {
        return BinaryReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn readU8(*_): u8? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readBool(*_): bool? {
        const b = _.readU8() orelse return null;
        return b != 0;
    }

    pub fn readU32(*_): u32? {
        if (_.pos + 4 > _.data.len) {
            return null;
        }
        const slice = _.data[_.pos .. _.pos + 4];
        _.pos += 4;
        return std.mem.readInt(u32, slice[0..4], std.builtin.Endian.little);
    }

    pub fn readU64(*_): u64? {
        if (_.pos + 8 > _.data.len) {
            return null;
        }
        const slice = _.data[_.pos .. _.pos + 8];
        _.pos += 8;
        return std.mem.readInt(u64, slice[0..8], std.builtin.Endian.little);
    }

    pub fn readPRegSet(*_): PRegSet? {
        let out = PRegSet.empty();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            out.bits[i] = _.readU64() orelse return null;
        }
        return out;
    }

    pub fn readMachineEnv(*_, alloc: std.mem.Allocator): !struct { env: MachineEnv, err: DeserializeError } {
        let env = MachineEnv {
            fixed_stack_slots: ManagedVec<PReg>.init(alloc),
        };
        errdefer env.deinit(alloc);

        let i: usize = 0;
        while (i < 3) : (i += 1) {
            env.preferred_regs_by_class[i] = _.readPRegSet() orelse
                return .{ .env = MachineEnv.empty(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        }
        i = 0;
        while (i < 3) : (i += 1) {
            env.non_preferred_regs_by_class[i] = _.readPRegSet() orelse
                return .{ .env = MachineEnv.empty(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        }
        i = 0;
        while (i < 3) : (i += 1) {
            const has_sc = _.readBool() orelse
                return .{ .env = MachineEnv.empty(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            if (has_sc) {
                let bits = _.readU8() orelse
                    return .{ .env = MachineEnv.empty(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                env.scratch_by_class[i] = PReg { bits: bits };
            }
        }
        const n_fixed = _.readU32() orelse
            return .{ .env = MachineEnv.empty(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        let fi: u32 = 0;
        while (fi < n_fixed) : (fi += 1) {
            let bits = _.readU8() orelse
                return .{ .env = MachineEnv.empty(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            try env.fixed_stack_slots.push(PReg { bits: bits });
        }
        return .{ .env = env, .err = DeserializeError.ok() };
    }

    pub fn readFunc(*_, alloc: std.mem.Allocator): !struct { func: Func, err: DeserializeError } {
        let f = Func {
            insts: ManagedVec<InstData>.init(alloc),
            blocks: ManagedVec<InstRange>.init(alloc),
            block_preds: ManagedVec<ManagedVec<Block> >.init(alloc),
            block_succs: ManagedVec<ManagedVec<Block> >.init(alloc),
            block_params_in: ManagedVec<ManagedVec<VReg> >.init(alloc),
            block_params_out: ManagedVec<ManagedVec<ManagedVec<VReg> > >.init(alloc),
            debug_value_labels: ManagedVec<DebugValueLabel>.init(alloc),
            cold_blocks: ManagedVec<bool>.init(alloc),
        };
        errdefer f.deinit(alloc);

        const entry_raw = _.readU32() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        f.entry_block_id = Block.fromRaw(entry_raw);
        f.num_vregs = @as(usize, _.readU32() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) });

        let ci: usize = 0;
        while (ci < 3) : (ci += 1) {
            f.spillslot_sizes[ci] = @as(usize, _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) });
        }
        f.multi_spillslot_last = _.readBool() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        f.allow_multi_defs = _.readBool() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };

        const n_insts = _.readU32() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        let ii: u32 = 0;
        while (ii < n_insts) : (ii += 1) {
            const op_tag = _.readU8() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            if (op_tag > 2) {
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.InvalidEnumTag, _.pos) };
            }
            const opc: InstOpcode = @enumFromInt(op_tag);
            let idata = InstData {
                op: opc,
                operands: ManagedVec<Operand>.init(alloc),
            };
            errdefer idata.deinit(alloc);

            const n_ops = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            let oi: u32 = 0;
            while (oi < n_ops) : (oi += 1) {
                const raw_op = _.readU64() orelse
                    return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                try idata.operands.push(Operand { bits: raw_op });
            }
            idata.clobbers = _.readPRegSet() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            try f.insts.push(idata);
        }

        const n_blocks = _.readU32() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        let bi: u32 = 0;
        while (bi < n_blocks) : (bi += 1) {
            const rs = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            const re = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            try f.blocks.push(InstRange.new(Inst.fromRaw(rs), Inst.fromRaw(re)));

            let preds = ManagedVec<Block>.init(alloc);
            const np = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            let pi: u32 = 0;
            while (pi < np) : (pi += 1) {
                const pb = _.readU32() orelse
                    return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                try preds.push(Block.fromRaw(pb));
            }
            try f.block_preds.push(preds);

            let succs = ManagedVec<Block>.init(alloc);
            const ns = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            let si: u32 = 0;
            while (si < ns) : (si += 1) {
                const sb = _.readU32() orelse
                    return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                try succs.push(Block.fromRaw(sb));
            }
            try f.block_succs.push(succs);

            let pin = ManagedVec<VReg>.init(alloc);
            const npin = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            let pii: u32 = 0;
            while (pii < npin) : (pii += 1) {
                const vb = _.readU32() orelse
                    return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                try pin.push(VReg.fromBits(vb));
            }
            try f.block_params_in.push(pin);

            let pout = ManagedVec<ManagedVec<VReg> >.init(alloc);
            const npout = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            let poi: u32 = 0;
            while (poi < npout) : (poi += 1) {
                let sargs = ManagedVec<VReg>.init(alloc);
                const nsa = _.readU32() orelse
                    return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                let sai: u32 = 0;
                while (sai < nsa) : (sai += 1) {
                    const vb = _.readU32() orelse
                        return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
                    try sargs.push(VReg.fromBits(vb));
                }
                try pout.push(sargs);
            }
            try f.block_params_out.push(pout);

            const cold = _.readBool() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            try f.cold_blocks.push(cold);
        }

        const n_lbl = _.readU32() orelse
            return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
        let li: u32 = 0;
        while (li < n_lbl) : (li += 1) {
            const vb = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            const sraw = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            const eraw = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            const lbl = _.readU32() orelse
                return .{ .func = Func.init(), .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, _.pos) };
            try f.debug_value_labels.push(DebugValueLabel {
                vreg: VReg.fromBits(vb),
                start: Inst.fromRaw(sraw),
                end: Inst.fromRaw(eraw),
                label: lbl,
            });
        }

        return .{ .func = f, .err = DeserializeError.ok() };
    }
}

/// Owned serialized byte buffer with `items` slice and `deinit(alloc)` compatibility.
pub struct SerializedBytes {
    pub buf: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator),
    pub items: []u8 = &.{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
        _.items = &.{};
    }
}

/// Serialize a `SerializableFunction` (`MachineEnv` + `Func`) to binary bytes.
pub fn serializeFunction(alloc: std.mem.Allocator, sf: *const SerializableFunction): !SerializedBytes {
    let w = BinaryWriter {
        buf: ManagedVec<u8>.init(alloc),
    };
    errdefer w.deinit(alloc);
    try w.writeSlice(alloc, &SERIALIZE_MAGIC);
    try w.writeU32(alloc, SERIALIZE_VERSION);
    try w.writeMachineEnv(alloc, &sf.machine_env);
    try w.writeFunc(alloc, &sf.func);
    const items = w.buf.items;
    return SerializedBytes {
        buf: w.buf,
        items: items,
    };
}

/// Deserialize a `SerializableFunction` (`MachineEnv` + `Func`) from binary bytes.
pub fn deserializeFunction(
    alloc: std.mem.Allocator,
    bytes: []const u8,
): !struct { sf: SerializableFunction, err: DeserializeError } {
    let r = BinaryReader.init(bytes);
    if (bytes.len < 8) {
        return .{ .sf = SerializableFunction {}, .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, 0) };
    }
    if (bytes[0] != SERIALIZE_MAGIC[0] or bytes[1] != SERIALIZE_MAGIC[1] or
        bytes[2] != SERIALIZE_MAGIC[2] or bytes[3] != SERIALIZE_MAGIC[3])
    {
        return .{ .sf = SerializableFunction {}, .err = DeserializeError.fail(DeserializeErrorKind.InvalidMagic, 0) };
    }
    r.pos = 4;
    const ver = r.readU32() orelse
        return .{ .sf = SerializableFunction {}, .err = DeserializeError.fail(DeserializeErrorKind.UnexpectedEof, r.pos) };
    if (ver != SERIALIZE_VERSION) {
        return .{ .sf = SerializableFunction {}, .err = DeserializeError.fail(DeserializeErrorKind.UnsupportedVersion, r.pos) };
    }
    const env_res = try r.readMachineEnv(alloc);
    if (!env_res.err.isOk()) {
        return .{ .sf = SerializableFunction {}, .err = env_res.err };
    }
    let env = env_res.env;
    errdefer env.deinit(alloc);

    const func_res = try r.readFunc(alloc);
    if (!func_res.err.isOk()) {
        env.deinit(alloc);
        return .{ .sf = SerializableFunction {}, .err = func_res.err };
    }
    return .{
        .sf = SerializableFunction {
            .machine_env = env,
            .func = func_res.func,
        },
        .err = DeserializeError.ok(),
    };
}
