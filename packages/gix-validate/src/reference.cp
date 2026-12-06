// Git reference name validation and sanitization.
// 1:1 port of `gix-validate/src/reference.rs`.

import { Vec } from "cap:collections";
import {
    ClassificationMarker,
    TagNameErrorKind,
    TagNameError,
    TagMode,
    TagInnerResult,
    tagNameInner,
} from "./tag.cp";

/// The error kind used in `referenceName()`, `referenceBranchName()`, and `referenceNamePartial()`.
/// Mirrors `gix_validate::reference::name::Error`.
pub enum ReferenceNameErrorKind {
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
    SomeLowercase,
    Reserved,
}

/// The error returned by reference name validation functions.
/// Mirrors `gix_validate::reference::name::Error`.
pub struct ReferenceNameError {
    pub kind: ReferenceNameErrorKind = ReferenceNameErrorKind.Empty;
    pub invalid_byte: u8 = 0;
    pub reserved_name: []const u8 = "";

    /// Construct from a `TagNameError` (`impl From<tag::name::Error> for reference::name::Error`).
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
        return ReferenceNameError {
            kind: k,
            invalid_byte: e.invalid_byte,
            reserved_name: "",
        };
    }

    /// Construct a `SomeLowercase` error.
    pub static fn someLowercase(): ReferenceNameError {
        return ReferenceNameError {
            kind: ReferenceNameErrorKind.SomeLowercase,
            invalid_byte: 0,
            reserved_name: "",
        };
    }

    /// Construct a `Reserved` error with the offending name.
    pub static fn reserved(ref_name: []const u8): ReferenceNameError {
        return ReferenceNameError {
            kind: ReferenceNameErrorKind.Reserved,
            invalid_byte: 0,
            reserved_name: ref_name,
        };
    }

    /// Return the human-readable error message matching `std::fmt::Display`.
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

    /// Classification source mirroring `std::error::Error::source()`.
    pub fn classification(): ClassificationMarker {
        return ClassificationMarker.Validation;
    }

    /// Returns `true` as all errors in `gix-validate` are validation errors.
    pub fn isValidation(): bool {
        return true;
    }
}

/// Result of validating a reference name (`Result<&BStr, reference::name::Error>`).
pub struct ReferenceNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: ReferenceNameError = ReferenceNameError {};

    pub static fn fromOk(val: []const u8): ReferenceNameResult {
        return ReferenceNameResult {
            ok: true,
            value: val,
            err: ReferenceNameError {},
        };
    }

    pub static fn fromErr(e: ReferenceNameError): ReferenceNameResult {
        return ReferenceNameResult {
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

enum ReferenceMode {
    Complete,
    Partial,
    /// Like Partial, but instead of failing, a sanitized version is returned.
    PartialSanitize,
}

struct ReferenceInnerResult {
    ok: bool = false;
    has_sanitized: bool = false;
    sanitized: Vec<u8> = Vec<u8>.init();
    err: ReferenceNameError = ReferenceNameError {};

    fn deinit(*_) {
        _.sanitized.deinit();
    }
}

fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn containsByte(haystack: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) return true;
        i += 1;
    }
    return false;
}

fn allUppercaseOrUnderscore(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        const is_upper = (c >= 'A' && c <= 'Z');
        if (!is_upper && c != '_') return false;
        i += 1;
    }
    return true;
}

fn validateReference(path: []const u8, mode: ReferenceMode): ReferenceInnerResult {
    const tag_mode = if (mode == ReferenceMode.PartialSanitize) TagMode.Sanitize else TagMode.Validate;
    let inner = tagNameInner(path, tag_mode);
    if (!inner.ok) {
        const err = ReferenceNameError.fromTagError(inner.err);
        inner.deinit();
        return ReferenceInnerResult {
            ok: false,
            has_sanitized: false,
            sanitized: Vec<u8>.init(),
            err: err,
        };
    }

    // `@` alone is shorthand for `HEAD` in revspecs, so Git refuses it as a reference name.
    // Git substitutes it with `-` when sanitizing it, which is what we do here too. Note that `@` stays
    // valid as a component, which is why `refs/heads/@` and a tag named `@` are both fine.
    const current_slice = if (inner.has_sanitized) inner.sanitized.asSlice() else path;
    if (bytesEqual(current_slice, "@")) {
        if (inner.has_sanitized) {
            let ms = inner.sanitized.asMutSlice();
            ms[0] = '-';
        } else {
            inner.deinit();
            return ReferenceInnerResult {
                ok: false,
                has_sanitized: false,
                sanitized: Vec<u8>.init(),
                err: ReferenceNameError.reserved(path),
            };
        }
    }

    if (mode == ReferenceMode.Complete) {
        const check_slice = if (inner.has_sanitized) inner.sanitized.asSlice() else path;
        const saw_slash = containsByte(check_slice, '/');
        if (!saw_slash && !allUppercaseOrUnderscore(check_slice)) {
            inner.deinit();
            return ReferenceInnerResult {
                ok: false,
                has_sanitized: false,
                sanitized: Vec<u8>.init(),
                err: ReferenceNameError.someLowercase(),
            };
        }
    }

    return ReferenceInnerResult {
        ok: true,
        has_sanitized: inner.has_sanitized,
        sanitized: inner.sanitized,
        err: ReferenceNameError {},
    };
}

/// Validate a reference name running all the tests in the book. This disallows lower-case references like `lower`,
/// but also allows ones like `HEAD`, and `refs/lower`.
pub fn referenceName(path: []const u8): ReferenceNameResult {
    let res = validateReference(path, ReferenceMode.Complete);
    defer res.deinit();
    if (!res.ok) {
        return ReferenceNameResult.fromErr(res.err);
    }
    return ReferenceNameResult.fromOk(path);
}

/// Validate a reference name for use as a local branch.
///
/// This is like `referenceName()`, but also rejects `refs/heads/HEAD`, matching Git's branch-specific validation.
pub fn referenceBranchName(path: []const u8): ReferenceNameResult {
    const res = referenceName(path);
    if (!res.ok) {
        return res;
    }
    if (bytesEqual(res.value, "refs/heads/HEAD")) {
        return ReferenceNameResult.fromErr(ReferenceNameError.reserved(path));
    }
    return res;
}

/// Validate a partial reference name. As it is assumed to be partial, names like `some-name` are allowed
/// even though these would be disallowed when using `referenceName()`.
pub fn referenceNamePartial(path: []const u8): ReferenceNameResult {
    let res = validateReference(path, ReferenceMode.Partial);
    defer res.deinit();
    if (!res.ok) {
        return ReferenceNameResult.fromErr(res.err);
    }
    return ReferenceNameResult.fromOk(path);
}

/// Sanitize `path` into a nonempty partial reference name which would also pass `referenceNamePartial()`.
///
/// Return `-` if `path` is empty or sanitization leaves no name, as with input consisting only of `/` separators.
/// This fallback is specific to Gitoxide: Git's sanitizer does not replace empty results. It ensures callers
/// always receive a nonempty valid name without needing to handle an empty result themselves.
pub fn referenceNamePartialOrSanitize(path: []const u8): Vec<u8> {
    let res = validateReference(path, ReferenceMode.PartialSanitize);
    let out = res.sanitized;
    if (out.len == 0) {
        out.push('-');
    }
    return out;
}
