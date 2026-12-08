// Streaming Type 2 / CFF2 CharString stem-hint extractor and mid-glyph
// `hintmask` / `cntrmask` hinter (`CffCharStringHinter`).
//
// Ported from `skrifa::outline::cff::hint` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Fixed } from "../../../../font-types/src/index.cp";
import { CffIndex, BlendState } from "../../../../read-fonts/src/index.cp";
import { DrawError } from "../error.cp";
import { OutlinePen } from "../path.cp";
import {
    HintParams,
    HintState,
    HintMask,
    MAX_STEM_HINTS,
    FIXED_ONE,
    f32ToFixed,
} from "./hint.cp";

// ============================================================================
// Constants
// ============================================================================

/// Maximum Type 2 / CFF2 operand stack depth (513 for CFF2).
pub const CFF_STACK_MAX: usize = 513;

/// Maximum subroutine call nesting depth (per CFF/CFF2 spec).
pub const CFF_MAX_SUBR_DEPTH: usize = 10;

// ============================================================================
// CffCharStringHinter — Live Stem-Hint & HintMask Evaluator
// ============================================================================

/// Evaluates a Type 2 / CFF2 CharString with live `hstem` / `vstem` /
/// `hstemhm` / `vstemhm` / `hintmask` / `cntrmask` processing, dynamically
/// rebuilding the `HintMap` whenever a `hintmask` switches active stems mid-glyph.
pub struct CffCharStringHinter {
    isCff2: bool,
    globalSubrs: CffIndex,
    localSubrs: CffIndex,
    hintState: HintState,
    stack: [CFF_STACK_MAX]i32,
    stackLen: usize,
    curX: i32,
    curY: i32,
    isOpen: bool,
    hasSeenWidth: bool,
    stemCoordHint: i32,
    totalStems: usize,
    maskByteCount: usize,

    pub static fn init(
        isCff2: bool,
        globalSubrs: CffIndex,
        localSubrs: CffIndex,
        params: HintParams,
    ): CffCharStringHinter {
        return CffCharStringHinter {
            .isCff2 = isCff2,
            .globalSubrs = globalSubrs,
            .localSubrs = localSubrs,
            .hintState = HintState.init(params),
            .stack = std.mem.zeroes([CFF_STACK_MAX]i32),
            .stackLen = 0,
            .curX = 0,
            .curY = 0,
            .isOpen = false,
            .hasSeenWidth = isCff2,
            .stemCoordHint = 0,
            .totalStems = 0,
            .maskByteCount = 0,
        };
    }

    fn push(*_, val: i32): void! {
        if (_.stackLen >= CFF_STACK_MAX) return DrawError.CharStringError;
        _.stack[_.stackLen] = val;
        _.stackLen += 1;
    }

    fn clearStack(*_) {
        _.stackLen = 0;
    }

    /// Consumes optional CFF1 glyph width argument if stack has odd/extra count.
    fn consumeWidth(*_, isOddExpected: bool): usize {
        if (_.hasSeenWidth) return 0;
        _.hasSeenWidth = true;
        if (isOddExpected) {
            return if ((_.stackLen & 1) == 1) 1 else 0;
        }
        return if ((_.stackLen & 1) == 0 and _.stackLen > 0) 1 else 0;
    }

    fn processHStems(*_) {
        const start = _.consumeWidth(true);
        let pos: i32 = 0;
        let i = start;
        while (i + 1 < _.stackLen) : (i += 2) {
            pos +%= _.stack[i];
            const width = _.stack[i + 1];
            _.hintState.addHStem(pos, pos +% width);
            pos +%= width;
            _.totalStems += 1;
        }
        _.maskByteCount = (_.totalStems + 7) / 8;
        _.clearStack();
    }

    fn processVStems(*_) {
        const start = _.consumeWidth(true);
        let pos: i32 = 0;
        let i = start;
        while (i + 1 < _.stackLen) : (i += 2) {
            pos +%= _.stack[i];
            const width = _.stack[i + 1];
            _.hintState.addVStem(pos, pos +% width);
            pos +%= width;
            _.totalStems += 1;
        }
        _.maskByteCount = (_.totalStems + 7) / 8;
        _.clearStack();
    }

    fn emitMoveTo(*_, dx: i32, dy: i32, pen: *OutlinePen): void! {
        if (_.isOpen) {
            try pen.close();
        }
        _.curX +%= dx;
        _.curY +%= dy;
        if (_.hintState.params.isHinted and !_.hintState.hMap.isValid) {
            _.hintState.rebuildMap(null);
        }
        const p = _.hintState.hintPoint(_.curX, _.curY);
        try pen.moveTo(p[0], p[1]);
        _.isOpen = true;
    }

    fn emitLineTo(*_, dx: i32, dy: i32, pen: *OutlinePen): void! {
        _.curX +%= dx;
        _.curY +%= dy;
        const p = _.hintState.hintPoint(_.curX, _.curY);
        try pen.lineTo(p[0], p[1]);
    }

    fn emitCurveTo(*_, dx1: i32, dy1: i32, dx2: i32, dy2: i32, dx3: i32, dy3: i32, pen: *OutlinePen): void! {
        const x1 = _.curX +% dx1;
        const y1 = _.curY +% dy1;
        const x2 = x1 +% dx2;
        const y2 = y1 +% dy2;
        const x3 = x2 +% dx3;
        const y3 = y2 +% dy3;
        _.curX = x3;
        _.curY = y3;
        const p1 = _.hintState.hintPoint(x1, y1);
        const p2 = _.hintState.hintPoint(x2, y2);
        const p3 = _.hintState.hintPoint(x3, y3);
        try pen.curveTo(p1[0], p1[1], p2[0], p2[1], p3[0], p3[1]);
    }

    /// Evaluates `bytes` with live stem hinting and emits hinted paths to `pen`.
    pub fn evaluate(*_, bytes: []const u8, pen: *OutlinePen): void! {
        try _.evalSubr(bytes, 0, pen);
        if (_.isOpen) {
            try pen.close();
            _.isOpen = false;
        }
    }

    fn evalSubr(*_, bytes: []const u8, depth: usize, pen: *OutlinePen): void! {
        if (depth > CFF_MAX_SUBR_DEPTH) return DrawError.RecursionLimitExceeded;
        let pc: usize = 0;

        while (pc < bytes.len) {
            const b0 = bytes[pc];
            pc += 1;

            // Number encodings (Type 2 / CFF2)
            if (b0 >= 32 and b0 <= 246) {
                try _.push((@as(i32, b0) - 139) * FIXED_ONE);
                continue;
            }
            if (b0 >= 247 and b0 <= 250) {
                if (pc >= bytes.len) return DrawError.CharStringError;
                const b1 = bytes[pc];
                pc += 1;
                const v = (@as(i32, b0) - 247) * 256 + @as(i32, b1) + 108;
                try _.push(v * FIXED_ONE);
                continue;
            }
            if (b0 >= 251 and b0 <= 254) {
                if (pc >= bytes.len) return DrawError.CharStringError;
                const b1 = bytes[pc];
                pc += 1;
                const v = -(@as(i32, b0) - 251) * 256 - @as(i32, b1) - 108;
                try _.push(v * FIXED_ONE);
                continue;
            }
            if (b0 == 28) {
                if (pc + 2 > bytes.len) return DrawError.CharStringError;
                const w: i16 = std.mem.readInt(i16, bytes[pc .. pc + 2][0..2], .big);
                pc += 2;
                try _.push(@as(i32, w) * FIXED_ONE);
                continue;
            }
            if (b0 == 255) {
                if (pc + 4 > bytes.len) return DrawError.CharStringError;
                const fx: i32 = std.mem.readInt(i32, bytes[pc .. pc + 4][0..4], .big);
                pc += 4;
                try _.push(fx);
                continue;
            }

            // Operators
            switch (b0) {
                1, 18 => {
                    // hstem / hstemhm
                    _.processHStems();
                },
                3, 23 => {
                    // vstem / vstemhm
                    _.processVStems();
                },
                19, 20 => {
                    // hintmask / cntrmask
                    if (_.stackLen > 0) {
                        _.processVStems();
                    }
                    const mb = _.maskByteCount;
                    if (pc + mb > bytes.len) return DrawError.CharStringError;
                    if (b0 == 19) {
                        const mask = HintMask.fromBytes(bytes[pc .. pc + mb], _.hintState.hStemCount);
                        _.hintState.rebuildMap(mask);
                    }
                    pc += mb;
                },
                4 => {
                    // vmoveto
                    const start = _.consumeWidth(false);
                    if (start < _.stackLen) {
                        try _.emitMoveTo(0, _.stack[start], pen);
                    }
                    _.clearStack();
                },
                22 => {
                    // hmoveto
                    const start = _.consumeWidth(false);
                    if (start < _.stackLen) {
                        try _.emitMoveTo(_.stack[start], 0, pen);
                    }
                    _.clearStack();
                },
                21 => {
                    // rmoveto
                    const start = _.consumeWidth(true);
                    if (start + 1 < _.stackLen) {
                        try _.emitMoveTo(_.stack[start], _.stack[start + 1], pen);
                    }
                    _.clearStack();
                },
                5 => {
                    // rlineto
                    let i: usize = 0;
                    while (i + 1 < _.stackLen) : (i += 2) {
                        try _.emitLineTo(_.stack[i], _.stack[i + 1], pen);
                    }
                    _.clearStack();
                },
                6 => {
                    // hlineto
                    let i: usize = 0;
                    let horiz = true;
                    while (i < _.stackLen) : (i += 1) {
                        if (horiz) {
                            try _.emitLineTo(_.stack[i], 0, pen);
                        } else {
                            try _.emitLineTo(0, _.stack[i], pen);
                        }
                        horiz = !horiz;
                    }
                    _.clearStack();
                },
                7 => {
                    // vlineto
                    let i: usize = 0;
                    let horiz = false;
                    while (i < _.stackLen) : (i += 1) {
                        if (horiz) {
                            try _.emitLineTo(_.stack[i], 0, pen);
                        } else {
                            try _.emitLineTo(0, _.stack[i], pen);
                        }
                        horiz = !horiz;
                    }
                    _.clearStack();
                },
                8 => {
                    // rrcurveto
                    let i: usize = 0;
                    while (i + 5 < _.stackLen) : (i += 6) {
                        try _.emitCurveTo(
                            _.stack[i],
                            _.stack[i + 1],
                            _.stack[i + 2],
                            _.stack[i + 3],
                            _.stack[i + 4],
                            _.stack[i + 5],
                            pen,
                        );
                    }
                    _.clearStack();
                },
                10 => {
                    // callsubr
                    if (_.stackLen == 0) return DrawError.CharStringError;
                    _.stackLen -= 1;
                    const biased = @divTrunc(_.stack[_.stackLen], FIXED_ONE);
                    const subrCount = _.localSubrs.len();
                    const bias: i32 = if (subrCount < 1240) 107 else if (subrCount < 33900) 1131 else 32768;
                    const idx = biased +% bias;
                    if (idx < 0 or @as(usize, @intCast(idx)) >= subrCount) return DrawError.CharStringError;
                    const subBytes = _.localSubrs.get(@intCast(idx)) catch return DrawError.CharStringError;
                    try _.evalSubr(subBytes, depth + 1, pen);
                },
                29 => {
                    // callgsubr
                    if (_.stackLen == 0) return DrawError.CharStringError;
                    _.stackLen -= 1;
                    const biased = @divTrunc(_.stack[_.stackLen], FIXED_ONE);
                    const subrCount = _.globalSubrs.len();
                    const bias: i32 = if (subrCount < 1240) 107 else if (subrCount < 33900) 1131 else 32768;
                    const idx = biased +% bias;
                    if (idx < 0 or @as(usize, @intCast(idx)) >= subrCount) return DrawError.CharStringError;
                    const subBytes = _.globalSubrs.get(@intCast(idx)) catch return DrawError.CharStringError;
                    try _.evalSubr(subBytes, depth + 1, pen);
                },
                11 => {
                    // return
                    return;
                },
                14 => {
                    // endchar
                    _.clearStack();
                    return;
                },
                12 => {
                    // Two-byte escape operator (skip/flex)
                    if (pc >= bytes.len) return DrawError.CharStringError;
                    const esc = bytes[pc];
                    pc += 1;
                    if (esc == 35 and _.stackLen >= 13) {
                        // flex: 2 cubic curves
                        try _.emitCurveTo(_.stack[0], _.stack[1], _.stack[2], _.stack[3], _.stack[4], _.stack[5], pen);
                        try _.emitCurveTo(_.stack[6], _.stack[7], _.stack[8], _.stack[9], _.stack[10], _.stack[11], pen);
                    }
                    _.clearStack();
                },
                else => {
                    _.clearStack();
                },
            }
        }
    }
}
