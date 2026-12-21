// Library, InternalLib, Source, Dependencies, Error, and BuildInternalClosureError
// 1:1 port of system-deps/src/lib.rs core library & result types.

const std = @import("std");
import { PcFile, DefineEntry } from "./pkg_probe.cp";
import { EnvVariable } from "./env.cp";

pub enum Source {
    PkgConfig,
    EnvVariables,
    Internal,

    pub fn asStr(): []const u8 {
        switch (_) {
            Source.PkgConfig => return "pkg-config",
            Source.EnvVariables => return "env-variables",
            Source.Internal => return "internal",
        }
    }
}

pub enum LinkType {
    Dynamic,
    Static,
}

pub struct LibEntry {
    pub name: []u8;
    pub link_type: LinkType;

    pub static fn create(alloc: std.mem.Allocator, name: []const u8, lt: LinkType): !LibEntry {
        return LibEntry{
            .name = try unsafe { alloc.dupe(u8, name) },
            .link_type = lt,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }
}

pub struct InternalLib {
    pub name: []u8;
    pub version: []u8;
    pub libs: std.ArrayList(LibEntry);
    pub link_paths: std.ArrayList([]u8);
    pub frameworks: std.ArrayList([]u8);
    pub framework_paths: std.ArrayList([]u8);
    pub include_paths: std.ArrayList([]u8);
    pub defines: std.ArrayList(DefineEntry);
    pub link_args: std.ArrayList([]u8);
    pub c_args: std.ArrayList([]u8);

    pub static fn new(alloc: std.mem.Allocator, name: []const u8, version: []const u8): !InternalLib {
        return InternalLib{
            .name = try unsafe { alloc.dupe(u8, name) },
            .version = try unsafe { alloc.dupe(u8, version) },
            .libs = std.ArrayList(LibEntry).empty,
            .link_paths = std.ArrayList([]u8).empty,
            .frameworks = std.ArrayList([]u8).empty,
            .framework_paths = std.ArrayList([]u8).empty,
            .include_paths = std.ArrayList([]u8).empty,
            .defines = std.ArrayList(DefineEntry).empty,
            .link_args = std.ArrayList([]u8).empty,
            .c_args = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.version); }
        for (*l of _.libs.items) l.deinit(alloc);
        _.libs.deinit(alloc);
        for (p of _.link_paths.items) unsafe { alloc.free(p); }
        _.link_paths.deinit(alloc);
        for (f of _.frameworks.items) unsafe { alloc.free(f); }
        _.frameworks.deinit(alloc);
        for (fp of _.framework_paths.items) unsafe { alloc.free(fp); }
        _.framework_paths.deinit(alloc);
        for (ip of _.include_paths.items) unsafe { alloc.free(ip); }
        _.include_paths.deinit(alloc);
        for (d of _.defines.items) {
            unsafe { alloc.free(d.key); }
            if (dv := d.val) unsafe { alloc.free(dv); }
        }
        _.defines.deinit(alloc);
        for (la of _.link_args.items) unsafe { alloc.free(la); }
        _.link_args.deinit(alloc);
        for (ca of _.c_args.items) unsafe { alloc.free(ca); }
        _.c_args.deinit(alloc);
    }

    pub fn addLib(*_, alloc: std.mem.Allocator, lib_name: []const u8, static_link: bool): !void {
        const lt = if (static_link) LinkType.Static else LinkType.Dynamic;
        try _.libs.append(alloc, try LibEntry.create(alloc, lib_name, lt));
    }

    pub fn addIncludePath(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        try _.include_paths.append(alloc, try unsafe { alloc.dupe(u8, path) });
    }

    pub fn addLinkPath(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        try _.link_paths.append(alloc, try unsafe { alloc.dupe(u8, path) });
    }
}

pub struct Library {
    pub name: []u8;
    pub version: []u8;
    pub source: Source;
    pub libs: std.ArrayList(LibEntry);
    pub link_paths: std.ArrayList([]u8);
    pub frameworks: std.ArrayList([]u8);
    pub framework_paths: std.ArrayList([]u8);
    pub include_paths: std.ArrayList([]u8);
    pub defines: std.ArrayList(DefineEntry);
    pub link_args: std.ArrayList([]u8);
    pub c_args: std.ArrayList([]u8);
    pub statik: bool;

    pub static fn new(alloc: std.mem.Allocator, name: []const u8, version: []const u8, source: Source): !Library {
        return Library{
            .name = try unsafe { alloc.dupe(u8, name) },
            .version = try unsafe { alloc.dupe(u8, version) },
            .source = source,
            .libs = std.ArrayList(LibEntry).empty,
            .link_paths = std.ArrayList([]u8).empty,
            .frameworks = std.ArrayList([]u8).empty,
            .framework_paths = std.ArrayList([]u8).empty,
            .include_paths = std.ArrayList([]u8).empty,
            .defines = std.ArrayList(DefineEntry).empty,
            .link_args = std.ArrayList([]u8).empty,
            .c_args = std.ArrayList([]u8).empty,
            .statik = false,
        };
    }

    pub static fn fromPcFile(alloc: std.mem.Allocator, pc: *const PcFile): !Library {
        let lib = try Library.new(alloc, pc.name, pc.version, Source.PkgConfig);
        errdefer lib.deinit(alloc);
        lib.statik = pc.is_static;

        const lt = if (pc.is_static) LinkType.Static else LinkType.Dynamic;
        for (l of pc.libs.items) {
            try lib.libs.append(alloc, try LibEntry.create(alloc, l, lt));
        }
        for (p of pc.link_paths.items) {
            try lib.link_paths.append(alloc, try unsafe { alloc.dupe(u8, p) });
        }
        for (f of pc.frameworks.items) {
            try lib.frameworks.append(alloc, try unsafe { alloc.dupe(u8, f) });
        }
        for (fp of pc.framework_paths.items) {
            try lib.framework_paths.append(alloc, try unsafe { alloc.dupe(u8, fp) });
        }
        for (ip of pc.include_paths.items) {
            try lib.include_paths.append(alloc, try unsafe { alloc.dupe(u8, ip) });
        }
        for (d of pc.defines.items) {
            try lib.defines.append(alloc, DefineEntry{
                .key = try unsafe { alloc.dupe(u8, d.key) },
                .val = if (dv := d.val) try unsafe { alloc.dupe(u8, dv) } else null,
            });
        }
        for (la of pc.link_args.items) {
            try lib.link_args.append(alloc, try unsafe { alloc.dupe(u8, la) });
        }
        for (ca of pc.c_args.items) {
            try lib.c_args.append(alloc, try unsafe { alloc.dupe(u8, ca) });
        }
        return lib;
    }

    pub static fn fromInternalLib(alloc: std.mem.Allocator, il: *const InternalLib): !Library {
        let lib = try Library.new(alloc, il.name, il.version, Source.Internal);
        errdefer lib.deinit(alloc);
        for (l of il.libs.items) {
            try lib.libs.append(alloc, try LibEntry.create(alloc, l.name, l.link_type));
        }
        for (p of il.link_paths.items) {
            try lib.link_paths.append(alloc, try unsafe { alloc.dupe(u8, p) });
        }
        for (f of il.frameworks.items) {
            try lib.frameworks.append(alloc, try unsafe { alloc.dupe(u8, f) });
        }
        for (fp of il.framework_paths.items) {
            try lib.framework_paths.append(alloc, try unsafe { alloc.dupe(u8, fp) });
        }
        for (ip of il.include_paths.items) {
            try lib.include_paths.append(alloc, try unsafe { alloc.dupe(u8, ip) });
        }
        for (d of il.defines.items) {
            try lib.defines.append(alloc, DefineEntry{
                .key = try unsafe { alloc.dupe(u8, d.key) },
                .val = if (dv := d.val) try unsafe { alloc.dupe(u8, dv) } else null,
            });
        }
        for (la of il.link_args.items) {
            try lib.link_args.append(alloc, try unsafe { alloc.dupe(u8, la) });
        }
        for (ca of il.c_args.items) {
            try lib.c_args.append(alloc, try unsafe { alloc.dupe(u8, ca) });
        }
        return lib;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.version); }
        for (*l of _.libs.items) l.deinit(alloc);
        _.libs.deinit(alloc);
        for (p of _.link_paths.items) unsafe { alloc.free(p); }
        _.link_paths.deinit(alloc);
        for (f of _.frameworks.items) unsafe { alloc.free(f); }
        _.frameworks.deinit(alloc);
        for (fp of _.framework_paths.items) unsafe { alloc.free(fp); }
        _.framework_paths.deinit(alloc);
        for (ip of _.include_paths.items) unsafe { alloc.free(ip); }
        _.include_paths.deinit(alloc);
        for (d of _.defines.items) {
            unsafe { alloc.free(d.key); }
            if (dv := d.val) unsafe { alloc.free(dv); }
        }
        _.defines.deinit(alloc);
        for (la of _.link_args.items) unsafe { alloc.free(la); }
        _.link_args.deinit(alloc);
        for (ca of _.c_args.items) unsafe { alloc.free(ca); }
        _.c_args.deinit(alloc);
    }

    pub fn hasLib(lib_name: []const u8): bool {
        for (l of _.libs.items) {
            if (std.mem.eql(u8, l.name, lib_name)) {
                return true;
            }
        }
        return false;
    }

    pub fn hasIncludePath(path: []const u8): bool {
        for (p of _.include_paths.items) {
            if (std.mem.eql(u8, p, path)) {
                return true;
            }
        }
        return false;
    }

    pub fn getDefine(key: []const u8): (([]const u8)?)? {
        for (d of _.defines.items) {
            if (std.mem.eql(u8, d.key, key)) {
                if (v := d.val) {
                    return v;
                }
                return null;
            }
        }
        return null;
    }
}

pub struct DependencyRecord {
    pub key: []u8;
    pub lib: Library;
}

pub struct Dependencies {
    pub records: std.ArrayList(DependencyRecord);
    pub cargo_metadata: []u8;

    pub static fn init(): Dependencies {
        return Dependencies{
            .records = std.ArrayList(DependencyRecord).empty,
            .cargo_metadata = "",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.records.items) {
            unsafe { alloc.free(r.key); }
            r.lib.deinit(alloc);
        }
        _.records.deinit(alloc);
        if (_.cargo_metadata.len > 0) {
            unsafe { alloc.free(_.cargo_metadata); }
            _.cargo_metadata = "";
        }
    }

    pub fn insert(*_, alloc: std.mem.Allocator, key: []const u8, lib: Library): !void {
        const key_dup = try unsafe { alloc.dupe(u8, key) };
        try _.records.append(alloc, DependencyRecord{
            .key = key_dup,
            .lib = lib,
        });
    }

    pub fn len(): usize {
        return _.records.items.len;
    }

    pub fn isEmpty(): bool {
        return _.records.items.len == 0;
    }

    pub fn getByName(*_, name: []const u8): (*Library)? {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].key, name)) {
                return &_.records.items[i].lib;
            }
            i += 1;
        }
        return null;
    }

    pub fn allIncludePaths(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (p of r.lib.include_paths.items) {
                try appendUniqueSlice(alloc, &out, p);
            }
        }
        return out;
    }

    pub fn allLinkPaths(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (p of r.lib.link_paths.items) {
                try appendUniqueSlice(alloc, &out, p);
            }
        }
        return out;
    }

    pub fn allFrameworkPaths(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (p of r.lib.framework_paths.items) {
                try appendUniqueSlice(alloc, &out, p);
            }
        }
        return out;
    }

    pub fn allLibs(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (l of r.lib.libs.items) {
                try appendUniqueSlice(alloc, &out, l.name);
            }
        }
        return out;
    }

    pub fn allFrameworks(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (f of r.lib.frameworks.items) {
                try appendUniqueSlice(alloc, &out, f);
            }
        }
        return out;
    }

    pub fn allLinkArgs(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (a of r.lib.link_args.items) {
                try appendUniqueSlice(alloc, &out, a);
            }
        }
        return out;
    }

    pub fn allCArgs(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(alloc);
        for (r of _.records.items) {
            for (a of r.lib.c_args.items) {
                try appendUniqueSlice(alloc, &out, a);
            }
        }
        return out;
    }
}

fn appendUniqueSlice(alloc: std.mem.Allocator, list: *std.ArrayList([]const u8), item: []const u8): !void {
    for (existing of list.items) {
        if (std.mem.eql(u8, existing, item)) {
            return;
        }
    }
    try list.append(alloc, item);
}

pub enum SystemDepsErrorKind {
    PkgConfig,
    BuildInternalClosureError,
    FailToRead,
    InvalidMetadata,
    MissingLib,
    BuildInternalInvalid,
    BuildInternalNoClosure,
    BuildInternalWrongVersion,
    UnsupportedCfg,
}

pub struct SystemDepsError {
    pub kind: SystemDepsErrorKind;
    pub message: []u8;

    pub static fn create(alloc: std.mem.Allocator, kind: SystemDepsErrorKind, msg: []const u8): !SystemDepsError {
        return SystemDepsError{
            .kind = kind,
            .message = try unsafe { alloc.dupe(u8, msg) },
        };
    }

    pub static fn missingLib(alloc: std.mem.Allocator, dep_name: []const u8): !SystemDepsError {
        const v1 = EnvVariable.newLib(dep_name);
        const v2 = EnvVariable.newLibFramework(dep_name);
        const n1 = try v1.formatNameAlloc(alloc);
        defer { unsafe { alloc.free(n1); } }
        const n2 = try v2.formatNameAlloc(alloc);
        defer { unsafe { alloc.free(n2); } }
        const msg = try std.fmt.allocPrint(alloc, "You should define at least one lib using {s} or {s}", .{ n1, n2 });
        return SystemDepsError{
            .kind = SystemDepsErrorKind.MissingLib,
            .message = msg,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { alloc.free(_.message); }
            _.message = "";
        }
    }
}
