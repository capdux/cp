// packages/wezterm-bidi/src/direction.cp
// Text direction (LeftToRight / RightToLeft)

import { BidiClass } from "./bidi_class.cp";

pub enum Direction {
    LeftToRight,
    RightToLeft,

    static fn withLevel(level: i8): Direction {
        if (@mod(level, 2) == 1) {
            return Direction.RightToLeft;
        }
        return Direction.LeftToRight;
    }

    fn opposite(): Direction {
        if (_.eql(Direction.LeftToRight)) {
            return Direction.RightToLeft;
        }
        return Direction.LeftToRight;
    }

    fn asBidiClass(): BidiClass {
        return switch (_) {
            Direction.RightToLeft => BidiClass.RightToLeft,
            Direction.LeftToRight => BidiClass.LeftToRight,
        };
    }

    fn isRtl(): bool {
        return switch (_) {
            Direction.RightToLeft => true,
            Direction.LeftToRight => false,
        };
    }

    fn isLtr(): bool {
        return switch (_) {
            Direction.LeftToRight => true,
            Direction.RightToLeft => false,
        };
    }

    fn eql(other: Direction): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}
