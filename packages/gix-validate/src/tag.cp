// Git tag name validation and sanitization.
// 1:1 port of `gix-validate/src/tag.rs`.

import { Vec } from "cap:collections";

/// Classification marker mirroring `gix_error::ClassificationMarker`.
pub enum ClassificationMarker {
    /// Indicates the error is a validation error.
    Validation,
}

/// The error kind returned by `tagName()` and `tagNameInner()`.
/// Mirrors `gix_validate::tag::name::Error`.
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
/// Mirrors `gix_validate::tag::name::Error` with associated `byte` payload for `InvalidByte`.
pub struct TagNameError {
    pub kind: TagNameErrorKind = TagNameErrorKind.Empty;
    pub invalid_byte: u8 = 0;

    /// Construct an `InvalidByte` error.
    pub static fn invalidByte(b: u8): TagNameError {
        return TagNameError {
            kind: TagNameErrorKind.InvalidByte,
            invalid_byte: b,
        };
    }

    /// Construct a `TagNameError` from a payload-less kind.
    pub static fn fromKind(k: TagNameErrorKind): TagNameError {
        return TagNameError {
            kind: k,
            invalid_byte: 0,
        };
    }

    /// Return the human-readable error message matching `std::fmt::Display`.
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

    /// Classification source mirroring `std::error::Error::source()`.
    pub fn classification(): ClassificationMarker {
        return ClassificationMarker.Validation;
    }

    /// Returns `true` as all errors in `gix-validate` are validation errors.
    pub fn isValidation(): bool {
        return true;
    }
}

/// Result of validating a tag name (`Result<&BStr, tag::name::Error>`).
pub struct TagNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: TagNameError = TagNameError {};

    pub static fn fromOk(val: []const u8): TagNameResult {
        return TagNameResult {
            ok: true,
            value: val,
            err: TagNameError {},
        };
    }

    pub static fn fromErr(e: TagNameError): TagNameResult {
        return TagNameResult {
            ok: false,
            value: "",
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Internal mode for `tagNameInner`.
pub enum TagMode {
    Sanitize,
    Validate,
}

/// Internal result of `tagNameInner` (`Result<Option<BString>, tag::name::Error>`).
pub struct TagInnerResult {
    pub ok: bool = false;
    pub has_sanitized: bool = false;
    pub sanitized: Vec<u8> = Vec<u8>.init();
    pub err: TagNameError = TagNameError {};

    pub static fn okNone(): TagInnerResult {
        return TagInnerResult {
            ok: true,
            has_sanitized: false,
            sanitized: Vec<u8>.init(),
            err: TagNameError {},
        };
    }

    pub static fn okSome(buf: Vec<u8>): TagInnerResult {
        return TagInnerResult {
            ok: true,
            has_sanitized: true,
            sanitized: buf,
            err: TagNameError {},
        };
    }

    pub static fn fromErr(e: TagNameError): TagInnerResult {
        return TagInnerResult {
            ok: false,
            has_sanitized: false,
            sanitized: Vec<u8>.init(),
            err: e,
        };
    }

    pub fn deinit(*_) {
        _.sanitized.deinit();
    }
}

fn sliceEndsWith(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    const start = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (haystack[start + i] != suffix[i]) return false;
        i += 1;
    }
    return true;
}

fn vecEndsWithLock(v: Vec<u8>): bool {
    return sliceEndsWith(v.asSlice(), ".lock");
}

fn stripTrailingLock(v: *Vec<u8>) {
    while (sliceEndsWith(v.asSlice(), ".lock")) {
        let k: usize = 0;
        while (k < 5) {
            * = v.pop();
            k += 1;
        }
    }
}

fn removeFirstByte(v: *Vec<u8>) {
    const n = v.len;
    if (n == 0) return;
    let slice = v.asMutSlice();
    let i: usize = 1;
    while (i < n) {
        slice[i - 1] = slice[i];
        i += 1;
    }
    * = v.pop();
}

fn isInvalidRefByte(b: u8): bool {
    if (b <= 0x1F || b == 0x7F) return true;
    return b == '\\' || b == '^' || b == ':' || b == '[' || b == '?' || b == ' ' || b == '~';
}

/// Assure the given `input` resembles a valid git tag name, which is returned unchanged on success.
/// Tag names are provided as names, like `v1.0` or `alpha-1`, without paths.
pub fn tagName(input: []const u8): TagNameResult {
    let res = tagNameInner(input, TagMode.Validate);
    defer res.deinit();
    if (!res.ok) {
        return TagNameResult.fromErr(res.err);
    }
    return TagNameResult.fromOk(input);
}

/// Validate or sanitize `input` according to `mode`.
///
/// Validation returns `okNone()` when `input` is valid, while sanitization returns the rebuilt name
/// in `okSome(buf)` even if it is identical to `input`. An error means validation failed.
pub fn tagNameInner(input: []const u8, mode: TagMode): TagInnerResult {
    const sanitize = mode == TagMode.Sanitize;
    let out = Vec<u8>.init();

    if (input.len == 0) {
        if (sanitize) {
            return TagInnerResult.okSome(out);
        } else {
            out.deinit();
            return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.Empty));
        }
    }

    if (input[input.len - 1] == '/' && !sanitize) {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.EndsWithSlash));
    }
    if (input[0] == '/' && !sanitize) {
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
                if (sliceEndsWith(input[component_start..component_end], ".lock")) {
                    if (sanitize) {
                        stripTrailingLock(&out);
                    } else {
                        out.deinit();
                        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.LockFileSuffix));
                    }
                }
            }

            if (sanitize) {
                // Like Git, replace the leading dot before stripping lock suffixes, preserving the component.
                if (byte_pos == 0 && b == '.') {
                    out.push('-');
                } else {
                    out.push(b);
                }
            }

            if (byte_pos == last) {
                const tail_start: usize = if (component_end + 1 <= input.len) component_end + 1 else input.len;
                if (sliceEndsWith(input[tail_start..input.len], ".lock")) {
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

    if (input.len > 0 && input[0] == '.') {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.StartsWithDot));
    }
    if (input.len > 0 && input[input.len - 1] == '.') {
        out.deinit();
        return TagInnerResult.fromErr(TagNameError.fromKind(TagNameErrorKind.EndsWithDot));
    }

    out.deinit();
    return TagInnerResult.okNone();
}
