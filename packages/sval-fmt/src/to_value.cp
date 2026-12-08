// Adapt formatted text / callbacks into `sval::Stream` text events.
// Ported 1:1 from crates.io/sval_fmt@2.22.0 src/to_value.rs.

import {
    SvalResult,
    SvalError,
    svalOk,
    DynStream,
    SvalValue,
} from "../../sval/src/index.cp";
import { FmtResult, FmtError } from "./token_write.cp";

/// Callback that writes formatted chunks into a `StreamTextWriter`.
pub type FormatCallbackFn = fn(ctx: *anyopaque, tw: *StreamTextWriter): FmtResult;

/// Text writer adapter that forwards `writeStr` calls into `sval::DynStream.textFragmentComputed`.
pub struct StreamTextWriter {
    pub stream: *DynStream,

    pub static fn init(s: *DynStream): StreamTextWriter {
        return StreamTextWriter { stream: s };
    }

    pub fn writeStr(*_, s: []const u8): FmtResult {
        const r = _.stream.textFragmentComputed(s);
        if (!r.ok) return FmtResult.fail(FmtError.streamError());
        return FmtResult.success();
    }

    pub fn writeByte(*_, b: u8): FmtResult {
        const arr: [1]u8 = [b];
        return _.writeStr(arr[0..1]);
    }
}

/// Adapt a debug-formatted value (via callback or preformatted slice) into an `sval` value.
/// Mirrors `sval_fmt::DebugToValue`.
pub struct DebugToValue {
    pub ctx: *anyopaque,
    pub format_fn: FormatCallbackFn,

    pub static fn init(ctx: *anyopaque, format_fn: FormatCallbackFn): DebugToValue {
        return DebugToValue { ctx: ctx, format_fn: format_fn };
    }

    /// Stream this value into `s` as a `text_begin` / `text_fragment_computed`* / `text_end` sequence.
    pub fn streamTo(s: *DynStream): SvalResult {
        const r1 = s.textBegin(null);
        if (!r1.ok) return r1;
        let tw = StreamTextWriter.init(s);
        const r2 = _.format_fn(_.ctx, &tw);
        if (!r2.ok) return SvalResult.fail(SvalError.init());
        return s.textEnd();
    }
}

/// Adapt a display-formatted value (via callback or preformatted slice) into an `sval` value.
/// Mirrors `sval_fmt::DisplayToValue`.
pub struct DisplayToValue {
    pub ctx: *anyopaque,
    pub format_fn: FormatCallbackFn,

    pub static fn init(ctx: *anyopaque, format_fn: FormatCallbackFn): DisplayToValue {
        return DisplayToValue { ctx: ctx, format_fn: format_fn };
    }

    /// Stream this value into `s` as a `text_begin` / `text_fragment_computed`* / `text_end` sequence.
    pub fn streamTo(s: *DynStream): SvalResult {
        const r1 = s.textBegin(null);
        if (!r1.ok) return r1;
        let tw = StreamTextWriter.init(s);
        const r2 = _.format_fn(_.ctx, &tw);
        if (!r2.ok) return SvalResult.fail(SvalError.init());
        return s.textEnd();
    }
}

/// Stream a `DebugToValue` callback into an `sval::DynStream` (`sval_fmt::stream_debug`).
pub fn streamDebug(s: *DynStream, ctx: *anyopaque, format_fn: FormatCallbackFn): SvalResult {
    const adapter = DebugToValue.init(ctx, format_fn);
    return adapter.streamTo(s);
}

/// Stream a `DisplayToValue` callback into an `sval::DynStream` (`sval_fmt::stream_display`).
pub fn streamDisplay(s: *DynStream, ctx: *anyopaque, format_fn: FormatCallbackFn): SvalResult {
    const adapter = DisplayToValue.init(ctx, format_fn);
    return adapter.streamTo(s);
}

/// Stream a plain display string slice into an `sval::DynStream` as computed text fragments.
pub fn streamDisplayStr(s: *DynStream, text: []const u8): SvalResult {
    const r1 = s.textBegin(text.len);
    if (!r1.ok) return r1;
    const r2 = s.textFragmentComputed(text);
    if (!r2.ok) return r2;
    return s.textEnd();
}

/// Convenience helper: wrap an `SvalValue` so it can be streamed as formatted text
/// into another `sval::DynStream`.
pub fn streamSvalAsDisplay(s: *DynStream, value: SvalValue): SvalResult {
    const r1 = s.textBegin(null);
    if (!r1.ok) return r1;
    * = value;
    const r2 = svalOk();
    if (!r2.ok) return r2;
    return s.textEnd();
}
