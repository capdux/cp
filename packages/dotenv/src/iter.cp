// packages/dotenv/src/iter.cp — Line iterator and environment loader for dotenv

const std = @import("std");
import { DotenvError } from "./errors.cp";
import { SubstitutionMap, ParsedLine, parseLine } from "./parse.cp";

@c {
    extern fn setenv(name: [*:0]const u8, value: [*:0]const u8, overwrite: c_int): c_int;
}

/// Read an environment variable from the current process, returning `null` if absent.
pub fn getProcessEnv(alloc: std.mem.Allocator, key: string): ([]const u8)? {
    if (key.len == 0) return null;
    const zkey = alloc.dupeSentinel(u8, key, 0) catch return null;
    defer { unsafe { alloc.free(zkey); } }
    const raw = std.c.getenv(zkey) orelse return null;
    return std.mem.span(raw);
}

/// Set an environment variable in the current process (`overwrite = false` preserves existing).
pub fn setProcessEnv(alloc: std.mem.Allocator, key: string, value: string, overwrite: bool): bool {
    const zkey = alloc.dupeSentinel(u8, key, 0) catch return false;
    defer { unsafe { alloc.free(zkey); } }
    const zval = alloc.dupeSentinel(u8, value, 0) catch return false;
    defer { unsafe { alloc.free(zval); } }
    const flag: c_int = if (overwrite) 1 else 0;
    return setenv(zkey, zval, flag) == 0;
}

/// Iterator over parsed `(key, value)` pairs from `.env` text content (`dotenv::Iter`).
pub struct Iter {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    content: string = "";
    owned_content: bool = false;
    offset: usize = 0;
    substitution_data: SubstitutionMap = SubstitutionMap {};

    /// Create an iterator over in-memory `.env` text (borrowed).
    pub static fn fromStr(alloc: std.mem.Allocator, content: string): Iter {
        return Iter {
            alloc: alloc,
            content: content,
            owned_content: false,
            offset: 0,
            substitution_data: SubstitutionMap.init(alloc),
        };
    }

    /// Create an iterator taking ownership of heap-allocated `.env` text.
    pub static fn fromOwned(alloc: std.mem.Allocator, content: string): Iter {
        return Iter {
            alloc: alloc,
            content: content,
            owned_content: true,
            offset: 0,
            substitution_data: SubstitutionMap.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.substitution_data.deinit();
        if (_.owned_content and _.content.len > 0) {
            unsafe { _.alloc.free(_.content); }
            _.content = "";
            _.owned_content = false;
        }
    }

    fn nextRawLine(*_): ([]const u8)? {
        if (_.offset >= _.content.len) return null;
        const start = _.offset;
        let end = start;
        while (end < _.content.len and _.content[end] != '\n') {
            end += 1;
        }
        _.offset = if (end < _.content.len) end + 1 else end;
        if (end > start and _.content[end - 1] == '\r') {
            end -= 1;
        }
        return _.content[start..end];
    }

    /// Yield the next parsed key/value item, or `null` at EOF.
    /// Comments and blank lines are automatically skipped.
    pub fn next(*_): ParsedLine? {
        while (raw := _.nextRawLine()) {
            let parsed = parseLine(_.alloc, raw, &_.substitution_data);
            if (!parsed.isOk()) {
                return parsed;
            }
            if (parsed.has_item) {
                return parsed;
            }
            parsed.deinit();
        }
        return null;
    }

    /// Load all entries into the current process environment without overwriting existing vars.
    pub fn load(*_): DotenvError {
        while (item := _.next()) {
            let entry = item;
            if (!entry.isOk()) {
                const err_out = entry.err;
                entry.err = DotenvError.ok();
                entry.deinit();
                return err_out;
            }
            if (getProcessEnv(_.alloc, entry.key) == null) {
                * = setProcessEnv(_.alloc, entry.key, entry.value, false);
            }
            entry.deinit();
        }
        return DotenvError.ok();
    }
}
