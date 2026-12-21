const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";

pub struct HeaderEntry {
    pub name: []u8,
    pub value: []u8,
}

pub struct Headers {
    pub entries: std.ArrayListUnmanaged(HeaderEntry) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            unsafe { alloc.free(_.entries.items[i].name); }
            unsafe { alloc.free(_.entries.items[i].value); }
        }
        _.entries.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            unsafe { alloc.free(_.entries.items[i].name); }
            unsafe { alloc.free(_.entries.items[i].value); }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn set(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                const vdup = try unsafe { alloc.dupe(u8, value) };
                unsafe { alloc.free(_.entries.items[i].value); }
                _.entries.items[i].value = vdup;
                return;
            }
        }
        const ndup = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(ndup); } }
        const vdup = try unsafe { alloc.dupe(u8, value) };
        try _.entries.append(alloc, HeaderEntry { name: ndup, value: vdup });
    }

    pub fn append(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                const old = _.entries.items[i].value;
                let combined = try unsafe { alloc.alloc(u8, old.len + 2 + value.len) };
                @memcpy(combined[0..old.len], old);
                combined[old.len] = ',';
                combined[old.len + 1] = ' ';
                @memcpy(combined[old.len + 2..], value);
                unsafe { alloc.free(old); }
                _.entries.items[i].value = combined;
                return;
            }
        }
        try _.set(alloc, name, value);
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn toWireString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (i of 0.._.entries.items.len) {
            try out.appendSlice(_.entries.items[i].name);
            try out.appendSlice(": ");
            try out.appendSlice(_.entries.items[i].value);
            try out.appendSlice("\r\n");
        }
        return try out.toOwnedSlice();
    }
}

pub struct StreamReader {
    pub buf: std.ArrayListUnmanaged(u8) = .empty,
    pub offset: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.offset = 0;
    }

    pub fn available(): usize {
        if (_.offset >= _.buf.items.len) return 0;
        return _.buf.items.len - _.offset;
    }

    pub fn put(*_, alloc: std.mem.Allocator, chunk: []const u8): !void {
        if (chunk.len == 0) return;
        if (_.offset > 0 && _.offset == _.buf.items.len) {
            _.buf.clearRetainingCapacity();
            _.offset = 0;
        }
        try _.buf.appendSlice(alloc, chunk);
    }

    pub fn read(*_, alloc: std.mem.Allocator, length: usize): !([]u8)? {
        if (length == 0) return try unsafe { alloc.alloc(u8, 0) };
        if (_.available() < length) return null;
        const out = try unsafe { alloc.dupe(u8, _.buf.items[_.offset.._.offset + length]) };
        _.offset += length;
        _.compact();
        return out;
    }

    pub fn readByte(*_): u8? {
        if (_.available() == 0) return null;
        const b = _.buf.items[_.offset];
        _.offset += 1;
        _.compact();
        return b;
    }

    pub fn peekSlice(): []const u8 {
        if (_.offset >= _.buf.items.len) return "";
        return _.buf.items[_.offset.._.buf.items.len];
    }

    pub fn consume(*_, n: usize) {
        const avail = _.available();
        _.offset += if (n > avail) avail else n;
        _.compact();
    }

    fn compact(*_) {
        if (_.offset == 0) return;
        if (_.offset >= _.buf.items.len) {
            _.buf.clearRetainingCapacity();
            _.offset = 0;
        } else if (_.offset >= 4096) {
            const rem = _.buf.items.len - _.offset;
            std.mem.copyForwards(u8, _.buf.items[0..rem], _.buf.items[_.offset.._.buf.items.len]);
            _.buf.items.len = rem;
            _.offset = 0;
        }
    }
}
