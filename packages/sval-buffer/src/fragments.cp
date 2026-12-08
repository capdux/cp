// Contiguous text & binary fragment buffers (`TextBuf`, `BinaryBuf`, `TextCollector`, `BinaryCollector`).

const std = @import("std");
import {
    SvalResult,
    SvalError,
    svalOk,
    svalErr,
    Token,
    TokenKind,
    StreamCaps,
    DynStream,
} from "sval";
import { BufferError } from "./error.cp";

/// Storage mode for `FragmentBuf`: starts empty/borrowed without heap allocation,
/// promoting to an owned `ArrayList(u8)` only when multiple fragments or computed
/// fragments are pushed.
pub enum FragmentStorageMode {
    Empty,
    Borrowed,
    Owned,
}

/// Buffer text fragments into a single contiguous UTF-8 string (`sval_buffer::TextBuf`).
pub struct TextBuf {
    pub mode: FragmentStorageMode,
    pub borrowed: []const u8,
    pub owned: std.ArrayList(u8),
    pub allow_alloc: bool,

    pub static fn init(): TextBuf {
        return TextBuf {
            mode: FragmentStorageMode.Empty,
            borrowed: "",
            owned: std.ArrayList(u8).empty,
            allow_alloc: true,
        };
    }

    pub static fn initNoAlloc(): TextBuf {
        return TextBuf {
            mode: FragmentStorageMode.Empty,
            borrowed: "",
            owned: std.ArrayList(u8).empty,
            allow_alloc: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.owned.deinit(alloc);
        _.mode = FragmentStorageMode.Empty;
        _.borrowed = "";
    }

    /// Clears the buffer so it can be reused.
    pub fn clear(*_) {
        _.owned.clearRetainingCapacity();
        _.borrowed = "";
        _.mode = FragmentStorageMode.Empty;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn len(): usize {
        return switch (_.mode) {
            FragmentStorageMode.Empty => 0,
            FragmentStorageMode.Borrowed => _.borrowed.len,
            FragmentStorageMode.Owned => _.owned.items.len,
        };
    }

    pub fn isOwned(): bool {
        return _.mode == FragmentStorageMode.Owned;
    }

    /// Returns the borrowed slice if the buffer has not allocated an owned copy.
    pub fn asBorrowedStr(): ([]const u8)? {
        return switch (_.mode) {
            FragmentStorageMode.Empty => "",
            FragmentStorageMode.Borrowed => _.borrowed,
            FragmentStorageMode.Owned => null,
        };
    }

    /// Returns the buffered text as a contiguous slice.
    pub fn asStr(): []const u8 {
        return switch (_.mode) {
            FragmentStorageMode.Empty => "",
            FragmentStorageMode.Borrowed => _.borrowed,
            FragmentStorageMode.Owned => _.owned.items,
        };
    }

    fn promoteToOwned(*_, alloc: std.mem.Allocator, method: []const u8): BufferError? {
        if (_.mode == FragmentStorageMode.Owned) return null;
        if (!_.allow_alloc) return BufferError.noAlloc(method);
        _.owned.clearRetainingCapacity();
        if (_.mode == FragmentStorageMode.Borrowed && _.borrowed.len > 0) {
            _.owned.appendSlice(alloc, _.borrowed) catch return BufferError.outOfMemory();
        }
        _.borrowed = "";
        _.mode = FragmentStorageMode.Owned;
        return null;
    }

    /// Pushes a borrowed text fragment. Zero-copy when this is the first non-empty fragment.
    pub fn pushFragment(*_, alloc: std.mem.Allocator, fragment: []const u8): BufferError? {
        if (fragment.len == 0) return null;
        switch (_.mode) {
            FragmentStorageMode.Empty => {
                _.borrowed = fragment;
                _.mode = FragmentStorageMode.Borrowed;
                return null;
            },
            FragmentStorageMode.Borrowed => {
                if (e := _.promoteToOwned(alloc, "text fragment")) return e;
                _.owned.appendSlice(alloc, fragment) catch return BufferError.outOfMemory();
                return null;
            },
            FragmentStorageMode.Owned => {
                _.owned.appendSlice(alloc, fragment) catch return BufferError.outOfMemory();
                return null;
            },
        }
    }

    /// Pushes a computed (temporary) text fragment, always copying into owned storage.
    pub fn pushFragmentComputed(*_, alloc: std.mem.Allocator, fragment: []const u8): BufferError? {
        if (fragment.len == 0) return null;
        if (e := _.promoteToOwned(alloc, "computed text fragment")) return e;
        _.owned.appendSlice(alloc, fragment) catch return BufferError.outOfMemory();
        return null;
    }

    /// Formats a signed 128-bit integer into this text buffer.
    pub fn pushI128(*_, alloc: std.mem.Allocator, v: i128): BufferError? {
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return BufferError.invalidValue("formatting i128 failed");
        return _.pushFragmentComputed(alloc, s);
    }

    /// Formats an unsigned 128-bit integer into this text buffer.
    pub fn pushU128(*_, alloc: std.mem.Allocator, v: u128): BufferError? {
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return BufferError.invalidValue("formatting u128 failed");
        return _.pushFragmentComputed(alloc, s);
    }

    /// Formats a 64-bit float into this text buffer.
    pub fn pushF64(*_, alloc: std.mem.Allocator, v: f64): BufferError? {
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return BufferError.invalidValue("formatting f64 failed");
        return _.pushFragmentComputed(alloc, s);
    }

    /// Converts any borrowed content into owned storage.
    pub fn makeOwned(*_, alloc: std.mem.Allocator): BufferError? {
        if (_.mode == FragmentStorageMode.Borrowed) {
            return _.promoteToOwned(alloc, "owned text");
        }
        return null;
    }

    /// Clones this `TextBuf` into an independent copy.
    pub fn clone(alloc: std.mem.Allocator): !TextBuf {
        let out = TextBuf.init();
        out.allow_alloc = _.allow_alloc;
        switch (_.mode) {
            FragmentStorageMode.Empty => {},
            FragmentStorageMode.Borrowed => {
                out.mode = FragmentStorageMode.Borrowed;
                out.borrowed = _.borrowed;
            },
            FragmentStorageMode.Owned => {
                out.mode = FragmentStorageMode.Owned;
                try out.owned.appendSlice(alloc, _.owned.items);
            },
        }
        return out;
    }

    pub fn eql(other: *const TextBuf): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }
}

/// Buffer binary fragments into a single contiguous byte slice (`sval_buffer::BinaryBuf`).
pub struct BinaryBuf {
    pub mode: FragmentStorageMode,
    pub borrowed: []const u8,
    pub owned: std.ArrayList(u8),
    pub allow_alloc: bool,

    pub static fn init(): BinaryBuf {
        return BinaryBuf {
            mode: FragmentStorageMode.Empty,
            borrowed: "",
            owned: std.ArrayList(u8).empty,
            allow_alloc: true,
        };
    }

    pub static fn initNoAlloc(): BinaryBuf {
        return BinaryBuf {
            mode: FragmentStorageMode.Empty,
            borrowed: "",
            owned: std.ArrayList(u8).empty,
            allow_alloc: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.owned.deinit(alloc);
        _.mode = FragmentStorageMode.Empty;
        _.borrowed = "";
    }

    pub fn clear(*_) {
        _.owned.clearRetainingCapacity();
        _.borrowed = "";
        _.mode = FragmentStorageMode.Empty;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn len(): usize {
        return switch (_.mode) {
            FragmentStorageMode.Empty => 0,
            FragmentStorageMode.Borrowed => _.borrowed.len,
            FragmentStorageMode.Owned => _.owned.items.len,
        };
    }

    pub fn isOwned(): bool {
        return _.mode == FragmentStorageMode.Owned;
    }

    pub fn asBorrowedSlice(): ([]const u8)? {
        return switch (_.mode) {
            FragmentStorageMode.Empty => "",
            FragmentStorageMode.Borrowed => _.borrowed,
            FragmentStorageMode.Owned => null,
        };
    }

    pub fn asSlice(): []const u8 {
        return switch (_.mode) {
            FragmentStorageMode.Empty => "",
            FragmentStorageMode.Borrowed => _.borrowed,
            FragmentStorageMode.Owned => _.owned.items,
        };
    }

    fn promoteToOwned(*_, alloc: std.mem.Allocator, method: []const u8): BufferError? {
        if (_.mode == FragmentStorageMode.Owned) return null;
        if (!_.allow_alloc) return BufferError.noAlloc(method);
        _.owned.clearRetainingCapacity();
        if (_.mode == FragmentStorageMode.Borrowed && _.borrowed.len > 0) {
            _.owned.appendSlice(alloc, _.borrowed) catch return BufferError.outOfMemory();
        }
        _.borrowed = "";
        _.mode = FragmentStorageMode.Owned;
        return null;
    }

    /// Pushes a borrowed binary fragment. Zero-copy when this is the first non-empty fragment.
    pub fn pushFragment(*_, alloc: std.mem.Allocator, fragment: []const u8): BufferError? {
        if (fragment.len == 0) return null;
        switch (_.mode) {
            FragmentStorageMode.Empty => {
                _.borrowed = fragment;
                _.mode = FragmentStorageMode.Borrowed;
                return null;
            },
            FragmentStorageMode.Borrowed => {
                if (e := _.promoteToOwned(alloc, "binary fragment")) return e;
                _.owned.appendSlice(alloc, fragment) catch return BufferError.outOfMemory();
                return null;
            },
            FragmentStorageMode.Owned => {
                _.owned.appendSlice(alloc, fragment) catch return BufferError.outOfMemory();
                return null;
            },
        }
    }

    /// Pushes a computed (temporary) binary fragment, always copying into owned storage.
    pub fn pushFragmentComputed(*_, alloc: std.mem.Allocator, fragment: []const u8): BufferError? {
        if (fragment.len == 0) return null;
        if (e := _.promoteToOwned(alloc, "computed binary fragment")) return e;
        _.owned.appendSlice(alloc, fragment) catch return BufferError.outOfMemory();
        return null;
    }

    /// Appends a single byte (used when buffering a byte sequence into `BinaryBuf`).
    pub fn pushByte(*_, alloc: std.mem.Allocator, b: u8): BufferError? {
        if (e := _.promoteToOwned(alloc, "binary byte")) return e;
        _.owned.append(alloc, b) catch return BufferError.outOfMemory();
        return null;
    }

    pub fn makeOwned(*_, alloc: std.mem.Allocator): BufferError? {
        if (_.mode == FragmentStorageMode.Borrowed) {
            return _.promoteToOwned(alloc, "owned binary");
        }
        return null;
    }

    pub fn clone(alloc: std.mem.Allocator): !BinaryBuf {
        let out = BinaryBuf.init();
        out.allow_alloc = _.allow_alloc;
        switch (_.mode) {
            FragmentStorageMode.Empty => {},
            FragmentStorageMode.Borrowed => {
                out.mode = FragmentStorageMode.Borrowed;
                out.borrowed = _.borrowed;
            },
            FragmentStorageMode.Owned => {
                out.mode = FragmentStorageMode.Owned;
                try out.owned.appendSlice(alloc, _.owned.items);
            },
        }
        return out;
    }

    pub fn eql(other: *const BinaryBuf): bool {
        return std.mem.eql(u8, _.asSlice(), other.asSlice());
    }
}

/// Stream adapter that collects text tokens into a `TextBuf`.
pub struct TextCollector {
    pub alloc: std.mem.Allocator,
    pub buf: TextBuf,
    pub in_text: bool,
    pub last_err: BufferError?,

    pub static fn init(alloc: std.mem.Allocator): TextCollector {
        return TextCollector {
            alloc: alloc,
            buf: TextBuf.init(),
            in_text: false,
            last_err: null,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    fn fail(*_, e: BufferError): SvalResult {
        _.last_err = e;
        return svalErr();
    }

    pub fn emit(*_, tok: Token): SvalResult {
        switch (tok.kind) {
            TokenKind.TextBegin => {
                _.in_text = true;
                return svalOk();
            },
            TokenKind.TextFragment => {
                if (!_.in_text) return _.fail(BufferError.outsideContainer("text fragment"));
                if (e := _.buf.pushFragment(_.alloc, tok.text_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.TextFragmentComputed => {
                if (!_.in_text) return _.fail(BufferError.outsideContainer("computed text fragment"));
                if (e := _.buf.pushFragmentComputed(_.alloc, tok.text_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.TextEnd => {
                _.in_text = false;
                return svalOk();
            },
            TokenKind.TaggedBegin, TokenKind.TaggedEnd, TokenKind.TagHint => return svalOk(),
            else => return _.fail(BufferError.unsupported("text", "non-text token")),
        }
    }

    pub fn asDynStream(*_): DynStream {
        return DynStream.init(_, textCollectorEmit, StreamCaps.full());
    }
}

fn textCollectorEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let tc: *TextCollector = unsafe { @ptrCast(@alignCast(ctx)) };
    return tc.emit(tok);
}

/// Stream adapter that collects binary tokens (or byte sequences) into a `BinaryBuf`.
pub struct BinaryCollector {
    pub alloc: std.mem.Allocator,
    pub buf: BinaryBuf,
    pub in_binary: bool,
    pub in_seq: bool,
    pub last_err: BufferError?,

    pub static fn init(alloc: std.mem.Allocator): BinaryCollector {
        return BinaryCollector {
            alloc: alloc,
            buf: BinaryBuf.init(),
            in_binary: false,
            in_seq: false,
            last_err: null,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    fn fail(*_, e: BufferError): SvalResult {
        _.last_err = e;
        return svalErr();
    }

    pub fn emit(*_, tok: Token): SvalResult {
        switch (tok.kind) {
            TokenKind.BinaryBegin => {
                _.in_binary = true;
                return svalOk();
            },
            TokenKind.BinaryFragment => {
                if (!_.in_binary) return _.fail(BufferError.outsideContainer("binary fragment"));
                if (e := _.buf.pushFragment(_.alloc, tok.bytes_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.BinaryFragmentComputed => {
                if (!_.in_binary) return _.fail(BufferError.outsideContainer("computed binary fragment"));
                if (e := _.buf.pushFragmentComputed(_.alloc, tok.bytes_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.BinaryEnd => {
                _.in_binary = false;
                return svalOk();
            },
            TokenKind.SeqBegin => {
                _.in_seq = true;
                return svalOk();
            },
            TokenKind.SeqValueBegin, TokenKind.SeqValueEnd => return svalOk(),
            TokenKind.SeqEnd => {
                _.in_seq = false;
                return svalOk();
            },
            TokenKind.U8 => {
                if (!_.in_seq) return _.fail(BufferError.unsupported("binary", "u8 outside seq"));
                if (e := _.buf.pushByte(_.alloc, @as(u8, @intCast(tok.u128_val)))) return _.fail(e);
                return svalOk();
            },
            TokenKind.TaggedBegin, TokenKind.TaggedEnd, TokenKind.TagHint => return svalOk(),
            else => return _.fail(BufferError.unsupported("binary", "non-binary token")),
        }
    }

    pub fn asDynStream(*_): DynStream {
        return DynStream.init(_, binaryCollectorEmit, StreamCaps.full());
    }
}

fn binaryCollectorEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let bc: *BinaryCollector = unsafe { @ptrCast(@alignCast(ctx)) };
    return bc.emit(tok);
}
