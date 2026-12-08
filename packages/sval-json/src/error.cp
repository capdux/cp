// Error types for sval-json serialization.
// Ported 1:1 from crates.io/sval_json@2.22.0 src/error.rs.

/// Kind of error encountered while formatting a value as JSON.
pub enum JsonErrorKind {
    None,
    InvalidKey,
    BufferOverflow,
    Generic,
}

/// An error encountered while writing JSON (`sval_json::Error`).
pub struct JsonError {
    pub kind: JsonErrorKind,
    pub msg: []const u8,

    pub static fn none(): JsonError {
        return JsonError {
            kind: JsonErrorKind.None,
            msg: "",
        };
    }

    pub static fn invalidKey(): JsonError {
        return JsonError {
            kind: JsonErrorKind.InvalidKey,
            msg: "keys in JSON maps must be strings or numbers",
        };
    }

    pub static fn generic(): JsonError {
        return JsonError {
            kind: JsonErrorKind.Generic,
            msg: "an error occurred while formatting JSON",
        };
    }

    pub static fn bufferOverflow(): JsonError {
        return JsonError {
            kind: JsonErrorKind.BufferOverflow,
            msg: "output buffer capacity exceeded",
        };
    }

    pub fn isInvalidKey(): bool {
        return _.kind == JsonErrorKind.InvalidKey;
    }

    pub fn isGeneric(): bool {
        return _.kind == JsonErrorKind.Generic;
    }

    pub fn description(): []const u8 {
        return _.msg;
    }

    pub fn eql(other: JsonError): bool {
        return _.kind == other.kind;
    }
}

/// Result of formatting JSON into a buffer or owned byte slice.
pub struct JsonWriteResult {
    pub ok: bool,
    pub data: []const u8,
    pub err: JsonError,

    pub static fn success(data: []const u8): JsonWriteResult {
        return JsonWriteResult {
            ok: true,
            data: data,
            err: JsonError.none(),
        };
    }

    pub static fn fail(e: JsonError): JsonWriteResult {
        return JsonWriteResult {
            ok: false,
            data: "",
            err: e,
        };
    }
}
