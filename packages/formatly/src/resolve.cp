const std = @import("std");
import { JsonParser } from "cap:json";
import {
    FormatlyError,
    PackageAgent,
    CommandSpec,
    ProjectSnapshot,
    ResolveOptions,
} from "./types.cp";
import {
    FormatterDef,
    FORMATTERS,
    findFormatterByName,
    matchesConfigFile,
    matchesFormatScript,
    matchesScript,
} from "./formatters.cp";

pub fn orderFormatters(allocator: std.mem.Allocator, order: []const []const u8): ![]FormatterDef {
    let out: std.ArrayList(FormatterDef) = .empty;
    errdefer out.deinit(allocator);

    for (name of order) {
        const found = findFormatterByName(name) ?? return FormatlyError.UnknownFormatter;
        for (existing of out.items) {
            if (existing.id == found.id) return FormatlyError.DuplicateFormatterInOrder;
        }
        try out.append(allocator, found);
    }

    for (f of FORMATTERS) {
        let present = false;
        for (existing of out.items) {
            if (existing.id == f.id) {
                present = true;
                break;
            }
        }
        if (!present) try out.append(allocator, f);
    }
    return out.toOwnedSlice(allocator);
}

pub fn resolveFormatterFromSnapshot(
    allocator: std.mem.Allocator,
    snapshot: ProjectSnapshot,
    order: []const []const u8,
): !FormatterDef? {
    const ordered = try orderFormatters(allocator, order);
    defer { unsafe { allocator.free(ordered); } }

    // 1. Config files in directories (in walk-up order)
    for (dir of snapshot.directories) {
        for (f of ordered) {
            for (child of dir.entries) {
                if (matchesConfigFile(f.id, child)) return f;
            }
        }
    }

    // 2. package.json formatScript match
    for (f of ordered) {
        for (s of snapshot.scripts) {
            if (matchesFormatScript(f.id, s.command)) return f;
        }
    }

    // 3. package.json generic script match
    for (f of ordered) {
        for (s of snapshot.scripts) {
            if (matchesScript(f.id, s.command)) return f;
        }
    }

    // 4. package.json top-level packageKey match (e.g. "prettier")
    for (f of ordered) {
        if (pkg_key := f.package_key) {
            for (k of snapshot.top_level_keys) {
                if (std.mem.eql(u8, k, pkg_key)) return f;
            }
        }
    }

    return null;
}

pub fn parsePackageJsonFormatter(
    allocator: std.mem.Allocator,
    pkg_json_src: []const u8,
    order: []const []const u8,
): !FormatterDef? {
    const ordered = try orderFormatters(allocator, order);
    defer { unsafe { allocator.free(ordered); } }
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const root = JsonParser.parse(arena.allocator(), pkg_json_src) catch return null;

    if (scripts_val := root.get("scripts")) {
        if (fields := scripts_val.asObject()) {
            for (f of ordered) {
                for (field of fields) {
                    if (cmd := field.value.asString()) {
                        if (matchesFormatScript(f.id, cmd)) return f;
                    }
                }
            }
            for (f of ordered) {
                for (field of fields) {
                    if (cmd := field.value.asString()) {
                        if (matchesScript(f.id, cmd)) return f;
                    }
                }
            }
        }
    }

    for (f of ordered) {
        if (pkg_key := f.package_key) {
            if (root.get(pkg_key) != null) return f;
        }
    }
    return null;
}

pub fn walkUpDirectories(
    allocator: std.mem.Allocator,
    cwd: []const u8,
    stop_directory: ([]const u8)?,
): !std.ArrayList([]const u8) {
    let dirs: std.ArrayList([]const u8) = .empty;
    errdefer {
        for (d of dirs.items) unsafe { allocator.free(d); }
        dirs.deinit(allocator);
    }
    if (stop_directory == null) {
        try dirs.append(allocator, try unsafe { allocator.dupe(u8, cwd) });
        return dirs;
    }
    const stop = stop_directory.?;
    let current = try unsafe { allocator.dupe(u8, cwd) };
    while (true) {
        const matched = std.mem.eql(u8, current, stop);
        try dirs.append(allocator, current);
        if (matched) return dirs;
        const parent = std.fs.path.dirname(current) ?? return FormatlyError.RootReachedWithoutStopDirectory;
        if (std.mem.eql(u8, parent, current)) return FormatlyError.RootReachedWithoutStopDirectory;
        current = try unsafe { allocator.dupe(u8, parent) };
    }
}

pub fn resolveFormatter(allocator: std.mem.Allocator, cwd: []const u8, options: ResolveOptions): !FormatterDef? {
    if (snap := options.snapshot) {
        return resolveFormatterFromSnapshot(allocator, snap, options.order);
    }
    let walked = try walkUpDirectories(allocator, cwd, options.stop_directory);
    defer {
        for (d of walked.items) unsafe { allocator.free(d); }
        walked.deinit(allocator);
    }
    return null;
}

pub fn selectFormatter(
    allocator: std.mem.Allocator,
    cwd: []const u8,
    explicit_name: ([]const u8)?,
    options: ResolveOptions,
): !FormatterDef? {
    if (name := explicit_name) {
        const found = findFormatterByName(name) ?? return FormatlyError.UnknownFormatter;
        return found;
    }
    return resolveFormatter(allocator, cwd, options);
}

pub fn resolvePackageCommand(
    allocator: std.mem.Allocator,
    formatter: FormatterDef,
    base_args: []const []const u8,
    snapshot: ProjectSnapshot?,
): !CommandSpec {
    let spec = CommandSpec{};
    errdefer spec.deinit(allocator);

    if (!formatter.is_package_command) {
        spec.command = try unsafe { allocator.dupe(u8, formatter.command) };
        spec.owns_command = true;
        for (a of base_args) try spec.args.append(allocator, try unsafe { allocator.dupe(u8, a) });
        return spec;
    }

    if (snap := snapshot) {
        for (bin of snap.local_bins) {
            if (std.mem.eql(u8, bin, formatter.command)) {
                spec.command = try std.fmt.allocPrint(allocator, "node_modules/.bin/{s}", .{formatter.command});
                spec.owns_command = true;
                for (a of base_args) try spec.args.append(allocator, try unsafe { allocator.dupe(u8, a) });
                return spec;
            }
        }
        const exec_target = if (snap.agent == PackageAgent.Bun || snap.agent == PackageAgent.Npm)
            formatter.package_name
        else
            formatter.command;
        switch (snap.agent) {
            PackageAgent.Npm => {
                spec.command = try unsafe { allocator.dupe(u8, "npx") };
                spec.owns_command = true;
                try spec.args.append(allocator, try unsafe { allocator.dupe(u8, exec_target) });
            },
            PackageAgent.Bun => {
                spec.command = try unsafe { allocator.dupe(u8, "bun") };
                spec.owns_command = true;
                try spec.args.append(allocator, try unsafe { allocator.dupe(u8, "x") });
                try spec.args.append(allocator, try unsafe { allocator.dupe(u8, exec_target) });
            },
            PackageAgent.Pnpm => {
                spec.command = try unsafe { allocator.dupe(u8, "pnpm") };
                spec.owns_command = true;
                try spec.args.append(allocator, try unsafe { allocator.dupe(u8, "exec") });
                try spec.args.append(allocator, try unsafe { allocator.dupe(u8, exec_target) });
            },
            PackageAgent.Yarn => {
                spec.command = try unsafe { allocator.dupe(u8, "yarn") };
                spec.owns_command = true;
                try spec.args.append(allocator, try unsafe { allocator.dupe(u8, exec_target) });
            },
        }
        for (a of base_args) try spec.args.append(allocator, try unsafe { allocator.dupe(u8, a) });
        return spec;
    }

    spec.command = try unsafe { allocator.dupe(u8, "npx") };
    spec.owns_command = true;
    try spec.args.append(allocator, try unsafe { allocator.dupe(u8, formatter.package_name) });
    for (a of base_args) try spec.args.append(allocator, try unsafe { allocator.dupe(u8, a) });
    return spec;
}
