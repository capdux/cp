// Global `cxx_build::CFG` configuration, exported header directories/prefixes/links,
// target triple resolution, and C++ standard compiler flag builder.
// 1:1 port of dtolnay/cxx gen/build/src/{cfg,target,deps,intern,vec}.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

pub struct HeaderDir {
    pub path: []u8;
    pub include_prefix: []u8;

    pub static fn create(alloc: std.mem.Allocator, path: []const u8, prefix: []const u8): !HeaderDir {
        return HeaderDir{
            .path = try unsafe { alloc.dupe(u8, path) },
            .include_prefix = try unsafe { alloc.dupe(u8, prefix) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.include_prefix); }
    }
}

pub struct HeaderLink {
    pub src_path: []u8;
    pub dst_rel_path: []u8;

    pub static fn create(alloc: std.mem.Allocator, src: []const u8, dst_rel: []const u8): !HeaderLink {
        return HeaderLink{
            .src_path = try unsafe { alloc.dupe(u8, src) },
            .dst_rel_path = try unsafe { alloc.dupe(u8, dst_rel) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.src_path); }
        unsafe { alloc.free(_.dst_rel_path); }
    }
}

pub struct BuildCfg {
    pub include_prefix: []u8;
    pub exported_header_dirs: ManagedVec<HeaderDir>;
    pub exported_header_prefixes: ManagedVec<[]u8>;
    pub exported_header_links: ManagedVec<HeaderLink>;
    pub doxygen: bool;
    pub cxx_impl_annotations: ([]u8)?;
    pub cxx_std: []u8;

    pub static fn init(alloc: std.mem.Allocator): !BuildCfg {
        return BuildCfg{
            .include_prefix = try unsafe { alloc.dupe(u8, "") },
            .exported_header_dirs = ManagedVec<HeaderDir>.init(alloc),
            .exported_header_prefixes = ManagedVec<[]u8>.init(alloc),
            .exported_header_links = ManagedVec<HeaderLink>.init(alloc),
            .doxygen = false,
            .cxx_impl_annotations = null,
            .cxx_std = try unsafe { alloc.dupe(u8, "c++17") },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.include_prefix); }
        for (*d of _.exported_header_dirs.items) d.deinit(alloc);
        _.exported_header_dirs.deinit();
        for (p of _.exported_header_prefixes.items) unsafe { alloc.free(p); }
        _.exported_header_prefixes.deinit();
        for (*l of _.exported_header_links.items) l.deinit(alloc);
        _.exported_header_links.deinit();
        if (ann := _.cxx_impl_annotations) {
            unsafe { alloc.free(ann); }
            _.cxx_impl_annotations = null;
        }
        unsafe { alloc.free(_.cxx_std); }
    }

    pub fn setIncludePrefix(*_, alloc: std.mem.Allocator, prefix: []const u8): !void {
        unsafe { alloc.free(_.include_prefix); }
        _.include_prefix = try unsafe { alloc.dupe(u8, prefix) };
    }

    pub fn setCxxStd(*_, alloc: std.mem.Allocator, std_ver: []const u8): !void {
        unsafe { alloc.free(_.cxx_std); }
        _.cxx_std = try unsafe { alloc.dupe(u8, std_ver) };
    }

    pub fn setAnnotations(*_, alloc: std.mem.Allocator, ann: []const u8): !void {
        if (old := _.cxx_impl_annotations) unsafe { alloc.free(old); }
        _.cxx_impl_annotations = try unsafe { alloc.dupe(u8, ann) };
    }

    pub fn addExportedHeaderDir(*_, alloc: std.mem.Allocator, path: []const u8, prefix: []const u8): !void {
        try _.exported_header_dirs.push(try HeaderDir.create(alloc, path, prefix));
    }

    pub fn addExportedHeaderPrefix(*_, alloc: std.mem.Allocator, prefix: []const u8): !void {
        try _.exported_header_prefixes.push(try unsafe { alloc.dupe(u8, prefix) });
    }

    pub fn addExportedHeaderLink(*_, alloc: std.mem.Allocator, src: []const u8, dst_rel: []const u8): !void {
        try _.exported_header_links.push(try HeaderLink.create(alloc, src, dst_rel));
    }
}

pub enum TargetFamily {
    Unix,
    WindowsMsvc,
    WindowsGnu,
    Wasm,
    Other,
}

pub struct BuildTarget {
    pub triple: []u8;
    pub family: TargetFamily;
    pub is_apple: bool;

    pub static fn fromTriple(alloc: std.mem.Allocator, triple: []const u8): !BuildTarget {
        let fam = TargetFamily.Other;
        let apple = false;
        if (std.mem.indexOf(u8, triple, "windows") != null) {
            if (std.mem.indexOf(u8, triple, "msvc") != null) {
                fam = TargetFamily.WindowsMsvc;
            } else {
                fam = TargetFamily.WindowsGnu;
            }
        } else if (std.mem.indexOf(u8, triple, "wasm") != null) {
            fam = TargetFamily.Wasm;
        } else if (std.mem.indexOf(u8, triple, "linux") != null
            || std.mem.indexOf(u8, triple, "darwin") != null
            || std.mem.indexOf(u8, triple, "bsd") != null
            || std.mem.indexOf(u8, triple, "android") != null)
        {
            fam = TargetFamily.Unix;
        }
        if (std.mem.indexOf(u8, triple, "apple") != null || std.mem.indexOf(u8, triple, "darwin") != null) {
            apple = true;
        }
        return BuildTarget{
            .triple = try unsafe { alloc.dupe(u8, triple) },
            .family = fam,
            .is_apple = apple,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.triple); }
    }

    pub fn cppStdFlagAlloc(alloc: std.mem.Allocator, std_ver: []const u8): ![]u8 {
        if (_.family == TargetFamily.WindowsMsvc) {
            return try std.fmt.allocPrint(alloc, "/std:{s}", .{std_ver});
        }
        return try std.fmt.allocPrint(alloc, "-std={s}", .{std_ver});
    }

    pub fn includeDirFlagAlloc(alloc: std.mem.Allocator, dir: []const u8): ![]u8 {
        if (_.family == TargetFamily.WindowsMsvc) {
            return try std.fmt.allocPrint(alloc, "/I{s}", .{dir});
        }
        return try std.fmt.allocPrint(alloc, "-I{s}", .{dir});
    }
}

pub struct DepHeader {
    pub crate_name: []u8;
    pub include_dir: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.crate_name); }
        unsafe { alloc.free(_.include_dir); }
    }
}

pub struct DependencyHeaders {
    pub items: ManagedVec<DepHeader>;

    pub static fn init(): DependencyHeaders {
        return DependencyHeaders{
            .items = ManagedVec<DepHeader>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.items.items) d.deinit(alloc);
        _.items.deinit();
    }

    pub fn addFromEnvPair(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !bool {
        if (!std.mem.startsWith(u8, key, "DEP_") || !std.mem.endsWith(u8, key, "_CXXBRIDGE_DIR")) {
            return false;
        }
        const mid = key[4 .. key.len - "_CXXBRIDGE_DIR".len];
        if (_.items.buf.len == 0) _.items.alloc = alloc;
        try _.items.push(DepHeader{
            .crate_name = try unsafe { alloc.dupe(u8, mid) },
            .include_dir = try unsafe { alloc.dupe(u8, val) },
        });
        return true;
    }

    pub fn len(): usize {
        return _.items.items.len;
    }
}

pub struct StringInterner {
    pub pool: ManagedVec<[]u8>;

    pub static fn init(): StringInterner {
        return StringInterner{
            .pool = ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.pool.items) unsafe { alloc.free(s); }
        _.pool.deinit();
    }

    pub fn intern(*_, alloc: std.mem.Allocator, s: []const u8): ![]const u8 {
        for (existing of _.pool.items) {
            if (std.mem.eql(u8, existing, s)) {
                return existing;
            }
        }
        const dup = try unsafe { alloc.dupe(u8, s) };
        if (_.pool.buf.len == 0) _.pool.alloc = alloc;
        try _.pool.push(dup);
        return dup;
    }

    pub fn len(): usize {
        return _.pool.items.len;
    }
}
