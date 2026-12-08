// TrueType hinting VM tracer, step-by-step debugger, and invariant verifier
// (`HintTraceEntry`, `HintTraceLog`, `HintedZoneCheck`).

const std = @import("std");
import { PointI32 } from "../../../../../font-types/src/index.cp";
import { HintError } from "../../error.cp";
import { ProgramKind, ProgramState, CallRecord } from "./call_stack.cp";
import { GraphicsState } from "./graphics.cp";
import { Zone } from "./zone.cp";
import { HintEngine, MAX_VM_CYCLES } from "./engine.cp";
import { execCoreOpcode } from "./ops_arith.cp";
import { execOutlineOpcode } from "./ops_outline.cp";
import { opcodeMnemonic } from "./diagnostics.cp";

// ============================================================================
// HintTraceEntry & HintTraceLog
// ============================================================================

/// Single recorded instruction step from `runProgramWithTrace`.
pub struct HintTraceEntry {
    step: usize,
    program: ProgramKind,
    pc: usize,
    opcode: u8,
    stackDepthBefore: usize,
    stackDepthAfter: usize,
    topOfStack: i32?,

    pub fn mnemonic(): []const u8 {
        return opcodeMnemonic(_.opcode);
    }
}

/// Owned log of TrueType VM execution steps for debugging and verification.
pub struct HintTraceLog {
    entries: std.ArrayListUnmanaged(HintTraceEntry),
    allocator: std.mem.Allocator,
    maxEntries: usize,

    pub static fn init(allocator: std.mem.Allocator, maxEntries: usize): HintTraceLog {
        return HintTraceLog {
            .entries = std.ArrayListUnmanaged(HintTraceEntry).empty,
            .allocator = allocator,
            .maxEntries = maxEntries,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn items(): []const HintTraceEntry {
        return _.entries.items;
    }

    pub fn record(*_, entry: HintTraceEntry): void! {
        if (_.entries.items.len < _.maxEntries) {
            try _.entries.append(_.allocator, entry);
        }
    }
}

/// Executes `bytecode` on `engine` and `glyphZone` while recording every step
/// into `traceLog`.
pub fn runStandaloneWithTrace(
    engine: *HintEngine,
    bytecode: []const u8,
    glyphZone: *Zone,
    traceLog: *HintTraceLog,
): void! {
    let prog = ProgramState.new(engine.fpgmBytes, engine.prepBytes, bytecode, .glyph);
    let emptyTwilight = Zone.empty();
    let cycles: usize = 0;

    while (!prog.isAtEnd()) {
        if (cycles >= MAX_VM_CYCLES) {
            return HintError.ExecutionBudgetExceeded;
        }
        const pcBefore = prog.pc;
        const depthBefore = engine.stack.len();
        const op = try prog.readByte();

        const handledCore = try execCoreOpcode(
            op,
            pcBefore,
            &prog,
            &engine.stack,
            &engine.gs,
            &engine.cvt,
            &engine.storage,
            &engine.fdefs,
            &engine.idefs,
        );
        if (!handledCore) {
            const handledOutline = try execOutlineOpcode(
                op,
                &engine.stack,
                &engine.gs,
                &engine.cvt,
                &emptyTwilight,
                glyphZone,
            );
            if (!handledOutline and engine.isPedantic) {
                return HintError.InvalidOpcode;
            }
        }

        try traceLog.record(HintTraceEntry {
            .step = cycles,
            .program = prog.current,
            .pc = pcBefore,
            .opcode = op,
            .stackDepthBefore = depthBefore,
            .stackDepthAfter = engine.stack.len(),
            .topOfStack = engine.stack.peek(),
        });
        cycles += 1;
    }
}

// ============================================================================
// HintedZoneCheck — Post-Hinting Sanity Invariants
// ============================================================================

/// Sanity-check summary of a hinted `Zone`.
pub struct HintedZoneCheck {
    pointCount: usize,
    touchedXCount: usize,
    touchedYCount: usize,
    maxDisplacement: i32,
    contoursValid: bool,

    pub static fn inspect(zone: Zone): HintedZoneCheck {
        let tx: usize = 0;
        let ty: usize = 0;
        let maxDisp: i32 = 0;
        let i: usize = 0;
        while (i < zone.points.len) : (i += 1) {
            if (i < zone.touched.len) {
                if ((zone.touched[i] & 0x01) != 0) tx += 1;
                if ((zone.touched[i] & 0x02) != 0) ty += 1;
            }
            if (i < zone.original.len) {
                const dx = zone.points[i].x -% zone.original[i].x;
                const dy = zone.points[i].y -% zone.original[i].y;
                const adx = if (dx < 0) -dx else dx;
                const ady = if (dy < 0) -dy else dy;
                if (adx > maxDisp) maxDisp = adx;
                if (ady > maxDisp) maxDisp = ady;
            }
        }

        let validContours = true;
        let prevEnd: i32 = -1;
        for (endU16 of zone.contours) {
            const e: i32 = @as(i32, endU16);
            if (e <= prevEnd or @as(usize, endU16) >= zone.points.len) {
                validContours = false;
                break;
            }
            prevEnd = e;
        }

        return HintedZoneCheck {
            .pointCount = zone.points.len,
            .touchedXCount = tx,
            .touchedYCount = ty,
            .maxDisplacement = maxDisp,
            .contoursValid = validContours,
        };
    }
}
