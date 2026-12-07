// packages/gix-config-value/src/error.cp — Classified error types with input metadata
// Mirrors gix-error classification (Validation, NotFound, Overflow, OutOfRange, InvalidUtf8).

import { strEq } from "cap:ascii";

pub enum ErrorKind {
    None,
    Validation,
    NotFound,
    Overflow,
    OutOfRange,
    InvalidUtf8,
}

pub struct ConfigValueError {
    pub kind: ErrorKind = ErrorKind.None;
    pub message: []const u8 = "";
    pub input: ([]const u8)? = null;

    pub static fn none(): ConfigValueError {
        return ConfigValueError {
            kind: ErrorKind.None,
            message: "",
            input: null,
        };
    }

    pub static fn validation(msg: []const u8, input: ([]const u8)?): ConfigValueError {
        return ConfigValueError {
            kind: ErrorKind.Validation,
            message: msg,
            input: input,
        };
    }

    pub static fn notFound(msg: []const u8, input: ([]const u8)?): ConfigValueError {
        return ConfigValueError {
            kind: ErrorKind.NotFound,
            message: msg,
            input: input,
        };
    }

    pub static fn overflow(msg: []const u8, input: ([]const u8)?): ConfigValueError {
        return ConfigValueError {
            kind: ErrorKind.Overflow,
            message: msg,
            input: input,
        };
    }

    pub static fn outOfRange(msg: []const u8, input: ([]const u8)?): ConfigValueError {
        return ConfigValueError {
            kind: ErrorKind.OutOfRange,
            message: msg,
            input: input,
        };
    }

    pub static fn invalidUtf8(msg: []const u8, input: ([]const u8)?): ConfigValueError {
        return ConfigValueError {
            kind: ErrorKind.InvalidUtf8,
            message: msg,
            input: input,
        };
    }

    pub fn isNone(): bool {
        return _.kind == ErrorKind.None;
    }

    pub fn isValidation(): bool {
        return _.kind == ErrorKind.Validation;
    }

    pub fn isNotFound(): bool {
        return _.kind == ErrorKind.NotFound;
    }

    pub fn isOverflow(): bool {
        return _.kind == ErrorKind.Overflow;
    }

    pub fn isOutOfRange(): bool {
        return _.kind == ErrorKind.OutOfRange;
    }

    pub fn isInvalidUtf8(): bool {
        return _.kind == ErrorKind.InvalidUtf8;
    }

    pub fn eql(other: ConfigValueError): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (!strEq(_.message, other.message)) {
            return false;
        }
        if (a := _.input) {
            if (b := other.input) {
                return strEq(a, b);
            }
            return false;
        }
        return other.input == null;
    }
}
