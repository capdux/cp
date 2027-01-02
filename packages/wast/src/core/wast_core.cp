// Core WAST assertion expression parser (`V128Pattern` with per-lane NaN patterns,
// `(either ...)` disjunctions), value formatters, and WAST script statistics.
// Ported from crates.io/wast@264.0.0 src/core/wast.rs.

import { Span } from "../error.cp";
import {
    Float32,
    Float64,
    NanPatternKind,
    NanPatternF32,
    NanPatternF64,
    V128Const,
    V128Shape,
} from "../token.cp";
import { Parser } from "../parser.cp";
import { WatFormatter } from "./pretty.cp";
import {
    Wast,
    WastDirectiveKind,
    WastArgCore,
    WastArgCoreKind,
    WastRetCore,
    WastRetCoreKind,
    parseWastRetCore,
} from "../wast.cp";
import { ManagedVec } from "cap:col";
import { V128Pattern } from "./wast_match.cp";

const std = @import("std");

/// Parses a `V128Pattern` (e.g. `f32x4 nan:canonical 1.0 nan:arithmetic -0.0` or `i32x4 1 2 3 4`).
pub fn parseV128Pattern(p: *Parser): V128Pattern! {
    const shape = try p.parseAnyKeyword();
    if (std.mem.eql(u8, shape, "f32x4")) {
        let lanes: [4]NanPatternF32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            if (p.tryParseKeyword("nan:canonical")) {
                lanes[i] = NanPatternF32.canonical();
            } else if (p.tryParseKeyword("nan:arithmetic")) {
                lanes[i] = NanPatternF32.arithmetic();
            } else {
                lanes[i] = NanPatternF32.value(try p.parseF32());
            }
            i += 1;
        }
        return V128Pattern.fromF32x4(lanes);
    }
    if (std.mem.eql(u8, shape, "f64x2")) {
        let lanes: [2]NanPatternF64 = undefined;
        let i: usize = 0;
        while (i < 2) {
            if (p.tryParseKeyword("nan:canonical")) {
                lanes[i] = NanPatternF64.canonical();
            } else if (p.tryParseKeyword("nan:arithmetic")) {
                lanes[i] = NanPatternF64.arithmetic();
            } else {
                lanes[i] = NanPatternF64.value(try p.parseF64());
            }
            i += 1;
        }
        return V128Pattern.fromF64x2(lanes);
    }
    if (std.mem.eql(u8, shape, "i8x16")) {
        let lanes: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) {
            lanes[i] = try p.parseI8();
            i += 1;
        }
        return V128Pattern.exact(V128Const.fromI8x16(lanes));
    }
    if (std.mem.eql(u8, shape, "i16x8")) {
        let lanes: [8]u16 = [0; 8];
        let i: usize = 0;
        while (i < 8) {
            lanes[i] = try p.parseI16();
            i += 1;
        }
        return V128Pattern.exact(V128Const.fromI16x8(lanes));
    }
    if (std.mem.eql(u8, shape, "i32x4")) {
        let lanes: [4]u32 = [0; 4];
        let i: usize = 0;
        while (i < 4) {
            const v = try p.parseI32();
            lanes[i] = @as(u32, @bitCast(v));
            i += 1;
        }
        return V128Pattern.exact(V128Const.fromI32x4(lanes));
    }
    if (std.mem.eql(u8, shape, "i64x2")) {
        let lanes: [2]u64 = [0; 2];
        let i: usize = 0;
        while (i < 2) {
            const v = try p.parseI64();
            lanes[i] = @as(u64, @bitCast(v));
            i += 1;
        }
        return V128Pattern.exact(V128Const.fromI64x2(lanes));
    }
    p.fail("expected v128 shape in V128Pattern");
    return error.UnexpectedToken;
}

/// A disjunction `(either ret1 ret2 ...)` of acceptable `WastRetCore` values.
pub struct WastEither {
    pub options: ManagedVec<WastRetCore>,

    pub static fn init(): WastEither {
        return WastEither {
            options: ManagedVec<WastRetCore>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.options.deinit();
    }

    pub fn len(): usize {
        return _.options.items.len;
    }
}

/// Parses an `(either (i32.const 1) (i32.const 2) ...)` assertion expression.
pub fn parseWastEither(p: *Parser): WastEither! {
    const alloc = p.alloc();
    let sub = try p.enterParens();
    * = try sub.parseKeyword("either");
    let out = WastEither.init();
    out.options.alloc = alloc;
    errdefer out.deinit(alloc);
    while (!sub.isEmpty()) {
        try out.options.push(try parseWastRetCore(&sub));
    }
    return out;
}

/// Formats a `WastArgCore` into WAT S-expression syntax (e.g. `(i32.const 42)`).
pub fn formatWastArgCore(alloc: std.mem.Allocator, arg: *const WastArgCore): []u8! {
    let f = WatFormatter.init(alloc);
    errdefer f.deinit();

    switch (arg.kind) {
        WastArgCoreKind.I32 => {
            try f.write("(i32.const ");
            try f.writeI64(@as(i64, arg.i32_val));
            try f.writeByte(')');
        },
        WastArgCoreKind.I64 => {
            try f.write("(i64.const ");
            try f.writeI64(arg.i64_val);
            try f.writeByte(')');
        },
        WastArgCoreKind.F32 => {
            try f.write("(f32.const 0x");
            try f.writeU64(@as(u64, arg.f32_val.bits));
            try f.writeByte(')');
        },
        WastArgCoreKind.F64 => {
            try f.write("(f64.const 0x");
            try f.writeU64(arg.f64_val.bits);
            try f.writeByte(')');
        },
        WastArgCoreKind.V128 => {
            try f.write("(v128.const i8x16");
            for (b of arg.v128_val.bytes) {
                try f.writeByte(' ');
                try f.writeU64(@as(u64, b));
            }
            try f.writeByte(')');
        },
        WastArgCoreKind.RefNull => {
            try f.write("(ref.null ");
            try f.writeHeapType(arg.heap_type);
            try f.writeByte(')');
        },
        WastArgCoreKind.RefExtern => {
            try f.write("(ref.extern ");
            try f.writeU64(@as(u64, arg.host_id));
            try f.writeByte(')');
        },
        WastArgCoreKind.RefHost => {
            try f.write("(ref.host ");
            try f.writeU64(@as(u64, arg.host_id));
            try f.writeByte(')');
        },
    }
    return f.toOwnedSlice();
}

/// Formats a `WastRetCore` into WAT S-expression syntax.
pub fn formatWastRetCore(alloc: std.mem.Allocator, ret: *const WastRetCore): []u8! {
    let f = WatFormatter.init(alloc);
    errdefer f.deinit();

    switch (ret.kind) {
        WastRetCoreKind.I32 => {
            try f.write("(i32.const ");
            try f.writeI64(@as(i64, ret.i32_val));
            try f.writeByte(')');
        },
        WastRetCoreKind.I64 => {
            try f.write("(i64.const ");
            try f.writeI64(ret.i64_val);
            try f.writeByte(')');
        },
        WastRetCoreKind.F32 => {
            switch (ret.f32_pat.kind) {
                NanPatternKind.CanonicalNan => try f.write("(f32.const nan:canonical)"),
                NanPatternKind.ArithmeticNan => try f.write("(f32.const nan:arithmetic)"),
                NanPatternKind.Value => {
                    try f.write("(f32.const 0x");
                    try f.writeU64(@as(u64, ret.f32_pat.val.bits));
                    try f.writeByte(')');
                },
            }
        },
        WastRetCoreKind.F64 => {
            switch (ret.f64_pat.kind) {
                NanPatternKind.CanonicalNan => try f.write("(f64.const nan:canonical)"),
                NanPatternKind.ArithmeticNan => try f.write("(f64.const nan:arithmetic)"),
                NanPatternKind.Value => {
                    try f.write("(f64.const 0x");
                    try f.writeU64(ret.f64_pat.val.bits);
                    try f.writeByte(')');
                },
            }
        },
        WastRetCoreKind.V128 => {
            try f.write("(v128.const i8x16");
            for (b of ret.v128_val.bytes) {
                try f.writeByte(' ');
                try f.writeU64(@as(u64, b));
            }
            try f.writeByte(')');
        },
        WastRetCoreKind.RefNull => try f.write("(ref.null)"),
        WastRetCoreKind.RefFunc => try f.write("(ref.func)"),
        WastRetCoreKind.RefExtern => try f.write("(ref.extern)"),
        WastRetCoreKind.RefAny => try f.write("(ref.any)"),
        WastRetCoreKind.RefEq => try f.write("(ref.eq)"),
        WastRetCoreKind.RefI31 => try f.write("(ref.i31)"),
        WastRetCoreKind.RefStruct => try f.write("(ref.struct)"),
        WastRetCoreKind.RefArray => try f.write("(ref.array)"),
        WastRetCoreKind.RefExn => try f.write("(ref.exn)"),
        else => try f.write("(ret)"),
    }
    return f.toOwnedSlice();
}

/// Summary statistics over a parsed `Wast` spec test script.
pub struct WastScriptSummary {
    pub total_directives: usize,
    pub modules: usize,
    pub registers: usize,
    pub invokes: usize,
    pub assert_returns: usize,
    pub assert_traps: usize,
    pub assert_malformed: usize,
    pub assert_invalid: usize,
    pub assert_unlinkable: usize,
    pub assert_exhaustion: usize,
    pub assert_exception: usize,

    pub static fn analyze(wast: *const Wast): WastScriptSummary {
        let s = WastScriptSummary {
            total_directives: wast.directives.items.len,
            modules: 0,
            registers: 0,
            invokes: 0,
            assert_returns: 0,
            assert_traps: 0,
            assert_malformed: 0,
            assert_invalid: 0,
            assert_unlinkable: 0,
            assert_exhaustion: 0,
            assert_exception: 0,
        };
        for (d of wast.directives.items) {
            switch (d.kind) {
                WastDirectiveKind.Module, WastDirectiveKind.ModuleDefinition => s.modules += 1,
                WastDirectiveKind.Register => s.registers += 1,
                WastDirectiveKind.Invoke => s.invokes += 1,
                WastDirectiveKind.AssertReturn => s.assert_returns += 1,
                WastDirectiveKind.AssertTrap => s.assert_traps += 1,
                WastDirectiveKind.AssertMalformed => s.assert_malformed += 1,
                WastDirectiveKind.AssertInvalid => s.assert_invalid += 1,
                WastDirectiveKind.AssertUnlinkable => s.assert_unlinkable += 1,
                WastDirectiveKind.AssertExhaustion => s.assert_exhaustion += 1,
                WastDirectiveKind.AssertException => s.assert_exception += 1,
                else => {},
            }
        }
        return s;
    }
}
