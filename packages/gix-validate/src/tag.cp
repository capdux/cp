// Git tag name validation and sanitization (`gix-validate/src/tag.rs`).
const std = @import("std");
import { CpVec } from "cap:col";

/// Classification marker mirroring `gix_error::ClassificationMarker`.
pub enum ClassificationMarker {
    Validation,
}

/// The error kind returned by `tagName()` and `tagNameInner()`.
pub enum TagNameErrorKind {
    InvalidByte,
    StartsWithSlash,
    RepeatedSlash,
    RepeatedDot,
    LockFileSuffix,
    ReflogPortion,
    Asterisk,
    StartsWithDot,
    EndsWithDot,
    EndsWithSlash,
    Empty,
}

/// The error returned by `tagName()`.
pub struct TagNameError {
    pub kind: TagNameErrorKind = TagNameErrorKind.Empty;
    pub invalid_byte: u8 = 0;

    pub static fn invalidByte(b: u8): TagNameError {
        return TagNameError { kind: TagNameErrorKind.InvalidByte, invalid_byte: b };
    }

    pub static fn fromKind(k: TagNameErrorKind): TagNameError {
        return TagNameError { kind: k };
    }

    pub fn displayMessage(): string {
        match (_.kind) {
            TagNameErrorKind.InvalidByte => return "A ref must not contain invalid bytes or ascii control characters",
            TagNameErrorKind.StartsWithSlash => return "A reference name must not start with a slash '/'",
            TagNameErrorKind.RepeatedSlash => return "Multiple slashes in a row are not allowed as they may change the reference's meaning",
            TagNameErrorKind.RepeatedDot => return "A ref must not contain '..' as it may be mistaken for a range",
            TagNameErrorKind.LockFileSuffix => return "A ref must not end with '.lock'",
            TagNameErrorKind.ReflogPortion => return "A ref must not contain '@{' which is a part of a ref-log",
            TagNameErrorKind.Asterisk => return "A ref must not contain '*' character",
            TagNameErrorKind.StartsWithDot => return "A ref must not start with a '.'",
            TagNameErrorKind.EndsWithDot => return "A ref must not end with a '.'",
            TagNameErrorKind.EndsWithSlash => return "A ref must not end with a '/'",
            TagNameErrorKind.Empty => return "A ref must not be empty",
        }
    }

    pub fn classification(): ClassificationMarker {
        return ClassificationMarker.Validation;
    }

    pub fn isValidation(): bool {
        return true;
    }
}

/// Result of validating a tag name.
pub struct TagNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: TagNameError = TagNameError {};

    pub static fn fromOk(val: []const u8): TagNameResult {
        return TagNameResult { ok: true, value: val };
    }

    pub static fn fromErr(e: TagNameError): TagNameResult {
        return TagNameResult { ok: false, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

pub enum TagMode {
    Sanitize,
    Validate,
}

pub struct TagInnerResult {
    pub ok: bool = false;
    pub has_sanitized: bool = false;
    pub sanitized: CpVec<u8> = CpVec<u8>.new();
    pub err: TagNameError = TagNameError {};

    pub static fn okNone(): TagInnerResult {
        return TagInnerResult { ok: true };
    }

    pub static fn okSome(buf: CpVec<u8>): TagInnerResult {
        return TagInnerResult { ok: true, has_sanitized: true, sanitized: buf };
    }

    pub static fn fromErr(e: TagNameError): TagInnerResult {
        return TagInnerResult { ok: false, err: e };
    }

    pub fn deinit(*_) {
        _.sanitized.deinit();
    }
}

fn stripTrailingLock(v: *CpVec<u8>) {
    while (std.mem.endsWith(u8, v.asSlice(), ".lock")) {
        let k: usize = 0;
        while (k < 5) {
            * = v.pop();
            k += 1;
        }
    }
}

fn removeFirstByte(v: *CpVec<u8>) {
    if (v.len == 0) {
        return;
    }
    let slice = v.asMutSlice();
    let i: usize = 1;
    while (i < v.len) {
        slice[i - 1] = slice[i];
        i += 1;
    }
    * = v.pop();
}

fn isInvalidRefByte(b: u8): bool {
    return b <= 0x1F || b == 0x7F || b == '\\' || b == '^' || b == ':' || b == '[' || b == '?' || b == ' ' || b == '~';
}

/// Assure the given `input` resembles a valid git tag name.
pub fn tagName(input: []const u8): TagNameResult {
    let res = tagNameInner(input, TagMode.Validate);
    defer res.deinit();
    if (!res.ok) {
        return TagNameResult.fromErr(res.err);
    }
    return TagNameResult.fromOk(input);
}

/// Validate or sanitize `input` according to `mode`.
pub fn tagNameInner(input: []const u8, mode: TagMode): TagInnerResult {
    const sanitize = mode == TagMode.Sanitize;
    let out = CpVec<u8>.new();

    if (input.len == 0) {
        if (sanitize) {
            return TagInnerResult.okSome(out);
        }
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.Empty));
    }
    if (!sanitize && input[input.len - 1] == '/') {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.EndsWithSlash));
    }
    if (!sanitize && input[0] == '/') {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.StartsWithSlash));
    }

    let previous: u8 = 0;
    let component_start: usize = 0;
    let component_end: usize = 0;
    const last: usize = input.len - 1;
    let byte_pos: usize = 0;

    while (byte_pos < input.len) {
        const b = input[byte_pos];
        if (isInvalidRefByte(b)) {
            if (sanitize) {
                out.push('-');
            } else {
                out.deinit();
                return TagInnerResult.fromErr(TagNameError.invalidByte(b));
            }
        } else if (b == '*') {
            if (sanitize) {
                out.push('-');
            } else {
                out.deinit();
                return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.Asterisk));
            }
        } else if (b == '.' && previous == '.') {
            if (!sanitize) {
                out.deinit();
                return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.RepeatedDot));
            }
        } else if (b == '.' && previous == '/') {
            if (sanitize) {
                out.push('-');
            } else {
                out.deinit();
                return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.StartsWithDot));
            }
        } else if (b == '{' && previous == '@') {
            if (sanitize) {
                out.push('-');
            } else {
                out.deinit();
                return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.ReflogPortion));
            }
        } else if (b == '/' && previous == '/') {
            if (!sanitize) {
                out.deinit();
                return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.RepeatedSlash));
            }
        } else {
            if (b == '/') {
                component_start = component_end;
                component_end = byte_pos;
                if (std.mem.endsWith(u8, input[component_start..component_end], ".lock")) {
                    if (sanitize) {
                        stripTrailingLock(&out);
                    } else {
                        out.deinit();
                        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.LockFileSuffix));
                    }
                }
            }
            if (sanitize) {
                out.push(if (byte_pos == 0 && b == '.') '-' else b);
            }
            if (byte_pos == last) {
                const tail_start: usize = @min(component_end + 1, input.len);
                if (std.mem.endsWith(u8, input[tail_start..input.len], ".lock")) {
                    if (sanitize) {
                        stripTrailingLock(&out);
                    } else {
                        out.deinit();
                        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.LockFileSuffix));
                    }
                }
            }
        }
        previous = b;
        byte_pos += 1;
    }

    if (sanitize) {
        while (out.len > 0 && out.asSlice()[out.len - 1] == '/') {
            * = out.pop();
        }
        while (out.len > 0 && out.asSlice()[0] == '/') {
            removeFirstByte(&out);
        }
        if (out.len > 0 && out.asSlice()[0] == '.') {
            let ms = out.asMutSlice();
            ms[0] = '-';
        }
        if (out.len > 0 && out.asSlice()[out.len - 1] == '.') {
            let ms = out.asMutSlice();
            ms[out.len - 1] = '-';
        }
        return TagInnerResult.okSome(out);
    }

    if (input[0] == '.') {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.StartsWithDot));
    }
    if (input[input.len - 1] == '.') {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.EndsWithDot));
    }
    out.deinit();
    return TagInnerResult.okNone();
}
