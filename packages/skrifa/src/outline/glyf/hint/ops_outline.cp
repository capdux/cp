// TrueType VM graphics-vector and outline manipulation opcodes.
//
// Ported from `skrifa::outline::glyf::hint::engine::{graphics, outline, delta}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { PointI32 } from "../../../../../font-types/src/index.cp";
import { HintError } from "../../error.cp";
import { ValueStack } from "./value_stack.cp";
import { GraphicsState, UnitVector, ZonePointer } from "./graphics.cp";
import { Zone, TOUCH_X, TOUCH_Y } from "./zone.cp";
import { Cvt } from "./cvt.cp";
import { mulDiv, absI32 } from "./math.cp";

// ============================================================================
// Borrow-Safe Zone Access Helpers
// ============================================================================

fn readZonePoint(zp: ZonePointer, idx: usize, twilight: Zone, glyph: Zone): PointI32! {
    return if (zp == .twilight) twilight.point(idx) else glyph.point(idx);
}

fn readZoneOrig(zp: ZonePointer, idx: usize, twilight: Zone, glyph: Zone): PointI32! {
    return if (zp == .twilight) twilight.originalPoint(idx) else glyph.originalPoint(idx);
}

fn moveZonePoint(
    zp: ZonePointer,
    idx: usize,
    dist: i32,
    gs: GraphicsState,
    twilight: *Zone,
    glyph: *Zone,
): void! {
    if (zp == .twilight) {
        try twilight.movePoint(idx, dist, gs);
    } else {
        try glyph.movePoint(idx, dist, gs);
    }
}

fn touchZonePoint(zp: ZonePointer, idx: usize, gs: GraphicsState, twilight: *Zone, glyph: *Zone) {
    if (zp == .twilight) {
        twilight.touch(idx, gs);
    } else {
        glyph.touch(idx, gs);
    }
}

/// Computes the pixel delta for `DELTAP1..3` / `DELTAC1..3` exception byte `arg`.
fn decodeDeltaException(arg: i32, deltaShift: u16, basePpem: i32, currentPpem: i32): i32? {
    const relPpem: i32 = (arg >> 4) & 0x0F;
    const targetPpem = basePpem +% relPpem;
    if (targetPpem != currentPpem) return null;
    const magCode: i32 = arg & 0x0F;
    const steps: i32 = if (magCode < 8) (magCode - 8) else (magCode - 7);
    const shift: u5 = @intCast(@min(deltaShift, 6));
    const stepSize: i32 = @as(i32, 64) >> shift;
    return steps *% stepSize;
}

// ============================================================================
// Outline & Graphics-Vector Opcode Executor
// ============================================================================

/// Executes all TrueType vector, reference-point, zone-pointer, outline movement,
/// delta, and IUP instructions. Returns `true` if `opcode` was handled.
pub fn execOutlineOpcode(
    opcode: u8,
    stack: *ValueStack,
    gs: *GraphicsState,
    cvt: *Cvt,
    twilight: *Zone,
    glyph: *Zone,
): bool! {
    switch (opcode) {
        // ---- Freedom & Projection Vectors ----
        0x00 => {
            gs.setProjVector(UnitVector.Y_AXIS);
            gs.setFreedomVector(UnitVector.Y_AXIS);
        },
        0x01 => {
            gs.setProjVector(UnitVector.X_AXIS);
            gs.setFreedomVector(UnitVector.X_AXIS);
        },
        0x02 => gs.setProjVector(UnitVector.Y_AXIS),
        0x03 => gs.setProjVector(UnitVector.X_AXIS),
        0x04 => gs.setFreedomVector(UnitVector.Y_AXIS),
        0x05 => gs.setFreedomVector(UnitVector.X_AXIS),
        0x06, 0x07 => {
            // SPVTL[0/1]
            const p1Idx = try stack.popUsize();
            const p2Idx = try stack.popUsize();
            const pt1 = try readZonePoint(gs.zp1, p1Idx, twilight.*, glyph.*);
            const pt2 = try readZonePoint(gs.zp2, p2Idx, twilight.*, glyph.*);
            const v = UnitVector.fromLine(pt1.x -% pt2.x, pt1.y -% pt2.y, (opcode & 1) != 0);
            gs.setProjVector(v);
        },
        0x08, 0x09 => {
            // SFVTL[0/1]
            const p1Idx = try stack.popUsize();
            const p2Idx = try stack.popUsize();
            const pt1 = try readZonePoint(gs.zp1, p1Idx, twilight.*, glyph.*);
            const pt2 = try readZonePoint(gs.zp2, p2Idx, twilight.*, glyph.*);
            const v = UnitVector.fromLine(pt1.x -% pt2.x, pt1.y -% pt2.y, (opcode & 1) != 0);
            gs.setFreedomVector(v);
        },
        0x86, 0x87 => {
            // SDPVTL[0/1]
            const p1Idx = try stack.popUsize();
            const p2Idx = try stack.popUsize();
            const op1 = try readZoneOrig(gs.zp1, p1Idx, twilight.*, glyph.*);
            const op2 = try readZoneOrig(gs.zp2, p2Idx, twilight.*, glyph.*);
            const cp1 = try readZonePoint(gs.zp1, p1Idx, twilight.*, glyph.*);
            const cp2 = try readZonePoint(gs.zp2, p2Idx, twilight.*, glyph.*);
            gs.dualProjVector = UnitVector.fromLine(op1.x -% op2.x, op1.y -% op2.y, (opcode & 1) != 0);
            gs.projVector = UnitVector.fromLine(cp1.x -% cp2.x, cp1.y -% cp2.y, (opcode & 1) != 0);
            gs.updateProjection();
        },
        0x0A => {
            const y = try stack.pop();
            const x = try stack.pop();
            gs.setProjVector(UnitVector.new(x, y));
        },
        0x0B => {
            const y = try stack.pop();
            const x = try stack.pop();
            gs.setFreedomVector(UnitVector.new(x, y));
        },
        0x0C => {
            try stack.push(gs.projVector.x);
            try stack.push(gs.projVector.y);
        },
        0x0D => {
            try stack.push(gs.freedomVector.x);
            try stack.push(gs.freedomVector.y);
        },
        0x0E => gs.setFreedomVector(gs.projVector),

        // ---- Reference Points & Zone Pointers ----
        0x10 => gs.rp0 = try stack.popUsize(),
        0x11 => gs.rp1 = try stack.popUsize(),
        0x12 => gs.rp2 = try stack.popUsize(),
        0x13 => {
            const z = try stack.pop();
            gs.zp0 = ZonePointer.fromI32(z) orelse return HintError.InvalidZoneIndex;
        },
        0x14 => {
            const z = try stack.pop();
            gs.zp1 = ZonePointer.fromI32(z) orelse return HintError.InvalidZoneIndex;
        },
        0x15 => {
            const z = try stack.pop();
            gs.zp2 = ZonePointer.fromI32(z) orelse return HintError.InvalidZoneIndex;
        },
        0x16 => {
            const z = try stack.pop();
            const zp = ZonePointer.fromI32(z) orelse return HintError.InvalidZoneIndex;
            gs.zp0 = zp;
            gs.zp1 = zp;
            gs.zp2 = zp;
        },

        // ---- Coordinate / Distance Queries ----
        0x46, 0x47 => {
            const pIdx = try stack.popUsize();
            const pt = if ((opcode & 1) == 0)
                try readZonePoint(gs.zp2, pIdx, twilight.*, glyph.*)
            else
                try readZoneOrig(gs.zp2, pIdx, twilight.*, glyph.*);
            const coord = if ((opcode & 1) == 0)
                gs.projVector.project(pt.x, pt.y)
            else
                gs.dualProjVector.project(pt.x, pt.y);
            try stack.push(coord);
        },
        0x48 => {
            // SCFS
            const target = try stack.pop();
            const pIdx = try stack.popUsize();
            const cur = try readZonePoint(gs.zp2, pIdx, twilight.*, glyph.*);
            const curCoord = gs.projVector.project(cur.x, cur.y);
            try moveZonePoint(gs.zp2, pIdx, target -% curCoord, gs.*, twilight, glyph);
            if (gs.zp2 == .twilight and pIdx < twilight.original.len) {
                twilight.original[pIdx] = twilight.points[pIdx];
            }
        },
        0x49, 0x4A => {
            // MD[0/1]
            const p1Idx = try stack.popUsize();
            const p2Idx = try stack.popUsize();
            let dist: i32 = 0;
            if ((opcode & 1) == 0) {
                const pt1 = try readZonePoint(gs.zp1, p1Idx, twilight.*, glyph.*);
                const pt2 = try readZonePoint(gs.zp0, p2Idx, twilight.*, glyph.*);
                dist = gs.projVector.project(pt2.x -% pt1.x, pt2.y -% pt1.y);
            } else {
                const op1 = try readZoneOrig(gs.zp1, p1Idx, twilight.*, glyph.*);
                const op2 = try readZoneOrig(gs.zp0, p2Idx, twilight.*, glyph.*);
                dist = gs.dualProjVector.project(op2.x -% op1.x, op2.y -% op1.y);
            }
            try stack.push(dist);
        },

        // ---- Point Flag & Touch Manipulation ----
        0x80 => {
            const count = gs.loop;
            gs.loop = 1;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const pIdx = try stack.popUsize();
                try glyph.flipOnCurve(pIdx);
            }
        },
        0x81, 0x82 => {
            const high = try stack.popUsize();
            const low = try stack.popUsize();
            const onCurve = (opcode == 0x81);
            if (low <= high) {
                let p = low;
                while (p <= high and p < glyph.len()) : (p += 1) {
                    try glyph.setOnCurve(p, onCurve);
                }
            }
        },
        0x29 => {
            const pIdx = try stack.popUsize();
            if (gs.zp0 == .twilight) {
                try twilight.untouch(pIdx, gs.*);
            } else {
                try glyph.untouch(pIdx, gs.*);
            }
        },

        // ---- Direct Absolute / Indirect Point Moves ----
        0x2E, 0x2F => {
            // MDAP[0/1]
            const pIdx = try stack.popUsize();
            const pt = try readZonePoint(gs.zp0, pIdx, twilight.*, glyph.*);
            if ((opcode & 1) != 0) {
                const cur = gs.projVector.project(pt.x, pt.y);
                const target = gs.roundState.round(cur, 0);
                try moveZonePoint(gs.zp0, pIdx, target -% cur, gs.*, twilight, glyph);
            } else {
                touchZonePoint(gs.zp0, pIdx, gs.*, twilight, glyph);
            }
            gs.rp0 = pIdx;
            gs.rp1 = pIdx;
        },
        0x3E, 0x3F => {
            // MIAP[0/1]
            const cvtIdx = try stack.popUsize();
            const pIdx = try stack.popUsize();
            let cvtVal = try cvt.get(cvtIdx);
            if (gs.zp0 == .twilight and pIdx < twilight.original.len) {
                const fx = mulDiv(cvtVal, gs.freedomVector.x, 0x4000);
                const fy = mulDiv(cvtVal, gs.freedomVector.y, 0x4000);
                twilight.original[pIdx] = PointI32 { .x = fx, .y = fy };
                twilight.points[pIdx] = twilight.original[pIdx];
            }
            const pt = try readZonePoint(gs.zp0, pIdx, twilight.*, glyph.*);
            const cur = gs.projVector.project(pt.x, pt.y);
            if ((opcode & 1) != 0) {
                if (absI32(cvtVal -% cur) > gs.controlValueCutIn) {
                    cvtVal = cur;
                }
                cvtVal = gs.roundState.round(cvtVal, 0);
            }
            try moveZonePoint(gs.zp0, pIdx, cvtVal -% cur, gs.*, twilight, glyph);
            gs.rp0 = pIdx;
            gs.rp1 = pIdx;
        },
        0x3A, 0x3B => {
            // MSIRP[0/1]
            const dist = try stack.pop();
            const pIdx = try stack.popUsize();
            const refPt = try readZonePoint(gs.zp0, gs.rp0, twilight.*, glyph.*);
            if (gs.zp1 == .twilight and pIdx < twilight.original.len) {
                twilight.original[pIdx] = refPt;
                twilight.points[pIdx] = refPt;
            }
            const curPt = try readZonePoint(gs.zp1, pIdx, twilight.*, glyph.*);
            const curDist = gs.projVector.project(curPt.x -% refPt.x, curPt.y -% refPt.y);
            try moveZonePoint(gs.zp1, pIdx, dist -% curDist, gs.*, twilight, glyph);
            gs.rp1 = gs.rp0;
            gs.rp2 = pIdx;
            if ((opcode & 1) != 0) {
                gs.rp0 = pIdx;
            }
        },
        0x3C => {
            // ALIGNRP
            const count = gs.loop;
            gs.loop = 1;
            const refPt = try readZonePoint(gs.zp0, gs.rp0, twilight.*, glyph.*);
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const pIdx = try stack.popUsize();
                const pt = try readZonePoint(gs.zp1, pIdx, twilight.*, glyph.*);
                const dist = gs.projVector.project(refPt.x -% pt.x, refPt.y -% pt.y);
                try moveZonePoint(gs.zp1, pIdx, dist, gs.*, twilight, glyph);
            }
        },
        0x27 => {
            // ALIGNPTS
            const p1Idx = try stack.popUsize();
            const p2Idx = try stack.popUsize();
            const pt1 = try readZonePoint(gs.zp1, p1Idx, twilight.*, glyph.*);
            const pt2 = try readZonePoint(gs.zp0, p2Idx, twilight.*, glyph.*);
            const dist = @divTrunc(gs.projVector.project(pt2.x -% pt1.x, pt2.y -% pt1.y), 2);
            try moveZonePoint(gs.zp1, p1Idx, dist, gs.*, twilight, glyph);
            try moveZonePoint(gs.zp0, p2Idx, -dist, gs.*, twilight, glyph);
        },

        // ---- Shifting (SHP, SHC, SHZ, SHPIX) ----
        0x32, 0x33 => {
            const useRp1 = (opcode & 1) != 0;
            const refZp = if (useRp1) gs.zp0 else gs.zp1;
            const refIdx = if (useRp1) gs.rp1 else gs.rp2;
            const refCur = try readZonePoint(refZp, refIdx, twilight.*, glyph.*);
            const refOrig = try readZoneOrig(refZp, refIdx, twilight.*, glyph.*);
            const shiftDist = gs.projVector.project(refCur.x -% refOrig.x, refCur.y -% refOrig.y);
            const count = gs.loop;
            gs.loop = 1;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const pIdx = try stack.popUsize();
                try moveZonePoint(gs.zp2, pIdx, shiftDist, gs.*, twilight, glyph);
            }
        },
        0x34, 0x35 => {
            const contourIdx = try stack.popUsize();
            const useRp1 = (opcode & 1) != 0;
            const refZp = if (useRp1) gs.zp0 else gs.zp1;
            const refIdx = if (useRp1) gs.rp1 else gs.rp2;
            const refCur = try readZonePoint(refZp, refIdx, twilight.*, glyph.*);
            const refOrig = try readZoneOrig(refZp, refIdx, twilight.*, glyph.*);
            const shiftDist = gs.projVector.project(refCur.x -% refOrig.x, refCur.y -% refOrig.y);
            const contours = if (gs.zp2 == .twilight) twilight.contours else glyph.contours;
            const zoneLen = if (gs.zp2 == .twilight) twilight.len() else glyph.len();
            if (contourIdx < contours.len) {
                const start: usize = if (contourIdx == 0) 0 else @as(usize, contours[contourIdx - 1]) + 1;
                const end: usize = @as(usize, contours[contourIdx]) + 1;
                let p = start;
                while (p < end and p < zoneLen) : (p += 1) {
                    if (gs.zp2 == refZp and p == refIdx) continue;
                    try moveZonePoint(gs.zp2, p, shiftDist, gs.*, twilight, glyph);
                }
            }
        },
        0x36, 0x37 => {
            const zoneNum = try stack.pop();
            const targetZp = ZonePointer.fromI32(zoneNum) orelse return HintError.InvalidZoneIndex;
            const useRp1 = (opcode & 1) != 0;
            const refZp = if (useRp1) gs.zp0 else gs.zp1;
            const refIdx = if (useRp1) gs.rp1 else gs.rp2;
            const refCur = try readZonePoint(refZp, refIdx, twilight.*, glyph.*);
            const refOrig = try readZoneOrig(refZp, refIdx, twilight.*, glyph.*);
            const shiftDist = gs.projVector.project(refCur.x -% refOrig.x, refCur.y -% refOrig.y);
            const zoneLen = if (targetZp == .twilight) twilight.len() else glyph.len();
            const limit = if (targetZp == .glyph and zoneLen >= 4) zoneLen - 4 else zoneLen;
            let p: usize = 0;
            while (p < limit) : (p += 1) {
                if (targetZp == refZp and p == refIdx) continue;
                try moveZonePoint(targetZp, p, shiftDist, gs.*, twilight, glyph);
            }
        },
        0x38 => {
            const dist = try stack.pop();
            const count = gs.loop;
            gs.loop = 1;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const pIdx = try stack.popUsize();
                try moveZonePoint(gs.zp2, pIdx, dist, gs.*, twilight, glyph);
            }
        },

        // ---- Interpolate Point (IP) ----
        0x39 => {
            const o1 = try readZoneOrig(gs.zp0, gs.rp1, twilight.*, glyph.*);
            const o2 = try readZoneOrig(gs.zp1, gs.rp2, twilight.*, glyph.*);
            const c1 = try readZonePoint(gs.zp0, gs.rp1, twilight.*, glyph.*);
            const c2 = try readZonePoint(gs.zp1, gs.rp2, twilight.*, glyph.*);
            const origRange = gs.dualProjVector.project(o2.x -% o1.x, o2.y -% o1.y);
            const curRange = gs.projVector.project(c2.x -% c1.x, c2.y -% c1.y);
            const count = gs.loop;
            gs.loop = 1;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const pIdx = try stack.popUsize();
                const op = try readZoneOrig(gs.zp2, pIdx, twilight.*, glyph.*);
                const cp = try readZonePoint(gs.zp2, pIdx, twilight.*, glyph.*);
                const origDist = gs.dualProjVector.project(op.x -% o1.x, op.y -% o1.y);
                const curDist = gs.projVector.project(cp.x -% c1.x, cp.y -% c1.y);
                let newDist: i32 = origDist;
                if (origRange != 0) {
                    newDist = mulDiv(origDist, curRange, origRange);
                }
                try moveZonePoint(gs.zp2, pIdx, newDist -% curDist, gs.*, twilight, glyph);
            }
        },

        // ---- Intersect (ISECT) ----
        0x0F => {
            const b1Idx = try stack.popUsize();
            const b0Idx = try stack.popUsize();
            const a1Idx = try stack.popUsize();
            const a0Idx = try stack.popUsize();
            const pIdx = try stack.popUsize();
            const a0 = try readZonePoint(gs.zp1, a0Idx, twilight.*, glyph.*);
            const a1 = try readZonePoint(gs.zp1, a1Idx, twilight.*, glyph.*);
            const b0 = try readZonePoint(gs.zp0, b0Idx, twilight.*, glyph.*);
            const b1 = try readZonePoint(gs.zp0, b1Idx, twilight.*, glyph.*);
            const dax: i64 = @as(i64, a1.x) - @as(i64, a0.x);
            const day: i64 = @as(i64, a1.y) - @as(i64, a0.y);
            const dbx: i64 = @as(i64, b1.x) - @as(i64, b0.x);
            const dby: i64 = @as(i64, b1.y) - @as(i64, b0.y);
            const denom: i64 = dax * dby - day * dbx;
            let ix: i32 = 0;
            let iy: i32 = 0;
            if (denom == 0) {
                ix = @intCast(@divTrunc(@as(i64, a0.x) + @as(i64, a1.x) + @as(i64, b0.x) + @as(i64, b1.x), 4));
                iy = @intCast(@divTrunc(@as(i64, a0.y) + @as(i64, a1.y) + @as(i64, b0.y) + @as(i64, b1.y), 4));
            } else {
                const num: i64 = (@as(i64, b0.x) - @as(i64, a0.x)) * dby - (@as(i64, b0.y) - @as(i64, a0.y)) * dbx;
                ix = @intCast(@as(i64, a0.x) + @divTrunc(num * dax, denom));
                iy = @intCast(@as(i64, a0.y) + @divTrunc(num * day, denom));
            }
            if (gs.zp2 == .twilight) {
                if (pIdx < twilight.points.len) {
                    twilight.points[pIdx] = PointI32 { .x = ix, .y = iy };
                    twilight.touched[pIdx] |= TOUCH_X | TOUCH_Y;
                }
            } else {
                if (pIdx < glyph.points.len) {
                    glyph.points[pIdx] = PointI32 { .x = ix, .y = iy };
                    glyph.touched[pIdx] |= TOUCH_X | TOUCH_Y;
                }
            }
        },

        // ---- IUP[y] / IUP[x] ----
        0x30 => {
            glyph.interpolateUntouched(false);
            gs.iupY = true;
        },
        0x31 => {
            glyph.interpolateUntouched(true);
            gs.iupX = true;
        },

        // ---- DELTAP1..3 ----
        0x5D, 0x71, 0x72 => {
            const band: i32 = switch (opcode) {
                0x5D => 0,
                0x71 => 16,
                else => 32,
            };
            const basePpem = @as(i32, gs.deltaBase) +% band;
            const count = try stack.pop();
            if (count > 0) {
                let i: i32 = 0;
                while (i < count) : (i += 1) {
                    const pIdx = try stack.popUsize();
                    const arg = try stack.pop();
                    if (delta := decodeDeltaException(arg, gs.deltaShift, basePpem, gs.ppem)) {
                        try moveZonePoint(gs.zp0, pIdx, delta, gs.*, twilight, glyph);
                    }
                }
            }
        },

        // ---- DELTAC1..3 ----
        0x73, 0x74, 0x75 => {
            const band: i32 = switch (opcode) {
                0x73 => 0,
                0x74 => 16,
                else => 32,
            };
            const basePpem = @as(i32, gs.deltaBase) +% band;
            const count = try stack.pop();
            if (count > 0) {
                let i: i32 = 0;
                while (i < count) : (i += 1) {
                    const cvtIdx = try stack.popUsize();
                    const arg = try stack.pop();
                    if (delta := decodeDeltaException(arg, gs.deltaShift, basePpem, gs.ppem)) {
                        try cvt.addDelta(cvtIdx, delta);
                    }
                }
            }
        },

        else => {
            if (opcode >= 0xC0 and opcode <= 0xDF) {
                try execMdrp(opcode, stack, gs, twilight, glyph);
                return true;
            }
            if (opcode >= 0xE0) {
                try execMirp(opcode, stack, gs, cvt, twilight, glyph);
                return true;
            }
            return false;
        },
    }
    return true;
}

fn execMdrp(
    opcode: u8,
    stack: *ValueStack,
    gs: *GraphicsState,
    twilight: *Zone,
    glyph: *Zone,
): void! {
    const pIdx = try stack.popUsize();
    const oRef = try readZoneOrig(gs.zp0, gs.rp0, twilight.*, glyph.*);
    const oPt = try readZoneOrig(gs.zp1, pIdx, twilight.*, glyph.*);
    let origDist = gs.dualProjVector.project(oPt.x -% oRef.x, oPt.y -% oRef.y);

    if (absI32(origDist -% gs.singleWidthValue) < gs.singleWidthCutIn) {
        origDist = if (origDist >= 0) gs.singleWidthValue else -gs.singleWidthValue;
    }

    let dist = if ((opcode & 0x04) != 0) gs.roundState.round(origDist, 0) else origDist;

    if ((opcode & 0x08) != 0) {
        if (origDist >= 0) {
            if (dist < gs.minDistance) dist = gs.minDistance;
        } else {
            if (dist > -gs.minDistance) dist = -gs.minDistance;
        }
    }

    const cRef = try readZonePoint(gs.zp0, gs.rp0, twilight.*, glyph.*);
    const cPt = try readZonePoint(gs.zp1, pIdx, twilight.*, glyph.*);
    const curDist = gs.projVector.project(cPt.x -% cRef.x, cPt.y -% cRef.y);
    try moveZonePoint(gs.zp1, pIdx, dist -% curDist, gs.*, twilight, glyph);

    gs.rp1 = gs.rp0;
    gs.rp2 = pIdx;
    if ((opcode & 0x10) != 0) {
        gs.rp0 = pIdx;
    }
}

fn execMirp(
    opcode: u8,
    stack: *ValueStack,
    gs: *GraphicsState,
    cvt: *Cvt,
    twilight: *Zone,
    glyph: *Zone,
): void! {
    const cvtIdx = try stack.popUsize();
    const pIdx = try stack.popUsize();
    let cvtDist = try cvt.get(cvtIdx);
    if (absI32(cvtDist -% gs.singleWidthValue) < gs.singleWidthCutIn) {
        cvtDist = if (cvtDist >= 0) gs.singleWidthValue else -gs.singleWidthValue;
    }

    const oRef = try readZoneOrig(gs.zp0, gs.rp0, twilight.*, glyph.*);
    const oPt = try readZoneOrig(gs.zp1, pIdx, twilight.*, glyph.*);
    let origDist = gs.dualProjVector.project(oPt.x -% oRef.x, oPt.y -% oRef.y);

    if (gs.autoFlip) {
        if ((origDist ^ cvtDist) < 0) {
            cvtDist = -cvtDist;
        }
    }

    let dist: i32 = cvtDist;
    if ((opcode & 0x04) != 0) {
        if (gs.zp0 == gs.zp1 and absI32(cvtDist -% origDist) > gs.controlValueCutIn) {
            cvtDist = origDist;
        }
        dist = gs.roundState.round(cvtDist, 0);
    }

    if ((opcode & 0x08) != 0) {
        if (origDist >= 0) {
            if (dist < gs.minDistance) dist = gs.minDistance;
        } else {
            if (dist > -gs.minDistance) dist = -gs.minDistance;
        }
    }

    const cRef = try readZonePoint(gs.zp0, gs.rp0, twilight.*, glyph.*);
    const cPt = try readZonePoint(gs.zp1, pIdx, twilight.*, glyph.*);
    const curDist = gs.projVector.project(cPt.x -% cRef.x, cPt.y -% cRef.y);
    try moveZonePoint(gs.zp1, pIdx, dist -% curDist, gs.*, twilight, glyph);

    gs.rp1 = gs.rp0;
    gs.rp2 = pIdx;
    if ((opcode & 0x10) != 0) {
        gs.rp0 = pIdx;
    }
}
