// @cap/agent-scheduler — Pure-CP multi-tenant Agent Cron / Heartbeat / Delayed-Job Scheduler
// Features:
//   1. 5-Field Cron Expression Parser & Evaluator (`CronExpr`) with compact bitmask layout
//      (`u64` minutes, `u32` hours, `u32` dom, `u16` month, `u8` dow) and leap-year accurate
//      UTC civil-date arithmetic (`epochToUtc`, `utcToEpoch`, `matchesUtc`, `nextFireAfter`).
//   2. Multi-Tenant Heartbeat & Delayed-Job Scheduler (`AgentScheduler`) supporting `Cron`,
//      `Interval`, and `OneShot` jobs, deterministic FNV-1a jitter (`computeJitterSec`),
//      pause/resume/cancel, tenant isolation (`cancelTenantJobs`), and `coalesce_missed`
//      storm prevention in deterministic `pollDue(now_sec, max_batch)` order.
//   3. Zstd-Compressed Hibernation Checkpoint (`exportCheckpoint` / `importCheckpoint`)
//      powered by `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`) for ~10x smaller
//      idle-tenant hibernation snapshots on SQLite/disk.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_CHECKPOINT_BYTES: usize = 32 * 1024 * 1024;
const CHECKPOINT_MAGIC: []const u8 = "CPS1";

const MINUTE_ALL_MASK: u64 = (@as(u64, 1) << 60) - 1;
const HOUR_ALL_MASK: u32 = (@as(u32, 1) << 24) - 1;
const DOM_ALL_MASK: u32 = 0xFFFF_FFFE; // bits 1..31
const MONTH_ALL_MASK: u16 = 0x1FFE; // bits 1..12
const DOW_ALL_MASK: u8 = 0x7F; // bits 0..6

pub err SchedulerError {
    OutOfMemory,
    InvalidCronExpr,
    EmptyJobId,
    EmptyTenantId,
    JobAlreadyExists,
    JobNotFound,
    InvalidInterval,
    NoNextFire,
    CompressionFailed,
    DecompressionFailed,
    InvalidCheckpoint,
}

// ============================================================================
// 1. Leap-Year Accurate UTC Civil Calendar Arithmetic (Howard Hinnant)
// ============================================================================

pub struct UtcDateTime {
    year: i32 = 1970,
    month: u8 = 1,  // 1..12
    day: u8 = 1,    // 1..31
    hour: u8 = 0,   // 0..23
    minute: u8 = 0, // 0..59
    second: u8 = 0, // 0..59
    dow: u8 = 4,    // 0=Sunday .. 6=Saturday
}

pub fn isLeapYear(year: i32): bool {
    return (@mod(year, 4) == 0 && @mod(year, 100) != 0) || (@mod(year, 400) == 0);
}

pub fn daysInMonth(year: i32, month: u8): u8 {
    return switch (month) {
        1, 3, 5, 7, 8, 10, 12 => 31,
        4, 6, 9, 11 => 30,
        2 => if (isLeapYear(year)) 29 else 28,
        else => 0,
    };
}

fn daysFromCivil(year: i32, month: u8, day: u8): i64 {
    const y_adj: i64 = (year as i64) - (if (month <= 2) 1 as i64 else 0 as i64);
    const era: i64 = @divFloor(y_adj, 400);
    const yoe: i64 = y_adj - era * 400; // [0, 399]
    const m_i64: i64 = month as i64;
    const d_i64: i64 = day as i64;
    const mp: i64 = if (m_i64 > 2) m_i64 - 3 else m_i64 + 9;
    const doy: i64 = @divFloor(153 * mp + 2, 5) + d_i64 - 1; // [0, 365]
    const doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy; // [0, 146096]
    return era * 146097 + doe - 719468;
}

pub fn utcToEpoch(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8): i64 {
    const days = daysFromCivil(year, month, day);
    return days * 86400 + (hour as i64) * 3600 + (minute as i64) * 60 + (second as i64);
}

pub fn epochToUtc(epoch_sec: i64): UtcDateTime {
    const days: i64 = @divFloor(epoch_sec, 86400);
    const secs_of_day: i64 = @mod(epoch_sec, 86400);
    const dow: u8 = @intCast(@mod(days + 4, 7));

    const z: i64 = days + 719468;
    const era: i64 = @divFloor(z, 146097);
    const doe: i64 = z - era * 146097;
    const yoe: i64 = @divFloor(
        doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096),
        365,
    );
    const y: i64 = yoe + era * 400;
    const doy: i64 = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
    const mp: i64 = @divFloor(5 * doy + 2, 153);
    const d: i64 = doy - @divFloor(153 * mp + 2, 5) + 1;
    const m: i64 = if (mp < 10) mp + 3 else mp - 9;
    const year: i32 = @intCast(y + (if (m <= 2) 1 as i64 else 0 as i64));

    return UtcDateTime {
        year: year,
        month: @intCast(m),
        day: @intCast(d),
        hour: @intCast(@divTrunc(secs_of_day, 3600)),
        minute: @intCast(@divTrunc(@mod(secs_of_day, 3600), 60)),
        second: @intCast(@mod(secs_of_day, 60)),
        dow: dow,
    };
}

fn dowFromCivil(year: i32, month: u8, day: u8): u8 {
    const days = daysFromCivil(year, month, day);
    return @intCast(@mod(days + 4, 7));
}

// ============================================================================
// 2. 5-Field Cron Expression Parser & Bitmask Evaluator (`CronExpr`)
// ============================================================================

fn parseUnsigned(slice: []const u8): u32! {
    if (slice.len == 0 || slice.len > 4) {
        return SchedulerError.InvalidCronExpr;
    }
    let val: u32 = 0;
    let i: usize = 0;
    while (i < slice.len) {
        const c = slice[i];
        if (c < '0' || c > '9') {
            return SchedulerError.InvalidCronExpr;
        }
        val = val * 10 + ((c - '0') as u32);
        i += 1;
    }
    return val;
}

fn parseCronField(field: []const u8, min_val: u32, max_val: u32, allow_seven_as_zero: bool): u64! {
    if (field.len == 0) {
        return SchedulerError.InvalidCronExpr;
    }
    let mask: u64 = 0;
    let pos: usize = 0;
    while (pos <= field.len) {
        // Find next comma
        let end = pos;
        while (end < field.len && field[end] != ',') {
            end += 1;
        }
        const item = field[pos..end];
        if (item.len == 0) {
            return SchedulerError.InvalidCronExpr;
        }

        // Check for optional '/step'
        let slash_idx: usize? = null;
        let si: usize = 0;
        while (si < item.len) {
            if (item[si] == '/') {
                if (slash_idx != null) {
                    return SchedulerError.InvalidCronExpr;
                }
                slash_idx = si;
            }
            si += 1;
        }

        let range_part = item;
        let step: u32 = 1;
        if (idx := slash_idx) {
            range_part = item[0..idx];
            const step_str = item[idx + 1 ..];
            step = parseUnsigned(step_str)?;
            if (step == 0) {
                return SchedulerError.InvalidCronExpr;
            }
        }

        let start: u32 = min_val;
        let stop: u32 = max_val;
        const effective_max: u32 = if (allow_seven_as_zero) 7 else max_val;

        if (std.mem.eql(u8, range_part, "*")) {
            start = min_val;
            stop = max_val;
        } else {
            // Check for optional '-'
            let dash_idx: usize? = null;
            let di: usize = 0;
            while (di < range_part.len) {
                if (range_part[di] == '-') {
                    if (dash_idx != null) {
                        return SchedulerError.InvalidCronExpr;
                    }
                    dash_idx = di;
                }
                di += 1;
            }

            if (didx := dash_idx) {
                const a_str = range_part[0..didx];
                const b_str = range_part[didx + 1 ..];
                start = parseUnsigned(a_str)?;
                stop = parseUnsigned(b_str)?;
                if (start < min_val || stop > effective_max || start > stop) {
                    return SchedulerError.InvalidCronExpr;
                }
            } else {
                const v = parseUnsigned(range_part)?;
                if (v < min_val || v > effective_max) {
                    return SchedulerError.InvalidCronExpr;
                }
                start = v;
                stop = if (slash_idx != null) max_val else v;
                if (start > stop && !(allow_seven_as_zero && start == 7 && slash_idx == null)) {
                    return SchedulerError.InvalidCronExpr;
                }
            }
        }

        let cur: u32 = start;
        while (cur <= stop) {
            const bit_val: u32 = if (allow_seven_as_zero && cur == 7) 0 else cur;
            mask |= ((1 as u64) << bit_val);
            cur += step;
        }

        if (end == field.len) {
            break;
        }
        pos = end + 1;
        if (pos == field.len) {
            // Trailing comma like "1,2,"
            return SchedulerError.InvalidCronExpr;
        }
    }

    if (mask == 0) {
        return SchedulerError.InvalidCronExpr;
    }
    return mask;
}

pub struct CronExpr {
    minutes: u64 = 0, // bits 0..59
    hours: u32 = 0,   // bits 0..23
    dom: u32 = 0,     // bits 1..31
    month: u16 = 0,   // bits 1..12
    dow: u8 = 0,      // bits 0..6 (0 = Sunday)

    /// Parses a standard 5-field cron expression: `minute hour dom month dow`.
    pub static fn parse(expr: []const u8): CronExpr! {
        let fields: [5][]const u8 = undefined;
        let count: usize = 0;
        let i: usize = 0;

        while (i < expr.len) {
            while (i < expr.len && (expr[i] == ' ' || expr[i] == '\t')) {
                i += 1;
            }
            if (i >= expr.len) {
                break;
            }
            const start = i;
            while (i < expr.len && expr[i] != ' ' && expr[i] != '\t') {
                i += 1;
            }
            if (count >= 5) {
                return SchedulerError.InvalidCronExpr;
            }
            fields[count] = expr[start..i];
            count += 1;
        }

        if (count != 5) {
            return SchedulerError.InvalidCronExpr;
        }

        const min_mask = parseCronField(fields[0], 0, 59, false)?;
        const hour_mask = parseCronField(fields[1], 0, 23, false)?;
        const dom_mask = parseCronField(fields[2], 1, 31, false)?;
        const mon_mask = parseCronField(fields[3], 1, 12, false)?;
        const dow_mask = parseCronField(fields[4], 0, 6, true)?;

        return CronExpr {
            minutes: min_mask,
            hours: @intCast(hour_mask),
            dom: @intCast(dom_mask),
            month: @intCast(mon_mask),
            dow: @intCast(dow_mask),
        };
    }

    fn matchesDay(day: u8, dow: u8): bool {
        const dom_hit = ((_.dom >> day) & 1) != 0;
        const dow_hit = ((_.dow >> dow) & 1) != 0;
        const dom_restricted = (_.dom != DOM_ALL_MASK);
        const dow_restricted = (_.dow != DOW_ALL_MASK);
        if (dom_restricted && dow_restricted) {
            return dom_hit || dow_hit;
        }
        return dom_hit && dow_hit;
    }

    /// Returns true if `epoch_sec` (in UTC) matches this cron expression's minute, hour, dom, month, and dow.
    pub fn matchesUtc(epoch_sec: i64): bool {
        const dt = epochToUtc(epoch_sec);
        if (((_.minutes >> dt.minute) & 1) == 0) return false;
        if (((_.hours >> dt.hour) & 1) == 0) return false;
        if (((_.month >> dt.month) & 1) == 0) return false;
        return _.matchesDay(dt.day, dt.dow);
    }

    /// Computes the next UTC epoch second (minute-aligned, second == 0) strictly after `epoch_sec`.
    /// Uses fast field-skipping across up to 8 years (covering 2096->2104 leap-day gaps).
    pub fn nextFireAfter(epoch_sec: i64): i64! {
        if (_.minutes == 0 || _.hours == 0 || _.dom == 0 || _.month == 0 || _.dow == 0) {
            return SchedulerError.NoNextFire;
        }

        const start_sec: i64 = (@divFloor(epoch_sec, 60) + 1) * 60;
        const start_dt = epochToUtc(start_sec);

        let year: i32 = start_dt.year;
        let month: u8 = start_dt.month;
        let day: u8 = start_dt.day;
        let hour: u8 = start_dt.hour;
        let minute: u8 = start_dt.minute;
        const max_year: i32 = start_dt.year + 8;

        while (year <= max_year) {
            // 1. Match month
            if (((_.month >> month) & 1) == 0) {
                let m: u8 = month + 1;
                let found_m = false;
                while (m <= 12) {
                    if (((_.month >> m) & 1) != 0) {
                        month = m;
                        day = 1;
                        hour = 0;
                        minute = 0;
                        found_m = true;
                        break;
                    }
                    m += 1;
                }
                if (!found_m) {
                    year += 1;
                    month = 1;
                    day = 1;
                    hour = 0;
                    minute = 0;
                }
                continue;
            }

            // 2. Match day within month
            const dim = daysInMonth(year, month);
            if (day > dim) {
                if (month == 12) {
                    year += 1;
                    month = 1;
                } else {
                    month += 1;
                }
                day = 1;
                hour = 0;
                minute = 0;
                continue;
            }

            const dow = dowFromCivil(year, month, day);
            if (!_.matchesDay(day, dow)) {
                day += 1;
                hour = 0;
                minute = 0;
                continue;
            }

            // 3. Match hour
            if (((_.hours >> hour) & 1) == 0) {
                let h: u8 = hour + 1;
                let found_h = false;
                while (h < 24) {
                    if (((_.hours >> h) & 1) != 0) {
                        hour = h;
                        minute = 0;
                        found_h = true;
                        break;
                    }
                    h += 1;
                }
                if (!found_h) {
                    day += 1;
                    hour = 0;
                    minute = 0;
                }
                continue;
            }

            // 4. Match minute
            if (((_.minutes >> minute) & 1) == 0) {
                let mn: u8 = minute + 1;
                let found_mn = false;
                while (mn < 60) {
                    if (((_.minutes >> mn) & 1) != 0) {
                        minute = mn;
                        found_mn = true;
                        break;
                    }
                    mn += 1;
                }
                if (!found_mn) {
                    if (hour == 23) {
                        day += 1;
                        hour = 0;
                    } else {
                        hour += 1;
                    }
                    minute = 0;
                    continue;
                }
            }

            return utcToEpoch(year, month, day, hour, minute, 0);
        }

        return SchedulerError.NoNextFire;
    }
}

// ============================================================================
// 3. Deterministic FNV-1a Anti-Thundering-Herd Jitter
// ============================================================================

/// Computes deterministic per-tenant, per-job, per-run jitter in `[0, jitter_max_sec]`.
/// Returns `0` when `jitter_max_sec == 0`.
pub fn computeJitterSec(
    tenant_id: []const u8,
    job_id: []const u8,
    run_count: u64,
    jitter_max_sec: u32,
): i64 {
    if (jitter_max_sec == 0) {
        return 0;
    }
    let h: u64 = 14695981039346656037; // FNV-1a 64-bit offset basis
    const prime: u64 = 1099511628211;

    let i: usize = 0;
    while (i < tenant_id.len) {
        h ^= tenant_id[i] as u64;
        h = h *% prime;
        i += 1;
    }
    h ^= 0xFF;
    h = h *% prime;

    let j: usize = 0;
    while (j < job_id.len) {
        h ^= job_id[j] as u64;
        h = h *% prime;
        j += 1;
    }
    h ^= 0xFE;
    h = h *% prime;

    let rc_bytes: [8]u8 = undefined;
    std.mem.writeInt(u64, &rc_bytes, run_count, .little);
    let k: usize = 0;
    while (k < 8) {
        h ^= rc_bytes[k] as u64;
        h = h *% prime;
        k += 1;
    }

    // Avalanche mix for uniform low-bit distribution
    h ^= h >> 33;
    h = h *% 0xff51afd7ed558ccd;
    h ^= h >> 33;

    const span: u64 = (jitter_max_sec as u64) + 1;
    return @intCast(h % span);
}

// ============================================================================
// 4. Multi-Tenant Heartbeat & Delayed-Job Scheduler (`AgentScheduler`)
// ============================================================================

pub enum JobKind: u8 {
    Cron = 0,
    Interval = 1,
    OneShot = 2,

    pub static fn fromU8(raw: u8): JobKind! {
        return switch (raw) {
            0 => JobKind.Cron,
            1 => JobKind.Interval,
            2 => JobKind.OneShot,
            else => SchedulerError.InvalidCheckpoint,
        };
    }
}

pub struct ScheduleJob {
    job_id: []u8,
    tenant_id: []u8,
    actor_key: []u8,
    kind: JobKind = .Cron,
    cron_expr: CronExpr = .{},
    interval_sec: i64 = 0,
    next_run_sec: i64 = 0,
    jitter_max_sec: u32 = 0,
    coalesce_missed: bool = true,
    paused: bool = false,
    payload: []u8,
    run_count: u64 = 0,
    last_run_sec: i64 = 0,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.job_id.len > 0) alloc.free(_.job_id);
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        if (_.actor_key.len > 0) alloc.free(_.actor_key);
        if (_.payload.len > 0) alloc.free(_.payload);
        _.job_id = &.{};
        _.tenant_id = &.{};
        _.actor_key = &.{};
        _.payload = &.{};
    }
}

pub struct DueTrigger {
    job_id: []u8,
    tenant_id: []u8,
    actor_key: []u8,
    kind: JobKind = .Cron,
    scheduled_sec: i64 = 0,
    run_count: u64 = 0,
    payload: []u8,
}

/// Frees a `DueTrigger` slice returned by `AgentScheduler.pollDue`.
pub fn freeDueTriggers(alloc: std.mem.Allocator, triggers: []DueTrigger) {
    let i: usize = 0;
    while (i < triggers.len) {
        if (triggers[i].job_id.len > 0) alloc.free(triggers[i].job_id);
        if (triggers[i].tenant_id.len > 0) alloc.free(triggers[i].tenant_id);
        if (triggers[i].actor_key.len > 0) alloc.free(triggers[i].actor_key);
        if (triggers[i].payload.len > 0) alloc.free(triggers[i].payload);
        i += 1;
    }
    if (triggers.len > 0) {
        alloc.free(triggers);
    }
}

fn dupeOrEmpty(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return &.{};
    }
    return alloc.dupe(u8, src) catch return SchedulerError.OutOfMemory;
}

// Binary wire helpers for Zstd hibernation checkpoint
fn writeU16Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u16): void! {
    let bytes: [2]u8 = undefined;
    std.mem.writeInt(u16, &bytes, val, .little);
    buf.appendSlice(alloc, bytes[0..]) catch return SchedulerError.OutOfMemory;
}

fn writeU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u32): void! {
    let bytes: [4]u8 = undefined;
    std.mem.writeInt(u32, &bytes, val, .little);
    buf.appendSlice(alloc, bytes[0..]) catch return SchedulerError.OutOfMemory;
}

fn writeU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u64): void! {
    let bytes: [8]u8 = undefined;
    std.mem.writeInt(u64, &bytes, val, .little);
    buf.appendSlice(alloc, bytes[0..]) catch return SchedulerError.OutOfMemory;
}

fn writeI64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): void! {
    let bytes: [8]u8 = undefined;
    std.mem.writeInt(i64, &bytes, val, .little);
    buf.appendSlice(alloc, bytes[0..]) catch return SchedulerError.OutOfMemory;
}

fn readU16Le(src: []const u8, pos: *usize): u16! {
    if (pos.* + 2 > src.len) return SchedulerError.InvalidCheckpoint;
    const val = std.mem.readInt(u16, src[pos.* .. pos.* + 2][0..2], .little);
    pos.* += 2;
    return val;
}

fn readU32Le(src: []const u8, pos: *usize): u32! {
    if (pos.* + 4 > src.len) return SchedulerError.InvalidCheckpoint;
    const val = std.mem.readInt(u32, src[pos.* .. pos.* + 4][0..4], .little);
    pos.* += 4;
    return val;
}

fn readU64Le(src: []const u8, pos: *usize): u64! {
    if (pos.* + 8 > src.len) return SchedulerError.InvalidCheckpoint;
    const val = std.mem.readInt(u64, src[pos.* .. pos.* + 8][0..8], .little);
    pos.* += 8;
    return val;
}

fn readI64Le(src: []const u8, pos: *usize): i64! {
    if (pos.* + 8 > src.len) return SchedulerError.InvalidCheckpoint;
    const val = std.mem.readInt(i64, src[pos.* .. pos.* + 8][0..8], .little);
    pos.* += 8;
    return val;
}

fn readLenSlice(src: []const u8, pos: *usize): []const u8! {
    const n = readU32Le(src, pos)? as usize;
    if (pos.* + n > src.len) return SchedulerError.InvalidCheckpoint;
    const out = src[pos.* .. pos.* + n];
    pos.* += n;
    return out;
}

pub struct AgentScheduler {
    alloc: std.mem.Allocator,
    jobs: std.ArrayListUnmanaged(ScheduleJob) = .empty,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): AgentScheduler {
        return AgentScheduler {
            alloc: alloc,
            jobs: .empty,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.jobs.items.len) {
                _.jobs.items[i].deinit(_.alloc);
                i += 1;
            }
            _.jobs.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn jobCount(): usize {
        return _.jobs.items.len;
    }

    pub fn tenantJobCount(tenant_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.jobs.items.len) {
            if (std.mem.eql(u8, _.jobs.items[i].tenant_id, tenant_id)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    fn findJobIndex(tenant_id: []const u8, job_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.jobs.items.len) {
            if (std.mem.eql(u8, _.jobs.items[i].tenant_id, tenant_id) &&
                std.mem.eql(u8, _.jobs.items[i].job_id, job_id))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn getJob(tenant_id: []const u8, job_id: []const u8): ScheduleJob? {
        if (idx := _.findJobIndex(tenant_id, job_id)) {
            return _.jobs.items[idx];
        }
        return null;
    }

    fn insertJob(
        *_,
        tenant_id: []const u8,
        job_id: []const u8,
        actor_key: []const u8,
        kind: JobKind,
        cron_expr: CronExpr,
        interval_sec: i64,
        next_run_sec: i64,
        jitter_max_sec: u32,
        coalesce_missed: bool,
        payload: []const u8,
    ): i64! {
        if (tenant_id.len == 0) return SchedulerError.EmptyTenantId;
        if (job_id.len == 0) return SchedulerError.EmptyJobId;
        if (_.findJobIndex(tenant_id, job_id) != null) {
            return SchedulerError.JobAlreadyExists;
        }

        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer if (owned_tid.len > 0) _.alloc.free(owned_tid);
        const owned_jid = dupeOrEmpty(_.alloc, job_id)?;
        errdefer if (owned_jid.len > 0) _.alloc.free(owned_jid);
        const owned_actor = dupeOrEmpty(_.alloc, actor_key)?;
        errdefer if (owned_actor.len > 0) _.alloc.free(owned_actor);
        const owned_payload = dupeOrEmpty(_.alloc, payload)?;
        errdefer if (owned_payload.len > 0) _.alloc.free(owned_payload);

        _.jobs.append(_.alloc, ScheduleJob {
            job_id: owned_jid,
            tenant_id: owned_tid,
            actor_key: owned_actor,
            kind: kind,
            cron_expr: cron_expr,
            interval_sec: interval_sec,
            next_run_sec: next_run_sec,
            jitter_max_sec: jitter_max_sec,
            coalesce_missed: coalesce_missed,
            paused: false,
            payload: owned_payload,
            run_count: 0,
            last_run_sec: 0,
        }) catch return SchedulerError.OutOfMemory;

        return next_run_sec;
    }

    pub fn addCronJob(
        *_,
        tenant_id: []const u8,
        job_id: []const u8,
        actor_key: []const u8,
        cron_str: []const u8,
        now_sec: i64,
        jitter_max_sec: u32,
        coalesce_missed: bool,
        payload: []const u8,
    ): i64! {
        const expr = CronExpr.parse(cron_str)?;
        const base_next = expr.nextFireAfter(now_sec)?;
        const jitter = computeJitterSec(tenant_id, job_id, 0, jitter_max_sec);
        return _.insertJob(
            tenant_id,
            job_id,
            actor_key,
            .Cron,
            expr,
            0,
            base_next + jitter,
            jitter_max_sec,
            coalesce_missed,
            payload,
        );
    }

    pub fn addIntervalJob(
        *_,
        tenant_id: []const u8,
        job_id: []const u8,
        actor_key: []const u8,
        interval_sec: i64,
        now_sec: i64,
        jitter_max_sec: u32,
        coalesce_missed: bool,
        payload: []const u8,
    ): i64! {
        if (interval_sec <= 0) {
            return SchedulerError.InvalidInterval;
        }
        const jitter = computeJitterSec(tenant_id, job_id, 0, jitter_max_sec);
        return _.insertJob(
            tenant_id,
            job_id,
            actor_key,
            .Interval,
            .{},
            interval_sec,
            now_sec + interval_sec + jitter,
            jitter_max_sec,
            coalesce_missed,
            payload,
        );
    }

    pub fn addOneShotJob(
        *_,
        tenant_id: []const u8,
        job_id: []const u8,
        actor_key: []const u8,
        run_at_sec: i64,
        jitter_max_sec: u32,
        payload: []const u8,
    ): i64! {
        const jitter = computeJitterSec(tenant_id, job_id, 0, jitter_max_sec);
        return _.insertJob(
            tenant_id,
            job_id,
            actor_key,
            .OneShot,
            .{},
            0,
            run_at_sec + jitter,
            jitter_max_sec,
            true,
            payload,
        );
    }

    pub fn pauseJob(*_, tenant_id: []const u8, job_id: []const u8): void! {
        const idx = _.findJobIndex(tenant_id, job_id) orelse return SchedulerError.JobNotFound;
        _.jobs.items[idx].paused = true;
    }

    pub fn resumeJob(*_, tenant_id: []const u8, job_id: []const u8): void! {
        const idx = _.findJobIndex(tenant_id, job_id) orelse return SchedulerError.JobNotFound;
        _.jobs.items[idx].paused = false;
    }

    pub fn cancelJob(*_, tenant_id: []const u8, job_id: []const u8): bool {
        const idx = _.findJobIndex(tenant_id, job_id) orelse return false;
        _.jobs.items[idx].deinit(_.alloc);
        * = _.jobs.orderedRemove(idx);
        return true;
    }

    pub fn cancelTenantJobs(*_, tenant_id: []const u8): usize {
        let removed: usize = 0;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.jobs.items.len) {
            if (std.mem.eql(u8, _.jobs.items[read_idx].tenant_id, tenant_id)) {
                _.jobs.items[read_idx].deinit(_.alloc);
                removed += 1;
            } else {
                if (write_idx != read_idx) {
                    _.jobs.items[write_idx] = _.jobs.items[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.jobs.items.len = write_idx;
        return removed;
    }

    fn jobComesBefore(a_idx: usize, b_idx: usize): bool {
        const a = _.jobs.items[a_idx];
        const b = _.jobs.items[b_idx];
        if (a.next_run_sec != b.next_run_sec) {
            return a.next_run_sec < b.next_run_sec;
        }
        const tid_ord = std.mem.order(u8, a.tenant_id, b.tenant_id);
        if (tid_ord != .eq) {
            return tid_ord == .lt;
        }
        return std.mem.order(u8, a.job_id, b.job_id) == .lt;
    }

    /// Polls up to `max_batch` due jobs (`!paused && next_run_sec <= now_sec`) in deterministic
    /// ascending `next_run_sec` order (tie-breaking by `tenant_id`, then `job_id`).
    /// Advances each fired job according to its `kind` and `coalesce_missed` policy.
    /// Caller owns the returned slice and must release it with `freeDueTriggers(alloc, triggers)`.
    pub fn pollDue(*_, alloc: std.mem.Allocator, now_sec: i64, max_batch: usize): []DueTrigger! {
        if (max_batch == 0 || _.jobs.items.len == 0) {
            return &.{};
        }

        // 1. Collect indices of all currently due jobs
        let due_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer due_indices.deinit(alloc);

        let i: usize = 0;
        while (i < _.jobs.items.len) {
            if (!_.jobs.items[i].paused && _.jobs.items[i].next_run_sec <= now_sec) {
                due_indices.append(alloc, i) catch return SchedulerError.OutOfMemory;
            }
            i += 1;
        }

        if (due_indices.items.len == 0) {
            return &.{};
        }

        // 2. Deterministic insertion sort by (next_run_sec, tenant_id, job_id)
        let s: usize = 1;
        while (s < due_indices.items.len) {
            const key = due_indices.items[s];
            let k: usize = s;
            while (k > 0 && _.jobComesBefore(key, due_indices.items[k - 1])) {
                due_indices.items[k] = due_indices.items[k - 1];
                k -= 1;
            }
            due_indices.items[k] = key;
            s += 1;
        }

        const take_n: usize = if (due_indices.items.len < max_batch) due_indices.items.len else max_batch;

        // 3. Build DueTrigger list before mutating job state (atomic on OOM)
        let out: std.ArrayListUnmanaged(DueTrigger) = .empty;
        errdefer {
            let oi: usize = 0;
            while (oi < out.items.len) {
                if (out.items[oi].job_id.len > 0) alloc.free(out.items[oi].job_id);
                if (out.items[oi].tenant_id.len > 0) alloc.free(out.items[oi].tenant_id);
                if (out.items[oi].actor_key.len > 0) alloc.free(out.items[oi].actor_key);
                if (out.items[oi].payload.len > 0) alloc.free(out.items[oi].payload);
                oi += 1;
            }
            out.deinit(alloc);
        }

        let t: usize = 0;
        while (t < take_n) {
            const job = _.jobs.items[due_indices.items[t]];
            const trig_jid = dupeOrEmpty(alloc, job.job_id)?;
            errdefer if (trig_jid.len > 0) alloc.free(trig_jid);
            const trig_tid = dupeOrEmpty(alloc, job.tenant_id)?;
            errdefer if (trig_tid.len > 0) alloc.free(trig_tid);
            const trig_actor = dupeOrEmpty(alloc, job.actor_key)?;
            errdefer if (trig_actor.len > 0) alloc.free(trig_actor);
            const trig_payload = dupeOrEmpty(alloc, job.payload)?;
            errdefer if (trig_payload.len > 0) alloc.free(trig_payload);

            out.append(alloc, DueTrigger {
                job_id: trig_jid,
                tenant_id: trig_tid,
                actor_key: trig_actor,
                kind: job.kind,
                scheduled_sec: job.next_run_sec,
                run_count: job.run_count + 1,
                payload: trig_payload,
            }) catch return SchedulerError.OutOfMemory;
            t += 1;
        }

        const result = out.toOwnedSlice(alloc) catch return SchedulerError.OutOfMemory;

        // 4. Advance fired jobs infallibly
        let u: usize = 0;
        while (u < take_n) {
            let job = &_.jobs.items[due_indices.items[u]];
            job.run_count += 1;
            job.last_run_sec = now_sec;

            switch (job.kind) {
                .OneShot => {
                    job.paused = true;
                },
                .Interval => {
                    const jitter = computeJitterSec(job.tenant_id, job.job_id, job.run_count, job.jitter_max_sec);
                    if (job.coalesce_missed) {
                        // Skip all missed intervals without storming; next run is strictly > now_sec
                        job.next_run_sec = now_sec + job.interval_sec + jitter;
                    } else {
                        job.next_run_sec = job.next_run_sec + job.interval_sec + jitter;
                    }
                },
                .Cron => {
                    const jitter = computeJitterSec(job.tenant_id, job.job_id, job.run_count, job.jitter_max_sec);
                    const anchor: i64 = if (job.coalesce_missed) now_sec else job.next_run_sec;
                    const maybe_next: i64? = job.cron_expr.nextFireAfter(anchor) catch null;
                    if (base_next := maybe_next) {
                        job.next_run_sec = base_next + jitter;
                    } else {
                        job.paused = true;
                    }
                },
            }
            u += 1;
        }

        return result;
    }

    // ========================================================================
    // 5. Zstd-Compressed Hibernation Checkpoint (`exportCheckpoint` / `importCheckpoint`)
    // ========================================================================

    /// Returns the exact uncompressed binary frame size in bytes for all stored jobs.
    pub fn rawCheckpointSize(): usize {
        // Header: 4B magic + 4B job_count
        let total: usize = 8;
        // Fixed per-job header: 1+1+4+8+8+8+8 + (8+4+4+2+1) + 4*4 = 73 bytes
        let i: usize = 0;
        while (i < _.jobs.items.len) {
            const job = _.jobs.items[i];
            total += 73 + job.tenant_id.len + job.job_id.len + job.actor_key.len + job.payload.len;
            i += 1;
        }
        return total;
    }

    /// Serializes all jobs to a compact binary frame and compresses with Zstd (level 3) via `cap:pack`.
    /// Caller owns returned slice and must free it with `alloc.free(...)`.
    pub fn exportCheckpoint(alloc: std.mem.Allocator): []u8! {
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(alloc);

        raw.ensureTotalCapacity(alloc, _.rawCheckpointSize()) catch return SchedulerError.OutOfMemory;
        raw.appendSlice(alloc, CHECKPOINT_MAGIC) catch return SchedulerError.OutOfMemory;
        writeU32Le(&raw, alloc, _.jobs.items.len as u32)?;

        let i: usize = 0;
        while (i < _.jobs.items.len) {
            const job = _.jobs.items[i];
            raw.append(alloc, @intFromEnum(job.kind)) catch return SchedulerError.OutOfMemory;
            const flags: u8 = (if (job.coalesce_missed) 1 as u8 else 0 as u8) |
                (if (job.paused) 2 as u8 else 0 as u8);
            raw.append(alloc, flags) catch return SchedulerError.OutOfMemory;
            writeU32Le(&raw, alloc, job.jitter_max_sec)?;
            writeI64Le(&raw, alloc, job.interval_sec)?;
            writeI64Le(&raw, alloc, job.next_run_sec)?;
            writeU64Le(&raw, alloc, job.run_count)?;
            writeI64Le(&raw, alloc, job.last_run_sec)?;

            // Compiled 5-field CronExpr bitmasks
            writeU64Le(&raw, alloc, job.cron_expr.minutes)?;
            writeU32Le(&raw, alloc, job.cron_expr.hours)?;
            writeU32Le(&raw, alloc, job.cron_expr.dom)?;
            writeU16Le(&raw, alloc, job.cron_expr.month)?;
            raw.append(alloc, job.cron_expr.dow) catch return SchedulerError.OutOfMemory;

            // Length-prefixed strings
            writeU32Le(&raw, alloc, job.tenant_id.len as u32)?;
            raw.appendSlice(alloc, job.tenant_id) catch return SchedulerError.OutOfMemory;
            writeU32Le(&raw, alloc, job.job_id.len as u32)?;
            raw.appendSlice(alloc, job.job_id) catch return SchedulerError.OutOfMemory;
            writeU32Le(&raw, alloc, job.actor_key.len as u32)?;
            raw.appendSlice(alloc, job.actor_key) catch return SchedulerError.OutOfMemory;
            writeU32Le(&raw, alloc, job.payload.len as u32)?;
            raw.appendSlice(alloc, job.payload) catch return SchedulerError.OutOfMemory;
            i += 1;
        }

        const compressed = zstdCompressWithLevel(alloc, raw.items, _.zstd_level, true) catch {
            return SchedulerError.CompressionFailed;
        };
        return compressed;
    }

    /// Decompresses and restores a Zstd hibernation checkpoint, replacing current jobs atomically.
    /// Returns the number of restored jobs.
    pub fn importCheckpoint(*_, compressed: []const u8): usize! {
        const raw = zstdDecompress(_.alloc, compressed, DEFAULT_MAX_CHECKPOINT_BYTES) catch {
            return SchedulerError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len < 8 || !std.mem.eql(u8, raw[0..4], CHECKPOINT_MAGIC)) {
            return SchedulerError.InvalidCheckpoint;
        }

        let pos: usize = 4;
        const count = readU32Le(raw, &pos)? as usize;

        let restored: std.ArrayListUnmanaged(ScheduleJob) = .empty;
        errdefer {
            let ri: usize = 0;
            while (ri < restored.items.len) {
                restored.items[ri].deinit(_.alloc);
                ri += 1;
            }
            restored.deinit(_.alloc);
        }

        let i: usize = 0;
        while (i < count) {
            if (pos + 2 > raw.len) return SchedulerError.InvalidCheckpoint;
            const kind = JobKind.fromU8(raw[pos])?;
            const flags = raw[pos + 1];
            pos += 2;

            const jitter_max_sec = readU32Le(raw, &pos)?;
            const interval_sec = readI64Le(raw, &pos)?;
            const next_run_sec = readI64Le(raw, &pos)?;
            const run_count = readU64Le(raw, &pos)?;
            const last_run_sec = readI64Le(raw, &pos)?;

            const cron_minutes = readU64Le(raw, &pos)?;
            const cron_hours = readU32Le(raw, &pos)?;
            const cron_dom = readU32Le(raw, &pos)?;
            const cron_month = readU16Le(raw, &pos)?;
            if (pos + 1 > raw.len) return SchedulerError.InvalidCheckpoint;
            const cron_dow = raw[pos];
            pos += 1;

            const tid_slice = readLenSlice(raw, &pos)?;
            const jid_slice = readLenSlice(raw, &pos)?;
            const actor_slice = readLenSlice(raw, &pos)?;
            const payload_slice = readLenSlice(raw, &pos)?;

            if (tid_slice.len == 0 || jid_slice.len == 0) {
                return SchedulerError.InvalidCheckpoint;
            }

            const owned_tid = dupeOrEmpty(_.alloc, tid_slice)?;
            errdefer if (owned_tid.len > 0) _.alloc.free(owned_tid);
            const owned_jid = dupeOrEmpty(_.alloc, jid_slice)?;
            errdefer if (owned_jid.len > 0) _.alloc.free(owned_jid);
            const owned_actor = dupeOrEmpty(_.alloc, actor_slice)?;
            errdefer if (owned_actor.len > 0) _.alloc.free(owned_actor);
            const owned_payload = dupeOrEmpty(_.alloc, payload_slice)?;
            errdefer if (owned_payload.len > 0) _.alloc.free(owned_payload);

            restored.append(_.alloc, ScheduleJob {
                job_id: owned_jid,
                tenant_id: owned_tid,
                actor_key: owned_actor,
                kind: kind,
                cron_expr: CronExpr {
                    minutes: cron_minutes,
                    hours: cron_hours,
                    dom: cron_dom,
                    month: cron_month,
                    dow: cron_dow,
                },
                interval_sec: interval_sec,
                next_run_sec: next_run_sec,
                jitter_max_sec: jitter_max_sec,
                coalesce_missed: (flags & 1) != 0,
                paused: (flags & 2) != 0,
                payload: owned_payload,
                run_count: run_count,
                last_run_sec: last_run_sec,
            }) catch return SchedulerError.OutOfMemory;
            i += 1;
        }

        if (pos != raw.len) {
            return SchedulerError.InvalidCheckpoint;
        }

        // Replace existing jobs atomically
        let old_i: usize = 0;
        while (old_i < _.jobs.items.len) {
            _.jobs.items[old_i].deinit(_.alloc);
            old_i += 1;
        }
        _.jobs.deinit(_.alloc);
        _.jobs = restored;

        return count;
    }
}
