// Git reference name validation and sanitization (`gix-validate/src/reference.rs`).
const std = @import("std");
import { Vec } from "cap:collections";
import { ClassificationMarker, TagNameErrorKind, TagNameError, TagMode, tagNameInner } from "./tag.cp";

pub enum ReferenceNameErrorKind {
    InvalidByte, StartsWithSlash, RepeatedSlash, RepeatedDot, LockFileSuffix,
    ReflogPortion, Asterisk, StartsWithDot, EndsWithDot, EndsWithSlash, Empty,
    SomeLowercase, Reserved,
}

pub struct ReferenceNameError {
    pub kind: ReferenceNameErrorKind = ReferenceNameErrorKind.Empty;
    pub invalid_byte: u8 = 0;
    pub reserved_name: []const u8 = "";

    pub static fn fromTagError(e: TagNameError): ReferenceNameError {
        let k = ReferenceNameErrorKind.Empty;
        match (e.kind) {
            TagNameErrorKind.InvalidByte => k = ReferenceNameErrorKind.InvalidByte,
            TagNameErrorKind.StartsWithSlash => k = ReferenceNameErrorKind.StartsWithSlash,
            TagNameErrorKind.RepeatedSlash => k = ReferenceNameErrorKind.RepeatedSlash,
            TagNameErrorKind.RepeatedDot => k = ReferenceNameErrorKind.RepeatedDot,
            TagNameErrorKind.LockFileSuffix => k = ReferenceNameErrorKind.LockFileSuffix,
            TagNameErrorKind.ReflogPortion => k = ReferenceNameErrorKind.ReflogPortion,
            TagNameErrorKind.Asterisk => k = ReferenceNameErrorKind.Asterisk,
            TagNameErrorKind.StartsWithDot => k = ReferenceNameErrorKind.StartsWithDot,
            TagNameErrorKind.EndsWithDot => k = ReferenceNameErrorKind.EndsWithDot,
            TagNameErrorKind.EndsWithSlash => k = ReferenceNameErrorKind.EndsWithSlash,
            TagNameErrorKind.Empty => k = ReferenceNameErrorKind.Empty,
        }
        return ReferenceNameError { kind: k, invalid_byte: e.invalid_byte };
    }
    pub static fn someLowercase(): ReferenceNameError { return ReferenceNameError { kind: ReferenceNameErrorKind.SomeLowercase }; }
    pub static fn reserved(ref_name: []const u8): ReferenceNameError { return ReferenceNameError { kind: ReferenceNameErrorKind.Reserved, reserved_name: ref_name }; }

    pub fn displayMessage(): string {
        match (_.kind) {
            ReferenceNameErrorKind.InvalidByte => return "Reference name contains invalid byte",
            ReferenceNameErrorKind.StartsWithSlash => return "Reference name cannot start with a slash",
            ReferenceNameErrorKind.RepeatedSlash => return "Reference name cannot contain repeated slashes",
            ReferenceNameErrorKind.RepeatedDot => return "Reference name cannot contain repeated dots",
            ReferenceNameErrorKind.LockFileSuffix => return "Reference name cannot end with '.lock'",
            ReferenceNameErrorKind.ReflogPortion => return "Reference name cannot contain '@{'",
            ReferenceNameErrorKind.Asterisk => return "Reference name cannot contain '*'",
            ReferenceNameErrorKind.StartsWithDot => return "Reference name cannot start with a dot",
            ReferenceNameErrorKind.EndsWithDot => return "Reference name cannot end with a dot",
            ReferenceNameErrorKind.EndsWithSlash => return "Reference name cannot end with a slash",
            ReferenceNameErrorKind.Empty => return "Reference name cannot be empty",
            ReferenceNameErrorKind.SomeLowercase => return "Standalone references must be all uppercased, like 'HEAD'",
            ReferenceNameErrorKind.Reserved => return "Reference name is reserved and cannot be used",
        }
    }
    pub fn classification(): ClassificationMarker { return ClassificationMarker.Validation; }
    pub fn isValidation(): bool { return true; }
}

pub struct ReferenceNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: ReferenceNameError = ReferenceNameError {};
    pub static fn fromOk(val: []const u8): ReferenceNameResult { return ReferenceNameResult { ok: true, value: val }; }
    pub static fn fromErr(e: ReferenceNameError): ReferenceNameResult { return ReferenceNameResult { ok: false, err: e }; }
    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

enum ReferenceMode { Complete, Partial, PartialSanitize }

struct ReferenceInnerResult {
    ok: bool = false;
    has_sanitized: bool = false;
    sanitized: Vec<u8> = Vec<u8>.init();
    err: ReferenceNameError = ReferenceNameError {};
    fn deinit(*_) { _.sanitized.deinit(); }
}

fn allUppercaseOrUnderscore(s: []const u8): bool {
    for (c of s) { if (!(c >= 'A' && c <= 'Z') && c != '_') return false; }
    return true;
}

fn validateReference(path: []const u8, mode: ReferenceMode): ReferenceInnerResult {
    const tag_mode = if (mode == ReferenceMode.PartialSanitize) TagMode.Sanitize else TagMode.Validate;
    let inner = tagNameInner(path, tag_mode);
    if (!inner.ok) {
        const err = ReferenceNameError.fromTagError(inner.err);
        inner.deinit();
        return ReferenceInnerResult { ok: false, err: err };
    }

    const cur = if (inner.has_sanitized) inner.sanitized.asSlice() else path;
    if (std.mem.eql(u8, cur, "@")) {
        if (inner.has_sanitized) {
            let ms = inner.sanitized.asMutSlice();
            ms[0] = '-';
        } else {
            inner.deinit();
            return ReferenceInnerResult { ok: false, err: ReferenceNameError.reserved(path) };
        }
    }

    if (mode == ReferenceMode.Complete) {
        const check = if (inner.has_sanitized) inner.sanitized.asSlice() else path;
        if (std.mem.indexOfScalar(u8, check, '/') == null && !allUppercaseOrUnderscore(check)) {
            inner.deinit();
            return ReferenceInnerResult { ok: false, err: ReferenceNameError.someLowercase() };
        }
    }

    return ReferenceInnerResult { ok: true, has_sanitized: inner.has_sanitized, sanitized: inner.sanitized };
}

pub fn referenceName(path: []const u8): ReferenceNameResult {
    let res = validateReference(path, ReferenceMode.Complete);
    defer res.deinit();
    return if (!res.ok) ReferenceNameResult.fromErr(res.err) else ReferenceNameResult.fromOk(path);
}

pub fn referenceBranchName(path: []const u8): ReferenceNameResult {
    const res = referenceName(path);
    if (!res.ok) return res;
    if (std.mem.eql(u8, res.value, "refs/heads/HEAD")) return ReferenceNameResult.fromErr(ReferenceNameError.reserved(path));
    return res;
}

pub fn referenceNamePartial(path: []const u8): ReferenceNameResult {
    let res = validateReference(path, ReferenceMode.Partial);
    defer res.deinit();
    return if (!res.ok) ReferenceNameResult.fromErr(res.err) else ReferenceNameResult.fromOk(path);
}

pub fn referenceNamePartialOrSanitize(path: []const u8): Vec<u8> {
    let res = validateReference(path, ReferenceMode.PartialSanitize);
    let out = res.sanitized;
    if (out.len == 0) out.push('-');
    return out;
}
