// Execution fuel tracking for bounded template rendering in MiniJinja.
// Ported from `minijinja@3.1.0/src/vm/fuel.rs`.

const std = @import("std");
import { MjError, ErrorKind } from "../error.cp";
import { InstructionKind } from "../compiler/instructions.cp";

/// Tracks remaining execution fuel and total fuel consumed during template evaluation.
/// Mirrors `minijinja::vm::fuel::FuelTracker`.
pub struct FuelTracker {
    initial_fuel: u64 = 0,
    remaining: u64 = 0,
    enabled: bool = false,

    /// Creates a disabled (unlimited) fuel tracker.
    pub static fn unlimited(): FuelTracker {
        return FuelTracker{
            initial_fuel: 0,
            remaining: 0,
            enabled: false,
        };
    }

    /// Creates an enabled fuel tracker with `limit` initial fuel units.
    pub static fn init(limit: u64): FuelTracker {
        return FuelTracker{
            initial_fuel: limit,
            remaining: limit,
            enabled: true,
        };
    }

    /// Creates a `FuelTracker` from an optional fuel limit.
    pub static fn fromOpt(limit_opt: u64?): FuelTracker {
        if (lim := limit_opt) {
            return FuelTracker.init(lim);
        }
        return FuelTracker.unlimited();
    }

    /// Returns `true` if fuel tracking is enabled.
    pub fn isEnabled(): bool {
        return _.enabled;
    }

    /// Consumes `cost` units of fuel; returns `ErrorKind.OutOfFuel` if depleted.
    pub fn consume(*_, cost: u64): MjError? {
        if (!_.enabled || cost == 0) return null;
        if (_.remaining < cost) {
            _.remaining = 0;
            return MjError.outOfFuel();
        }
        _.remaining -= cost;
        return null;
    }

    /// Consumes fuel for executing a single bytecode instruction.
    pub fn trackInstruction(*_, kind: InstructionKind): MjError? {
        if (!_.enabled) return null;
        return _.consume(fuelForInstruction(kind));
    }

    /// Returns `(consumed, remaining)` fuel levels, or `null` if fuel tracking is disabled.
    pub fn levels(): ([2]u64)? {
        if (!_.enabled) return null;
        return [_.initial_fuel - _.remaining, _.remaining];
    }

    /// Returns remaining fuel, or `null` if disabled.
    pub fn remainingFuel(): u64? {
        if (!_.enabled) return null;
        return _.remaining;
    }

    /// Returns consumed fuel, or `null` if disabled.
    pub fn consumedFuel(): u64? {
        if (!_.enabled) return null;
        return _.initial_fuel - _.remaining;
    }
}

/// Returns the fuel cost of executing a bytecode instruction, matching MiniJinja 3.1.0.
pub fn fuelForInstruction(kind: InstructionKind): u64 {
    switch (kind) {
        .EmitRaw, .Nop, .PopFrame, .PopAutoEscape, .DiscardTop, .Return => return 0,
        .PushLoop, .Iterate, .CallFunction, .CallMethod, .CallObject, .CallBlock, .ApplyFilter, .PerformTest, .Include, .LoadBlocks => return 2,
        else => return 1,
    }
}
