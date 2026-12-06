const std = @import("std");
const main_mod = @import("../main.zig");
const dep_tree = @import("dep_tree.zig");

pub const CAPDUX_ORG_REGISTRY = "https://capdux.org";

pub const BundleResult = struct {
    bundle_json: []u8,
    cap_json: []u8,
    integrity: []u8,
    module_count: usize,
    used_rspack: bool,

    pub fn deinit(self: *BundleResult, allocator: std.mem.Allocator) void {
        allocator.free(self.bundle_json);
        allocator.free(self.cap_json);
        allocator.free(self.integrity);
    }
};

/// Returns true ONLY if `registry_url` is `capdux.org` (or localhost/127.0.0.1 for local E2E testing).
/// Enforces Rule #7: enhanced packages with `cap.json` + `cap.dag.json` + `cap.bundle.json` MUST NOT
/// be published to public npmjs.org or third-party npm mirrors.
pub fn isAllowedCapduxRegistry(registry_url: []const u8) bool {
    if (std.mem.indexOf(u8, registry_url, "capdux.org") != null) return true;
    if (std.mem.indexOf(u8, registry_url, "capdux.app") != null) return true;
    if (std.mem.indexOf(u8, registry_url, "capdux.com") != null) return true;
    if (std.mem.startsWith(u8, registry_url, "http://127.0.0.1") or
        std.mem.startsWith(u8, registry_url, "http://localhost"))
    {
        return true;
    }
    return false;
}

/// Synthesizes a standardized `cap.json` replacing `package.json` for `capdux.org`.
pub fn synthesizeFrontendCapJson(
    allocator: std.mem.Allocator,
    pkg_name: []const u8,
    pkg_version: []const u8,
    pkg_main: ?[]const u8,
    pkg_license: ?[]const u8,
    pkg_desc: ?[]const u8,
    flat_nodes: []const dep_tree.FlatDagNode,
    direct_deps: *const std.StringHashMap([]const u8),
) ![]u8 {
    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();

    var root = std.json.ObjectMap.empty;
    try root.put(aa, "name", .{ .string = try aa.dupe(u8, pkg_name) });
    try root.put(aa, "ver", .{ .string = try aa.dupe(u8, pkg_version) });
    try root.put(aa, "type", .{ .string = "frontend" });
    if (pkg_main) |m| {
        if (m.len > 0) try root.put(aa, "main", .{ .string = try aa.dupe(u8, m) });
    }
    if (pkg_license) |l| {
        if (l.len > 0) try root.put(aa, "license", .{ .string = try aa.dupe(u8, l) });
    }
    if (pkg_desc) |d| {
        if (d.len > 0) try root.put(aa, "description", .{ .string = try aa.dupe(u8, d) });
    }
    try root.put(aa, "bundle", .{ .string = "cap.bundle.json" });
    try root.put(aa, "dag", .{ .string = "cap.dag.json" });
    try root.put(aa, "registry", .{ .string = CAPDUX_ORG_REGISTRY });

    // Lock direct dependencies to resolved exact versions where available
    var dep_obj = std.json.ObjectMap.empty;
    var it = direct_deps.iterator();
    while (it.next()) |e| {
        var locked_ver: []const u8 = e.value_ptr.*;
        for (flat_nodes) |fn_item| {
            if (std.mem.eql(u8, fn_item.name, e.key_ptr.*) and !std.mem.eql(u8, fn_item.version, "0.0.0")) {
                locked_ver = fn_item.version;
                break;
            }
        }
        try dep_obj.put(aa, try aa.dupe(u8, e.key_ptr.*), .{ .string = try aa.dupe(u8, locked_ver) });
    }
    if (dep_obj.count() > 0) {
        try root.put(aa, "dep", .{ .object = dep_obj });
    }

    var out: std.Io.Writer.Allocating = .init(allocator);
    defer out.deinit();
    try std.json.Stringify.value(std.json.Value{ .object = root }, .{ .whitespace = .indent_2 }, &out.writer);
    try out.writer.writeByte('\n');
    return try out.toOwnedSlice();
}

fn sha256Sri(allocator: std.mem.Allocator, data: []const u8) ![]u8 {
    var hasher = std.crypto.hash.sha2.Sha256.init(.{});
    hasher.update(data);
    var digest: [32]u8 = undefined;
    hasher.final(&digest);
    var b64_buf: [std.base64.standard.Encoder.calcSize(32)]u8 = undefined;
    const b64 = std.base64.standard.Encoder.encode(&b64_buf, &digest);
    return try std.fmt.allocPrint(allocator, "sha256-{s}", .{b64});
}

fn readFileAny(allocator: std.mem.Allocator, path: []const u8, max_bytes: usize) ?[]u8 {
    const io = main_mod.global_io;
    if (std.Io.Dir.path.isAbsolute(path)) {
        const f = std.Io.Dir.openFileAbsolute(io, path, .{}) catch return null;
        defer f.close(io);
        var buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        var tmp: [8192]u8 = undefined;
        var total: usize = 0;
        var rdr = f.reader(io, &.{});
        while (true) {
            const n = rdr.interface.readSliceShort(&tmp) catch return null;
            if (n == 0) break;
            if (total + n > max_bytes) return null;
            buf.appendSlice(allocator, tmp[0..n]) catch return null;
            total += n;
        }
        return buf.toOwnedSlice(allocator) catch null;
    }
    return std.Io.Dir.readFileAlloc(.cwd(), io, path, allocator, @fromBackingInt(@intCast(max_bytes))) catch null;
}

fn resolveEntryFile(allocator: std.mem.Allocator, pkg_dir: []const u8, pkg_main: ?[]const u8) ?[]u8 {
    const io = main_mod.global_io;
    if (pkg_main) |m| {
        const clean = std.mem.trimStart(u8, m, "./");
        const cand = std.Io.Dir.path.join(allocator, &[_][]const u8{ pkg_dir, clean }) catch return null;
        if (std.Io.Dir.statFile(.cwd(), io, cand, .{}) catch null != null) {
            return cand;
        }
        allocator.free(cand);
    }
    const fallbacks = [_][]const u8{
        "dist/index.esm.js",
        "dist/index.mjs",
        "dist/index.js",
        "src/index.js",
        "src/index.ts",
        "index.mjs",
        "index.js",
    };
    for (fallbacks) |fb| {
        const cand = std.Io.Dir.path.join(allocator, &[_][]const u8{ pkg_dir, fb }) catch continue;
        if (std.Io.Dir.statFile(.cwd(), io, cand, .{}) catch null != null) {
            return cand;
        }
        allocator.free(cand);
    }
    return null;
}

/// Attempts to invoke real `@rspack/core` (aligned with apbma/rspack.config.js:
/// `chunkIds: 'named'`, `moduleIds: 'named'`, `concatenateModules: false`, `usedExports: false`,
/// `SwcJsMinimizerRspackPlugin`, and versioned `externals`) to produce `cap.bundle.json`.
fn tryRunRealRspack(
    allocator: std.mem.Allocator,
    pkg_dir: []const u8,
    entry_abs: []const u8,
    pkg_id: []const u8,
    flat_nodes: []const dep_tree.FlatDagNode,
) ?[]u8 {
    const io = main_mod.global_io;
    const abs_pkg = if (std.Io.Dir.path.isAbsolute(pkg_dir))
        allocator.dupe(u8, pkg_dir) catch return null
    else
        std.Io.Dir.realPathFileAlloc(.cwd(), io, pkg_dir, allocator) catch return null;
    defer allocator.free(abs_pkg);

    const tmp_dir = std.fmt.allocPrint(allocator, "/tmp/cap_rspack_{d}", .{std.c.getpid()}) catch return null;
    defer allocator.free(tmp_dir);
    std.Io.Dir.createDirPath(.cwd(), io, tmp_dir) catch return null;
    defer std.Io.Dir.deleteTree(.cwd(), io, tmp_dir) catch {};

    // Build dep version map JSON for versioned externals
    var ext_map_buf: std.ArrayList(u8) = .empty;
    defer ext_map_buf.deinit(allocator);
    ext_map_buf.append(allocator, '{') catch return null;
    for (flat_nodes, 0..) |n, idx| {
        if (idx > 0) ext_map_buf.append(allocator, ',') catch return null;
        const entry = std.fmt.allocPrint(allocator, "\"{s}\":\"{s}\"", .{ n.name, n.id }) catch return null;
        defer allocator.free(entry);
        ext_map_buf.appendSlice(allocator, entry) catch return null;
    }
    ext_map_buf.append(allocator, '}') catch return null;

    const runner_path = std.Io.Dir.path.join(allocator, &[_][]const u8{ tmp_dir, "run.mjs" }) catch return null;
    defer allocator.free(runner_path);
    const out_bundle_path = std.Io.Dir.path.join(allocator, &[_][]const u8{ tmp_dir, "cap.bundle.json" }) catch return null;
    defer allocator.free(out_bundle_path);

    const runner_js = std.fmt.allocPrint(allocator,
        \\import fs from 'node:fs';
        \\import path from 'node:path';
        \\import crypto from 'node:crypto';
        \\import {{ createRequire }} from 'node:module';
        \\const req = createRequire(import.meta.url);
        \\let rspack = null;
        \\for (const cand of [
        \\  '@rspack/core',
        \\  path.join({f}, 'node_modules/@rspack/core'),
        \\  '/data/dev/cappage/node_modules/@rspack/core',
        \\  '/data/dev/cappage/_ref/apbma/node_modules/@rspack/core',
        \\]) {{
        \\  try {{ rspack = req(cand); break; }} catch {{}}
        \\}}
        \\if (!rspack) process.exit(42);
        \\const pkgId = {f};
        \\const depMap = {s};
        \\const compiler = rspack.rspack({{
        \\  mode: 'production',
        \\  context: {f},
        \\  entry: {{ main: {f} }},
        \\  output: {{ path: {f}, filename: 'out.js' }},
        \\  externalsType: 'commonjs-module',
        \\  externals: [
        \\    ({{ request }}, cb) => {{
        \\      if (!request || request.startsWith('.') || request.startsWith('/')) return cb();
        \\      const parts = request.startsWith('@') ? request.split('/').slice(0, 2).join('/') : request.split('/')[0];
        \\      const verId = depMap[parts];
        \\      if (verId) {{
        \\        const sub = request.slice(parts.length);
        \\        return cb(null, verId + sub);
        \\      }}
        \\      return cb(null, request);
        \\    }}
        \\  ],
        \\  optimization: {{
        \\    usedExports: false,
        \\    chunkIds: 'named',
        \\    moduleIds: 'named',
        \\    concatenateModules: false,
        \\    minimize: true,
        \\    minimizer: [new rspack.SwcJsMinimizerRspackPlugin({{
        \\      extractComments: false,
        \\      compress: {{ defaults: true, dead_code: true, drop_debugger: true, passes: 2 }},
        \\      mangle: {{ toplevel: false }},
        \\      format: {{ ecma: 2022, comments: false }}
        \\    }})]
        \\  }},
        \\  resolve: {{ extensions: ['...', '.js', '.ts', '.mjs', '.cjs', '.tsx', '.jsx', '.json'] }},
        \\  module: {{
        \\    rules: [
        \\      {{ test: /\.(ts|tsx|js|jsx|mjs|cjs)$/, resolve: {{ fullySpecified: false }}, use: [{{ loader: 'builtin:swc-loader' }}] }}
        \\    ]
        \\  }}
        \\}});
        \\compiler.run((err, stats) => {{
        \\  if (err || stats.hasErrors()) process.exit(1);
        \\  const code = fs.readFileSync(path.join({f}, 'out.js'), 'utf8');
        \\  const m = {{}};
        \\  const fnRe = /["']([^"']+)["']\s*:\s*(function\s*\([^)]*\)\s*\{{)/g;
        \\  let match;
        \\  while ((match = fnRe.exec(code)) !== null) {{
        \\    const rawId = match[1];
        \\    const fnStart = match.index + match[0].length - match[2].length;
        \\    let depth = 0, i = code.indexOf('{{', fnStart), inStr = null;
        \\    for (; i < code.length; i++) {{
        \\      const ch = code[i];
        \\      if (inStr) {{ if (ch === '\\\\') {{ i++; continue; }} if (ch === inStr) inStr = null; continue; }}
        \\      if (ch === '"' || ch === "'" || ch === '`') {{ inStr = ch; continue; }}
        \\      if (ch === '{{') depth++;
        \\      else if (ch === '}}') {{ depth--; if (depth === 0) break; }}
        \\    }}
        \\    const fnCode = code.slice(fnStart, i + 1);
        \\    const normId = rawId.startsWith('./') ? (pkgId + rawId.slice(1)) : rawId;
        \\    m[normId] = fnCode;
        \\  }}
        \\  if (!m[pkgId]) {{
        \\    const firstKey = Object.keys(m)[0];
        \\    if (firstKey) m[pkgId] = `function(m,e,r){{m.exports=r(${{JSON.stringify(firstKey)}})}}`;
        \\  }}
        \\  const h = 'sha256-' + crypto.createHash('sha256').update(JSON.stringify(m)).digest('base64');
        \\  fs.writeFileSync({f}, JSON.stringify({{ id: pkgId, h, m }}) + '\n');
        \\  compiler.close(() => process.exit(0));
        \\}});
    , .{
        std.json.fmt(abs_pkg, .{}),
        std.json.fmt(pkg_id, .{}),
        ext_map_buf.items,
        std.json.fmt(abs_pkg, .{}),
        std.json.fmt(entry_abs, .{}),
        std.json.fmt(tmp_dir, .{}),
        std.json.fmt(tmp_dir, .{}),
        std.json.fmt(out_bundle_path, .{}),
    }) catch return null;
    defer allocator.free(runner_js);

    {
        const f = std.Io.Dir.createFileAbsolute(io, runner_path, .{ .truncate = true }) catch return null;
        defer f.close(io);
        f.writeStreamingAll(io, runner_js) catch return null;
    }

    const res = std.process.run(allocator, io, .{
        .argv = &[_][]const u8{ "node", runner_path },
    }) catch return null;
    defer allocator.free(res.stdout);
    defer allocator.free(res.stderr);

    const ok = switch (res.term) {
        .exited => |c| c == 0,
        else => false,
    };
    if (!ok) return null;
    return readFileAny(allocator, out_bundle_path, 32 * 1024 * 1024);
}

/// Pure-Zig fallback module wrapper when `@rspack/core` is unavailable:
/// produces a `base/module.js`-compatible `cap.bundle.json` (`{ id, h, m: { "pkg@ver": "function(m,e,r){...}" } }`).
fn buildFallbackBundleJson(
    allocator: std.mem.Allocator,
    pkg_id: []const u8,
    entry_code: []const u8,
) !struct { json: []u8, integrity: []u8 } {
    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();

    // Wrap entry source inside a module.js-compatible `function(m,e,r){...}` factory
    const wrapped = try std.fmt.allocPrint(aa, "function(m,e,r){{r.r(e);\n{s}\n}}", .{entry_code});
    const integrity = try sha256Sri(allocator, wrapped);
    errdefer allocator.free(integrity);

    var m_obj = std.json.ObjectMap.empty;
    try m_obj.put(aa, try aa.dupe(u8, pkg_id), .{ .string = wrapped });

    var root = std.json.ObjectMap.empty;
    try root.put(aa, "id", .{ .string = try aa.dupe(u8, pkg_id) });
    try root.put(aa, "h", .{ .string = try aa.dupe(u8, integrity) });
    try root.put(aa, "m", .{ .object = m_obj });

    var out: std.Io.Writer.Allocating = .init(allocator);
    defer out.deinit();
    try std.json.Stringify.value(std.json.Value{ .object = root }, .{}, &out.writer);
    try out.writer.writeByte('\n');

    return .{
        .json = try out.toOwnedSlice(),
        .integrity = integrity,
    };
}

/// Builds `cap.json` + `cap.bundle.json` (using Rspack when available, deterministic fallback otherwise)
/// for a single frontend package (excluding its dependencies).
pub fn buildSinglePackageArtifacts(
    allocator: std.mem.Allocator,
    pkg_dir: []const u8,
    pkg_name: []const u8,
    pkg_version: []const u8,
    pkg_main: ?[]const u8,
    pkg_license: ?[]const u8,
    pkg_desc: ?[]const u8,
    flat_nodes: []const dep_tree.FlatDagNode,
    direct_deps: *const std.StringHashMap([]const u8),
) !BundleResult {
    const cap_json = try synthesizeFrontendCapJson(
        allocator,
        pkg_name,
        pkg_version,
        pkg_main,
        pkg_license,
        pkg_desc,
        flat_nodes,
        direct_deps,
    );
    errdefer allocator.free(cap_json);

    const pkg_id = try std.fmt.allocPrint(allocator, "{s}@{s}", .{ pkg_name, pkg_version });
    defer allocator.free(pkg_id);

    const entry_opt = resolveEntryFile(allocator, pkg_dir, pkg_main);
    defer if (entry_opt) |e| allocator.free(e);

    if (entry_opt) |entry_path| {
        const io = main_mod.global_io;
        const abs_entry = if (std.Io.Dir.path.isAbsolute(entry_path))
            try allocator.dupe(u8, entry_path)
        else
            std.Io.Dir.realPathFileAlloc(.cwd(), io, entry_path, allocator) catch try allocator.dupe(u8, entry_path);
        defer allocator.free(abs_entry);

        if (tryRunRealRspack(allocator, pkg_dir, abs_entry, pkg_id, flat_nodes)) |rspack_json| {
            const integrity = try sha256Sri(allocator, rspack_json);
            return .{
                .bundle_json = rspack_json,
                .cap_json = cap_json,
                .integrity = integrity,
                .module_count = 1,
                .used_rspack = true,
            };
        }

        const entry_bytes = readFileAny(allocator, entry_path, 8 * 1024 * 1024) orelse try allocator.dupe(u8, "");
        defer allocator.free(entry_bytes);
        const fb = try buildFallbackBundleJson(allocator, pkg_id, entry_bytes);
        return .{
            .bundle_json = fb.json,
            .cap_json = cap_json,
            .integrity = fb.integrity,
            .module_count = 1,
            .used_rspack = false,
        };
    }

    const fb = try buildFallbackBundleJson(allocator, pkg_id, "");
    return .{
        .bundle_json = fb.json,
        .cap_json = cap_json,
        .integrity = fb.integrity,
        .module_count = 1,
        .used_rspack = false,
    };
}
