// packages/wezterm-bidi/src/level_stack.cp
// Directional status stack for UAX #9 Rules X1-X8

import { BidiClass } from "./bidi_class.cp";
import { Level, MAX_DEPTH } from "./level.cp";

pub enum Override {
    Neutral,
    LTR,
    RTL,

    fn eql(other: Override): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }

    fn applyToClass(cls: BidiClass): BidiClass {
        return switch (_) {
            Override.LTR => BidiClass.LeftToRight,
            Override.RTL => BidiClass.RightToLeft,
            Override.Neutral => cls,
        };
    }
}

/// Directional status stack (max depth 125 + 2 for paragraph + top).
pub struct LevelStack {
    embedding_level: [128]Level,
    override_status: [128]Override,
    isolate_status: [128]bool,
    depth_val: usize,

    static fn init(): LevelStack {
        return LevelStack {
            embedding_level: [Level.defaultLevel(); 128],
            override_status: [Override.Neutral; 128],
            isolate_status: [false; 128],
            depth_val: 0,
        };
    }

    fn depth(): usize {
        return _.depth_val;
    }

    fn clear(*_) {
        _.depth_val = 0;
    }

    fn push(*_, level: Level, override_st: Override, isolate_st: bool) {
        if (_.depth_val >= MAX_DEPTH + 2) return;
        _.embedding_level[_.depth_val] = level;
        _.override_status[_.depth_val] = override_st;
        _.isolate_status[_.depth_val] = isolate_st;
        _.depth_val += 1;
    }

    fn pop(*_) {
        if (_.depth_val > 0) {
            _.depth_val -= 1;
        }
    }

    fn embeddingLevel(): Level {
        if (_.depth_val == 0) return Level.defaultLevel();
        return _.embedding_level[_.depth_val - 1];
    }

    fn overrideStatus(): Override {
        if (_.depth_val == 0) return Override.Neutral;
        return _.override_status[_.depth_val - 1];
    }

    fn isolateStatus(): bool {
        if (_.depth_val == 0) return false;
        return _.isolate_status[_.depth_val - 1];
    }

    fn applyOverride(cls: BidiClass): BidiClass {
        return _.overrideStatus().applyToClass(cls);
    }
}
