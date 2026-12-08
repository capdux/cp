// packages/wezterm-bidi/src/level.cp
// UAX #9 embedding level (0..=125) and NO_LEVEL sentinel

import { BidiClass } from "./bidi_class.cp";
import { Direction } from "./direction.cp";

/// Maximum stack depth guaranteed by UAX #9.
pub const MAX_DEPTH: usize = 125;

/// Sentinel level value for characters removed by rule X9.
pub const NO_LEVEL: i8 = -1;

pub struct Level {
    val: i8,

    static fn init(v: i8): Level {
        return Level { val: v };
    }

    static fn defaultLevel(): Level {
        return Level { val: 0 };
    }

    static fn noLevel(): Level {
        return Level { val: NO_LEVEL };
    }

    fn direction(): Direction {
        return Direction.withLevel(_.val);
    }

    fn asBidiClass(): BidiClass {
        if (@mod(_.val, 2) == 1) {
            return BidiClass.RightToLeft;
        }
        return BidiClass.LeftToRight;
    }

    fn isRtl(): bool {
        return _.val >= 0 && (@mod(_.val, 2) == 1);
    }

    fn isLtr(): bool {
        return _.val >= 0 && (@mod(_.val, 2) == 0);
    }

    fn removedByX9(): bool {
        return _.val == NO_LEVEL;
    }

    fn max(other: Level): Level {
        return if (_.val >= other.val) _ else other;
    }

    fn eql(other: Level): bool {
        return _.val == other.val;
    }

    /// Returns the least even level greater than `self`, or `null` if > MAX_DEPTH.
    fn leastGreaterEven(): Level? {
        const next: i16 = if (@mod(_.val, 2) == 0) @as(i16, _.val) + 2 else @as(i16, _.val) + 1;
        if (next > @as(i16, MAX_DEPTH)) return null;
        return Level { val: @intCast(next) };
    }

    /// Returns the least odd level greater than `self`, or `null` if > MAX_DEPTH.
    fn leastGreaterOdd(): Level? {
        const next: i16 = if (@mod(_.val, 2) == 1) @as(i16, _.val) + 2 else @as(i16, _.val) + 1;
        if (next > @as(i16, MAX_DEPTH)) return null;
        return Level { val: @intCast(next) };
    }
}
