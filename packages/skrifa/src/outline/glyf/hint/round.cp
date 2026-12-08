// TrueType hinting grid-rounding state machine (`RTG`, `RTHG`, `RTDG`, `RDTG`,
// `RUTG`, `ROFF`, `SROUND`, `S45ROUND`).
//
// Ported from `skrifa::outline::glyf::hint::round` (crates.io/skrifa@0.50.0).

const std = @import("std");

// ============================================================================
// RoundMode
// ============================================================================

/// Active TrueType rounding mode.
pub enum RoundMode: u8 {
    /// Round to half grid (`RTHG`, 0x19).
    toHalfGrid,
    /// Round to grid (`RTG`, 0x18).
    toGrid,
    /// Round to double grid (`RTDG`, 0x3D).
    toDoubleGrid,
    /// Round down to grid (`RDTG`, 0x7D).
    downToGrid,
    /// Round up to grid (`RUTG`, 0x7C).
    upToGrid,
    /// Super rounding (`SROUND`, 0x76).
    super,
    /// Super 45-degree rounding (`S45ROUND`, 0x77).
    super45,
    /// Rounding off (`ROFF`, 0x7A).
    off,
}

// ============================================================================
// RoundState
// ============================================================================

/// State of the TrueType rounding engine (mode, period, phase, threshold).
pub struct RoundState {
    mode: RoundMode,
    /// Grid period in `F26Dot6` units (default 64 = 1.0px).
    period: i32,
    /// Grid phase offset in `F26Dot6` units.
    phase: i32,
    /// Rounding threshold in `F26Dot6` units.
    threshold: i32,
    /// True if threshold is `-1` (signifying "round to zero if magnitude < period").
    thresholdIsZero: bool,

    /// Default TrueType rounding state: `RoundMode.toGrid` (period=64, phase=0, threshold=32).
    pub static fn defaultVal(): RoundState {
        return RoundState {
            .mode = .toGrid,
            .period = 64,
            .phase = 0,
            .threshold = 32,
            .thresholdIsZero = false,
        };
    }

    /// Configures `SROUND` (0x76) from selector byte `n`.
    pub fn setSuper(*_, selector: i32) {
        _.mode = .super;
        const periodBits = (selector >> 6) & 0x03;
        _.period = switch (periodBits) {
            0 => 32,  // 1/2 pixel
            1 => 64,  // 1 pixel
            2 => 128, // 2 pixels
            else => 64,
        };
        _.decodePhaseAndThreshold(selector);
    }

    /// Configures `S45ROUND` (0x77) from selector byte `n`.
    pub fn setSuper45(*_, selector: i32) {
        _.mode = .super45;
        // Period is scaled by sqrt(2)/2 (~ 45.2548 in 26.6)
        const periodBits = (selector >> 6) & 0x03;
        _.period = switch (periodBits) {
            0 => 23, // sqrt(2)/4 px
            1 => 45, // sqrt(2)/2 px
            2 => 91, // sqrt(2) px
            else => 45,
        };
        _.decodePhaseAndThreshold(selector);
    }

    fn decodePhaseAndThreshold(*_, selector: i32) {
        const phaseBits = (selector >> 4) & 0x03;
        _.phase = switch (phaseBits) {
            0 => 0,
            1 => @divTrunc(_.period, 4),
            2 => @divTrunc(_.period, 2),
            else => @divTrunc(_.period * 3, 4),
        };
        const threshBits = selector & 0x0F;
        if (threshBits == 0) {
            _.threshold = _.period - 1;
            _.thresholdIsZero = true;
        } else {
            // (threshBits - 4) / 8 * period
            _.threshold = @divTrunc((threshBits - 4) * _.period, 8);
            _.thresholdIsZero = false;
        }
    }

    /// Rounds `distance` (in `F26Dot6`) with engine `compensation` (in `F26Dot6`)
    /// according to the current `RoundMode`.
    pub fn round(distance: i32, compensation: i32): i32 {
        return switch (_.mode) {
            .off => distance +% compensation,
            .toGrid => roundToGrid(distance, compensation),
            .toHalfGrid => roundToHalfGrid(distance, compensation),
            .toDoubleGrid => roundToDoubleGrid(distance, compensation),
            .downToGrid => roundDownToGrid(distance, compensation),
            .upToGrid => roundUpToGrid(distance, compensation),
            .super, .super45 => _.roundSuper(distance, compensation),
        };
    }

    fn roundSuper(distance: i32, compensation: i32): i32 {
        const p = _.period;
        if (p <= 0) return distance +% compensation;
        if (distance >= 0) {
            let val = distance +% compensation +% _.threshold -% _.phase;
            if (val < 0) {
                val = 0;
            } else {
                val = @divTrunc(val, p) * p;
            }
            val +%= _.phase;
            if (val < 0) val = _.phase;
            return val;
        } else {
            let val = -distance +% compensation +% _.threshold -% _.phase;
            if (val < 0) {
                val = 0;
            } else {
                val = @divTrunc(val, p) * p;
            }
            val +%= _.phase;
            if (val < 0) val = _.phase;
            return -val;
        }
    }
}

fn roundToGrid(distance: i32, compensation: i32): i32 {
    if (distance >= 0) {
        let val = (distance +% compensation +% 32) & ~@as(i32, 63);
        if (val < 0) val = 0;
        return val;
    } else {
        let val = -(((-distance) +% compensation +% 32) & ~@as(i32, 63));
        if (val > 0) val = 0;
        return val;
    }
}

fn roundToHalfGrid(distance: i32, compensation: i32): i32 {
    if (distance >= 0) {
        let val = ((distance +% compensation) & ~@as(i32, 63)) +% 32;
        if (val < 0) val = 32;
        return val;
    } else {
        let val = -((((-distance) +% compensation) & ~@as(i32, 63)) +% 32);
        if (val > 0) val = -32;
        return val;
    }
}

fn roundToDoubleGrid(distance: i32, compensation: i32): i32 {
    if (distance >= 0) {
        let val = (distance +% compensation +% 16) & ~@as(i32, 31);
        if (val < 0) val = 0;
        return val;
    } else {
        let val = -(((-distance) +% compensation +% 16) & ~@as(i32, 31));
        if (val > 0) val = 0;
        return val;
    }
}

fn roundDownToGrid(distance: i32, compensation: i32): i32 {
    if (distance >= 0) {
        let val = (distance +% compensation) & ~@as(i32, 63);
        if (val < 0) val = 0;
        return val;
    } else {
        let val = -(((-distance) +% compensation) & ~@as(i32, 63));
        if (val > 0) val = 0;
        return val;
    }
}

fn roundUpToGrid(distance: i32, compensation: i32): i32 {
    if (distance >= 0) {
        let val = (distance +% compensation +% 63) & ~@as(i32, 63);
        if (val < 0) val = 0;
        return val;
    } else {
        let val = -(((-distance) +% compensation +% 63) & ~@as(i32, 63));
        if (val > 0) val = 0;
        return val;
    }
}
