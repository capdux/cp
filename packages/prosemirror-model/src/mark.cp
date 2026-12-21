import { Attrs, AttrValue, compareDeep, writeJsonString } from "./attrs.cp";
const std = @import("std");

pub struct Mark {
    pub type_name: []u8 = "",
    pub rank: usize = 0,
    pub excludes: []u8 = "",
    pub attrs: Attrs = Attrs.init(),

    pub static fn init(allocator: std.mem.Allocator, type_name: []const u8, rank: usize, excludes: []const u8, attrs: Attrs): !Mark {
        const name_dup = try unsafe { allocator.dupe(u8, type_name) };
        errdefer { unsafe { allocator.free(name_dup); } }
        const exc_dup = try unsafe { allocator.dupe(u8, excludes) };
        errdefer { unsafe { allocator.free(exc_dup); } }
        const attrs_dup = try attrs.clone(allocator);
        return Mark{
            type_name: name_dup,
            rank: rank,
            excludes: exc_dup,
            attrs: attrs_dup,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !Mark {
        return try Mark.init(allocator, _.type_name, _.rank, _.excludes, _.attrs);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.type_name.len > 0) unsafe { allocator.free(_.type_name); }
        if (_.excludes.len > 0) unsafe { allocator.free(_.excludes); }
        _.attrs.deinit(allocator);
        _.type_name = "";
        _.excludes = "";
    }

    pub fn eq(other: Mark): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) return false;
        return compareDeep(_.attrs, other.attrs);
    }

    pub fn excludesType(other_type_name: []const u8): bool {
        if (_.excludes.len == 0) return false;
        if (std.mem.eql(u8, _.excludes, "_")) return true;
        let it = std.mem.splitScalar(u8, _.excludes, ' ');
        while (tok := it.next()) {
            if (tok.len > 0 && std.mem.eql(u8, tok, other_type_name)) {
                return true;
            }
        }
        return false;
    }

    pub fn isInSet(set: []const Mark): bool {
        for (m of set) {
            if (_.eq(m)) return true;
        }
        return false;
    }

    pub fn addToSet(allocator: std.mem.Allocator, set: []const Mark): ![]Mark {
        let copy = std.ArrayList(Mark).empty;
        errdefer {
            for (i of 0..copy.items.len) {
                copy.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            copy.deinit(allocator);
        }
        let placed = false;
        for (other of set) {
            if (_.eq(other)) {
                // Already in set: return cloned copy of original set
                for (j of 0..copy.items.len) {
                    copy.items[@as(usize, @intCast(j))].deinit(allocator);
                }
                copy.deinit(allocator);
                return try cloneMarkSet(allocator, set);
            }
            if (_.excludesType(other.type_name)) {
                continue;
            }
            if (other.excludesType(_.type_name)) {
                for (j of 0..copy.items.len) {
                    copy.items[@as(usize, @intCast(j))].deinit(allocator);
                }
                copy.deinit(allocator);
                return try cloneMarkSet(allocator, set);
            }
            if (!placed && other.rank > _.rank) {
                try copy.append(allocator, try _.clone(allocator));
                placed = true;
            }
            try copy.append(allocator, try other.clone(allocator));
        }
        if (!placed) {
            try copy.append(allocator, try _.clone(allocator));
        }
        return try copy.toOwnedSlice(allocator);
    }

    pub fn removeFromSet(allocator: std.mem.Allocator, set: []const Mark): ![]Mark {
        let out = std.ArrayList(Mark).empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            out.deinit(allocator);
        }
        for (other of set) {
            if (!_.eq(other)) {
                try out.append(allocator, try other.clone(allocator));
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, "{\"type\":");
        try writeJsonString(allocator, out, _.type_name);
        if (!_.attrs.isEmpty()) {
            try out.appendSlice(allocator, ",\"attrs\":");
            try _.attrs.writeJson(allocator, out);
        }
        try out.append(allocator, '}');
    }

    pub static fn sameSet(a: []const Mark, b: []const Mark): bool {
        if (a.len != b.len) return false;
        for (i of 0..a.len) {
            const idx = @as(usize, @intCast(i));
            if (!a[idx].eq(b[idx])) return false;
        }
        return true;
    }

    pub static fn setFrom(allocator: std.mem.Allocator, marks: []const Mark): ![]Mark {
        if (marks.len == 0) return try unsafe { allocator.alloc(Mark, 0) };
        let result = try unsafe { allocator.alloc(Mark, 0) };
        for (m of marks) {
            const next = try m.addToSet(allocator, result);
            freeMarkSet(allocator, result);
            result = next;
        }
        return result;
    }
}

pub fn cloneMarkSet(allocator: std.mem.Allocator, set: []const Mark): ![]Mark {
    let out = try unsafe { allocator.alloc(Mark, set.len) };
    let built: usize = 0;
    errdefer {
        for (i of 0..built) {
            out[@as(usize, @intCast(i))].deinit(allocator);
        }
        unsafe { allocator.free(out); }
    }
    for (i of 0..set.len) {
        const idx = @as(usize, @intCast(i));
        out[idx] = try set[idx].clone(allocator);
        built += 1;
    }
    return out;
}

pub fn freeMarkSet(allocator: std.mem.Allocator, set: []Mark) {
    for (i of 0..set.len) {
        set[@as(usize, @intCast(i))].deinit(allocator);
    }
    if (set.len > 0) unsafe { allocator.free(set); }
}

pub fn markTypeInSet(type_name: []const u8, set: []const Mark): Mark? {
    for (m of set) {
        if (std.mem.eql(u8, m.type_name, type_name)) return m;
    }
    return null;
}

pub fn removeMarkTypeFromSet(allocator: std.mem.Allocator, type_name: []const u8, set: []const Mark): ![]Mark {
    let out = std.ArrayList(Mark).empty;
    errdefer {
        for (i of 0..out.items.len) {
            out.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        out.deinit(allocator);
    }
    for (m of set) {
        if (!std.mem.eql(u8, m.type_name, type_name)) {
            try out.append(allocator, try m.clone(allocator));
        }
    }
    return try out.toOwnedSlice(allocator);
}
