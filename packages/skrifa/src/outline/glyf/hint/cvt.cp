// TrueType hinting Control Value Table (`Cvt`), Storage Area (`Storage`),
// and Function/Instruction Definitions (`DefinitionMap`).
//
// Ported from `skrifa::outline::glyf::hint::{cvt, storage, definition}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Fixed, F2Dot14 } from "../../../../../font-types/src/index.cp";
import { FontData, Cvar } from "../../../../../read-fonts/src/index.cp";
import { HintError } from "../../error.cp";
import { ProgramKind } from "./call_stack.cp";
import { mulFix } from "./math.cp";

// ============================================================================
// Cvt — Control Value Table (in F26Dot6)
// ============================================================================

/// Scaled Control Value Table (`cvt `) entries in `F26Dot6` pixels.
pub struct Cvt {
    values: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    isPedantic: bool,

    pub static fn init(allocator: std.mem.Allocator, isPedantic: bool): Cvt {
        return Cvt {
            .values = std.ArrayListUnmanaged(i32).empty,
            .allocator = allocator,
            .isPedantic = isPedantic,
        };
    }

    pub fn deinit(*_) {
        _.values.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.values.items.len;
    }

    /// Loads raw `cvt ` big-endian `i16` entries, optionally applies `cvar`
    /// deltas for `coords`, and scales each entry by 16.16 `scale` into `F26Dot6`.
    pub fn load(
        *_,
        cvtDataOpt: FontData?,
        cvarOpt: Cvar?,
        coords: []const F2Dot14,
        scale: i32,
    ): void! {
        _.values.clearRetainingCapacity();
        const cvtData = cvtDataOpt orelse return;
        const bytes = cvtData.asBytes();
        const count = bytes.len / 2;
        if (count == 0) return;

        _.values.resize(_.allocator, count) catch return HintError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const raw: i16 = std.mem.readInt(i16, bytes[i * 2 .. i * 2 + 2][0..2], .big);
            _.values.items[i] = @as(i32, raw);
        }

        // Apply cvar deltas if present and variation coordinates are active
        if (coords.len > 0) {
            if (cvar := cvarOpt) {
                let dSlice = unsafe { _.allocator.alloc(i32, count) } catch null;
                if (ds := dSlice) {
                    defer { unsafe { _.allocator.free(ds); } }
                    @memset(ds, 0);
                    cvar.computeDeltas(@as(u16, @intCast(coords.len)), coords, ds) catch {};
                    let j: usize = 0;
                    while (j < count) : (j += 1) {
                        _.values.items[j] +%= ds[j];
                    }
                }
            }
        }

        // Scale from font design units to F26Dot6 using 16.16 `scale`
        if (scale != 0) {
            let k: usize = 0;
            while (k < count) : (k += 1) {
                _.values.items[k] = mulFix(_.values.items[k], scale);
            }
        }
    }

    /// Reads CVT entry `index` (`RCVT`).
    pub fn get(index: usize): i32! {
        if (index >= _.values.items.len) {
            if (_.isPedantic) return HintError.InvalidCvtIndex;
            return 0;
        }
        return _.values.items[index];
    }

    /// Writes CVT entry `index` in `F26Dot6` pixel units (`WCVTP`).
    pub fn set(*_, index: usize, value: i32): void! {
        if (index >= _.values.items.len) {
            if (_.isPedantic) return HintError.InvalidCvtIndex;
            return;
        }
        _.values.items[index] = value;
    }

    /// Adds `delta` (in `F26Dot6`) to CVT entry `index` (`DELTAC1..3`).
    pub fn addDelta(*_, index: usize, delta: i32): void! {
        if (index >= _.values.items.len) {
            if (_.isPedantic) return HintError.InvalidCvtIndex;
            return;
        }
        _.values.items[index] +%= delta;
    }
}

// ============================================================================
// Storage — TrueType VM 32-bit Storage Area
// ============================================================================

/// TrueType VM storage area accessed by `RS` (0x43) and `WS` (0x42).
pub struct Storage {
    values: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    isPedantic: bool,

    pub static fn init(allocator: std.mem.Allocator, count: usize, isPedantic: bool): Storage! {
        let s = Storage {
            .values = std.ArrayListUnmanaged(i32).empty,
            .allocator = allocator,
            .isPedantic = isPedantic,
        };
        const actual = @max(count, 16);
        s.values.resize(allocator, actual) catch return HintError.OutOfMemory;
        let i: usize = 0;
        while (i < actual) : (i += 1) {
            s.values.items[i] = 0;
        }
        return s;
    }

    pub fn deinit(*_) {
        _.values.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.values.items.len;
    }

    pub fn get(index: usize): i32! {
        if (index >= _.values.items.len) {
            if (_.isPedantic) return HintError.InvalidStorageIndex;
            return 0;
        }
        return _.values.items[index];
    }

    pub fn set(*_, index: usize, value: i32): void! {
        if (index >= _.values.items.len) {
            if (_.isPedantic) return HintError.InvalidStorageIndex;
            return;
        }
        _.values.items[index] = value;
    }
}

// ============================================================================
// Definition & DefinitionMap (FDEF / IDEF)
// ============================================================================

/// A TrueType function (`FDEF`) or instruction (`IDEF`) definition.
pub struct Definition {
    program: ProgramKind,
    startPc: usize,
    endPc: usize,
    key: i32,
    isValid: bool,
}

/// Table of `FDEF` or `IDEF` definitions populated during `fpgm` / `prep`.
pub struct DefinitionMap {
    entries: std.ArrayListUnmanaged(Definition),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): DefinitionMap {
        return DefinitionMap {
            .entries = std.ArrayListUnmanaged(Definition).empty,
            .allocator = allocator,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Registers or replaces a definition for `key`.
    pub fn define(*_, key: i32, program: ProgramKind, startPc: usize, endPc: usize): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].key == key) {
                _.entries.items[i] = Definition {
                    .program = program,
                    .startPc = startPc,
                    .endPc = endPc,
                    .key = key,
                    .isValid = true,
                };
                return;
            }
        }
        _.entries.append(_.allocator, Definition {
            .program = program,
            .startPc = startPc,
            .endPc = endPc,
            .key = key,
            .isValid = true,
        }) catch return HintError.OutOfMemory;
    }

    /// Looks up a definition by `key`, returning `null` if not defined.
    pub fn get(key: i32): Definition? {
        for (entry of _.entries.items) {
            if (entry.isValid and entry.key == key) {
                return entry;
            }
        }
        return null;
    }
}
