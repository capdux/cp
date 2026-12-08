// Core Pear<I> input wrapper managing error emission, backtracking markers, and debugging.
// Mirrors crates.io/pear src/input/pear.rs.

const std = @import("std");
import { ParserInfo, Expected, ParseError, SpanContext, PearErr } from "./error.cp";
import { StrCursor, ByteCursor, Extent } from "./cursor.cp";
import { Text, TextFile, Span } from "./text.cp";
import { TreeDebugger } from "./debug.cp";

pub struct PearOptions {
    pub emitError: bool;
    pub debugger: (*TreeDebugger)?;

    pub static fn default(): PearOptions {
        return PearOptions{
            .emitError = true,
            .debugger = null,
        };
    }

    pub static fn withDebugger(dbg: *TreeDebugger): PearOptions {
        return PearOptions{
            .emitError = true,
            .debugger = dbg,
        };
    }
}

/// String-backed Pear parser state.
pub struct PearStr {
    pub cursor: StrCursor;
    pub filePath: string;
    pub emitError: bool;
    pub lastError: ParseError;
    pub lastMarker: usize;
    pub debugger: (*TreeDebugger)?;

    pub static fn from(source: string): PearStr {
        return PearStr{
            .cursor = StrCursor.init(source),
            .filePath = "",
            .emitError = true,
            .lastError = ParseError.none(),
            .lastMarker = 0,
            .debugger = null,
        };
    }

    pub static fn fromWithOptions(source: string, opts: PearOptions): PearStr {
        return PearStr{
            .cursor = StrCursor.init(source),
            .filePath = "",
            .emitError = opts.emitError,
            .lastError = ParseError.none(),
            .lastMarker = 0,
            .debugger = opts.debugger,
        };
    }

    pub static fn fromText(text: Text): PearStr {
        return PearStr{
            .cursor = text.cursor,
            .filePath = "",
            .emitError = true,
            .lastError = ParseError.none(),
            .lastMarker = text.cursor.pos,
            .debugger = null,
        };
    }

    pub static fn fromTextFile(tf: TextFile): PearStr {
        return PearStr{
            .cursor = tf.text.cursor,
            .filePath = tf.path,
            .emitError = true,
            .lastError = ParseError.none(),
            .lastMarker = tf.text.cursor.pos,
            .debugger = null,
        };
    }

    pub fn remaining(): string {
        return _.cursor.remaining();
    }

    pub fn remainingLen(): usize {
        return _.cursor.remainingLen();
    }

    pub fn isEmpty(): bool {
        return _.cursor.isEmpty();
    }

    pub fn offset(): usize {
        return _.cursor.offset();
    }

    pub fn mark(*_, info: ParserInfo): usize {
        const m = _.cursor.mark(info);
        _.lastMarker = m;
        return m;
    }

    pub fn rewindTo(*_, marker: usize) {
        _.cursor.rewindTo(marker);
    }

    pub fn spanFrom(marker: usize): Span {
        return Span.init(_.cursor.source, marker, _.cursor.pos);
    }

    pub fn extentFrom(marker: usize): Extent {
        return _.cursor.extentFrom(marker);
    }

    pub fn contextAt(marker: usize): SpanContext {
        let ctx = _.cursor.context(marker);
        ctx.file = _.filePath;
        return ctx;
    }

    pub fn enter(*_, info: ParserInfo) {
        if (dbg := _.debugger) {
            dbg.onEntry(info, _.cursor.pos);
        }
    }

    pub fn exit(*_, ok: bool) {
        if (dbg := _.debugger) {
            dbg.onExit(ok, _.cursor.pos);
        }
    }

    pub fn fail(*_, info: ParserInfo, expected: Expected, err: PearErr): PearErr {
        if (_.emitError) {
            _.lastError = ParseError.init(info, expected, _.contextAt(_.cursor.pos));
        } else {
            _.lastError = ParseError.init(info, Expected.elided(), null);
        }
        return err;
    }

    pub fn clearError(*_) {
        _.lastError = ParseError.none();
    }
}

/// Byte-slice-backed Pear parser state.
pub struct PearBytes {
    pub cursor: ByteCursor;
    pub emitError: bool;
    pub lastError: ParseError;
    pub lastMarker: usize;
    pub debugger: (*TreeDebugger)?;

    pub static fn from(data: []const u8): PearBytes {
        return PearBytes{
            .cursor = ByteCursor.init(data),
            .emitError = true,
            .lastError = ParseError.none(),
            .lastMarker = 0,
            .debugger = null,
        };
    }

    pub static fn fromWithOptions(data: []const u8, opts: PearOptions): PearBytes {
        return PearBytes{
            .cursor = ByteCursor.init(data),
            .emitError = opts.emitError,
            .lastError = ParseError.none(),
            .lastMarker = 0,
            .debugger = opts.debugger,
        };
    }

    pub fn remaining(): []const u8 {
        return _.cursor.remaining();
    }

    pub fn remainingLen(): usize {
        return _.cursor.remainingLen();
    }

    pub fn isEmpty(): bool {
        return _.cursor.isEmpty();
    }

    pub fn offset(): usize {
        return _.cursor.offset();
    }

    pub fn mark(*_, info: ParserInfo): usize {
        const m = _.cursor.mark(info);
        _.lastMarker = m;
        return m;
    }

    pub fn rewindTo(*_, marker: usize) {
        _.cursor.rewindTo(marker);
    }

    pub fn enter(*_, info: ParserInfo) {
        if (dbg := _.debugger) {
            dbg.onEntry(info, _.cursor.pos);
        }
    }

    pub fn exit(*_, ok: bool) {
        if (dbg := _.debugger) {
            dbg.onExit(ok, _.cursor.pos);
        }
    }

    pub fn fail(*_, info: ParserInfo, expected: Expected, err: PearErr): PearErr {
        if (_.emitError) {
            _.lastError = ParseError.init(info, expected, _.cursor.context(_.cursor.pos));
        } else {
            _.lastError = ParseError.init(info, Expected.elided(), null);
        }
        return err;
    }
}
