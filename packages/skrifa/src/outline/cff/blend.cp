// Complete Type 2 / CFF2 CharString curve shorthands, flex operators,
// arithmetic/logic escape opcodes, and variable `blend` evaluator.
//
// Ported from `skrifa::outline::cff::hint` & `read-fonts::ps::cs`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Fixed } from "../../../../font-types/src/index.cp";
import { BlendState } from "../../../../read-fonts/src/index.cp";
import { DrawError } from "../error.cp";
import { OutlinePen } from "../path.cp";
import { HintState, FIXED_ONE, fixedMul, fixedDiv } from "./hint.cp";

// ============================================================================
// CFF2 Blend Operator (Opcode 16)
// ============================================================================

/// Executes the CFF2 `blend` operator (opcode 16) in-place on a 16.16 Fixed
/// operand stack `stack[0..stackLen.*]` using `blendState`.
///
/// Stack layout before `blend`:
///   `[... base_0 .. base_{n-1}, d_{0,0} .. d_{0,k-1}, ..., d_{n-1,0} .. d_{n-1,k-1}, n]`
/// where `k = blendState.numScalars()`.
/// Stack layout after `blend`:
///   `[... blended_0 .. blended_{n-1}]`.
pub fn execCff2Blend(
    stack: *[]i32,
    stackLen: *usize,
    blendState: BlendState,
): void! {
    if (stackLen.* == 0) return DrawError.CharStringError;
    stackLen.* -= 1;
    const nArgsRaw = @divTrunc(stack.*[stackLen.*], FIXED_ONE);
    if (nArgsRaw <= 0) return DrawError.CharStringError;
    const nArgs: usize = @intCast(nArgsRaw);
    const numScalars = blendState.numScalars();
    const totalDeltas = nArgs * numScalars;
    if (stackLen.* < nArgs + totalDeltas) return DrawError.CharStringError;

    const deltaStart = stackLen.* - totalDeltas;
    const baseStart = deltaStart - nArgs;

    let i: usize = 0;
    while (i < nArgs) : (i += 1) {
        let accum: i32 = stack.*[baseStart + i];
        let k: usize = 0;
        while (k < numScalars) : (k += 1) {
            const scalar = blendState.scalar(k);
            const d = stack.*[deltaStart + i * numScalars + k];
            accum +%= fixedMul(d, scalar.toBits());
        }
        stack.*[baseStart + i] = accum;
    }
    stackLen.* = baseStart + nArgs;
}

// ============================================================================
// Type 2 / CFF2 Curve Shorthand Emitters (hh/hv/vh/vv/rcurveline/rlinecurve)
// ============================================================================

/// Emits a cubic curve from `(curX.*, curY.*)` using relative deltas through `hintState`.
fn emitRelCubic(
    curX: *i32,
    curY: *i32,
    dx1: i32,
    dy1: i32,
    dx2: i32,
    dy2: i32,
    dx3: i32,
    dy3: i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    const x1 = curX.* +% dx1;
    const y1 = curY.* +% dy1;
    const x2 = x1 +% dx2;
    const y2 = y1 +% dy2;
    const x3 = x2 +% dx3;
    const y3 = y2 +% dy3;
    curX.* = x3;
    curY.* = y3;
    const p1 = hintState.hintPoint(x1, y1);
    const p2 = hintState.hintPoint(x2, y2);
    const p3 = hintState.hintPoint(x3, y3);
    try pen.curveTo(p1[0], p1[1], p2[0], p2[1], p3[0], p3[1]);
}

/// Emits a line from `(curX.*, curY.*)` using relative `(dx, dy)` through `hintState`.
fn emitRelLine(
    curX: *i32,
    curY: *i32,
    dx: i32,
    dy: i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    curX.* +%= dx;
    curY.* +%= dy;
    const p = hintState.hintPoint(curX.*, curY.*);
    try pen.lineTo(p[0], p[1]);
}

/// `rcurveline` (opcode 24): `{dxa dya dxb dyb dxc dyc}+ dxd dyd`.
pub fn execRCurveLine(
    args: []const i32,
    curX: *i32,
    curY: *i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    if (args.len < 8) return;
    let i: usize = 0;
    while (i + 7 < args.len) : (i += 6) {
        try emitRelCubic(curX, curY, args[i], args[i + 1], args[i + 2], args[i + 3], args[i + 4], args[i + 5], hintState, pen);
    }
    if (i + 1 < args.len) {
        try emitRelLine(curX, curY, args[i], args[i + 1], hintState, pen);
    }
}

/// `rlinecurve` (opcode 25): `{dxa dya}+ dxb dyb dxc dyc dxd dyd`.
pub fn execRLineCurve(
    args: []const i32,
    curX: *i32,
    curY: *i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    if (args.len < 8) return;
    const curveStart = args.len - 6;
    let i: usize = 0;
    while (i + 1 < curveStart) : (i += 2) {
        try emitRelLine(curX, curY, args[i], args[i + 1], hintState, pen);
    }
    try emitRelCubic(
        curX,
        curY,
        args[curveStart],
        args[curveStart + 1],
        args[curveStart + 2],
        args[curveStart + 3],
        args[curveStart + 4],
        args[curveStart + 5],
        hintState,
        pen,
    );
}

/// `vvcurveto` (opcode 26): `dx1? {dya dxb dyb dyc}+`.
pub fn execVvCurveTo(
    args: []const i32,
    curX: *i32,
    curY: *i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    let i: usize = 0;
    let dx1: i32 = 0;
    if ((args.len & 1) == 1) {
        dx1 = args[0];
        i = 1;
    }
    while (i + 3 < args.len) : (i += 4) {
        try emitRelCubic(curX, curY, dx1, args[i], args[i + 1], args[i + 2], 0, args[i + 3], hintState, pen);
        dx1 = 0;
    }
}

/// `hhcurveto` (opcode 27): `dy1? {dxa dxb dyb dxc}+`.
pub fn execHhCurveTo(
    args: []const i32,
    curX: *i32,
    curY: *i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    let i: usize = 0;
    let dy1: i32 = 0;
    if ((args.len & 1) == 1) {
        dy1 = args[0];
        i = 1;
    }
    while (i + 3 < args.len) : (i += 4) {
        try emitRelCubic(curX, curY, args[i], dy1, args[i + 1], args[i + 2], args[i + 3], 0, hintState, pen);
        dy1 = 0;
    }
}

/// `vhcurveto` (opcode 30) and `hvcurveto` (opcode 31).
pub fn execAlternatingCurveTo(
    args: []const i32,
    startHorizontal: bool,
    curX: *i32,
    curY: *i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    let i: usize = 0;
    let horiz = startHorizontal;
    while (i + 3 < args.len) {
        const isLastWithExtra = (i + 5 == args.len);
        const extra = if (isLastWithExtra) args[i + 4] else 0;
        if (horiz) {
            try emitRelCubic(curX, curY, args[i], 0, args[i + 1], args[i + 2], extra, args[i + 3], hintState, pen);
        } else {
            try emitRelCubic(curX, curY, 0, args[i], args[i + 1], args[i + 2], args[i + 3], extra, hintState, pen);
        }
        i += if (isLastWithExtra) 5 else 4;
        horiz = !horiz;
    }
}

// ============================================================================
// Type 2 / CFF2 Flex Operators (`hflex`, `flex`, `hflex1`, `flex1`)
// ============================================================================

/// Executes CFF escape flex operators:
/// - `34` (`hflex`): 7 args
/// - `35` (`flex`): 13 args
/// - `36` (`hflex1`): 9 args
/// - `37` (`flex1`): 11 args
pub fn execFlexOperator(
    escOp: u8,
    args: []const i32,
    curX: *i32,
    curY: *i32,
    hintState: *HintState,
    pen: *OutlinePen,
): void! {
    switch (escOp) {
        34 => {
            // hflex: dx1 dx2 dy2 dx3 dx4 dx5 dx6
            if (args.len < 7) return;
            try emitRelCubic(curX, curY, args[0], 0, args[1], args[2], args[3], 0, hintState, pen);
            try emitRelCubic(curX, curY, args[4], 0, args[5], -args[2], args[6], 0, hintState, pen);
        },
        35 => {
            // flex: dx1 dy1 dx2 dy2 dx3 dy3 dx4 dy4 dx5 dy5 dx6 dy6 fd
            if (args.len < 13) return;
            try emitRelCubic(curX, curY, args[0], args[1], args[2], args[3], args[4], args[5], hintState, pen);
            try emitRelCubic(curX, curY, args[6], args[7], args[8], args[9], args[10], args[11], hintState, pen);
        },
        36 => {
            // hflex1: dx1 dy1 dx2 dy2 dx3 dx4 dx5 dy5 dx6
            if (args.len < 9) return;
            const dy6 = -(args[1] +% args[3] +% args[7]);
            try emitRelCubic(curX, curY, args[0], args[1], args[2], args[3], args[4], 0, hintState, pen);
            try emitRelCubic(curX, curY, args[5], 0, args[6], args[7], args[8], dy6, hintState, pen);
        },
        37 => {
            // flex1: dx1 dy1 dx2 dy2 dx3 dy3 dx4 dy4 dx5 dy5 d6
            if (args.len < 11) return;
            const sumDx = args[0] +% args[2] +% args[4] +% args[6] +% args[8];
            const sumDy = args[1] +% args[3] +% args[5] +% args[7] +% args[9];
            const absDx = if (sumDx < 0) -sumDx else sumDx;
            const absDy = if (sumDy < 0) -sumDy else sumDy;
            const dx6 = if (absDx > absDy) args[10] else -sumDx;
            const dy6 = if (absDx > absDy) -sumDy else args[10];
            try emitRelCubic(curX, curY, args[0], args[1], args[2], args[3], args[4], args[5], hintState, pen);
            try emitRelCubic(curX, curY, args[6], args[7], args[8], args[9], dx6, dy6, hintState, pen);
        },
        else => {},
    }
}

// ============================================================================
// Type 2 Escape Arithmetic / Logical Operators (12 3..12 29)
// ============================================================================

/// Executes Type 2 CharString escape arithmetic/logical/stack operators on
/// `stack[0..stackLen.*]` (and optional 32-slot transient array).
pub fn execCffEscapeArith(
    escOp: u8,
    stack: *[]i32,
    stackLen: *usize,
    transient: *[32]i32,
): bool! {
    switch (escOp) {
        3 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            const b = stack.*[stackLen.* - 1];
            const a = stack.*[stackLen.* - 2];
            stack.*[stackLen.* - 2] = if (a != 0 and b != 0) FIXED_ONE else 0;
            stackLen.* -= 1;
        },
        4 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            const b = stack.*[stackLen.* - 1];
            const a = stack.*[stackLen.* - 2];
            stack.*[stackLen.* - 2] = if (a != 0 or b != 0) FIXED_ONE else 0;
            stackLen.* -= 1;
        },
        5 => {
            if (stackLen.* < 1) return DrawError.CharStringError;
            stack.*[stackLen.* - 1] = if (stack.*[stackLen.* - 1] == 0) FIXED_ONE else 0;
        },
        9 => {
            if (stackLen.* < 1) return DrawError.CharStringError;
            const v = stack.*[stackLen.* - 1];
            stack.*[stackLen.* - 1] = if (v < 0) -v else v;
        },
        10 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            stack.*[stackLen.* - 2] +%= stack.*[stackLen.* - 1];
            stackLen.* -= 1;
        },
        11 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            stack.*[stackLen.* - 2] -%= stack.*[stackLen.* - 1];
            stackLen.* -= 1;
        },
        12 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            stack.*[stackLen.* - 2] = fixedDiv(stack.*[stackLen.* - 2], stack.*[stackLen.* - 1]);
            stackLen.* -= 1;
        },
        14 => {
            if (stackLen.* < 1) return DrawError.CharStringError;
            stack.*[stackLen.* - 1] = 0 -% stack.*[stackLen.* - 1];
        },
        15 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            stack.*[stackLen.* - 2] = if (stack.*[stackLen.* - 2] == stack.*[stackLen.* - 1]) FIXED_ONE else 0;
            stackLen.* -= 1;
        },
        18 => {
            if (stackLen.* > 0) stackLen.* -= 1;
        },
        20 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            const idxRaw = @divTrunc(stack.*[stackLen.* - 1], FIXED_ONE);
            const val = stack.*[stackLen.* - 2];
            stackLen.* -= 2;
            if (idxRaw >= 0 and idxRaw < 32) {
                transient[@intCast(idxRaw)] = val;
            }
        },
        21 => {
            if (stackLen.* < 1) return DrawError.CharStringError;
            const idxRaw = @divTrunc(stack.*[stackLen.* - 1], FIXED_ONE);
            if (idxRaw >= 0 and idxRaw < 32) {
                const idxU: usize = @intCast(idxRaw);
                stack.*[stackLen.* - 1] = transient[idxU];
            } else {
                stack.*[stackLen.* - 1] = 0;
            }
        },
        22 => {
            if (stackLen.* < 4) return DrawError.CharStringError;
            const v2 = stack.*[stackLen.* - 1];
            const v1 = stack.*[stackLen.* - 2];
            const s2 = stack.*[stackLen.* - 3];
            const s1 = stack.*[stackLen.* - 4];
            stack.*[stackLen.* - 4] = if (v1 <= v2) s1 else s2;
            stackLen.* -= 3;
        },
        24 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            stack.*[stackLen.* - 2] = fixedMul(stack.*[stackLen.* - 2], stack.*[stackLen.* - 1]);
            stackLen.* -= 1;
        },
        26 => {
            if (stackLen.* < 1) return DrawError.CharStringError;
            const v = stack.*[stackLen.* - 1];
            if (v <= 0) {
                stack.*[stackLen.* - 1] = 0;
            } else {
                const vf: f64 = @as(f64, @floatFromInt(v)) / 65536.0;
                stack.*[stackLen.* - 1] = @intFromFloat(@round(@sqrt(vf) * 65536.0));
            }
        },
        27 => {
            if (stackLen.* < 1 or stackLen.* >= stack.*.len) return DrawError.CharStringError;
            stack.*[stackLen.*] = stack.*[stackLen.* - 1];
            stackLen.* += 1;
        },
        28 => {
            if (stackLen.* < 2) return DrawError.CharStringError;
            const tmp = stack.*[stackLen.* - 1];
            stack.*[stackLen.* - 1] = stack.*[stackLen.* - 2];
            stack.*[stackLen.* - 2] = tmp;
        },
        else => return false,
    }
    return true;
}
