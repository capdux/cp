// Capability-confined INI/properties configuration file parser, editor, and atomic writer
// backed by `cap-std::fs::Dir`.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CapIoError } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { atomicWriteFile } from "./fs_dir_ext.cp";

/// Single `(section, key, value)` entry inside a `CapConfigDoc`.
pub struct ConfigEntry {
    section: []u8;
    key: []u8;
    value: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.section); }
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// Structured key/value configuration document loaded from and saved atomically to a capability `Dir`.
pub struct CapConfigDoc {
    allocator: std.mem.Allocator;
    entries: std.ArrayListUnmanaged(ConfigEntry);

    pub static fn init(allocator: std.mem.Allocator): CapConfigDoc {
        return .{
            .allocator = allocator,
            .entries = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Parse INI/properties text supporting `[section]`, `key = value`, and `#` / `;` comments.
    pub static fn parse(allocator: std.mem.Allocator, text: []const u8): CapConfigDoc! {
        let doc = CapConfigDoc.init(allocator);
        errdefer doc.deinit();

        let cur_section: []const u8 = "";
        let start: usize = 0;
        let i: usize = 0;
        while (i <= text.len) {
            if (i == text.len || text[i] == '\n') {
                const line = std.mem.trim(u8, text[start..i], " \r\t");
                if (line.len > 0 && line[0] != '#' && line[0] != ';') {
                    if (line[0] == '[') {
                        if (line[line.len - 1] != ']') {
                            return CapIoError.InvalidData;
                        }
                        cur_section = std.mem.trim(u8, line[1..line.len - 1], " \t");
                    } else if (eq := std.mem.indexOfScalar(u8, line, '=')) {
                        const k = std.mem.trim(u8, line[0..eq], " \t");
                        const v = std.mem.trim(u8, line[eq + 1..], " \t");
                        if (k.len == 0) {
                            return CapIoError.InvalidData;
                        }
                        try doc.set(cur_section, k, v);
                    } else {
                        return CapIoError.InvalidData;
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        return doc;
    }

    /// Load a configuration document from `rel_path` strictly beneath `dir`.
    pub static fn loadFromDir(allocator: std.mem.Allocator, dir: Dir, rel_path: []const u8): CapConfigDoc! {
        const text = try dir.readToString(rel_path);
        defer { unsafe { allocator.free(text); } }
        return CapConfigDoc.parse(allocator, text);
    }

    /// Set or update `(section, key)` to `value`.
    pub fn set(*_, section: []const u8, key: []const u8, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].section, section) &&
                std.mem.eql(u8, _.entries.items[i].key, key))
            {
                const nv = try unsafe { _.allocator.dupe(u8, value) };
                unsafe { _.allocator.free(_.entries.items[i].value); }
                _.entries.items[i].value = nv;
                return;
            }
            i += 1;
        }
        const s_dup = try unsafe { _.allocator.dupe(u8, section) };
        errdefer { unsafe { _.allocator.free(s_dup); } }
        const k_dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k_dup); } }
        const v_dup = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v_dup); } }
        try _.entries.append(_.allocator, .{
            .section = s_dup,
            .key = k_dup,
            .value = v_dup,
        });
    }

    pub fn get(section: []const u8, key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].section, section) &&
                std.mem.eql(u8, _.entries.items[i].key, key))
            {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn getInt(section: []const u8, key: []const u8): i64? {
        const raw = _.get(section, key) orelse return null;
        return std.fmt.parseInt(i64, raw, 10) catch null;
    }

    pub fn getBool(section: []const u8, key: []const u8): bool? {
        const raw = _.get(section, key) orelse return null;
        if (std.ascii.eqlIgnoreCase(raw, "true") || std.mem.eql(u8, raw, "1") || std.ascii.eqlIgnoreCase(raw, "yes")) {
            return true;
        }
        if (std.ascii.eqlIgnoreCase(raw, "false") || std.mem.eql(u8, raw, "0") || std.ascii.eqlIgnoreCase(raw, "no")) {
            return false;
        }
        return null;
    }

    pub fn remove(*_, section: []const u8, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].section, section) &&
                std.mem.eql(u8, _.entries.items[i].key, key))
            {
                let ent = _.entries.orderedRemove(i);
                ent.deinit(_.allocator);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Serialize this document back into INI text format.
    pub fn serializeAlloc(allocator: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(allocator);

        let last_section: []const u8 = "";
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (!std.mem.eql(u8, e.section, last_section)) {
                if (out.items.len > 0) {
                    try out.appendByte('\n');
                }
                if (e.section.len > 0) {
                    try out.appendByte('[');
                    try out.appendSlice(e.section);
                    try out.appendSlice("]\n");
                }
                last_section = e.section;
            }
            try out.appendSlice(e.key);
            try out.appendSlice(" = ");
            try out.appendSlice(e.value);
            try out.appendByte('\n');
            i += 1;
        }
        return out.toOwnedSlice();
    }

    /// Atomically persist this configuration document to `rel_path` inside `dir`.
    pub fn saveToDir(allocator: std.mem.Allocator, dir: Dir, rel_path: []const u8): void! {
        const text = try _.serializeAlloc(allocator);
        defer { unsafe { allocator.free(text); } }
        try atomicWriteFile(allocator, dir, rel_path, text);
    }

    /// Count how many keys belong to `section`.
    pub fn countInSection(section: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].section, section)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Return true if `(section, key)` is present.
    pub fn hasKey(section: []const u8, key: []const u8): bool {
        return _.get(section, key) != null;
    }

    /// Copy all entries from `other` into this document, overwriting colliding keys.
    pub fn mergeFrom(*_, other: *const CapConfigDoc): void! {
        let i: usize = 0;
        while (i < other.entries.items.len) {
            const e = other.entries.items[i];
            try _.set(e.section, e.key, e.value);
            i += 1;
        }
    }

    /// Clear all entries from this document.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    /// Get a string value with a fallback default.
    pub fn getOrDefault(section: []const u8, key: []const u8, default_val: []const u8): []const u8 {
        return _.get(section, key) orelse default_val;
    }

    /// Get an integer value with a fallback default.
    pub fn getIntOrDefault(section: []const u8, key: []const u8, default_val: i64): i64 {
        return _.getInt(section, key) orelse default_val;
    }

    /// Get a boolean value with a fallback default.
    pub fn getBoolOrDefault(section: []const u8, key: []const u8, default_val: bool): bool {
        return _.getBool(section, key) orelse default_val;
    }
}
