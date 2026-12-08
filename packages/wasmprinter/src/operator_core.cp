// Complete WebAssembly Core instruction disassembler (opcodes 0x00..0xD6 + prefix dispatch).
// Ported from crates.io/wasmprinter@0.264.0 src/operator.rs.

import { BinaryReader } from "./reader.cp";
import { PrintBuffer } from "./print.cp";
import {
    BlockType,
    MemArg,
    ModuleNames,
    readHeapType,
    readValType,
} from "./types.cp";
import { OperandStack, ControlKind, OperatorState, OperatorSeparator } from "./operand_stack.cp";
import { printPrefixedOp } from "./operator_ext.cp";

const std = @import("std");

/// Print a label reference comment `(;=@N;)` when resolving a branch depth.
fn printLabelRef(p: *PrintBuffer, state: *const OperatorState, rel_depth: u32): !void {
    try p.writeSpace();
    try p.writeU32(rel_depth);
    if (lid := state.stack.resolveLabel(rel_depth)) {
        try p.writeStr(" (;@");
        try p.writeU32(lid);
        try p.writeStr(";)");
    }
}

/// Print a function reference using its custom `name` if available, else numeric index.
fn printFuncRef(p: *PrintBuffer, names: *const ModuleNames, idx: u32): !void {
    try p.writeSpace();
    if (nm := names.funcName(idx)) {
        try p.writeName(nm);
    } else {
        try p.writeU32(idx);
    }
}

/// Print a local variable reference using its custom `name` if available, else numeric index.
fn printLocalRef(p: *PrintBuffer, names: *const ModuleNames, func_idx: u32, local_idx: u32): !void {
    try p.writeSpace();
    if (nm := names.localName(func_idx, local_idx)) {
        try p.writeName(nm);
    } else {
        try p.writeU32(local_idx);
    }
}

/// Print a global reference using its custom `name` if available, else numeric index.
fn printGlobalRef(p: *PrintBuffer, names: *const ModuleNames, idx: u32): !void {
    try p.writeSpace();
    if (nm := names.globalName(idx)) {
        try p.writeName(nm);
    } else {
        try p.writeU32(idx);
    }
}

/// Print a table reference using its custom `name` if available, else numeric index.
fn printTableRef(p: *PrintBuffer, names: *const ModuleNames, idx: u32): !void {
    try p.writeSpace();
    if (nm := names.tableName(idx)) {
        try p.writeName(nm);
    } else {
        try p.writeU32(idx);
    }
}

/// Print a tag reference using its custom `name` if available, else numeric index.
fn printTagRef(p: *PrintBuffer, names: *const ModuleNames, idx: u32): !void {
    try p.writeSpace();
    if (nm := names.tagName(idx)) {
        try p.writeName(nm);
    } else {
        try p.writeU32(idx);
    }
}

/// Decode and print a complete WebAssembly expression (function body or constant init expr) until matching `end`.
pub fn printExpression(
    r: *BinaryReader,
    p: *PrintBuffer,
    names: *const ModuleNames,
    state: *OperatorState,
    inline_expr: bool,
): !void {
    * = try state.stack.pushFrame(ControlKind.Function, 0, 0);
    let first = true;

    while (!r.eof()) {
        const op_offset = r.originalOffset();
        const opcode = try r.readByte();

        // Handle `end` (0x0b)
        if (opcode == 0x0b) {
            const popped = state.stack.popFrame();
            if (state.stack.depth() == 0) {
                break;
            }
            p.dedent();
            if (!inline_expr) {
                try p.writeIndent();
                try p.writeKeyword("end");
                if (f := popped) {
                    if (f.kind != ControlKind.Function) {
                        try p.writeStr(" ;; label = @");
                        try p.writeU32(f.label_id);
                    }
                }
                try p.newlineWithOffset(op_offset);
            } else {
                if (!first) try p.writeSpace();
                try p.writeKeyword("end");
            }
            first = false;
            continue;
        }

        // Handle `else` (0x05)
        if (opcode == 0x05) {
            * = state.stack.enterElse();
            if (!inline_expr) {
                p.dedent();
                try p.writeIndent();
                try p.writeKeyword("else");
                try p.newlineWithOffset(op_offset);
                p.indent();
            } else {
                if (!first) try p.writeSpace();
                try p.writeKeyword("else");
            }
            first = false;
            continue;
        }

        if (!inline_expr) {
            try p.writeIndent();
        } else if (!first) {
            try p.writeSpace();
        }
        first = false;

        try printSingleOp(opcode, r, p, names, state, inline_expr);

        if (!inline_expr) {
            try p.newlineWithOffset(op_offset);
        }
    }
}

/// Decode and print a single WebAssembly instruction (excluding `else` and `end`, handled by `printExpression`).
pub fn printSingleOp(
    opcode: u8,
    r: *BinaryReader,
    p: *PrintBuffer,
    names: *const ModuleNames,
    state: *OperatorState,
    inline_expr: bool,
): !void {
    switch (opcode) {
        // Control flow
        0x00 => {
            try p.writeKeyword("unreachable");
            state.stack.markUnreachable();
        },
        0x01 => try p.writeKeyword("nop"),
        0x02 => {
            const bt = try BlockType.read(r);
            const lid = try state.stack.pushFrame(ControlKind.Block, 0, 0);
            try p.writeKeyword("block");
            try p.writeStr(" ;; label = @");
            try p.writeU32(lid);
            try bt.print(p);
            if (!inline_expr) p.indent();
        },
        0x03 => {
            const bt = try BlockType.read(r);
            const lid = try state.stack.pushFrame(ControlKind.Loop, 0, 0);
            try p.writeKeyword("loop");
            try p.writeStr(" ;; label = @");
            try p.writeU32(lid);
            try bt.print(p);
            if (!inline_expr) p.indent();
        },
        0x04 => {
            const bt = try BlockType.read(r);
            const lid = try state.stack.pushFrame(ControlKind.If, 0, 0);
            try p.writeKeyword("if");
            try p.writeStr(" ;; label = @");
            try p.writeU32(lid);
            try bt.print(p);
            if (!inline_expr) p.indent();
        },
        0x08 => {
            const tag_idx = try r.readVarU32();
            try p.writeKeyword("throw");
            try printTagRef(p, names, tag_idx);
        },
        0x0a => try p.writeKeyword("throw_ref"),
        0x0c => {
            const depth = try r.readVarU32();
            try p.writeKeyword("br");
            try printLabelRef(p, state, depth);
        },
        0x0d => {
            const depth = try r.readVarU32();
            try p.writeKeyword("br_if");
            try printLabelRef(p, state, depth);
        },
        0x0e => {
            const count = try r.readVarU32();
            try p.writeKeyword("br_table");
            let i: u32 = 0;
            while (i < count) {
                const target = try r.readVarU32();
                try printLabelRef(p, state, target);
                i += 1;
            }
            const default_target = try r.readVarU32();
            try printLabelRef(p, state, default_target);
        },
        0x0f => try p.writeKeyword("return"),
        0x10 => {
            const func_idx = try r.readVarU32();
            try p.writeKeyword("call");
            try printFuncRef(p, names, func_idx);
        },
        0x11 => {
            const type_idx = try r.readVarU32();
            const table_idx = try r.readVarU32();
            try p.writeKeyword("call_indirect");
            if (table_idx != 0) try printTableRef(p, names, table_idx);
            try p.writeStr(" (");
            try p.writeKeyword("type");
            try p.writeSpace();
            try p.writeU32(type_idx);
            try p.writeStr(")");
        },
        0x12 => {
            const func_idx = try r.readVarU32();
            try p.writeKeyword("return_call");
            try printFuncRef(p, names, func_idx);
        },
        0x13 => {
            const type_idx = try r.readVarU32();
            const table_idx = try r.readVarU32();
            try p.writeKeyword("return_call_indirect");
            if (table_idx != 0) try printTableRef(p, names, table_idx);
            try p.writeStr(" (");
            try p.writeKeyword("type");
            try p.writeSpace();
            try p.writeU32(type_idx);
            try p.writeStr(")");
        },
        0x14 => {
            const type_idx = try r.readVarU32();
            try p.writeKeyword("call_ref");
            try p.writeSpace();
            try p.writeU32(type_idx);
        },
        0x15 => {
            const type_idx = try r.readVarU32();
            try p.writeKeyword("return_call_ref");
            try p.writeSpace();
            try p.writeU32(type_idx);
        },
        // Parametric
        0x1a => {
            try p.writeKeyword("drop");
            state.stack.applyEffect(1, 0);
        },
        0x1b => {
            try p.writeKeyword("select");
            state.stack.applyEffect(3, 1);
        },
        0x1c => {
            const cnt = try r.readVarU32();
            try p.writeKeyword("select");
            if (cnt > 0) {
                try p.writeStr(" (");
                try p.writeKeyword("result");
                let i: u32 = 0;
                while (i < cnt) {
                    const vt = try readValType(r);
                    try p.writeSpace();
                    try vt.print(p);
                    i += 1;
                }
                try p.writeStr(")");
            }
        },
        // Variable access
        0x20 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("local.get");
            try printLocalRef(p, names, state.func_index, idx);
            state.stack.applyEffect(0, 1);
        },
        0x21 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("local.set");
            try printLocalRef(p, names, state.func_index, idx);
            state.stack.applyEffect(1, 0);
        },
        0x22 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("local.tee");
            try printLocalRef(p, names, state.func_index, idx);
            state.stack.applyEffect(1, 1);
        },
        0x23 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("global.get");
            try printGlobalRef(p, names, idx);
            state.stack.applyEffect(0, 1);
        },
        0x24 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("global.set");
            try printGlobalRef(p, names, idx);
            state.stack.applyEffect(1, 0);
        },
        0x25 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("table.get");
            try printTableRef(p, names, idx);
        },
        0x26 => {
            const idx = try r.readVarU32();
            try p.writeKeyword("table.set");
            try printTableRef(p, names, idx);
        },
        // Memory loads & stores
        0x28 => try printMemOp("i32.load", 2, r, p),
        0x29 => try printMemOp("i64.load", 3, r, p),
        0x2a => try printMemOp("f32.load", 2, r, p),
        0x2b => try printMemOp("f64.load", 3, r, p),
        0x2c => try printMemOp("i32.load8_s", 0, r, p),
        0x2d => try printMemOp("i32.load8_u", 0, r, p),
        0x2e => try printMemOp("i32.load16_s", 1, r, p),
        0x2f => try printMemOp("i32.load16_u", 1, r, p),
        0x30 => try printMemOp("i64.load8_s", 0, r, p),
        0x31 => try printMemOp("i64.load8_u", 0, r, p),
        0x32 => try printMemOp("i64.load16_s", 1, r, p),
        0x33 => try printMemOp("i64.load16_u", 1, r, p),
        0x34 => try printMemOp("i64.load32_s", 2, r, p),
        0x35 => try printMemOp("i64.load32_u", 2, r, p),
        0x36 => try printMemOp("i32.store", 2, r, p),
        0x37 => try printMemOp("i64.store", 3, r, p),
        0x38 => try printMemOp("f32.store", 2, r, p),
        0x39 => try printMemOp("f64.store", 3, r, p),
        0x3a => try printMemOp("i32.store8", 0, r, p),
        0x3b => try printMemOp("i32.store16", 1, r, p),
        0x3c => try printMemOp("i64.store8", 0, r, p),
        0x3d => try printMemOp("i64.store16", 1, r, p),
        0x3e => try printMemOp("i64.store32", 2, r, p),
        0x3f => {
            const mem = try r.readVarU32();
            try p.writeKeyword("memory.size");
            if (mem != 0) { try p.writeSpace(); try p.writeU32(mem); }
        },
        0x40 => {
            const mem = try r.readVarU32();
            try p.writeKeyword("memory.grow");
            if (mem != 0) { try p.writeSpace(); try p.writeU32(mem); }
        },
        // Constants
        0x41 => {
            const v = try r.readVarI32();
            try p.writeKeyword("i32.const");
            try p.writeSpace();
            try p.writeI32(v);
            state.stack.applyEffect(0, 1);
        },
        0x42 => {
            const v = try r.readVarI64();
            try p.writeKeyword("i64.const");
            try p.writeSpace();
            try p.writeI64(v);
            state.stack.applyEffect(0, 1);
        },
        0x43 => {
            const bits = try r.readF32Bits();
            try p.writeKeyword("f32.const");
            try p.writeSpace();
            try p.writeF32(bits);
            state.stack.applyEffect(0, 1);
        },
        0x44 => {
            const bits = try r.readF64Bits();
            try p.writeKeyword("f64.const");
            try p.writeSpace();
            try p.writeF64(bits);
            state.stack.applyEffect(0, 1);
        },
        // Reference instructions
        0xd0 => {
            const ht = try readHeapType(r);
            try p.writeKeyword("ref.null");
            try p.writeSpace();
            try ht.print(p);
        },
        0xd1 => try p.writeKeyword("ref.is_null"),
        0xd2 => {
            const fidx = try r.readVarU32();
            try p.writeKeyword("ref.func");
            try printFuncRef(p, names, fidx);
        },
        0xd3 => try p.writeKeyword("ref.eq"),
        0xd4 => try p.writeKeyword("ref.as_non_null"),
        0xd5 => {
            const depth = try r.readVarU32();
            try p.writeKeyword("br_on_null");
            try printLabelRef(p, state, depth);
        },
        0xd6 => {
            const depth = try r.readVarU32();
            try p.writeKeyword("br_on_non_null");
            try printLabelRef(p, state, depth);
        },
        // Multi-byte prefixed instructions (GC 0xFB, Saturating/Bulk 0xFC, SIMD 0xFD, Atomics 0xFE)
        0xfb, 0xfc, 0xfd, 0xfe => {
            try printPrefixedOp(opcode, r, p, names, state);
        },
        else => {
            if (name := coreNumericOpcodeName(opcode)) {
                try p.writeKeyword(name);
            } else {
                return error.UnknownOpcode;
            }
        },
    }
}

fn printMemOp(name: []const u8, natural_align: u32, r: *BinaryReader, p: *PrintBuffer): !void {
    const ma = try MemArg.read(r);
    try p.writeKeyword(name);
    try ma.print(p, natural_align);
}

/// Map all 0-immediate numeric, comparison, conversion, and sign-extension opcodes (`0x45..0xC4`).
pub fn coreNumericOpcodeName(op: u8): ([]const u8)? {
    switch (op) {
        0x45 => return "i32.eqz",
        0x46 => return "i32.eq",
        0x47 => return "i32.ne",
        0x48 => return "i32.lt_s",
        0x49 => return "i32.lt_u",
        0x4a => return "i32.gt_s",
        0x4b => return "i32.gt_u",
        0x4c => return "i32.le_s",
        0x4d => return "i32.le_u",
        0x4e => return "i32.ge_s",
        0x4f => return "i32.ge_u",
        0x50 => return "i64.eqz",
        0x51 => return "i64.eq",
        0x52 => return "i64.ne",
        0x53 => return "i64.lt_s",
        0x54 => return "i64.lt_u",
        0x55 => return "i64.gt_s",
        0x56 => return "i64.gt_u",
        0x57 => return "i64.le_s",
        0x58 => return "i64.le_u",
        0x59 => return "i64.ge_s",
        0x5a => return "i64.ge_u",
        0x5b => return "f32.eq",
        0x5c => return "f32.ne",
        0x5d => return "f32.lt",
        0x5e => return "f32.gt",
        0x5f => return "f32.le",
        0x60 => return "f32.ge",
        0x61 => return "f64.eq",
        0x62 => return "f64.ne",
        0x63 => return "f64.lt",
        0x64 => return "f64.gt",
        0x65 => return "f64.le",
        0x66 => return "f64.ge",
        0x67 => return "i32.clz",
        0x68 => return "i32.ctz",
        0x69 => return "i32.popcnt",
        0x6a => return "i32.add",
        0x6b => return "i32.sub",
        0x6c => return "i32.mul",
        0x6d => return "i32.div_s",
        0x6e => return "i32.div_u",
        0x6f => return "i32.rem_s",
        0x70 => return "i32.rem_u",
        0x71 => return "i32.and",
        0x72 => return "i32.or",
        0x73 => return "i32.xor",
        0x74 => return "i32.shl",
        0x75 => return "i32.shr_s",
        0x76 => return "i32.shr_u",
        0x77 => return "i32.rotl",
        0x78 => return "i32.rotr",
        0x79 => return "i64.clz",
        0x7a => return "i64.ctz",
        0x7b => return "i64.popcnt",
        0x7c => return "i64.add",
        0x7d => return "i64.sub",
        0x7e => return "i64.mul",
        0x7f => return "i64.div_s",
        0x80 => return "i64.div_u",
        0x81 => return "i64.rem_s",
        0x82 => return "i64.rem_u",
        0x83 => return "i64.and",
        0x84 => return "i64.or",
        0x85 => return "i64.xor",
        0x86 => return "i64.shl",
        0x87 => return "i64.shr_s",
        0x88 => return "i64.shr_u",
        0x89 => return "i64.rotl",
        0x8a => return "i64.rotr",
        0x8b => return "f32.abs",
        0x8c => return "f32.neg",
        0x8d => return "f32.ceil",
        0x8e => return "f32.floor",
        0x8f => return "f32.trunc",
        0x90 => return "f32.nearest",
        0x91 => return "f32.sqrt",
        0x92 => return "f32.add",
        0x93 => return "f32.sub",
        0x94 => return "f32.mul",
        0x95 => return "f32.div",
        0x96 => return "f32.min",
        0x97 => return "f32.max",
        0x98 => return "f32.copysign",
        0x99 => return "f64.abs",
        0x9a => return "f64.neg",
        0x9b => return "f64.ceil",
        0x9c => return "f64.floor",
        0x9d => return "f64.trunc",
        0x9e => return "f64.nearest",
        0x9f => return "f64.sqrt",
        0xa0 => return "f64.add",
        0xa1 => return "f64.sub",
        0xa2 => return "f64.mul",
        0xa3 => return "f64.div",
        0xa4 => return "f64.min",
        0xa5 => return "f64.max",
        0xa6 => return "f64.copysign",
        0xa7 => return "i32.wrap_i64",
        0xa8 => return "i32.trunc_f32_s",
        0xa9 => return "i32.trunc_f32_u",
        0xaa => return "i32.trunc_f64_s",
        0xab => return "i32.trunc_f64_u",
        0xac => return "i64.extend_i32_s",
        0xad => return "i64.extend_i32_u",
        0xae => return "i64.trunc_f32_s",
        0xaf => return "i64.trunc_f32_u",
        0xb0 => return "i64.trunc_f64_s",
        0xb1 => return "i64.trunc_f64_u",
        0xb2 => return "f32.convert_i32_s",
        0xb3 => return "f32.convert_i32_u",
        0xb4 => return "f32.convert_i64_s",
        0xb5 => return "f32.convert_i64_u",
        0xb6 => return "f32.demote_f64",
        0xb7 => return "f64.convert_i32_s",
        0xb8 => return "f64.convert_i32_u",
        0xb9 => return "f64.convert_i64_s",
        0xba => return "f64.convert_i64_u",
        0xbb => return "f64.promote_f32",
        0xbc => return "i32.reinterpret_f32",
        0xbd => return "i64.reinterpret_f64",
        0xbe => return "f32.reinterpret_i32",
        0xbf => return "f64.reinterpret_i64",
        0xc0 => return "i32.extend8_s",
        0xc1 => return "i32.extend16_s",
        0xc2 => return "i64.extend8_s",
        0xc3 => return "i64.extend16_s",
        0xc4 => return "i64.extend32_s",
        else => return null,
    }
}
