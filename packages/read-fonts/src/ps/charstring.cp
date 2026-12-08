// Complete Type 2 / CFF2 CharString bytecode evaluator.
//
// Implements all path construction operators (`rmoveto`, `hmoveto`, `vmoveto`,
// `rlineto`, `hlineto`, `vlineto`, `rrcurveto`, `hhcurveto`, `hvcurveto`,
// `rcurveline`, `rlinecurve`, `vhcurveto`, `vvcurveto`, `flex`, `hflex`,
// `hflex1`, `flex1`), hinting stem tracking (`hstem`, `vstem`, `hstemhm`,
// `vstemhm`, `hintmask`, `cntrmask`), subroutines (`callsubr`, `callgsubr`,
// `return`), CFF2 variations (`vsindex`, `blend`), arithmetic/stack/storage
// operators, and `endchar`.
//
// Ported from `read_fonts::ps::charstring` (crates.io/read-fonts@0.47.0).

const std = @import("std");
import { FontData, Cursor, ReadError, Limits } from "../font_data.cp";
import {
    Fixed,
    F2Dot14,
    GlyphId,
    GlyphId16,
    BoundingBoxF32,
    PointF32,
    MatrixF32,
    readBeU16,
    readBeU32,
} from "../../../font-types/src/index.cp";
import {
    PsError,
    CffIndex,
    BlendState,
    OperandStack,
    PsNumber,
    parsePsInt,
} from "./cff_core.cp";

const EMPTY_BYTES: []const u8 = "";

fn charstringSubrBias(count: usize): i32 {
    if (count < 1240) { return 107; }
    if (count < 33900) { return 1131; }
    return 32768;
}

// ============================================================================
// CharString Outline Commands & Sink
// ============================================================================

/// Kind of outline drawing command emitted by `CharStringEvaluator`.
pub enum CharStringCommandKind {
    MoveTo,
    LineTo,
    CurveTo,
    Close,
}

/// A single outline command in 16.16 `Fixed` font-unit coordinates.
///
/// - `MoveTo`: uses `(x0, y0)`
/// - `LineTo`: uses `(x0, y0)`
/// - `CurveTo`: cubic Bezier with control points `(x0, y0)`, `(x1, y1)` and end point `(x2, y2)`
/// - `Close`: closes the current subpath
pub struct CharStringCommand {
    pub kind: CharStringCommandKind;
    pub x0: Fixed;
    pub y0: Fixed;
    pub x1: Fixed;
    pub y1: Fixed;
    pub x2: Fixed;
    pub y2: Fixed;

    pub static fn moveTo(x: Fixed, y: Fixed): CharStringCommand {
        return CharStringCommand {
            kind: CharStringCommandKind.MoveTo,
            x0: x,
            y0: y,
            x1: Fixed.ZERO,
            y1: Fixed.ZERO,
            x2: Fixed.ZERO,
            y2: Fixed.ZERO,
        };
    }

    pub static fn lineTo(x: Fixed, y: Fixed): CharStringCommand {
        return CharStringCommand {
            kind: CharStringCommandKind.LineTo,
            x0: x,
            y0: y,
            x1: Fixed.ZERO,
            y1: Fixed.ZERO,
            x2: Fixed.ZERO,
            y2: Fixed.ZERO,
        };
    }

    pub static fn curveTo(cx0: Fixed, cy0: Fixed, cx1: Fixed, cy1: Fixed, x: Fixed, y: Fixed): CharStringCommand {
        return CharStringCommand {
            kind: CharStringCommandKind.CurveTo,
            x0: cx0,
            y0: cy0,
            x1: cx1,
            y1: cy1,
            x2: x,
            y2: y,
        };
    }

    pub static fn closePath(): CharStringCommand {
        return CharStringCommand {
            kind: CharStringCommandKind.Close,
            x0: Fixed.ZERO,
            y0: Fixed.ZERO,
            x1: Fixed.ZERO,
            y1: Fixed.ZERO,
            x2: Fixed.ZERO,
            y2: Fixed.ZERO,
        };
    }

    pub fn p0(): PointF32 {
        return PointF32.new(_.x0.toF32(), _.y0.toF32());
    }

    pub fn p1(): PointF32 {
        return PointF32.new(_.x1.toF32(), _.y1.toF32());
    }

    pub fn p2(): PointF32 {
        return PointF32.new(_.x2.toF32(), _.y2.toF32());
    }
}

/// Sink that collects evaluated `CharStringCommand`s into an unmanaged list
/// while tracking bounding box and contour count.
pub struct CharStringSink {
    pub list: std.ArrayListUnmanaged(CharStringCommand);
    pub allocator: std.mem.Allocator?;
    pub collectCommands: bool;
    pub commandCount: usize;
    pub contourCount: usize;
    pub hasBounds: bool;
    pub xMin: f32;
    pub yMin: f32;
    pub xMax: f32;
    pub yMax: f32;

    /// Creates a sink that records all commands using `allocator`.
    pub static fn init(allocator: std.mem.Allocator): CharStringSink {
        return CharStringSink {
            list: std.ArrayListUnmanaged(CharStringCommand).empty,
            allocator: allocator,
            collectCommands: true,
            commandCount: 0,
            contourCount: 0,
            hasBounds: false,
            xMin: 0.0,
            yMin: 0.0,
            xMax: 0.0,
            yMax: 0.0,
        };
    }

    /// Creates a zero-allocation metrics-only sink (tracks bbox and counts without storing commands).
    pub static fn metricsOnly(): CharStringSink {
        return CharStringSink {
            list: std.ArrayListUnmanaged(CharStringCommand).empty,
            allocator: null,
            collectCommands: false,
            commandCount: 0,
            contourCount: 0,
            hasBounds: false,
            xMin: 0.0,
            yMin: 0.0,
            xMax: 0.0,
            yMax: 0.0,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.allocator) {
            _.list.deinit(alloc);
        }
    }

    pub fn reset(*_) {
        _.list.clearRetainingCapacity();
        _.commandCount = 0;
        _.contourCount = 0;
        _.hasBounds = false;
        _.xMin = 0.0;
        _.yMin = 0.0;
        _.xMax = 0.0;
        _.yMax = 0.0;
    }

    pub fn commands(): []const CharStringCommand {
        return _.list.items;
    }

    pub fn isEmpty(): bool {
        return _.commandCount == 0;
    }

    pub fn boundingBox(): BoundingBoxF32 {
        if (!_.hasBounds) {
            return BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0);
        }
        return BoundingBoxF32.new(_.xMin, _.yMin, _.xMax, _.yMax);
    }

    fn includePoint(*_, fx: Fixed, fy: Fixed) {
        const x = fx.toF32();
        const y = fy.toF32();
        if (!_.hasBounds) {
            _.xMin = x;
            _.yMin = y;
            _.xMax = x;
            _.yMax = y;
            _.hasBounds = true;
            return;
        }
        if (x < _.xMin) { _.xMin = x; }
        if (x > _.xMax) { _.xMax = x; }
        if (y < _.yMin) { _.yMin = y; }
        if (y > _.yMax) { _.yMax = y; }
    }

    fn pushCmd(*_, cmd: CharStringCommand): void! {
        _.commandCount += 1;
        if (_.collectCommands) {
            if (alloc := _.allocator) {
                _.list.append(alloc, cmd) catch return PsError.OutOfMemory;
            }
        }
    }

    pub fn moveTo(*_, x: Fixed, y: Fixed): void! {
        _.contourCount += 1;
        _.includePoint(x, y);
        try _.pushCmd(CharStringCommand.moveTo(x, y));
    }

    pub fn lineTo(*_, x: Fixed, y: Fixed): void! {
        _.includePoint(x, y);
        try _.pushCmd(CharStringCommand.lineTo(x, y));
    }

    pub fn curveTo(*_, cx0: Fixed, cy0: Fixed, cx1: Fixed, cy1: Fixed, x: Fixed, y: Fixed): void! {
        _.includePoint(cx0, cy0);
        _.includePoint(cx1, cy1);
        _.includePoint(x, y);
        try _.pushCmd(CharStringCommand.curveTo(cx0, cy0, cx1, cy1, x, y));
    }

    pub fn close(*_): void! {
        try _.pushCmd(CharStringCommand.closePath());
    }
}

// ============================================================================
// Type 2 / CFF2 CharString Operators
// ============================================================================

/// Complete Type 2 / CFF2 CharString operator enumeration.
pub enum CharStringOperator {
    // 1-byte operators
    Hstem,
    Vstem,
    Vmoveto,
    Rlineto,
    Hlineto,
    Vlineto,
    Rrcurveto,
    Callsubr,
    Return,
    Endchar,
    Vsindex,
    Blend,
    Hstemhm,
    Hintmask,
    Cntrmask,
    Rmoveto,
    Hmoveto,
    Vstemhm,
    Rcurveline,
    Rlinecurve,
    Vvcurveto,
    Hhcurveto,
    Callgsubr,
    Vhcurveto,
    Hvcurveto,
    // 2-byte escaped (12 <b1>) operators
    And,
    Or,
    Not,
    Abs,
    Add,
    Sub,
    Div,
    Neg,
    Eq,
    Drop,
    Put,
    Get,
    Ifelse,
    Random,
    Mul,
    Sqrt,
    Dup,
    Exch,
    Index,
    Roll,
    Hflex,
    Flex,
    Hflex1,
    Flex1,
}

/// Decodes a 1-byte Type 2 / CFF2 CharString opcode.
pub fn charstringOpFromByte(b0: u8): CharStringOperator? {
    if (b0 == 1) { return CharStringOperator.Hstem; }
    if (b0 == 3) { return CharStringOperator.Vstem; }
    if (b0 == 4) { return CharStringOperator.Vmoveto; }
    if (b0 == 5) { return CharStringOperator.Rlineto; }
    if (b0 == 6) { return CharStringOperator.Hlineto; }
    if (b0 == 7) { return CharStringOperator.Vlineto; }
    if (b0 == 8) { return CharStringOperator.Rrcurveto; }
    if (b0 == 10) { return CharStringOperator.Callsubr; }
    if (b0 == 11) { return CharStringOperator.Return; }
    if (b0 == 14) { return CharStringOperator.Endchar; }
    if (b0 == 15) { return CharStringOperator.Vsindex; }
    if (b0 == 16) { return CharStringOperator.Blend; }
    if (b0 == 18) { return CharStringOperator.Hstemhm; }
    if (b0 == 19) { return CharStringOperator.Hintmask; }
    if (b0 == 20) { return CharStringOperator.Cntrmask; }
    if (b0 == 21) { return CharStringOperator.Rmoveto; }
    if (b0 == 22) { return CharStringOperator.Hmoveto; }
    if (b0 == 23) { return CharStringOperator.Vstemhm; }
    if (b0 == 24) { return CharStringOperator.Rcurveline; }
    if (b0 == 25) { return CharStringOperator.Rlinecurve; }
    if (b0 == 26) { return CharStringOperator.Vvcurveto; }
    if (b0 == 27) { return CharStringOperator.Hhcurveto; }
    if (b0 == 29) { return CharStringOperator.Callgsubr; }
    if (b0 == 30) { return CharStringOperator.Vhcurveto; }
    if (b0 == 31) { return CharStringOperator.Hvcurveto; }
    return null;
}

/// Decodes a 2-byte (`12 <b1>`) Type 2 / CFF2 CharString escaped opcode.
pub fn charstringOpFromEscapedByte(b1: u8): CharStringOperator? {
    if (b1 == 3) { return CharStringOperator.And; }
    if (b1 == 4) { return CharStringOperator.Or; }
    if (b1 == 5) { return CharStringOperator.Not; }
    if (b1 == 9) { return CharStringOperator.Abs; }
    if (b1 == 10) { return CharStringOperator.Add; }
    if (b1 == 11) { return CharStringOperator.Sub; }
    if (b1 == 12) { return CharStringOperator.Div; }
    if (b1 == 14) { return CharStringOperator.Neg; }
    if (b1 == 15) { return CharStringOperator.Eq; }
    if (b1 == 18) { return CharStringOperator.Drop; }
    if (b1 == 20) { return CharStringOperator.Put; }
    if (b1 == 21) { return CharStringOperator.Get; }
    if (b1 == 22) { return CharStringOperator.Ifelse; }
    if (b1 == 23) { return CharStringOperator.Random; }
    if (b1 == 24) { return CharStringOperator.Mul; }
    if (b1 == 26) { return CharStringOperator.Sqrt; }
    if (b1 == 27) { return CharStringOperator.Dup; }
    if (b1 == 28) { return CharStringOperator.Exch; }
    if (b1 == 29) { return CharStringOperator.Index; }
    if (b1 == 30) { return CharStringOperator.Roll; }
    if (b1 == 34) { return CharStringOperator.Hflex; }
    if (b1 == 35) { return CharStringOperator.Flex; }
    if (b1 == 36) { return CharStringOperator.Hflex1; }
    if (b1 == 37) { return CharStringOperator.Flex1; }
    return null;
}

// ============================================================================
// Evaluation State & Subroutine Call Frame
// ============================================================================

/// Active bytecode frame on the subroutine call stack.
pub struct SubrFrame {
    pub bytes: []const u8;
    pub pos: usize;

    pub static fn empty(): SubrFrame {
        return SubrFrame { bytes: EMPTY_BYTES, pos: 0 };
    }

    pub static fn new(bytes: []const u8): SubrFrame {
        return SubrFrame { bytes: bytes, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.bytes.len) { return 0; }
        return _.bytes.len - _.pos;
    }

    pub fn readByte(*_): u8! {
        if (_.pos >= _.bytes.len) { return PsError.UnexpectedEof; }
        const b = _.bytes[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn skip(*_, n: usize): void! {
        if (n > _.remaining()) { return PsError.UnexpectedEof; }
        _.pos += n;
    }
}

/// Complete mutable execution state for a Type 2 / CFF2 CharString evaluation.
pub struct EvalState {
    pub isCff2: bool;
    pub x: Fixed;
    pub y: Fixed;
    pub startX: Fixed;
    pub startY: Fixed;
    pub isOpen: bool;
    pub hasWidth: bool;
    pub width: Fixed;
    pub widthParsed: bool;
    pub stemCount: usize;
    pub stack: OperandStack;
    pub transient: [32]Fixed;
    pub frames: [12]SubrFrame;
    pub frameDepth: usize;
    pub blend: BlendState;
    pub rngState: u32;
    pub finished: bool;

    pub static fn init(isCff2: bool, blend: BlendState): EvalState {
        return EvalState {
            isCff2: isCff2,
            x: Fixed.ZERO,
            y: Fixed.ZERO,
            startX: Fixed.ZERO,
            startY: Fixed.ZERO,
            isOpen: false,
            hasWidth: false,
            width: Fixed.ZERO,
            widthParsed: isCff2,
            stemCount: 0,
            stack: OperandStack.new(isCff2),
            transient: [Fixed.ZERO; 32],
            frames: [SubrFrame.empty(); 12],
            frameDepth: 0,
            blend: blend,
            rngState: 0x12345678,
            finished: false,
        };
    }

    pub fn pushFrame(*_, bytes: []const u8): void! {
        if (_.frameDepth >= Limits.MAX_SUBR_NESTING + 1 || _.frameDepth >= 12) {
            return PsError.SubrNestingLimit;
        }
        _.frames[_.frameDepth] = SubrFrame.new(bytes);
        _.frameDepth += 1;
    }

    pub fn popFrame(*_) {
        if (_.frameDepth > 0) {
            _.frameDepth -= 1;
        }
    }

    /// Consumes an optional CFF1 glyph width argument if the stack has `oddParity` extra element.
    ///
    /// Returns the starting stack index of the real operator operands (`0` or `1`).
    pub fn consumeOptionalWidth(*_, hasExtraArg: bool): usize {
        if (_.widthParsed) {
            return 0;
        }
        _.widthParsed = true;
        if (hasExtraArg && _.stack.len() >= 1) {
            _.hasWidth = true;
            _.width = _.stack.values[0].toFixed();
            return 1;
        }
        return 0;
    }

    /// Emits a `Close` command if a subpath is currently open.
    pub fn closeIfOpen(*_, sink: *CharStringSink): void! {
        if (_.isOpen) {
            try sink.close();
            _.isOpen = false;
        }
    }

    /// Emits a `MoveTo` command, closing any prior open subpath first.
    pub fn emitMoveTo(*_, sink: *CharStringSink, dx: Fixed, dy: Fixed): void! {
        try _.closeIfOpen(sink);
        _.x = _.x.wrappingAdd(dx);
        _.y = _.y.wrappingAdd(dy);
        _.startX = _.x;
        _.startY = _.y;
        _.isOpen = true;
        try sink.moveTo(_.x, _.y);
    }

    /// Emits a `LineTo` command relative to the current point.
    pub fn emitLineTo(*_, sink: *CharStringSink, dx: Fixed, dy: Fixed): void! {
        _.x = _.x.wrappingAdd(dx);
        _.y = _.y.wrappingAdd(dy);
        if (!_.isOpen) {
            _.startX = _.x;
            _.startY = _.y;
            _.isOpen = true;
        }
        try sink.lineTo(_.x, _.y);
    }

    /// Emits a cubic `CurveTo` command with three chained relative deltas.
    pub fn emitCurveTo(
        *_,
        sink: *CharStringSink,
        dx1: Fixed,
        dy1: Fixed,
        dx2: Fixed,
        dy2: Fixed,
        dx3: Fixed,
        dy3: Fixed,
    ): void! {
        const cx0 = _.x.wrappingAdd(dx1);
        const cy0 = _.y.wrappingAdd(dy1);
        const cx1 = cx0.wrappingAdd(dx2);
        const cy1 = cy0.wrappingAdd(dy2);
        const endX = cx1.wrappingAdd(dx3);
        const endY = cy1.wrappingAdd(dy3);
        _.x = endX;
        _.y = endY;
        if (!_.isOpen) {
            _.startX = endX;
            _.startY = endY;
            _.isOpen = true;
        }
        try sink.curveTo(cx0, cy0, cx1, cy1, endX, endY);
    }
}

// ============================================================================
// CharString Evaluator
// ============================================================================

/// Result summary returned after evaluating a Type 2 / CFF2 CharString.
pub struct EvalResult {
    pub hasWidth: bool;
    pub widthDelta: Fixed;
    pub stemCount: usize;
    pub commandCount: usize;
    pub contourCount: usize;
    pub bbox: BoundingBoxF32;
}

/// Complete Type 2 / CFF2 CharString bytecode interpreter.
pub struct CharStringEvaluator {
    pub isCff2: bool;
    pub globalSubrs: CffIndex;
    pub localSubrs: CffIndex;
    pub blend: BlendState;

    pub static fn new(
        isCff2: bool,
        globalSubrs: CffIndex,
        localSubrs: CffIndex,
        blend: BlendState,
    ): CharStringEvaluator {
        return CharStringEvaluator {
            isCff2: isCff2,
            globalSubrs: globalSubrs,
            localSubrs: localSubrs,
            blend: blend,
        };
    }

    /// Evaluates `charstringBytes` and emits outline commands into `sink`.
    pub fn evaluate(charstringBytes: []const u8, sink: *CharStringSink): EvalResult! {
        let state = EvalState.init(_.isCff2, _.blend);
        try state.pushFrame(charstringBytes);

        while (state.frameDepth > 0 && !state.finished) {
            const topIdx = state.frameDepth - 1;
            if (state.frames[topIdx].remaining() == 0) {
                state.popFrame();
                continue;
            }
            const b0 = try state.frames[topIdx].readByte();
            if (b0 == 28) {
                const hi = try state.frames[topIdx].readByte();
                const lo = try state.frames[topIdx].readByte();
                const raw: u16 = (@as(u16, hi) << 8) | @as(u16, lo);
                const signed: i16 = @bitCast(raw);
                try state.stack.pushI32(@as(i32, signed));
                continue;
            }
            if (b0 >= 32 && b0 <= 246) {
                try state.stack.pushI32(@as(i32, b0) - 139);
                continue;
            }
            if (b0 >= 247 && b0 <= 250) {
                const b1 = try state.frames[topIdx].readByte();
                try state.stack.pushI32((@as(i32, b0) - 247) * 256 + @as(i32, b1) + 108);
                continue;
            }
            if (b0 >= 251 && b0 <= 254) {
                const b1 = try state.frames[topIdx].readByte();
                try state.stack.pushI32(-(@as(i32, b0) - 251) * 256 - @as(i32, b1) - 108);
                continue;
            }
            if (b0 == 255) {
                // Type 2 16.16 signed fixed-point number (4 big-endian bytes)
                const b1 = try state.frames[topIdx].readByte();
                const b2 = try state.frames[topIdx].readByte();
                const b3 = try state.frames[topIdx].readByte();
                const b4 = try state.frames[topIdx].readByte();
                const raw: u32 = (@as(u32, b1) << 24)
                    | (@as(u32, b2) << 16)
                    | (@as(u32, b3) << 8)
                    | @as(u32, b4);
                const bits: i32 = @bitCast(raw);
                try state.stack.pushFixed(Fixed.fromBits(bits));
                continue;
            }
            if (b0 == 12) {
                const b1 = try state.frames[topIdx].readByte();
                const op = charstringOpFromEscapedByte(b1) orelse return PsError.InvalidOperator;
                try _.execOperator(&state, op, sink);
                continue;
            }
            const op = charstringOpFromByte(b0) orelse return PsError.InvalidOperator;
            try _.execOperator(&state, op, sink);
        }

        // CFF2 has no explicit endchar; close any remaining open subpath.
        try state.closeIfOpen(sink);

        return EvalResult {
            hasWidth: state.hasWidth,
            widthDelta: state.width,
            stemCount: state.stemCount,
            commandCount: sink.commandCount,
            contourCount: sink.contourCount,
            bbox: sink.boundingBox(),
        };
    }

    fn execOperator(state: *EvalState, op: CharStringOperator, sink: *CharStringSink): void! {
        switch (op) {
            CharStringOperator.Hstem,
            CharStringOperator.Vstem,
            CharStringOperator.Hstemhm,
            CharStringOperator.Vstemhm => {
                const start = state.consumeOptionalWidth((state.stack.len() % 2) == 1);
                const count = state.stack.len() - start;
                state.stemCount += count / 2;
                state.stack.clear();
            }
            CharStringOperator.Hintmask,
            CharStringOperator.Cntrmask => {
                // Any remaining operands on the stack define implicit vstem hints.
                if (state.stack.len() > 0) {
                    const start = state.consumeOptionalWidth((state.stack.len() % 2) == 1);
                    const count = state.stack.len() - start;
                    state.stemCount += count / 2;
                    state.stack.clear();
                } else if (!state.widthParsed) {
                    state.widthParsed = true;
                }
                const maskBytes = (state.stemCount + 7) / 8;
                if (state.frameDepth > 0 && maskBytes > 0) {
                    try state.frames[state.frameDepth - 1].skip(maskBytes);
                }
            }
            CharStringOperator.Rmoveto => {
                const start = state.consumeOptionalWidth(state.stack.len() > 2);
                if (state.stack.len() < start + 2) { return PsError.StackUnderflow; }
                const dx = state.stack.values[start].toFixed();
                const dy = state.stack.values[start + 1].toFixed();
                try state.emitMoveTo(sink, dx, dy);
                state.stack.clear();
            }
            CharStringOperator.Hmoveto => {
                const start = state.consumeOptionalWidth(state.stack.len() > 1);
                if (state.stack.len() < start + 1) { return PsError.StackUnderflow; }
                const dx = state.stack.values[start].toFixed();
                try state.emitMoveTo(sink, dx, Fixed.ZERO);
                state.stack.clear();
            }
            CharStringOperator.Vmoveto => {
                const start = state.consumeOptionalWidth(state.stack.len() > 1);
                if (state.stack.len() < start + 1) { return PsError.StackUnderflow; }
                const dy = state.stack.values[start].toFixed();
                try state.emitMoveTo(sink, Fixed.ZERO, dy);
                state.stack.clear();
            }
            CharStringOperator.Rlineto => {
                let i: usize = 0;
                while (i + 2 <= state.stack.len()) {
                    const dx = state.stack.values[i].toFixed();
                    const dy = state.stack.values[i + 1].toFixed();
                    try state.emitLineTo(sink, dx, dy);
                    i += 2;
                }
                state.stack.clear();
            }
            CharStringOperator.Hlineto => {
                let horiz = true;
                let i: usize = 0;
                while (i < state.stack.len()) {
                    const d = state.stack.values[i].toFixed();
                    if (horiz) {
                        try state.emitLineTo(sink, d, Fixed.ZERO);
                    } else {
                        try state.emitLineTo(sink, Fixed.ZERO, d);
                    }
                    horiz = !horiz;
                    i += 1;
                }
                state.stack.clear();
            }
            CharStringOperator.Vlineto => {
                let horiz = false;
                let i: usize = 0;
                while (i < state.stack.len()) {
                    const d = state.stack.values[i].toFixed();
                    if (horiz) {
                        try state.emitLineTo(sink, d, Fixed.ZERO);
                    } else {
                        try state.emitLineTo(sink, Fixed.ZERO, d);
                    }
                    horiz = !horiz;
                    i += 1;
                }
                state.stack.clear();
            }
            CharStringOperator.Rrcurveto => {
                let i: usize = 0;
                while (i + 6 <= state.stack.len()) {
                    try state.emitCurveTo(
                        sink,
                        state.stack.values[i].toFixed(),
                        state.stack.values[i + 1].toFixed(),
                        state.stack.values[i + 2].toFixed(),
                        state.stack.values[i + 3].toFixed(),
                        state.stack.values[i + 4].toFixed(),
                        state.stack.values[i + 5].toFixed(),
                    );
                    i += 6;
                }
                state.stack.clear();
            }
            CharStringOperator.Hhcurveto => {
                let i: usize = 0;
                let dy1 = Fixed.ZERO;
                if ((state.stack.len() % 4) == 1) {
                    dy1 = state.stack.values[0].toFixed();
                    i = 1;
                }
                while (i + 4 <= state.stack.len()) {
                    const dx1 = state.stack.values[i].toFixed();
                    const dx2 = state.stack.values[i + 1].toFixed();
                    const dy2 = state.stack.values[i + 2].toFixed();
                    const dx3 = state.stack.values[i + 3].toFixed();
                    try state.emitCurveTo(sink, dx1, dy1, dx2, dy2, dx3, Fixed.ZERO);
                    dy1 = Fixed.ZERO;
                    i += 4;
                }
                state.stack.clear();
            }
            CharStringOperator.Vvcurveto => {
                let i: usize = 0;
                let dx1 = Fixed.ZERO;
                if ((state.stack.len() % 4) == 1) {
                    dx1 = state.stack.values[0].toFixed();
                    i = 1;
                }
                while (i + 4 <= state.stack.len()) {
                    const dy1 = state.stack.values[i].toFixed();
                    const dx2 = state.stack.values[i + 1].toFixed();
                    const dy2 = state.stack.values[i + 2].toFixed();
                    const dy3 = state.stack.values[i + 3].toFixed();
                    try state.emitCurveTo(sink, dx1, dy1, dx2, dy2, Fixed.ZERO, dy3);
                    dx1 = Fixed.ZERO;
                    i += 4;
                }
                state.stack.clear();
            }
            CharStringOperator.Hvcurveto => {
                try _.execAlternatingCurve(state, sink, true);
                state.stack.clear();
            }
            CharStringOperator.Vhcurveto => {
                try _.execAlternatingCurve(state, sink, false);
                state.stack.clear();
            }
            CharStringOperator.Rcurveline => {
                if (state.stack.len() < 8) { return PsError.StackUnderflow; }
                const curveEnd = state.stack.len() - 2;
                let i: usize = 0;
                while (i + 6 <= curveEnd) {
                    try state.emitCurveTo(
                        sink,
                        state.stack.values[i].toFixed(),
                        state.stack.values[i + 1].toFixed(),
                        state.stack.values[i + 2].toFixed(),
                        state.stack.values[i + 3].toFixed(),
                        state.stack.values[i + 4].toFixed(),
                        state.stack.values[i + 5].toFixed(),
                    );
                    i += 6;
                }
                try state.emitLineTo(
                    sink,
                    state.stack.values[curveEnd].toFixed(),
                    state.stack.values[curveEnd + 1].toFixed(),
                );
                state.stack.clear();
            }
            CharStringOperator.Rlinecurve => {
                if (state.stack.len() < 8) { return PsError.StackUnderflow; }
                const lineEnd = state.stack.len() - 6;
                let i: usize = 0;
                while (i + 2 <= lineEnd) {
                    try state.emitLineTo(
                        sink,
                        state.stack.values[i].toFixed(),
                        state.stack.values[i + 1].toFixed(),
                    );
                    i += 2;
                }
                try state.emitCurveTo(
                    sink,
                    state.stack.values[lineEnd].toFixed(),
                    state.stack.values[lineEnd + 1].toFixed(),
                    state.stack.values[lineEnd + 2].toFixed(),
                    state.stack.values[lineEnd + 3].toFixed(),
                    state.stack.values[lineEnd + 4].toFixed(),
                    state.stack.values[lineEnd + 5].toFixed(),
                );
                state.stack.clear();
            }
            CharStringOperator.Hflex => {
                if (state.stack.len() < 7) { return PsError.StackUnderflow; }
                const dx1 = state.stack.values[0].toFixed();
                const dx2 = state.stack.values[1].toFixed();
                const dy2 = state.stack.values[2].toFixed();
                const dx3 = state.stack.values[3].toFixed();
                const dx4 = state.stack.values[4].toFixed();
                const dx5 = state.stack.values[5].toFixed();
                const dx6 = state.stack.values[6].toFixed();
                try state.emitCurveTo(sink, dx1, Fixed.ZERO, dx2, dy2, dx3, Fixed.ZERO);
                try state.emitCurveTo(sink, dx4, Fixed.ZERO, dx5, dy2.neg(), dx6, Fixed.ZERO);
                state.stack.clear();
            }
            CharStringOperator.Flex => {
                if (state.stack.len() < 13) { return PsError.StackUnderflow; }
                try state.emitCurveTo(
                    sink,
                    state.stack.values[0].toFixed(),
                    state.stack.values[1].toFixed(),
                    state.stack.values[2].toFixed(),
                    state.stack.values[3].toFixed(),
                    state.stack.values[4].toFixed(),
                    state.stack.values[5].toFixed(),
                );
                try state.emitCurveTo(
                    sink,
                    state.stack.values[6].toFixed(),
                    state.stack.values[7].toFixed(),
                    state.stack.values[8].toFixed(),
                    state.stack.values[9].toFixed(),
                    state.stack.values[10].toFixed(),
                    state.stack.values[11].toFixed(),
                );
                state.stack.clear();
            }
            CharStringOperator.Hflex1 => {
                if (state.stack.len() < 9) { return PsError.StackUnderflow; }
                const dx1 = state.stack.values[0].toFixed();
                const dy1 = state.stack.values[1].toFixed();
                const dx2 = state.stack.values[2].toFixed();
                const dy2 = state.stack.values[3].toFixed();
                const dx3 = state.stack.values[4].toFixed();
                const dx4 = state.stack.values[5].toFixed();
                const dx5 = state.stack.values[6].toFixed();
                const dy5 = state.stack.values[7].toFixed();
                const dx6 = state.stack.values[8].toFixed();
                const dy6 = dy1.wrappingAdd(dy2).wrappingAdd(dy5).neg();
                try state.emitCurveTo(sink, dx1, dy1, dx2, dy2, dx3, Fixed.ZERO);
                try state.emitCurveTo(sink, dx4, Fixed.ZERO, dx5, dy5, dx6, dy6);
                state.stack.clear();
            }
            CharStringOperator.Flex1 => {
                if (state.stack.len() < 11) { return PsError.StackUnderflow; }
                const dx1 = state.stack.values[0].toFixed();
                const dy1 = state.stack.values[1].toFixed();
                const dx2 = state.stack.values[2].toFixed();
                const dy2 = state.stack.values[3].toFixed();
                const dx3 = state.stack.values[4].toFixed();
                const dy3 = state.stack.values[5].toFixed();
                const dx4 = state.stack.values[6].toFixed();
                const dy4 = state.stack.values[7].toFixed();
                const dx5 = state.stack.values[8].toFixed();
                const dy5 = state.stack.values[9].toFixed();
                const d6 = state.stack.values[10].toFixed();
                const sumX = dx1.wrappingAdd(dx2).wrappingAdd(dx3).wrappingAdd(dx4).wrappingAdd(dx5);
                const sumY = dy1.wrappingAdd(dy2).wrappingAdd(dy3).wrappingAdd(dy4).wrappingAdd(dy5);
                let dx6 = Fixed.ZERO;
                let dy6 = Fixed.ZERO;
                if (sumX.abs().toBits() > sumY.abs().toBits()) {
                    dx6 = d6;
                    dy6 = sumY.neg();
                } else {
                    dx6 = sumX.neg();
                    dy6 = d6;
                }
                try state.emitCurveTo(sink, dx1, dy1, dx2, dy2, dx3, dy3);
                try state.emitCurveTo(sink, dx4, dy4, dx5, dy5, dx6, dy6);
                state.stack.clear();
            }
            CharStringOperator.Callsubr => {
                if (_.localSubrs.isEmpty()) { return PsError.MissingSubrs; }
                const biased = try state.stack.popI32();
                const bias = charstringSubrBias(_.localSubrs.len());
                const idxSigned = @as(i64, biased) + @as(i64, bias);
                if (idxSigned < 0 || @as(usize, @intCast(idxSigned)) >= _.localSubrs.len()) {
                    return PsError.InvalidSubrIndex;
                }
                const subrBytes = try _.localSubrs.get(@intCast(idxSigned));
                try state.pushFrame(subrBytes);
            }
            CharStringOperator.Callgsubr => {
                if (_.globalSubrs.isEmpty()) { return PsError.MissingSubrs; }
                const biased = try state.stack.popI32();
                const bias = charstringSubrBias(_.globalSubrs.len());
                const idxSigned = @as(i64, biased) + @as(i64, bias);
                if (idxSigned < 0 || @as(usize, @intCast(idxSigned)) >= _.globalSubrs.len()) {
                    return PsError.InvalidSubrIndex;
                }
                const subrBytes = try _.globalSubrs.get(@intCast(idxSigned));
                try state.pushFrame(subrBytes);
            }
            CharStringOperator.Return => {
                state.popFrame();
            }
            CharStringOperator.Endchar => {
                * = state.consumeOptionalWidth(state.stack.len() == 1 || state.stack.len() == 5);
                try state.closeIfOpen(sink);
                state.stack.clear();
                state.finished = true;
            }
            CharStringOperator.Vsindex => {
                const idx = try state.stack.popI32();
                if (idx < 0 || idx > 65535) { return PsError.InvalidBlend; }
                try state.blend.setStoreIndex(@intCast(idx));
            }
            CharStringOperator.Blend => {
                try state.stack.applyBlend(state.blend);
            }
            // Arithmetic / Logical / Storage / Stack Type 2 operators
            CharStringOperator.Abs => {
                const v = try state.stack.popFixed();
                try state.stack.pushFixed(v.abs());
            }
            CharStringOperator.Add => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                try state.stack.pushFixed(a.wrappingAdd(b));
            }
            CharStringOperator.Sub => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                try state.stack.pushFixed(a.wrappingSub(b));
            }
            CharStringOperator.Div => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                if (b.toBits() == 0) {
                    try state.stack.pushFixed(Fixed.ZERO);
                } else {
                    try state.stack.pushFixed(a.div(b));
                }
            }
            CharStringOperator.Neg => {
                const a = try state.stack.popFixed();
                try state.stack.pushFixed(a.neg());
            }
            CharStringOperator.Mul => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                try state.stack.pushFixed(a.mul(b));
            }
            CharStringOperator.Sqrt => {
                const a = try state.stack.popFixed();
                const f = a.toF64();
                if (f <= 0.0) {
                    try state.stack.pushFixed(Fixed.ZERO);
                } else {
                    try state.stack.pushFixed(Fixed.fromF64(@sqrt(f)));
                }
            }
            CharStringOperator.And => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                try state.stack.pushI32(if (a.toBits() != 0 && b.toBits() != 0) 1 else 0);
            }
            CharStringOperator.Or => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                try state.stack.pushI32(if (a.toBits() != 0 || b.toBits() != 0) 1 else 0);
            }
            CharStringOperator.Not => {
                const a = try state.stack.popFixed();
                try state.stack.pushI32(if (a.toBits() == 0) 1 else 0);
            }
            CharStringOperator.Eq => {
                const b = try state.stack.popFixed();
                const a = try state.stack.popFixed();
                try state.stack.pushI32(if (a.eql(b)) 1 else 0);
            }
            CharStringOperator.Ifelse => {
                const v2 = try state.stack.popFixed();
                const v1 = try state.stack.popFixed();
                const s2 = try state.stack.pop();
                const s1 = try state.stack.pop();
                try state.stack.push(if (v1.toBits() <= v2.toBits()) s1 else s2);
            }
            CharStringOperator.Drop => {
                * = try state.stack.pop();
            }
            CharStringOperator.Dup => {
                if (state.stack.isEmpty()) { return PsError.StackUnderflow; }
                const top = state.stack.values[state.stack.top - 1];
                try state.stack.push(top);
            }
            CharStringOperator.Exch => {
                const b = try state.stack.pop();
                const a = try state.stack.pop();
                try state.stack.push(b);
                try state.stack.push(a);
            }
            CharStringOperator.Put => {
                const idx = try state.stack.popI32();
                const val = try state.stack.popFixed();
                if (idx >= 0 && idx < 32) {
                    const slot: usize = @intCast(idx);
                    state.transient[slot] = val;
                }
            }
            CharStringOperator.Get => {
                const idx = try state.stack.popI32();
                if (idx >= 0 && idx < 32) {
                    const slot: usize = @intCast(idx);
                    try state.stack.pushFixed(state.transient[slot]);
                } else {
                    try state.stack.pushFixed(Fixed.ZERO);
                }
            }
            CharStringOperator.Index => {
                const rawIdx = try state.stack.popI32();
                if (state.stack.isEmpty()) { return PsError.StackUnderflow; }
                const clamped: usize = if (rawIdx < 0) 0 else @intCast(rawIdx);
                const pos = if (clamped >= state.stack.top) 0 else state.stack.top - 1 - clamped;
                try state.stack.push(state.stack.values[pos]);
            }
            CharStringOperator.Roll => {
                const j = try state.stack.popI32();
                const nRaw = try state.stack.popI32();
                if (nRaw <= 0) { return; }
                const n: usize = @intCast(nRaw);
                if (n > state.stack.top) { return PsError.StackUnderflow; }
                const base = state.stack.top - n;
                let shift = @mod(j, nRaw);
                if (shift < 0) { shift += nRaw; }
                let s: usize = @intCast(shift);
                while (s > 0) {
                    const last = state.stack.values[base + n - 1];
                    let k: usize = n - 1;
                    while (k > 0) {
                        state.stack.values[base + k] = state.stack.values[base + k - 1];
                        k -= 1;
                    }
                    state.stack.values[base] = last;
                    s -= 1;
                }
            }
            CharStringOperator.Random => {
                // Deterministic LCG in (0, 1] represented as 16.16 Fixed
                state.rngState = state.rngState *% 1664525 +% 1013904223;
                const frac: i32 = @as(i32, @intCast((state.rngState >> 16) & 0xFFFF));
                try state.stack.pushFixed(Fixed.fromBits(if (frac == 0) 1 else frac));
            }
        }
    }

    fn execAlternatingCurve(state: *EvalState, sink: *CharStringSink, startHoriz: bool): void! {
        let horiz = startHoriz;
        let i: usize = 0;
        const n = state.stack.len();
        while (i + 4 <= n) {
            const remaining = n - i;
            const hasExtra = (remaining == 5);
            if (horiz) {
                const dx1 = state.stack.values[i].toFixed();
                const dx2 = state.stack.values[i + 1].toFixed();
                const dy2 = state.stack.values[i + 2].toFixed();
                const dy3 = state.stack.values[i + 3].toFixed();
                const dx3 = if (hasExtra) state.stack.values[i + 4].toFixed() else Fixed.ZERO;
                try state.emitCurveTo(sink, dx1, Fixed.ZERO, dx2, dy2, dx3, dy3);
            } else {
                const dy1 = state.stack.values[i].toFixed();
                const dx2 = state.stack.values[i + 1].toFixed();
                const dy2 = state.stack.values[i + 2].toFixed();
                const dx3 = state.stack.values[i + 3].toFixed();
                const dy3 = if (hasExtra) state.stack.values[i + 4].toFixed() else Fixed.ZERO;
                try state.emitCurveTo(sink, Fixed.ZERO, dy1, dx2, dy2, dx3, dy3);
            }
            i += if (hasExtra) 5 else 4;
            horiz = !horiz;
        }
    }
}
