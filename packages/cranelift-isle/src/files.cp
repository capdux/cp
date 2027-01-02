// Source file storage, line-offset mapping, and source positions for ISLE.
// Ported from `crates.io/cranelift-isle@0.138.1/src/files.rs`.

const std = @import("std");

import { ManagedVec } from "cap:col";

/// A prefix to replace when formatting source file names in generated code and diagnostics.
pub struct Prefix {
    /// The path prefix to match.
    pub prefix: []const u8 = "",
    /// The replacement name for the matched prefix.
    pub name: []const u8 = "",

    /// Construct a new `Prefix` mapping.
    pub static fn init(prefix: []const u8, name: []const u8): Prefix {
        return Prefix {
            prefix: prefix,
            name: name,
        };
    }
}

/// A source position identifying a file index and byte offset within that file.
pub struct Pos {
    /// This source position's file index in `Files`.
    pub file: usize = 0;
    /// This source position's byte offset in the file.
    pub offset: usize = 0;

    /// Create a new `Pos`.
    pub static fn new(file: usize, offset: usize): Pos {
        return Pos {
            file: file,
            offset: offset,
        };
    }

    /// Return the default (unknown) position `{ file: 0, offset: 0 }`.
    pub static fn defaultPos(): Pos {
        return Pos { file: 0, offset: 0 };
    }

    /// Report whether the position is unknown (equal to default).
    pub fn isUnknown(): bool {
        return _.file == 0 and _.offset == 0;
    }

    /// Check equality with another `Pos`.
    pub fn eql(other: Pos): bool {
        return _.file == other.file and _.offset == other.offset;
    }

    /// Compare two positions lexicographically by `(file, offset)`.
    pub fn cmp(other: Pos): i32 {
        if (_.file < other.file) return -1;
        if (_.file > other.file) return 1;
        if (_.offset < other.offset) return -1;
        if (_.offset > other.offset) return 1;
        return 0;
    }

    /// Print this source position as `file.isle line 12`.
    pub fn prettyPrintLine(alloc: std.mem.Allocator, files: *const Files): ![]u8 {
        const name = files.fileName(_.file) orelse "<unknown>";
        let line_num: usize = 0;
        if (_.file < files.file_line_maps.items.len) {
            line_num = files.file_line_maps.items[_.file].line(_.offset);
        }
        return std.fmt.allocPrint(alloc, "{s} line {d}", .{ name, line_num });
    }
}

/// Mapping from 0-based line number to the byte position immediately following each `\n`.
pub struct LineMap {
    /// Byte offsets immediately after each newline character.
    pub line_ends: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);

    /// Construct an empty `LineMap`.
    pub static fn empty(): LineMap {
        return LineMap {};
    }

    /// Build a `LineMap` by scanning `text` for newline (`\n`) bytes.
    pub static fn fromStr(alloc: std.mem.Allocator, text: []const u8): !LineMap {
        let line_ends = ManagedVec<usize>.init(alloc);
        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == '\n') {
                try line_ends.push(i + 1);
            }
            i += 1;
        }
        return LineMap { line_ends: line_ends };
    }

    /// Free allocated memory owned by this `LineMap`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.line_ends.deinit();
    }

    /// Clone this `LineMap`.
    pub fn clone(alloc: std.mem.Allocator): !LineMap {
        let out = ManagedVec<usize>.init(alloc);
        try out.appendSlice(_.line_ends.items);
        return LineMap { line_ends: out };
    }

    /// Get the 0-based line number on which byte offset `pos` occurs.
    /// Equivalent to Rust's `partition_point(|&end| end <= pos)`.
    pub fn line(pos: usize): usize {
        let lo: usize = 0;
        let hi: usize = _.line_ends.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.line_ends.items[mid] <= pos) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Get the starting byte position of the line following `line_idx`, if in bounds.
    pub fn get(line_idx: usize): usize? {
        if (line_idx < _.line_ends.items.len) {
            return _.line_ends.items[line_idx];
        }
        return null;
    }

    /// Index directly into `line_ends`.
    pub fn at(line_idx: usize): usize {
        return _.line_ends.items[line_idx];
    }

    /// Return the number of recorded newline offsets.
    pub fn len(): usize {
        return _.line_ends.items.len;
    }
}

/// Pair of file name and file contents for `Files.fromNamesAndContents`.
pub struct NamedSource {
    pub name: []const u8 = "",
    pub contents: []const u8 = "",

    pub static fn init(name: []const u8, contents: []const u8): NamedSource {
        return NamedSource {
            name: name,
            contents: contents,
        };
    }
}

/// Replace the first matching prefix in `path` with its configured replacement name.
pub fn replacePrefixes(alloc: std.mem.Allocator, prefixes: []const Prefix, path: []const u8): ![]u8 {
    for (p of prefixes) {
        if (std.mem.startsWith(u8, path, p.prefix)) {
            const rest = path[p.prefix.len..];
            return std.fmt.allocPrint(alloc, "{s}{s}", .{ p.name, rest });
        }
    }
    return unsafe { alloc.dupe(u8, path) };
}

/// Arena of input ISLE source files, their names, texts, and line maps.
pub struct Files {
    /// Arena of filenames from the input source, indexed via `Pos.file`.
    pub file_names: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator);
    /// Arena of file source texts, indexed via `Pos.file`.
    pub file_texts: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator);
    /// Arena of file line maps, indexed via `Pos.file`.
    pub file_line_maps: ManagedVec<LineMap> = ManagedVec<LineMap>.init(std.heap.page_allocator);

    /// Construct an empty `Files` arena.
    pub static fn empty(): Files {
        return Files {};
    }

    /// Free all owned strings and line maps.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (name of _.file_names.items) {
            unsafe { alloc.free(name); }
        }
        _.file_names.deinit();
        for (text of _.file_texts.items) {
            unsafe { alloc.free(text); }
        }
        _.file_texts.deinit();
        let i: usize = 0;
        while (i < _.file_line_maps.items.len) {
            _.file_line_maps.items[i].deinit(alloc);
            i += 1;
        }
        _.file_line_maps.deinit();
    }

    /// Add a single file `(name, contents)` to the arena and return its file index.
    pub fn addFile(*_, alloc: std.mem.Allocator, name: []const u8, contents: []const u8): !usize {
        if (_.file_names.capacity() == 0) _.file_names.alloc = alloc;
        if (_.file_texts.capacity() == 0) _.file_texts.alloc = alloc;
        if (_.file_line_maps.capacity() == 0) _.file_line_maps.alloc = alloc;

        const dup_name = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(dup_name); } }
        const dup_text = try unsafe { alloc.dupe(u8, contents) };
        errdefer { unsafe { alloc.free(dup_text); } }
        let lm = try LineMap.fromStr(alloc, dup_text);
        errdefer lm.deinit(alloc);

        const idx = _.file_names.items.len;
        try _.file_names.push(dup_name);
        try _.file_texts.push(dup_text);
        try _.file_line_maps.push(lm);
        return idx;
    }

    /// Construct a `Files` arena from an array of `(name, contents)` entries.
    pub static fn fromNamesAndContents(alloc: std.mem.Allocator, entries: []const NamedSource): !Files {
        let files = Files.empty();
        errdefer files.deinit(alloc);
        for (entry of entries) {
            * = try files.addFile(alloc, entry.name, entry.contents);
        }
        return files;
    }

    /// Construct a `Files` arena by reading files from disk paths and applying prefix replacements.
    pub static fn fromPaths(
        alloc: std.mem.Allocator,
        paths: []const []const u8,
        prefixes: []const Prefix,
    ): !Files {
        let files = Files.empty();
        errdefer files.deinit(alloc);
        files.file_names.alloc = alloc;
        files.file_texts.alloc = alloc;
        files.file_line_maps.alloc = alloc;
        for (path of paths) {
            const contents = try std.fs.cwd().readFileAlloc(alloc, path, 64 * 1024 * 1024);
            errdefer { unsafe { alloc.free(contents); } }
            const display_name = try replacePrefixes(alloc, prefixes, path);
            errdefer { unsafe { alloc.free(display_name); } }
            let lm = try LineMap.fromStr(alloc, contents);
            errdefer lm.deinit(alloc);
            try files.file_names.push(display_name);
            try files.file_texts.push(contents);
            try files.file_line_maps.push(lm);
        }
        return files;
    }

    /// Return the number of files in this arena.
    pub fn len(): usize {
        return _.file_names.items.len;
    }

    /// Return the name of `file`, if in bounds.
    pub fn fileName(file: usize): ([]const u8)? {
        if (file < _.file_names.items.len) {
            return _.file_names.items[file];
        }
        return null;
    }

    /// Return the source text of `file`, if in bounds.
    pub fn fileText(file: usize): ([]const u8)? {
        if (file < _.file_texts.items.len) {
            return _.file_texts.items[file];
        }
        return null;
    }

    /// Return a pointer to the `LineMap` of `file`, if in bounds.
    pub fn fileLineMap(*_, file: usize): (*const LineMap)? {
        if (file < _.file_line_maps.items.len) {
            return &_.file_line_maps.items[file];
        }
        return null;
    }
}
