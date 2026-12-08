// Type definitions for CP

import { SvalValue, Token, stream } from "../../sval/src/index.cp";
import { NUMBER, ATOM, PUNCT, IDENT, TEXT, WS, isFmtTag, fmtTagKindName } from "./tags.cp";
import { FmtErrorKind, FmtError, FmtResult, EscapeEmitFn, writeEscapeDebug, TokenWriteHooks, DynTokenWrite, PlainWrite, TaggedSpan, RecordingTokenWrite } from "./token_write.cp";
import { FmtWriter } from "./writer.cp";
import { FormatCallbackFn, StreamTextWriter, DebugToValue, DisplayToValue, streamDebug, streamDisplay, streamDisplayStr } from "./to_value.cp";
export class OwnedFmtResult {
    ok: bool,
    data: ([]u8)?,
    err: FmtError,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asStr(): &[]u8;
}

export class FmtBufResult {
    ok: bool,
    slice: &[]u8,
    err: FmtError,
    fn success(slice: &[]u8): FmtBufResult;
    fn fail(err: FmtError): FmtBufResult;
}

export class ToFmt {
    value: SvalValue,
    fn init(value: SvalValue): ToFmt;
    fn formatToTokenWrite(out: DynTokenWrite): FmtResult;
    fn toString(allocator: std.mem.Allocator): OwnedFmtResult;
    fn formatDisplay(allocator: std.mem.Allocator): OwnedFmtResult;
}

export fn streamToTokenWrite(out: DynTokenWrite, value: SvalValue): FmtResult;
export fn streamToWrite(pw: &mut PlainWrite, value: SvalValue): FmtResult;
export fn streamToFmt(pw: &mut PlainWrite, value: SvalValue): FmtResult;
export fn streamToString(allocator: std.mem.Allocator, value: SvalValue): OwnedFmtResult;
export fn streamToBuf(allocator: std.mem.Allocator, value: SvalValue, out_buf: []u8): FmtBufResult;
export fn streamTokensToTokenWrite(out: DynTokenWrite, tokens: &[]Token): FmtResult;
export fn streamTokensToString(allocator: std.mem.Allocator, tokens: &[]Token): OwnedFmtResult;
