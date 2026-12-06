const std = @import("std");
const builtin = @import("builtin");
const main_mod = @import("main.zig");
const archive = @import("project/archive.zig");
const dep_tree = @import("project/dep_tree.zig");
const manifest = @import("project/manifest.zig");

pub const DEFAULT_DEPLOY_SERVER = "https://console.capdux.app";
const MAX_ARCHIVE_BYTES: u64 = 50 * 1024 * 1024; // 50 MiB redline

pub const DeployMode = enum {
    preview_run, // default: upload -> 9 gates -> https://<name>.capdux.run
    promote_app, // -a / --app: promote verified .run -> https://<name>.capdux.app
    prod_direct, // -p / --prod: upload -> 9 gates -> https://<name>.capdux.app
    rollback, // -b / --back [ver]: instant rollback of .app
    dry_run, // -d / --dry: local redline preflight + .tar.zst pack only
    status, // --status: inspect live .run/.app deployment status
    logs, // --logs: fetch recent BEAM runtime logs
    history, // --history: list recent deployments for rollback
};

pub const DeployOptions = struct {
    mode: DeployMode = .preview_run,
    app_name: ?[]const u8 = null,
    rollback_version: ?[]const u8 = null,
    server: []const u8 = DEFAULT_DEPLOY_SERVER,
    token_cli: ?[]const u8 = null,
    json_output: bool = false,
    auto_yes: bool = false,
    skip_local_check: bool = false,
    show_help: bool = false,
};

pub const TokenSource = enum {
    cli_flag,
    env_local,
    env_var,
    cloud_json,
    none,

    pub fn label(self: TokenSource) []const u8 {
        return switch (self) {
            .cli_flag => "--token",
            .env_local => ".env.local",
            .env_var => "CAPDUX_TOKEN",
            .cloud_json => "~/.cap/cloud.json",
            .none => "none",
        };
    }
};

pub const ResolvedToken = struct {
    value: ?[]const u8,
    source: TokenSource,
};

pub const LocalGateResult = struct {
    name: []const u8,
    passed: bool,
    detail: []const u8,
    fix_hint: ?[]const u8 = null,
};

pub fn printUsage() void {
    const msg =
        \\Usage: cap deploy [options]
        \\
        \\Deploy a CP application to Capdux Cloud (BEAM runtime with 9-gate verification).
        \\
        \\Options:
        \\  (no args)                 Pack .tar.zst -> upload -> 9-gate check -> https://<name>.capdux.run
        \\  -n, --name <app>          App name (default: "name" in cap.json or directory name)
        \\  -a, --app                 Promote verified .run preview to https://<name>.capdux.app (needs deploy:prod)
        \\  -p, --prod                Pack + upload + 9-gate check + one-step deploy to .app (403 on default AI token)
        \\  -b, --back [ver]          Instant rollback of .app production release (default: previous version)
        \\  -d, --dry                 Local redline preflight + cpc check + .tar.zst pack & file list (no upload)
        \\  --status                  Show live deployment status (.run / .app URLs & BEAM health)
        \\  --logs                    Fetch recent BEAM runtime logs for this app
        \\  --history                 List recent deployment versions (for -b/--back)
        \\  --no-check                Skip local pre-deploy `cpc check` gate
        \\  -j, --json                AI-First structured JSON output (with failed_gate & fix_hint on error)
        \\  -s, --server <url>        Deploy server (default: https://console.capdux.app)
        \\  -t, --token <tok>         Temporary API token override (otherwise .env.local -> CAPDUX_TOKEN -> ~/.cap/cloud.json)
        \\  -y, --yes                 AI non-interactive mode: auto git add + commit + push before deploy
        \\  -h, --help                Show this help message
        \\
        \\Token Resolution Priority:
        \\  1. -t / --token <tok>
        \\  2. Project ./.env.local  (CAPDUX_TOKEN=...)  [auto-added to .gitignore to prevent leaks]
        \\  3. Environment variable  CAPDUX_TOKEN
        \\  4. Global credentials    ~/.cap/cloud.json
        \\
    ;
    std.Io.File.stdout().writeStreamingAll(main_mod.global_io, msg) catch {};
}

pub fn parseArgs(args: []const []const u8) !DeployOptions {
    var opts = DeployOptions{};
    if (main_mod.global_env.get("CAPDUX_SERVER")) |srv| {
        if (srv.len > 0) opts.server = srv;
    }

    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            opts.show_help = true;
        } else if (std.mem.eql(u8, arg, "-a") or std.mem.eql(u8, arg, "--app")) {
            opts.mode = .promote_app;
        } else if (std.mem.eql(u8, arg, "-p") or std.mem.eql(u8, arg, "--prod")) {
            opts.mode = .prod_direct;
        } else if (std.mem.eql(u8, arg, "-b") or std.mem.eql(u8, arg, "--back")) {
            opts.mode = .rollback;
            if (i + 1 < args.len and !std.mem.startsWith(u8, args[i + 1], "-")) {
                i += 1;
                opts.rollback_version = args[i];
            }
        } else if (std.mem.startsWith(u8, arg, "--back=")) {
            opts.mode = .rollback;
            opts.rollback_version = arg["--back=".len..];
        } else if (std.mem.eql(u8, arg, "--status")) {
            opts.mode = .status;
        } else if (std.mem.eql(u8, arg, "--logs")) {
            opts.mode = .logs;
        } else if (std.mem.eql(u8, arg, "--history")) {
            opts.mode = .history;
        } else if (std.mem.eql(u8, arg, "--no-check")) {
            opts.skip_local_check = true;
        } else if (std.mem.eql(u8, arg, "-d") or std.mem.eql(u8, arg, "--dry") or std.mem.eql(u8, arg, "--dry-run")) {
            opts.mode = .dry_run;
        } else if (std.mem.eql(u8, arg, "-j") or std.mem.eql(u8, arg, "--json")) {
            opts.json_output = true;
        } else if (std.mem.eql(u8, arg, "-y") or std.mem.eql(u8, arg, "--yes")) {
            opts.auto_yes = true;
        } else if (std.mem.eql(u8, arg, "-n") or std.mem.eql(u8, arg, "--name")) {
            if (i + 1 >= args.len) return error.MissingNameValue;
            i += 1;
            opts.app_name = args[i];
        } else if (std.mem.startsWith(u8, arg, "--name=")) {
            opts.app_name = arg["--name=".len..];
        } else if (std.mem.eql(u8, arg, "-s") or std.mem.eql(u8, arg, "--server")) {
            if (i + 1 >= args.len) return error.MissingServerValue;
            i += 1;
            opts.server = args[i];
        } else if (std.mem.startsWith(u8, arg, "--server=")) {
            opts.server = arg["--server=".len..];
        } else if (std.mem.eql(u8, arg, "-t") or std.mem.eql(u8, arg, "--token")) {
            if (i + 1 >= args.len) return error.MissingTokenValue;
            i += 1;
            opts.token_cli = args[i];
        } else if (std.mem.startsWith(u8, arg, "--token=")) {
            opts.token_cli = arg["--token=".len..];
        } else if (std.mem.startsWith(u8, arg, "-")) {
            std.debug.print("Error: Unknown deploy option '{s}'. Run `cap deploy --help` for usage.\n", .{arg});
            return error.InvalidDeployOption;
        } else if (opts.app_name == null) {
            opts.app_name = arg;
        }
    }

    // Trim trailing slash on server URL
    while (opts.server.len > 1 and opts.server[opts.server.len - 1] == '/') {
        opts.server = opts.server[0 .. opts.server.len - 1];
    }
    return opts;
}

fn readFileIfExists(allocator: std.mem.Allocator, path: []const u8, max_bytes: usize) ?[]u8 {
    const io = main_mod.global_io;
    if (std.Io.Dir.path.isAbsolute(path)) {
        const f = std.Io.Dir.openFileAbsolute(io, path, .{}) catch return null;
        defer f.close(io);
        var buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        var chunk: [4096]u8 = undefined;
        while (true) {
            const n = f.readStreaming(io, &.{&chunk}) catch return null;
            if (n == 0) break;
            if (buf.items.len + n > max_bytes) return null;
            buf.appendSlice(allocator, chunk[0..n]) catch return null;
        }
        return buf.toOwnedSlice(allocator) catch null;
    }
    return std.Io.Dir.readFileAlloc(.cwd(), io, path, allocator, @fromBackingInt(@intCast(max_bytes))) catch null;
}

fn fileExistsRel(path: []const u8) bool {
    _ = std.Io.Dir.statFile(.cwd(), main_mod.global_io, path, .{}) catch return false;
    return true;
}

fn parseTokenFromEnvContent(allocator: std.mem.Allocator, content: []const u8) ?[]const u8 {
    var it = std.mem.splitScalar(u8, content, '\n');
    while (it.next()) |raw_line| {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 or line[0] == '#') continue;
        const body = if (std.mem.startsWith(u8, line, "export "))
            std.mem.trim(u8, line["export ".len..], " \t")
        else
            line;
        const eq = std.mem.indexOfScalar(u8, body, '=') orelse continue;
        const key = std.mem.trim(u8, body[0..eq], " \t");
        if (!std.mem.eql(u8, key, "CAPDUX_TOKEN") and !std.mem.eql(u8, key, "CAP_DEPLOY_TOKEN")) continue;
        var val = std.mem.trim(u8, body[eq + 1 ..], " \t");
        if (val.len >= 2 and ((val[0] == '"' and val[val.len - 1] == '"') or (val[0] == '\'' and val[val.len - 1] == '\''))) {
            val = val[1 .. val.len - 1];
        }
        if (val.len > 0) {
            return allocator.dupe(u8, val) catch null;
        }
    }
    return null;
}

fn parseTokenFromCloudJson(allocator: std.mem.Allocator, content: []const u8) ?[]const u8 {
    var parsed = std.json.parseFromSlice(std.json.Value, allocator, content, .{ .ignore_unknown_fields = true }) catch return null;
    defer parsed.deinit();
    if (parsed.value != .object) return null;
    const obj = parsed.value.object;
    const keys = [_][]const u8{ "token", "api_token", "capdux_token" };
    for (keys) |k| {
        if (obj.get(k)) |v| {
            if (v == .string and v.string.len > 0) {
                return allocator.dupe(u8, v.string) catch null;
            }
        }
    }
    return null;
}

/// Token resolution priority:
/// 1. CLI `-t / --token`
/// 2. Project `./.env.local`
/// 3. Env `CAPDUX_TOKEN`
/// 4. Global `~/.cap/cloud.json`
pub fn resolveToken(allocator: std.mem.Allocator, opts: DeployOptions) ResolvedToken {
    if (opts.token_cli) |tok| {
        if (tok.len > 0) return .{ .value = tok, .source = .cli_flag };
    }
    if (readFileIfExists(allocator, ".env.local", 256 * 1024)) |env_bytes| {
        defer allocator.free(env_bytes);
        if (parseTokenFromEnvContent(allocator, env_bytes)) |tok| {
            return .{ .value = tok, .source = .env_local };
        }
    }
    if (main_mod.global_env.get("CAPDUX_TOKEN")) |env_tok| {
        if (env_tok.len > 0) return .{ .value = env_tok, .source = .env_var };
    }
    if (main_mod.global_env.get("HOME")) |home| {
        if (std.Io.Dir.path.join(allocator, &[_][]const u8{ home, ".cap", "cloud.json" })) |cloud_path| {
            defer allocator.free(cloud_path);
            if (readFileIfExists(allocator, cloud_path, 256 * 1024)) |json_bytes| {
                defer allocator.free(json_bytes);
                if (parseTokenFromCloudJson(allocator, json_bytes)) |tok| {
                    return .{ .value = tok, .source = .cloud_json };
                }
            }
        } else |_| {}
    }
    return .{ .value = null, .source = .none };
}

/// Ensures `.env.local` is ignored by `.gitignore` to prevent API token leakage.
/// Returns `true` if `.gitignore` was modified.
pub fn ensureEnvLocalGitignored(allocator: std.mem.Allocator) bool {
    const existing = readFileIfExists(allocator, ".gitignore", 1024 * 1024);
    defer if (existing) |e| allocator.free(e);

    if (existing) |content| {
        var it = std.mem.splitScalar(u8, content, '\n');
        while (it.next()) |raw| {
            const line = std.mem.trim(u8, raw, " \t\r");
            if (std.mem.eql(u8, line, ".env.local") or
                std.mem.eql(u8, line, "/.env.local") or
                std.mem.eql(u8, line, ".env.*") or
                std.mem.eql(u8, line, ".env*"))
            {
                return false;
            }
        }
    }

    // Only auto-create/update .gitignore if .env.local exists or we are inside a git repo.
    if (!fileExistsRel(".env.local") and existing == null) {
        return false;
    }

    const io = main_mod.global_io;
    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(allocator);
    if (existing) |content| {
        out.appendSlice(allocator, content) catch return false;
        if (content.len > 0 and content[content.len - 1] != '\n') {
            out.append(allocator, '\n') catch return false;
        }
    }
    out.appendSlice(allocator, "# Capdux local API token (auto-added by cap deploy)\n.env.local\n") catch return false;

    const f = std.Io.Dir.createFile(.cwd(), io, ".gitignore", .{ .truncate = true }) catch return false;
    defer f.close(io);
    f.writeStreamingAll(io, out.items) catch return false;
    return true;
}

const CmdOut = struct {
    ok: bool,
    exit_code: u8,
    stdout: []u8,
    stderr: []u8,
};

fn runCommandCapture(allocator: std.mem.Allocator, argv: []const []const u8) !CmdOut {
    const res = try std.process.run(allocator, main_mod.global_io, .{
        .argv = argv,
    });
    const code: u8 = switch (res.term) {
        .exited => |c| c,
        else => 1,
    };
    return .{
        .ok = code == 0,
        .exit_code = code,
        .stdout = res.stdout,
        .stderr = res.stderr,
    };
}

fn isValidAppSlug(name: []const u8) bool {
    if (name.len == 0 or name.len > 63) return false;
    if (name[0] == '-' or name[name.len - 1] == '-') return false;
    for (name) |c| {
        const ok = (c >= 'a' and c <= 'z') or (c >= '0' and c <= '9') or c == '-';
        if (!ok) return false;
    }
    return true;
}

fn sanitizeAppSlug(allocator: std.mem.Allocator, raw: []const u8) ![]const u8 {
    // Strip leading @scope/ if present
    var base = raw;
    if (std.mem.indexOfScalar(u8, base, '/')) |slash| {
        base = base[slash + 1 ..];
    }
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (base) |c| {
        if (c >= 'A' and c <= 'Z') {
            try out.append(allocator, c + 32);
        } else if ((c >= 'a' and c <= 'z') or (c >= '0' and c <= '9')) {
            try out.append(allocator, c);
        } else if (c == '-' or c == '_' or c == '.') {
            if (out.items.len > 0 and out.items[out.items.len - 1] != '-') {
                try out.append(allocator, '-');
            }
        }
    }
    while (out.items.len > 0 and out.items[out.items.len - 1] == '-') {
        _ = out.pop();
    }
    if (out.items.len == 0) {
        try out.appendSlice(allocator, "cp-app");
    }
    if (out.items.len > 63) {
        out.shrinkRetainingCapacity(63);
    }
    return try out.toOwnedSlice(allocator);
}

fn resolveAppName(allocator: std.mem.Allocator, opts: DeployOptions) ![]const u8 {
    if (opts.app_name) |explicit| {
        return try sanitizeAppSlug(allocator, explicit);
    }
    if (readFileIfExists(allocator, "cap.json", 1024 * 1024)) |content| {
        defer allocator.free(content);
        if (manifest.Manifest.parse(allocator, content)) |mf_val| {
            var mf = mf_val;
            defer mf.deinit(allocator);
            if (mf.name.len > 0) {
                return try sanitizeAppSlug(allocator, mf.name);
            }
        } else |_| {}
    }
    var cwd_buf: [std.fs.max_path_bytes]u8 = undefined;
    const cwd_len = std.Io.Dir.realPath(.cwd(), main_mod.global_io, &cwd_buf) catch 0;
    if (cwd_len > 0) {
        const base = std.Io.Dir.path.basename(cwd_buf[0..cwd_len]);
        if (base.len > 0) return try sanitizeAppSlug(allocator, base);
    }
    return try allocator.dupe(u8, "cp-app");
}

fn shouldExcludePath(rel: []const u8) bool {
    const excluded_prefixes = [_][]const u8{
        ".git/",
        ".cap/",
        "bin/",
        "temp/",
        "tmp/",
        "cap_modules/",
        "node_modules/",
        "target/",
        "zig-out/",
        ".zig-cache/",
    };
    for (excluded_prefixes) |p| {
        if (std.mem.startsWith(u8, rel, p)) return true;
    }
    const base = std.Io.Dir.path.basename(rel);
    if (std.mem.eql(u8, base, ".env") or
        std.mem.startsWith(u8, base, ".env.") or
        std.mem.eql(u8, base, ".DS_Store") or
        std.mem.endsWith(u8, base, ".tar.zst") or
        std.mem.endsWith(u8, base, ".pem") or
        std.mem.endsWith(u8, base, ".key"))
    {
        return true;
    }
    return false;
}

fn loadCapIgnorePatterns(allocator: std.mem.Allocator) std.ArrayList([]u8) {
    var list: std.ArrayList([]u8) = .empty;
    const content = readFileIfExists(allocator, ".capignore", 256 * 1024) orelse return list;
    defer allocator.free(content);
    var it = std.mem.splitScalar(u8, content, '\n');
    while (it.next()) |raw| {
        const line = std.mem.trim(u8, raw, " \t\r");
        if (line.len == 0 or line[0] == '#') continue;
        const dup = allocator.dupe(u8, line) catch continue;
        list.append(allocator, dup) catch {
            allocator.free(dup);
            continue;
        };
    }
    return list;
}

fn matchesIgnorePattern(rel: []const u8, patterns: []const []u8) bool {
    const base = std.Io.Dir.path.basename(rel);
    for (patterns) |pat| {
        if (std.mem.endsWith(u8, pat, "/")) {
            if (std.mem.startsWith(u8, rel, pat)) return true;
        } else if (std.mem.startsWith(u8, pat, "*.")) {
            if (std.mem.endsWith(u8, base, pat[1..])) return true;
        } else {
            if (std.mem.eql(u8, rel, pat) or std.mem.eql(u8, base, pat)) return true;
            if (std.mem.startsWith(u8, rel, pat) and rel.len > pat.len and rel[pat.len] == '/') return true;
        }
    }
    return false;
}

fn collectProjectFiles(allocator: std.mem.Allocator, rel_dir: []const u8, ignore_patterns: []const []u8, out: *std.ArrayList([]const u8)) !void {
    const io = main_mod.global_io;
    var dir = if (rel_dir.len == 0)
        try std.Io.Dir.openDir(.cwd(), io, ".", .{ .iterate = true })
    else
        try std.Io.Dir.openDir(.cwd(), io, rel_dir, .{ .iterate = true });
    defer dir.close(io);

    var it = dir.iterate();
    while (try it.next(io)) |entry| {
        const rel = if (rel_dir.len == 0)
            try allocator.dupe(u8, entry.name)
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ rel_dir, entry.name });

        if (entry.kind == .directory) {
            const with_slash = try std.fmt.allocPrint(allocator, "{s}/", .{rel});
            defer allocator.free(with_slash);
            if (shouldExcludePath(with_slash) or matchesIgnorePattern(with_slash, ignore_patterns) or std.mem.eql(u8, entry.name, ".git") or std.mem.eql(u8, entry.name, ".cap")) {
                allocator.free(rel);
                continue;
            }
            try collectProjectFiles(allocator, rel, ignore_patterns, out);
            allocator.free(rel);
        } else if (entry.kind == .file) {
            if (shouldExcludePath(rel) or matchesIgnorePattern(rel, ignore_patterns)) {
                allocator.free(rel);
                continue;
            }
            try out.append(allocator, rel);
        } else {
            allocator.free(rel);
        }
    }
}

fn strLessThan(_: void, a: []const u8, b: []const u8) bool {
    return std.mem.order(u8, a, b) == .lt;
}

fn scanForHardcodedSecrets(allocator: std.mem.Allocator, rel_paths: []const []const u8) ?[]const u8 {
    const markers = [_][]const u8{
        "CAPDUX_TOKEN=cap_",
        "CAPDUX_TOKEN=tok_",
        "-----BEGIN PRIVATE KEY-----",
        "-----BEGIN RSA PRIVATE KEY-----",
        "-----BEGIN EC PRIVATE KEY-----",
        "-----BEGIN OPENSSH PRIVATE KEY-----",
        "ghp_",
        "github_pat_",
        "sk-proj-",
        "sk-ant-",
    };
    for (rel_paths) |p| {
        if (!std.mem.endsWith(u8, p, ".cp") and !std.mem.endsWith(u8, p, ".json") and !std.mem.endsWith(u8, p, ".toml")) continue;
        const data = readFileIfExists(allocator, p, 2 * 1024 * 1024) orelse continue;
        defer allocator.free(data);
        for (markers) |m| {
            if (std.mem.indexOf(u8, data, m) != null) {
                return p;
            }
        }
        // Detect AWS access key IDs (AKIA + 16 uppercase alphanumeric chars)
        var pos: usize = 0;
        while (std.mem.indexOfPos(u8, data, pos, "AKIA")) |idx| {
            if (idx + 20 <= data.len) {
                var all_alnum = true;
                for (data[idx + 4 .. idx + 20]) |c| {
                    if (!((c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9'))) {
                        all_alnum = false;
                        break;
                    }
                }
                if (all_alnum) return p;
            }
            pos = idx + 4;
        }
    }
    return null;
}

fn resolveEntrypointCp(allocator: std.mem.Allocator) ?[]u8 {
    // Prefer whole-directory check on `src` when present so secondary modules are validated too
    if (std.Io.Dir.statFile(.cwd(), main_mod.global_io, "src", .{})) |st| {
        if (st.kind == .directory) return allocator.dupe(u8, "src") catch null;
    } else |_| {}
    if (readFileIfExists(allocator, "cap.json", 1024 * 1024)) |content| {
        defer allocator.free(content);
        if (manifest.Manifest.parse(allocator, content)) |mf_val| {
            var mf = mf_val;
            defer mf.deinit(allocator);
            const cand = mf.main orelse (if (mf.build_config) |bc| bc.entry else null);
            if (cand) |c| {
                if (fileExistsRel(c)) return allocator.dupe(u8, c) catch null;
            }
        } else |_| {}
    }
    const fallbacks = [_][]const u8{ "src/main.cp", "main.cp", "index.cp" };
    for (fallbacks) |fb| {
        if (fileExistsRel(fb)) return allocator.dupe(u8, fb) catch null;
    }
    return null;
}

const LocalCheckResult = struct {
    ok: bool,
    output: []const u8,
};

fn runLocalCpcCheck(allocator: std.mem.Allocator, entry_cp: []const u8) LocalCheckResult {
    const cpc_bin = "/data/dev/cp/cpc/target/release/cpc";
    const bin_to_use: []const u8 = if (std.Io.Dir.statFile(.cwd(), main_mod.global_io, cpc_bin, .{}) catch null != null)
        cpc_bin
    else
        "cpc";
    const argv = [_][]const u8{
        bin_to_use,
        "check",
        "--brief",
        entry_cp,
    };
    const res = runCommandCapture(allocator, &argv) catch {
        // If cpc binary is not installed in PATH, do not hard-block dry/deploy
        return .{ .ok = true, .output = allocator.alloc(u8, 0) catch &.{} };
    };
    if (res.ok) {
        allocator.free(res.stdout);
        allocator.free(res.stderr);
        return .{ .ok = true, .output = allocator.alloc(u8, 0) catch &.{} };
    }
    const combined = if (res.stderr.len > 0) res.stderr else res.stdout;
    const dup = allocator.dupe(u8, std.mem.trim(u8, combined, " \t\r\n")) catch (allocator.alloc(u8, 0) catch &.{});
    allocator.free(res.stdout);
    allocator.free(res.stderr);
    return .{ .ok = false, .output = dup };
}

fn emitJsonError(
    allocator: std.mem.Allocator,
    app_name: []const u8,
    failed_gate: []const u8,
    message: []const u8,
    fix_hint: []const u8,
) void {
    var out: std.Io.Writer.Allocating = .init(allocator);
    defer out.deinit();
    var obj = std.json.ObjectMap.empty;
    defer obj.deinit(allocator);
    obj.put(allocator, "ok", .{ .bool = false }) catch return;
    obj.put(allocator, "app", .{ .string = app_name }) catch return;
    obj.put(allocator, "failed_gate", .{ .string = failed_gate }) catch return;
    obj.put(allocator, "error", .{ .string = message }) catch return;
    obj.put(allocator, "fix_hint", .{ .string = fix_hint }) catch return;
    std.json.Stringify.value(std.json.Value{ .object = obj }, .{ .whitespace = .indent_2 }, &out.writer) catch return;
    out.writer.writeByte('\n') catch return;
    std.Io.File.stdout().writeStreamingAll(main_mod.global_io, out.written()) catch {};
}

const GitSyncResult = struct {
    ok: bool,
    is_git_repo: bool,
    auto_committed: bool,
    auto_pushed: bool,
    git_rev: []const u8,
    gitignore_updated: bool,
    env_untracked: bool = false,
    failed_gate: ?[]const u8 = null,
    error_msg: ?[]const u8 = null,
    fix_hint: ?[]const u8 = null,
};

fn runGitPreflightAndSync(allocator: std.mem.Allocator, opts: DeployOptions) !GitSyncResult {
    var result = GitSyncResult{
        .ok = true,
        .is_git_repo = false,
        .auto_committed = false,
        .auto_pushed = false,
        .git_rev = "",
        .gitignore_updated = ensureEnvLocalGitignored(allocator),
    };

    if (result.gitignore_updated and !opts.json_output) {
        std.debug.print("  🔒 Added '.env.local' to .gitignore to prevent API token leakage.\n", .{});
    }

    const inside = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-parse", "--is-inside-work-tree" }) catch {
        return result;
    };
    defer allocator.free(inside.stdout);
    defer allocator.free(inside.stderr);
    if (!inside.ok or !std.mem.startsWith(u8, std.mem.trim(u8, inside.stdout, " \t\r\n"), "true")) {
        return result;
    }
    result.is_git_repo = true;

    // 0. If .env.local is already tracked in git index, immediately untrack it to prevent token push leak!
    const tracked_env = runCommandCapture(allocator, &[_][]const u8{ "git", "ls-files", "--error-unmatch", ".env.local" }) catch null;
    if (tracked_env) |te| {
        defer allocator.free(te.stdout);
        defer allocator.free(te.stderr);
        if (te.ok) {
            const untrack = runCommandCapture(allocator, &[_][]const u8{ "git", "rm", "--cached", "--quiet", ".env.local" }) catch null;
            if (untrack) |ut| {
                defer allocator.free(ut.stdout);
                defer allocator.free(ut.stderr);
                if (ut.ok) {
                    result.env_untracked = true;
                    if (!opts.json_output) {
                        std.debug.print("  🔒 Untracked '.env.local' from git index (`git rm --cached .env.local`) to prevent token push leak.\n", .{});
                    }
                }
            }
        }
    }

    // In dry-run mode, do not block or auto-push; just record git rev.
    if (opts.mode == .dry_run) {
        const rev = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-parse", "--short", "HEAD" }) catch return result;
        defer allocator.free(rev.stderr);
        if (rev.ok) {
            result.git_rev = try allocator.dupe(u8, std.mem.trim(u8, rev.stdout, " \t\r\n"));
        }
        allocator.free(rev.stdout);
        return result;
    }

    // 1. Check git status --porcelain
    const st = try runCommandCapture(allocator, &[_][]const u8{ "git", "status", "--porcelain" });
    defer allocator.free(st.stdout);
    defer allocator.free(st.stderr);
    const dirty = std.mem.trim(u8, st.stdout, " \t\r\n").len > 0;

    if (dirty) {
        if (!opts.auto_yes) {
            result.ok = false;
            result.failed_gate = "git_clean";
            result.error_msg = "Working tree has uncommitted changes.";
            result.fix_hint = "Run `git add -A && git commit -m \"...\"` first, or re-run `cap deploy -y` for automatic commit + push.";
            return result;
        }
        if (!opts.json_output) {
            std.debug.print("  ⚡ -y/--yes enabled: auto-committing uncommitted changes...\n", .{});
        }
        const add_res = try runCommandCapture(allocator, &[_][]const u8{ "git", "add", "-A" });
        defer allocator.free(add_res.stdout);
        defer allocator.free(add_res.stderr);
        if (!add_res.ok) {
            result.ok = false;
            result.failed_gate = "git_add";
            result.error_msg = "Auto `git add -A` failed.";
            result.fix_hint = "Check repository permissions and run `git status`.";
            return result;
        }
        const commit_res = try runCommandCapture(allocator, &[_][]const u8{
            "git",
            "commit",
            "-m",
            "chore(deploy): auto-commit for cap deploy",
        });
        defer allocator.free(commit_res.stdout);
        defer allocator.free(commit_res.stderr);
        if (commit_res.ok) {
            result.auto_committed = true;
        }
    }

    // 2. Check if current branch has diverged from upstream or has unpushed commits
    const behind = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-list", "--count", "HEAD..@{u}" }) catch null;
    if (behind) |bh| {
        defer allocator.free(bh.stdout);
        defer allocator.free(bh.stderr);
        if (bh.ok) {
            const behind_count = std.fmt.parseInt(usize, std.mem.trim(u8, bh.stdout, " \t\r\n"), 10) catch 0;
            if (behind_count > 0) {
                result.ok = false;
                result.failed_gate = "git_diverged";
                result.error_msg = "Local branch is behind upstream remote.";
                result.fix_hint = "Run `git pull --rebase` to sync remote commits, then re-run `cap deploy`.";
                return result;
            }
        }
    }

    const ahead = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-list", "--count", "@{u}..HEAD" }) catch null;
    if (ahead) |ah| {
        defer allocator.free(ah.stdout);
        defer allocator.free(ah.stderr);
        if (ah.ok) {
            const count_str = std.mem.trim(u8, ah.stdout, " \t\r\n");
            const count = std.fmt.parseInt(usize, count_str, 10) catch 0;
            if (count > 0) {
                if (!opts.json_output) {
                    std.debug.print("  ↑ Found {d} unpushed commit(s); running `git push`...\n", .{count});
                }
                const push_res = try runCommandCapture(allocator, &[_][]const u8{ "git", "push" });
                defer allocator.free(push_res.stdout);
                defer allocator.free(push_res.stderr);
                if (!push_res.ok) {
                    result.ok = false;
                    if (std.mem.indexOf(u8, push_res.stderr, "non-fast-forward") != null or std.mem.indexOf(u8, push_res.stderr, "rejected") != null) {
                        result.failed_gate = "git_diverged";
                        result.error_msg = "Automatic `git push` rejected (remote has diverged commits).";
                        result.fix_hint = "Run `git pull --rebase` and re-run `cap deploy`.";
                    } else {
                        result.failed_gate = "git_push";
                        result.error_msg = "Automatic `git push` failed.";
                        result.fix_hint = "Verify git remote credentials and run `git push` manually before retrying `cap deploy`.";
                    }
                    return result;
                }
                result.auto_pushed = true;
            }
        } else {
            // No upstream tracking branch yet: if `origin` remote exists and HEAD is valid, push `-u origin <branch>`
            const remote_res = runCommandCapture(allocator, &[_][]const u8{ "git", "remote", "get-url", "origin" }) catch null;
            if (remote_res) |rr| {
                defer allocator.free(rr.stdout);
                defer allocator.free(rr.stderr);
                if (rr.ok and std.mem.trim(u8, rr.stdout, " \t\r\n").len > 0) {
                    const br_res = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-parse", "--abbrev-ref", "HEAD" }) catch null;
                    if (br_res) |br| {
                        defer allocator.free(br.stdout);
                        defer allocator.free(br.stderr);
                        const branch = std.mem.trim(u8, br.stdout, " \t\r\n");
                        if (br.ok and branch.len > 0 and !std.mem.eql(u8, branch, "HEAD")) {
                            if (!opts.json_output) {
                                std.debug.print("  ↑ No upstream set; running `git push -u origin {s}`...\n", .{branch});
                            }
                            const push_res = try runCommandCapture(allocator, &[_][]const u8{ "git", "push", "-u", "origin", branch });
                            defer allocator.free(push_res.stdout);
                            defer allocator.free(push_res.stderr);
                            if (!push_res.ok) {
                                result.ok = false;
                                result.failed_gate = "git_push";
                                result.error_msg = "Automatic initial `git push -u origin` failed.";
                                result.fix_hint = "Verify git remote credentials and run `git push -u origin <branch>` manually.";
                                return result;
                            }
                            result.auto_pushed = true;
                        }
                    }
                }
            }
        }
    }

    const rev = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-parse", "--short", "HEAD" }) catch return result;
    defer allocator.free(rev.stderr);
    if (rev.ok) {
        result.git_rev = try allocator.dupe(u8, std.mem.trim(u8, rev.stdout, " \t\r\n"));
    }
    allocator.free(rev.stdout);
    return result;
}

const HttpResponse = struct {
    status: u16,
    body: []u8,
};

fn httpRequest(
    allocator: std.mem.Allocator,
    method: std.http.Method,
    url: []const u8,
    token: []const u8,
    content_type: []const u8,
    payload: ?[]const u8,
    extra: []const std.http.Header,
) !HttpResponse {
    const max_attempts: usize = 3;
    var attempt: usize = 0;
    while (attempt < max_attempts) : (attempt += 1) {
        var client: std.http.Client = .{
            .allocator = allocator,
            .io = main_mod.global_io,
        };
        defer client.deinit();

        const auth_hdr = try std.fmt.allocPrint(allocator, "Bearer {s}", .{token});
        defer allocator.free(auth_hdr);

        var hdrs: std.ArrayList(std.http.Header) = .empty;
        defer hdrs.deinit(allocator);
        try hdrs.append(allocator, .{ .name = "authorization", .value = auth_hdr });
        if (content_type.len > 0) {
            try hdrs.append(allocator, .{ .name = "content-type", .value = content_type });
        }
        try hdrs.append(allocator, .{ .name = "accept", .value = "application/json" });
        try hdrs.append(allocator, .{ .name = "user-agent", .value = "cap-cli/1.0.0" });
        for (extra) |h| try hdrs.append(allocator, h);

        var resp_writer: std.Io.Writer.Allocating = .init(allocator);
        errdefer resp_writer.deinit();

        const res = client.fetch(.{
            .location = .{ .url = url },
            .method = method,
            .payload = payload,
            .extra_headers = hdrs.items,
            .response_writer = &resp_writer.writer,
        }) catch |err| {
            resp_writer.deinit();
            if (attempt + 1 < max_attempts) {
                std.Io.sleep(main_mod.global_io, std.Io.Duration.fromMilliseconds(@intCast(250 * (attempt + 1))), .awake) catch {};
                continue;
            }
            return err;
        };

        const status_u16: u16 = @backingInt(res.status);
        const body = try resp_writer.toOwnedSlice();
        if ((status_u16 == 429 or status_u16 == 502 or status_u16 == 503 or status_u16 == 504) and attempt + 1 < max_attempts) {
            allocator.free(body);
            std.Io.sleep(main_mod.global_io, std.Io.Duration.fromMilliseconds(@intCast(300 * (attempt + 1))), .awake) catch {};
            continue;
        }
        return .{
            .status = status_u16,
            .body = body,
        };
    }
    return error.HttpRequestFailed;
}

const EnsureRepoResult = struct {
    created: bool = false,
    git_url: ?[]u8 = null,
};

/// Step 12: Trigger Capdux server-side pre-warming of all frontend dependency bundles (`cap.bundle.json`)
/// from `capdux.org` into Capdux local edge cache before runtime traffic hits.
fn warmCapduxFrontendDeps(
    allocator: std.mem.Allocator,
    server: []const u8,
    token: []const u8,
    app_name: []const u8,
    dag_json: []const u8,
    json_mode: bool,
) bool {
    const url = std.fmt.allocPrint(allocator, "{s}/v1/internal/deps/warm", .{server}) catch return false;
    defer allocator.free(url);
    const body = std.fmt.allocPrint(
        allocator,
        "{{\"app\":\"{s}\",\"cap_dag\":{s}}}",
        .{ app_name, std.mem.trimEnd(u8, dag_json, "\r\n") },
    ) catch return false;
    defer allocator.free(body);

    const resp = httpRequest(allocator, .POST, url, token, "application/json", body, &.{}) catch return false;
    defer allocator.free(resp.body);
    if (resp.status >= 200 and resp.status < 300) {
        if (!json_mode) {
            std.debug.print("  🔥 Pre-warmed frontend DAG bundles on Capdux server for '{s}'\n", .{app_name});
        }
        return true;
    }
    return false;
}

/// Step 4.2: Ensure remote Capdux repository exists for `<app_name>` (auto-create if missing).
fn ensureRemoteRepo(allocator: std.mem.Allocator, server: []const u8, token: []const u8, app_name: []const u8, json_mode: bool) EnsureRepoResult {
    const url = std.fmt.allocPrint(allocator, "{s}/api/v1/repos/ensure", .{server}) catch return .{};
    defer allocator.free(url);
    const body = std.fmt.allocPrint(allocator, "{{\"name\":\"{s}\"}}", .{app_name}) catch return .{};
    defer allocator.free(body);

    const resp = httpRequest(allocator, .POST, url, token, "application/json", body, &.{}) catch return .{};
    defer allocator.free(resp.body);
    var res = EnsureRepoResult{};
    if (resp.status == 201) {
        res.created = true;
        if (!json_mode) {
            std.debug.print("  ✓ Auto-created Capdux cloud repository '{s}'\n", .{app_name});
        }
    }
    if (resp.status >= 200 and resp.status < 300 and resp.body.len > 0) {
        if (std.json.parseFromSlice(std.json.Value, allocator, resp.body, .{})) |parsed| {
            defer parsed.deinit();
            if (parsed.value == .object) {
                const url_val = parsed.value.object.get("git_url") orelse parsed.value.object.get("clone_url");
                if (url_val) |uv| {
                    if (uv == .string and uv.string.len > 0) {
                        res.git_url = allocator.dupe(u8, uv.string) catch null;
                    }
                }
            }
        } else |_| {}
    }
    return res;
}

fn maybeAttachOriginAndPush(allocator: std.mem.Allocator, git_url: []const u8, json_mode: bool) void {
    const has_origin = runCommandCapture(allocator, &[_][]const u8{ "git", "remote", "get-url", "origin" }) catch return;
    defer allocator.free(has_origin.stdout);
    defer allocator.free(has_origin.stderr);
    if (has_origin.ok and std.mem.trim(u8, has_origin.stdout, " \t\r\n").len > 0) return;

    const add_r = runCommandCapture(allocator, &[_][]const u8{ "git", "remote", "add", "origin", git_url }) catch return;
    defer allocator.free(add_r.stdout);
    defer allocator.free(add_r.stderr);
    if (!add_r.ok) return;
    if (!json_mode) {
        std.debug.print("  🔗 Linked git remote 'origin' -> {s}\n", .{git_url});
    }
    const br = runCommandCapture(allocator, &[_][]const u8{ "git", "rev-parse", "--abbrev-ref", "HEAD" }) catch return;
    defer allocator.free(br.stdout);
    defer allocator.free(br.stderr);
    const branch = std.mem.trim(u8, br.stdout, " \t\r\n");
    if (br.ok and branch.len > 0 and !std.mem.eql(u8, branch, "HEAD")) {
        const pr = runCommandCapture(allocator, &[_][]const u8{ "git", "push", "-u", "origin", branch }) catch return;
        defer allocator.free(pr.stdout);
        defer allocator.free(pr.stderr);
    }
}

fn handleGetQuery(
    allocator: std.mem.Allocator,
    opts: DeployOptions,
    app_name: []const u8,
    token: []const u8,
    endpoint_suffix: []const u8,
    label: []const u8,
) !void {
    const url = try std.fmt.allocPrint(allocator, "{s}/api/v1/apps/{s}/{s}", .{ opts.server, app_name, endpoint_suffix });
    defer allocator.free(url);

    const resp = httpRequest(allocator, .GET, url, token, "", null, &.{}) catch |err| {
        const msg = try std.fmt.allocPrint(allocator, "Failed to reach deploy server {s}: {s}", .{ url, @errorName(err) });
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "network_unreachable", msg, "Verify --server URL and network connectivity.");
        } else {
            std.debug.print("✗ Error: {s}\n", .{msg});
        }
        return error.DeployFailed;
    };
    defer allocator.free(resp.body);

    if (resp.status == 401) {
        const hint = "API token is invalid or expired. Generate a new token at https://capdux.com.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "auth_invalid_token", "HTTP 401 Unauthorized.", hint);
        } else {
            std.debug.print("✗ HTTP 401 Unauthorized: {s}\n", .{hint});
        }
        return error.DeployUnauthorized;
    }

    if (resp.status < 200 or resp.status >= 300) {
        if (opts.json_output and resp.body.len > 0 and resp.body[0] == '{') {
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
        } else if (opts.json_output) {
            const msg = try std.fmt.allocPrint(allocator, "Server returned HTTP {d}: {s}", .{ resp.status, resp.body });
            emitJsonError(allocator, app_name, "server_rejected", msg, "Check app name and server status.");
        } else {
            std.debug.print("✗ {s} failed (HTTP {d}): {s}\n", .{ label, resp.status, resp.body });
        }
        return error.DeployFailed;
    }

    if (opts.json_output) {
        std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
        if (resp.body.len == 0 or resp.body[resp.body.len - 1] != '\n') {
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
        }
    } else {
        std.debug.print("✓ {s} for '{s}':\n{s}\n", .{ label, app_name, resp.body });
    }
}

fn handleSimpleAction(
    allocator: std.mem.Allocator,
    opts: DeployOptions,
    app_name: []const u8,
    token: []const u8,
    endpoint_suffix: []const u8,
    payload: []const u8,
    action_label: []const u8,
    target_url: []const u8,
) !void {
    const url = try std.fmt.allocPrint(allocator, "{s}/api/v1/apps/{s}/{s}", .{ opts.server, app_name, endpoint_suffix });
    defer allocator.free(url);

    if (!opts.json_output) {
        std.debug.print("  ↑ {s} '{s}' via {s}...\n", .{ action_label, app_name, url });
    }

    const resp = httpRequest(allocator, .POST, url, token, "application/json", payload, &.{}) catch |err| {
        const msg = try std.fmt.allocPrint(allocator, "Failed to reach deploy server {s}: {s}", .{ url, @errorName(err) });
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "network_unreachable", msg, "Verify --server URL and network connectivity.");
        } else {
            std.debug.print("✗ Error: {s}\n", .{msg});
        }
        return error.DeployFailed;
    };
    defer allocator.free(resp.body);

    if (resp.status == 401) {
        const hint = "API token is invalid or expired. Generate a new token at https://capdux.com.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "auth_invalid_token", "HTTP 401 Unauthorized.", hint);
        } else {
            std.debug.print("✗ HTTP 401 Unauthorized: {s}\n", .{hint});
        }
        return error.DeployUnauthorized;
    }

    if (resp.status == 403) {
        const hint = "Production .app operations require a Token with 'deploy:prod' scope. Generate a prod token at https://capdux.com.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "auth_prod_permission", "HTTP 403 Forbidden: Token lacks deploy:prod permission.", hint);
        } else {
            std.debug.print("✗ HTTP 403 Forbidden: {s}\n", .{hint});
        }
        return error.DeployForbidden;
    }

    if (resp.status < 200 or resp.status >= 300) {
        if (opts.json_output) {
            if (resp.body.len > 0 and resp.body[0] == '{') {
                std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
                std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
            } else {
                const msg = try std.fmt.allocPrint(allocator, "Server returned HTTP {d}: {s}", .{ resp.status, resp.body });
                emitJsonError(allocator, app_name, "server_rejected", msg, "Inspect server response and retry.");
            }
        } else {
            std.debug.print("✗ {s} failed (HTTP {d}): {s}\n", .{ action_label, resp.status, resp.body });
        }
        return error.DeployFailed;
    }

    if (opts.json_output) {
        if (resp.body.len > 0 and resp.body[0] == '{') {
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
        } else {
            const out_json = try std.fmt.allocPrint(
                allocator,
                "{{\n  \"ok\": true,\n  \"action\": \"{s}\",\n  \"app\": \"{s}\",\n  \"url\": \"{s}\",\n  \"http_status\": {d}\n}}\n",
                .{ endpoint_suffix, app_name, target_url, resp.status },
            );
            defer allocator.free(out_json);
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, out_json) catch {};
        }
    } else {
        std.debug.print("✓ {s} succeeded! Live at: {s}\n", .{ action_label, target_url });
    }
}

pub fn handleDeploy(allocator: std.mem.Allocator, args: []const []const u8) !void {
    const opts = parseArgs(args) catch |err| {
        if (err == error.MissingNameValue or err == error.MissingServerValue or err == error.MissingTokenValue) {
            std.debug.print("Error: Missing argument value ({s}). Run `cap deploy --help`.\n", .{@errorName(err)});
        }
        return err;
    };

    if (opts.show_help) {
        printUsage();
        return;
    }

    const app_name = try resolveAppName(allocator, opts);
    defer allocator.free(app_name);

    if (!isValidAppSlug(app_name)) {
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "invalid_app_name", "App name must be a valid DNS slug ([a-z0-9-]).", "Pass `-n <valid-slug>` or update \"name\" in cap.json.");
        } else {
            std.debug.print("✗ Invalid app name '{s}'. Must match [a-z0-9][a-z0-9-]*.\n", .{app_name});
        }
        return error.InvalidAppName;
    }

    // Resolve token (required for non-dry modes)
    const tok_info = resolveToken(allocator, opts);
    if (opts.mode != .dry_run and tok_info.value == null) {
        const msg = "Capdux API token not found (.env.local -> CAPDUX_TOKEN -> ~/.cap/cloud.json).";
        const hint = "1) Register at https://capdux.com  2) Generate API token  3) Add `CAPDUX_TOKEN=<tok>` to .env.local or pass `-t <tok>`.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "missing_token", msg, hint);
        } else {
            std.debug.print("✗ {s}\n  {s}\n", .{ msg, hint });
        }
        return error.MissingDeployToken;
    }

    // Handle direct remote-only actions (-a/--app promote, -b/--back rollback)
    if (opts.mode == .promote_app) {
        const live_url = try std.fmt.allocPrint(allocator, "https://{s}.capdux.app", .{app_name});
        defer allocator.free(live_url);
        try handleSimpleAction(allocator, opts, app_name, tok_info.value.?, "promote", "{\"target\":\"app\"}", "Promote to .app", live_url);
        return;
    }
    if (opts.mode == .rollback) {
        const live_url = try std.fmt.allocPrint(allocator, "https://{s}.capdux.app", .{app_name});
        defer allocator.free(live_url);
        const payload = if (opts.rollback_version) |ver|
            try std.fmt.allocPrint(allocator, "{{\"version\":\"{s}\"}}", .{ver})
        else
            try allocator.dupe(u8, "{}");
        defer allocator.free(payload);
        try handleSimpleAction(allocator, opts, app_name, tok_info.value.?, "rollback", payload, "Rollback .app", live_url);
        return;
    }
    if (opts.mode == .status) {
        try handleGetQuery(allocator, opts, app_name, tok_info.value.?, "status", "Deployment status");
        return;
    }
    if (opts.mode == .logs) {
        try handleGetQuery(allocator, opts, app_name, tok_info.value.?, "logs", "BEAM runtime logs");
        return;
    }
    if (opts.mode == .history) {
        try handleGetQuery(allocator, opts, app_name, tok_info.value.?, "deployments", "Deployment history");
        return;
    }

    // Step 4: Git preflight + .env.local leak guard + auto-push / -y auto-commit
    const git_res = try runGitPreflightAndSync(allocator, opts);
    if (!git_res.ok) {
        if (opts.json_output) {
            emitJsonError(
                allocator,
                app_name,
                git_res.failed_gate orelse "git_preflight",
                git_res.error_msg orelse "Git preflight failed.",
                git_res.fix_hint orelse "Clean working tree and push before deploying.",
            );
        } else {
            std.debug.print("✗ Git preflight blocked [{s}]: {s}\n  Hint: {s}\n", .{
                git_res.failed_gate orelse "git",
                git_res.error_msg orelse "",
                git_res.fix_hint orelse "",
            });
        }
        return error.GitPreflightFailed;
    }

    // Local redline preflight: verify manifest or CP entrypoint exists
    const has_entry = fileExistsRel("cap.json") or fileExistsRel("main.cp") or fileExistsRel("src/main.cp") or fileExistsRel("index.cp");
    if (!has_entry) {
        const msg = "No CP project entry found (expected cap.json, main.cp, src/main.cp, or index.cp).";
        const hint = "Run `cap init` or execute `cap deploy` from the root of a CP project.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "missing_entrypoint", msg, hint);
        } else {
            std.debug.print("✗ {s}\n  Hint: {s}\n", .{ msg, hint });
        }
        return error.MissingEntrypoint;
    }

    // Fast local cpc check gate before packing/uploading (unless --no-check)
    if (!opts.skip_local_check) {
        if (resolveEntrypointCp(allocator)) |entry_cp| {
            defer allocator.free(entry_cp);
            const chk = runLocalCpcCheck(allocator, entry_cp);
            defer if (chk.output.len > 0) allocator.free(chk.output);
            if (!chk.ok) {
                const msg = try std.fmt.allocPrint(allocator, "Local `cpc check {s}` failed:\n{s}", .{ entry_cp, chk.output });
                const hint = "Fix the CP compile errors above (or run `cap check` / `cap fix`) before deploying. Pass `--no-check` to bypass.";
                if (opts.json_output) {
                    emitJsonError(allocator, app_name, "local_cpc_check", msg, hint);
                } else {
                    std.debug.print("✗ {s}\n  Hint: {s}\n", .{ msg, hint });
                }
                return error.LocalCheckFailed;
            }
        }
    }

    // Collect project files deterministically (respecting .capignore)
    var ignore_patterns = loadCapIgnorePatterns(allocator);
    defer {
        for (ignore_patterns.items) |p| allocator.free(p);
        ignore_patterns.deinit(allocator);
    }
    var files: std.ArrayList([]const u8) = .empty;
    defer {
        for (files.items) |f| allocator.free(f);
        files.deinit(allocator);
    }
    try collectProjectFiles(allocator, "", ignore_patterns.items, &files);
    std.mem.sort([]const u8, files.items, {}, strLessThan);

    if (files.items.len == 0) {
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "empty_project", "No deployable files found after exclusions.", "Ensure project contains .cp source files.");
        } else {
            std.debug.print("✗ No deployable files found in current directory.\n", .{});
        }
        return error.EmptyProject;
    }

    // Redline secret scan
    if (scanForHardcodedSecrets(allocator, files.items)) |bad_file| {
        const msg = try std.fmt.allocPrint(allocator, "Potential hardcoded secret detected in '{s}'.", .{bad_file});
        const hint = "Move credentials into .env.local (ignored by .gitignore) instead of committing them in source files.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "secret_redline", msg, hint);
        } else {
            std.debug.print("✗ Redline security check failed: {s}\n  Hint: {s}\n", .{ msg, hint });
        }
        return error.SecretRedlineFailed;
    }

    // Pack deterministic .tar.zst into .cap/deploy/<app>.tar.zst
    std.Io.Dir.createDirPath(.cwd(), main_mod.global_io, ".cap/deploy") catch {};
    const out_path = try std.fmt.allocPrint(allocator, ".cap/deploy/{s}.tar.zst", .{app_name});
    defer allocator.free(out_path);

    var pack_res = try archive.packDirToTarZst(allocator, ".", files.items, out_path);
    defer pack_res.deinit(allocator);

    if (pack_res.compressed_size > MAX_ARCHIVE_BYTES) {
        const msg = try std.fmt.allocPrint(allocator, "Archive size ({d} bytes) exceeds 50 MiB limit.", .{pack_res.compressed_size});
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "archive_size_limit", msg, "Remove large binary assets or add them to .gitignore.");
        } else {
            std.debug.print("✗ {s}\n", .{msg});
        }
        return error.ArchiveTooLarge;
    }

    // -d / --dry mode: print local preflight + file list & size without uploading
    if (opts.mode == .dry_run) {
        if (opts.json_output) {
            var out: std.Io.Writer.Allocating = .init(allocator);
            defer out.deinit();
            var root = std.json.ObjectMap.empty;
            defer root.deinit(allocator);
            try root.put(allocator, "ok", .{ .bool = true });
            try root.put(allocator, "mode", .{ .string = "dry" });
            try root.put(allocator, "app", .{ .string = app_name });
            try root.put(allocator, "archive_path", .{ .string = out_path });
            try root.put(allocator, "sha256", .{ .string = pack_res.sha256 });
            try root.put(allocator, "file_count", .{ .integer = @intCast(pack_res.file_count) });
            try root.put(allocator, "raw_bytes", .{ .integer = @intCast(pack_res.raw_size) });
            try root.put(allocator, "compressed_bytes", .{ .integer = @intCast(pack_res.compressed_size) });
            try root.put(allocator, "token_source", .{ .string = tok_info.source.label() });
            try root.put(allocator, "gitignore_updated", .{ .bool = git_res.gitignore_updated });
            try root.put(allocator, "env_untracked", .{ .bool = git_res.env_untracked });
            var file_arr = std.json.Array.init(allocator);
            defer file_arr.deinit();
            for (files.items) |f| try file_arr.append(.{ .string = f });
            try root.put(allocator, "files", .{ .array = file_arr });
            try std.json.Stringify.value(std.json.Value{ .object = root }, .{ .whitespace = .indent_2 }, &out.writer);
            try out.writer.writeByte('\n');
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, out.written()) catch {};
        } else {
            std.debug.print("✓ [DRY RUN] Local redline preflight passed for '{s}'\n", .{app_name});
            std.debug.print("  Archive : {s}\n", .{out_path});
            std.debug.print("  SHA-256 : {s}\n", .{pack_res.sha256});
            std.debug.print("  Files   : {d} | Raw: {d} B | Zstd: {d} B\n", .{
                pack_res.file_count,
                pack_res.raw_size,
                pack_res.compressed_size,
            });
            for (files.items) |f| {
                std.debug.print("    - {s}\n", .{f});
            }
        }
        return;
    }

    // Step 4.2: Auto-create Capdux cloud repository if missing & wire origin remote if absent
    const token = tok_info.value.?;
    const repo_res = ensureRemoteRepo(allocator, opts.server, token, app_name, opts.json_output);
    const repo_created = repo_res.created;
    defer if (repo_res.git_url) |gu| allocator.free(gu);
    if (git_res.is_git_repo) {
        if (repo_res.git_url) |gu| {
            maybeAttachOriginAndPush(allocator, gu, opts.json_output);
        }
    }

    // Read packed .tar.zst and upload to Capdux Cloud 9-gate pipeline
    const archive_bytes = readFileIfExists(allocator, out_path, MAX_ARCHIVE_BYTES + 1024) orelse return error.ArchiveReadFailed;
    defer allocator.free(archive_bytes);

    const target_tier: []const u8 = if (opts.mode == .prod_direct) "prod" else "run";
    const expected_live_url = if (opts.mode == .prod_direct)
        try std.fmt.allocPrint(allocator, "https://{s}.capdux.app", .{app_name})
    else
        try std.fmt.allocPrint(allocator, "https://{s}.capdux.run", .{app_name});
    defer allocator.free(expected_live_url);

    const deploy_url = try std.fmt.allocPrint(allocator, "{s}/api/v1/deploy", .{opts.server});
    defer allocator.free(deploy_url);

    if (!opts.json_output) {
        std.debug.print("  ↑ Deploying '{s}' ({d} files, {d} B .tar.zst, target={s}, token={s}) -> {s}\n", .{
            app_name,
            pack_res.file_count,
            pack_res.compressed_size,
            target_tier,
            tok_info.source.label(),
            deploy_url,
        });
    }

    // Detect or generate frontend `cap.dag.json` for Capdux server-side bundle pre-warming (Step 12)
    var frontend_dag_json: ?[]u8 = readFileIfExists(allocator, "cap.dag.json", 4 * 1024 * 1024);
    defer if (frontend_dag_json) |d| allocator.free(d);
    if (frontend_dag_json == null and fileExistsRel("package.json")) {
        if (dep_tree.parsePackageJsonInDir(allocator, ".") catch null) |pi_val| {
            var pi = pi_val;
            defer pi.deinit(allocator);
            var udeps = std.StringHashMap([]const u8).init(allocator);
            defer udeps.deinit();
            var pit = pi.deps.iterator();
            while (pit.next()) |e| udeps.put(e.key_ptr.*, e.value_ptr.*) catch {};
            if (dep_tree.generateDepTreeJson(allocator, ".", pi.name, pi.version, &udeps, &pi.peer_deps) catch null) |dt_val| {
                var dt = dt_val;
                frontend_dag_json = allocator.dupe(u8, dt.flat_dag_json) catch null;
                dt.deinit(allocator);
            }
        }
    }

    const extra_hdrs = [_]std.http.Header{
        .{ .name = "x-cap-app", .value = app_name },
        .{ .name = "x-cap-target", .value = target_tier },
        .{ .name = "x-cap-sha256", .value = pack_res.sha256 },
        .{ .name = "x-cap-git-rev", .value = if (git_res.git_rev.len > 0) git_res.git_rev else "none" },
        .{ .name = "x-cap-frontend-dag", .value = if (frontend_dag_json != null) "present" else "none" },
    };

    const resp = httpRequest(allocator, .POST, deploy_url, token, "application/zstd", archive_bytes, &extra_hdrs) catch |err| {
        const msg = try std.fmt.allocPrint(allocator, "Upload failed to {s}: {s}", .{ deploy_url, @errorName(err) });
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "network_unreachable", msg, "Verify --server URL and network connectivity.");
        } else {
            std.debug.print("✗ {s}\n", .{msg});
        }
        return error.DeployFailed;
    };
    defer allocator.free(resp.body);

    if (resp.status == 401) {
        const hint = "API token is invalid or expired. Generate a new token at https://capdux.com.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "auth_invalid_token", "HTTP 401 Unauthorized.", hint);
        } else {
            std.debug.print("✗ HTTP 401 Unauthorized: {s}\n", .{hint});
        }
        return error.DeployUnauthorized;
    }

    if (resp.status == 403) {
        const hint = "Direct production deploy (-p/--prod) requires a Token with 'deploy:prod' scope. Use default `cap deploy` for .run preview or create a prod token at https://capdux.com.";
        if (opts.json_output) {
            emitJsonError(allocator, app_name, "auth_prod_permission", "HTTP 403 Forbidden: Default AI token cannot deploy directly to .app.", hint);
        } else {
            std.debug.print("✗ HTTP 403 Forbidden: {s}\n", .{hint});
        }
        return error.DeployForbidden;
    }

    if (resp.status < 200 or resp.status >= 300) {
        if (opts.json_output) {
            if (resp.body.len > 0 and resp.body[0] == '{') {
                std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
                std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
            } else {
                const msg = try std.fmt.allocPrint(allocator, "Deploy rejected with HTTP {d}: {s}", .{ resp.status, resp.body });
                emitJsonError(allocator, app_name, "cloud_gate_failed", msg, "Inspect failed gate output and fix before re-running `cap deploy`.");
            }
        } else {
            std.debug.print("✗ Deploy failed (HTTP {d}): {s}\n", .{ resp.status, resp.body });
        }
        return error.DeployFailed;
    }

    // Trigger Capdux server-side pre-warming of frontend `cap.bundle.json` cache (Step 12)
    if (frontend_dag_json) |dag_j| {
        _ = warmCapduxFrontendDeps(allocator, opts.server, token, app_name, dag_j, opts.json_output);
    }

    if (opts.json_output) {
        if (resp.body.len > 0 and resp.body[0] == '{') {
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
        } else {
            const out_json = try std.fmt.allocPrint(
                allocator,
                "{{\n  \"ok\": true,\n  \"app\": \"{s}\",\n  \"target\": \"{s}\",\n  \"url\": \"{s}\",\n  \"sha256\": \"{s}\",\n  \"file_count\": {d},\n  \"compressed_bytes\": {d},\n  \"repo_created\": {s},\n  \"http_status\": {d}\n}}\n",
                .{
                    app_name,
                    target_tier,
                    expected_live_url,
                    pack_res.sha256,
                    pack_res.file_count,
                    pack_res.compressed_size,
                    if (repo_created) "true" else "false",
                    resp.status,
                },
            );
            defer allocator.free(out_json);
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, out_json) catch {};
        }
    } else {
        std.debug.print("✓ Deployed '{s}' ({d} B .tar.zst) -> {s}\n", .{
            app_name,
            pack_res.compressed_size,
            expected_live_url,
        });
    }
}

fn maskToken(allocator: std.mem.Allocator, tok: []const u8) ![]u8 {
    if (tok.len <= 8) return try allocator.dupe(u8, "****");
    return try std.fmt.allocPrint(allocator, "{s}****{s}", .{ tok[0..4], tok[tok.len - 4 ..] });
}

fn getCloudJsonPath(allocator: std.mem.Allocator) ?[]u8 {
    const home = main_mod.global_env.get("HOME") orelse main_mod.global_env.get("USERPROFILE") orelse return null;
    return std.Io.Dir.path.join(allocator, &[_][]const u8{ home, ".cap", "cloud.json" }) catch null;
}

fn writeEnvLocalToken(allocator: std.mem.Allocator, token: []const u8) !void {
    const existing = readFileIfExists(allocator, ".env.local", 1024 * 1024);
    defer if (existing) |e| allocator.free(e);

    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(allocator);
    var replaced = false;
    if (existing) |content| {
        var it = std.mem.splitScalar(u8, content, '\n');
        var first = true;
        while (it.next()) |raw| {
            const trimmed = std.mem.trim(u8, raw, " \t\r");
            if (std.mem.startsWith(u8, trimmed, "CAPDUX_TOKEN=") or std.mem.startsWith(u8, trimmed, "export CAPDUX_TOKEN=")) {
                if (!replaced) {
                    if (!first) try out.append(allocator, '\n');
                    try out.appendSlice(allocator, "CAPDUX_TOKEN=");
                    try out.appendSlice(allocator, token);
                    replaced = true;
                    first = false;
                }
                continue;
            }
            if (trimmed.len == 0 and first) continue;
            if (!first) try out.append(allocator, '\n');
            try out.appendSlice(allocator, raw);
            first = false;
        }
    }
    if (!replaced) {
        if (out.items.len > 0 and out.items[out.items.len - 1] != '\n') {
            try out.append(allocator, '\n');
        }
        try out.appendSlice(allocator, "CAPDUX_TOKEN=");
        try out.appendSlice(allocator, token);
    }
    if (out.items.len == 0 or out.items[out.items.len - 1] != '\n') {
        try out.append(allocator, '\n');
    }
    const io = main_mod.global_io;
    const f = try std.Io.Dir.createFile(.cwd(), io, ".env.local", .{ .truncate = true });
    defer f.close(io);
    try f.writeStreamingAll(io, out.items);
}

pub fn handleLogin(allocator: std.mem.Allocator, args: []const []const u8) !void {
    var token_opt: ?[]const u8 = null;
    var server: []const u8 = DEFAULT_DEPLOY_SERVER;
    if (main_mod.global_env.get("CAPDUX_SERVER")) |srv| {
        if (srv.len > 0) server = srv;
    }
    var local_mode = false;
    var json_mode = false;
    var no_verify = false;

    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            const msg =
                \\Usage: cap login [options] [<token>]
                \\
                \\Configure Capdux Cloud API token globally (~/.cap/cloud.json) or locally (./.env.local).
                \\
                \\Options:
                \\  -t, --token <tok>     API token from https://capdux.com
                \\  -s, --server <url>    Capdux Cloud server (default: https://console.capdux.app)
                \\  --local               Save to project ./.env.local (auto-adds to .gitignore)
                \\  --no-verify           Skip online /api/v1/auth/whoami token verification
                \\  -j, --json            Output structured JSON
                \\  -h, --help            Show this help message
                \\
            ;
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, msg) catch {};
            return;
        } else if (std.mem.eql(u8, arg, "--local")) {
            local_mode = true;
        } else if (std.mem.eql(u8, arg, "--no-verify")) {
            no_verify = true;
        } else if (std.mem.eql(u8, arg, "-j") or std.mem.eql(u8, arg, "--json")) {
            json_mode = true;
        } else if (std.mem.eql(u8, arg, "-t") or std.mem.eql(u8, arg, "--token")) {
            if (i + 1 >= args.len) return error.MissingTokenValue;
            i += 1;
            token_opt = args[i];
        } else if (std.mem.startsWith(u8, arg, "--token=")) {
            token_opt = arg["--token=".len..];
        } else if (std.mem.eql(u8, arg, "-s") or std.mem.eql(u8, arg, "--server")) {
            if (i + 1 >= args.len) return error.MissingServerValue;
            i += 1;
            server = args[i];
        } else if (std.mem.startsWith(u8, arg, "--server=")) {
            server = arg["--server=".len..];
        } else if (!std.mem.startsWith(u8, arg, "-") and token_opt == null) {
            token_opt = arg;
        }
    }
    while (server.len > 1 and server[server.len - 1] == '/') {
        server = server[0 .. server.len - 1];
    }

    if (token_opt == null) {
        if (main_mod.global_env.get("CAPDUX_TOKEN")) |env_tok| {
            if (env_tok.len > 0) token_opt = env_tok;
        }
    }
    const token = token_opt orelse {
        const msg = "Missing API token. Pass `cap login --token <tok>` (or set CAPDUX_TOKEN).";
        const hint = "Register at https://capdux.com and generate an API token, then run `cap login -t <tok>`.";
        if (json_mode) {
            emitJsonError(allocator, "auth", "missing_token", msg, hint);
        } else {
            std.debug.print("✗ {s}\n  {s}\n", .{ msg, hint });
        }
        return error.MissingDeployToken;
    };

    var verified = false;
    if (!no_verify) {
        const whoami_url = try std.fmt.allocPrint(allocator, "{s}/api/v1/auth/whoami", .{server});
        defer allocator.free(whoami_url);
        const resp = httpRequest(allocator, .GET, whoami_url, token, "", null, &.{}) catch null;
        if (resp) |r| {
            defer allocator.free(r.body);
            if (r.status == 401 or r.status == 403) {
                const msg = "Token rejected by server (HTTP 401/403).";
                const hint = "Verify your API token at https://capdux.com or pass `--no-verify` for offline setup.";
                if (json_mode) {
                    emitJsonError(allocator, "auth", "auth_invalid_token", msg, hint);
                } else {
                    std.debug.print("✗ {s}\n  {s}\n", .{ msg, hint });
                }
                return error.InvalidToken;
            }
            if (r.status >= 200 and r.status < 300) verified = true;
        }
    }

    const masked = try maskToken(allocator, token);
    defer allocator.free(masked);

    if (local_mode) {
        try writeEnvLocalToken(allocator, token);
        const gi_updated = ensureEnvLocalGitignored(allocator);
        // Untrack .env.local if already tracked
        if (runCommandCapture(allocator, &[_][]const u8{ "git", "ls-files", "--error-unmatch", ".env.local" })) |te| {
            defer allocator.free(te.stdout);
            defer allocator.free(te.stderr);
            if (te.ok) {
                if (runCommandCapture(allocator, &[_][]const u8{ "git", "rm", "--cached", "--quiet", ".env.local" })) |ut| {
                    allocator.free(ut.stdout);
                    allocator.free(ut.stderr);
                } else |_| {}
            }
        } else |_| {}

        if (json_mode) {
            const j = try std.fmt.allocPrint(
                allocator,
                "{{\n  \"ok\": true,\n  \"scope\": \"local\",\n  \"path\": \".env.local\",\n  \"token\": \"{s}\",\n  \"verified\": {s},\n  \"gitignore_updated\": {s}\n}}\n",
                .{ masked, if (verified) "true" else "false", if (gi_updated) "true" else "false" },
            );
            defer allocator.free(j);
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, j) catch {};
        } else {
            std.debug.print("✓ Saved Capdux token ({s}) to ./.env.local (gitignore protected)\n", .{masked});
        }
        return;
    }

    const cloud_path = getCloudJsonPath(allocator) orelse return error.HomeNotFound;
    defer allocator.free(cloud_path);
    if (std.Io.Dir.path.dirname(cloud_path)) |dir_p| {
        std.Io.Dir.createDirPath(.cwd(), main_mod.global_io, dir_p) catch {};
    }
    const payload = try std.fmt.allocPrint(
        allocator,
        "{{\n  \"token\": \"{s}\",\n  \"server\": \"{s}\"\n}}\n",
        .{ token, server },
    );
    defer allocator.free(payload);

    const io = main_mod.global_io;
    const f = try std.Io.Dir.createFileAbsolute(io, cloud_path, .{ .truncate = true });
    defer f.close(io);
    try f.writeStreamingAll(io, payload);
    if (builtin.os.tag != .windows) {
        if (runCommandCapture(allocator, &[_][]const u8{ "chmod", "600", cloud_path })) |ch| {
            allocator.free(ch.stdout);
            allocator.free(ch.stderr);
        } else |_| {}
    }

    if (json_mode) {
        const j = try std.fmt.allocPrint(
            allocator,
            "{{\n  \"ok\": true,\n  \"scope\": \"global\",\n  \"path\": \"{s}\",\n  \"server\": \"{s}\",\n  \"token\": \"{s}\",\n  \"verified\": {s}\n}}\n",
            .{ cloud_path, server, masked, if (verified) "true" else "false" },
        );
        defer allocator.free(j);
        std.Io.File.stdout().writeStreamingAll(main_mod.global_io, j) catch {};
    } else {
        std.debug.print("✓ Saved Capdux token ({s}) to {s} (mode 0600)\n", .{ masked, cloud_path });
    }
}

pub fn handleLogout(allocator: std.mem.Allocator, args: []const []const u8) !void {
    var local_mode = false;
    var json_mode = false;
    for (args) |arg| {
        if (std.mem.eql(u8, arg, "--local")) {
            local_mode = true;
        } else if (std.mem.eql(u8, arg, "-j") or std.mem.eql(u8, arg, "--json")) {
            json_mode = true;
        } else if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            const msg = "Usage: cap logout [--local] [--json]\nRemove stored Capdux Cloud token from ~/.cap/cloud.json (or ./.env.local with --local).\n";
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, msg) catch {};
            return;
        }
    }

    var removed = false;
    if (local_mode) {
        if (readFileIfExists(allocator, ".env.local", 1024 * 1024)) |content| {
            defer allocator.free(content);
            var out: std.ArrayList(u8) = .empty;
            defer out.deinit(allocator);
            var it = std.mem.splitScalar(u8, content, '\n');
            while (it.next()) |raw| {
                const trimmed = std.mem.trim(u8, raw, " \t\r");
                if (std.mem.startsWith(u8, trimmed, "CAPDUX_TOKEN=") or std.mem.startsWith(u8, trimmed, "export CAPDUX_TOKEN=")) {
                    removed = true;
                    continue;
                }
                if (trimmed.len == 0) continue;
                try out.appendSlice(allocator, raw);
                try out.append(allocator, '\n');
            }
            if (out.items.len == 0) {
                std.Io.Dir.deleteFile(.cwd(), main_mod.global_io, ".env.local") catch {};
            } else {
                const f = try std.Io.Dir.createFile(.cwd(), main_mod.global_io, ".env.local", .{ .truncate = true });
                defer f.close(main_mod.global_io);
                try f.writeStreamingAll(main_mod.global_io, out.items);
            }
        }
    } else if (getCloudJsonPath(allocator)) |cloud_path| {
        defer allocator.free(cloud_path);
        std.Io.Dir.deleteFileAbsolute(main_mod.global_io, cloud_path) catch {};
        removed = true;
    }

    if (json_mode) {
        const j = try std.fmt.allocPrint(
            allocator,
            "{{\n  \"ok\": true,\n  \"scope\": \"{s}\",\n  \"removed\": {s}\n}}\n",
            .{ if (local_mode) "local" else "global", if (removed) "true" else "false" },
        );
        defer allocator.free(j);
        std.Io.File.stdout().writeStreamingAll(main_mod.global_io, j) catch {};
    } else {
        std.debug.print("✓ Logged out ({s}).\n", .{if (local_mode) ".env.local" else "~/.cap/cloud.json"});
    }
}

pub fn handleWhoami(allocator: std.mem.Allocator, args: []const []const u8) !void {
    var opts = DeployOptions{};
    var offline = false;
    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            const msg = "Usage: cap whoami [-s <url>] [-t <tok>] [--offline] [-j|--json]\nShow active Capdux Cloud token source and account identity.\n";
            std.Io.File.stdout().writeStreamingAll(main_mod.global_io, msg) catch {};
            return;
        } else if (std.mem.eql(u8, arg, "-j") or std.mem.eql(u8, arg, "--json")) {
            opts.json_output = true;
        } else if (std.mem.eql(u8, arg, "--offline")) {
            offline = true;
        } else if (std.mem.eql(u8, arg, "-s") or std.mem.eql(u8, arg, "--server")) {
            if (i + 1 >= args.len) return error.MissingServerValue;
            i += 1;
            opts.server = args[i];
        } else if (std.mem.eql(u8, arg, "-t") or std.mem.eql(u8, arg, "--token")) {
            if (i + 1 >= args.len) return error.MissingTokenValue;
            i += 1;
            opts.token_cli = args[i];
        }
    }
    while (opts.server.len > 1 and opts.server[opts.server.len - 1] == '/') {
        opts.server = opts.server[0 .. opts.server.len - 1];
    }

    const tok = resolveToken(allocator, opts);
    if (tok.value == null) {
        const msg = "Not logged in (no token in .env.local, CAPDUX_TOKEN, or ~/.cap/cloud.json).";
        const hint = "Run `cap login -t <your-token>` to authenticate.";
        if (opts.json_output) {
            emitJsonError(allocator, "auth", "missing_token", msg, hint);
        } else {
            std.debug.print("✗ {s}\n  {s}\n", .{ msg, hint });
        }
        return error.MissingDeployToken;
    }

    const masked = try maskToken(allocator, tok.value.?);
    defer allocator.free(masked);

    if (!offline) {
        const url = try std.fmt.allocPrint(allocator, "{s}/api/v1/auth/whoami", .{opts.server});
        defer allocator.free(url);
        if (httpRequest(allocator, .GET, url, tok.value.?, "", null, &.{})) |resp| {
            defer allocator.free(resp.body);
            if (resp.status == 401 or resp.status == 403) {
                if (opts.json_output) {
                    emitJsonError(allocator, "auth", "auth_invalid_token", "Token rejected by server.", "Run `cap login -t <new-token>`.");
                } else {
                    std.debug.print("✗ Token ({s} from {s}) is invalid or expired.\n", .{ masked, tok.source.label() });
                }
                return error.DeployUnauthorized;
            }
            if (resp.status >= 200 and resp.status < 300) {
                if (opts.json_output) {
                    std.Io.File.stdout().writeStreamingAll(main_mod.global_io, resp.body) catch {};
                    if (resp.body.len == 0 or resp.body[resp.body.len - 1] != '\n') {
                        std.Io.File.stdout().writeStreamingAll(main_mod.global_io, "\n") catch {};
                    }
                } else {
                    std.debug.print("✓ Authenticated (source={s}, token={s}):\n{s}\n", .{ tok.source.label(), masked, resp.body });
                }
                return;
            }
        } else |_| {}
    }

    if (opts.json_output) {
        const j = try std.fmt.allocPrint(
            allocator,
            "{{\n  \"ok\": true,\n  \"token_source\": \"{s}\",\n  \"token\": \"{s}\",\n  \"offline\": true\n}}\n",
            .{ tok.source.label(), masked },
        );
        defer allocator.free(j);
        std.Io.File.stdout().writeStreamingAll(main_mod.global_io, j) catch {};
    } else {
        std.debug.print("✓ Active token: {s} (source: {s})\n", .{ masked, tok.source.label() });
    }
}
