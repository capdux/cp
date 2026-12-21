// built/src/dependencies.cp — Cargo.lock parsing and dependency metadata generation
const std = @import("std");
import { ManagedVec } from "cap:col";

import { BuiltError, NameVersion, fmtTupleArray, writeVariable, writeStrVariable } from "./util.cp";

/// A single package entry parsed from `Cargo.lock`.
pub struct LockfilePackage {
    name: []u8,
    version: []u8,
    deps: std.ArrayListUnmanaged([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.version); }
        for (d of _.deps.items) unsafe { alloc.free(d); }
        _.deps.deinit(alloc);
    }
}

/// Parsed collection of packages from a `Cargo.lock` document.
pub struct Dependencies {
    packages: std.ArrayListUnmanaged(LockfilePackage),

    pub static fn empty(): Dependencies {
        return Dependencies { packages: std.ArrayListUnmanaged(LockfilePackage).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*p of _.packages.items) p.deinit(alloc);
        _.packages.deinit(alloc);
    }

    /// Parse a `Cargo.lock` TOML text into a `Dependencies` list.
    pub static fn parseLockfileContent(alloc: std.mem.Allocator, content: []const u8): !Dependencies {
        let deps = Dependencies.empty();
        errdefer deps.deinit(alloc);

        let cur_name: ([]u8)? = null;
        let cur_ver: ([]u8)? = null;
        let cur_deps = ManagedVec<[]u8>.init(alloc);
        let in_pkg = false;
        let in_deps_array = false;

        errdefer {
            if (n := cur_name) unsafe { alloc.free(n); }
            if (v := cur_ver) unsafe { alloc.free(v); }
            for (d of cur_deps.items) unsafe { alloc.free(d); }
            cur_deps.deinit();
        }

        let lines = std.mem.splitScalar(u8, content, '\n');
        while (raw_line := lines.next()) {
            const line = std.mem.trim(u8, raw_line, " \t\r");
            if (line.len == 0 || line[0] == '#') continue;

            if (std.mem.eql(u8, line, "[[package]]")) {
                if (in_pkg) {
                    if (cur_name != null && cur_ver != null) {
                        try deps.packages.append(alloc, LockfilePackage {
                            name: cur_name.?,
                            version: cur_ver.?,
                            deps: cur_deps,
                        });
                        cur_name = null;
                        cur_ver = null;
                        cur_deps = std.ArrayListUnmanaged([]u8).empty;
                    }
                }
                in_pkg = true;
                in_deps_array = false;
                continue;
            }
            if (!in_pkg) continue;

            if (in_deps_array) {
                if (std.mem.indexOfScalar(u8, line, ']') != null) {
                    in_deps_array = false;
                }
                if (q1 := std.mem.indexOfScalar(u8, line, '"')) {
                    if (q2 := std.mem.indexOfScalarPos(u8, line, q1 + 1, '"')) {
                        const dep_spec = line[q1 + 1..q2];
                        const sp = std.mem.indexOfScalar(u8, dep_spec, ' ') orelse dep_spec.len;
                        try cur_deps.push(try unsafe { alloc.dupe(u8, dep_spec[0..sp]) });
                    }
                }
                continue;
            }

            if (std.mem.startsWith(u8, line, "name")) {
                if (v := extractQuotedValue(line)) {
                    if (old := cur_name) unsafe { alloc.free(old); }
                    cur_name = try unsafe { alloc.dupe(u8, v) };
                }
            } else if (std.mem.startsWith(u8, line, "version")) {
                if (v := extractQuotedValue(line)) {
                    if (old := cur_ver) unsafe { alloc.free(old); }
                    cur_ver = try unsafe { alloc.dupe(u8, v) };
                }
            } else if (std.mem.startsWith(u8, line, "dependencies")) {
                if (std.mem.indexOfScalar(u8, line, '[') != null && std.mem.indexOfScalar(u8, line, ']') == null) {
                    in_deps_array = true;
                }
            }
        }

        if (in_pkg && cur_name != null && cur_ver != null) {
            try deps.packages.append(alloc, LockfilePackage {
                name: cur_name.?,
                version: cur_ver.?,
                deps: cur_deps,
            });
            cur_name = null;
            cur_ver = null;
            cur_deps = std.ArrayListUnmanaged([]u8).empty;
        }
        return deps;
    }

    /// Return sorted `(name, version)` pairs for all packages in the lockfile.
    pub fn toNameVersions(alloc: std.mem.Allocator): ![]NameVersion {
        let out = try unsafe { alloc.alloc(NameVersion, _.packages.items.len) };
        let i: usize = 0;
        while (i < _.packages.items.len) {
            out[i] = NameVersion {
                name: _.packages.items[i].name,
                version: _.packages.items[i].version,
            };
            i += 1;
        }
        sortNameVersions(out);
        return out;
    }

    /// Return direct dependency `(name, version)` pairs for a given root package name.
    pub fn directDependenciesOf(alloc: std.mem.Allocator, root_pkg: []const u8): ![]NameVersion {
        let root_idx: usize? = null;
        let i: usize = 0;
        while (i < _.packages.items.len) {
            if (std.mem.eql(u8, _.packages.items[i].name, root_pkg)) {
                root_idx = i;
                break;
            }
            i += 1;
        }
        let out = std.ArrayListUnmanaged(NameVersion).empty;
        errdefer out.deinit(alloc);
        if (idx := root_idx) {
            const root = _.packages.items[idx];
            for (dep_name of root.deps.items) {
                for (pkg of _.packages.items) {
                    if (std.mem.eql(u8, pkg.name, dep_name)) {
                        try out.append(alloc, NameVersion { name: pkg.name, version: pkg.version });
                        break;
                    }
                }
            }
        }
        const slice = try out.toOwnedSlice(alloc);
        sortNameVersions(slice);
        return slice;
    }

    /// Emit `DEPENDENCIES`, `DEPENDENCIES_STR`, `DIRECT_DEPENDENCIES`, `DIRECT_DEPENDENCIES_STR`.
    pub fn writeDependencies(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        root_pkg: ([]const u8)?,
    ): !void {
        const all = try _.toNameVersions(alloc);
        defer { unsafe { alloc.free(all); } }
        try emitDepGroup(alloc, out, "DEPENDENCIES", "DEPENDENCIES_STR", all, "An array of effective dependencies as documented by `Cargo.lock`.");

        if (rp := root_pkg) {
            const direct = try _.directDependenciesOf(alloc, rp);
            defer { unsafe { alloc.free(direct); } }
            try emitDepGroup(alloc, out, "DIRECT_DEPENDENCIES", "DIRECT_DEPENDENCIES_STR", direct, "An array of direct dependencies as documented by `Cargo.lock`.");
        }
    }
}

fn emitDepGroup(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    arr_name: []const u8,
    str_name: []const u8,
    items: []const NameVersion,
    doc: []const u8,
): !void {
    const arr_type = try std.fmt.allocPrint(alloc, "[(&str, &str); {d}]", .{items.len});
    defer { unsafe { alloc.free(arr_type); } }
    const arr_val = try fmtTupleArray(alloc, items);
    defer { unsafe { alloc.free(arr_val); } }
    try writeVariable(alloc, out, arr_name, arr_type, arr_val, doc);

    let str_buf = std.ArrayListUnmanaged(u8).empty;
    defer str_buf.deinit(alloc);
    let i: usize = 0;
    while (i < items.len) {
        if (i != 0) try str_buf.appendSlice(alloc, ", ");
        try str_buf.appendSlice(alloc, items[i].name);
        try str_buf.append(alloc, ' ');
        try str_buf.appendSlice(alloc, items[i].version);
        i += 1;
    }
    try writeStrVariable(alloc, out, str_name, str_buf.items, "The effective dependencies as a comma-separated string.");
}

fn extractQuotedValue(line: []const u8): ([]const u8)? {
    const eq = std.mem.indexOfScalar(u8, line, '=') orelse return null;
    const q1 = std.mem.indexOfScalarPos(u8, line, eq + 1, '"') orelse return null;
    const q2 = std.mem.indexOfScalarPos(u8, line, q1 + 1, '"') orelse return null;
    return line[q1 + 1..q2];
}

fn sortNameVersions(items: []NameVersion) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && nameVerLess(key, items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

fn nameVerLess(a: NameVersion, b: NameVersion): bool {
    const ord = std.mem.order(u8, a.name, b.name);
    if (ord == .lt) return true;
    if (ord == .gt) return false;
    return std.mem.order(u8, a.version, b.version) == .lt;
}
