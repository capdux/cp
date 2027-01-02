// Environment variable abstraction, SYSTEM_DEPS_* naming rules, and Cargo BuildFlags
// 1:1 port of EnvVariable, EnvVariables, BuildFlag, BuildFlags, BuildInternal from system-deps/src/lib.rs

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub enum BuildInternal {
    Always,
    Auto,
    Never,

    pub static fn fromStr(s: []const u8): !BuildInternal {
        if (std.mem.eql(u8, s, "always")) {
            return BuildInternal.Always;
        }
        if (std.mem.eql(u8, s, "auto")) {
            return BuildInternal.Auto;
        }
        if (std.mem.eql(u8, s, "never")) {
            return BuildInternal.Never;
        }
        return error.InvalidBuildInternal;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            BuildInternal.Always => return "always",
            BuildInternal.Auto => return "auto",
            BuildInternal.Never => return "never",
        }
    }
}

pub enum EnvVarKind {
    SearchNative,
    SearchFramework,
    Lib,
    LibFramework,
    NoPkgConfig,
    BuildInternal,
    Include,
    Link,
    Cfg,
}

pub struct EnvVariable {
    pub kind: EnvVarKind;
    pub lib_name: []const u8;
    pub target_env_prefix: []const u8;

    pub static fn newSearchNative(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.SearchNative, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newSearchFramework(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.SearchFramework, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newLib(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.Lib, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newLibFramework(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.LibFramework, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newNoPkgConfig(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.NoPkgConfig, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newBuildInternal(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.BuildInternal, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newInclude(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.Include, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newLink(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.Link, .lib_name = lib, .target_env_prefix = "" };
    }

    pub static fn newCfg(lib: []const u8): EnvVariable {
        return EnvVariable{ .kind = EnvVarKind.Cfg, .lib_name = lib, .target_env_prefix = "" };
    }

    pub fn withTarget(target: []const u8): EnvVariable {
        return EnvVariable{
            .kind = _.kind,
            .lib_name = _.lib_name,
            .target_env_prefix = target,
        };
    }

    pub fn suffix(): []const u8 {
        switch (_.kind) {
            EnvVarKind.SearchNative => return "SEARCH_NATIVE",
            EnvVarKind.SearchFramework => return "SEARCH_FRAMEWORK",
            EnvVarKind.Lib => return "LIB",
            EnvVarKind.LibFramework => return "LIB_FRAMEWORK",
            EnvVarKind.NoPkgConfig => return "NO_PKG_CONFIG",
            EnvVarKind.BuildInternal => return "BUILD_INTERNAL",
            EnvVarKind.Include => return "INCLUDE",
            EnvVarKind.Link => return "LINK",
            EnvVarKind.Cfg => return "CFG",
        }
    }

    pub fn formatNameAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);

        if (_.target_env_prefix.len > 0) {
            for (c of _.target_env_prefix) {
                if (c == '-') {
                    try buf.appendByte('_');
                } else {
                    try buf.appendByte(std.ascii.toUpper(c));
                }
            }
            try buf.appendByte('_');
        }

        try buf.appendSlice("SYSTEM_DEPS_");
        if (_.lib_name.len > 0) {
            for (c of _.lib_name) {
                if (c == '-' || c == '.') {
                    try buf.appendByte('_');
                } else {
                    try buf.appendByte(std.ascii.toUpper(c));
                }
            }
            try buf.appendByte('_');
        }
        try buf.appendSlice(_.suffix());
        return try buf.toOwnedSlice();
    }

    pub fn formatGlobalNameAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice("SYSTEM_DEPS_");
        try buf.appendSlice(_.suffix());
        return try buf.toOwnedSlice();
    }
}

pub struct EnvEntry {
    pub key: []u8;
    pub val: []u8;
}

pub struct EnvVariables {
    pub is_mock: bool;
    pub entries: ManagedVec<EnvEntry>;

    pub static fn newEnvironment(): EnvVariables {
        return EnvVariables{
            .is_mock = false,
            .entries = ManagedVec<EnvEntry>.init(std.heap.page_allocator),
        };
    }

    pub static fn newMock(): EnvVariables {
        return EnvVariables{
            .is_mock = true,
            .entries = ManagedVec<EnvEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { alloc.free(e.key); }
            unsafe { alloc.free(e.val); }
        }
        _.entries.deinit();
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                unsafe { alloc.free(_.entries.items[i].val); }
                _.entries.items[i].val = try unsafe { alloc.dupe(u8, val) };
                return;
            }
            i += 1;
        }
        if (_.entries.buf.len == 0) {
            _.entries.alloc = alloc;
        }
        try _.entries.push(EnvEntry{
            .key = try unsafe { alloc.dupe(u8, key) },
            .val = try unsafe { alloc.dupe(u8, val) },
        });
    }

    pub fn unset(*_, alloc: std.mem.Allocator, key: []const u8) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                unsafe { alloc.free(_.entries.items[i].key); }
                unsafe { alloc.free(_.entries.items[i].val); }
                * = _.entries.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    pub fn get(alloc: std.mem.Allocator, key: []const u8): !([]u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                return try unsafe { alloc.dupe(u8, e.val) };
            }
        }
        if (_.is_mock) {
            return null;
        }
        // Fallback to process environment if available via std.c.getenv
        const key_z = try unsafe { alloc.allocSentinel(u8, key.len, 0) };
        defer { unsafe { alloc.free(key_z); } }
        @memcpy(key_z[0..key.len], key);
        const raw_ptr = std.c.getenv(key_z.ptr);
        if (p := raw_ptr) {
            const slice = std.mem.span(p);
            return try unsafe { alloc.dupe(u8, slice) };
        }
        return null;
    }

    pub fn contains(alloc: std.mem.Allocator, key: []const u8): !bool {
        if (v := try _.get(alloc, key)) {
            unsafe { alloc.free(v); }
            return true;
        }
        return false;
    }

    pub fn getVar(alloc: std.mem.Allocator, v: EnvVariable): !([]u8)? {
        const name = try v.formatNameAlloc(alloc);
        defer { unsafe { alloc.free(name); } }
        return try _.get(alloc, name);
    }

    pub fn getVarWithTarget(alloc: std.mem.Allocator, v: EnvVariable, target: []const u8): !([]u8)? {
        if (target.len > 0) {
            const tv = v.withTarget(target);
            const tname = try tv.formatNameAlloc(alloc);
            defer { unsafe { alloc.free(tname); } }
            if (found := try _.get(alloc, tname)) {
                return found;
            }
        }
        return try _.getVar(alloc, v);
    }

    pub fn containsVar(alloc: std.mem.Allocator, v: EnvVariable): !bool {
        if (val := try _.getVar(alloc, v)) {
            unsafe { alloc.free(val); }
            return true;
        }
        return false;
    }

    pub fn getGlobalVar(alloc: std.mem.Allocator, v: EnvVariable): !([]u8)? {
        const name = try v.formatGlobalNameAlloc(alloc);
        defer { unsafe { alloc.free(name); } }
        return try _.get(alloc, name);
    }
}

pub enum BuildFlagKind {
    Include,
    SearchNative,
    SearchFramework,
    Lib,
    LibStatic,
    LibFramework,
    Cfg,
    CheckCfg,
    RerunIfEnvChanged,
    RerunIfChanged,
    RustcLinkArg,
}

pub struct BuildFlag {
    pub kind: BuildFlagKind;
    pub value: []u8;

    pub static fn create(alloc: std.mem.Allocator, kind: BuildFlagKind, val: []const u8): !BuildFlag {
        return BuildFlag{
            .kind = kind,
            .value = try unsafe { alloc.dupe(u8, val) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.value); }
    }

    pub fn formatLineAlloc(alloc: std.mem.Allocator): ![]u8 {
        switch (_.kind) {
            BuildFlagKind.Include => return try std.fmt.allocPrint(alloc, "cargo:include={s}", .{_.value}),
            BuildFlagKind.SearchNative => return try std.fmt.allocPrint(alloc, "cargo:rustc-link-search=native={s}", .{_.value}),
            BuildFlagKind.SearchFramework => return try std.fmt.allocPrint(alloc, "cargo:rustc-link-search=framework={s}", .{_.value}),
            BuildFlagKind.Lib => return try std.fmt.allocPrint(alloc, "cargo:rustc-link-lib={s}", .{_.value}),
            BuildFlagKind.LibStatic => return try std.fmt.allocPrint(alloc, "cargo:rustc-link-lib=static={s}", .{_.value}),
            BuildFlagKind.LibFramework => return try std.fmt.allocPrint(alloc, "cargo:rustc-link-lib=framework={s}", .{_.value}),
            BuildFlagKind.Cfg => return try std.fmt.allocPrint(alloc, "cargo:rustc-cfg={s}", .{_.value}),
            BuildFlagKind.CheckCfg => return try std.fmt.allocPrint(alloc, "cargo:rustc-check-cfg={s}", .{_.value}),
            BuildFlagKind.RerunIfEnvChanged => return try std.fmt.allocPrint(alloc, "cargo:rerun-if-env-changed={s}", .{_.value}),
            BuildFlagKind.RerunIfChanged => return try std.fmt.allocPrint(alloc, "cargo:rerun-if-changed={s}", .{_.value}),
            BuildFlagKind.RustcLinkArg => return try std.fmt.allocPrint(alloc, "cargo:rustc-link-arg={s}", .{_.value}),
        }
    }
}

pub struct BuildFlags {
    pub flags: ManagedVec<BuildFlag>;

    pub static fn init(): BuildFlags {
        return BuildFlags{
            .flags = ManagedVec<BuildFlag>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.flags.items) {
            f.deinit(alloc);
        }
        _.flags.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, kind: BuildFlagKind, val: []const u8): !void {
        // Deduplicate identical (kind, value) flags
        for (existing of _.flags.items) {
            if (existing.kind == kind && std.mem.eql(u8, existing.value, val)) {
                return;
            }
        }
        if (_.flags.buf.len == 0) {
            _.flags.alloc = alloc;
        }
        let flag = try BuildFlag.create(alloc, kind, val);
        try _.flags.push(flag);
    }

    pub fn len(): usize {
        return _.flags.items.len;
    }

    pub fn renderAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        for (f of _.flags.items) {
            const line = try f.formatLineAlloc(alloc);
            defer { unsafe { alloc.free(line); } }
            try buf.appendSlice(line);
            try buf.appendByte('\n');
        }
        return try buf.toOwnedSlice();
    }
}

pub fn splitPaths(alloc: std.mem.Allocator, value: []const u8): !ManagedVec<[]u8> {
    let out = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (p of out.items) {
            unsafe { alloc.free(p); }
        }
        out.deinit();
    }
    if (value.len == 0) {
        return out;
    }
    let it = std.mem.splitScalar(u8, value, ':');
    while (seg := it.next()) {
        const trimmed = std.mem.trim(u8, seg, " \t\r\n");
        if (trimmed.len > 0) {
            try out.push(try unsafe { alloc.dupe(u8, trimmed) });
        }
    }
    return out;
}

pub fn splitString(alloc: std.mem.Allocator, value: []const u8): !ManagedVec<[]u8> {
    let out = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (s of out.items) {
            unsafe { alloc.free(s); }
        }
        out.deinit();
    }
    if (value.len == 0) {
        return out;
    }
    let it = std.mem.tokenizeAny(u8, value, " \t\r\n,");
    while (tok := it.next()) {
        if (tok.len > 0) {
            try out.push(try unsafe { alloc.dupe(u8, tok) });
        }
    }
    return out;
}

pub fn featureToEnvVarAlloc(alloc: std.mem.Allocator, feature: []const u8): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice("CARGO_FEATURE_");
    for (c of feature) {
        if (c == '-') {
            try buf.appendByte('_');
        } else {
            try buf.appendByte(std.ascii.toUpper(c));
        }
    }
    return try buf.toOwnedSlice();
}

pub fn depNameToCfgAlloc(alloc: std.mem.Allocator, dep_key: []const u8): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice("system_deps_have_");
    for (c of dep_key) {
        if (c == '-' || c == '.') {
            try buf.appendByte('_');
        } else {
            try buf.appendByte(std.ascii.toLower(c));
        }
    }
    return try buf.toOwnedSlice();
}
