// SVGO CLI Argument Parser, Config Loader & Size-Statistics Formatter
// Ported from svgo@4.1.0 lib/svgo/coa.js & lib/svgo-node.js

const std = @import("std");
import { isSpace, isDigit, eqIgnoreCase } from "cap:ascii";
import { StringifyOptions, EolKind, DataUriKind } from "./stringifier.cp";
import { PluginId, BUILTIN_PLUGINS, resolvePluginId } from "./plugins_convert.cp";

pub err ConfigError {
    InvalidJson,
    UnknownPlugin,
    InvalidOption,
    MissingArgument,
    OutOfMemory,
}

pub struct CliOptions {
    pub inputs: std.ArrayListUnmanaged([]const u8) = .empty,
    pub output: []const u8 = "",
    pub config_path: []const u8 = "",
    pub string_input: []const u8 = "",
    pub folder: []const u8 = "",
    pub recursive: bool = false,
    pub exclude_patterns: std.ArrayListUnmanaged([]const u8) = .empty,
    pub multipass: bool = false,
    pub pretty: bool = false,
    pub indent: usize = 4,
    pub eol: EolKind = .Lf,
    pub final_newline: bool = false,
    pub float_precision: i32? = null,
    pub datauri: DataUriKind = .None,
    pub quiet: bool = false,
    pub show_plugins: bool = false,
    pub show_help: bool = false,
    pub show_version: bool = false,
    pub enable_plugins: std.ArrayListUnmanaged(PluginId) = .empty,
    pub disable_plugins: std.ArrayListUnmanaged(PluginId) = .empty,

    pub static fn init(): CliOptions {
        return CliOptions{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inputs.deinit(alloc);
        _.exclude_patterns.deinit(alloc);
        _.enable_plugins.deinit(alloc);
        _.disable_plugins.deinit(alloc);
    }
}

pub struct LoadedConfig {
    pub multipass: bool = false,
    pub float_precision: i32? = null,
    pub datauri: DataUriKind = .None,
    pub path: []const u8 = "",
    pub js2svg: StringifyOptions = StringifyOptions{},
    pub plugins: std.ArrayListUnmanaged(PluginId) = .empty,

    pub static fn init(): LoadedConfig {
        return LoadedConfig{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.plugins.deinit(alloc);
        if (_.path.len > 0) alloc.free(_.path);
    }
}

/// Parses SVGO CLI flags (`-i`, `-o`, `-s`, `-f`, `-r`, `-p`, `--multipass`, `--pretty`, `--indent`,
/// `--eol`, `--final-newline`, `--datauri`, `--config`, `-q`, `--show-plugins`, `-h`, `-v`).
pub fn parseCliArgs(alloc: std.mem.Allocator, argv: []const []const u8): CliOptions! {
    let opts = CliOptions.init();
    errdefer opts.deinit(alloc);

    let i: usize = 0;
    while (i < argv.len) : (i += 1) {
        const arg = argv[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            opts.show_help = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--version")) {
            opts.show_version = true;
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            opts.quiet = true;
        } else if (std.mem.eql(u8, arg, "--multipass")) {
            opts.multipass = true;
        } else if (std.mem.eql(u8, arg, "--pretty")) {
            opts.pretty = true;
        } else if (std.mem.eql(u8, arg, "--final-newline")) {
            opts.final_newline = true;
        } else if (std.mem.eql(u8, arg, "--show-plugins")) {
            opts.show_plugins = true;
        } else if (std.mem.eql(u8, arg, "-r") || std.mem.eql(u8, arg, "--recursive")) {
            opts.recursive = true;
        } else if (std.mem.eql(u8, arg, "-i") || std.mem.eql(u8, arg, "--input")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            try opts.inputs.append(alloc, argv[i]);
        } else if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--output")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            opts.output = argv[i];
        } else if (std.mem.eql(u8, arg, "-s") || std.mem.eql(u8, arg, "--string")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            opts.string_input = argv[i];
        } else if (std.mem.eql(u8, arg, "-f") || std.mem.eql(u8, arg, "--folder")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            opts.folder = argv[i];
        } else if (std.mem.eql(u8, arg, "--config")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            opts.config_path = argv[i];
        } else if (std.mem.eql(u8, arg, "--exclude")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            try opts.exclude_patterns.append(alloc, argv[i]);
        } else if (std.mem.eql(u8, arg, "-p") || std.mem.eql(u8, arg, "--precision")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            const prec = std.fmt.parseInt(i32, argv[i], 10) catch return ConfigError.InvalidOption;
            if (prec < 0 || prec > 20) return ConfigError.InvalidOption;
            opts.float_precision = prec;
        } else if (std.mem.eql(u8, arg, "--indent")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            const ind = std.fmt.parseInt(usize, argv[i], 10) catch return ConfigError.InvalidOption;
            opts.indent = ind;
        } else if (std.mem.eql(u8, arg, "--eol")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            if (eqIgnoreCase(argv[i], "crlf")) {
                opts.eol = .Crlf;
            } else if (eqIgnoreCase(argv[i], "lf")) {
                opts.eol = .Lf;
            } else {
                return ConfigError.InvalidOption;
            }
        } else if (std.mem.eql(u8, arg, "--datauri")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            if (eqIgnoreCase(argv[i], "base64")) {
                opts.datauri = .Base64;
            } else if (eqIgnoreCase(argv[i], "enc")) {
                opts.datauri = .Enc;
            } else if (eqIgnoreCase(argv[i], "unenc")) {
                opts.datauri = .Unenc;
            } else {
                return ConfigError.InvalidOption;
            }
        } else if (std.mem.eql(u8, arg, "--enable")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            const pid = resolvePluginId(argv[i]) orelse return ConfigError.UnknownPlugin;
            try opts.enable_plugins.append(alloc, pid);
        } else if (std.mem.eql(u8, arg, "--disable")) {
            i += 1;
            if (i >= argv.len) return ConfigError.MissingArgument;
            const pid = resolvePluginId(argv[i]) orelse return ConfigError.UnknownPlugin;
            try opts.disable_plugins.append(alloc, pid);
        } else if (arg.len > 0 && arg[0] != '-') {
            try opts.inputs.append(alloc, arg);
        } else {
            return ConfigError.InvalidOption;
        }
    }

    return opts;
}

/// Formats a human-readable size-reduction summary line (matching SVGO CLI output).
pub fn formatOptimizationStats(
    alloc: std.mem.Allocator,
    input_bytes: usize,
    output_bytes: usize,
    elapsed_ms: u64,
): []u8! {
    const in_kb = @as(f64, @floatFromInt(input_bytes)) / 1024.0;
    const out_kb = @as(f64, @floatFromInt(output_bytes)) / 1024.0;
    const profit: f64 = if (input_bytes > 0)
        100.0 - (@as(f64, @floatFromInt(output_bytes)) * 100.0 / @as(f64, @floatFromInt(input_bytes)))
    else
        0.0;
    return try std.fmt.allocPrint(
        alloc,
        "Done in {d} ms! {d:.3} KiB - {d:.1}% = {d:.3} KiB",
        .{ elapsed_ms, in_kb, profit, out_kb },
    );
}

/// Formats the full list of builtin plugins with descriptions (`svgo --show-plugins`).
pub fn formatBuiltinPluginsList(alloc: std.mem.Allocator): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "Currently available plugins:\n");
    let i: usize = 0;
    while (i < BUILTIN_PLUGINS.len) : (i += 1) {
        const p = BUILTIN_PLUGINS[i];
        try out.appendSlice(alloc, "  [ ");
        try out.appendSlice(alloc, p.name);
        try out.appendSlice(alloc, " ] ");
        try out.appendSlice(alloc, p.description);
        if (p.in_preset_default) {
            try out.appendSlice(alloc, " (default)");
        }
        try out.append(alloc, '\n');
    }
    return out.toOwnedSlice(alloc);
}

// ============================================================================
// Lightweight JSON Config Loader (`loadConfig`)
// ============================================================================

struct JsonScanner {
    input: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.input.len && isSpace(_.input[_.pos])) : (_.pos += 1) {}
    }

    fn readString(*_, alloc: std.mem.Allocator): []u8! {
        _.skipWs();
        if (_.pos >= _.input.len || _.input[_.pos] != '"') return ConfigError.InvalidJson;
        _.pos += 1;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.input.len) : (_.pos += 1) {
            const c = _.input[_.pos];
            if (c == '"') {
                _.pos += 1;
                return out.toOwnedSlice(alloc);
            }
            if (c == '\\' && _.pos + 1 < _.input.len) {
                _.pos += 1;
                const esc = _.input[_.pos];
                if (esc == 'n') {
                    try out.append(alloc, '\n');
                } else if (esc == 'r') {
                    try out.append(alloc, '\r');
                } else if (esc == 't') {
                    try out.append(alloc, '\t');
                } else {
                    try out.append(alloc, esc);
                }
            } else {
                try out.append(alloc, c);
            }
        }
        return ConfigError.InvalidJson;
    }

    fn readBool(*_): bool! {
        _.skipWs();
        if (_.pos + 4 <= _.input.len && std.mem.eql(u8, _.input[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return true;
        }
        if (_.pos + 5 <= _.input.len && std.mem.eql(u8, _.input[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return false;
        }
        return ConfigError.InvalidJson;
    }

    fn readInt(*_): i32! {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.input.len && _.input[_.pos] == '-') _.pos += 1;
        while (_.pos < _.input.len && isDigit(_.input[_.pos])) : (_.pos += 1) {}
        if (_.pos == start) return ConfigError.InvalidJson;
        return std.fmt.parseInt(i32, _.input[start.._.pos], 10) catch return ConfigError.InvalidJson;
    }

    fn skipValue(*_): void! {
        _.skipWs();
        if (_.pos >= _.input.len) return ConfigError.InvalidJson;
        const c = _.input[_.pos];
        if (c == '"') {
            _.pos += 1;
            while (_.pos < _.input.len) : (_.pos += 1) {
                if (_.input[_.pos] == '\\') {
                    _.pos += 1;
                } else if (_.input[_.pos] == '"') {
                    _.pos += 1;
                    return;
                }
            }
            return ConfigError.InvalidJson;
        }
        if (c == '{' || c == '[') {
            const open = c;
            const close: u8 = if (c == '{') '}' else ']';
            let depth: usize = 1;
            _.pos += 1;
            let in_str = false;
            while (_.pos < _.input.len && depth > 0) : (_.pos += 1) {
                const ch = _.input[_.pos];
                if (in_str) {
                    if (ch == '\\') {
                        _.pos += 1;
                    } else if (ch == '"') {
                        in_str = false;
                    }
                } else {
                    if (ch == '"') {
                        in_str = true;
                    } else if (ch == open) {
                        depth += 1;
                    } else if (ch == close) {
                        depth -= 1;
                    }
                }
            }
            return;
        }
        while (_.pos < _.input.len && !isSpace(_.input[_.pos]) &&
            _.input[_.pos] != ',' && _.input[_.pos] != '}' && _.input[_.pos] != ']') : (_.pos += 1) {}
    }
}

/// Loads an SVGO configuration from a JSON string (`multipass`, `floatPrecision`, `datauri`, `js2svg`, `plugins`, `path`).
pub fn loadConfig(alloc: std.mem.Allocator, json_str: []const u8): LoadedConfig! {
    let cfg = LoadedConfig.init();
    errdefer cfg.deinit(alloc);

    let sc = JsonScanner{ input: json_str, pos: 0 };
    sc.skipWs();
    if (sc.pos >= sc.input.len || sc.input[sc.pos] != '{') return ConfigError.InvalidJson;
    sc.pos += 1;

    while (sc.pos < sc.input.len) {
        sc.skipWs();
        if (sc.pos >= sc.input.len) return ConfigError.InvalidJson;
        if (sc.input[sc.pos] == '}') {
            sc.pos += 1;
            break;
        }

        const key = try sc.readString(alloc);
        defer alloc.free(key);

        sc.skipWs();
        if (sc.pos >= sc.input.len || sc.input[sc.pos] != ':') return ConfigError.InvalidJson;
        sc.pos += 1;
        sc.skipWs();

        if (std.mem.eql(u8, key, "multipass")) {
            cfg.multipass = try sc.readBool();
        } else if (std.mem.eql(u8, key, "floatPrecision")) {
            cfg.float_precision = try sc.readInt();
        } else if (std.mem.eql(u8, key, "path")) {
            if (cfg.path.len > 0) alloc.free(cfg.path);
            cfg.path = try sc.readString(alloc);
        } else if (std.mem.eql(u8, key, "datauri")) {
            const dv = try sc.readString(alloc);
            defer alloc.free(dv);
            if (eqIgnoreCase(dv, "base64")) {
                cfg.datauri = .Base64;
            } else if (eqIgnoreCase(dv, "enc")) {
                cfg.datauri = .Enc;
            } else if (eqIgnoreCase(dv, "unenc")) {
                cfg.datauri = .Unenc;
            }
        } else if (std.mem.eql(u8, key, "js2svg")) {
            if (sc.pos < sc.input.len && sc.input[sc.pos] == '{') {
                sc.pos += 1;
                while (sc.pos < sc.input.len) {
                    sc.skipWs();
                    if (sc.pos >= sc.input.len) return ConfigError.InvalidJson;
                    if (sc.input[sc.pos] == '}') {
                        sc.pos += 1;
                        break;
                    }
                    const jk = try sc.readString(alloc);
                    defer alloc.free(jk);
                    sc.skipWs();
                    if (sc.pos >= sc.input.len || sc.input[sc.pos] != ':') return ConfigError.InvalidJson;
                    sc.pos += 1;
                    sc.skipWs();

                    if (std.mem.eql(u8, jk, "pretty")) {
                        cfg.js2svg.pretty = try sc.readBool();
                    } else if (std.mem.eql(u8, jk, "indent")) {
                        const ind = try sc.readInt();
                        if (ind >= 0) cfg.js2svg.indent = @intCast(ind);
                    } else if (std.mem.eql(u8, jk, "finalNewline")) {
                        cfg.js2svg.final_newline = try sc.readBool();
                    } else if (std.mem.eql(u8, jk, "useShortTags")) {
                        cfg.js2svg.use_short_tags = try sc.readBool();
                    } else if (std.mem.eql(u8, jk, "eol")) {
                        const ev = try sc.readString(alloc);
                        defer alloc.free(ev);
                        cfg.js2svg.eol = if (eqIgnoreCase(ev, "crlf")) .Crlf else .Lf;
                    } else {
                        try sc.skipValue();
                    }

                    sc.skipWs();
                    if (sc.pos < sc.input.len && sc.input[sc.pos] == ',') sc.pos += 1;
                }
            } else {
                try sc.skipValue();
            }
        } else if (std.mem.eql(u8, key, "plugins")) {
            if (sc.pos < sc.input.len && sc.input[sc.pos] == '[') {
                sc.pos += 1;
                while (sc.pos < sc.input.len) {
                    sc.skipWs();
                    if (sc.pos >= sc.input.len) return ConfigError.InvalidJson;
                    if (sc.input[sc.pos] == ']') {
                        sc.pos += 1;
                        break;
                    }
                    if (sc.input[sc.pos] == '"') {
                        const pname = try sc.readString(alloc);
                        defer alloc.free(pname);
                        const pid = resolvePluginId(pname) orelse return ConfigError.UnknownPlugin;
                        try cfg.plugins.append(alloc, pid);
                    } else if (sc.input[sc.pos] == '{') {
                        sc.pos += 1;
                        let found_name: ([]u8)? = null;
                        defer if (fn_s := found_name) alloc.free(fn_s);
                        while (sc.pos < sc.input.len) {
                            sc.skipWs();
                            if (sc.pos >= sc.input.len) return ConfigError.InvalidJson;
                            if (sc.input[sc.pos] == '}') {
                                sc.pos += 1;
                                break;
                            }
                            const pk = try sc.readString(alloc);
                            defer alloc.free(pk);
                            sc.skipWs();
                            if (sc.pos >= sc.input.len || sc.input[sc.pos] != ':') return ConfigError.InvalidJson;
                            sc.pos += 1;
                            if (std.mem.eql(u8, pk, "name")) {
                                found_name = try sc.readString(alloc);
                            } else {
                                try sc.skipValue();
                            }
                            sc.skipWs();
                            if (sc.pos < sc.input.len && sc.input[sc.pos] == ',') sc.pos += 1;
                        }
                        if (pname := found_name) {
                            const pid = resolvePluginId(pname) orelse return ConfigError.UnknownPlugin;
                            try cfg.plugins.append(alloc, pid);
                        }
                    } else {
                        try sc.skipValue();
                    }
                    sc.skipWs();
                    if (sc.pos < sc.input.len && sc.input[sc.pos] == ',') sc.pos += 1;
                }
            } else {
                try sc.skipValue();
            }
        } else {
            try sc.skipValue();
        }

        sc.skipWs();
        if (sc.pos < sc.input.len && sc.input[sc.pos] == ',') {
            sc.pos += 1;
        }
    }

    return cfg;
}
