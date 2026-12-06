// packages/gix-date/src/time.cp
// 1:1 port of gix-date@0.19.0 `time/` (mod.rs, format.rs, init.rs, write.rs) and `TimeBuf`.

const std = @import("std");
import {
    DateError,
    DateErrorKind,
    ZonedDateTime,
} from "./civil.cp";

/// The number of seconds since unix epoch.
///
/// Note that negative dates represent times before the unix epoch.
pub type SecondsSinceUnixEpoch = i64;

/// Time offset in seconds.
pub type OffsetInSeconds = i32;

/// Maximum serialized byte length of `Time::MIN` (`-9223372036854775808 -9959`).
pub const TIME_BUF_CAPACITY: usize = 26;

/// A custom format for printing and parsing time.
pub struct CustomFormat {
    pub pattern: []const u8,

    /// Create a new custom `format` suitable for use with `strftime`.
    pub static fn new(pattern: []const u8): CustomFormat {
        return CustomFormat { pattern: pattern };
    }
}

/// Various ways to describe a time format.
pub enum Format {
    /// A custom format limited to what's in the `format` constants.
    Custom(CustomFormat),
    /// The seconds since 1970, also known as unix epoch, like `1660874655`.
    Unix,
    /// The seconds since 1970, followed by the offset, like `1660874655 +0800`.
    Raw,
}

/// E.g. `2018-12-24`
pub const SHORT: CustomFormat = CustomFormat { pattern: "%Y-%m-%d" };

/// E.g. `Thu, 18 Aug 2022 12:45:06 +0800`
pub const RFC2822: CustomFormat = CustomFormat { pattern: "%a, %d %b %Y %H:%M:%S %z" };

/// E.g. `Thu, 8 Aug 2022 12:45:06 +0800`. This is output by `git log --pretty=%aD`.
pub const GIT_RFC2822: CustomFormat = CustomFormat { pattern: "%a, %-d %b %Y %H:%M:%S %z" };

/// E.g. `2022-08-17 22:04:58 +0200`
pub const ISO8601: CustomFormat = CustomFormat { pattern: "%Y-%m-%d %H:%M:%S %z" };

/// E.g. `2022-08-17T21:43:13+08:00`
pub const ISO8601_STRICT: CustomFormat = CustomFormat { pattern: "%Y-%m-%dT%H:%M:%S%:z" };

/// E.g. `123456789`
pub const UNIX: Format = Format.Unix;

/// E.g. `1660874655 +0800`
pub const RAW: Format = Format.Raw;

/// E.g. `Thu Sep 04 2022 10:45:06 -0400`, like the git `DEFAULT`, but with the year and time fields swapped.
pub const GITOXIDE: CustomFormat = CustomFormat { pattern: "%a %b %d %Y %H:%M:%S %z" };

/// E.g. `Thu Sep 4 10:45:06 2022 -0400`. This is output by `git log --pretty=%ad`.
pub const DEFAULT: CustomFormat = CustomFormat { pattern: "%a %b %-d %H:%M:%S %Y %z" };

/// A container for just enough bytes to hold the largest possible serialization of a `Time`.
pub struct TimeBuf {
    /// One past the last byte written into `buf`.
    pub end_idx: usize,
    /// Fixed storage large enough for the widest raw time serialization.
    pub buf: [TIME_BUF_CAPACITY]u8,

    pub static fn init(): TimeBuf {
        return TimeBuf {
            end_idx: 0,
            buf: std.mem.zeroes([TIME_BUF_CAPACITY]u8),
        };
    }

    /// Represent this instance as standard string, serialized in a format compatible with
    /// signature fields in Git commits, also known as anything parseable as raw format.
    pub fn asStr(): []const u8 {
        return _.buf[0.._.end_idx];
    }

    /// Clear the previous content.
    pub fn clear(*_) {
        _.end_idx = 0;
    }

    /// Append bytes into the fixed-capacity buffer.
    pub fn appendBytes(*_, bytes: []const u8): bool {
        if (_.end_idx + bytes.len > TIME_BUF_CAPACITY) {
            return false;
        }
        @memcpy(_.buf[_.end_idx .. _.end_idx + bytes.len], bytes);
        _.end_idx += bytes.len;
        return true;
    }
}

/// A timestamp with timezone.
pub struct Time {
    /// The seconds that have passed since UNIX epoch. This makes it UTC, or `<seconds>+0000`.
    pub seconds: SecondsSinceUnixEpoch,
    /// The time's offset in seconds, which may be negative to match the sign.
    pub offset: OffsetInSeconds,

    /// The numerically largest possible time instance.
    pub const MAX: Time = Time {
        seconds: std.math.maxInt(i64),
        offset: 99 * 60 * 60 + 59 * 60 + 59,
    };

    /// The numerically smallest possible time instance.
    pub const MIN: Time = Time {
        seconds: std.math.minInt(i64),
        offset: -(99 * 60 * 60 + 59 * 60 + 59),
    };

    /// Create a default (zero) instance.
    pub static fn default(): Time {
        return Time { seconds: 0, offset: 0 };
    }

    /// Create a new instance from seconds and offset.
    pub static fn new(seconds: SecondsSinceUnixEpoch, offset: OffsetInSeconds): Time {
        return Time { seconds: seconds, offset: offset };
    }

    /// Return the current time without figuring out a timezone offset.
    pub static fn nowUtc(): Time {
        let ts: std.c.timespec = undefined;
        const ts_ptr: *std.c.timespec = unsafe { @ptrCast(&ts) };
        if (std.c.clock_gettime(std.c.CLOCK.REALTIME, ts_ptr) != 0) {
            return Time { seconds: 0, offset: 0 };
        }
        return Time {
            seconds: @as(i64, @intCast(ts.sec)),
            offset: 0,
        };
    }

    /// Return the current local time, or `null` if the local time wasn't available.
    pub static fn nowLocal(): Time? {
        return Time.nowLocalOrUtc();
    }

    /// Return the current local time, or the one at UTC if the local time wasn't available.
    pub static fn nowLocalOrUtc(): Time {
        return Time.nowUtc();
    }

    /// Return true if this time has been initialized to anything non-default, i.e. 0.
    pub fn isSet(): bool {
        return _.seconds != 0 || _.offset != 0;
    }

    /// Equality comparison.
    pub fn eql(other: Time): bool {
        return _.seconds == other.seconds && _.offset == other.offset;
    }

    /// Ordering comparison matching Rust's derived `Ord` (`seconds`, then `offset`).
    pub fn order(other: Time): std.math.Order {
        const s_ord = std.math.order(_.seconds, other.seconds);
        if (s_ord != .eq) return s_ord;
        return std.math.order(_.offset, other.offset);
    }

    /// Computes the number of bytes necessary to write it using `Time.writeTo`.
    pub fn size(): usize {
        const is_negative: usize = if (_.seconds < 0) 1 else 0;
        const abs_sec: u64 = @as(u64, @intCast(@abs(_.seconds)));
        return countPositiveDigits(abs_sec) + is_negative + 6;
    }

    /// Serialize this instance into `buf`, exactly as it would appear in the header of a Git commit,
    /// and return `buf` as `[]const u8` for easy consumption.
    pub fn toStr(buf: *TimeBuf): []const u8 {
        buf.clear();
        let tmp: [32]u8 = undefined;
        const written = _.writeToSlice(&tmp) ?? "";
        * = buf.appendBytes(written);
        return buf.asStr();
    }

    /// Serialize this instance into a caller-provided byte buffer in standard Git raw format.
    /// Returns `null` if `offset` exceeds `+-9900` or the buffer is too small.
    pub fn writeToSlice(out: []u8): ([]const u8)? {
        const seconds_per_hour: u32 = 60 * 60;
        const abs_off: u32 = @as(u32, @intCast(@abs(_.offset)));
        const hours = abs_off / seconds_per_hour;
        const minutes = (abs_off - (hours * seconds_per_hour)) / 60;

        if (hours > 99) {
            return null;
        }
        const sign: u8 = if (_.offset < 0) '-' else '+';
        const formatted = std.fmt.bufPrint(out, "{d} {c}{d:0>2}{d:0>2}", .{
            _.seconds,
            sign,
            hours,
            minutes,
        }) catch return null;
        return formatted;
    }

    /// Serialize this instance to an allocated `ArrayListUnmanaged(u8)` in Git raw header format.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        let tmp: [32]u8 = undefined;
        const slice = _.writeToSlice(&tmp) ?? return error.OffsetTooLarge;
        try out.appendSlice(allocator, slice);
    }

    /// Produce a `ZonedDateTime` for complex time computations and limitless formatting.
    pub fn toZonedDateTime(): ZonedDateTime? {
        return ZonedDateTime.fromTimestampAndOffset(_.seconds, _.offset);
    }

    /// Format this instance according to the given `fmt`.
    pub fn format(allocator: std.mem.Allocator, fmt: Format): ![]u8 {
        switch (fmt) {
            .Custom(cf) => {
                const zdt = _.toZonedDateTime() ?? return error.InvalidTime;
                return zdt.strftime(allocator, cf.pattern);
            },
            .Unix => {
                return std.fmt.allocPrint(allocator, "{d}", .{_.seconds});
            },
            .Raw => {
                let tmp: [32]u8 = undefined;
                const slice = _.writeToSlice(&tmp) ?? return error.OffsetTooLarge;
                return allocator.dupe(u8, slice);
            },
        }
    }

    /// Convenience helper to format using a `CustomFormat` directly.
    pub fn formatCustom(allocator: std.mem.Allocator, cf: CustomFormat): ![]u8 {
        return _.format(allocator, Format.Custom(cf));
    }

    /// Like `Time.format`, but on time conversion error, produce the UNIX format instead.
    pub fn formatOrUnix(allocator: std.mem.Allocator, fmt: Format): ![]u8 {
        return _.format(allocator, fmt) catch {
            return std.fmt.allocPrint(allocator, "{d}", .{_.seconds});
        };
    }
}

/// Count the number of decimal digits in a positive integer.
pub fn countPositiveDigits(n: u64): usize {
    const pow10: [20]u64 = [
        1,
        10,
        100,
        1_000,
        10_000,
        100_000,
        1_000_000,
        10_000_000,
        100_000_000,
        1_000_000_000,
        10_000_000_000,
        100_000_000_000,
        1_000_000_000_000,
        10_000_000_000_000,
        100_000_000_000_000,
        1_000_000_000_000_000,
        10_000_000_000_000_000,
        100_000_000_000_000_000,
        1_000_000_000_000_000_000,
        10_000_000_000_000_000_000,
    ];
    let digits: usize = 1;
    while (digits < 20 && n >= pow10[digits]) {
        digits += 1;
    }
    return digits;
}
