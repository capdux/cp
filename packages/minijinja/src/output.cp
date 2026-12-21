// Output buffer, capture stack, and auto-escape writing for MiniJinja template rendering.
// Ported from `minijinja@3.1.0/src/output.rs`.

const std = @import("std");
import { AutoEscape, writeHtmlEscaped, writeJsonString } from "./utils.cp";

/// Mode of a capture frame on `Output`'s capture stack.
pub enum CaptureMode {
    /// Normal capturing into a temporary string buffer (e.g. `{% set %}`, `{% filter %}`, macros).
    Capture,
    /// Discard all output written while this frame is active (e.g. `{% import %}`).
    Discard,
}

/// A single capture buffer frame pushed onto `Output`.
pub struct CaptureFrame {
    mode: CaptureMode = CaptureMode.Capture,
    buf: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn capture(): CaptureFrame {
        return CaptureFrame{
            mode: CaptureMode.Capture,
            buf: .empty,
        };
    }

    pub static fn discard(): CaptureFrame {
        return CaptureFrame{
            mode: CaptureMode.Discard,
            buf: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }
}

/// Buffered output target for MiniJinja template rendering.
/// Supports nested capture stacks (for `{% set %}`, `{% filter %}`, `{% macro %}`, `{% call %}`)
/// as well as discard mode (for `{% import %}`).
/// Mirrors `minijinja::output::Output`.
pub struct Output {
    alloc: std.mem.Allocator,
    primary: std.ArrayListUnmanaged(u8) = .empty,
    captures: std.ArrayListUnmanaged(CaptureFrame) = .empty,
    auto_escape: AutoEscape = AutoEscape.none(),
    write_limit: usize? = null,
    bytes_written: usize = 0,

    /// Creates a new `Output` backed by `alloc`.
    pub static fn init(alloc: std.mem.Allocator): Output {
        return Output{
            alloc: alloc,
            primary: .empty,
            captures: .empty,
            auto_escape: AutoEscape.none(),
            write_limit: null,
            bytes_written: 0,
        };
    }

    /// Creates a new `Output` with pre-reserved primary buffer capacity.
    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): Output! {
        let out = Output.init(alloc);
        out.primary.ensureTotalCapacity(alloc, cap)?;
        return out;
    }

    /// Creates a new `Output` in discard mode (no bytes stored in primary buffer).
    pub static fn initDiscard(alloc: std.mem.Allocator): Output! {
        let out = Output.init(alloc);
        out.beginCapture(CaptureMode.Discard)?;
        return out;
    }

    /// Sets the active auto-escape mode on this output writer.
    pub fn setAutoEscape(*_, mode: AutoEscape) {
        _.auto_escape = mode;
    }

    /// Returns the active auto-escape mode.
    pub fn autoEscape(): AutoEscape {
        return _.auto_escape;
    }

    /// Sets an optional maximum byte limit for output writes.
    pub fn setWriteLimit(*_, limit: usize?) {
        _.write_limit = limit;
    }

    /// Returns `true` if output is currently being discarded.
    pub fn isDiscarding(): bool {
        if (_.captures.items.len == 0) return false;
        const top = _.captures.items[_.captures.items.len - 1];
        return top.mode == CaptureMode.Discard;
    }

    /// Returns `true` if currently capturing into a temporary frame.
    pub fn isCapturing(): bool {
        return _.captures.items.len > 0;
    }

    /// Returns the current capture nesting depth.
    pub fn captureDepth(): usize {
        return _.captures.items.len;
    }

    /// Pushes a new capture frame onto the capture stack.
    pub fn beginCapture(*_, mode: CaptureMode)! {
        _.captures.append(_.alloc, CaptureFrame{
            mode: mode,
            buf: .empty,
        })?;
    }

    /// Pops the top capture frame and returns its captured bytes as an owned slice.
    /// Returns an empty allocated slice if the frame was in `Discard` mode or stack was empty.
    pub fn endCapture(*_): ([]u8)! {
        if (_.captures.items.len == 0) {
            return unsafe { _.alloc.dupe(u8, "") };
        }
        let frame = _.captures.pop().?;
        if (frame.mode == CaptureMode.Discard) {
            frame.deinit(_.alloc);
            return unsafe { _.alloc.dupe(u8, "") };
        }
        return frame.buf.toOwnedSlice(_.alloc);
    }

    /// Writes raw unescaped bytes to the active buffer (or discards them if discarding).
    pub fn writeStr(*_, s: []const u8)! {
        if (s.len == 0) return;
        if (_.captures.items.len > 0) {
            const idx = _.captures.items.len - 1;
            if (_.captures.items[idx].mode == CaptureMode.Discard) {
                return;
            }
            if (lim := _.write_limit) {
                if (_.bytes_written + s.len > lim) return error.WriteLimitExceeded;
            }
            _.captures.items[idx].buf.appendSlice(_.alloc, s)?;
            _.bytes_written += s.len;
            return;
        }
        if (lim := _.write_limit) {
            if (_.bytes_written + s.len > lim) return error.WriteLimitExceeded;
        }
        _.primary.appendSlice(_.alloc, s)?;
        _.bytes_written += s.len;
    }

    /// Writes a single byte to the active buffer.
    pub fn writeByte(*_, b: u8)! {
        const arr: [1]u8 = [b];
        _.writeStr(arr[0..1])?;
    }

    /// Writes a formatted string using `std.fmt.allocPrint` to the active buffer.
    pub fn writeFmt(*_, comptime fmt: []const u8, args: auto)! {
        if (_.isDiscarding()) return;
        const formatted = std.fmt.allocPrint(_.alloc, fmt, args)?;
        defer { unsafe { _.alloc.free(formatted); } }
        _.writeStr(formatted)?;
    }

    /// Writes a string escaped according to the active `auto_escape` mode (unless `is_safe` is true).
    pub fn writeEscaped(*_, s: []const u8, is_safe: bool)! {
        if (_.isDiscarding()) return;
        if (is_safe || _.auto_escape.isNone()) {
            _.writeStr(s)?;
            return;
        }
        if (_.auto_escape.isHtml()) {
            let tmp: std.ArrayListUnmanaged(u8) = .empty;
            defer tmp.deinit(_.alloc);
            writeHtmlEscaped(_.alloc, *tmp, s)?;
            _.writeStr(tmp.items)?;
            return;
        }
        if (_.auto_escape.isJson()) {
            let tmp: std.ArrayListUnmanaged(u8) = .empty;
            defer tmp.deinit(_.alloc);
            writeJsonString(_.alloc, *tmp, s, false)?;
            _.writeStr(tmp.items)?;
            return;
        }
        // Custom mode fallback: raw write
        _.writeStr(s)?;
    }

    /// Writes a signed 64-bit integer to the active buffer.
    pub fn writeI64(*_, v: i64)! {
        if (_.isDiscarding()) return;
        let buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return error.FormatError;
        _.writeStr(s)?;
    }

    /// Writes an unsigned 64-bit integer to the active buffer.
    pub fn writeU64(*_, v: u64)! {
        if (_.isDiscarding()) return;
        let buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return error.FormatError;
        _.writeStr(s)?;
    }

    /// Writes a 64-bit float formatted like Jinja2/MiniJinja (preserving `.0` for integer-valued floats).
    pub fn writeF64(*_, v: f64)! {
        if (_.isDiscarding()) return;
        if (std.math.isNan(v)) {
            _.writeStr("NaN")?;
            return;
        }
        if (std.math.isPositiveInf(v)) {
            _.writeStr("inf")?;
            return;
        }
        if (std.math.isNegativeInf(v)) {
            _.writeStr("-inf")?;
            return;
        }
        let buf: [64]u8 = undefined;
        const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return error.FormatError;
        _.writeStr(s)?;
        // Ensure float has a decimal point or exponent (e.g. `1.0` instead of `1`)
        let has_dot = false;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == '.' || s[i] == 'e' || s[i] == 'E') {
                has_dot = true;
                break;
            }
        }
        if (!has_dot) {
            _.writeStr(".0")?;
        }
    }

    /// Writes a boolean (`"true"` or `"false"`).
    pub fn writeBool(*_, v: bool)! {
        _.writeStr(if (v) "true" else "false")?;
    }

    /// Returns a read-only view of the primary output buffer so far.
    pub fn asSlice(): []const u8 {
        return _.primary.items;
    }

    /// Returns the byte length of the primary output buffer.
    pub fn len(): usize {
        return _.primary.items.len;
    }

    /// Transfers ownership of the primary output buffer to the caller.
    pub fn toOwnedSlice(*_): ([]u8)! {
        return _.primary.toOwnedSlice(_.alloc);
    }

    /// Clears the primary buffer without releasing capacity.
    pub fn clear(*_) {
        _.primary.clearRetainingCapacity();
        _.bytes_written = 0;
    }

    /// Releases all buffers owned by this `Output`.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.captures.items.len) : (i += 1) {
            _.captures.items[i].deinit(_.alloc);
        }
        _.captures.deinit(_.alloc);
        _.primary.deinit(_.alloc);
    }
}
