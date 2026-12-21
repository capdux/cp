// Source: crates.io/expect-test@1.5.1 (https://github.com/rust-analyzer/expect-test, MIT OR Apache-2.0) | Upstream LOC: 730 -> CP LOC: 844 (115.6%)
// Minimalistic snapshot testing library with inline/file expectations, indentation trimming, and diff formatting.

const std = @import("std");
import { diff, Chunk, ChunkKind } from "dissimilar";
import {
    ExpectError,
    StrLitTag,
    StrLitKind,
    ByteRange,
    Location,
    LinesWithEnds,
    linesWithEnds,
    trimIndent,
    unindent,
    indentText,
    litKindForPatch,
    formatPatch,
    locateEnd,
    findStrLitLen,
    Indel,
    Patchwork,
} from "./patch.cp";

export {
    ExpectError,
    StrLitTag,
    StrLitKind,
    ByteRange,
    Location,
    LinesWithEnds,
    linesWithEnds,
    trimIndent,
    unindent,
    indentText,
    litKindForPatch,
    formatPatch,
    locateEnd,
    findStrLitLen,
    Indel,
    Patchwork,
};

pub const HELP_TEXT: []const u8 =
    "\nYou can update all `expect!` tests by running:\n\n    env UPDATE_EXPECT=1 cap test\n";

/// Returns true if the `UPDATE_EXPECT` environment variable is set.
pub fn updateExpect(): bool {
    return std.c.getenv("UPDATE_EXPECT") != null;
}

/// Source position of an `Expect` snapshot.
pub struct Position {
    pub file: []const u8,
    pub line: u32,
    pub column: u32,

    pub static fn new(file: []const u8, line: u32, column: u32): Position {
        return Position { file: file, line: line, column: column };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ExpectError![]u8 {
        return std.fmt.allocPrint(alloc, "{s}:{d}:{d}", .{ _.file, _.line, _.column }) catch ExpectError.OutOfMemory;
    }
}

/// Outcome of a non-panicking snapshot check (`Expect.checkEq` / `ExpectFile.checkEq`).
pub struct CheckResult {
    pub matched: bool,
    pub expected: []u8,
    pub actual: []u8,
    pub report: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.expected.len > 0) unsafe { alloc.free(_.expected); }
        if (_.actual.len > 0) unsafe { alloc.free(_.actual); }
        if (_.report.len > 0) unsafe { alloc.free(_.report); }
        _.expected = _.expected[0..0];
        _.actual = _.actual[0..0];
        _.report = _.report[0..0];
    }
}

/// Self-updating inline string snapshot (`expect!`).
pub struct Expect {
    pub position: Position,
    pub data: []const u8,
    pub do_indent: bool = true,

    /// Creates an inline `Expect` snapshot without source coordinates.
    pub static fn new(data: []const u8): Expect {
        return Expect {
            position: Position.new("<inline>", 1, 1),
            data: data,
            do_indent: true,
        };
    }

    /// Creates an inline `Expect` snapshot with explicit source coordinates.
    pub static fn at(file: []const u8, line: u32, column: u32, data: []const u8): Expect {
        return Expect {
            position: Position.new(file, line, column),
            data: data,
            do_indent: true,
        };
    }

    /// Controls whether in-place updates indent multiline string literals.
    pub fn indent(*_, yes: bool) {
        _.do_indent = yes;
    }

    /// Returns the raw snapshot payload.
    pub fn getData(): []const u8 {
        return _.data;
    }

    /// Returns the indentation-trimmed expected text.
    pub fn trimmed(alloc: std.mem.Allocator): ExpectError![]u8 {
        if (std.mem.indexOfScalar(u8, _.data, '\n') == null) {
            return unsafe { alloc.dupe(u8, _.data) } catch ExpectError.OutOfMemory;
        }
        return trimIndent(alloc, _.data);
    }

    /// Checks whether `actual` matches this snapshot and returns a detailed diff report on mismatch.
    pub fn checkEq(alloc: std.mem.Allocator, actual: []const u8): ExpectError!CheckResult {
        const expected = try _.trimmed(alloc);
        errdefer { unsafe { alloc.free(expected); } }

        if (std.mem.eql(u8, expected, actual)) {
            const actual_copy = unsafe { alloc.dupe(u8, actual) } catch return ExpectError.OutOfMemory;
            const empty_rep = unsafe { alloc.alloc(u8, 0) } catch return ExpectError.OutOfMemory;
            return CheckResult {
                matched: true,
                expected: expected,
                actual: actual_copy,
                report: empty_rep,
            };
        }

        const pos_str = try _.position.formatAlloc(alloc);
        defer { unsafe { alloc.free(pos_str); } }

        const rep = try formatFailure(alloc, pos_str, expected, actual, true);
        errdefer { unsafe { alloc.free(rep); } }

        const actual_copy = unsafe { alloc.dupe(u8, actual) } catch return ExpectError.OutOfMemory;
        return CheckResult {
            matched: false,
            expected: expected,
            actual: actual_copy,
            report: rep,
        };
    }

    /// Asserts that `actual` equals the trimmed snapshot text.
    /// Returns `ExpectError.AssertionFailed` on mismatch (unless `UPDATE_EXPECT` is set).
    pub fn assertEq(alloc: std.mem.Allocator, actual: []const u8): ExpectError!void {
        const expected = try _.trimmed(alloc);
        defer { unsafe { alloc.free(expected); } }

        if (std.mem.eql(u8, expected, actual)) {
            return;
        }

        if (updateExpect() && !std.mem.eql(u8, _.position.file, "<inline>")) {
            let rt = try FileRuntime.new(alloc, _);
            defer rt.deinit(alloc);
            try rt.update(alloc, _, actual);
            return;
        }

        return ExpectError.AssertionFailed;
    }

    /// Asserts that the debug representation `"{any}\n"` of `value` equals this snapshot.
    pub fn assertDebugEq(alloc: std.mem.Allocator, value: anytype): ExpectError!void {
        const formatted = std.fmt.allocPrint(alloc, "{any}\n", .{value}) catch return ExpectError.OutOfMemory;
        defer { unsafe { alloc.free(formatted); } }
        try _.assertEq(alloc, formatted);
    }

    /// Locates the `expect!` literal range inside `file_text` using `_.position`.
    pub fn locate(file_text: []const u8): Location? {
        if (_.position.line == 0 || _.position.column == 0) return null;
        const target_idx: usize = @as(usize, _.position.line - 1);
        let line_start: usize = 0;
        let line_idx: usize = 0;
        let found_start: usize? = null;
        let found_indent: usize = 0;

        let it = LinesWithEnds.new(file_text);
        while (line := it.next()) {
            if (line_idx == target_idx) {
                let col: usize = @as(usize, _.position.column - 1);
                if (col > line.len) return null;
                while (col < line.len && line[col] != '!') {
                    col += 1;
                }
                if (col >= line.len) return null;
                col += 1; // skip '!'
                while (col < line.len && (line[col] == ' ' || line[col] == '\t')) {
                    col += 1;
                }
                if (col >= line.len) return null;
                col += 1; // skip opening delimiter [, (, or {
                while (col < line.len && (line[col] == ' ' || line[col] == '\t')) {
                    col += 1;
                }
                found_start = line_start + col;
                let ind: usize = 0;
                while (ind < line.len && line[ind] == ' ') {
                    ind += 1;
                }
                found_indent = ind;
                break;
            }
            line_start += line.len;
            line_idx += 1;
        }

        const raw_start = found_start ?? return null;
        const lit_to_eof = file_text[raw_start..];
        let trim_skip: usize = 0;
        while (trim_skip < lit_to_eof.len && (lit_to_eof[trim_skip] == ' ' || lit_to_eof[trim_skip] == '\t' || lit_to_eof[trim_skip] == '\n' || lit_to_eof[trim_skip] == '\r')) {
            trim_skip += 1;
        }
        const literal_start = raw_start + trim_skip;
        const literal_len = locateEnd(lit_to_eof[trim_skip..]) ?? return null;

        return Location {
            line_indent: found_indent,
            literal_range: ByteRange { start: literal_start, end: literal_start + literal_len },
        };
    }
}

/// Self-updating external snapshot file (`expect_file!`).
pub struct ExpectFile {
    pub path: []const u8,
    pub position: []const u8,

    pub static fn new(path: []const u8): ExpectFile {
        return ExpectFile { path: path, position: "" };
    }

    pub static fn at(path: []const u8, position: []const u8): ExpectFile {
        return ExpectFile { path: path, position: position };
    }

    /// Reads the snapshot file contents, normalizing CRLF to LF.
    /// Returns an empty string if the file does not exist yet.
    pub fn readData(alloc: std.mem.Allocator): ExpectError![]u8 {
        let threaded = std.Io.Threaded.init_single_threaded;
        const io = threaded.io();
        const raw_bytes = std.Io.Dir.readFileAlloc(.cwd(), io, _.path, alloc, @enumFromInt(16 * 1024 * 1024)) catch {
            return unsafe { alloc.alloc(u8, 0) } catch ExpectError.OutOfMemory;
        };
        defer { unsafe { alloc.free(raw_bytes); } }
        return normalizeCrLf(alloc, raw_bytes);
    }

    /// Writes `contents` to the snapshot file.
    pub fn writeData(contents: []const u8): ExpectError!void {
        let threaded = std.Io.Threaded.init_single_threaded;
        const io = threaded.io();
        const f = std.Io.Dir.createFile(.cwd(), io, _.path, .{ .truncate = true }) catch return ExpectError.IoError;
        defer f.close(io);
        f.writeStreamingAll(io, contents) catch return ExpectError.IoError;
    }

    /// Checks file contents against `actual` and returns a `CheckResult`.
    pub fn checkEq(alloc: std.mem.Allocator, actual: []const u8): ExpectError!CheckResult {
        const expected = try _.readData(alloc);
        errdefer { unsafe { alloc.free(expected); } }

        if (std.mem.eql(u8, expected, actual)) {
            const actual_copy = unsafe { alloc.dupe(u8, actual) } catch return ExpectError.OutOfMemory;
            const empty_rep = unsafe { alloc.alloc(u8, 0) } catch return ExpectError.OutOfMemory;
            return CheckResult {
                matched: true,
                expected: expected,
                actual: actual_copy,
                report: empty_rep,
            };
        }

        const rep = try formatFailure(alloc, _.path, expected, actual, true);
        errdefer { unsafe { alloc.free(rep); } }
        const actual_copy = unsafe { alloc.dupe(u8, actual) } catch return ExpectError.OutOfMemory;
        return CheckResult {
            matched: false,
            expected: expected,
            actual: actual_copy,
            report: rep,
        };
    }

    /// Asserts that file contents equal `actual`. Updates the file if `UPDATE_EXPECT` is set.
    pub fn assertEq(alloc: std.mem.Allocator, actual: []const u8): ExpectError!void {
        const expected = try _.readData(alloc);
        defer { unsafe { alloc.free(expected); } }

        if (std.mem.eql(u8, expected, actual)) {
            return;
        }
        if (updateExpect()) {
            try _.writeData(actual);
            return;
        }
        return ExpectError.AssertionFailed;
    }

    /// Asserts that file contents equal `"{any}\n"` of `value`.
    pub fn assertDebugEq(alloc: std.mem.Allocator, value: anytype): ExpectError!void {
        const formatted = std.fmt.allocPrint(alloc, "{any}\n", .{value}) catch return ExpectError.OutOfMemory;
        defer { unsafe { alloc.free(formatted); } }
        try _.assertEq(alloc, formatted);
    }
}

/// Manages incremental in-place patching of a single source file.
pub struct FileRuntime {
    pub path: []const u8,
    pub original_text: []u8,
    pub patchwork: Patchwork,

    pub static fn new(alloc: std.mem.Allocator, exp: Expect): ExpectError!FileRuntime {
        let threaded = std.Io.Threaded.init_single_threaded;
        const io = threaded.io();
        const orig = std.Io.Dir.readFileAlloc(.cwd(), io, exp.position.file, alloc, @enumFromInt(16 * 1024 * 1024)) catch {
            return ExpectError.IoError;
        };
        errdefer { unsafe { alloc.free(orig); } }
        const pw = try Patchwork.new(alloc, orig);
        return FileRuntime {
            path: exp.position.file,
            original_text: orig,
            patchwork: pw,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.original_text); }
        _.patchwork.deinit(alloc);
    }

    pub fn update(*_, alloc: std.mem.Allocator, exp: Expect, actual: []const u8): ExpectError!void {
        const loc = exp.locate(_.original_text) ?? return ExpectError.InvalidLocation;
        const desired_indent: usize? = if (exp.do_indent) loc.line_indent else null;
        const patched = try formatPatch(alloc, desired_indent, actual);
        defer { unsafe { alloc.free(patched); } }
        try _.patchwork.patch(alloc, loc.literal_range, patched);

        let threaded = std.Io.Threaded.init_single_threaded;
        const io = threaded.io();
        const f = std.Io.Dir.createFile(.cwd(), io, _.path, .{ .truncate = true }) catch return ExpectError.IoError;
        defer f.close(io);
        f.writeStreamingAll(io, _.patchwork.asStr()) catch return ExpectError.IoError;
    }
}

/// Computes an ANSI-highlighted diff between `expected` and `actual` using `dissimilar.diff`.
pub fn formatDiff(alloc: std.mem.Allocator, expected: []const u8, actual: []const u8): ExpectError![]u8 {
    let chunks = diff(expected, actual);
    defer chunks.deinit();
    return formatChunks(alloc, chunks.asSlice());
}

/// Formats `dissimilar.Chunk` slices with ANSI underline red/green highlighting.
pub fn formatChunks(alloc: std.mem.Allocator, chunks: []const Chunk): ExpectError![]u8 {
    let out = std.ArrayList(u8).initCapacity(alloc, 64) catch return ExpectError.OutOfMemory;
    errdefer out.deinit(alloc);

    for (chunk of chunks) {
        switch (chunk.kind) {
            ChunkKind.Equal => {
                out.appendSlice(alloc, chunk.text) catch return ExpectError.OutOfMemory;
            },
            ChunkKind.Delete => {
                out.appendSlice(alloc, "\x1b[4m\x1b[31m") catch return ExpectError.OutOfMemory;
                out.appendSlice(alloc, chunk.text) catch return ExpectError.OutOfMemory;
                out.appendSlice(alloc, "\x1b[0m") catch return ExpectError.OutOfMemory;
            },
            ChunkKind.Insert => {
                out.appendSlice(alloc, "\x1b[4m\x1b[32m") catch return ExpectError.OutOfMemory;
                out.appendSlice(alloc, chunk.text) catch return ExpectError.OutOfMemory;
                out.appendSlice(alloc, "\x1b[0m") catch return ExpectError.OutOfMemory;
            },
        }
    }
    return out.toOwnedSlice(alloc) catch return ExpectError.OutOfMemory;
}

/// Formats the full rust-analyzer style expect-test failure diagnostic.
pub fn formatFailure(
    alloc: std.mem.Allocator,
    position: []const u8,
    expected: []const u8,
    actual: []const u8,
    show_help: bool,
): ExpectError![]u8 {
    const diff_str = try formatDiff(alloc, expected, actual);
    defer { unsafe { alloc.free(diff_str); } }
    const help = if (show_help) HELP_TEXT else "";

    return std.fmt.allocPrint(
        alloc,
        "\n\x1b[1m\x1b[91merror\x1b[97m: expect test failed\x1b[0m\n   \x1b[1m\x1b[34m-->\x1b[0m {s}\n{s}\n\x1b[1mExpect\x1b[0m:\n----\n{s}\n----\n\n\x1b[1mActual\x1b[0m:\n----\n{s}\n----\n\n\x1b[1mDiff\x1b[0m:\n----\n{s}\n----\n",
        .{ position, help, expected, actual, diff_str },
    ) catch ExpectError.OutOfMemory;
}

fn normalizeCrLf(alloc: std.mem.Allocator, input: []const u8): ExpectError![]u8 {
    let out = std.ArrayList(u8).initCapacity(alloc, input.len) catch return ExpectError.OutOfMemory;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r' && i + 1 < input.len && input[i + 1] == '\n') {
            out.append(alloc, '\n') catch return ExpectError.OutOfMemory;
            i += 2;
        } else {
            out.append(alloc, input[i]) catch return ExpectError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc) catch return ExpectError.OutOfMemory;
}
