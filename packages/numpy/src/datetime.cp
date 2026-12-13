// packages/numpy/src/datetime.cp — NumPy Datetime64, Timedelta64, FixedString & FixedUnicode (datetime.rs + strings.rs)

const std = @import("std");
import { NpyDatetimeUnit, NpyDatetimeStruct } from "./npyffi.cp";

pub const NAT_VALUE: i64 = -9223372036854775808;

pub enum TimeUnit: u8 {
    Years = 0,
    Months = 1,
    Weeks = 2,
    Days = 3,
    Hours = 4,
    Minutes = 5,
    Seconds = 6,
    Milliseconds = 7,
    Microseconds = 8,
    Nanoseconds = 9,
    Picoseconds = 10,
    Femtoseconds = 11,
    Attoseconds = 12,
    Generic = 13,
}

pub fn timeUnitToNpy(u: TimeUnit): NpyDatetimeUnit {
    switch (u) {
        TimeUnit.Years => return NpyDatetimeUnit.FrY,
        TimeUnit.Months => return NpyDatetimeUnit.FrM,
        TimeUnit.Weeks => return NpyDatetimeUnit.FrW,
        TimeUnit.Days => return NpyDatetimeUnit.FrD,
        TimeUnit.Hours => return NpyDatetimeUnit.FrH,
        TimeUnit.Minutes => return NpyDatetimeUnit.FrMin,
        TimeUnit.Seconds => return NpyDatetimeUnit.FrS,
        TimeUnit.Milliseconds => return NpyDatetimeUnit.FrMs,
        TimeUnit.Microseconds => return NpyDatetimeUnit.FrUs,
        TimeUnit.Nanoseconds => return NpyDatetimeUnit.FrNs,
        TimeUnit.Picoseconds => return NpyDatetimeUnit.FrPs,
        TimeUnit.Femtoseconds => return NpyDatetimeUnit.FrFs,
        TimeUnit.Attoseconds => return NpyDatetimeUnit.FrAs,
        TimeUnit.Generic => return NpyDatetimeUnit.FrGeneric,
    }
}

pub fn timeUnitStr(u: TimeUnit): []const u8 {
    switch (u) {
        TimeUnit.Years => return "Y",
        TimeUnit.Months => return "M",
        TimeUnit.Weeks => return "W",
        TimeUnit.Days => return "D",
        TimeUnit.Hours => return "h",
        TimeUnit.Minutes => return "m",
        TimeUnit.Seconds => return "s",
        TimeUnit.Milliseconds => return "ms",
        TimeUnit.Microseconds => return "us",
        TimeUnit.Nanoseconds => return "ns",
        TimeUnit.Picoseconds => return "ps",
        TimeUnit.Femtoseconds => return "fs",
        TimeUnit.Attoseconds => return "as",
        TimeUnit.Generic => return "generic",
    }
}

pub fn timeUnitNanos(u: TimeUnit): (i64)? {
    switch (u) {
        TimeUnit.Weeks => return 7 * 86400 * 1000000000,
        TimeUnit.Days => return 86400 * 1000000000,
        TimeUnit.Hours => return 3600 * 1000000000,
        TimeUnit.Minutes => return 60 * 1000000000,
        TimeUnit.Seconds => return 1000000000,
        TimeUnit.Milliseconds => return 1000000,
        TimeUnit.Microseconds => return 1000,
        TimeUnit.Nanoseconds => return 1,
        else => return null,
    }
}

pub fn isLeapYear(year: i64): bool {
    return (@mod(year, 4) == 0 && @mod(year, 100) != 0) || @mod(year, 400) == 0;
}

pub fn daysInMonth(year: i64, month: i32): i32 {
    switch (month) {
        1, 3, 5, 7, 8, 10, 12 => return 31,
        4, 6, 9, 11 => return 30,
        2 => return if (isLeapYear(year)) 29 else 28,
        else => return 0,
    }
}

// Howard Hinnant civil-from-days / days-from-civil algorithm
pub fn daysFromCivil(year_in: i64, month: i32, day: i32): i64 {
    const y: i64 = if (month <= 2) year_in - 1 else year_in;
    const era: i64 = @divFloor(y, 400);
    const yoe: i64 = y - era * 400;
    const m: i64 = @as(i64, month);
    const d: i64 = @as(i64, day);
    const doy: i64 = @divTrunc(153 * (m + (if (m > 2) @as(i64, -3) else @as(i64, 9))) + 2, 5) + d - 1;
    const doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

pub fn civilFromDays(z_in: i64): NpyDatetimeStruct {
    const z: i64 = z_in + 719468;
    const era: i64 = @divFloor(z, 146097);
    const doe: i64 = z - era * 146097;
    const yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
    const y: i64 = yoe + era * 400;
    const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
    const mp: i64 = @divTrunc(5 * doy + 2, 153);
    const d: i32 = @intCast(doy - @divTrunc(153 * mp + 2, 5) + 1);
    const m: i32 = @intCast(mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9)));
    const year: i64 = if (m <= 2) y + 1 else y;
    return NpyDatetimeStruct.init(year, m, d, 0, 0, 0);
}

pub struct Timedelta64 {
    pub value: i64;
    pub unit: TimeUnit;

    pub static fn init(value: i64, unit: TimeUnit): Timedelta64 {
        return Timedelta64 { value: value, unit: unit };
    }

    pub static fn nat(unit: TimeUnit): Timedelta64 {
        return Timedelta64 { value: NAT_VALUE, unit: unit };
    }

    pub static fn fromSeconds(secs: i64): Timedelta64 {
        return Timedelta64 { value: secs, unit: TimeUnit.Seconds };
    }

    pub static fn fromMillis(ms: i64): Timedelta64 {
        return Timedelta64 { value: ms, unit: TimeUnit.Milliseconds };
    }

    pub static fn fromMicros(us: i64): Timedelta64 {
        return Timedelta64 { value: us, unit: TimeUnit.Microseconds };
    }

    pub static fn fromNanos(ns: i64): Timedelta64 {
        return Timedelta64 { value: ns, unit: TimeUnit.Nanoseconds };
    }

    pub fn isNat(): bool {
        return _.value == NAT_VALUE;
    }

    pub fn toUnit(target: TimeUnit): (Timedelta64)? {
        if (_.isNat()) { return Timedelta64.nat(target); }
        if (_.unit == target) { return _; }
        if (src_ns := timeUnitNanos(_.unit)) {
            if (dst_ns := timeUnitNanos(target)) {
                if (src_ns >= dst_ns) {
                    const factor = @divExact(src_ns, dst_ns);
                    return Timedelta64.init(_.value * factor, target);
                } else {
                    const factor = @divExact(dst_ns, src_ns);
                    return Timedelta64.init(@divTrunc(_.value, factor), target);
                }
            }
        }
        return null;
    }

    pub fn add(other: Timedelta64): (Timedelta64)? {
        if (_.isNat() || other.isNat()) { return Timedelta64.nat(_.unit); }
        if (_.unit == other.unit) {
            return Timedelta64.init(_.value + other.value, _.unit);
        }
        if (converted := other.toUnit(_.unit)) {
            return Timedelta64.init(_.value + converted.value, _.unit);
        }
        return null;
    }

    pub fn sub(other: Timedelta64): (Timedelta64)? {
        if (_.isNat() || other.isNat()) { return Timedelta64.nat(_.unit); }
        if (_.unit == other.unit) {
            return Timedelta64.init(_.value - other.value, _.unit);
        }
        if (converted := other.toUnit(_.unit)) {
            return Timedelta64.init(_.value - converted.value, _.unit);
        }
        return null;
    }

    pub fn neg(): Timedelta64 {
        if (_.isNat()) { return _; }
        return Timedelta64.init(-_.value, _.unit);
    }

    pub fn scale(factor: i64): Timedelta64 {
        if (_.isNat()) { return _; }
        return Timedelta64.init(_.value * factor, _.unit);
    }

    pub fn equals(other: Timedelta64): bool {
        if (_.isNat() || other.isNat()) { return false; }
        if (_.unit == other.unit) { return _.value == other.value; }
        if (converted := other.toUnit(_.unit)) {
            return _.value == converted.value;
        }
        return false;
    }
}

pub struct Datetime64 {
    pub value: i64;
    pub unit: TimeUnit;

    pub static fn init(value: i64, unit: TimeUnit): Datetime64 {
        return Datetime64 { value: value, unit: unit };
    }

    pub static fn nat(unit: TimeUnit): Datetime64 {
        return Datetime64 { value: NAT_VALUE, unit: unit };
    }

    pub static fn fromYmd(year: i64, month: i32, day: i32): Datetime64 {
        return Datetime64 { value: daysFromCivil(year, month, day), unit: TimeUnit.Days };
    }

    pub static fn fromYmdHms(year: i64, month: i32, day: i32, hour: i32, min: i32, sec: i32): Datetime64 {
        const d = daysFromCivil(year, month, day);
        const total_sec = d * 86400 + @as(i64, hour) * 3600 + @as(i64, min) * 60 + @as(i64, sec);
        return Datetime64 { value: total_sec, unit: TimeUnit.Seconds };
    }

    pub fn isNat(): bool {
        return _.value == NAT_VALUE;
    }

    pub fn toUnit(target: TimeUnit): (Datetime64)? {
        if (_.isNat()) { return Datetime64.nat(target); }
        if (_.unit == target) { return _; }
        if (src_ns := timeUnitNanos(_.unit)) {
            if (dst_ns := timeUnitNanos(target)) {
                if (src_ns >= dst_ns) {
                    const factor = @divExact(src_ns, dst_ns);
                    return Datetime64.init(_.value * factor, target);
                } else {
                    const factor = @divExact(dst_ns, src_ns);
                    return Datetime64.init(@divFloor(_.value, factor), target);
                }
            }
        }
        return null;
    }

    pub fn toCalendar(): (NpyDatetimeStruct)? {
        if (_.isNat()) { return null; }
        if (sec_dt := _.toUnit(TimeUnit.Seconds)) {
            const days = @divFloor(sec_dt.value, 86400);
            const rem = @mod(sec_dt.value, 86400);
            let cal = civilFromDays(days);
            cal.hour = @intCast(@divTrunc(rem, 3600));
            const rem_h = @mod(rem, 3600);
            cal.min = @intCast(@divTrunc(rem_h, 60));
            cal.sec = @intCast(@mod(rem_h, 60));
            return cal;
        }
        return null;
    }

    pub fn addDelta(delta: Timedelta64): (Datetime64)? {
        if (_.isNat() || delta.isNat()) { return Datetime64.nat(_.unit); }
        if (conv := delta.toUnit(_.unit)) {
            return Datetime64.init(_.value + conv.value, _.unit);
        }
        return null;
    }

    pub fn diff(other: Datetime64): (Timedelta64)? {
        if (_.isNat() || other.isNat()) { return Timedelta64.nat(_.unit); }
        if (conv := other.toUnit(_.unit)) {
            return Timedelta64.init(_.value - conv.value, _.unit);
        }
        return null;
    }

    pub fn equals(other: Datetime64): bool {
        if (_.isNat() || other.isNat()) { return false; }
        if (_.unit == other.unit) { return _.value == other.value; }
        if (conv := other.toUnit(_.unit)) {
            return _.value == conv.value;
        }
        return false;
    }
}

// Fixed-width ASCII/Byte String (PyFixedString<N>)
pub const FIXED_STR_CAP: usize = 64;

pub struct FixedString {
    pub buf: [FIXED_STR_CAP]u8;
    pub capacity: usize;

    pub static fn init(cap_in: usize): FixedString {
        const cap = if (cap_in > FIXED_STR_CAP) FIXED_STR_CAP else cap_in;
        return FixedString {
            buf: std.mem.zeroes([FIXED_STR_CAP]u8),
            capacity: cap,
        };
    }

    pub static fn fromSlice(s: []const u8, cap_in: usize): FixedString {
        let fs = FixedString.init(cap_in);
        const n = if (s.len < fs.capacity) s.len else fs.capacity;
        let i: usize = 0;
        while (i < n) {
            fs.buf[i] = s[i];
            i = i + 1;
        }
        return fs;
    }

    pub fn trimmedLen(): usize {
        let n = _.capacity;
        while (n > 0 && _.buf[n - 1] == 0) {
            n = n - 1;
        }
        return n;
    }

    pub fn asBytes(): []const u8 {
        return _.buf[0.._.trimmedLen()];
    }

    pub fn equals(other: FixedString): bool {
        return std.mem.eql(u8, _.asBytes(), other.asBytes());
    }
}

// Fixed-width UTF-32 Unicode String (PyFixedUnicode<N>)
pub const FIXED_UNI_CAP: usize = 64;

pub struct FixedUnicode {
    pub codepoints: [FIXED_UNI_CAP]u32;
    pub capacity: usize;

    pub static fn init(cap_in: usize): FixedUnicode {
        const cap = if (cap_in > FIXED_UNI_CAP) FIXED_UNI_CAP else cap_in;
        return FixedUnicode {
            codepoints: std.mem.zeroes([FIXED_UNI_CAP]u32),
            capacity: cap,
        };
    }

    pub static fn fromUtf8(s: []const u8, cap_in: usize): FixedUnicode {
        let fu = FixedUnicode.init(cap_in);
        let pos: usize = 0;
        let out_idx: usize = 0;
        while (pos < s.len && out_idx < fu.capacity) {
            const b0 = s[pos];
            if (b0 < 0x80) {
                fu.codepoints[out_idx] = @as(u32, b0);
                pos = pos + 1;
            } else if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.len) {
                fu.codepoints[out_idx] = ((@as(u32, b0 & 0x1F)) << 6) | @as(u32, s[pos + 1] & 0x3F);
                pos = pos + 2;
            } else if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.len) {
                fu.codepoints[out_idx] = ((@as(u32, b0 & 0x0F)) << 12)
                    | ((@as(u32, s[pos + 1] & 0x3F)) << 6)
                    | @as(u32, s[pos + 2] & 0x3F);
                pos = pos + 3;
            } else if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.len) {
                fu.codepoints[out_idx] = ((@as(u32, b0 & 0x07)) << 18)
                    | ((@as(u32, s[pos + 1] & 0x3F)) << 12)
                    | ((@as(u32, s[pos + 2] & 0x3F)) << 6)
                    | @as(u32, s[pos + 3] & 0x3F);
                pos = pos + 4;
            } else {
                fu.codepoints[out_idx] = 0xFFFD;
                pos = pos + 1;
            }
            out_idx = out_idx + 1;
        }
        return fu;
    }

    pub fn trimmedLen(): usize {
        let n = _.capacity;
        while (n > 0 && _.codepoints[n - 1] == 0) {
            n = n - 1;
        }
        return n;
    }

    pub fn toUtf8(out_buf: []u8): []const u8 {
        const n = _.trimmedLen();
        let w: usize = 0;
        let i: usize = 0;
        while (i < n) {
            const cp = _.codepoints[i];
            if (cp < 0x80) {
                if (w + 1 > out_buf.len) { break; }
                out_buf[w] = @intCast(cp);
                w = w + 1;
            } else if (cp < 0x800) {
                if (w + 2 > out_buf.len) { break; }
                out_buf[w] = @intCast(0xC0 | (cp >> 6));
                out_buf[w + 1] = @intCast(0x80 | (cp & 0x3F));
                w = w + 2;
            } else if (cp < 0x10000) {
                if (w + 3 > out_buf.len) { break; }
                out_buf[w] = @intCast(0xE0 | (cp >> 12));
                out_buf[w + 1] = @intCast(0x80 | ((cp >> 6) & 0x3F));
                out_buf[w + 2] = @intCast(0x80 | (cp & 0x3F));
                w = w + 3;
            } else {
                if (w + 4 > out_buf.len) { break; }
                out_buf[w] = @intCast(0xF0 | (cp >> 18));
                out_buf[w + 1] = @intCast(0x80 | ((cp >> 12) & 0x3F));
                out_buf[w + 2] = @intCast(0x80 | ((cp >> 6) & 0x3F));
                out_buf[w + 3] = @intCast(0x80 | (cp & 0x3F));
                w = w + 4;
            }
            i = i + 1;
        }
        return out_buf[0..w];
    }

    pub fn equals(other: FixedUnicode): bool {
        const la = _.trimmedLen();
        const lb = other.trimmedLen();
        if (la != lb) { return false; }
        let i: usize = 0;
        while (i < la) {
            if (_.codepoints[i] != other.codepoints[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}
