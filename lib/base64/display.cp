// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: display.cp — Base64Display wrapper for zero-allocation formatted Base64 output.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Engine, addPadding, engineEncodedLen } from "./engine.cp";
import { GeneralPurpose, ENGINE_STANDARD, ENGINE_URL_SAFE_NO_PAD } from "./general_purpose.cp";
import {
    ChunkedEncoder,
    CHUNKED_BUF_SIZE,
    CHUNKED_INPUT_SIZE,
    Sink,
    SinkErr,
    SliceSink,
} from "./chunked_encoder.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Formatting target abstraction mirroring `core::fmt::Write` for `Base64Display`.
pub trait DisplayFormatter {
    /// Append a valid UTF-8 Base64 string slice to the formatter.
    pub fn writeStr(*_, text: []const u8): SinkErr!void;
}

/// Fixed-capacity stack/slice formatter implementing `DisplayFormatter`.
pub struct SliceFormatter {
    /// Destination buffer.
    pub buf: []u8,
    /// Number of bytes written so far.
    pub pos: usize,

    /// Create a `SliceFormatter` writing into `buf`.
    pub static fn new(buf: []u8): SliceFormatter {
        return SliceFormatter {
            buf: buf,
            pos: 0,
        };
    }

    /// Returns the formatted string written so far.
    pub fn asStr(): []const u8 {
        return _.buf[0.._.pos];
    }

    /// Reset cursor to 0.
    pub fn clear(*_) {
        _.pos = 0;
    }
}

impl DisplayFormatter for SliceFormatter {
    pub fn writeStr(*_, text: []const u8): SinkErr!void {
        if (_.pos + text.len > _.buf.len) {
            return err.BufferFull;
        }
        let i: usize = 0;
        while (i < text.len) {
            _.buf[_.pos + i] = text[i];
            i += 1;
        }
        _.pos += text.len;
    }
}

/// Heap-backed formatter implementing `DisplayFormatter` via `OwnedBytes`.
@cfg(FEATURE_ALLOC)
pub struct AllocFormatter {
    /// Allocator used for buffer growth.
    pub alloc: std.mem.Allocator,
    /// Accumulated UTF-8 output buffer.
    pub list: *OwnedBytes,

    /// Construct an `AllocFormatter` appending into `list`.
    pub static fn new(alloc: std.mem.Allocator, list: *OwnedBytes): AllocFormatter {
        return AllocFormatter {
            alloc: alloc,
            list: list,
        };
    }
}

@cfg(FEATURE_ALLOC)
impl DisplayFormatter for AllocFormatter {
    pub fn writeStr(*_, text: []const u8): SinkErr!void {
        _.list.appendSlice(text) catch return err.OutOfMemory;
    }
}

/// Internal `Sink` adapter bridging `ChunkedEncoder` to a `SliceFormatter`.
///
/// Mirrors `base64::display::FormatterSink`.
pub struct FormatterSink {
    /// Target slice formatter.
    pub formatter: *SliceFormatter,

    /// Wrap `formatter` as a `Sink`.
    pub static fn new(formatter: *SliceFormatter): FormatterSink {
        return FormatterSink { formatter: formatter };
    }
}

impl Sink for FormatterSink {
    pub fn writeEncodedBytes(*_, encoded: []const u8): SinkErr!void {
        _.formatter.writeStr(encoded)?;
    }
}

/// Convenience wrapper for formatting raw bytes as Base64 without intermediate heap allocation.
///
/// Mirrors `base64::display::Base64Display`.
///
/// ```cp
/// let disp = Base64Display.new("foobar", ENGINE_STANDARD);
/// let fmt_buf: [64]u8 = [0; 64];
/// let f = SliceFormatter.new(fmt_buf[0..64]);
/// disp.fmtInto(&f)?;
/// // f.asStr() == "Zm9vYmFy"
/// ```
@[Copy, Clone, Debug]
pub struct Base64Display {
    /// Raw input bytes to encode on demand.
    pub bytes: []const u8,
    /// Chunked encoder wrapping the selected `GeneralPurpose` engine.
    pub chunked_encoder: ChunkedEncoder,

    /// Create a `Base64Display` for `bytes` using `engine`.
    pub static fn new(bytes: []const u8, engine: GeneralPurpose): Base64Display {
        return Base64Display {
            bytes: bytes,
            chunked_encoder: ChunkedEncoder.new(engine),
        };
    }

    /// Returns the exact number of Base64 bytes that formatting will emit, or `null` on overflow.
    pub fn formattedLen(): usize? {
        return engineEncodedLen(_.bytes.len, _.chunked_encoder.engine.encodePadding());
    }

    /// Format the Base64 representation directly into `formatter` without heap allocation.
    pub fn fmtInto(formatter: *SliceFormatter): SinkErr!void {
        let sink = FormatterSink.new(formatter);
        let buf: [1024]u8 = [0; 1024];
        let offset: usize = 0;
        while (offset < _.bytes.len) {
            let rem = _.bytes.len - offset;
            let take = if (rem < CHUNKED_INPUT_SIZE) rem else CHUNKED_INPUT_SIZE;
            let chunk = _.bytes[offset..offset + take];
            let len = _.chunked_encoder.engine.internalEncode(chunk, buf[0..CHUNKED_BUF_SIZE]);
            if (take != CHUNKED_INPUT_SIZE && _.chunked_encoder.engine.encodePadding()) {
                len += addPadding(len, buf[len..CHUNKED_BUF_SIZE]);
            }
            sink.writeEncodedBytes(buf[0..len])?;
            offset += take;
        }
    }

    /// Format the Base64 representation directly into an `AllocFormatter`.
    @cfg(FEATURE_ALLOC)
    pub fn fmtIntoAlloc(formatter: *AllocFormatter): SinkErr!void {
        let buf: [1024]u8 = [0; 1024];
        let offset: usize = 0;
        while (offset < _.bytes.len) {
            let rem = _.bytes.len - offset;
            let take = if (rem < CHUNKED_INPUT_SIZE) rem else CHUNKED_INPUT_SIZE;
            let chunk = _.bytes[offset..offset + take];
            let len = _.chunked_encoder.engine.internalEncode(chunk, buf[0..CHUNKED_BUF_SIZE]);
            if (take != CHUNKED_INPUT_SIZE && _.chunked_encoder.engine.encodePadding()) {
                len += addPadding(len, buf[len..CHUNKED_BUF_SIZE]);
            }
            formatter.writeStr(buf[0..len])?;
            offset += take;
        }
    }

    /// Format with `prefix` and `suffix` directly into `formatter` (e.g. `~$Zm9vYmFy#*`).
    pub fn fmtWrapped(prefix: []const u8, suffix: []const u8, formatter: *SliceFormatter): SinkErr!void {
        formatter.writeStr(prefix)?;
        _.fmtInto(formatter)?;
        formatter.writeStr(suffix)?;
    }
}

/// Self-verification suite mirroring `base64::display::tests`.
@cfg(FEATURE_STD)
pub fn verifyDisplaySuite(): bool {
    let buf: [128]u8 = [0; 128];

    // 1. basic_display: "~$Zm9vYmFy#*"
    let f1 = SliceFormatter.new(buf[0..128]);
    let d1 = Base64Display.new("foobar", ENGINE_STANDARD);
    d1.fmtWrapped("~$", "#*", &f1) catch return false;
    if (!std.mem.eql(u8, f1.asStr(), "~$Zm9vYmFy#*")) return false;

    // 2. basic_display with padding: "~$Zm9vYmFyZg==#*"
    let f2 = SliceFormatter.new(buf[0..128]);
    let d2 = Base64Display.new("foobarf", ENGINE_STANDARD);
    d2.fmtWrapped("~$", "#*", &f2) catch return false;
    if (!std.mem.eql(u8, f2.asStr(), "~$Zm9vYmFyZg==#*")) return false;

    // 3. URL-safe no-pad display
    let f3 = SliceFormatter.new(buf[0..128]);
    let d3 = Base64Display.new("foobarf", ENGINE_URL_SAFE_NO_PAD);
    d3.fmtInto(&f3) catch return false;
    if (!std.mem.eql(u8, f3.asStr(), "Zm9vYmFyZg")) return false;

    // 4. Empty input display
    let f4 = SliceFormatter.new(buf[0..128]);
    let d4 = Base64Display.new("", ENGINE_STANDARD);
    d4.fmtWrapped("[", "]", &f4) catch return false;
    if (!std.mem.eql(u8, f4.asStr(), "[]")) return false;

    return true;
}
