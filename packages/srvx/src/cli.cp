const std = @import("std");
import { exists, isDirectory } from "cap:fs";
import {
    SrvxError,
    ServerRequest,
    ServerResponse,
    ServerHandlerFn,
} from "./types.cp";
import { FastURL } from "./url.cp";

pub const SRVX_NAME: []const u8 = "srvx";
pub const SRVX_VERSION: []const u8 = "1.0.8";
pub const SRVX_DESCRIPTION: []const u8 = "Universal Server.";

pub const DEFAULT_ENTRY_EXTS: [4][]const u8 = [ ".mjs", ".js", ".mts", ".ts" ];
pub const DEFAULT_ENTRY_NAMES: [4][]const u8 = [ "server", "server/index", "src/server", "server/server" ];

pub enum CliMode: u8 {
    Serve,
    Fetch,
}

pub struct CliOptions {
    pub mode: CliMode = CliMode.Serve,
    pub help: bool = false,
    pub version: bool = false,
    pub prod: bool = false,
    pub tls: bool = false,
    pub verbose: bool = false,
    pub entry: ([]const u8)? = null,
    pub dir: ([]const u8)? = null,
    pub port: ([]const u8)? = null,
    pub host: ([]const u8)? = null,
    pub hostname: ([]const u8)? = null,
    pub static_dir: ([]const u8)? = null,
    pub import_loader: ([]const u8)? = null,
    pub cert: ([]const u8)? = null,
    pub key: ([]const u8)? = null,
    pub method: ([]const u8)? = null,
    pub data: ([]const u8)? = null,
    pub url: []const u8 = "/",
    pub headers: std.ArrayList([]const u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
    }
}

struct FlagPair {
    key: []const u8 = "",
    val: ([]const u8)? = null,
}

fn splitFlagEq(arg: []const u8): FlagPair {
    if (eq := std.mem.indexOfScalar(u8, arg, '=')) {
        return FlagPair{ key: arg[0..eq], val: arg[eq + 1 ..] };
    }
    return FlagPair{ key: arg, val: null };
}

pub fn parseCliArgs(allocator: std.mem.Allocator, args: []const []const u8): !CliOptions {
    let opts = CliOptions{};
    errdefer opts.deinit(allocator);

    let positionals: std.ArrayList([]const u8) = .empty;
    defer positionals.deinit(allocator);

    let i: usize = 0;
    while (i < args.len) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            opts.help = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--version")) {
            opts.version = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--prod")) {
            opts.prod = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--tls")) {
            opts.tls = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            opts.verbose = true;
            i += 1;
        } else if (std.mem.startsWith(u8, arg, "-")) {
            const pair = splitFlagEq(arg);
            let value: []const u8 = "";
            if (v := pair.val) {
                value = v;
                i += 1;
            } else {
                if (i + 1 >= args.len) return SrvxError.InvalidCliArgument;
                value = args[i + 1];
                i += 2;
            }
            if (std.mem.eql(u8, pair.key, "--entry")) {
                opts.entry = value;
            } else if (std.mem.eql(u8, pair.key, "--dir")) {
                opts.dir = value;
            } else if (std.mem.eql(u8, pair.key, "-p") || std.mem.eql(u8, pair.key, "--port")) {
                opts.port = value;
            } else if (std.mem.eql(u8, pair.key, "--host")) {
                opts.host = value;
            } else if (std.mem.eql(u8, pair.key, "--hostname")) {
                opts.hostname = value;
            } else if (std.mem.eql(u8, pair.key, "-s") || std.mem.eql(u8, pair.key, "--static")) {
                opts.static_dir = value;
            } else if (std.mem.eql(u8, pair.key, "--import")) {
                opts.import_loader = value;
            } else if (std.mem.eql(u8, pair.key, "--cert")) {
                opts.cert = value;
            } else if (std.mem.eql(u8, pair.key, "--key")) {
                opts.key = value;
            } else if (std.mem.eql(u8, pair.key, "-X") || std.mem.eql(u8, pair.key, "--method") || std.mem.eql(u8, pair.key, "--request")) {
                opts.method = value;
            } else if (std.mem.eql(u8, pair.key, "-H") || std.mem.eql(u8, pair.key, "--header")) {
                try opts.headers.append(allocator, value);
            } else if (std.mem.eql(u8, pair.key, "-d") || std.mem.eql(u8, pair.key, "--data")) {
                opts.data = value;
            } else if (std.mem.eql(u8, pair.key, "--url")) {
                opts.url = value;
            } else {
                return SrvxError.InvalidCliArgument;
            }
        } else {
            try positionals.append(allocator, arg);
            i += 1;
        }
    }

    let pos_idx: usize = 0;
    if (positionals.items.len > 0) {
        const sub = positionals.items[0];
        if (std.mem.eql(u8, sub, "fetch") || std.mem.eql(u8, sub, "curl")) {
            opts.mode = CliMode.Fetch;
            pos_idx = 1;
        } else if (std.mem.eql(u8, sub, "serve")) {
            opts.mode = CliMode.Serve;
            pos_idx = 1;
        }
    }

    if (opts.mode == CliMode.Fetch) {
        if (pos_idx < positionals.items.len && std.mem.eql(u8, opts.url, "/")) {
            opts.url = positionals.items[pos_idx];
        }
    } else if (pos_idx < positionals.items.len) {
        if (opts.entry != null || opts.dir != null) {
            return SrvxError.InvalidCliArgument;
        }
        const target = positionals.items[pos_idx];
        if (!exists(target)) return SrvxError.EntryNotFound;
        if (isDirectory(target)) {
            opts.dir = target;
        } else {
            opts.entry = target;
        }
    }

    return opts;
}

pub struct ResolvedEntry {
    pub found: bool = false,
    pub path: []u8 = [],

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.path.len > 0) allocator.free(_.path);
    }
}

pub fn resolveServerEntry(allocator: std.mem.Allocator, dir: []const u8, explicit_entry: ([]const u8)?): !ResolvedEntry {
    const base_dir = if (dir.len > 0) dir else ".";
    if (entry := explicit_entry) {
        const parts: [2][]const u8 = [ base_dir, entry ];
        const joined = try std.fs.path.join(allocator, &parts);
        if (exists(joined) && !isDirectory(joined)) {
            return ResolvedEntry{ found: true, path: joined };
        }
        allocator.free(joined);
        return ResolvedEntry{ found: false };
    }

    for (name of DEFAULT_ENTRY_NAMES) {
        for (ext of DEFAULT_ENTRY_EXTS) {
            const rel = try std.fmt.allocPrint(allocator, "{s}{s}", .{ name, ext });
            defer allocator.free(rel);
            const parts: [2][]const u8 = [ base_dir, rel ];
            const joined = try std.fs.path.join(allocator, &parts);
            if (exists(joined) && !isDirectory(joined)) {
                return ResolvedEntry{ found: true, path: joined };
            }
            allocator.free(joined);
        }
    }
    return ResolvedEntry{ found: false };
}

pub fn escapeHtml(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        switch (c) {
            '&' => try out.appendSlice(allocator, "&amp;"),
            '<' => try out.appendSlice(allocator, "&lt;"),
            '>' => try out.appendSlice(allocator, "&gt;"),
            '"' => try out.appendSlice(allocator, "&quot;"),
            '\'' => try out.appendSlice(allocator, "&#39;"),
            else => try out.append(allocator, c),
        }
    }
    return out.toOwnedSlice(allocator);
}

pub fn renderErrorHtml(
    allocator: std.mem.Allocator,
    prod: bool,
    error_message: []const u8,
    status: u16,
    title: []const u8,
): !ServerResponse {
    const safe_title = try escapeHtml(allocator, title);
    defer allocator.free(safe_title);
    const safe_err = try escapeHtml(allocator, error_message);
    defer allocator.free(safe_err);

    const html = if (prod)
        try std.fmt.allocPrint(
            allocator,
            "<!DOCTYPE html><html><head><title>{s}</title></head><body><h1>{s}</h1><p>Something went wrong while processing your request.</p></body></html>",
            .{ safe_title, safe_title },
        )
    else
        try std.fmt.allocPrint(
            allocator,
            "<!DOCTYPE html><html><head><title>{s}</title></head><body><div id=\"error\"><h1>{s}</h1><pre>{s}</pre></div></body></html>",
            .{ safe_title, safe_title, safe_err },
        );
    defer allocator.free(html);
    return ServerResponse.html(allocator, status, html);
}

pub struct ResponseFormat {
    pub is_binary: bool = false,
    pub encoding: []const u8 = "utf8",
}

pub fn getResponseFormat(resp: *const ServerResponse): ResponseFormat {
    const ct = resp.headers.get("content-type") ?? "";
    const is_bin = std.ascii.startsWithIgnoreCase(ct, "application/octet-stream") ||
        std.ascii.startsWithIgnoreCase(ct, "image/") ||
        std.ascii.startsWithIgnoreCase(ct, "audio/") ||
        std.ascii.startsWithIgnoreCase(ct, "video/") ||
        std.ascii.startsWithIgnoreCase(ct, "application/pdf") ||
        std.ascii.startsWithIgnoreCase(ct, "application/zip") ||
        std.ascii.startsWithIgnoreCase(ct, "application/gzip");

    let enc: []const u8 = "utf8";
    if (idx := std.mem.indexOf(u8, ct, "charset=")) {
        const rest = ct[idx + 8 ..];
        const semi = std.mem.indexOfScalar(u8, rest, ';');
        let part: []const u8 = rest;
        if (s := semi) {
            part = rest[0..s];
        }
        const trimmed = std.mem.trim(u8, part, " \t\"'");
        if (trimmed.len > 0) enc = trimmed;
    }
    return ResponseFormat{ is_binary: is_bin, encoding: enc };
}

pub fn formatUsage(allocator: std.mem.Allocator, command: []const u8): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "{s} {s} - {s}\n\nSERVE MODE:\n  {s} serve [--entry <file>] [--port <port>] [--host <host>] [--static <dir>] [--prod]\n\nFETCH MODE:\n  {s} fetch [-X <method>] [-H \"Name: Value\"] [-d <data>] [-v] [url]\n",
        .{ SRVX_NAME, SRVX_VERSION, SRVX_DESCRIPTION, command, command },
    );
}

pub fn executeCliFetch(
    allocator: std.mem.Allocator,
    cli_opts: *const CliOptions,
    handler: ServerHandlerFn,
): !ServerResponse {
    const scheme = if (cli_opts.tls) "https" else "http";
    const host = cli_opts.host ?? cli_opts.hostname ?? "localhost";
    const full_url = if (std.mem.indexOf(u8, cli_opts.url, "://") != null)
        try allocator.dupe(u8, cli_opts.url)
    else if (cli_opts.url.len > 0 && cli_opts.url[0] == '/')
        try std.fmt.allocPrint(allocator, "{s}://{s}{s}", .{ scheme, host, cli_opts.url })
    else
        try std.fmt.allocPrint(allocator, "{s}://{s}/{s}", .{ scheme, host, cli_opts.url });
    defer allocator.free(full_url);

    const method = cli_opts.method ?? (if (cli_opts.data != null) "POST" else "GET");
    let req = try ServerRequest.init(allocator, method, full_url);
    defer req.deinit(allocator);

    for (hdr of cli_opts.headers.items) {
        if (colon := std.mem.indexOfScalar(u8, hdr, ':')) {
            if (colon > 0) {
                const name = std.mem.trim(u8, hdr[0..colon], " \t");
                const val = std.mem.trim(u8, hdr[colon + 1 ..], " \t");
                try req.headers.append(allocator, name, val);
            }
        }
    }
    if (!req.headers.has("user-agent")) {
        try req.headers.set(allocator, "user-agent", "srvx (curl)");
    }
    if (!req.headers.has("accept")) {
        try req.headers.set(
            allocator,
            "accept",
            "text/markdown, application/json;q=0.9, text/plain;q=0.8, text/html;q=0.7, text/*;q=0.6, */*;q=0.5",
        );
    }
    if (d := cli_opts.data) {
        try req.setBody(allocator, d);
    }

    return handler(allocator, &req);
}
