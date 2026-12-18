// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (src/unit/*)

const std = @import("std");
import { toUpper, toLower } from "cap:ascii";
import { decodeUtf8CharAt, trimAsciiWhitespace } from "./common.cp";
import { UnitParseError } from "./errors.cp";

/// Unit system preference for `getAppropriateUnit`.
pub enum UnitType {
    /// Both decimal (`KB`, `MB`, ...) and binary (`KiB`, `MiB`, ...) units.
    Both,
    /// Decimal SI multiples (`10^3`, `10^6`, ...): `B`, `KB`, `MB`, `GB`, ...
    Decimal,
    /// Binary IEC multiples (`2^10`, `2^20`, ...): `B`, `KiB`, `MiB`, `GiB`, ...
    Binary,
}

/// Result of parsing a `Unit` from a string.
pub const UnitParseResult = union(enum) {
    ok: Unit,
    err: UnitParseError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Result of parsing the `i` / `B` / `b` suffix of a unit string.
const IbResult = union(enum) {
    ok: struct { is_binary: bool, is_byte: bool },
    err: UnitParseError,
};

/// Result of parsing the trailing `b` / `bit` / `bits` suffix.
const BoolUnitResult = union(enum) {
    ok: bool,
    err: UnitParseError,
};

/// Byte/bit unit variants from `Bit` (`b`) up to `YiB` (`2^80` bytes).
///
/// Ordering matches upstream `Unit` `PartialOrd` / `Ord` (ascending bit size).
pub enum Unit {
    /// 1 bit (`b`).
    Bit,
    /// 1 byte = 8 bits (`B`).
    B,

    /// 10^3 bits (`Kb`).
    Kbit,
    /// 2^10 bits (`Kib`).
    Kibit,
    /// 10^3 bytes (`KB`).
    KB,
    /// 2^10 bytes (`KiB`).
    KiB,

    /// 10^6 bits (`Mb`).
    Mbit,
    /// 2^20 bits (`Mib`).
    Mibit,
    /// 10^6 bytes (`MB`).
    MB,
    /// 2^20 bytes (`MiB`).
    MiB,

    /// 10^9 bits (`Gb`).
    Gbit,
    /// 2^30 bits (`Gib`).
    Gibit,
    /// 10^9 bytes (`GB`).
    GB,
    /// 2^30 bytes (`GiB`).
    GiB,

    /// 10^12 bits (`Tb`).
    Tbit,
    /// 2^40 bits (`Tib`).
    Tibit,
    /// 10^12 bytes (`TB`).
    TB,
    /// 2^40 bytes (`TiB`).
    TiB,

    /// 10^15 bits (`Pb`).
    Pbit,
    /// 2^50 bits (`Pib`).
    Pibit,
    /// 10^15 bytes (`PB`).
    PB,
    /// 2^50 bytes (`PiB`).
    PiB,

    /// 10^18 bits (`Eb`).
    Ebit,
    /// 2^60 bits (`Eib`).
    Eibit,
    /// 10^18 bytes (`EB`).
    EB,
    /// 2^60 bytes (`EiB`).
    EiB,

    /// 10^21 bits (`Zb`).
    Zbit,
    /// 2^70 bits (`Zib`).
    Zibit,
    /// 10^21 bytes (`ZB`).
    ZB,
    /// 2^70 bytes (`ZiB`).
    ZiB,

    /// 10^24 bits (`Yb`).
    Ybit,
    /// 2^80 bits (`Yib`).
    Yibit,
    /// 10^24 bytes (`YB`).
    YB,
    /// 2^80 bytes (`YiB`).
    YiB,

    /// Returns the bit count represented by 1 unit of this `Unit`.
    pub fn asBitsU128(): u128 {
        return switch (_) {
            .Bit => 1,
            .B => 8,
            .Kbit => 1_000,
            .Kibit => 1024,
            .KB => 8_000,
            .KiB => 8192,
            .Mbit => 1_000_000,
            .Mibit => 1048576,
            .MB => 8_000_000,
            .MiB => 8388608,
            .Gbit => 1_000_000_000,
            .Gibit => 1073741824,
            .GB => 8_000_000_000,
            .GiB => 8589934592,
            .Tbit => 1_000_000_000_000,
            .Tibit => 1099511627776,
            .TB => 8_000_000_000_000,
            .TiB => 8796093022208,
            .Pbit => 1_000_000_000_000_000,
            .Pibit => 1125899906842624,
            .PB => 8_000_000_000_000_000,
            .PiB => 9007199254740992,
            .Ebit => 1_000_000_000_000_000_000,
            .Eibit => 1152921504606846976,
            .EB => 8_000_000_000_000_000_000,
            .EiB => 9223372036854775808,
            .Zbit => 1_000_000_000_000_000_000_000,
            .Zibit => 1180591620717411303424,
            .ZB => 8_000_000_000_000_000_000_000,
            .ZiB => 9444732965739290427392,
            .Ybit => 1_000_000_000_000_000_000_000_000,
            .Yibit => 1208925819614629174706176,
            .YB => 8_000_000_000_000_000_000_000_000,
            .YiB => 9671406556917033397649408,
        };
    }

    /// Returns the byte count represented by 1 unit of this `Unit` (`asBitsU128() >> 3`).
    /// Note: caller must handle `Unit.Bit` separately since 1 bit < 1 byte.
    pub fn asBytesU128(): u128 {
        return _.asBitsU128() >> 3;
    }

    /// Retrieves the canonical string representation of this `Unit`.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Bit => "b",
            .B => "B",
            .Kbit => "Kb",
            .Kibit => "Kib",
            .KB => "KB",
            .KiB => "KiB",
            .Mbit => "Mb",
            .Mibit => "Mib",
            .MB => "MB",
            .MiB => "MiB",
            .Gbit => "Gb",
            .Gibit => "Gib",
            .GB => "GB",
            .GiB => "GiB",
            .Tbit => "Tb",
            .Tibit => "Tib",
            .TB => "TB",
            .TiB => "TiB",
            .Pbit => "Pb",
            .Pibit => "Pib",
            .PB => "PB",
            .PiB => "PiB",
            .Ebit => "Eb",
            .Eibit => "Eib",
            .EB => "EB",
            .EiB => "EiB",
            .Zbit => "Zb",
            .Zibit => "Zib",
            .ZB => "ZB",
            .ZiB => "ZiB",
            .Ybit => "Yb",
            .Yibit => "Yib",
            .YB => "YB",
            .YiB => "YiB",
        };
    }

    /// Checks whether the unit is based on bits (`b`, `Kb`, `Kib`, ...).
    pub fn isBit(): bool {
        return switch (_) {
            .Bit, .Kbit, .Kibit, .Mbit, .Mibit, .Gbit, .Gibit,
            .Tbit, .Tibit, .Pbit, .Pibit, .Ebit, .Eibit,
            .Zbit, .Zibit, .Ybit, .Yibit => true,
            else => false,
        };
    }

    /// Checks whether the unit is based on bytes (`B`, `KB`, `KiB`, ...).
    pub fn isByte(): bool {
        return !_.isBit();
    }

    /// Checks whether the unit uses binary (power-of-1024) multiples (`KiB`, `Kib`, ...).
    pub fn isBinaryMultiples(): bool {
        return switch (_) {
            .Kibit, .KiB, .Mibit, .MiB, .Gibit, .GiB,
            .Tibit, .TiB, .Pibit, .PiB, .Eibit, .EiB,
            .Zibit, .ZiB, .Yibit, .YiB => true,
            else => false,
        };
    }

    /// Checks whether the unit uses decimal (power-of-1000) multiples (`KB`, `Kb`, ...).
    pub fn isDecimalMultiples(): bool {
        return !_.isBinaryMultiples() && _.* != Unit.Bit && _.* != Unit.B;
    }

    /// Compares two units by their bit size.
    pub fn cmp(other: Unit): std.math.Order {
        return std.math.order(_.asBitsU128(), other.asBitsU128());
    }

    /// Returns all multiple units (both bit-based and byte-based, excluding `Bit` and `B`) in ascending order.
    pub static fn getMultiples(): []const Unit {
        return &MULTIPLES;
    }

    /// Returns all byte-based multiple units (`KB`, `KiB`, ..., `YB`, `YiB`) in ascending order.
    pub static fn getMultiplesBytes(): []const Unit {
        return &MULTIPLES_BYTES;
    }

    /// Returns all bit-based multiple units (`Kbit`, `Kibit`, ..., `Ybit`, `Yibit`) in ascending order.
    pub static fn getMultiplesBits(): []const Unit {
        return &MULTIPLES_BITS;
    }

    /// Returns all 34 `Unit` variants in ascending bit-size order.
    pub static fn all(): []const Unit {
        return &ALL_UNITS;
    }

    /// Parses a unit string such as `""`, `"B"`, `"M"`, `"MB"`, `"MiB"`, `"b"`, `"Mb"`, `"Mbit"`.
    ///
    /// - `ignore_case`: when true, lowercase `'b'` is treated as bytes (`B`) unless explicitly `"bit"`/`"bits"`.
    /// - `prefer_byte`: when the input is empty or omits `"B"`/`"b"`/`"bit"`, selects bytes if true, else bits.
    pub static fn parseStr(s: []const u8, ignore_case: bool, prefer_byte: bool): UnitParseResult {
        const trimmed = trimAsciiWhitespace(s);
        if (trimmed.len == 0) {
            return UnitParseResult { .ok = if (prefer_byte) Unit.B else Unit.Bit };
        }
        return readXib(trimmed[0], trimmed[1..], ignore_case, prefer_byte);
    }

    /// Parses a unit string using `std::str::FromStr` semantics (`ignore_case = false, prefer_byte = true`).
    pub static fn fromStr(s: []const u8): UnitParseResult {
        return Unit.parseStr(s, false, true);
    }

    /// Formats the unit into `buf`.
    pub fn formatBuf(buf: []u8): []const u8 {
        const s = _.asStr();
        if (s.len > buf.len) return "";
        @memcpy(buf[0..s.len], s);
        return buf[0..s.len];
    }

    /// Serializes this `Unit` as a JSON string (e.g. `"MiB"`).
    pub fn serializeJson(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "\"{s}\"", .{_.asStr()});
    }

    /// Deserializes a JSON string (e.g. `"MiB"`) into a `Unit`.
    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !Unit {
        const parsed = try std.json.parseFromSlice([]const u8, allocator, json_bytes, .{});
        defer parsed.deinit();
        return switch (Unit.parseStr(parsed.value, false, true)) {
            .ok => |u| u,
            .err => error.InvalidUnit,
        };
    }
}

/// Core unit prefix parser shared by `Unit.parseStr`, `Byte.parseStr`, and `Bit.parseStr`.
pub fn readXib(first_opt: u8?, rest: []const u8, ignore_case: bool, prefer_byte: bool): UnitParseResult {
    const e = first_opt ?? return UnitParseResult { .ok = if (prefer_byte) Unit.B else Unit.Bit };
    const up = std.ascii.toUpper(e);

    if (up == 'B') {
        const default_byte = if (ignore_case) true else (e == 'B');
        return switch (readB(rest, default_byte)) {
            .ok => |is_byte| UnitParseResult { .ok = if (is_byte) Unit.B else Unit.Bit },
            .err => |err| UnitParseResult { .err = err },
        };
    }

    if (up == 'K' || up == 'M' || up == 'G' || up == 'T' || up == 'P' || up == 'E' || up == 'Z' || up == 'Y') {
        const ib = switch (readIb(rest, ignore_case, prefer_byte)) {
            .ok => |v| v,
            .err => |err| return UnitParseResult { .err = err },
        };
        const unit: Unit = switch (up) {
            'K' => if (ib.is_binary) (if (ib.is_byte) Unit.KiB else Unit.Kibit) else (if (ib.is_byte) Unit.KB else Unit.Kbit),
            'M' => if (ib.is_binary) (if (ib.is_byte) Unit.MiB else Unit.Mibit) else (if (ib.is_byte) Unit.MB else Unit.Mbit),
            'G' => if (ib.is_binary) (if (ib.is_byte) Unit.GiB else Unit.Gibit) else (if (ib.is_byte) Unit.GB else Unit.Gbit),
            'T' => if (ib.is_binary) (if (ib.is_byte) Unit.TiB else Unit.Tibit) else (if (ib.is_byte) Unit.TB else Unit.Tbit),
            'P' => if (ib.is_binary) (if (ib.is_byte) Unit.PiB else Unit.Pibit) else (if (ib.is_byte) Unit.PB else Unit.Pbit),
            'E' => if (ib.is_binary) (if (ib.is_byte) Unit.EiB else Unit.Eibit) else (if (ib.is_byte) Unit.EB else Unit.Ebit),
            'Z' => if (ib.is_binary) (if (ib.is_byte) Unit.ZiB else Unit.Zibit) else (if (ib.is_byte) Unit.ZB else Unit.Zbit),
            else => if (ib.is_binary) (if (ib.is_byte) Unit.YiB else Unit.Yibit) else (if (ib.is_byte) Unit.YB else Unit.Ybit),
        };
        return UnitParseResult { .ok = unit };
    }

    let tmp: [4]u8 = [e, 0, 0, 0];
    const extra_len = if (rest.len < 3) rest.len else 3;
    for (i of 0..extra_len) {
        tmp[i + 1] = rest[i];
    }
    return UnitParseResult {
        .err = UnitParseError.init(
            decodeUtf8CharAt(tmp[0..(1 + extra_len)], 0),
            "BKMGTPEZY",
            true,
        ),
    };
}

fn readIb(rest: []const u8, ignore_case: bool, default_upper_case: bool): IbResult {
    if (rest.len == 0) {
        return IbResult { .ok = .{ .is_binary = false, .is_byte = default_upper_case } };
    }

    let pos: usize = 0;
    let e = rest[pos];
    pos += 1;

    const is_binary = (e == 'i' || e == 'I');
    if (is_binary) {
        if (pos >= rest.len) {
            return IbResult { .ok = .{ .is_binary = true, .is_byte = default_upper_case } };
        }
        e = rest[pos];
        pos += 1;
    }

    if (e == 'b' || e == 'B') {
        const default_byte = if (ignore_case) true else (e == 'B');
        return switch (readB(rest[pos..], default_byte)) {
            .ok => |is_byte| IbResult { .ok = .{ .is_binary = is_binary, .is_byte = is_byte } },
            .err => |err| IbResult { .err = err },
        };
    }

    const expected: []const u8 = if (ignore_case)
        (if (default_upper_case) "B" else "b")
    else
        "Bb";

    return IbResult {
        .err = UnitParseError.init(
            decodeUtf8CharAt(rest, pos - 1),
            expected,
            true,
        ),
    };
}

fn readB(rest: []const u8, is_byte_default: bool): BoolUnitResult {
    if (rest.len == 0) {
        return BoolUnitResult { .ok = is_byte_default };
    }

    if (std.ascii.toLower(rest[0]) != 'i') {
        return BoolUnitResult {
            .err = UnitParseError.init(decodeUtf8CharAt(rest, 0), "i", true),
        };
    }

    if (rest.len == 1) {
        return BoolUnitResult {
            .err = UnitParseError.init('i', "", true),
        };
    }

    if (std.ascii.toLower(rest[1]) != 't') {
        return BoolUnitResult {
            .err = UnitParseError.init(decodeUtf8CharAt(rest, 1), "t", false),
        };
    }

    if (rest.len == 2) {
        return BoolUnitResult { .ok = false };
    }

    if (std.ascii.toLower(rest[2]) != 's') {
        return BoolUnitResult {
            .err = UnitParseError.init(decodeUtf8CharAt(rest, 2), "s", true),
        };
    }

    if (rest.len == 3) {
        return BoolUnitResult { .ok = false };
    }

    return BoolUnitResult {
        .err = UnitParseError.init(decodeUtf8CharAt(rest, 3), "", true),
    };
}

/// All 32 multiple units (bit and byte, excluding `Bit` and `B`) in ascending order.
pub const MULTIPLES: [32]Unit = [
    Unit.Kbit, Unit.Kibit, Unit.KB, Unit.KiB,
    Unit.Mbit, Unit.Mibit, Unit.MB, Unit.MiB,
    Unit.Gbit, Unit.Gibit, Unit.GB, Unit.GiB,
    Unit.Tbit, Unit.Tibit, Unit.TB, Unit.TiB,
    Unit.Pbit, Unit.Pibit, Unit.PB, Unit.PiB,
    Unit.Ebit, Unit.Eibit, Unit.EB, Unit.EiB,
    Unit.Zbit, Unit.Zibit, Unit.ZB, Unit.ZiB,
    Unit.Ybit, Unit.Yibit, Unit.YB, Unit.YiB,
];

/// All 16 byte-based multiple units in ascending order.
pub const MULTIPLES_BYTES: [16]Unit = [
    Unit.KB, Unit.KiB,
    Unit.MB, Unit.MiB,
    Unit.GB, Unit.GiB,
    Unit.TB, Unit.TiB,
    Unit.PB, Unit.PiB,
    Unit.EB, Unit.EiB,
    Unit.ZB, Unit.ZiB,
    Unit.YB, Unit.YiB,
];

/// All 16 bit-based multiple units in ascending order.
pub const MULTIPLES_BITS: [16]Unit = [
    Unit.Kbit, Unit.Kibit,
    Unit.Mbit, Unit.Mibit,
    Unit.Gbit, Unit.Gibit,
    Unit.Tbit, Unit.Tibit,
    Unit.Pbit, Unit.Pibit,
    Unit.Ebit, Unit.Eibit,
    Unit.Zbit, Unit.Zibit,
    Unit.Ybit, Unit.Yibit,
];

/// All 34 `Unit` variants in ascending bit-size order.
pub const ALL_UNITS: [34]Unit = [
    Unit.Bit, Unit.B,
    Unit.Kbit, Unit.Kibit, Unit.KB, Unit.KiB,
    Unit.Mbit, Unit.Mibit, Unit.MB, Unit.MiB,
    Unit.Gbit, Unit.Gibit, Unit.GB, Unit.GiB,
    Unit.Tbit, Unit.Tibit, Unit.TB, Unit.TiB,
    Unit.Pbit, Unit.Pibit, Unit.PB, Unit.PiB,
    Unit.Ebit, Unit.Eibit, Unit.EB, Unit.EiB,
    Unit.Zbit, Unit.Zibit, Unit.ZB, Unit.ZiB,
    Unit.Ybit, Unit.Yibit, Unit.YB, Unit.YiB,
];

