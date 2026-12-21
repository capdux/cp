// packages/asn1js/src/time.cp
// ASN.1 time types: UtcDateTime, UTCTime, GeneralizedTime, DATE, TimeOfDay, DateTime, Duration, TIME.

const std = @import("std");
import { isDigit } from "cap:ascii";
import {
    TAG_TIME,
    TAG_UTC_TIME,
    TAG_GENERALIZED_TIME,
    TAG_DATE,
    TAG_TIME_OF_DAY,
    TAG_DATE_TIME,
    TAG_DURATION,
    U8List,
    Asn1Error,
    ViewWriter,
    checkCalendarTime,
    writeZeroPadded,
} from "./common.cp";
import { ParseContext, BaseStringBlock } from "./blocks.cp";
import { Utf8String } from "./strings.cp";

pub struct UtcDateTime {
    year: i32 = 1970,
    month: u8 = 1,
    day: u8 = 1,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,
    millisecond: u16 = 0,

    static fn daysFromCivil(y_in: i32, m_in: u8, d_in: u8): i64 {
        let y: i64 = i64(y_in);
        const m: i64 = i64(m_in);
        const d: i64 = i64(d_in);
        if (m <= 2) y -= 1;
        const era: i64 = @divFloor(y, 400);
        const yoe: i64 = y - era * 400;
        const mp: i64 = m + (if (m > 2) @as(i64, -3) else @as(i64, 9));
        const doy: i64 = @divTrunc(153 * mp + 2, 5) + d - 1;
        const doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
        return era * 146097 + doe - 719468;
    }

    pub static fn fromEpochMillis(epoch_ms: i64): UtcDateTime {
        const ms_rem = @mod(epoch_ms, 1000);
        const total_secs = @divFloor(epoch_ms, 1000);
        const sec_of_day = @mod(total_secs, 86400);
        const days = @divFloor(total_secs, 86400);
        const z = days + 719468;
        const era: i64 = @divFloor(z, 146097);
        const doe: i64 = z - era * 146097;
        const yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
        const y: i64 = yoe + era * 400;
        const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
        const mp: i64 = @divTrunc(5 * doy + 2, 153);
        const d: i64 = doy - @divTrunc(153 * mp + 2, 5) + 1;
        const m: i64 = mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9));
        const final_y: i64 = y + (if (m <= 2) @as(i64, 1) else @as(i64, 0));
        return UtcDateTime{
            year: @intCast(final_y),
            month: @intCast(m),
            day: @intCast(d),
            hour: @intCast(@divTrunc(sec_of_day, 3600)),
            minute: @intCast(@divTrunc(@mod(sec_of_day, 3600), 60)),
            second: @intCast(@mod(sec_of_day, 60)),
            millisecond: @intCast(ms_rem),
        };
    }

    pub fn toEpochMillis(): i64 {
        const days = UtcDateTime.daysFromCivil(_.year, _.month, _.day);
        const secs = days * 86400 + i64(_.hour) * 3600 + i64(_.minute) * 60 + i64(_.second);
        return secs * 1000 + i64(_.millisecond);
    }

    pub fn addMinutes(delta_minutes: i64): UtcDateTime {
        return UtcDateTime.fromEpochMillis(_.toEpochMillis() + delta_minutes * 60000);
    }

    pub fn toIsoString(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z", .{
            @as(u32, @intCast(if (_.year >= 0) _.year else 0)),
            _.month, _.day, _.hour, _.minute, _.second, _.millisecond,
        });
    }
}

fn parseTwoDigits(s: []const u8, off: usize): u8? {
    if (off + 2 > s.len || !isDigit(s[off]) || !isDigit(s[off + 1])) return null;
    return (s[off] - '0') * 10 + (s[off + 1] - '0');
}

fn parseFourDigits(s: []const u8, off: usize): i32? {
    if (off + 4 > s.len) return null;
    let acc: i32 = 0;
    let i: usize = off; while (i < off + 4) : (i += 1) {
        if (!isDigit(s[i])) return null;
        acc = acc * 10 + i32(s[i] - '0');
    }
    return acc;
}

// ============================================================================
// UTCTime (UNIVERSAL 23)
// ============================================================================

pub struct UTCTime {
    inner: BaseStringBlock = BaseStringBlock.init(TAG_UTC_TIME, .UTCTime),
    year: i32 = 0,
    month: u8 = 0,
    day: u8 = 0,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,

    pub static fn initEmpty(): UTCTime { return UTCTime{}; }
    pub static fn blockName(): string { return "UTCTime"; }

    pub static fn initFromString(alloc: std.mem.Allocator, value: string): UTCTime! {
        let t = UTCTime{};
        t.fromString(value);
        try t.inner.value_hex.setValueHex(alloc, value);
        try t.inner.setValue(alloc, value);
        return t;
    }

    pub static fn initFromDate(alloc: std.mem.Allocator, dt: UtcDateTime): UTCTime! {
        let t = UTCTime{};
        t.fromDate(dt);
        const buf = try t.toBuffer(alloc);
        defer { unsafe { alloc.free(buf); } }
        try t.inner.value_hex.setValueHex(alloc, buf);
        try t.inner.setValue(alloc, buf);
        return t;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn checkYear(): void! { if (!(_.year >= 1950 && _.year <= 2049)) return Asn1Error.YearOutOfRange; }

    pub fn fromDate(*_, dt: UtcDateTime) {
        _.year = dt.year; _.month = dt.month; _.day = dt.day;
        _.hour = dt.hour; _.minute = dt.minute; _.second = dt.second;
    }

    pub fn toDate(): UtcDateTime {
        return UtcDateTime{ year: _.year, month: _.month, day: _.day, hour: _.hour, minute: _.minute, second: _.second };
    }

    pub fn fromString(*_, input_string: string) {
        if (input_string.len < 11) { _.inner.base.error_msg = "Wrong input string for conversion"; return; }
        const yy = parseTwoDigits(input_string, 0) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };
        const month = parseTwoDigits(input_string, 2) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };
        const day = parseTwoDigits(input_string, 4) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };
        const hour = parseTwoDigits(input_string, 6) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };
        const minute = parseTwoDigits(input_string, 8) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };

        let pos: usize = 10;
        let second: u8 = 0;
        if (pos + 2 <= input_string.len && isDigit(input_string[pos]) && isDigit(input_string[pos + 1])) {
            second = (input_string[pos] - '0') * 10 + (input_string[pos + 1] - '0');
            pos += 2;
        }
        if (pos >= input_string.len) { _.inner.base.error_msg = "Wrong input string for conversion"; return; }

        let offset_minutes: i64 = 0;
        let has_offset = false;
        const tz_ch = input_string[pos];
        if (tz_ch == 'Z' || tz_ch == 'z') {
            if (pos + 1 != input_string.len) { _.inner.base.error_msg = "Wrong input string for conversion"; return; }
        } else if (tz_ch == '+' || tz_ch == '-') {
            if (pos + 5 != input_string.len) { _.inner.base.error_msg = "Wrong input string for conversion"; return; }
            const off_h = parseTwoDigits(input_string, pos + 1) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };
            const off_m = parseTwoDigits(input_string, pos + 3) orelse { _.inner.base.error_msg = "Wrong input string for conversion"; return; };
            if (off_h > 23 || off_m > 59) { _.inner.base.error_msg = "Wrong input string for conversion"; return; }
            offset_minutes = (if (tz_ch == '+') @as(i64, 1) else @as(i64, -1)) * (i64(off_h) * 60 + i64(off_m));
            has_offset = true;
        } else {
            _.inner.base.error_msg = "Wrong input string for conversion";
            return;
        }

        const full_year: i32 = if (yy >= 50) 1900 + i32(yy) else 2000 + i32(yy);
        if (checkCalendarTime(full_year, month, day, hour, minute, second, false) != null) {
            _.inner.base.error_msg = "Wrong input string for conversion";
            return;
        }
        _.year = full_year; _.month = month; _.day = day;
        _.hour = hour; _.minute = minute; _.second = second;
        if (has_offset) _.fromDate(_.toDate().addMinutes(-offset_minutes));
        _.inner.base.error_msg = "";
    }

    pub fn fromBuffer(*_, input_buffer: []const u8) { _.fromString(input_buffer); }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)! {
        let out = try unsafe { alloc.alloc(u8, 13) };
        writeZeroPadded(out[0..2], @intCast(@mod(_.year, 100)), 2);
        writeZeroPadded(out[2..4], _.month, 2);
        writeZeroPadded(out[4..6], _.day, 2);
        writeZeroPadded(out[6..8], _.hour, 2);
        writeZeroPadded(out[8..10], _.minute, 2);
        writeZeroPadded(out[10..12], _.second, 2);
        out[12] = 'Z';
        return out;
    }

    pub fn toBuffer(alloc: std.mem.Allocator): ([]u8)! {
        try _.checkYear();
        return _.toString(alloc);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        _.inner.base.error_msg = "";
        const eff_len: isize = if (_.inner.len_block.is_indefinite_form) input_length else @intCast(_.inner.len_block.length);
        const roff = try _.inner.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.inner.base.error_msg = _.inner.value_hex.base.error_msg; return -1; }
        const val_err = _.inner.checkValue(_.inner.value_hex.value_hex_view, context);
        if (val_err.len > 0) { _.inner.base.error_msg = val_err; return -1; }
        _.fromBuffer(_.inner.value_hex.value_hex_view);
        try _.inner.setValue(alloc, _.inner.value_hex.value_hex_view);
        if (ctx := context) { if (ctx.isDer() && _.inner.base.error_msg.len > 0) return -1; }
        _.inner.accumulateLengths();
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.inner.value_hex.value_hex_view.len == 0 && _.year > 0) {
            const buf = try _.toBuffer(alloc);
            defer { unsafe { alloc.free(buf); } }
            try _.inner.value_hex.setValueHex(alloc, buf);
        }
        return _.inner.toBER(alloc, size_only);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        if (_.inner.value_hex.value_hex_view.len == 0 && _.year > 0) {
            const buf = try _.toBuffer(alloc);
            defer { unsafe { alloc.free(buf); } }
            try _.inner.value_hex.setValueHex(alloc, buf);
        }
        return _.inner.toBERWithWriter(alloc, size_only, writer);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const iso = try _.toDate().toIsoString(alloc);
        defer { unsafe { alloc.free(iso); } }
        return std.fmt.allocPrint(alloc, "UTCTime : {s}", .{ iso });
    }
}

// ============================================================================
// GeneralizedTime (UNIVERSAL 24)
// ============================================================================

pub struct GeneralizedTime {
    inner: BaseStringBlock = BaseStringBlock.init(TAG_GENERALIZED_TIME, .GeneralizedTime),
    year: i32 = 0,
    month: u8 = 0,
    day: u8 = 0,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,
    millisecond: u16 = 0,

    pub static fn initEmpty(): GeneralizedTime { return GeneralizedTime{}; }
    pub static fn blockName(): string { return "GeneralizedTime"; }

    pub static fn initFromString(alloc: std.mem.Allocator, value: string): GeneralizedTime! {
        let t = GeneralizedTime{};
        try t.fromString(value);
        try t.inner.value_hex.setValueHex(alloc, value);
        try t.inner.setValue(alloc, value);
        return t;
    }

    pub static fn initFromDate(alloc: std.mem.Allocator, dt: UtcDateTime): GeneralizedTime! {
        let t = GeneralizedTime{};
        t.fromDate(dt);
        const buf = try t.toBuffer(alloc);
        defer { unsafe { alloc.free(buf); } }
        try t.inner.value_hex.setValueHex(alloc, buf);
        try t.inner.setValue(alloc, buf);
        return t;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }

    pub fn fromDate(*_, dt: UtcDateTime) {
        _.year = dt.year; _.month = dt.month; _.day = dt.day;
        _.hour = dt.hour; _.minute = dt.minute; _.second = dt.second; _.millisecond = dt.millisecond;
    }

    pub fn toDate(): UtcDateTime {
        return UtcDateTime{
            year: _.year, month: _.month, day: _.day,
            hour: _.hour, minute: _.minute, second: _.second, millisecond: _.millisecond,
        };
    }

    pub fn fromString(*_, input_string: string): void! {
        if (input_string.len < 8) return Asn1Error.InvalidTime;
        let is_utc = false;
        let time_str = input_string;
        let offset_minutes: i64 = 0;

        if (input_string[input_string.len - 1] == 'Z') {
            time_str = input_string[0..(input_string.len - 1)];
            is_utc = true;
            for (c of time_str) { if (c == '+' || c == '-') return Asn1Error.InvalidTime; }
        } else {
            let tz_pos: usize? = null;
            let tz_sign: i64 = 1;
            let i: usize = 0; while (i < time_str.len) : (i += 1) {
                if (time_str[i] == '+') { tz_pos = i; tz_sign = 1; break; }
                if (time_str[i] == '-') { tz_pos = i; tz_sign = -1; break; }
            }
            if (pos := tz_pos) {
                const diff_str = time_str[(pos + 1)..];
                time_str = time_str[0..pos];
                if (diff_str.len != 2 && diff_str.len != 4) return Asn1Error.InvalidTime;
                const off_h = parseTwoDigits(diff_str, 0) orelse return Asn1Error.InvalidTime;
                const off_m: u8 = if (diff_str.len == 4) (parseTwoDigits(diff_str, 2) orelse return Asn1Error.InvalidTime) else 0;
                offset_minutes = tz_sign * (i64(off_h) * 60 + i64(off_m));
            }
        }

        let frac_pos: usize? = null;
        let fi: usize = 0; while (fi < time_str.len) : (fi += 1) {
            if (time_str[fi] == '.' || time_str[fi] == ',') { frac_pos = fi; break; }
        }
        let frac_val: f64 = 0.0;
        let dt_str = time_str;
        if (fp := frac_pos) {
            const frac_digits = time_str[(fp + 1)..];
            if (frac_digits.len == 0) return Asn1Error.InvalidTime;
            let denom: f64 = 10.0;
            for (c of frac_digits) {
                if (!isDigit(c)) return Asn1Error.InvalidTime;
                frac_val += @as(f64, @floatFromInt(c - '0')) / denom;
                denom *= 10.0;
            }
            dt_str = time_str[0..fp];
        }

        _.year = parseFourDigits(dt_str, 0) orelse return Asn1Error.InvalidTime;
        _.month = parseTwoDigits(dt_str, 4) orelse return Asn1Error.InvalidTime;
        _.day = parseTwoDigits(dt_str, 6) orelse return Asn1Error.InvalidTime;
        _.hour = 0; _.minute = 0; _.second = 0; _.millisecond = 0;

        if (dt_str.len == 8) {
            if (frac_pos != null) return Asn1Error.InvalidTime;
        } else if (dt_str.len == 10) {
            _.hour = parseTwoDigits(dt_str, 8) orelse return Asn1Error.InvalidTime;
            if (frac_pos != null) {
                let fr = 60.0 * frac_val;
                _.minute = @intFromFloat(@floor(fr));
                fr = 60.0 * (fr - @as(f64, @floatFromInt(_.minute)));
                _.second = @intFromFloat(@floor(fr));
                _.millisecond = @intFromFloat(@floor(1000.0 * (fr - @as(f64, @floatFromInt(_.second)))));
            }
        } else if (dt_str.len == 12) {
            _.hour = parseTwoDigits(dt_str, 8) orelse return Asn1Error.InvalidTime;
            _.minute = parseTwoDigits(dt_str, 10) orelse return Asn1Error.InvalidTime;
            if (frac_pos != null) {
                let fr = 60.0 * frac_val;
                _.second = @intFromFloat(@floor(fr));
                _.millisecond = @intFromFloat(@floor(1000.0 * (fr - @as(f64, @floatFromInt(_.second)))));
            }
        } else if (dt_str.len == 14) {
            _.hour = parseTwoDigits(dt_str, 8) orelse return Asn1Error.InvalidTime;
            _.minute = parseTwoDigits(dt_str, 10) orelse return Asn1Error.InvalidTime;
            _.second = parseTwoDigits(dt_str, 12) orelse return Asn1Error.InvalidTime;
            if (frac_pos != null) _.millisecond = @intFromFloat(@floor(1000.0 * frac_val));
        } else {
            return Asn1Error.InvalidTime;
        }

        if (!is_utc && offset_minutes != 0) _.fromDate(_.toDate().addMinutes(-offset_minutes));
    }

    pub fn fromBuffer(*_, input_buffer: []const u8): void! { try _.fromString(input_buffer); }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)! {
        let out = U8List.empty;
        errdefer out.deinit(alloc);
        let core: [14]u8 = [0; 14];
        writeZeroPadded(core[0..4], @intCast(if (_.year >= 0) _.year else 0), 4);
        writeZeroPadded(core[4..6], _.month, 2);
        writeZeroPadded(core[6..8], _.day, 2);
        writeZeroPadded(core[8..10], _.hour, 2);
        writeZeroPadded(core[10..12], _.minute, 2);
        writeZeroPadded(core[12..14], _.second, 2);
        try out.appendSlice(alloc, core[0..]);
        if (_.millisecond != 0) {
            let ms_buf: [3]u8 = [0; 3];
            writeZeroPadded(ms_buf[0..], _.millisecond, 3);
            let ms_len: usize = 3;
            while (ms_len > 0 && ms_buf[ms_len - 1] == '0') ms_len -= 1;
            if (ms_len > 0) {
                try out.append(alloc, '.');
                try out.appendSlice(alloc, ms_buf[0..ms_len]);
            }
        }
        try out.append(alloc, 'Z');
        return out.toOwnedSlice(alloc);
    }

    pub fn toBuffer(alloc: std.mem.Allocator): ([]u8)! { return _.toString(alloc); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        _.inner.base.error_msg = "";
        const eff_len: isize = if (_.inner.len_block.is_indefinite_form) input_length else @intCast(_.inner.len_block.length);
        const roff = try _.inner.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.inner.base.error_msg = _.inner.value_hex.base.error_msg; return -1; }
        const val_err = _.inner.checkValue(_.inner.value_hex.value_hex_view, context);
        if (val_err.len > 0) { _.inner.base.error_msg = val_err; return -1; }
        _.fromBuffer(_.inner.value_hex.value_hex_view) catch {
            _.inner.base.error_msg = "Wrong input string for conversion";
            return -1;
        };
        try _.inner.setValue(alloc, _.inner.value_hex.value_hex_view);
        _.inner.accumulateLengths();
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.inner.value_hex.value_hex_view.len == 0 && _.year > 0) {
            const buf = try _.toBuffer(alloc);
            defer { unsafe { alloc.free(buf); } }
            try _.inner.value_hex.setValueHex(alloc, buf);
        }
        return _.inner.toBER(alloc, size_only);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        if (_.inner.value_hex.value_hex_view.len == 0 && _.year > 0) {
            const buf = try _.toBuffer(alloc);
            defer { unsafe { alloc.free(buf); } }
            try _.inner.value_hex.setValueHex(alloc, buf);
        }
        return _.inner.toBERWithWriter(alloc, size_only, writer);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const iso = try _.toDate().toIsoString(alloc);
        defer { unsafe { alloc.free(iso); } }
        return std.fmt.allocPrint(alloc, "GeneralizedTime : {s}", .{ iso });
    }
}

// ============================================================================
// ISO 8601 UTF-8 Time Types: DATE (31), TimeOfDay (32), DateTime (33), Duration (34), TIME (14)
// ============================================================================

pub struct DATE {
    utf8: Utf8String = Utf8String{ inner: BaseStringBlock.init(TAG_DATE, .DATE) },
    pub static fn initEmpty(): DATE { return DATE{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): DATE! { return DATE{ utf8: try Utf8String.initTagged(alloc, TAG_DATE, .DATE, value) }; }
    pub static fn blockName(): string { return "DATE"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.utf8.deinit(alloc); }
    pub fn getValue(): string { return _.utf8.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.utf8.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.utf8.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.utf8.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.utf8.onAsciiEncoding(alloc); }
}

pub struct TimeOfDay {
    utf8: Utf8String = Utf8String{ inner: BaseStringBlock.init(TAG_TIME_OF_DAY, .TimeOfDay) },
    pub static fn initEmpty(): TimeOfDay { return TimeOfDay{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): TimeOfDay! { return TimeOfDay{ utf8: try Utf8String.initTagged(alloc, TAG_TIME_OF_DAY, .TimeOfDay, value) }; }
    pub static fn blockName(): string { return "TimeOfDay"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.utf8.deinit(alloc); }
    pub fn getValue(): string { return _.utf8.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.utf8.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.utf8.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.utf8.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.utf8.onAsciiEncoding(alloc); }
}

pub struct DateTime {
    utf8: Utf8String = Utf8String{ inner: BaseStringBlock.init(TAG_DATE_TIME, .DateTime) },
    pub static fn initEmpty(): DateTime { return DateTime{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): DateTime! { return DateTime{ utf8: try Utf8String.initTagged(alloc, TAG_DATE_TIME, .DateTime, value) }; }
    pub static fn blockName(): string { return "DateTime"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.utf8.deinit(alloc); }
    pub fn getValue(): string { return _.utf8.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.utf8.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.utf8.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.utf8.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.utf8.onAsciiEncoding(alloc); }
}

pub struct Duration {
    utf8: Utf8String = Utf8String{ inner: BaseStringBlock.init(TAG_DURATION, .Duration) },
    pub static fn initEmpty(): Duration { return Duration{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): Duration! { return Duration{ utf8: try Utf8String.initTagged(alloc, TAG_DURATION, .Duration, value) }; }
    pub static fn blockName(): string { return "Duration"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.utf8.deinit(alloc); }
    pub fn getValue(): string { return _.utf8.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.utf8.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.utf8.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.utf8.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.utf8.onAsciiEncoding(alloc); }
}

pub struct TIME {
    utf8: Utf8String = Utf8String{ inner: BaseStringBlock.init(TAG_TIME, .TIME) },
    pub static fn initEmpty(): TIME { return TIME{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): TIME! { return TIME{ utf8: try Utf8String.initTagged(alloc, TAG_TIME, .TIME, value) }; }
    pub static fn blockName(): string { return "TIME"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.utf8.deinit(alloc); }
    pub fn getValue(): string { return _.utf8.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.utf8.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.utf8.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.utf8.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.utf8.onAsciiEncoding(alloc); }
}
