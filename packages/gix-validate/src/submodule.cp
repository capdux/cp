// Git submodule name validation.
// 1:1 port of `gix-validate/src/submodule.rs`.

import { ClassificationMarker } from "./tag.cp";

/// The error kind used in `submoduleName()`.
/// Mirrors `gix_validate::submodule::name::Error`.
pub enum SubmoduleNameErrorKind {
    Empty,
    NulByte,
    ParentComponent,
}

/// The error returned by `submoduleName()`.
/// Mirrors `gix_validate::submodule::name::Error`.
pub struct SubmoduleNameError {
    pub kind: SubmoduleNameErrorKind = SubmoduleNameErrorKind.Empty;

    /// Construct a `SubmoduleNameError` from a kind.
    pub static fn fromKind(k: SubmoduleNameErrorKind): SubmoduleNameError {
        return SubmoduleNameError { kind: k };
    }

    /// Return the human-readable error message matching `std::fmt::Display`.
    pub fn displayMessage(): string {
        match (_.kind) {
            SubmoduleNameErrorKind.Empty => return "Submodule names cannot be empty",
            SubmoduleNameErrorKind.NulByte => return "Submodule names cannot contain NUL bytes",
            SubmoduleNameErrorKind.ParentComponent => return "Submodules names must not contains '..'",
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

/// Result of validating a submodule name (`Result<&BStr, submodule::name::Error>`).
pub struct SubmoduleNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: SubmoduleNameError = SubmoduleNameError {};

    pub static fn fromOk(val: []const u8): SubmoduleNameResult {
        return SubmoduleNameResult {
            ok: true,
            value: val,
            err: SubmoduleNameError {},
        };
    }

    pub static fn fromErr(e: SubmoduleNameError): SubmoduleNameResult {
        return SubmoduleNameResult {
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

/// Return the original `sub_name` if it is valid, or the respective error indicating what was wrong with it.
/// Empty names, NUL bytes, and parent path components are rejected.
pub fn submoduleName(sub_name: []const u8): SubmoduleNameResult {
    if (sub_name.len == 0) {
        return SubmoduleNameResult.fromErr(SubmoduleNameError.fromKind(SubmoduleNameErrorKind.Empty));
    }

    let i: usize = 0;
    while (i < sub_name.len) {
        if (sub_name[i] == 0) {
            return SubmoduleNameResult.fromErr(SubmoduleNameError.fromKind(SubmoduleNameErrorKind.NulByte));
        }
        i += 1;
    }

    // Split on '/' or '\' and check if any component equals ".."
    let comp_start: usize = 0;
    let pos: usize = 0;
    while (pos <= sub_name.len) {
        const at_sep = (pos == sub_name.len) || (sub_name[pos] == '/') || (sub_name[pos] == '\\');
        if (at_sep) {
            const comp_len = pos - comp_start;
            if (comp_len == 2 && sub_name[comp_start] == '.' && sub_name[comp_start + 1] == '.') {
                return SubmoduleNameResult.fromErr(SubmoduleNameError.fromKind(SubmoduleNameErrorKind.ParentComponent));
            }
            comp_start = pos + 1;
        }
        pos += 1;
    }

    return SubmoduleNameResult.fromOk(sub_name);
}
