// TrueType bytecode hinting engine (`HintEngine`, `HintInstance`) — executes
// `fpgm`, `prep`, and per-glyph `glyf` instruction programs.
//
// Ported from `skrifa::outline::glyf::hint::{engine/mod, instance}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F2Dot14,
    PointI32,
} from "../../../../../font-types/src/index.cp";
import {
    FontRef,
    FontData,
    Maxp,
    Cvar,
    PointFlags,
    TAG_CVAR,
} from "../../../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../../../instance.cp";
import { HintError } from "../../error.cp";
import { Target } from "../../path.cp";
import { ProgramKind, ProgramState, CallRecord } from "./call_stack.cp";
import { ValueStack, DEFAULT_VALUE_STACK_CAP } from "./value_stack.cp";
import { GraphicsState } from "./graphics.cp";
import { Zone } from "./zone.cp";
import { Cvt, Storage, DefinitionMap } from "./cvt.cp";
import { execCoreOpcode } from "./ops_arith.cp";
import { execOutlineOpcode } from "./ops_outline.cp";

// ============================================================================
// Constants
// ============================================================================

/// Safety budget for maximum VM instructions executed per program invocation.
pub const MAX_VM_CYCLES: usize = 1_000_000;

// ============================================================================
// HintEngine
// ============================================================================

/// Stateful TrueType bytecode virtual machine.
///
/// Owns the value stack, graphics state, CVT, storage area, twilight zone
/// buffers, and `FDEF`/`IDEF` definition maps.
pub struct HintEngine {
    allocator: std.mem.Allocator,
    stack: ValueStack,
    gs: GraphicsState,
    defaultGs: GraphicsState,
    cvt: Cvt,
    storage: Storage,
    fdefs: DefinitionMap,
    idefs: DefinitionMap,
    fpgmBytes: []const u8,
    prepBytes: []const u8,
    twilightOrig: std.ArrayListUnmanaged(PointI32),
    twilightPts: std.ArrayListUnmanaged(PointI32),
    twilightFlags: std.ArrayListUnmanaged(PointFlags),
    twilightTouched: std.ArrayListUnmanaged(u8),
    fpgmExecuted: bool,
    prepExecuted: bool,
    isPedantic: bool,

    /// Creates a new `HintEngine` configured for `font` (or standalone with empty tables).
    pub static fn init(allocator: std.mem.Allocator, isPedantic: bool): HintEngine! {
        let storage = try Storage.init(allocator, 64, isPedantic);
        errdefer storage.deinit();
        return HintEngine {
            .allocator = allocator,
            .stack = ValueStack.init(allocator, DEFAULT_VALUE_STACK_CAP, isPedantic),
            .gs = GraphicsState.defaultVal(),
            .defaultGs = GraphicsState.defaultVal(),
            .cvt = Cvt.init(allocator, isPedantic),
            .storage = storage,
            .fdefs = DefinitionMap.init(allocator),
            .idefs = DefinitionMap.init(allocator),
            .fpgmBytes = "",
            .prepBytes = "",
            .twilightOrig = std.ArrayListUnmanaged(PointI32).empty,
            .twilightPts = std.ArrayListUnmanaged(PointI32).empty,
            .twilightFlags = std.ArrayListUnmanaged(PointFlags).empty,
            .twilightTouched = std.ArrayListUnmanaged(u8).empty,
            .fpgmExecuted = false,
            .prepExecuted = false,
            .isPedantic = isPedantic,
        };
    }

    /// Releases all heap allocations owned by the hinting engine.
    pub fn deinit(*_) {
        _.stack.deinit();
        _.cvt.deinit();
        _.storage.deinit();
        _.fdefs.deinit();
        _.idefs.deinit();
        _.twilightOrig.deinit(_.allocator);
        _.twilightPts.deinit(_.allocator);
        _.twilightFlags.deinit(_.allocator);
        _.twilightTouched.deinit(_.allocator);
    }

    fn ensureTwilightSize(*_, count: usize): void! {
        const actual = @max(count, 16);
        if (_.twilightPts.items.len < actual) {
            _.twilightOrig.resize(_.allocator, actual) catch return HintError.OutOfMemory;
            _.twilightPts.resize(_.allocator, actual) catch return HintError.OutOfMemory;
            _.twilightFlags.resize(_.allocator, actual) catch return HintError.OutOfMemory;
            _.twilightTouched.resize(_.allocator, actual) catch return HintError.OutOfMemory;
        }
        let i: usize = 0;
        while (i < actual) : (i += 1) {
            _.twilightOrig.items[i] = PointI32.ZERO;
            _.twilightPts.items[i] = PointI32.ZERO;
            _.twilightFlags.items[i] = PointFlags { .bits = 0 };
            _.twilightTouched.items[i] = 0;
        }
    }

    fn twilightZone(*_): Zone {
        return Zone {
            .unscaled = _.twilightOrig.items,
            .original = _.twilightOrig.items,
            .points = _.twilightPts.items,
            .flags = _.twilightFlags.items,
            .touched = _.twilightTouched.items,
            .contours = &.{},
        };
    }

    /// Configures the engine for `font` at `size`, `location`, and `target`,
    /// executing `fpgm` (once) and `prep`.
    pub fn configure(
        *_,
        font: FontRef,
        size: Size,
        location: LocationRef,
        target: Target,
    ): void! {
        const upem = font.unitsPerEm();
        const ppemVal: i32 = @as(i32, size.ppemRounded());
        const scaleVal: i32 = size.fixedLinearScale(upem).toBits();

        let maxStack: usize = DEFAULT_VALUE_STACK_CAP;
        let maxStorage: usize = 64;
        let maxTwilight: usize = 16;
        const maxpOpt: Maxp? = font.maxp() catch null;
        if (mp := maxpOpt) {
            if (mp.isVersion10()) {
                if (ms := mp.maxStackElements()) maxStack = @max(@as(usize, ms), 64);
                if (mst := mp.maxStorage()) maxStorage = @max(@as(usize, mst), 16);
                if (mt := mp.maxTwilightPoints()) maxTwilight = @max(@as(usize, mt), 16);
            }
        }
        _.stack.maxDepth = maxStack;
        if (_.storage.len() < maxStorage) {
            _.storage.deinit();
            _.storage = try Storage.init(_.allocator, maxStorage, _.isPedantic);
        }
        try _.ensureTwilightSize(maxTwilight);

        const fpgmOpt: FontData? = font.fpgm() catch null;
        const prepOpt: FontData? = font.prep() catch null;
        const cvtOpt: FontData? = font.cvt() catch null;
        const cvarDataOpt: FontData? = font.tableData(TAG_CVAR);
        let cvarOpt: Cvar? = null;
        if (cd := cvarDataOpt) {
            cvarOpt = Cvar.read(cd) catch null;
        }

        _.fpgmBytes = if (fd := fpgmOpt) fd.asBytes() else "";
        _.prepBytes = if (pd := prepOpt) pd.asBytes() else "";

        // Reset graphics state & configure target
        _.gs = GraphicsState.defaultVal();
        _.gs.ppem = ppemVal;
        _.gs.pointSize = ppemVal * 64;
        _.gs.scale = scaleVal;
        _.gs.isMono = target.isMono();
        _.gs.isSubpixel = !target.isMono();
        _.gs.backwardCompatibility = !target.isMono();

        // Load scaled CVT (with cvar deltas if variable)
        try _.cvt.load(cvtOpt, cvarOpt, location.effectiveCoords(), scaleVal);

        // Execute fpgm once
        if (!_.fpgmExecuted) {
            _.fdefs.clear();
            _.idefs.clear();
            if (_.fpgmBytes.len > 0) {
                let emptyGlyph = Zone.empty();
                try _.runProgram(.font, "", &emptyGlyph);
            }
            _.fpgmExecuted = true;
        }

        // Execute prep
        _.prepExecuted = false;
        if (_.prepBytes.len > 0) {
            let emptyGlyph = Zone.empty();
            try _.runProgram(.controlValue, "", &emptyGlyph);
        }
        _.defaultGs = _.gs;
        _.prepExecuted = true;
    }

    /// Executes a glyph's TrueType bytecode program on `glyphZone`.
    pub fn hintGlyph(*_, glyphProgram: []const u8, glyphZone: *Zone): void! {
        if (glyphProgram.len == 0) return;
        if (_.defaultGs.isGridFitInhibited()) return;
        _.gs = _.defaultGs;
        _.gs.resetForGlyph();
        _.stack.clear();
        try _.runProgram(.glyph, glyphProgram, glyphZone);
    }

    /// Runs a standalone TrueType bytecode program (useful for unit tests and
    /// direct VM execution).
    pub fn runStandalone(*_, bytecode: []const u8, glyphZone: *Zone): void! {
        try _.ensureTwilightSize(16);
        try _.runProgram(.glyph, bytecode, glyphZone);
    }

    /// Core fetch-decode-execute loop for `fpgm`, `prep`, or `glyf`.
    pub fn runProgram(*_, initial: ProgramKind, glyphBytes: []const u8, glyphZone: *Zone): void! {
        let prog = ProgramState.new(_.fpgmBytes, _.prepBytes, glyphBytes, initial);
        let twilight = _.twilightZone();
        let cycles: usize = 0;

        while (!prog.isAtEnd()) {
            if (cycles >= MAX_VM_CYCLES) {
                return HintError.ExecutionBudgetExceeded;
            }
            cycles += 1;

            const opcodePc = prog.pc;
            const opcode = try prog.readByte();

            // 1. Check user-defined IDEF first
            if (def := _.idefs.get(@as(i32, opcode))) {
                try prog.callStack.push(CallRecord {
                    .callerProgram = prog.current,
                    .returnPc = prog.pc,
                    .currentCount = 1,
                    .calleeStartPc = def.startPc,
                    .calleeEndPc = def.endPc,
                    .calleeProgram = def.program,
                    .defId = @as(i32, opcode),
                });
                prog.current = def.program;
                prog.pc = def.startPc;
                prog.endPc = def.endPc;
                continue;
            }

            // 2. Core arithmetic / stack / logical / control-flow / CVT / storage opcodes
            if (try execCoreOpcode(
                opcode,
                opcodePc,
                &prog,
                &_.stack,
                &_.gs,
                &_.cvt,
                &_.storage,
                &_.fdefs,
                &_.idefs,
            )) {
                continue;
            }

            // 3. Vector / outline / delta / IUP opcodes
            if (try execOutlineOpcode(
                opcode,
                &_.stack,
                &_.gs,
                &_.cvt,
                &twilight,
                glyphZone,
            )) {
                continue;
            }

            // Unknown opcode
            if (_.isPedantic) {
                return HintError.InvalidOpcode;
            }
        }
    }
}
