// High-level `Uuid`, `Simple`, `Hyphenated` adapters (uuid-simd@0.8.0/src/ext.rs).
const std = @import("std");
import { AsciiCase } from "./spec.cp";
import { UuidError, UuidErrorKind } from "./error.cp";
import { parseSimpleSimd, parseHyphenatedSimd } from "./parse.cp";
import { formatSimpleSimd, formatHyphenatedSimd } from "./format.cp";

pub struct Simple {
    pub bytes: [16]u8,
    pub fn toLowerBytes(): [32]u8 { return formatSimpleSimd(_.bytes, AsciiCase.Lower); }
    pub fn toUpperBytes(): [32]u8 { return formatSimpleSimd(_.bytes, AsciiCase.Upper); }
    pub fn toBytes(case: AsciiCase): [32]u8 { return formatSimpleSimd(_.bytes, case); }
}

pub struct Hyphenated {
    pub bytes: [16]u8,
    pub fn toLowerBytes(): [36]u8 { return formatHyphenatedSimd(_.bytes, AsciiCase.Lower); }
    pub fn toUpperBytes(): [36]u8 { return formatHyphenatedSimd(_.bytes, AsciiCase.Upper); }
    pub fn toBytes(case: AsciiCase): [36]u8 { return formatHyphenatedSimd(_.bytes, case); }
}

pub struct Uuid {
    pub bytes: [16]u8,

    pub static fn nil(): Uuid { return Uuid { bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] }; }
    pub static fn max(): Uuid {
        return Uuid { bytes: [0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff] };
    }
    pub static fn fromBytes(raw: [16]u8): Uuid { return Uuid { bytes: raw }; }

    pub static fn parse(src: []const u8): UuidParseResult {
        if (src.len == 32) {
            const res = parseSimpleSimd(src, 0);
            return if (res.ok) UuidParseResult.success(Uuid { bytes: res.bytes }) else UuidParseResult.failure(res.err);
        }
        let offset: usize = 0;
        if (src.len == 36) {
            offset = 0;
        } else if (src.len == 38) {
            if (src[0] != '{' || src[37] != '}') return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidSeparator));
            offset = 1;
        } else if (src.len == 45) {
            if (!std.mem.startsWith(u8, src, "urn:uuid:")) return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidSeparator));
            offset = 9;
        } else {
            return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidLength));
        }
        const res = parseHyphenatedSimd(src, offset);
        return if (res.ok) UuidParseResult.success(Uuid { bytes: res.bytes }) else UuidParseResult.failure(res.err);
    }

    pub static fn parseSimple(src: []const u8): UuidParseResult {
        if (src.len != 32) return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidLength));
        const res = parseSimpleSimd(src, 0);
        return if (res.ok) UuidParseResult.success(Uuid { bytes: res.bytes }) else UuidParseResult.failure(res.err);
    }

    pub static fn parseHyphenated(src: []const u8): UuidParseResult {
        if (src.len != 36) return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidLength));
        const res = parseHyphenatedSimd(src, 0);
        return if (res.ok) UuidParseResult.success(Uuid { bytes: res.bytes }) else UuidParseResult.failure(res.err);
    }

    pub fn asBytes(): [16]u8 { return _.bytes; }
    pub fn isNil(): bool { return std.mem.allEqual(u8, _.bytes[0..16], 0); }
    pub fn isMax(): bool { return std.mem.allEqual(u8, _.bytes[0..16], 0xff); }
    pub fn equals(other: Uuid): bool { return std.mem.eql(u8, _.bytes[0..16], other.bytes[0..16]); }
    pub fn formatSimple(): Simple { return Simple { bytes: _.bytes }; }
    pub fn formatHyphenated(): Hyphenated { return Hyphenated { bytes: _.bytes }; }
}

pub struct UuidParseResult {
    pub ok: bool,
    pub value: Uuid,
    pub err: UuidError,

    pub static fn success(u: Uuid): UuidParseResult {
        return UuidParseResult { ok: true, value: u, err: UuidError.withKind(UuidErrorKind.None) };
    }
    pub static fn failure(e: UuidError): UuidParseResult {
        return UuidParseResult { ok: false, value: Uuid.nil(), err: e };
    }
    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}
