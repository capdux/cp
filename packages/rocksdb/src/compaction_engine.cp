// packages/rocksdb/src/compaction_engine.cp — Level/Universal/FIFO CompactionPicker, WriteStallController & Amplification Estimator

const std = @import("std");
import { DBCompactionStyle, CompactionPri } from "./options_types.cp";
import { Options } from "./options_db.cp";

pub const MAX_LSM_LEVELS: usize = 7;

pub enum WriteStallCondition {
    Normal,
    Delayed,
    Stopped,
}

pub enum WriteStallCause {
    None,
    MemtableLimit,
    L0FileCountLimit,
    PendingCompactionBytes,
}

pub struct LevelState {
    pub level: u32;
    pub num_files: usize;
    pub total_bytes: u64;
    pub compensated_bytes: u64;
    pub score: f64;

    pub static fn init(level: u32): LevelState {
        let s = std.mem.zeroes(LevelState);
        s.level = level;
        return s;
    }
}

pub struct CompactionPlan {
    pub needed: bool;
    pub input_level: u32;
    pub output_level: u32;
    pub score: f64;
    pub style: DBCompactionStyle;
    pub estimated_input_bytes: u64;
    pub is_trivial_move: bool;

    pub static fn none(): CompactionPlan {
        let p = std.mem.zeroes(CompactionPlan);
        p.style = DBCompactionStyle.Level;
        return p;
    }
}

pub struct CompactionPicker {
    pub levels: [MAX_LSM_LEVELS]LevelState;
    pub num_levels: usize;
    pub pending_compaction_bytes: u64;
    pub immutable_memtables: usize;
    pub total_bytes_written: u64;
    pub total_bytes_compacted: u64;

    pub static fn init(num_levels: usize): CompactionPicker {
        let p = std.mem.zeroes(CompactionPicker);
        p.num_levels = if (num_levels > MAX_LSM_LEVELS) MAX_LSM_LEVELS else if (num_levels == 0) 7 else num_levels;
        let i: usize = 0;
        while (i < MAX_LSM_LEVELS) {
            p.levels[i] = LevelState.init(@as(u32, @truncate(i)));
            i += 1;
        }
        return p;
    }

    pub fn updateLevel(*_, level: usize, num_files: usize, total_bytes: u64) {
        if (level >= MAX_LSM_LEVELS) { return; }
        _.levels[level].num_files = num_files;
        _.levels[level].total_bytes = total_bytes;
        _.levels[level].compensated_bytes = total_bytes;
    }

    pub fn computeScores(*_, opts: Options) {
        if (opts.level0_file_num_compaction_trigger > 0) {
            _.levels[0].score = @as(f64, @floatFromInt(_.levels[0].num_files)) / @as(f64, @floatFromInt(opts.level0_file_num_compaction_trigger));
        }
        let lv: usize = 1;
        while (lv < _.num_levels) {
            let max_b = opts.estimatedLevelMaxBytes(lv);
            if (max_b > 0) {
                _.levels[lv].score = @as(f64, @floatFromInt(_.levels[lv].compensated_bytes)) / @as(f64, @floatFromInt(max_b));
            }
            lv += 1;
        }
    }

    pub fn pickCompaction(*_, opts: Options): CompactionPlan {
        if (opts.disable_auto_compactions) { return CompactionPlan.none(); }
        _.computeScores(opts);
        let best_lv: usize = 0;
        let best_score: f64 = 0.0;
        let i: usize = 0;
        while (i + 1 < _.num_levels) {
            if (_.levels[i].score > best_score) {
                best_score = _.levels[i].score;
                best_lv = i;
            }
            i += 1;
        }
        if (best_score < 1.0) { return CompactionPlan.none(); }
        let plan = CompactionPlan.none();
        plan.needed = true;
        plan.input_level = @as(u32, @truncate(best_lv));
        plan.output_level = @as(u32, @truncate(best_lv + 1));
        plan.score = best_score;
        plan.style = opts.compaction_style;
        plan.estimated_input_bytes = _.levels[best_lv].total_bytes;
        plan.is_trivial_move = (best_lv > 0 && _.levels[best_lv + 1].num_files == 0);
        return plan;
    }

    pub fn evaluateWriteStall(opts: Options): WriteStallCondition {
        let l0 = @as(i32, @intCast(_.levels[0].num_files));
        if (l0 >= opts.level0_stop_writes_trigger) { return WriteStallCondition.Stopped; }
        if (_.pending_compaction_bytes >= opts.hard_pending_compaction_bytes_limit) { return WriteStallCondition.Stopped; }
        if (@as(i32, @intCast(_.immutable_memtables)) >= opts.max_write_buffer_number) { return WriteStallCondition.Stopped; }
        if (l0 >= opts.level0_slowdown_writes_trigger) { return WriteStallCondition.Delayed; }
        if (_.pending_compaction_bytes >= opts.soft_pending_compaction_bytes_limit) { return WriteStallCondition.Delayed; }
        return WriteStallCondition.Normal;
    }

    pub fn writeAmplification(): f64 {
        if (_.total_bytes_written == 0) { return 1.0; }
        return @as(f64, @floatFromInt(_.total_bytes_written + _.total_bytes_compacted)) / @as(f64, @floatFromInt(_.total_bytes_written));
    }

    pub fn totalDbBytes(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.num_levels) { sum += _.levels[i].total_bytes; i += 1; }
        return sum;
    }
}
