const std = @import("std");
const main_mod = @import("main.zig");

const DEFAULT_REGISTRY_JSON_URL = "https://registry.capdux.org/v1/registry.json";
const FALLBACK_GITHUB_RAW_URL = "https://raw.githubusercontent.com/capdux/cp/main/packages/registry.json";

const PackageEntry = struct {
    cp_target: []const u8,
    source_registry: []const u8,
    source_name: []const u8,
    source_repo: []const u8,
    license: []const u8,
    kind: []const u8,
    description: []const u8,
    aliases: []const []const u8,
    score: i32 = 0,
};

fn openDirAny(io: std.Io, path: []const u8) ?std.Io.Dir {
    if (std.Io.Dir.path.isAbsolute(path)) {
        return std.Io.Dir.openDirAbsolute(io, path, .{}) catch null;
    }
    return std.Io.Dir.openDir(.cwd(), io, path, .{}) catch null;
}

fn dirExists(io: std.Io, path: []const u8) bool {
    if (openDirAny(io, path)) |d_val| {
        var d = d_val;
        d.close(io);
        return true;
    }
    return false;
}

fn readFileAny(allocator: std.mem.Allocator, io: std.Io, path: []const u8, max_bytes: usize) ?[]u8 {
    if (std.Io.Dir.path.isAbsolute(path)) {
        var root_dir = std.Io.Dir.openDirAbsolute(io, "/", .{}) catch return null;
        defer root_dir.close(io);
        return root_dir.readFileAlloc(io, path[1..], allocator, @fromBackingInt(@intCast(max_bytes))) catch null;
    }
    return std.Io.Dir.readFileAlloc(.cwd(), io, path, allocator, @fromBackingInt(@intCast(max_bytes))) catch null;
}

fn readFileInDir(allocator: std.mem.Allocator, io: std.Io, dir: std.Io.Dir, sub_path: []const u8) ?[]u8 {
    return std.Io.Dir.readFileAlloc(dir, io, sub_path, allocator, @fromBackingInt(@intCast(4 * 1024 * 1024))) catch null;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8) bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    var i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
    }
    return false;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8) bool {
    if (prefix.len > haystack.len) return false;
    return std.ascii.eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn eqlIgnoreCase(a: []const u8, b: []const u8) bool {
    return std.ascii.eqlIgnoreCase(a, b);
}

fn getCacheRegistryPath(allocator: std.mem.Allocator) ![]u8 {
    const home = main_mod.global_env.get("HOME") orelse main_mod.global_env.get("USERPROFILE") orelse "/root";
    return std.Io.Dir.path.join(allocator, &[_][]const u8{ home, ".cap", "cache", "registry.json" });
}

fn ensureParentDir(io: std.Io, file_path: []const u8) void {
    const parent = std.Io.Dir.path.dirname(file_path) orelse return;
    if (std.Io.Dir.path.isAbsolute(parent)) {
        var root_dir = std.Io.Dir.openDirAbsolute(io, "/", .{}) catch return;
        defer root_dir.close(io);
        root_dir.createDirPath(io, parent[1..]) catch {};
    } else {
        std.Io.Dir.createDirPath(.cwd(), io, parent) catch {};
    }
}

fn curlDownloadToFile(allocator: std.mem.Allocator, io: std.Io, url: []const u8, dest_path: []const u8) bool {
    const tmp_path = std.fmt.allocPrint(allocator, "{s}.tmp", .{dest_path}) catch return false;
    defer allocator.free(tmp_path);

    ensureParentDir(io, dest_path);

    const argv = [_][]const u8{
        "curl",
        "-fsSL",
        "--connect-timeout",
        "5",
        "--max-time",
        "15",
        "-o",
        tmp_path,
        url,
    };

    var child = std.process.spawn(io, .{
        .argv = &argv,
        .stdout = .ignore,
        .stderr = .ignore,
    }) catch return false;

    const term = child.wait(io) catch return false;
    const ok = switch (term) {
        .exited => |code| code == 0,
        else => false,
    };
    if (!ok) return false;

    // Validate downloaded JSON contains "entries"
    const content = readFileAny(allocator, io, tmp_path, 32 * 1024 * 1024) orelse return false;
    defer allocator.free(content);
    if (content.len < 20 or std.mem.indexOf(u8, content, "\"entries\"") == null) {
        return false;
    }

    if (std.Io.Dir.path.isAbsolute(tmp_path) and std.Io.Dir.path.isAbsolute(dest_path)) {
        var root_dir = std.Io.Dir.openDirAbsolute(io, "/", .{}) catch return false;
        defer root_dir.close(io);
        std.Io.Dir.rename(root_dir, tmp_path[1..], root_dir, dest_path[1..], io) catch return false;
    } else {
        std.Io.Dir.rename(.cwd(), tmp_path, .cwd(), dest_path, io) catch return false;
    }
    return true;
}

fn fetchOnlineRegistry(allocator: std.mem.Allocator, io: std.Io) ?[]u8 {
    const cache_path = getCacheRegistryPath(allocator) catch return null;
    defer allocator.free(cache_path);

    var urls: std.ArrayList([]const u8) = .empty;
    defer urls.deinit(allocator);

    var custom_url: ?[]u8 = null;
    defer if (custom_url) |u| allocator.free(u);

    if (main_mod.global_env.get("CAP_REGISTRY")) |env_reg| {
        if (env_reg.len > 0) {
            const trimmed = std.mem.trimEnd(u8, env_reg, "/");
            if (std.mem.endsWith(u8, trimmed, ".json")) {
                urls.append(allocator, trimmed) catch {};
            } else {
                custom_url = std.fmt.allocPrint(allocator, "{s}/v1/registry.json", .{trimmed}) catch null;
                if (custom_url) |u| {
                    urls.append(allocator, u) catch {};
                }
            }
        }
    }

    urls.append(allocator, DEFAULT_REGISTRY_JSON_URL) catch {};
    urls.append(allocator, FALLBACK_GITHUB_RAW_URL) catch {};

    for (urls.items) |url| {
        if (curlDownloadToFile(allocator, io, url, cache_path)) {
            if (readFileAny(allocator, io, cache_path, 32 * 1024 * 1024)) |bytes| {
                return bytes;
            }
        }
    }
    return null;
}

const RegistrySource = struct {
    bytes: []u8,
    label: []const u8,
    from_online: bool,
};

fn loadLocalRegistry(allocator: std.mem.Allocator, io: std.Io, cap_root: []const u8) ?RegistrySource {
    if (readFileAny(allocator, io, "packages/registry.json", 32 * 1024 * 1024)) |b| {
        return .{ .bytes = b, .label = "local:packages/registry.json", .from_online = false };
    }
    const root_reg = std.fmt.allocPrint(allocator, "{s}/packages/registry.json", .{cap_root}) catch null;
    if (root_reg) |p| {
        defer allocator.free(p);
        if (readFileAny(allocator, io, p, 32 * 1024 * 1024)) |b| {
            return .{ .bytes = b, .label = "local:<cap_root>/packages/registry.json", .from_online = false };
        }
    }
    const cache_path = getCacheRegistryPath(allocator) catch null;
    if (cache_path) |p| {
        defer allocator.free(p);
        if (readFileAny(allocator, io, p, 32 * 1024 * 1024)) |b| {
            return .{ .bytes = b, .label = "cache:~/.cap/cache/registry.json", .from_online = false };
        }
    }
    return null;
}

fn loadRegistryBytes(allocator: std.mem.Allocator, io: std.Io, cap_root: []const u8, force_online: bool) ?RegistrySource {
    if (force_online) {
        if (fetchOnlineRegistry(allocator, io)) |b| {
            return .{ .bytes = b, .label = "online->~/.cap/cache/registry.json", .from_online = true };
        }
        return loadLocalRegistry(allocator, io, cap_root);
    }
    if (loadLocalRegistry(allocator, io, cap_root)) |src| {
        return src;
    }
    if (fetchOnlineRegistry(allocator, io)) |b| {
        return .{ .bytes = b, .label = "online->~/.cap/cache/registry.json", .from_online = true };
    }
    return null;
}

fn buildNameVariants(allocator: std.mem.Allocator, raw_pkg: []const u8) !std.ArrayList([]const u8) {
    var list: std.ArrayList([]const u8) = .empty;
    try list.append(allocator, try allocator.dupe(u8, raw_pkg));

    var prefix: []const u8 = "";
    var pkg_part: []const u8 = raw_pkg;
    if (std.mem.startsWith(u8, raw_pkg, "@")) {
        if (std.mem.indexOfScalar(u8, raw_pkg, '/')) |slash| {
            prefix = raw_pkg[0 .. slash + 1];
            pkg_part = raw_pkg[slash + 1 ..];
        }
    }

    if (std.mem.indexOfScalar(u8, pkg_part, '_') != null) {
        const replaced = try allocator.alloc(u8, pkg_part.len);
        for (pkg_part, 0..) |c, i| {
            replaced[i] = if (c == '_') '-' else c;
        }
        const cand = if (prefix.len > 0)
            try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, replaced })
        else
            replaced;
        if (!std.mem.eql(u8, cand, raw_pkg)) {
            try list.append(allocator, cand);
        }
    }

    if (std.mem.indexOfScalar(u8, pkg_part, '-') != null) {
        const replaced = try allocator.alloc(u8, pkg_part.len);
        for (pkg_part, 0..) |c, i| {
            replaced[i] = if (c == '-') '_' else c;
        }
        const cand = if (prefix.len > 0)
            try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, replaced })
        else
            replaced;
        var dup = false;
        for (list.items) |existing| {
            if (std.mem.eql(u8, existing, cand)) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            try list.append(allocator, cand);
        }
    }

    return list;
}

fn findPackageDirInBase(
    allocator: std.mem.Allocator,
    io: std.Io,
    base: ?[]const u8,
    variants: []const []const u8,
    is_scoped: bool,
) !?[]const u8 {
    const roots_bare = [_][]const u8{
        "packages",
        "packages/@cap",
        "packages/@web",
        "cap_modules",
        "cap_modules/@cap",
        "cap_modules/@web",
    };
    const roots_scoped = [_][]const u8{
        "packages",
        "cap_modules",
    };

    const roots: []const []const u8 = if (is_scoped) &roots_scoped else &roots_bare;

    for (roots) |r| {
        for (variants) |v| {
            const candidate = if (base) |b|
                try std.fmt.allocPrint(allocator, "{s}/{s}/{s}", .{ b, r, v })
            else
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ r, v });
            if (dirExists(io, candidate)) {
                return candidate;
            }
        }
    }
    return null;
}

fn findPackageDir(allocator: std.mem.Allocator, io: std.Io, cap_root: []const u8, pkg_name: []const u8) !?[]const u8 {
    const is_scoped = std.mem.startsWith(u8, pkg_name, "@");
    var variants = try buildNameVariants(allocator, pkg_name);
    defer variants.deinit(allocator);

    if (try findPackageDirInBase(allocator, io, null, variants.items, is_scoped)) |p| {
        return p;
    }
    return try findPackageDirInBase(allocator, io, cap_root, variants.items, is_scoped);
}

fn jsonStrField(obj: std.json.ObjectMap, key: []const u8) []const u8 {
    if (obj.get(key)) |val| {
        if (val == .string) return val.string;
    }
    return "";
}

/// Fast local cap.json description lookup for a package name.
fn lookupLocalDescription(allocator: std.mem.Allocator, io: std.Io, cap_root: []const u8, cp_target: []const u8) []const u8 {
    if (cp_target.len == 0 or std.mem.startsWith(u8, cp_target, "cap:")) return "";

    const candidates = [_][]const u8{
        std.fmt.allocPrint(allocator, "packages/{s}/cap.json", .{cp_target}) catch return "",
        std.fmt.allocPrint(allocator, "{s}/packages/{s}/cap.json", .{ cap_root, cp_target }) catch return "",
        std.fmt.allocPrint(allocator, "{s}/packages/@cap/{s}/cap.json", .{ cap_root, cp_target }) catch return "",
        std.fmt.allocPrint(allocator, "{s}/packages/@web/{s}/cap.json", .{ cap_root, cp_target }) catch return "",
        std.fmt.allocPrint(allocator, "{s}/packages/@agent/{s}/cap.json", .{ cap_root, cp_target }) catch return "",
    };

    for (candidates) |path| {
        if (readFileAny(allocator, io, path, 256 * 1024)) |bytes| {
            // Lightweight extraction of "description": "..."
            if (std.json.parseFromSlice(std.json.Value, allocator, bytes, .{})) |parsed| {
                if (parsed.value == .object) {
                    const desc = jsonStrField(parsed.value.object, "description");
                    if (desc.len > 0) return desc;
                }
            } else |_| {}
            return "";
        }
    }
    return "";
}

fn scoreEntry(entry: *const PackageEntry, full_query: []const u8, tokens: []const []const u8) i32 {
    if (tokens.len == 0) return 0;

    var total_score: i32 = 0;

    // Whole-query exact/prefix bonuses
    if (eqlIgnoreCase(entry.cp_target, full_query)) {
        total_score += 2000;
    } else if (eqlIgnoreCase(entry.source_name, full_query)) {
        total_score += 1800;
    } else {
        for (entry.aliases) |a| {
            if (eqlIgnoreCase(a, full_query)) {
                total_score += 1400;
                break;
            }
        }
    }

    // AND-match every token
    for (tokens) |tok| {
        var tok_best: i32 = 0;

        if (eqlIgnoreCase(entry.cp_target, tok)) {
            tok_best = @max(tok_best, 1000);
        } else if (startsWithIgnoreCase(entry.cp_target, tok)) {
            tok_best = @max(tok_best, 600);
        } else if (containsIgnoreCase(entry.cp_target, tok)) {
            tok_best = @max(tok_best, 300);
        }

        if (eqlIgnoreCase(entry.source_name, tok)) {
            tok_best = @max(tok_best, 900);
        } else if (startsWithIgnoreCase(entry.source_name, tok)) {
            tok_best = @max(tok_best, 500);
        } else if (containsIgnoreCase(entry.source_name, tok)) {
            tok_best = @max(tok_best, 250);
        }

        for (entry.aliases) |a| {
            if (eqlIgnoreCase(a, tok)) {
                tok_best = @max(tok_best, 450);
            } else if (startsWithIgnoreCase(a, tok)) {
                tok_best = @max(tok_best, 350);
            } else if (containsIgnoreCase(a, tok)) {
                tok_best = @max(tok_best, 200);
            }
        }

        if (eqlIgnoreCase(entry.kind, tok) or containsIgnoreCase(entry.kind, tok)) {
            tok_best = @max(tok_best, 80);
        }

        if (entry.description.len > 0 and containsIgnoreCase(entry.description, tok)) {
            tok_best = @max(tok_best, 100);
        }

        if (tok_best == 0) {
            return 0; // Failed AND condition for this token
        }
        total_score += tok_best;
    }

    // Slight preference for installable packages over stdlib on identical scores when searching packages
    if (std.mem.eql(u8, entry.kind, "package")) {
        total_score += 5;
    }

    return total_score;
}

fn entryLessThan(_: void, a: PackageEntry, b: PackageEntry) bool {
    if (a.score != b.score) return a.score > b.score;
    return std.mem.lessThan(u8, a.cp_target, b.cp_target);
}

fn searchInRegistryBytes(
    allocator: std.mem.Allocator,
    io: std.Io,
    cap_root: []const u8,
    bytes: []const u8,
    full_query: []const u8,
    tokens: []const []const u8,
) !std.ArrayList(PackageEntry) {
    var results: std.ArrayList(PackageEntry) = .empty;

    const parsed = std.json.parseFromSlice(std.json.Value, allocator, bytes, .{}) catch {
        return results;
    };
    if (parsed.value != .object) return results;
    const entries_val = parsed.value.object.get("entries") orelse return results;
    if (entries_val != .array) return results;

    var seen_idx = std.StringHashMap(usize).init(allocator);
    var desc_cache = std.StringHashMap([]const u8).init(allocator);

    for (entries_val.array.items) |item| {
        if (item != .object) continue;
        const obj = item.object;

        const cp_target = jsonStrField(obj, "cp_target");
        if (cp_target.len == 0) continue;

        const source_registry = jsonStrField(obj, "source_registry");
        const source_name = jsonStrField(obj, "source_name");
        const source_repo = jsonStrField(obj, "source_repo");
        const license = jsonStrField(obj, "license");
        const kind = jsonStrField(obj, "kind");
        var description = jsonStrField(obj, "description");

        var alias_list: std.ArrayList([]const u8) = .empty;
        if (obj.get("aliases")) |av| {
            if (av == .array) {
                for (av.array.items) |a| {
                    if (a == .string and a.string.len > 0) {
                        try alias_list.append(allocator, a.string);
                    }
                }
            }
        }

        // Fast pass without reading cap.json first
        var entry = PackageEntry{
            .cp_target = cp_target,
            .source_registry = source_registry,
            .source_name = source_name,
            .source_repo = source_repo,
            .license = license,
            .kind = kind,
            .description = description,
            .aliases = alias_list.items,
            .score = 0,
        };

        var sc = scoreEntry(&entry, full_query, tokens);

        // If registry.json didn't include description and fast pass missed, check local cap.json description
        if (sc == 0 and description.len == 0 and std.mem.eql(u8, kind, "package")) {
            if (desc_cache.get(cp_target)) |cached| {
                description = cached;
            } else {
                description = lookupLocalDescription(allocator, io, cap_root, cp_target);
                try desc_cache.put(cp_target, description);
            }
            if (description.len > 0) {
                entry.description = description;
                sc = scoreEntry(&entry, full_query, tokens);
            }
        }

        if (sc <= 0) continue;

        // Hydrate description for matched packages if missing
        if (entry.description.len == 0 and std.mem.eql(u8, kind, "package")) {
            if (desc_cache.get(cp_target)) |cached| {
                entry.description = cached;
            } else {
                const d = lookupLocalDescription(allocator, io, cap_root, cp_target);
                try desc_cache.put(cp_target, d);
                entry.description = d;
            }
        }
        entry.score = sc;

        // Deduplicate by cp_target, keeping the highest scoring mapping
        if (seen_idx.get(cp_target)) |idx| {
            if (entry.score > results.items[idx].score) {
                results.items[idx] = entry;
            }
        } else {
            try seen_idx.put(cp_target, results.items.len);
            try results.append(allocator, entry);
        }
    }

    std.mem.sort(PackageEntry, results.items, {}, entryLessThan);
    return results;
}

fn writeJsonEscaped(io: std.Io, out: std.Io.File, s: []const u8) void {
    out.writeStreamingAll(io, "\"") catch {};
    for (s) |c| {
        switch (c) {
            '"' => out.writeStreamingAll(io, "\\\"") catch {},
            '\\' => out.writeStreamingAll(io, "\\\\") catch {},
            '\n' => out.writeStreamingAll(io, "\\n") catch {},
            '\r' => out.writeStreamingAll(io, "\\r") catch {},
            '\t' => out.writeStreamingAll(io, "\\t") catch {},
            else => {
                if (c < 0x20) {
                    var buf: [6]u8 = undefined;
                    const esc = std.fmt.bufPrint(&buf, "\\u{x:0>4}", .{c}) catch "";
                    out.writeStreamingAll(io, esc) catch {};
                } else {
                    const one = [_]u8{c};
                    out.writeStreamingAll(io, &one) catch {};
                }
            },
        }
    }
    out.writeStreamingAll(io, "\"") catch {};
}

fn printSearchUsage(io: std.Io, out: std.Io.File) void {
    out.writeStreamingAll(io,
        \\Usage: cap search <keyword...> [--json] [--online] [--limit <n>]
        \\
        \\Search CP installable packages and built-in stdlib mappings.
        \\  1. Searches local <cap_root>/packages/registry.json first.
        \\  2. Falls back to online registry (CAP_REGISTRY / registry.capdux.org / GitHub raw)
        \\     when --online is passed, local file is missing, or local yields 0 hits.
        \\  3. Supports multi-word AND matching across name, source, aliases, description, kind.
        \\
        \\Options:
        \\  --json          Output valid JSON array (for AI Agents / tooling)
        \\  --online        Fetch latest registry.json from remote and cache to ~/.cap/cache/registry.json
        \\  --limit <n>     Max results to display (default: 20)
        \\
        \\Examples:
        \\  cap search playwright
        \\  cap search jwt --json
        \\  cap search browser automation --online
        \\
    ) catch {};
}

pub fn handleSearch(
    allocator: std.mem.Allocator,
    io: std.Io,
    cap_root: []const u8,
    args: []const []const u8,
) !void {
    const out = std.Io.File.stdout();

    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();

    var json_mode = false;
    var online_mode = false;
    var limit: usize = 20;
    var query_parts: std.ArrayList([]const u8) = .empty;

    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            printSearchUsage(io, out);
            return;
        } else if (std.mem.eql(u8, arg, "--json")) {
            json_mode = true;
        } else if (std.mem.eql(u8, arg, "--online")) {
            online_mode = true;
        } else if (std.mem.startsWith(u8, arg, "--limit=")) {
            limit = std.fmt.parseInt(usize, arg["--limit=".len..], 10) catch 20;
        } else if (std.mem.eql(u8, arg, "--limit") and i + 1 < args.len) {
            i += 1;
            limit = std.fmt.parseInt(usize, args[i], 10) catch 20;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            try query_parts.append(aa, arg);
        }
    }

    if (query_parts.items.len == 0) {
        printSearchUsage(io, out);
        return;
    }

    // Build full query and whitespace-split tokens
    const full_query = try std.mem.join(aa, " ", query_parts.items);
    var tokens: std.ArrayList([]const u8) = .empty;
    var it = std.mem.tokenizeAny(u8, full_query, " \t\r\n");
    while (it.next()) |tok| {
        if (tok.len > 0) try tokens.append(aa, tok);
    }

    var reg_src = loadRegistryBytes(aa, io, cap_root, online_mode) orelse {
        if (json_mode) {
            out.writeStreamingAll(io, "[]\n") catch {};
        } else {
            std.debug.print("Error: could not load local packages/registry.json or fetch online registry.\n", .{});
        }
        std.process.exit(1);
    };

    var matches = try searchInRegistryBytes(aa, io, cap_root, reg_src.bytes, full_query, tokens.items);

    // If local had 0 hits and we haven't tried online yet, try online automatically
    if (matches.items.len == 0 and !reg_src.from_online) {
        if (fetchOnlineRegistry(aa, io)) |online_bytes| {
            reg_src = .{ .bytes = online_bytes, .label = "online->~/.cap/cache/registry.json", .from_online = true };
            matches = try searchInRegistryBytes(aa, io, cap_root, reg_src.bytes, full_query, tokens.items);
        }
    }

    const total = matches.items.len;
    const shown = @min(total, limit);

    if (json_mode) {
        out.writeStreamingAll(io, "[\n") catch {};
        for (matches.items[0..shown], 0..) |m, idx| {
            out.writeStreamingAll(io, "  {") catch {};
            out.writeStreamingAll(io, "\"name\":") catch {};
            writeJsonEscaped(io, out, m.cp_target);
            out.writeStreamingAll(io, ",\"kind\":") catch {};
            writeJsonEscaped(io, out, m.kind);
            out.writeStreamingAll(io, ",\"source_registry\":") catch {};
            writeJsonEscaped(io, out, m.source_registry);
            out.writeStreamingAll(io, ",\"source_name\":") catch {};
            writeJsonEscaped(io, out, m.source_name);
            out.writeStreamingAll(io, ",\"license\":") catch {};
            writeJsonEscaped(io, out, m.license);
            out.writeStreamingAll(io, ",\"aliases\":[") catch {};
            for (m.aliases, 0..) |a, ai| {
                if (ai > 0) out.writeStreamingAll(io, ",") catch {};
                writeJsonEscaped(io, out, a);
            }
            out.writeStreamingAll(io, "],\"description\":") catch {};
            writeJsonEscaped(io, out, m.description);
            out.writeStreamingAll(io, ",\"install\":") catch {};
            if (std.mem.eql(u8, m.kind, "stdlib") or std.mem.startsWith(u8, m.cp_target, "cap:")) {
                const imp = try std.fmt.allocPrint(aa, "import {{ ... }} from \"{s}\";", .{m.cp_target});
                writeJsonEscaped(io, out, imp);
            } else {
                const inst = try std.fmt.allocPrint(aa, "cap add {s}", .{m.cp_target});
                writeJsonEscaped(io, out, inst);
            }
            const score_str = try std.fmt.allocPrint(aa, ",\"score\":{d}", .{m.score});
            out.writeStreamingAll(io, score_str) catch {};
            if (idx + 1 < shown) {
                out.writeStreamingAll(io, "},\n") catch {};
            } else {
                out.writeStreamingAll(io, "}\n") catch {};
            }
        }
        out.writeStreamingAll(io, "]\n") catch {};
        return;
    }

    if (total == 0) {
        const msg = try std.fmt.allocPrint(aa, "No packages found for \"{s}\" (source: {s}).\nTip: try broader keywords or check cp_agent_pkg_ref.md / cp_agent_lib_ref.md.\n", .{ full_query, reg_src.label });
        out.writeStreamingAll(io, msg) catch {};
        return;
    }

    const hdr = try std.fmt.allocPrint(aa, "Found {d} match(es) for \"{s}\" (showing top {d}, source: {s}):\n\n", .{ total, full_query, shown, reg_src.label });
    out.writeStreamingAll(io, hdr) catch {};

    for (matches.items[0..shown], 0..) |m, idx| {
        const line1 = try std.fmt.allocPrint(aa, "{d:>2}. {s:<28} [{s} | {s}:{s}] ({s})\n", .{
            idx + 1,
            m.cp_target,
            m.kind,
            m.source_registry,
            m.source_name,
            if (m.license.len > 0) m.license else "MIT",
        });
        out.writeStreamingAll(io, line1) catch {};

        if (m.aliases.len > 0) {
            const joined = try std.mem.join(aa, ", ", m.aliases);
            const aline = try std.fmt.allocPrint(aa, "    Aliases : {s}\n", .{joined});
            out.writeStreamingAll(io, aline) catch {};
        }

        if (m.description.len > 0) {
            const trunc = if (m.description.len > 110) m.description[0..110] else m.description;
            const dline = try std.fmt.allocPrint(aa, "    Desc    : {s}{s}\n", .{
                trunc,
                if (m.description.len > 110) "..." else "",
            });
            out.writeStreamingAll(io, dline) catch {};
        }

        if (std.mem.eql(u8, m.kind, "stdlib") or std.mem.startsWith(u8, m.cp_target, "cap:")) {
            const iline = try std.fmt.allocPrint(aa, "    Usage   : import {{ ... }} from \"{s}\";  (built-in stdlib)\n", .{m.cp_target});
            out.writeStreamingAll(io, iline) catch {};
        } else {
            const iline = try std.fmt.allocPrint(aa, "    Install : cap add {s}   |   API: cap info {s} --api\n", .{ m.cp_target, m.cp_target });
            out.writeStreamingAll(io, iline) catch {};
        }
    }
}

fn printInfoUsage(io: std.Io, out: std.Io.File) void {
    out.writeStreamingAll(io,
        \\Usage: cap info <pkg> [--api]
        \\
        \\Display package metadata, install/import instructions, and exported API signatures.
        \\  - Looks up local packages/<pkg>/ (including @cap/<name>, @web/<name>, @agent/<name>) and registry.json.
        \\  - By default shows metadata + first 40 lines of API signatures (src/index.d.cp or src/index.cp).
        \\  - Pass --api to print the complete exported API signature list.
        \\
        \\Examples:
        \\  cap info playwright
        \\  cap info playwright --api
        \\  cap info ms --api
        \\
    ) catch {};
}

fn extractSignaturesFromIndexCp(allocator: std.mem.Allocator, src: []const u8) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    var it = std.mem.splitScalar(u8, src, '\n');
    while (it.next()) |raw_line| {
        const trimmed = std.mem.trim(u8, raw_line, " \t\r");
        if (std.mem.startsWith(u8, trimmed, "pub fn ") or
            std.mem.startsWith(u8, trimmed, "pub async fn ") or
            std.mem.startsWith(u8, trimmed, "pub struct ") or
            std.mem.startsWith(u8, trimmed, "pub class ") or
            std.mem.startsWith(u8, trimmed, "pub enum ") or
            std.mem.startsWith(u8, trimmed, "pub trait ") or
            std.mem.startsWith(u8, trimmed, "pub const ") or
            std.mem.startsWith(u8, trimmed, "pub type ") or
            std.mem.startsWith(u8, trimmed, "export "))
        {
            // Strip trailing opening brace body if present on single line
            var line = trimmed;
            if (std.mem.endsWith(u8, line, "{")) {
                line = std.mem.trimEnd(u8, line[0 .. line.len - 1], " \t");
            }
            try out.appendSlice(allocator, line);
            try out.append(allocator, '\n');
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn writeLinesLimited(io: std.Io, out: std.Io.File, text: []const u8, max_lines: ?usize, pkg_name: []const u8) void {
    if (max_lines == null) {
        out.writeStreamingAll(io, text) catch {};
        if (text.len > 0 and text[text.len - 1] != '\n') {
            out.writeStreamingAll(io, "\n") catch {};
        }
        return;
    }

    const limit = max_lines.?;
    var line_count: usize = 0;
    var i: usize = 0;
    var truncated = false;

    while (i < text.len) {
        const next_nl = std.mem.indexOfScalarPos(u8, text, i, '\n');
        if (next_nl) |nl| {
            out.writeStreamingAll(io, text[i .. nl + 1]) catch {};
            i = nl + 1;
            line_count += 1;
            if (line_count >= limit) {
                if (i < text.len) truncated = true;
                break;
            }
        } else {
            out.writeStreamingAll(io, text[i..]) catch {};
            out.writeStreamingAll(io, "\n") catch {};
            break;
        }
    }
    if (truncated) {
        var buf: [256]u8 = undefined;
        const msg = std.fmt.bufPrint(&buf, "... (truncated to first {d} lines; run `cap info {s} --api` for full API signatures)\n", .{ limit, pkg_name }) catch "... (truncated)\n";
        out.writeStreamingAll(io, msg) catch {};
    }
}

pub fn handleInfo(
    allocator: std.mem.Allocator,
    io: std.Io,
    cap_root: []const u8,
    args: []const []const u8,
) !void {
    const out = std.Io.File.stdout();

    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();

    var full_api = false;
    var raw_pkg: ?[]const u8 = null;

    for (args) |arg| {
        if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            printInfoUsage(io, out);
            return;
        } else if (std.mem.eql(u8, arg, "--api")) {
            full_api = true;
        } else if (!std.mem.startsWith(u8, arg, "-") and raw_pkg == null) {
            raw_pkg = arg;
        }
    }

    if (raw_pkg == null) {
        printInfoUsage(io, out);
        return;
    }

    const query_pkg = raw_pkg.?;

    // 1. Lookup in registry.json (by cp_target, source_name, or aliases)
    var reg_target: []const u8 = query_pkg;
    var reg_source_registry: []const u8 = "";
    var reg_source_name: []const u8 = "";
    var reg_source_repo: []const u8 = "";
    var reg_license: []const u8 = "";
    var reg_kind: []const u8 = "";
    var reg_aliases: std.ArrayList([]const u8) = .empty;
    var reg_found = false;

    if (loadLocalRegistry(aa, io, cap_root)) |reg_src| {
        if (std.json.parseFromSlice(std.json.Value, aa, reg_src.bytes, .{})) |parsed| {
            if (parsed.value == .object) {
                if (parsed.value.object.get("entries")) |entries_val| {
                    if (entries_val == .array) {
                        // First pass: exact cp_target match; second pass: source_name or alias match
                        var best_obj: ?std.json.ObjectMap = null;
                        for (entries_val.array.items) |item| {
                            if (item != .object) continue;
                            const obj = item.object;
                            const ct = jsonStrField(obj, "cp_target");
                            if (eqlIgnoreCase(ct, query_pkg)) {
                                best_obj = obj;
                                break;
                            }
                        }
                        if (best_obj == null) {
                            outer: for (entries_val.array.items) |item| {
                                if (item != .object) continue;
                                const obj = item.object;
                                const sn = jsonStrField(obj, "source_name");
                                if (eqlIgnoreCase(sn, query_pkg)) {
                                    best_obj = obj;
                                    break;
                                }
                                if (obj.get("aliases")) |av| {
                                    if (av == .array) {
                                        for (av.array.items) |a| {
                                            if (a == .string and eqlIgnoreCase(a.string, query_pkg)) {
                                                best_obj = obj;
                                                break :outer;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        if (best_obj) |obj| {
                            reg_found = true;
                            const ct = jsonStrField(obj, "cp_target");
                            if (ct.len > 0) reg_target = ct;
                            reg_source_registry = jsonStrField(obj, "source_registry");
                            reg_source_name = jsonStrField(obj, "source_name");
                            reg_source_repo = jsonStrField(obj, "source_repo");
                            reg_license = jsonStrField(obj, "license");
                            reg_kind = jsonStrField(obj, "kind");
                            if (obj.get("aliases")) |av| {
                                if (av == .array) {
                                    for (av.array.items) |a| {
                                        if (a == .string and a.string.len > 0) {
                                            try reg_aliases.append(aa, a.string);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        } else |_| {}
    }

    // 2. Locate local package directory
    var pkg_dir_path = try findPackageDir(aa, io, cap_root, query_pkg);
    if (pkg_dir_path == null and !std.mem.eql(u8, reg_target, query_pkg)) {
        pkg_dir_path = try findPackageDir(aa, io, cap_root, reg_target);
    }

    var mf_name: []const u8 = reg_target;
    var mf_version: []const u8 = "1.0.0";
    var mf_license: []const u8 = reg_license;
    var mf_desc: []const u8 = "";
    var mf_repo: []const u8 = reg_source_repo;

    var api_source_label: []const u8 = "";
    var api_text: ?[]const u8 = null;

    if (pkg_dir_path) |pdir| {
        if (openDirAny(io, pdir)) |dir_val| {
            var dir = dir_val;
            defer dir.close(io);

            if (readFileInDir(aa, io, dir, "cap.json")) |mf_bytes| {
                if (std.json.parseFromSlice(std.json.Value, aa, mf_bytes, .{})) |parsed| {
                    if (parsed.value == .object) {
                        const obj = parsed.value.object;
                        const n = jsonStrField(obj, "name");
                        if (n.len > 0) mf_name = n;
                        const v = jsonStrField(obj, "version");
                        if (v.len > 0) mf_version = v;
                        const l = jsonStrField(obj, "license");
                        if (l.len > 0) mf_license = l;
                        const d = jsonStrField(obj, "description");
                        if (d.len > 0) mf_desc = d;
                        const r = jsonStrField(obj, "repository");
                        if (mf_repo.len == 0 and r.len > 0) mf_repo = r;
                    }
                } else |_| {}
            }

            if (readFileInDir(aa, io, dir, "src/index.d.cp")) |dcp| {
                api_source_label = "src/index.d.cp";
                api_text = dcp;
            } else if (readFileInDir(aa, io, dir, "index.d.cp")) |dcp| {
                api_source_label = "index.d.cp";
                api_text = dcp;
            } else if (readFileInDir(aa, io, dir, "src/index.cp")) |cp_src| {
                api_source_label = "src/index.cp (extracted exports)";
                api_text = try extractSignaturesFromIndexCp(aa, cp_src);
            } else if (readFileInDir(aa, io, dir, "index.cp")) |cp_src| {
                api_source_label = "index.cp (extracted exports)";
                api_text = try extractSignaturesFromIndexCp(aa, cp_src);
            }
        }
    }

    if (!reg_found and pkg_dir_path == null) {
        std.debug.print("Error: package '{s}' not found in local packages/ or registry.json.\nTip: run `cap search {s}` to find available packages.\n", .{ query_pkg, query_pkg });
        std.process.exit(1);
    }

    const is_stdlib = std.mem.eql(u8, reg_kind, "stdlib") or std.mem.startsWith(u8, mf_name, "cap:");

    // 3. Print metadata block
    const hdr = try std.fmt.allocPrint(aa, "=== cap info: {s} ===\n", .{mf_name});
    out.writeStreamingAll(io, hdr) catch {};

    const line_ver = try std.fmt.allocPrint(aa, "Version  : {s}\n", .{mf_version});
    out.writeStreamingAll(io, line_ver) catch {};

    const line_kind = try std.fmt.allocPrint(aa, "Kind     : {s}\n", .{if (reg_kind.len > 0) reg_kind else if (is_stdlib) "stdlib" else "package"});
    out.writeStreamingAll(io, line_kind) catch {};

    const line_lic = try std.fmt.allocPrint(aa, "License  : {s}\n", .{if (mf_license.len > 0) mf_license else "MIT"});
    out.writeStreamingAll(io, line_lic) catch {};

    if (reg_source_registry.len > 0 or reg_source_name.len > 0) {
        const line_src = try std.fmt.allocPrint(aa, "Source   : {s}:{s}\n", .{ reg_source_registry, reg_source_name });
        out.writeStreamingAll(io, line_src) catch {};
    }

    if (mf_repo.len > 0) {
        const line_repo = try std.fmt.allocPrint(aa, "Repo     : {s}\n", .{mf_repo});
        out.writeStreamingAll(io, line_repo) catch {};
    }

    if (reg_aliases.items.len > 0) {
        const joined = try std.mem.join(aa, ", ", reg_aliases.items);
        const line_al = try std.fmt.allocPrint(aa, "Aliases  : {s}\n", .{joined});
        out.writeStreamingAll(io, line_al) catch {};
    }

    if (mf_desc.len > 0) {
        const line_desc = try std.fmt.allocPrint(aa, "Desc     : {s}\n", .{mf_desc});
        out.writeStreamingAll(io, line_desc) catch {};
    }

    if (pkg_dir_path) |pdir| {
        const line_path = try std.fmt.allocPrint(aa, "Path     : {s}\n", .{pdir});
        out.writeStreamingAll(io, line_path) catch {};
    }

    if (is_stdlib) {
        out.writeStreamingAll(io, "Install  : Built-in stdlib (no installation required)\n") catch {};
    } else {
        const line_inst = try std.fmt.allocPrint(aa, "Install  : cap add {s}\n", .{mf_name});
        out.writeStreamingAll(io, line_inst) catch {};
    }

    const line_imp = try std.fmt.allocPrint(aa, "Import   : import {{ ... }} from \"{s}\";\n", .{mf_name});
    out.writeStreamingAll(io, line_imp) catch {};

    // 4. Print API signatures
    if (api_text) |sig| {
        if (sig.len > 0) {
            const api_hdr = try std.fmt.allocPrint(aa, "\n--- API Signatures ({s}) ---\n", .{api_source_label});
            out.writeStreamingAll(io, api_hdr) catch {};
            writeLinesLimited(io, out, sig, if (full_api) null else 40, mf_name);
        }
    } else if (is_stdlib) {
        const tip = try std.fmt.allocPrint(aa, "\nTip: run `cap brief {s}` to inspect stdlib documentation.\n", .{mf_name});
        out.writeStreamingAll(io, tip) catch {};
    }
}
