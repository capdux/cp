// Validated SSE data accumulator with retained capacity bounds (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { SseError } from "./error";
import { validateUtf8 } from "./scan";

/// Bounds idle scratch space after an event or a buffered line completes.
pub const MAX_RETAINED_CAPACITY: usize = 64 * 1024;
const COMPACT_OUTPUT_THRESHOLD: usize = 4096;
const COMPACT_OUTPUT_RATIO: usize = 4;

/// Accumulates UTF-8 validated `data:` lines joined by `\n`.
pub struct DataBuffer {
    bytes: std.ArrayList(u8),
    /// Validated, newline-terminated lines occupy exactly this prefix.
    validated_len: usize,

    pub static fn init(): DataBuffer {
        return DataBuffer {
            bytes: std.ArrayList(u8).empty,
            validated_len: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bytes.deinit(alloc);
        _.bytes = std.ArrayList(u8).empty;
        _.validated_len = 0;
    }

    /// Validate and append a complete `data:` line followed by `\n`.
    pub fn pushLine(*_, alloc: std.mem.Allocator, value: []const u8) -> SseError!void {
        const valid = try validateUtf8(value);
        _.bytes.shrinkRetainingCapacity(_.validated_len);
        _.bytes.appendSlice(alloc, valid) catch return SseError.OutOfMemory;
        _.bytes.append(alloc, '\n') catch return SseError.OutOfMemory;
        _.validated_len = _.bytes.items.len;
    }

    /// Append an unvalidated fragment of a split `data:` line.
    pub fn pushFragment(*_, alloc: std.mem.Allocator, fragment: []const u8) -> SseError!void {
        _.bytes.appendSlice(alloc, fragment) catch return SseError.OutOfMemory;
    }

    /// Validate the pending fragment, commit it with a trailing `\n`, or discard on error.
    pub fn finishLine(*_, alloc: std.mem.Allocator) -> SseError!void {
        const pending = _.bytes.items[_.validated_len.._.bytes.items.len];
        if (!std.unicode.utf8ValidateSlice(pending)) {
            _.bytes.shrinkRetainingCapacity(_.validated_len);
            return SseError.Utf8Parse;
        }
        _.bytes.append(alloc, '\n') catch return SseError.OutOfMemory;
        _.validated_len = _.bytes.items.len;
    }

    /// Take the accumulated data payload (stripping the final `\n`) and reset.
    /// Compacts oversized buffers to prevent retaining unbounded scratch memory.
    pub fn take(*_, alloc: std.mem.Allocator): (([]u8)?) ! SseError {
        // Never expose an unfinished suffix, even if dispatch is called early.
        _.bytes.shrinkRetainingCapacity(_.validated_len);
        if (_.validated_len == 0) {
            return null;
        }
        _.validated_len = 0;
        // Pop the final trailing '\n'
        * = _.bytes.pop();

        const cap = _.bytes.capacity;
        const len = _.bytes.items.len;
        if (cap > COMPACT_OUTPUT_THRESHOLD and len < cap / COMPACT_OUTPUT_RATIO) {
            const output = unsafe { alloc.dupe(u8, _.bytes.items) } catch return SseError.OutOfMemory;
            _.bytes.clearRetainingCapacity();
            if (_.bytes.capacity > MAX_RETAINED_CAPACITY) {
                _.bytes.deinit(alloc);
                _.bytes = std.ArrayList(u8).initCapacity(alloc, MAX_RETAINED_CAPACITY) catch std.ArrayList(u8).empty;
            }
            return output;
        }

        const retain_cap = if (cap < MAX_RETAINED_CAPACITY) cap else MAX_RETAINED_CAPACITY;
        const output = _.bytes.toOwnedSlice(alloc) catch return SseError.OutOfMemory;
        _.bytes = std.ArrayList(u8).initCapacity(alloc, retain_cap) catch std.ArrayList(u8).empty;
        return output;
    }
}
