// Cargo build script integration, OUT_DIR layout planning, path normalization,
// and rerun directive emission.
// 1:1 port of dtolnay/cxx gen/build/src/{cargo,paths,out,error}.rs.

const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub struct CargoDirectives {
    pub lines: ManagedVec<[]u8>;

    pub static fn init(): CargoDirectives {
        return CargoDirectives{
            .lines = ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (l of _.lines.items) unsafe { alloc.free(l); }
        _.lines.deinit();
    }

    pub fn rerunIfChanged(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        const line = try std.fmt.allocPrint(alloc, "cargo:rerun-if-changed={s}", .{path});
        if (_.lines.buf.len == 0) _.lines.alloc = alloc;
        try _.lines.push(line);
    }

    pub fn rerunIfEnvChanged(*_, alloc: std.mem.Allocator, var_name: []const u8): !void {
        const line = try std.fmt.allocPrint(alloc, "cargo:rerun-if-env-changed={s}", .{var_name});
        if (_.lines.buf.len == 0) _.lines.alloc = alloc;
        try _.lines.push(line);
    }

    pub fn exportIncludeDir(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        const line = try std.fmt.allocPrint(alloc, "cargo:CXXBRIDGE_DIR0={s}", .{dir});
        if (_.lines.buf.len == 0) _.lines.alloc = alloc;
        try _.lines.push(line);
    }

    pub fn exportHeaderLink(*_, alloc: std.mem.Allocator, idx: usize, prefix: []const u8): !void {
        const line = try std.fmt.allocPrint(alloc, "cargo:CXXBRIDGE_PREFIX{d}={s}", .{ idx, prefix });
        if (_.lines.buf.len == 0) _.lines.alloc = alloc;
        try _.lines.push(line);
    }

    pub fn renderAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        for (l of _.lines.items) {
            try buf.appendSlice(l);
            try buf.appendByte('\n');
        }
        return try buf.toOwnedSlice();
    }

    pub fn len(): usize {
        return _.lines.items.len;
    }
}

pub struct OutLayout {
    pub out_dir: []u8;
    pub include_dir: []u8;
    pub sources_dir: []u8;
    pub crate_dir: []u8;
    pub rust_cxx_h_path: []u8;

    pub static fn fromOutDir(alloc: std.mem.Allocator, out_dir: []const u8, pkg_name: []const u8): !OutLayout {
        const inc = try joinPathAlloc(alloc, out_dir, "cxxbridge/include");
        errdefer { unsafe { alloc.free(inc); } }
        const src = try joinPathAlloc(alloc, out_dir, "cxxbridge/sources");
        errdefer { unsafe { alloc.free(src); } }
        const cr = try joinPathAlloc(alloc, inc, pkg_name);
        errdefer { unsafe { alloc.free(cr); } }
        const hdr = try joinPathAlloc(alloc, inc, "rust/cxx.h");
        errdefer { unsafe { alloc.free(hdr); } }

        return OutLayout{
            .out_dir = try unsafe { alloc.dupe(u8, out_dir) },
            .include_dir = inc,
            .sources_dir = src,
            .crate_dir = cr,
            .rust_cxx_h_path = hdr,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.out_dir); }
        unsafe { alloc.free(_.include_dir); }
        unsafe { alloc.free(_.sources_dir); }
        unsafe { alloc.free(_.crate_dir); }
        unsafe { alloc.free(_.rust_cxx_h_path); }
    }

    pub fn headerPathForBridgeAlloc(alloc: std.mem.Allocator, include_prefix: []const u8, rel_rs_path: []const u8): ![]u8 {
        const norm = try normalizeRelPathAlloc(alloc, rel_rs_path);
        defer { unsafe { alloc.free(norm); } }
        if (include_prefix.len > 0) {
            return try std.fmt.allocPrint(alloc, "{s}/{s}/{s}.h", .{ _.include_dir, include_prefix, norm });
        }
        return try std.fmt.allocPrint(alloc, "{s}/{s}.h", .{ _.include_dir, norm });
    }

    pub fn sourcePathForBridgeAlloc(alloc: std.mem.Allocator, include_prefix: []const u8, rel_rs_path: []const u8): ![]u8 {
        const norm = try normalizeRelPathAlloc(alloc, rel_rs_path);
        defer { unsafe { alloc.free(norm); } }
        if (include_prefix.len > 0) {
            return try std.fmt.allocPrint(alloc, "{s}/{s}/{s}.cc", .{ _.sources_dir, include_prefix, norm });
        }
        return try std.fmt.allocPrint(alloc, "{s}/{s}.cc", .{ _.sources_dir, norm });
    }
}

pub fn joinPathAlloc(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    if (a.len == 0) return try unsafe { alloc.dupe(u8, b) };
    if (b.len == 0) return try unsafe { alloc.dupe(u8, a) };
    const a_trim = std.mem.trimEnd(u8, a, "/\\");
    const b_trim = std.mem.trimStart(u8, b, "/\\");
    return try std.fmt.allocPrint(alloc, "{s}/{s}", .{ a_trim, b_trim });
}

pub fn normalizeRelPathAlloc(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c == '\\') {
            try buf.appendByte('/');
        } else {
            try buf.appendByte(c);
        }
        i += 1;
    }
    const owned = try buf.toOwnedSlice();
    defer { unsafe { alloc.free(owned); } }
    const trimmed = std.mem.trimStart(u8, owned, "./");
    return try unsafe { alloc.dupe(u8, trimmed) };
}

pub struct GeneratedFileArtifact {
    pub path: []u8;
    pub content: []u8;
    pub is_header: bool;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.content); }
    }
}
