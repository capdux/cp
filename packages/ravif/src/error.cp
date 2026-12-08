// Error types for `ravif` mirroring `crates.io/ravif@0.13.0/src/error.rs`.

pub struct EncodingErrorDetail {
    pub code: u32,
}

pub enum ErrorKind {
    None,
    TooFewPixels,
    Unsupported,
    EncodingError,
    InvalidParameter,
}

pub struct RavifError {
    pub kind: ErrorKind,
    pub msg: []const u8,
    pub detail: EncodingErrorDetail,

    pub static fn ok(): RavifError {
        return RavifError { kind: ErrorKind.None, msg: "", detail: EncodingErrorDetail { code: 0 } };
    }

    pub static fn tooFewPixels(): RavifError {
        return RavifError {
            kind: ErrorKind.TooFewPixels,
            msg: "Provided buffer is smaller than width * height",
            detail: EncodingErrorDetail { code: 0 },
        };
    }

    pub static fn unsupported(msg: []const u8): RavifError {
        return RavifError {
            kind: ErrorKind.Unsupported,
            msg: msg,
            detail: EncodingErrorDetail { code: 0 },
        };
    }

    pub static fn encodingError(code: u32): RavifError {
        return RavifError {
            kind: ErrorKind.EncodingError,
            msg: "Encoding error reported by AV1 encoder",
            detail: EncodingErrorDetail { code: code },
        };
    }

    pub static fn invalidParameter(msg: []const u8): RavifError {
        return RavifError {
            kind: ErrorKind.InvalidParameter,
            msg: msg,
            detail: EncodingErrorDetail { code: 0 },
        };
    }

    pub fn isOk(): bool {
        return _.kind == ErrorKind.None;
    }

    pub fn message(): []const u8 {
        return _.msg;
    }
}
