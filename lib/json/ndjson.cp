// Source: cp/lib/json/ndjson.cp (NDJSON / JSON Lines Streaming Reader & Writer)
// Incremental chunked NDJSON / JSONL parser with line limits & compact line-delimited writer

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { JsonValue } from "./value";
import { JsonParser, JsonParseOptions } from "./parser";
import { JsonSerializer } from "./serializer";

pub err NdjsonError {
    LineTooLong,
}

pub struct NdjsonReader {
    allocator: std.mem.Allocator = undefined,
    buf: OwnedBytes = undefined,
    line_number: usize = 0,
    record_count: usize = 0,
    max_line_bytes: usize = 16 * 1024 * 1024,
    max_depth: usize = 512,

    /// Initializes a streaming NDJSON reader with a default 16 MiB per-line limit.
    pub static fn init(allocator: std.mem.Allocator): NdjsonReader {
        return NdjsonReader{
            allocator: allocator,
            buf: OwnedBytes.init(allocator),
            line_number: 0,
            record_count: 0,
            max_line_bytes: 16 * 1024 * 1024,
            max_depth: 512,
        };
    }

    /// Initializes a streaming NDJSON reader with custom line-length DoS guard and JSON max depth.
    pub static fn initWithOptions(
        allocator: std.mem.Allocator,
        max_line_bytes: usize,
        max_depth: usize,
    ): NdjsonReader {
        return NdjsonReader{
            allocator: allocator,
            buf: OwnedBytes.init(allocator),
            line_number: 0,
            record_count: 0,
            max_line_bytes: max_line_bytes,
            max_depth: max_depth,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn currentLine(): usize {
        return _.line_number;
    }

    pub fn totalRecords(): usize {
        return _.record_count;
    }

    pub fn bufferedBytes(): usize {
        return _.buf.items.len;
    }

    static fn trimAsciiLine(raw: []const u8): []const u8 {
        let start: usize = 0;
        let end: usize = raw.len;
        if (end > 0 && raw[end - 1] == '\r') {
            end -= 1;
        }
        while (start < end && (raw[start] == ' ' || raw[start] == '\t' || raw[start] == '\r')) {
            start += 1;
        }
        while (end > start && (raw[end - 1] == ' ' || raw[end - 1] == '\t' || raw[end - 1] == '\r')) {
            end -= 1;
        }
        return raw[start..end];
    }

    fn parseSingleLine(*_, raw_line: []const u8): JsonValue?! {
        _.line_number += 1;
        const trimmed = NdjsonReader.trimAsciiLine(raw_line);
        if (trimmed.len == 0) {
            return null;
        }
        // Duplicate the line so zero-copy string slices inside JsonValue never alias reusable chunk/line buffers.
        const owned = unsafe { _.allocator.dupe(u8, trimmed) }?;
        const val = JsonParser.parseWithOptions(
            _.allocator,
            owned,
            JsonParseOptions{ max_depth: _.max_depth },
        )?;
        _.record_count += 1;
        return val;
    }

    /// Incrementally feeds an arbitrary byte chunk into the NDJSON stream.
    /// Handles `\n` and `\r\n` boundaries across chunks, ignores blank lines, and enforces `max_line_bytes`.
    pub fn feed(*_, chunk: []const u8): ([]JsonValue)! {
        let records = ManagedVec<JsonValue>.init(_.allocator);
        defer records.deinit();

        let pos: usize = 0;
        while (pos < chunk.len) {
            const rem = chunk[pos..];
            const nl_opt = std.mem.indexOfScalar(u8, rem, '\n');
            if (nl_pos := nl_opt) {
                const seg = rem[0..nl_pos];
                if (_.buf.items.len + seg.len > _.max_line_bytes) {
                    return err.LineTooLong;
                }
                if (_.buf.items.len > 0) {
                    _.buf.appendSlice(seg) catch return error.OutOfMemory;
                    const parsed_opt = _.parseSingleLine(_.buf.items)?;
                    _.buf.clearRetainingCapacity();
                    if (v := parsed_opt) {
                        records.push(v) catch return error.OutOfMemory;
                    }
                } else {
                    const parsed_opt = _.parseSingleLine(seg)?;
                    if (v := parsed_opt) {
                        records.push(v) catch return error.OutOfMemory;
                    }
                }
                pos += nl_pos + 1;
            } else {
                if (_.buf.items.len + rem.len > _.max_line_bytes) {
                    return err.LineTooLong;
                }
                _.buf.appendSlice(rem) catch return error.OutOfMemory;
                break;
            }
        }

        return unsafe { _.allocator.dupe(JsonValue, records.asSlice()) } catch return error.OutOfMemory;
    }

    /// Flushes any trailing line remaining at EOF (without a trailing `\n`).
    pub fn finish(*_): ([]JsonValue)! {
        let records = ManagedVec<JsonValue>.init(_.allocator);
        defer records.deinit();

        if (_.buf.items.len > 0) {
            const parsed_opt = _.parseSingleLine(_.buf.items)?;
            _.buf.clearRetainingCapacity();
            if (v := parsed_opt) {
                records.push(v) catch return error.OutOfMemory;
            }
        }

        return unsafe { _.allocator.dupe(JsonValue, records.asSlice()) } catch return error.OutOfMemory;
    }

    /// Parses a complete NDJSON/JSONL payload in one shot.
    pub static fn parseAll(allocator: std.mem.Allocator, src: []const u8): ([]JsonValue)! {
        let reader = NdjsonReader.init(allocator);
        defer reader.deinit();

        let all = ManagedVec<JsonValue>.init(allocator);
        defer all.deinit();

        const chunk_recs = reader.feed(src)?;
        defer {
            if (chunk_recs.len > 0) {
                unsafe {
                    allocator.free(chunk_recs);
                }
            }
        }
        for (rec of chunk_recs) {
            all.push(rec) catch return error.OutOfMemory;
        }

        const tail_recs = reader.finish()?;
        defer {
            if (tail_recs.len > 0) {
                unsafe {
                    allocator.free(tail_recs);
                }
            }
        }
        for (rec of tail_recs) {
            all.push(rec) catch return error.OutOfMemory;
        }

        return unsafe { allocator.dupe(JsonValue, all.asSlice()) } catch return error.OutOfMemory;
    }
}

pub struct NdjsonWriter {
    /// Appends a single `JsonValue` as compact single-line JSON followed by `\n` to `out`.
    pub static fn writeRecord(
        out: auto,
        allocator: std.mem.Allocator,
        val: JsonValue,
    ): ! {
        const line = JsonSerializer.stringify(allocator, val)?;
        defer {
            unsafe {
                allocator.free(line);
            }
        }
        if (comptime @hasDecl(@TypeOf(out.*), "appendByte")) {
            out.appendSlice(line) catch return error.OutOfMemory;
            out.appendByte('\n') catch return error.OutOfMemory;
        } else {
            out.appendSlice(allocator, line)?;
            out.append(allocator, '\n')?;
        }
    }

    /// Serializes a single `JsonValue` into a compact NDJSON line (`{...}\n`).
    pub static fn stringifyRecord(allocator: std.mem.Allocator, val: JsonValue): ([]u8)! {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        NdjsonWriter.writeRecord(&out, allocator, val)?;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    /// Serializes a slice of `JsonValue` items into newline-delimited compact JSON (`\n` per record).
    pub static fn stringifyAll(allocator: std.mem.Allocator, values: []const JsonValue): ([]u8)! {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        for (v of values) {
            NdjsonWriter.writeRecord(&out, allocator, v)?;
        }
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}
