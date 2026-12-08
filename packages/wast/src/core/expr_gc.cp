// WebAssembly GC (`0xfb`), Bulk Memory / Saturation (`0xfc`), Threads / Atomics (`0xfe`),
// Reference Types, Exception Handling, and Stack Switching opcode tables.
// Ported from crates.io/wast@264.0.0 src/core/expr.rs.

import { Span } from "../error.cp";
import { Index } from "../token.cp";
import { RefType, HeapType } from "./types.cp";

const std = @import("std");

/// Immediate format for `0xfb` (GC) instructions.
pub enum GcImmKind {
    None,
    TypeIdx,
    StructField,
    ArrayNewFixed,
    ArrayNewData,
    ArrayNewElem,
    ArrayCopy,
    ArrayInitData,
    ArrayInitElem,
    RefType,
    BrOnCast,
}

/// Metadata for a single GC (`0xfb`) instruction.
pub struct GcOpInfo {
    pub sub_opcode: u32,
    pub imm: GcImmKind,
}

/// Looks up a WebAssembly GC (`0xfb`) instruction by mnemonic.
pub fn lookupGcOp(name: []const u8): GcOpInfo? {
    if (std.mem.eql(u8, name, "struct.new")) return GcOpInfo { sub_opcode: 0x00, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "struct.new_default")) return GcOpInfo { sub_opcode: 0x01, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "struct.get")) return GcOpInfo { sub_opcode: 0x02, imm: GcImmKind.StructField };
    if (std.mem.eql(u8, name, "struct.get_s")) return GcOpInfo { sub_opcode: 0x03, imm: GcImmKind.StructField };
    if (std.mem.eql(u8, name, "struct.get_u")) return GcOpInfo { sub_opcode: 0x04, imm: GcImmKind.StructField };
    if (std.mem.eql(u8, name, "struct.set")) return GcOpInfo { sub_opcode: 0x05, imm: GcImmKind.StructField };

    if (std.mem.eql(u8, name, "array.new")) return GcOpInfo { sub_opcode: 0x06, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.new_default")) return GcOpInfo { sub_opcode: 0x07, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.new_fixed")) return GcOpInfo { sub_opcode: 0x08, imm: GcImmKind.ArrayNewFixed };
    if (std.mem.eql(u8, name, "array.new_data")) return GcOpInfo { sub_opcode: 0x09, imm: GcImmKind.ArrayNewData };
    if (std.mem.eql(u8, name, "array.new_elem")) return GcOpInfo { sub_opcode: 0x0a, imm: GcImmKind.ArrayNewElem };
    if (std.mem.eql(u8, name, "array.get")) return GcOpInfo { sub_opcode: 0x0b, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.get_s")) return GcOpInfo { sub_opcode: 0x0c, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.get_u")) return GcOpInfo { sub_opcode: 0x0d, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.set")) return GcOpInfo { sub_opcode: 0x0e, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.len")) return GcOpInfo { sub_opcode: 0x0f, imm: GcImmKind.None };
    if (std.mem.eql(u8, name, "array.fill")) return GcOpInfo { sub_opcode: 0x10, imm: GcImmKind.TypeIdx };
    if (std.mem.eql(u8, name, "array.copy")) return GcOpInfo { sub_opcode: 0x11, imm: GcImmKind.ArrayCopy };
    if (std.mem.eql(u8, name, "array.init_data")) return GcOpInfo { sub_opcode: 0x12, imm: GcImmKind.ArrayInitData };
    if (std.mem.eql(u8, name, "array.init_elem")) return GcOpInfo { sub_opcode: 0x13, imm: GcImmKind.ArrayInitElem };

    if (std.mem.eql(u8, name, "ref.test")) return GcOpInfo { sub_opcode: 0x14, imm: GcImmKind.RefType };
    if (std.mem.eql(u8, name, "ref.cast")) return GcOpInfo { sub_opcode: 0x16, imm: GcImmKind.RefType };
    if (std.mem.eql(u8, name, "br_on_cast")) return GcOpInfo { sub_opcode: 0x18, imm: GcImmKind.BrOnCast };
    if (std.mem.eql(u8, name, "br_on_cast_fail")) return GcOpInfo { sub_opcode: 0x19, imm: GcImmKind.BrOnCast };

    if (std.mem.eql(u8, name, "any.convert_extern")) return GcOpInfo { sub_opcode: 0x1a, imm: GcImmKind.None };
    if (std.mem.eql(u8, name, "extern.convert_any")) return GcOpInfo { sub_opcode: 0x1b, imm: GcImmKind.None };
    if (std.mem.eql(u8, name, "ref.i31")) return GcOpInfo { sub_opcode: 0x1c, imm: GcImmKind.None };
    if (std.mem.eql(u8, name, "i31.get_s")) return GcOpInfo { sub_opcode: 0x1d, imm: GcImmKind.None };
    if (std.mem.eql(u8, name, "i31.get_u")) return GcOpInfo { sub_opcode: 0x1e, imm: GcImmKind.None };

    return null;
}

/// Immediate format for `0xfc` (Saturation Truncation / Bulk Memory / Table) instructions.
pub enum MiscFcImmKind {
    None,
    MemoryInit,
    DataDrop,
    MemoryCopy,
    MemoryFill,
    TableInit,
    ElemDrop,
    TableCopy,
    TableIdx,
}

/// Metadata for a single `0xfc` prefixed instruction.
pub struct MiscFcOpInfo {
    pub sub_opcode: u32,
    pub imm: MiscFcImmKind,
}

/// Looks up a WebAssembly `0xfc` instruction by mnemonic.
pub fn lookupMiscFcOp(name: []const u8): MiscFcOpInfo? {
    // Non-trapping float-to-int conversions (0x00 .. 0x07)
    if (std.mem.eql(u8, name, "i32.trunc_sat_f32_s")) return MiscFcOpInfo { sub_opcode: 0x00, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i32.trunc_sat_f32_u")) return MiscFcOpInfo { sub_opcode: 0x01, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i32.trunc_sat_f64_s")) return MiscFcOpInfo { sub_opcode: 0x02, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i32.trunc_sat_f64_u")) return MiscFcOpInfo { sub_opcode: 0x03, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i64.trunc_sat_f32_s")) return MiscFcOpInfo { sub_opcode: 0x04, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i64.trunc_sat_f32_u")) return MiscFcOpInfo { sub_opcode: 0x05, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i64.trunc_sat_f64_s")) return MiscFcOpInfo { sub_opcode: 0x06, imm: MiscFcImmKind.None };
    if (std.mem.eql(u8, name, "i64.trunc_sat_f64_u")) return MiscFcOpInfo { sub_opcode: 0x07, imm: MiscFcImmKind.None };

    // Bulk memory & table operations (0x08 .. 0x11)
    if (std.mem.eql(u8, name, "memory.init")) return MiscFcOpInfo { sub_opcode: 0x08, imm: MiscFcImmKind.MemoryInit };
    if (std.mem.eql(u8, name, "data.drop")) return MiscFcOpInfo { sub_opcode: 0x09, imm: MiscFcImmKind.DataDrop };
    if (std.mem.eql(u8, name, "memory.copy")) return MiscFcOpInfo { sub_opcode: 0x0a, imm: MiscFcImmKind.MemoryCopy };
    if (std.mem.eql(u8, name, "memory.fill")) return MiscFcOpInfo { sub_opcode: 0x0b, imm: MiscFcImmKind.MemoryFill };
    if (std.mem.eql(u8, name, "table.init")) return MiscFcOpInfo { sub_opcode: 0x0c, imm: MiscFcImmKind.TableInit };
    if (std.mem.eql(u8, name, "elem.drop")) return MiscFcOpInfo { sub_opcode: 0x0d, imm: MiscFcImmKind.ElemDrop };
    if (std.mem.eql(u8, name, "table.copy")) return MiscFcOpInfo { sub_opcode: 0x0e, imm: MiscFcImmKind.TableCopy };
    if (std.mem.eql(u8, name, "table.grow")) return MiscFcOpInfo { sub_opcode: 0x0f, imm: MiscFcImmKind.TableIdx };
    if (std.mem.eql(u8, name, "table.size")) return MiscFcOpInfo { sub_opcode: 0x10, imm: MiscFcImmKind.TableIdx };
    if (std.mem.eql(u8, name, "table.fill")) return MiscFcOpInfo { sub_opcode: 0x11, imm: MiscFcImmKind.TableIdx };

    return null;
}

/// Immediate format for `0xfe` (Threads / Atomics) instructions.
pub enum AtomicImmKind {
    Fence,
    MemArg,
}

/// Metadata for a single `0xfe` atomic instruction.
pub struct AtomicOpInfo {
    pub sub_opcode: u32,
    pub imm: AtomicImmKind,
    pub natural_align: u64,
}

/// Looks up a WebAssembly Threads/Atomics (`0xfe`) instruction by mnemonic.
pub fn lookupAtomicOp(name: []const u8): AtomicOpInfo? {
    if (std.mem.eql(u8, name, "memory.atomic.notify")) return atomicMem(0x00, 4);
    if (std.mem.eql(u8, name, "memory.atomic.wait32")) return atomicMem(0x01, 4);
    if (std.mem.eql(u8, name, "memory.atomic.wait64")) return atomicMem(0x02, 8);
    if (std.mem.eql(u8, name, "atomic.fence")) return AtomicOpInfo { sub_opcode: 0x03, imm: AtomicImmKind.Fence, natural_align: 0 };

    if (std.mem.eql(u8, name, "i32.atomic.load")) return atomicMem(0x10, 4);
    if (std.mem.eql(u8, name, "i64.atomic.load")) return atomicMem(0x11, 8);
    if (std.mem.eql(u8, name, "i32.atomic.load8_u")) return atomicMem(0x12, 1);
    if (std.mem.eql(u8, name, "i32.atomic.load16_u")) return atomicMem(0x13, 2);
    if (std.mem.eql(u8, name, "i64.atomic.load8_u")) return atomicMem(0x14, 1);
    if (std.mem.eql(u8, name, "i64.atomic.load16_u")) return atomicMem(0x15, 2);
    if (std.mem.eql(u8, name, "i64.atomic.load32_u")) return atomicMem(0x16, 4);

    if (std.mem.eql(u8, name, "i32.atomic.store")) return atomicMem(0x17, 4);
    if (std.mem.eql(u8, name, "i64.atomic.store")) return atomicMem(0x18, 8);
    if (std.mem.eql(u8, name, "i32.atomic.store8")) return atomicMem(0x19, 1);
    if (std.mem.eql(u8, name, "i32.atomic.store16")) return atomicMem(0x1a, 2);
    if (std.mem.eql(u8, name, "i64.atomic.store8")) return atomicMem(0x1b, 1);
    if (std.mem.eql(u8, name, "i64.atomic.store16")) return atomicMem(0x1c, 2);
    if (std.mem.eql(u8, name, "i64.atomic.store32")) return atomicMem(0x1d, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.add")) return atomicMem(0x1e, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.add")) return atomicMem(0x1f, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.add_u")) return atomicMem(0x20, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.add_u")) return atomicMem(0x21, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.add_u")) return atomicMem(0x22, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.add_u")) return atomicMem(0x23, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.add_u")) return atomicMem(0x24, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.sub")) return atomicMem(0x25, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.sub")) return atomicMem(0x26, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.sub_u")) return atomicMem(0x27, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.sub_u")) return atomicMem(0x28, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.sub_u")) return atomicMem(0x29, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.sub_u")) return atomicMem(0x2a, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.sub_u")) return atomicMem(0x2b, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.and")) return atomicMem(0x2c, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.and")) return atomicMem(0x2d, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.and_u")) return atomicMem(0x2e, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.and_u")) return atomicMem(0x2f, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.and_u")) return atomicMem(0x30, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.and_u")) return atomicMem(0x31, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.and_u")) return atomicMem(0x32, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.or")) return atomicMem(0x33, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.or")) return atomicMem(0x34, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.or_u")) return atomicMem(0x35, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.or_u")) return atomicMem(0x36, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.or_u")) return atomicMem(0x37, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.or_u")) return atomicMem(0x38, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.or_u")) return atomicMem(0x39, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.xor")) return atomicMem(0x3a, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.xor")) return atomicMem(0x3b, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.xor_u")) return atomicMem(0x3c, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.xor_u")) return atomicMem(0x3d, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.xor_u")) return atomicMem(0x3e, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.xor_u")) return atomicMem(0x3f, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.xor_u")) return atomicMem(0x40, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.xchg")) return atomicMem(0x41, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.xchg")) return atomicMem(0x42, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.xchg_u")) return atomicMem(0x43, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.xchg_u")) return atomicMem(0x44, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.xchg_u")) return atomicMem(0x45, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.xchg_u")) return atomicMem(0x46, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.xchg_u")) return atomicMem(0x47, 4);

    if (std.mem.eql(u8, name, "i32.atomic.rmw.cmpxchg")) return atomicMem(0x48, 4);
    if (std.mem.eql(u8, name, "i64.atomic.rmw.cmpxchg")) return atomicMem(0x49, 8);
    if (std.mem.eql(u8, name, "i32.atomic.rmw8.cmpxchg_u")) return atomicMem(0x4a, 1);
    if (std.mem.eql(u8, name, "i32.atomic.rmw16.cmpxchg_u")) return atomicMem(0x4b, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw8.cmpxchg_u")) return atomicMem(0x4c, 1);
    if (std.mem.eql(u8, name, "i64.atomic.rmw16.cmpxchg_u")) return atomicMem(0x4d, 2);
    if (std.mem.eql(u8, name, "i64.atomic.rmw32.cmpxchg_u")) return atomicMem(0x4e, 4);

    return null;
}

fn atomicMem(op: u32, align_val: u64): AtomicOpInfo {
    return AtomicOpInfo {
        sub_opcode: op,
        imm: AtomicImmKind.MemArg,
        natural_align: align_val,
    };
}

/// Catch clause kind for WebAssembly Exception Handling `try_table`.
pub enum CatchKind {
    Catch,
    CatchRef,
    CatchAll,
    CatchAllRef,
}

/// A single catch clause inside a `try_table` instruction.
pub struct TryTableCatch {
    pub kind: CatchKind,
    pub tag: Index,
    pub label: Index,
}

/// `br_on_cast` / `br_on_cast_fail` immediate.
pub struct BrOnCastImm {
    pub label: Index,
    pub from_type: RefType,
    pub to_type: RefType,
}
