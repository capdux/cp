// WebAssembly Stack Switching, Wide Arithmetic, and reverse opcode-to-mnemonic tables.
// Ported from crates.io/wast@264.0.0 src/core/expr.rs (Stack Switching & Wide Arithmetic extensions).

import { Span } from "../error.cp";
import { Index } from "../token.cp";
import { Parser } from "../parser.cp";
import { BinaryWriter } from "../encode.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Stack switching resume handler kind (`(on $tag $label)` or `(on $tag switch)`).
pub enum ResumeHandlerKind {
    OnLabel,
    OnSwitch,
}

/// A handler clause inside `resume` / `resume_throw` / `resume_throw_ref`.
pub struct ResumeHandler {
    pub kind: ResumeHandlerKind,
    pub tag: Index,
    pub label: Index,
}

/// Discriminant for Stack Switching (`0xe0`..`0xe6`) & Wide Arithmetic (`0xfc 0x13`..`0x16`) instructions.
pub enum ExtInstrKind {
    ContNew,
    ContBind,
    Suspend,
    Resume,
    ResumeThrow,
    ResumeThrowRef,
    Switch,
    I64Add128,
    I64Sub128,
    I64MulWideS,
    I64MulWideU,
}

/// AST node for a Stack Switching or Wide Arithmetic instruction.
pub struct ExtInstruction {
    pub kind: ExtInstrKind,
    pub span: Span,
    pub idx1: Index,
    pub idx2: Index,
    pub handlers: ManagedVec<ResumeHandler>,

    pub static fn init(kind: ExtInstrKind, span: Span): ExtInstruction {
        return ExtInstruction {
            kind: kind,
            span: span,
            idx1: Index.fromNum(0, span),
            idx2: Index.fromNum(0, span),
            handlers: ManagedVec<ResumeHandler>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.handlers.deinit();
    }

    /// Encodes this extended instruction into `w`.
    pub fn encode(w: *BinaryWriter): void! {
        switch (_.kind) {
            ExtInstrKind.ContNew => {
                try w.writeByte(0xe0);
                try w.writeU32(try _.idx1.unwrapNum());
            },
            ExtInstrKind.ContBind => {
                try w.writeByte(0xe1);
                try w.writeU32(try _.idx1.unwrapNum());
                try w.writeU32(try _.idx2.unwrapNum());
            },
            ExtInstrKind.Suspend => {
                try w.writeByte(0xe2);
                try w.writeU32(try _.idx1.unwrapNum());
            },
            ExtInstrKind.Resume => {
                try w.writeByte(0xe3);
                try w.writeU32(try _.idx1.unwrapNum());
                try encodeHandlers(w, _.handlers.items);
            },
            ExtInstrKind.ResumeThrow => {
                try w.writeByte(0xe4);
                try w.writeU32(try _.idx1.unwrapNum());
                try w.writeU32(try _.idx2.unwrapNum());
                try encodeHandlers(w, _.handlers.items);
            },
            ExtInstrKind.ResumeThrowRef => {
                try w.writeByte(0xe5);
                try w.writeU32(try _.idx1.unwrapNum());
                try encodeHandlers(w, _.handlers.items);
            },
            ExtInstrKind.Switch => {
                try w.writeByte(0xe6);
                try w.writeU32(try _.idx1.unwrapNum());
                try w.writeU32(try _.idx2.unwrapNum());
            },
            ExtInstrKind.I64Add128 => try w.writePrefixedOp(0xfc, 0x13),
            ExtInstrKind.I64Sub128 => try w.writePrefixedOp(0xfc, 0x14),
            ExtInstrKind.I64MulWideS => try w.writePrefixedOp(0xfc, 0x15),
            ExtInstrKind.I64MulWideU => try w.writePrefixedOp(0xfc, 0x16),
        }
    }
}

fn encodeHandlers(w: *BinaryWriter, handlers: []const ResumeHandler): void! {
    try w.writeUsize(handlers.len);
    for (h of handlers) {
        if (h.kind == ResumeHandlerKind.OnLabel) {
            try w.writeByte(0x00);
            try w.writeU32(try h.tag.unwrapNum());
            try w.writeU32(try h.label.unwrapNum());
        } else {
            try w.writeByte(0x01);
            try w.writeU32(try h.tag.unwrapNum());
        }
    }
}

/// Parses a Stack Switching or Wide Arithmetic instruction if the next keyword matches.
pub fn tryParseExtInstruction(p: *Parser): ExtInstruction?! {
    const alloc = p.alloc();
    const span = p.curSpan();
    const kw = p.peekAnyKeyword() ?? return null;

    if (std.mem.eql(u8, kw, "cont.new")) {
        * = try p.parseKeyword("cont.new");
        let inst = ExtInstruction.init(ExtInstrKind.ContNew, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "cont.bind")) {
        * = try p.parseKeyword("cont.bind");
        let inst = ExtInstruction.init(ExtInstrKind.ContBind, span);
        inst.idx1 = try p.parseIndex();
        inst.idx2 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "suspend")) {
        * = try p.parseKeyword("suspend");
        let inst = ExtInstruction.init(ExtInstrKind.Suspend, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "resume")) {
        * = try p.parseKeyword("resume");
        let inst = ExtInstruction.init(ExtInstrKind.Resume, span);
        errdefer inst.deinit(alloc);
        inst.idx1 = try p.parseIndex();
        try parseResumeHandlers(p, &inst.handlers);
        return inst;
    }
    if (std.mem.eql(u8, kw, "resume_throw")) {
        * = try p.parseKeyword("resume_throw");
        let inst = ExtInstruction.init(ExtInstrKind.ResumeThrow, span);
        errdefer inst.deinit(alloc);
        inst.idx1 = try p.parseIndex();
        inst.idx2 = try p.parseIndex();
        try parseResumeHandlers(p, &inst.handlers);
        return inst;
    }
    if (std.mem.eql(u8, kw, "resume_throw_ref")) {
        * = try p.parseKeyword("resume_throw_ref");
        let inst = ExtInstruction.init(ExtInstrKind.ResumeThrowRef, span);
        errdefer inst.deinit(alloc);
        inst.idx1 = try p.parseIndex();
        try parseResumeHandlers(p, &inst.handlers);
        return inst;
    }
    if (std.mem.eql(u8, kw, "switch")) {
        * = try p.parseKeyword("switch");
        let inst = ExtInstruction.init(ExtInstrKind.Switch, span);
        inst.idx1 = try p.parseIndex();
        inst.idx2 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "i64.add128")) {
        * = try p.parseKeyword("i64.add128");
        return ExtInstruction.init(ExtInstrKind.I64Add128, span);
    }
    if (std.mem.eql(u8, kw, "i64.sub128")) {
        * = try p.parseKeyword("i64.sub128");
        return ExtInstruction.init(ExtInstrKind.I64Sub128, span);
    }
    if (std.mem.eql(u8, kw, "i64.mul_wide_s")) {
        * = try p.parseKeyword("i64.mul_wide_s");
        return ExtInstruction.init(ExtInstrKind.I64MulWideS, span);
    }
    if (std.mem.eql(u8, kw, "i64.mul_wide_u")) {
        * = try p.parseKeyword("i64.mul_wide_u");
        return ExtInstruction.init(ExtInstrKind.I64MulWideU, span);
    }
    return null;
}

fn parseResumeHandlers(p: *Parser, out: *ManagedVec<ResumeHandler>): void! {
    const alloc = p.alloc();
    if (out.buf.len == 0) out.alloc = alloc;
    while (p.peek2Keyword("on")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("on");
        const tag = try sub.parseIndex();
        if (sub.tryParseKeyword("switch")) {
            try sub.expectEmpty();
            try out.push(ResumeHandler {
                kind: ResumeHandlerKind.OnSwitch,
                tag: tag,
                label: Index.fromNum(0, sub.curSpan()),
            });
        } else {
            const lbl = try sub.parseIndex();
            try sub.expectEmpty();
            try out.push(ResumeHandler {
                kind: ResumeHandlerKind.OnLabel,
                tag: tag,
                label: lbl,
            });
        }
    }
}

/// Reverse lookup: returns the WAT mnemonic string for a single-byte Core WebAssembly opcode.
pub fn simpleOpName(opcode: u8): []const u8 {
    return switch (opcode) {
        0x00 => "unreachable",
        0x01 => "nop",
        0x02 => "block",
        0x03 => "loop",
        0x04 => "if",
        0x05 => "else",
        0x08 => "throw",
        0x0a => "throw_ref",
        0x0b => "end",
        0x0c => "br",
        0x0d => "br_if",
        0x0e => "br_table",
        0x0f => "return",
        0x10 => "call",
        0x11 => "call_indirect",
        0x12 => "return_call",
        0x13 => "return_call_indirect",
        0x14 => "call_ref",
        0x15 => "return_call_ref",
        0x1a => "drop",
        0x1b => "select",
        0x1c => "select",
        0x1f => "try_table",
        0x20 => "local.get",
        0x21 => "local.set",
        0x22 => "local.tee",
        0x23 => "global.get",
        0x24 => "global.set",
        0x25 => "table.get",
        0x26 => "table.set",
        0x28 => "i32.load",
        0x29 => "i64.load",
        0x2a => "f32.load",
        0x2b => "f64.load",
        0x2c => "i32.load8_s",
        0x2d => "i32.load8_u",
        0x2e => "i32.load16_s",
        0x2f => "i32.load16_u",
        0x30 => "i64.load8_s",
        0x31 => "i64.load8_u",
        0x32 => "i64.load16_s",
        0x33 => "i64.load16_u",
        0x34 => "i64.load32_s",
        0x35 => "i64.load32_u",
        0x36 => "i32.store",
        0x37 => "i64.store",
        0x38 => "f32.store",
        0x39 => "f64.store",
        0x3a => "i32.store8",
        0x3b => "i32.store16",
        0x3c => "i64.store8",
        0x3d => "i64.store16",
        0x3e => "i64.store32",
        0x3f => "memory.size",
        0x40 => "memory.grow",
        0x41 => "i32.const",
        0x42 => "i64.const",
        0x43 => "f32.const",
        0x44 => "f64.const",
        0x45 => "i32.eqz",
        0x46 => "i32.eq",
        0x47 => "i32.ne",
        0x48 => "i32.lt_s",
        0x49 => "i32.lt_u",
        0x4a => "i32.gt_s",
        0x4b => "i32.gt_u",
        0x4c => "i32.le_s",
        0x4d => "i32.le_u",
        0x4e => "i32.ge_s",
        0x4f => "i32.ge_u",
        0x50 => "i64.eqz",
        0x51 => "i64.eq",
        0x52 => "i64.ne",
        0x53 => "i64.lt_s",
        0x54 => "i64.lt_u",
        0x55 => "i64.gt_s",
        0x56 => "i64.gt_u",
        0x57 => "i64.le_s",
        0x58 => "i64.le_u",
        0x59 => "i64.ge_s",
        0x5a => "i64.ge_u",
        0x5b => "f32.eq",
        0x5c => "f32.ne",
        0x5d => "f32.lt",
        0x5e => "f32.gt",
        0x5f => "f32.le",
        0x60 => "f32.ge",
        0x61 => "f64.eq",
        0x62 => "f64.ne",
        0x63 => "f64.lt",
        0x64 => "f64.gt",
        0x65 => "f64.le",
        0x66 => "f64.ge",
        0x67 => "i32.clz",
        0x68 => "i32.ctz",
        0x69 => "i32.popcnt",
        0x6a => "i32.add",
        0x6b => "i32.sub",
        0x6c => "i32.mul",
        0x6d => "i32.div_s",
        0x6e => "i32.div_u",
        0x6f => "i32.rem_s",
        0x70 => "i32.rem_u",
        0x71 => "i32.and",
        0x72 => "i32.or",
        0x73 => "i32.xor",
        0x74 => "i32.shl",
        0x75 => "i32.shr_s",
        0x76 => "i32.shr_u",
        0x77 => "i32.rotl",
        0x78 => "i32.rotr",
        0x79 => "i64.clz",
        0x7a => "i64.ctz",
        0x7b => "i64.popcnt",
        0x7c => "i64.add",
        0x7d => "i64.sub",
        0x7e => "i64.mul",
        0x7f => "i64.div_s",
        0x80 => "i64.div_u",
        0x81 => "i64.rem_s",
        0x82 => "i64.rem_u",
        0x83 => "i64.and",
        0x84 => "i64.or",
        0x85 => "i64.xor",
        0x86 => "i64.shl",
        0x87 => "i64.shr_s",
        0x88 => "i64.shr_u",
        0x89 => "i64.rotl",
        0x8a => "i64.rotr",
        0x8b => "f32.abs",
        0x8c => "f32.neg",
        0x8d => "f32.ceil",
        0x8e => "f32.floor",
        0x8f => "f32.trunc",
        0x90 => "f32.nearest",
        0x91 => "f32.sqrt",
        0x92 => "f32.add",
        0x93 => "f32.sub",
        0x94 => "f32.mul",
        0x95 => "f32.div",
        0x96 => "f32.min",
        0x97 => "f32.max",
        0x98 => "f32.copysign",
        0x99 => "f64.abs",
        0x9a => "f64.neg",
        0x9b => "f64.ceil",
        0x9c => "f64.floor",
        0x9d => "f64.trunc",
        0x9e => "f64.nearest",
        0x9f => "f64.sqrt",
        0xa0 => "f64.add",
        0xa1 => "f64.sub",
        0xa2 => "f64.mul",
        0xa3 => "f64.div",
        0xa4 => "f64.min",
        0xa5 => "f64.max",
        0xa6 => "f64.copysign",
        0xa7 => "i32.wrap_i64",
        0xa8 => "i32.trunc_f32_s",
        0xa9 => "i32.trunc_f32_u",
        0xaa => "i32.trunc_f64_s",
        0xab => "i32.trunc_f64_u",
        0xac => "i64.extend_i32_s",
        0xad => "i64.extend_i32_u",
        0xae => "i64.trunc_f32_s",
        0xaf => "i64.trunc_f32_u",
        0xb0 => "i64.trunc_f64_s",
        0xb1 => "i64.trunc_f64_u",
        0xb2 => "f32.convert_i32_s",
        0xb3 => "f32.convert_i32_u",
        0xb4 => "f32.convert_i64_s",
        0xb5 => "f32.convert_i64_u",
        0xb6 => "f32.demote_f64",
        0xb7 => "f64.convert_i32_s",
        0xb8 => "f64.convert_i32_u",
        0xb9 => "f64.convert_i64_s",
        0xba => "f64.convert_i64_u",
        0xbb => "f64.promote_f32",
        0xbc => "i32.reinterpret_f32",
        0xbd => "i64.reinterpret_f64",
        0xbe => "f32.reinterpret_i32",
        0xbf => "f64.reinterpret_i64",
        0xc0 => "i32.extend8_s",
        0xc1 => "i32.extend16_s",
        0xc2 => "i64.extend8_s",
        0xc3 => "i64.extend16_s",
        0xc4 => "i64.extend32_s",
        0xd0 => "ref.null",
        0xd1 => "ref.is_null",
        0xd2 => "ref.func",
        0xd3 => "ref.eq",
        0xd4 => "ref.as_non_null",
        0xd5 => "br_on_null",
        0xd6 => "br_on_non_null",
        else => "unknown_op",
    };
}
