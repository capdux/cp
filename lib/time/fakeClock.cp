// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/clock.ts | Synced: 2026-12-01
// ============================================================================
// lib/time/fakeClock.cp — Deterministic Fake Clock & Virtual Timer Scheduler
// Zero-dependency virtual time controller for tests, protocols & simulations:
// install, fastForward, runFor, pauseAt, resume, setFixedTime, setSystemTime,
// parseTicks ("ss" / "mm:ss" / "hh:mm:ss"), and deterministic timer queue.
// ============================================================================

const std = @import("std");

pub error FakeClockError {
    InvalidTickFormat,
    TimerPoolFull,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FakeClockMode: u8 {
    Real,
    Installed,
    Paused,
    Fixed,
}

pub const MAX_FAKE_TIMERS: usize = 64;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FakeTimerEntry {
    pub id: u64 = 0,
    pub fire_at_ms: i64 = 0,
    pub interval_ms: i64 = 0,
    pub tag: []const u8 = "",
    pub active: bool = false,
    pub fired_count: u32 = 0,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FakeClock {
    pub installed: bool = false,
    pub mode: FakeClockMode = FakeClockMode.Real,
    pub current_time_ms: i64 = 0,
    pub paused_at_ms: i64 = 0,
    pub fixed_time_ms: i64 = 0,
    next_timer_id: u64 = 1,
    timers: [MAX_FAKE_TIMERS]FakeTimerEntry = undefined,
    timer_count: usize = 0,
    pub total_fired: u64 = 0,

    pub static fn init(): FakeClock {
        let c = FakeClock{
            installed: false,
            mode: FakeClockMode.Real,
            current_time_ms: 0,
            paused_at_ms: 0,
            fixed_time_ms: 0,
            next_timer_id: 1,
            timer_count: 0,
            total_fired: 0,
        };
        let i: usize = 0;
        while (i < MAX_FAKE_TIMERS) : (i += 1) {
            c.timers[i] = FakeTimerEntry{};
        }
        return c;
    }

    /// Returns current virtual timestamp in milliseconds.
    pub fn now(): i64 {
        if (_.mode == FakeClockMode.Fixed) return _.fixed_time_ms;
        if (_.mode == FakeClockMode.Paused) return _.paused_at_ms;
        return _.current_time_ms;
    }

    /// Parse human-readable tick durations: "ss", "mm:ss", or "hh:mm:ss" into milliseconds.
    pub static fn parseTicks(value: []const u8): i64!FakeClockError {
        if (value.len == 0) return 0;
        let parts: [3]i64 = .{ 0, 0, 0 };
        let count: usize = 0;
        let cur: i64 = 0;
        let has_digit = false;

        for (ch of value) {
            if (ch == ':') {
                if (!has_digit || count >= 2 || cur >= 60) return FakeClockError.InvalidTickFormat;
                parts[count] = cur;
                count += 1;
                cur = 0;
                has_digit = false;
            } else if (ch >= '0' && ch <= '9') {
                cur = cur * 10 + ((ch - '0') as i64);
                has_digit = true;
            } else {
                return FakeClockError.InvalidTickFormat;
            }
        }
        if (!has_digit) return FakeClockError.InvalidTickFormat;
        if (count > 0 && cur >= 60) return FakeClockError.InvalidTickFormat;
        parts[count] = cur;
        count += 1;

        let seconds: i64 = 0;
        if (count == 1) {
            seconds = parts[0];
        } else if (count == 2) {
            seconds = parts[0] * 60 + parts[1];
        } else {
            seconds = parts[0] * 3600 + parts[1] * 60 + parts[2];
        }
        return seconds * 1000;
    }

    pub fn install(*_, start_time_ms: i64) {
        _.installed = true;
        _.current_time_ms = start_time_ms;
        _.mode = FakeClockMode.Installed;
    }

    pub fn setFixedTime(*_, time_ms: i64) {
        _.installed = true;
        _.fixed_time_ms = time_ms;
        _.current_time_ms = time_ms;
        _.mode = FakeClockMode.Fixed;
    }

    pub fn setSystemTime(*_, time_ms: i64) {
        _.installed = true;
        _.current_time_ms = time_ms;
        if (_.mode == FakeClockMode.Paused) {
            _.paused_at_ms = time_ms;
        }
    }

    pub fn pauseAt(*_, time_ms: i64): u64 {
        _.installed = true;
        const fired = _.advanceTo(time_ms, true);
        _.paused_at_ms = time_ms;
        _.mode = FakeClockMode.Paused;
        return fired;
    }

    pub fn resumeClock(*_) {
        if (_.mode == FakeClockMode.Paused) {
            _.current_time_ms = _.paused_at_ms;
            _.mode = FakeClockMode.Installed;
        }
    }

    /// Schedule a one-shot virtual timeout firing at `now() + delay_ms`.
    pub fn scheduleTimeout(*_, delay_ms: i64, tag: []const u8): u64!FakeClockError {
        if (_.timer_count >= MAX_FAKE_TIMERS) return FakeClockError.TimerPoolFull;
        const id = _.next_timer_id;
        _.next_timer_id += 1;
        const d = if (delay_ms < 0) 0 else delay_ms;
        _.timers[_.timer_count] = FakeTimerEntry{
            id: id,
            fire_at_ms: _.now() + d,
            interval_ms: 0,
            tag: tag,
            active: true,
            fired_count: 0,
        };
        _.timer_count += 1;
        return id;
    }

    /// Schedule a repeating virtual interval firing every `interval_ms`.
    pub fn scheduleInterval(*_, interval_ms: i64, tag: []const u8): u64!FakeClockError {
        if (_.timer_count >= MAX_FAKE_TIMERS) return FakeClockError.TimerPoolFull;
        const id = _.next_timer_id;
        _.next_timer_id += 1;
        const step = if (interval_ms <= 0) 1 else interval_ms;
        _.timers[_.timer_count] = FakeTimerEntry{
            id: id,
            fire_at_ms: _.now() + step,
            interval_ms: step,
            tag: tag,
            active: true,
            fired_count: 0,
        };
        _.timer_count += 1;
        return id;
    }

    pub fn cancelTimer(*_, timer_id: u64): bool {
        let i: usize = 0;
        while (i < _.timer_count) : (i += 1) {
            if (_.timers[i].active && _.timers[i].id == timer_id) {
                _.timers[i].active = false;
                return true;
            }
        }
        return false;
    }

    pub fn timerFiredCount(timer_id: u64): u32 {
        let i: usize = 0;
        while (i < _.timer_count) : (i += 1) {
            if (_.timers[i].id == timer_id) return _.timers[i].fired_count;
        }
        return 0;
    }

    pub fn activeTimerCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.timer_count) : (i += 1) {
            if (_.timers[i].active) c += 1;
        }
        return c;
    }

    fn advanceTo(*_, target_ms: i64, fire_intermediate: bool): u64 {
        let fired_now: u64 = 0;
        if (target_ms < _.current_time_ms) {
            _.current_time_ms = target_ms;
            return 0;
        }
        if (fire_intermediate) {
            while (true) {
                let earliest_idx: usize = MAX_FAKE_TIMERS;
                let earliest_t: i64 = target_ms + 1;
                let i: usize = 0;
                while (i < _.timer_count) : (i += 1) {
                    if (_.timers[i].active && _.timers[i].fire_at_ms <= target_ms) {
                        if (_.timers[i].fire_at_ms < earliest_t) {
                            earliest_t = _.timers[i].fire_at_ms;
                            earliest_idx = i;
                        }
                    }
                }
                if (earliest_idx >= MAX_FAKE_TIMERS) break;
                _.current_time_ms = earliest_t;
                _.timers[earliest_idx].fired_count += 1;
                fired_now += 1;
                _.total_fired += 1;
                if (_.timers[earliest_idx].interval_ms > 0) {
                    _.timers[earliest_idx].fire_at_ms += _.timers[earliest_idx].interval_ms;
                } else {
                    _.timers[earliest_idx].active = false;
                }
            }
            _.current_time_ms = target_ms;
        } else {
            // fastForward: jump directly to target_ms, firing each overdue timer at most once.
            _.current_time_ms = target_ms;
            let i: usize = 0;
            while (i < _.timer_count) : (i += 1) {
                if (_.timers[i].active && _.timers[i].fire_at_ms <= target_ms) {
                    _.timers[i].fired_count += 1;
                    fired_now += 1;
                    _.total_fired += 1;
                    if (_.timers[i].interval_ms > 0) {
                        const rem = target_ms - _.timers[i].fire_at_ms;
                        const steps = @divTrunc(rem, _.timers[i].interval_ms) + 1;
                        _.timers[i].fire_at_ms += steps * _.timers[i].interval_ms;
                    } else {
                        _.timers[i].active = false;
                    }
                }
            }
        }
        if (_.mode == FakeClockMode.Paused) {
            _.paused_at_ms = _.current_time_ms;
        }
        return fired_now;
    }

    /// Jump forward by `ticks_ms`, firing each due timer at most once (matches Playwright `clock.fastForward`).
    pub fn fastForward(*_, ticks_ms: i64): u64 {
        _.installed = true;
        const delta = if (ticks_ms < 0) 0 else ticks_ms;
        return _.advanceTo(_.now() + delta, false);
    }

    /// Advance forward by `ticks_ms`, firing every intermediate interval tick in chronological order (matches Playwright `clock.runFor`).
    pub fn runFor(*_, ticks_ms: i64): u64 {
        _.installed = true;
        const delta = if (ticks_ms < 0) 0 else ticks_ms;
        return _.advanceTo(_.now() + delta, true);
    }

    pub fn fastForwardStr(*_, ticks: []const u8): u64!FakeClockError {
        const ms = FakeClock.parseTicks(ticks)?;
        return _.fastForward(ms);
    }

    pub fn runForStr(*_, ticks: []const u8): u64!FakeClockError {
        const ms = FakeClock.parseTicks(ticks)?;
        return _.runFor(ms);
    }
}
