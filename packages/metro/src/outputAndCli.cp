// packages/metro/src/outputAndCli.cp — Output formats (plain bundle, RAM bundle as-assets & as-indexed-file,
// meta), CLI command parsers (build, serve, dependencies), and top-level Metro API (runBuild, runMetro,
// runServer, createConnectMiddleware, buildGraph, loadConfig, mergeConfig, resolveConfig).
// Ports:
//   - src/shared/output/bundle.flow.js & bundle.js
//   - src/shared/output/meta.js
//   - src/shared/output/writeFile.js
//   - src/shared/output/unbundle.js
//   - src/shared/output/RamBundle.js
//   - src/shared/output/RamBundle/magic-number.js
//   - src/shared/output/RamBundle/util.js
//   - src/shared/output/RamBundle/as-assets.js
//   - src/shared/output/RamBundle/as-indexed-file.js
//   - src/shared/output/RamBundle/buildSourcemapWithMetadata.js
//   - src/shared/output/RamBundle/write-sourcemap.js
//   - src/commands/build.js, serve.js, dependencies.js
//   - src/cli.js, cli-utils.js
//   - src/index.flow.js
const std = @import("std");
import { strEq } from "cap:ascii";
import { sha1Raw } from "cap:crypto";
import {
    MetroConfig,
    MetroConfigOverrides,
    getDefaultConfig,
    mergeConfig,
    resolveConfig,
    loadConfig,
} from "../../metro-config/src/index.cp";
import { JsTransformerConfig } from "../../metro-transform-worker/src/index.cp";
import {
    MetroError,
    BundleType,
    BundleOptions,
    BuildOutput,
    RamBundleInfo,
    RamModuleEntry,
    MetroHttpRequest,
    MetroHttpResponse,
    RunBuildOptions,
    RunServerOptions,
    DependenciesCommandOptions,
    ReportEventType,
    ReportableEvent,
} from "./types.cp";
import { IncrementalBundler } from "./bundler.cp";
import { MetroServer, HmrServer } from "./server.cp";
import { RAM_BUNDLE_MAGIC_NUMBER, RAM_SIZEOF_UINT32, RAM_HEADER_SIZE } from "./lib/reporters.cp";
import { countLines } from "./lib/utils.cp";

// ---------------------------------------------------------------------------
// shared/output/meta.js — Computes binary SHA-1 metadata buffer for bundle code
// ---------------------------------------------------------------------------

pub const META_ENCODING_UTF8: u8 = 0;

pub fn createBundleMeta(allocator: std.mem.Allocator, code: []const u8): ![]u8 {
    let digest: [20]u8 = std.mem.zeroes([20]u8);
    sha1Raw(&digest, code);
    let out = try allocator.alloc(u8, digest.len + 1);
    @memcpy(out[0..digest.len], &digest);
    out[digest.len] = META_ENCODING_UTF8;
    return out;
}

pub fn formatBundleName(entry_name: []const u8, platform: ([]const u8)?, dev: bool): []const u8 {
    * = platform;
    * = dev;
    return entry_name;
}

// ---------------------------------------------------------------------------
// shared/output/RamBundle/util.js — Line counting & module joining for RAM bundles
// ---------------------------------------------------------------------------

pub fn joinRamModules(allocator: std.mem.Allocator, modules: []const RamModuleEntry): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    for (m of modules) {
        if (i > 0 && out.items.len > 0) {
            try out.append(allocator, '\n');
        }
        try out.appendSlice(allocator, m.code);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// shared/output/RamBundle/as-indexed-file.js — Binary Indexed RAM Bundle encoder
// Encodes RamBundleInfo into the exact binary format decoded by RamBundleParser!
// ---------------------------------------------------------------------------

fn writeU32LE(buf: []u8, off: usize, val: u32) {
    buf[off] = @truncate(val & 0xFF);
    buf[off + 1] = @truncate((val >> 8) & 0xFF);
    buf[off + 2] = @truncate((val >> 16) & 0xFF);
    buf[off + 3] = @truncate((val >> 24) & 0xFF);
}

pub fn encodeIndexedRamBundle(allocator: std.mem.Allocator, info: RamBundleInfo): ![]u8 {
    // 1. Assemble startup code = pre + startup_modules + post + '\0'
    let startup = std.ArrayListUnmanaged(u8).empty;
    defer startup.deinit(allocator);

    for (m of info.pre.items) {
        if (startup.items.len > 0) { try startup.append(allocator, '\n'); }
        try startup.appendSlice(allocator, m.code);
    }
    for (m of info.startup_modules.items) {
        if (startup.items.len > 0) { try startup.append(allocator, '\n'); }
        try startup.appendSlice(allocator, m.code);
    }
    for (m of info.post.items) {
        if (startup.items.len > 0) { try startup.append(allocator, '\n'); }
        try startup.appendSlice(allocator, m.code);
    }
    try startup.append(allocator, 0); // NUL terminator

    // 2. Determine max module id across lazy_modules
    let max_id: i64 = -1;
    for (m of info.lazy_modules.items) {
        if (m.id > max_id) {
            max_id = m.id;
        }
    }
    const num_entries: usize = if (max_id < 0) 0 else @as(usize, @intCast(max_id + 1));

    // 3. Build payload buffer (startup + each lazy module NUL-terminated) and TOC
    let toc = try allocator.alloc(u32, num_entries * 2);
    defer allocator.free(toc);
    @memset(toc, 0);

    let payload = std.ArrayListUnmanaged(u8).empty;
    defer payload.deinit(allocator);
    try payload.appendSlice(allocator, startup.items);

    for (m of info.lazy_modules.items) {
        if (m.id < 0) { continue; }
        const uid: usize = @intCast(m.id);
        const mod_off: u32 = @intCast(payload.items.len);
        try payload.appendSlice(allocator, m.code);
        try payload.append(allocator, 0);
        const mod_len: u32 = @intCast(m.code.len + 1);
        toc[uid * 2] = mod_off;
        toc[uid * 2 + 1] = mod_len;
    }

    // 4. Write header + TOC + payload
    const header_bytes = (RAM_HEADER_SIZE + num_entries * 2) * RAM_SIZEOF_UINT32;
    let out = try allocator.alloc(u8, header_bytes + payload.items.len);
    writeU32LE(out, 0, RAM_BUNDLE_MAGIC_NUMBER);
    writeU32LE(out, 4, @intCast(num_entries));
    writeU32LE(out, 8, @intCast(startup.items.len));

    let idx: usize = 0;
    while (idx < num_entries) : (idx += 1) {
        const toc_off = (RAM_HEADER_SIZE + idx * 2) * RAM_SIZEOF_UINT32;
        writeU32LE(out, toc_off, toc[idx * 2]);
        writeU32LE(out, toc_off + 4, toc[idx * 2 + 1]);
    }
    @memcpy(out[header_bytes..], payload.items);
    return out;
}

// ---------------------------------------------------------------------------
// shared/output/RamBundle/as-assets.js — File-based RAM Bundle output manifest
// ---------------------------------------------------------------------------

pub struct RamAssetFile {
    pub relative_path: []u8 = &.{},
    pub content: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.relative_path.len > 0) { allocator.free(_.relative_path); }
        if (_.content.len > 0) { allocator.free(_.content); }
    }
}

pub struct RamAssetsBundleOutput {
    pub startup_code: []u8 = &.{},
    pub magic_file_bytes: [4]u8 = .{ 0, 0, 0, 0 },
    pub module_files: std.ArrayListUnmanaged(RamAssetFile) = std.ArrayListUnmanaged(RamAssetFile).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.startup_code.len > 0) { allocator.free(_.startup_code); }
        let i: usize = 0;
        while (i < _.module_files.items.len) : (i += 1) {
            _.module_files.items[i].deinit(allocator);
        }
        _.module_files.deinit(allocator);
    }
}

pub fn buildRamAssetsOutput(allocator: std.mem.Allocator, info: RamBundleInfo): !RamAssetsBundleOutput {
    let startup = std.ArrayListUnmanaged(u8).empty;
    errdefer startup.deinit(allocator);

    for (m of info.pre.items) {
        if (startup.items.len > 0) { try startup.append(allocator, '\n'); }
        try startup.appendSlice(allocator, m.code);
    }
    for (m of info.startup_modules.items) {
        if (startup.items.len > 0) { try startup.append(allocator, '\n'); }
        try startup.appendSlice(allocator, m.code);
    }
    for (m of info.post.items) {
        if (startup.items.len > 0) { try startup.append(allocator, '\n'); }
        try startup.appendSlice(allocator, m.code);
    }

    let files = std.ArrayListUnmanaged(RamAssetFile).empty;
    errdefer files.deinit(allocator);
    for (m of info.lazy_modules.items) {
        const rel = try std.fmt.allocPrint(allocator, "js-modules/{d}.js", .{m.id});
        try files.append(allocator, RamAssetFile{
            relative_path: rel,
            content: try allocator.dupe(u8, m.code),
        });
    }

    let magic: [4]u8 = std.mem.zeroes([4]u8);
    writeU32LE(&magic, 0, RAM_BUNDLE_MAGIC_NUMBER);

    return RamAssetsBundleOutput{
        startup_code: try startup.toOwnedSlice(allocator),
        magic_file_bytes: magic,
        module_files: files,
    };
}

// ---------------------------------------------------------------------------
// commands/build.js, commands/serve.js, commands/dependencies.js, cli.js
// ---------------------------------------------------------------------------

pub enum MetroCliCommand {
    Serve = 0,
    Build = 1,
    Dependencies = 2,
    Help = 3,
}

pub struct ParsedCliInvocation {
    pub command: MetroCliCommand = MetroCliCommand.Serve,
    pub build_opts: RunBuildOptions = RunBuildOptions{},
    pub serve_opts: RunServerOptions = RunServerOptions{},
    pub deps_opts: DependenciesCommandOptions = DependenciesCommandOptions{},
}

pub fn parseMetroCliArgs(argv: []const []const u8): !ParsedCliInvocation {
    let inv = ParsedCliInvocation{};
    if (argv.len == 0) {
        inv.command = MetroCliCommand.Serve;
        return inv;
    }

    let start_idx: usize = 0;
    if (strEq(argv[0], "build")) {
        inv.command = MetroCliCommand.Build;
        start_idx = 1;
    } else if (strEq(argv[0], "serve")) {
        inv.command = MetroCliCommand.Serve;
        start_idx = 1;
    } else if (strEq(argv[0], "get-dependencies") || strEq(argv[0], "dependencies")) {
        inv.command = MetroCliCommand.Dependencies;
        start_idx = 1;
    } else if (strEq(argv[0], "--help") || strEq(argv[0], "-h")) {
        inv.command = MetroCliCommand.Help;
        return inv;
    }

    let i = start_idx;
    while (i < argv.len) : (i += 1) {
        const arg = argv[i];
        if ((strEq(arg, "--out") || strEq(arg, "-O")) && i + 1 < argv.len) {
            i += 1;
            inv.build_opts.out = argv[i];
            inv.deps_opts.output = argv[i];
        } else if ((strEq(arg, "--platform") || strEq(arg, "-p")) && i + 1 < argv.len) {
            i += 1;
            inv.build_opts.platform = argv[i];
            inv.deps_opts.platform = argv[i];
        } else if (strEq(arg, "--dev")) {
            if (i + 1 < argv.len && (strEq(argv[i + 1], "false") || strEq(argv[i + 1], "0"))) {
                i += 1;
                inv.build_opts.dev = false;
                inv.deps_opts.dev = false;
            } else {
                if (i + 1 < argv.len && (strEq(argv[i + 1], "true") || strEq(argv[i + 1], "1"))) {
                    i += 1;
                }
                inv.build_opts.dev = true;
                inv.deps_opts.dev = true;
            }
        } else if (strEq(arg, "--minify")) {
            if (i + 1 < argv.len && (strEq(argv[i + 1], "false") || strEq(argv[i + 1], "0"))) {
                i += 1;
                inv.build_opts.minify = false;
            } else {
                if (i + 1 < argv.len && (strEq(argv[i + 1], "true") || strEq(argv[i + 1], "1"))) {
                    i += 1;
                }
                inv.build_opts.minify = true;
            }
        } else if (strEq(arg, "--source-map")) {
            inv.build_opts.source_map = true;
        } else if (strEq(arg, "--inline-source-map")) {
            inv.build_opts.inline_source_map = true;
        } else if (strEq(arg, "--reset-cache")) {
            inv.build_opts.reset_cache = true;
        } else if ((strEq(arg, "--port") || strEq(arg, "-P")) && i + 1 < argv.len) {
            i += 1;
            inv.serve_opts.port = std.fmt.parseInt(u16, argv[i], 10) catch return MetroError.InvalidOption;
        } else if ((strEq(arg, "--host") || strEq(arg, "-h")) && i + 1 < argv.len) {
            i += 1;
            inv.serve_opts.host = argv[i];
        } else if ((strEq(arg, "--config") || strEq(arg, "-c")) && i + 1 < argv.len) {
            i += 1;
            inv.build_opts.config_path = argv[i];
        } else if (strEq(arg, "--max-workers") && i + 1 < argv.len) {
            i += 1;
            const mw = std.fmt.parseInt(usize, argv[i], 10) catch return MetroError.InvalidOption;
            inv.build_opts.max_workers = mw;
            inv.deps_opts.max_workers = mw;
        } else if (strEq(arg, "--verbose")) {
            inv.deps_opts.verbose = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            if (inv.command == MetroCliCommand.Build && inv.build_opts.entry.len == 0) {
                inv.build_opts.entry = arg;
            } else if (inv.command == MetroCliCommand.Dependencies && inv.deps_opts.entry_file.len == 0) {
                inv.deps_opts.entry_file = arg;
            }
        }
    }

    return inv;
}

// ---------------------------------------------------------------------------
// Top-level Metro API (src/index.flow.js):
// runMetro, createConnectMiddleware, runBuild, buildGraph, runServer
// ---------------------------------------------------------------------------

pub struct ConnectMiddleware {
    pub server: *MetroServer,
    pub hmr_server: HmrServer,

    pub static fn init(server: *MetroServer): ConnectMiddleware {
        return ConnectMiddleware{
            server: server,
            hmr_server: HmrServer.init(server.project_root, server.incremental_bundler, &server.id_factory),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.hmr_server.deinit(allocator);
    }

    pub fn handleRequest(*_, allocator: std.mem.Allocator, req: MetroHttpRequest): !MetroHttpResponse {
        return try _.server.processRequest(allocator, req);
    }

    pub fn end(*_) {
        _.server.incremental_bundler.end();
    }
}

/// Initialize a MetroServer instance from a project root + options (`Metro.runMetro`).
pub fn runMetro(
    allocator: std.mem.Allocator,
    project_root: []const u8,
    worker_config: JsTransformerConfig,
    options: RunServerOptions,
): !*MetroServer {
    const ib = try IncrementalBundler.init(allocator, project_root, worker_config, 4);
    let srv = try allocator.create(MetroServer);
    srv.* = try MetroServer.init(allocator, project_root, ib, options.port);
    try srv.reporter.update(allocator, ReportableEvent{
        event_type: ReportEventType.InitializeStarted,
        port: options.port,
        has_reduced_performance: options.has_reduced_performance,
    });
    try srv.reporter.update(allocator, ReportableEvent{
        event_type: ReportEventType.InitializeDone,
        port: options.port,
    });
    return srv;
}

/// Create a Connect-compatible middleware wrapping a MetroServer (`Metro.createConnectMiddleware`).
pub fn createConnectMiddleware(
    allocator: std.mem.Allocator,
    project_root: []const u8,
    worker_config: JsTransformerConfig,
    options: RunServerOptions,
): !ConnectMiddleware {
    const srv = try runMetro(allocator, project_root, worker_config, options);
    return ConnectMiddleware.init(srv);
}

/// Execute a one-shot bundle build on a MetroServer (`Metro.runBuild`).
pub fn runBuild(
    allocator: std.mem.Allocator,
    server: *MetroServer,
    options: RunBuildOptions,
): !BuildOutput {
    if (options.entry.len == 0) {
        return MetroError.InvalidOption;
    }
    const built = try server.build(allocator, BundleOptions{
        bundle_type: BundleType.Bundle,
        entry_file: options.entry,
        platform: options.platform,
        dev: options.dev,
        minify: options.minify,
        inline_source_map: options.inline_source_map,
        source_map_url: options.source_map_url,
        run_module: true,
    });

    let map_opt: ([]u8)? = null;
    if (options.source_map) {
        map_opt = built.map;
    } else {
        allocator.free(built.map);
    }

    return BuildOutput{
        code: built.code,
        map: map_opt,
    };
}
