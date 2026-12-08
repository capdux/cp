// Streaming error and result types for sval.
// Ported 1:1 from crates.io/sval@2.22.0 src/result.rs.

/// Category of streaming failure.
pub enum SvalErrorKind {
    None,
    StreamError,
    InvalidState,
    InvalidNumber,
    InvalidUtf8,
    BufferOverflow,
    Unsupported,
    IoError,
    Custom,
}

/// An error encountered while streaming a value.
///
/// Matches `sval::Error` with optional diagnostic kind and message for CP ergonomics.
pub struct SvalError {
    pub kind: SvalErrorKind,
    pub msg: []const u8,

    /// Construct a generic streaming error (`sval::Error::new()`).
    pub static fn init(): SvalError {
        return SvalError {
            kind: SvalErrorKind.StreamError,
            msg: "an error occurred while streaming",
        };
    }

    /// Construct an error with a specific kind and static message.
    pub static fn withKind(kind: SvalErrorKind, msg: []const u8): SvalError {
        return SvalError {
            kind: kind,
            msg: msg,
        };
    }

    /// Construct a custom error with a static message.
    pub static fn custom(msg: []const u8): SvalError {
        return SvalError {
            kind: SvalErrorKind.Custom,
            msg: msg,
        };
    }

    /// Construct an unsupported-operation error.
    pub static fn unsupported(msg: []const u8): SvalError {
        return SvalError {
            kind: SvalErrorKind.Unsupported,
            msg: msg,
        };
    }

    /// Construct an invalid-state error.
    pub static fn invalidState(msg: []const u8): SvalError {
        return SvalError {
            kind: SvalErrorKind.InvalidState,
            msg: msg,
        };
    }

    /// Construct a buffer-overflow error.
    pub static fn bufferOverflow(): SvalError {
        return SvalError {
            kind: SvalErrorKind.BufferOverflow,
            msg: "output buffer capacity exceeded",
        };
    }

    /// Return the human-readable description of this error.
    pub fn description(): []const u8 {
        return _.msg;
    }

    /// Compare two errors for equality by kind.
    pub fn eql(other: SvalError): bool {
        return _.kind == other.kind;
    }
}

/// Generic streaming result (`sval::Result`).
pub struct SvalResult {
    pub ok: bool,
    pub err: SvalError,

    pub static fn success(): SvalResult {
        return SvalResult {
            ok: true,
            err: SvalError {
                kind: SvalErrorKind.None,
                msg: "",
            },
        };
    }

    pub static fn fail(e: SvalError): SvalResult {
        return SvalResult {
            ok: false,
            err: e,
        };
    }

    pub static fn failDefault(): SvalResult {
        return SvalResult.fail(SvalError.init());
    }

    pub static fn failMsg(msg: []const u8): SvalResult {
        return SvalResult.fail(SvalError.custom(msg));
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Convenience helper mirroring `sval::error()`.
pub fn svalErr(): SvalResult {
    return SvalResult.failDefault();
}

/// Convenience helper returning an OK streaming result.
pub fn svalOk(): SvalResult {
    return SvalResult.success();
}
