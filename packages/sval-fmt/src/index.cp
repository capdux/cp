// Source: crates.io/sval_fmt@2.22.0 (https://github.com/sval-rs/sval, Apache-2.0 OR MIT) | Upstream LOC: 1338 -> CP LOC: 1481 (110.7%)
//
// Treat any `sval::SvalValue` as a Rust `Debug`-like formatted string or `TokenWrite` stream.
// Ported 1:1 from crates.io/sval_fmt@2.22.0 (lib.rs, to_fmt.rs, to_write.rs, to_string.rs).

import {
    SvalValue,
    Token,
    stream,
} from "../../sval/src/index.cp";
import { NUMBER, ATOM, PUNCT, IDENT, TEXT, WS, isFmtTag, fmtTagKindName } from "./tags.cp";
import {
    FmtErrorKind,
    FmtError,
    FmtResult,
    EscapeEmitFn,
    writeEscapeDebug,
    TokenWriteHooks,
    DynTokenWrite,
    PlainWrite,
    TaggedSpan,
    RecordingTokenWrite,
} from "./token_write.cp";
import { FmtWriter } from "./writer.cp";
import {
    FormatCallbackFn,
    StreamTextWriter,
    DebugToValue,
    DisplayToValue,
    streamDebug,
    streamDisplay,
    streamDisplayStr,
} from "./to_value.cp";

const std = @import("std");

export {
    NUMBER,
    ATOM,
    PUNCT,
    IDENT,
    TEXT,
    WS,
    isFmtTag,
    fmtTagKindName,
    FmtErrorKind,
    FmtError,
    FmtResult,
    EscapeEmitFn,
    writeEscapeDebug,
    TokenWriteHooks,
    DynTokenWrite,
    PlainWrite,
    TaggedSpan,
    RecordingTokenWrite,
    FmtWriter,
    FormatCallbackFn,
    StreamTextWriter,
    DebugToValue,
    DisplayToValue,
    streamDebug,
    streamDisplay,
    streamDisplayStr,
};

/// Owned formatted string result returned by `streamToString` and `streamTokensToString`.
pub struct OwnedFmtResult {
    pub ok: bool,
    pub data: ([]u8)?,
    pub err: FmtError,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        if (_.data != null) {
            unsafe { _.allocator.free(_.data.?); }
            _.data = null;
        }
    }

    pub fn asStr(): []const u8 {
        if (_.data != null) {
            return _.data.?;
        }
        return "";
    }
}

/// Result of formatting a value into a caller-provided byte buffer.
pub struct FmtBufResult {
    pub ok: bool,
    pub slice: []const u8,
    pub err: FmtError,

    pub static fn success(slice: []const u8): FmtBufResult {
        return FmtBufResult { ok: true, slice: slice, err: FmtError.none() };
    }

    pub static fn fail(err: FmtError): FmtBufResult {
        return FmtBufResult { ok: false, slice: "", err: err };
    }
}

/// Wrapper adapting an `sval::SvalValue` for `Debug` / `Display` formatting (`sval_fmt::ToFmt`).
pub struct ToFmt {
    pub value: SvalValue,

    pub static fn init(value: SvalValue): ToFmt {
        return ToFmt { value: value };
    }

    /// Format into a `DynTokenWrite`.
    pub fn formatToTokenWrite(out: DynTokenWrite): FmtResult {
        return streamToTokenWrite(out, _.value);
    }

    /// Format into an owned UTF-8 string.
    pub fn toString(allocator: std.mem.Allocator): OwnedFmtResult {
        return streamToString(allocator, _.value);
    }

    /// Format with infallible fallback (`<fmt write error>` on failure, matching `Display for ToFmt`).
    pub fn formatDisplay(allocator: std.mem.Allocator): OwnedFmtResult {
        const res = streamToString(allocator, _.value);
        if (res.ok) return res;
        let pw = PlainWrite.init(allocator);
        * = pw.writeStr("<");
        * = pw.writeStr(res.err.message());
        * = pw.writeStr(">");
        const owned = pw.toOwnedSlice() catch {
            pw.deinit();
            return OwnedFmtResult {
                ok: false,
                data: null,
                err: FmtError.bufferOverflow(),
                allocator: allocator,
            };
        };
        return OwnedFmtResult {
            ok: true,
            data: owned,
            err: FmtError.none(),
            allocator: allocator,
        };
    }
}

/// Format an `sval::SvalValue` into a `DynTokenWrite` (`sval_fmt::stream_to_token_write`).
pub fn streamToTokenWrite(out: DynTokenWrite, value: SvalValue): FmtResult {
    let writer = FmtWriter.init(out);
    let ds = writer.asStream();
    const r = stream(&ds, value);
    if (!r.ok) {
        return FmtResult.fail(FmtError.streamError());
    }
    return FmtResult.success();
}

/// Format an `sval::SvalValue` into a `PlainWrite` (`sval_fmt::stream_to_write` / `stream_to_fmt`).
pub fn streamToWrite(pw: *PlainWrite, value: SvalValue): FmtResult {
    return streamToTokenWrite(pw.asTokenWrite(), value);
}

/// Alias for `streamToWrite` mirroring `sval_fmt::stream_to_fmt`.
pub fn streamToFmt(pw: *PlainWrite, value: SvalValue): FmtResult {
    return streamToWrite(pw, value);
}

/// Format an `sval::SvalValue` into a newly allocated Rust `Debug`-like UTF-8 string
/// (`sval_fmt::stream_to_string`).
pub fn streamToString(allocator: std.mem.Allocator, value: SvalValue): OwnedFmtResult {
    let pw = PlainWrite.init(allocator);
    const r = streamToWrite(&pw, value);
    if (!r.ok) {
        pw.deinit();
        return OwnedFmtResult {
            ok: false,
            data: null,
            err: r.err,
            allocator: allocator,
        };
    }
    const owned = pw.toOwnedSlice() catch {
        pw.deinit();
        return OwnedFmtResult {
            ok: false,
            data: null,
            err: FmtError.bufferOverflow(),
            allocator: allocator,
        };
    };
    return OwnedFmtResult {
        ok: true,
        data: owned,
        err: FmtError.none(),
        allocator: allocator,
    };
}

/// Format an `sval::SvalValue` into a caller-provided fixed byte buffer.
pub fn streamToBuf(allocator: std.mem.Allocator, value: SvalValue, out_buf: []u8): FmtBufResult {
    let pw = PlainWrite.init(allocator);
    defer pw.deinit();
    const r = streamToWrite(&pw, value);
    if (!r.ok) {
        return FmtBufResult.fail(r.err);
    }
    const bytes = pw.asStr();
    if (bytes.len > out_buf.len) {
        return FmtBufResult.fail(FmtError.bufferOverflow());
    }
    let i: usize = 0;
    while (i < bytes.len) {
        out_buf[i] = bytes[i];
        i += 1;
    }
    return FmtBufResult.success(out_buf[0..bytes.len]);
}

/// Format a recorded slice of `sval::Token`s into a `DynTokenWrite`.
pub fn streamTokensToTokenWrite(out: DynTokenWrite, tokens: []const Token): FmtResult {
    let writer = FmtWriter.init(out);
    let ds = writer.asStream();
    const r = ds.replayTokens(tokens);
    if (!r.ok) {
        return FmtResult.fail(FmtError.streamError());
    }
    return FmtResult.success();
}

/// Format a recorded slice of `sval::Token`s into a newly allocated UTF-8 string.
pub fn streamTokensToString(allocator: std.mem.Allocator, tokens: []const Token): OwnedFmtResult {
    let pw = PlainWrite.init(allocator);
    const r = streamTokensToTokenWrite(pw.asTokenWrite(), tokens);
    if (!r.ok) {
        pw.deinit();
        return OwnedFmtResult {
            ok: false,
            data: null,
            err: r.err,
            allocator: allocator,
        };
    }
    const owned = pw.toOwnedSlice() catch {
        pw.deinit();
        return OwnedFmtResult {
            ok: false,
            data: null,
            err: FmtError.bufferOverflow(),
            allocator: allocator,
        };
    };
    return OwnedFmtResult {
        ok: true,
        data: owned,
        err: FmtError.none(),
        allocator: allocator,
    };
}
