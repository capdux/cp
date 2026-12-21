// SourceMapBuilder: ergonomic incremental construction and deduplication of SourceMap v3.
const std = @import("std");
import { DebugId, NO_ID } from "./errors.cp";
import { SourceView } from "./sourceview.cp";
import { RawToken, SourceMap } from "./types.cp";

/// Incremental builder for constructing `SourceMap` instances with automatic source/name deduplication.
pub struct SourceMapBuilder {
    pub file: ([]u8)?,
    pub source_root: ([]u8)?,
    pub debug_id: DebugId?,
    pub name_map: std.StringHashMap(u32),
    pub names: std.ArrayList([]u8),
    pub source_map: std.StringHashMap(u32),
    pub sources: std.ArrayList([]u8),
    pub source_contents: std.ArrayList(([]u8)?),
    pub ignore_list: std.ArrayList(u32),
    pub tokens: std.ArrayList(RawToken),

    pub static fn init(allocator: std.mem.Allocator, file: ([]const u8)?): SourceMapBuilder! {
        let owned_file: ([]u8)? = null;
        if (f := file) {
            owned_file = try unsafe { allocator.dupe(u8, f) };
        }
        return SourceMapBuilder {
            .file = owned_file,
            .source_root = null,
            .debug_id = null,
            .name_map = std.StringHashMap(u32).init(allocator),
            .names = std.ArrayList([]u8).empty,
            .source_map = std.StringHashMap(u32).init(allocator),
            .sources = std.ArrayList([]u8).empty,
            .source_contents = std.ArrayList(([]u8)?).empty,
            .ignore_list = std.ArrayList(u32).empty,
            .tokens = std.ArrayList(RawToken).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (f := _.file) unsafe { allocator.free(f); }
        if (sr := _.source_root) unsafe { allocator.free(sr); }
        _.name_map.deinit();
        for (i of 0.._.names.items.len) unsafe { allocator.free(_.names.items[i]); }
        _.names.deinit(allocator);
        _.source_map.deinit();
        for (i of 0.._.sources.items.len) unsafe { allocator.free(_.sources.items[i]); }
        _.sources.deinit(allocator);
        for (i of 0.._.source_contents.items.len) {
            if (sc := _.source_contents.items[i]) unsafe { allocator.free(sc); }
        }
        _.source_contents.deinit(allocator);
        _.ignore_list.deinit(allocator);
        _.tokens.deinit(allocator);
    }

    pub fn setDebugId(*_, debug_id: DebugId?) {
        _.debug_id = debug_id;
    }

    pub fn setFile(*_, allocator: std.mem.Allocator, value: ([]const u8)?)! {
        if (old := _.file) {
            unsafe { allocator.free(old); }
            _.file = null;
        }
        if (v := value) {
            _.file = try unsafe { allocator.dupe(u8, v) };
        }
    }

    pub fn getFile(): ([]const u8)? {
        return _.file;
    }

    pub fn setSourceRoot(*_, allocator: std.mem.Allocator, value: ([]const u8)?)! {
        if (old := _.source_root) {
            unsafe { allocator.free(old); }
            _.source_root = null;
        }
        if (v := value) {
            _.source_root = try unsafe { allocator.dupe(u8, v) };
        }
    }

    pub fn getSourceRoot(): ([]const u8)? {
        return _.source_root;
    }

    /// Registers a source file path (deduplicated) and returns its 0-based source ID.
    pub fn addSource(*_, allocator: std.mem.Allocator, src: []const u8): u32! {
        if (existing := _.source_map.get(src)) {
            return existing;
        }
        const id: u32 = @intCast(_.sources.items.len);
        const owned = try unsafe { allocator.dupe(u8, src) };
        errdefer { unsafe { allocator.free(owned); } }
        try _.sources.append(allocator, owned);
        try _.source_contents.append(allocator, null);
        try _.source_map.put(owned, id);
        return id;
    }

    pub fn getSource(src_id: u32): ([]const u8)? {
        const i: usize = @intCast(src_id);
        if (i >= _.sources.items.len) return null;
        return _.sources.items[i];
    }

    pub fn setSourceContents(*_, allocator: std.mem.Allocator, src_id: u32, contents: ([]const u8)?)! {
        const i: usize = @intCast(src_id);
        while (_.source_contents.items.len <= i) {
            try _.source_contents.append(allocator, null);
        }
        if (old := _.source_contents.items[i]) {
            unsafe { allocator.free(old); }
            _.source_contents.items[i] = null;
        }
        if (c := contents) {
            _.source_contents.items[i] = try unsafe { allocator.dupe(u8, c) };
        }
    }

    pub fn addToIgnoreList(*_, allocator: std.mem.Allocator, src_id: u32)! {
        for (i of 0.._.ignore_list.items.len) {
            if (_.ignore_list.items[i] == src_id) return;
        }
        try _.ignore_list.append(allocator, src_id);
    }

    /// Registers a symbol name (deduplicated) and returns its 0-based name ID.
    pub fn addName(*_, allocator: std.mem.Allocator, name: []const u8): u32! {
        if (existing := _.name_map.get(name)) {
            return existing;
        }
        const id: u32 = @intCast(_.names.items.len);
        const owned = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(owned); } }
        try _.names.append(allocator, owned);
        try _.name_map.put(owned, id);
        return id;
    }

    pub fn getName(name_id: u32): ([]const u8)? {
        const i: usize = @intCast(name_id);
        if (i >= _.names.items.len) return null;
        return _.names.items[i];
    }

    /// Adds a high-level mapping from generated `(dst_line, dst_col)` to original `(src_line, src_col)`
    /// with optional `source` path and `name`.
    pub fn add(
        *_,
        allocator: std.mem.Allocator,
        dst_line: u32,
        dst_col: u32,
        src_line: u32,
        src_col: u32,
        source: ([]const u8)?,
        name: ([]const u8)?,
    ): RawToken! {
        return _.addWithRange(allocator, dst_line, dst_col, src_line, src_col, source, name, false);
    }

    /// Like `add()`, with explicit `is_range` flag for range-mapped tokens.
    pub fn addWithRange(
        *_,
        allocator: std.mem.Allocator,
        dst_line: u32,
        dst_col: u32,
        src_line: u32,
        src_col: u32,
        source: ([]const u8)?,
        name: ([]const u8)?,
        is_range: bool,
    ): RawToken! {
        const src_id: u32 = if (s := source) try _.addSource(allocator, s) else NO_ID;
        const name_id: u32 = if (n := name) try _.addName(allocator, n) else NO_ID;
        return _.addRaw(allocator, dst_line, dst_col, src_line, src_col, src_id, name_id, is_range);
    }

    /// Adds a raw pre-indexed mapping token directly.
    pub fn addRaw(
        *_,
        allocator: std.mem.Allocator,
        dst_line: u32,
        dst_col: u32,
        src_line: u32,
        src_col: u32,
        src_id: u32,
        name_id: u32,
        is_range: bool,
    ): RawToken! {
        const tok = RawToken {
            .dst_line = dst_line,
            .dst_col = dst_col,
            .src_line = src_line,
            .src_col = src_col,
            .src_id = src_id,
            .name_id = name_id,
            .is_range = is_range,
        };
        try _.tokens.append(allocator, tok);
        return tok;
    }

    /// Builds a finalized, indexed `SourceMap` from the builder's state (cloning strings so the builder can still be deinited safely).
    pub fn intoSourceMap(allocator: std.mem.Allocator): SourceMap! {
        let sm = SourceMap.init();
        errdefer sm.deinit(allocator);

        try sm.setFile(allocator, _.file);
        try sm.setSourceRoot(allocator, _.source_root);
        sm.setDebugId(_.debug_id);

        for (i of 0.._.sources.items.len) {
            try sm.sources.append(allocator, try unsafe { allocator.dupe(u8, _.sources.items[i]) });
            if (i < _.source_contents.items.len) {
                try sm.setSourceContents(allocator, @intCast(i), _.source_contents.items[i]);
            } else {
                try sm.source_contents.append(allocator, null);
                try sm.source_views.append(allocator, null);
            }
        }

        for (i of 0.._.names.items.len) {
            try sm.names.append(allocator, try unsafe { allocator.dupe(u8, _.names.items[i]) });
        }

        for (i of 0.._.ignore_list.items.len) {
            try sm.ignore_list.append(allocator, _.ignore_list.items[i]);
        }

        for (i of 0.._.tokens.items.len) {
            try sm.tokens.append(allocator, _.tokens.items[i]);
        }

        try sm.rebuildIndex(allocator);
        return sm;
    }
}
