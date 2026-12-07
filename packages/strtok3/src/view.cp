// Bounded sub-view over a parent Tokenizer (lib/TokenizerView.js)
const std = @import("std");
import { StringEncoding } from "token-types";
import { StrtokError, FileInfo, ReadBufferOptions } from "./errors.cp";
import { Tokenizer } from "./tokenizers.cp";

/// Bounded window into a parent Tokenizer.
/// Enforces TokenizerBoundaryError on any out-of-bounds read, peek, ignore, or setPosition.
export struct TokenizerView {
    source: *Tokenizer,
    start: usize,
    size: usize,
    file_info: FileInfo,
    closed: bool,
    closed_position: usize,
    busy: bool,

    pub static fn init(source: *Tokenizer, length: usize): !TokenizerView {
        const src_pos = source.position();
        if (src_pos > std.math.maxInt(usize) - length) {
            return StrtokError.InvalidPosition;
        }
        return TokenizerView {
            source: source,
            start: src_pos,
            size: length,
            file_info: FileInfo { size: length },
            closed: false,
            closed_position: 0,
            busy: false,
        };
    }

    pub fn position(): usize {
        if (_.closed) return _.closed_position;
        const src_pos = _.source.position();
        return if (src_pos >= _.start) src_pos - _.start else 0;
    }

    pub fn remaining(): usize {
        const pos = _.position();
        return if (pos <= _.size) _.size - pos else 0;
    }

    pub fn supportsRandomAccess(): bool {
        return _.source.supportsRandomAccess();
    }

    fn assertAvailable(): !void {
        if (_.closed) return StrtokError.ViewClosed;
        if (_.busy) return StrtokError.ViewBusy;
    }

    fn translateRange(length: usize, pos: usize): !usize {
        if (pos > _.size || length > _.size - pos) {
            return StrtokError.TokenizerBoundaryExceeded;
        }
        if (!_.supportsRandomAccess() && pos < _.position()) {
            return StrtokError.BackwardPositionNotSupported;
        }
        return _.start + pos;
    }

    pub fn createView(*_, length: usize): !TokenizerView {
        try _.assertAvailable();
        * = try _.translateRange(length, _.position());
        return try TokenizerView.init(_.source, length);
    }

    pub fn readBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        try _.assertAvailable();
        const length = options.length ?? out.len;
        const pos = options.position ?? _.position();
        if (length > out.len) return StrtokError.TargetBufferTooSmall;
        const abs_pos = try _.translateRange(length, pos);
        _.busy = true;
        defer { _.busy = false; }
        return try _.source.readBuffer(out, ReadBufferOptions {
            length: length,
            position: abs_pos,
            may_be_less: options.may_be_less,
        });
    }

    pub fn peekBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        try _.assertAvailable();
        const length = options.length ?? out.len;
        const pos = options.position ?? _.position();
        if (length > out.len) return StrtokError.TargetBufferTooSmall;
        const abs_pos = try _.translateRange(length, pos);
        _.busy = true;
        defer { _.busy = false; }
        return try _.source.peekBuffer(out, ReadBufferOptions {
            length: length,
            position: abs_pos,
            may_be_less: options.may_be_less,
        });
    }

    pub fn setPosition(*_, pos: usize): !void {
        try _.assertAvailable();
        if (!_.supportsRandomAccess()) return StrtokError.RandomAccessNotSupported;
        const abs_pos = try _.translateRange(0, pos);
        try _.source.setPosition(abs_pos);
    }

    pub fn ignore(*_, length: usize): !usize {
        try _.assertAvailable();
        * = try _.translateRange(length, _.position());
        _.busy = true;
        defer { _.busy = false; }
        return try _.source.ignore(length);
    }

    /// Advances the view to its end, verifying that the final byte is reachable.
    pub fn consumeRemainder(*_): !usize {
        try _.assertAvailable();
        const rem = _.remaining();
        const end = (try _.translateRange(rem, _.position())) + rem;
        _.busy = true;
        defer { _.busy = false; }
        if (rem == 0) return 0;
        if (_.supportsRandomAccess()) {
            let probe: [1]u8 = undefined;
            const n = try _.source.peekBuffer(&probe, ReadBufferOptions {
                length: 1,
                position: end - 1,
                may_be_less: true,
            });
            if (n != 1) return StrtokError.EndOfStream;
            try _.source.setPosition(end);
            return rem;
        }
        const ignored = try _.source.ignore(rem);
        if (ignored != rem) return StrtokError.EndOfStream;
        return rem;
    }

    pub fn readUint8(*_, pos: usize?): !u8 {
        try _.assertAvailable();
        const abs_pos = try _.translateRange(1, pos ?? _.position());
        return try _.source.readUint8(abs_pos);
    }

    pub fn readUint16BE(*_, pos: usize?): !u16 {
        try _.assertAvailable();
        const abs_pos = try _.translateRange(2, pos ?? _.position());
        return try _.source.readUint16BE(abs_pos);
    }

    pub fn readUint32BE(*_, pos: usize?): !u32 {
        try _.assertAvailable();
        const abs_pos = try _.translateRange(4, pos ?? _.position());
        return try _.source.readUint32BE(abs_pos);
    }

    pub fn readUint32LE(*_, pos: usize?): !u32 {
        try _.assertAvailable();
        const abs_pos = try _.translateRange(4, pos ?? _.position());
        return try _.source.readUint32LE(abs_pos);
    }

    pub fn readString(*_, allocator: std.mem.Allocator, len: usize, encoding: StringEncoding, pos: usize?): ![]u8 {
        try _.assertAvailable();
        const abs_pos = try _.translateRange(len, pos ?? _.position());
        return try _.source.readString(allocator, len, encoding, abs_pos);
    }

    /// Releases this view without closing or aborting the borrowed source.
    pub fn close(*_): !void {
        if (_.closed) return;
        if (_.busy) return StrtokError.ViewBusy;
        _.closed_position = _.position();
        _.closed = true;
    }

    /// Explicit cancellation propagates to the shared source.
    pub fn abort(*_) {
        if (_.closed) return;
        _.source.abort();
        _.closed_position = _.position();
        _.closed = true;
    }
}

export fn createTokenizerView(source: *Tokenizer, length: usize): !TokenizerView {
    return try TokenizerView.init(source, length);
}
