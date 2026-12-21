const std = @import("std");
import { DateError, DateErrorKind, ZonedDateTime } from "./civil.cp";

pub type SecondsSinceUnixEpoch = i64;
pub type OffsetInSeconds = i32;
pub const TIME_BUF_CAPACITY: usize = 26;

pub struct CustomFormat {
    pub pattern: []const u8,
    pub static fn new(pattern: []const u8): CustomFormat { return CustomFormat { pattern: pattern }; }
}

pub enum Format { Custom(CustomFormat), Unix, Raw }

pub const SHORT: CustomFormat = CustomFormat { pattern: "%Y-%m-%d" };
pub const RFC2822: CustomFormat = CustomFormat { pattern: "%a, %d %b %Y %H:%M:%S %z" };
pub const GIT_RFC2822: CustomFormat = CustomFormat { pattern: "%a, %-d %b %Y %H:%M:%S %z" };
pub const ISO8601: CustomFormat = CustomFormat { pattern: "%Y-%m-%d %H:%M:%S %z" };
pub const ISO8601_STRICT: CustomFormat = CustomFormat { pattern: "%Y-%m-%dT%H:%M:%S%:z" };
pub const UNIX: Format = Format.Unix;
pub const RAW: Format = Format.Raw;
pub const GITOXIDE: CustomFormat = CustomFormat { pattern: "%a %b %d %Y %H:%M:%S %z" };
pub const DEFAULT: CustomFormat = CustomFormat { pattern: "%a %b %-d %H:%M:%S %Y %z" };

pub struct TimeBuf {
    pub end_idx: usize,
    pub buf: [TIME_BUF_CAPACITY]u8,

    pub static fn init(): TimeBuf { return TimeBuf { end_idx: 0, buf: std.mem.zeroes([TIME_BUF_CAPACITY]u8) }; }
    pub fn asStr(): []const u8 { return _.buf[0.._.end_idx]; }
    pub fn clear(*_) { _.end_idx = 0; }
    pub fn appendBytes(*_, bytes: []const u8): bool {
        if (_.end_idx + bytes.len > TIME_BUF_CAPACITY) return false;
        @memcpy(_.buf[_.end_idx .. _.end_idx + bytes.len], bytes);
        _.end_idx += bytes.len;
        return true;
    }
}

pub struct Time {
    pub seconds: SecondsSinceUnixEpoch,
    pub offset: OffsetInSeconds,

    pub const MAX: Time = Time { seconds: std.math.maxInt(i64), offset: 99 * 60 * 60 + 59 * 60 + 59 };
    pub const MIN: Time = Time { seconds: std.math.minInt(i64), offset: -(99 * 60 * 60 + 59 * 60 + 59) };

    pub static fn default(): Time { return Time { seconds: 0, offset: 0 }; }
    pub static fn new(seconds: SecondsSinceUnixEpoch, offset: OffsetInSeconds): Time { return Time { seconds: seconds, offset: offset }; }
    pub static fn nowUtc(): Time {
        let ts: std.c.timespec = undefined;
        const ts_ptr: *std.c.timespec = unsafe { @ptrCast(&ts) };
        if (std.c.clock_gettime(std.c.CLOCK.REALTIME, ts_ptr) != 0) return Time { seconds: 0, offset: 0 };
        return Time { seconds: @as(i64, @intCast(ts.sec)), offset: 0 };
    }
    pub static fn nowLocal(): Time? { return Time.nowLocalOrUtc(); }
    pub static fn nowLocalOrUtc(): Time { return Time.nowUtc(); }
    pub fn isSet(): bool { return _.seconds != 0 || _.offset != 0; }
    pub fn eql(other: Time): bool { return _.seconds == other.seconds && _.offset == other.offset; }
    pub fn order(other: Time): std.math.Order {
        const s_ord = std.math.order(_.seconds, other.seconds);
        return if (s_ord != .eq) s_ord else std.math.order(_.offset, other.offset);
    }
    pub fn size(): usize {
        return countPositiveDigits(@as(u64, @intCast(@abs(_.seconds)))) + (if (_.seconds < 0) @as(usize, 1) else @as(usize, 0)) + 6;
    }
    pub fn toStr(buf: *TimeBuf): []const u8 {
        buf.clear();
        let tmp: [32]u8 = undefined;
        * = buf.appendBytes(_.writeToSlice(&tmp) ?? "");
        return buf.asStr();
    }
    pub fn writeToSlice(out: []u8): ([]const u8)? {
        const abs_off: u32 = @as(u32, @intCast(@abs(_.offset)));
        const hours = abs_off / 3600;
        const minutes = (abs_off - (hours * 3600)) / 60;
        if (hours > 99) return null;
        const sign: u8 = if (_.offset < 0) '-' else '+';
        return std.fmt.bufPrint(out, "{d} {c}{d:0>2}{d:0>2}", .{ _.seconds, sign, hours, minutes }) catch return null;
    }
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        let tmp: [32]u8 = undefined;
        const slice = _.writeToSlice(&tmp) ?? return error.OffsetTooLarge;
        try out.appendSlice(allocator, slice);
    }
    pub fn toZonedDateTime(): ZonedDateTime? { return ZonedDateTime.fromTimestampAndOffset(_.seconds, _.offset); }
    pub fn format(allocator: std.mem.Allocator, fmt: Format): ![]u8 {
        switch (fmt) {
            .Custom(cf) => {
                const zdt = _.toZonedDateTime() ?? return error.InvalidTime;
                return zdt.strftime(allocator, cf.pattern);
            },
            .Unix => return std.fmt.allocPrint(allocator, "{d}", .{_.seconds}),
            .Raw => {
                let tmp: [32]u8 = undefined;
                const slice = _.writeToSlice(&tmp) ?? return error.OffsetTooLarge;
                return unsafe { allocator.dupe(u8, slice) };
            },
        }
    }
    pub fn formatCustom(allocator: std.mem.Allocator, cf: CustomFormat): ![]u8 { return _.format(allocator, Format.Custom(cf)); }
    pub fn formatOrUnix(allocator: std.mem.Allocator, fmt: Format): ![]u8 {
        return _.format(allocator, fmt) catch return std.fmt.allocPrint(allocator, "{d}", .{_.seconds});
    }
}

pub fn countPositiveDigits(n: u64): usize {
    const pow10: [20]u64 = [
        1, 10, 100, 1_000, 10_000, 100_000, 1_000_000, 10_000_000, 100_000_000, 1_000_000_000,
        10_000_000_000, 100_000_000_000, 1_000_000_000_000, 10_000_000_000_000, 100_000_000_000_000,
        1_000_000_000_000_000, 10_000_000_000_000_000, 100_000_000_000_000_000, 1_000_000_000_000_000_000, 10_000_000_000_000_000_000,
    ];
    let digits: usize = 1;
    while (digits < 20 && n >= pow10[digits]) digits += 1;
    return digits;
}
