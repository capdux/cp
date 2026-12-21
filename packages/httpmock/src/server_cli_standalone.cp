// packages/httpmock/src/server_cli_standalone.cp
// Standalone httpmock server CLI argument parser, configuration validation,
// HTTP access-log formatting (CLF & structured JSON), and request/response
// debug dump formatting.
// Mirrors crates.io/httpmock@0.9.0 src/main.rs & standalone server diagnostics.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { HttpMockRequest, HttpMockResponse, statusReasonPhrase } from "./common_types.cp";
import { writeJsonEscapedString } from "./common_util.cp";
import {
    MockServerConfig,
    HttpsConfigBuilder,
    parseExtraSans,
    pushUniqueSan,
} from "./server_builder_tls.cp";

pub const HTTPMOCK_VERSION: []const u8 = "0.9.0";

pub enum CliErrorKind: u8 {
    UnknownFlag,
    MissingValue,
    InvalidPort,
    InvalidNumber,
}

/// Parsed standalone server CLI options mirroring `src/main.rs`.
pub struct StandaloneCliOptions {
    host: []u8 = "",
    port: u16 = 5000,
    expose: bool = false,
    static_mock_dir: ([]u8)? = null,
    disable_access_log: bool = false,
    enable_https: bool = false,
    ca_cert_path: ([]u8)? = null,
    ca_key_path: ([]u8)? = null,
    extra_sans: ([]u8)? = null,
    max_history_len: usize = 1000,
    show_help: bool = false,
    show_version: bool = false,

    pub static fn initDefault(alloc: std.mem.Allocator): StandaloneCliOptions! {
        return StandaloneCliOptions {
            host: try unsafe { alloc.dupe(u8, "127.0.0.1") },
            port: 5000,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host.len > 0) unsafe { alloc.free(_.host); }
        if (d := _.static_mock_dir) unsafe { alloc.free(d); }
        if (c := _.ca_cert_path) unsafe { alloc.free(c); }
        if (k := _.ca_key_path) unsafe { alloc.free(k); }
        if (s := _.extra_sans) unsafe { alloc.free(s); }
        _.host = "";
        _.static_mock_dir = null;
        _.ca_cert_path = null;
        _.ca_key_path = null;
        _.extra_sans = null;
    }

    /// Convert parsed CLI options into a `MockServerConfig`.
    pub fn toServerConfig(alloc: std.mem.Allocator): MockServerConfig! {
        let cfg = try MockServerConfig.initDefault(alloc);
        errdefer cfg.deinit(alloc);

        const bind_host: []const u8 = if (_.expose) "0.0.0.0" else _.host;
        const hc = try unsafe { alloc.dupe(u8, bind_host) };
        if (cfg.bind_host.len > 0) unsafe { alloc.free(cfg.bind_host); }
        cfg.bind_host = hc;
        cfg.port = _.port;
        cfg.max_history_len = _.max_history_len;

        if (_.enable_https) {
            let hb = HttpsConfigBuilder.init(alloc);
            errdefer hb.deinit();
            if (sans_raw := _.extra_sans) {
                let parsed = try parseExtraSans(alloc, sans_raw);
                defer {
                    for (*e of parsed.items) e.deinit(alloc);
                    parsed.deinit(alloc);
                }
                for (e of parsed.items) {
                    try pushUniqueSan(alloc, &hb.cfg.extra_sans, try e.clone(alloc));
                }
            }
            cfg.https = hb.build();
        }
        return cfg;
    }
}

/// Parse standalone CLI arguments slice (excluding argv[0]).
pub fn parseStandaloneCliArgs(
    alloc: std.mem.Allocator,
    args: []const []const u8,
): StandaloneCliOptions! {
    let opts = try StandaloneCliOptions.initDefault(alloc);
    errdefer opts.deinit(alloc);

    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            opts.show_help = true;
        } else if (std.mem.eql(u8, arg, "-V") || std.mem.eql(u8, arg, "--version")) {
            opts.show_version = true;
        } else if (std.mem.eql(u8, arg, "-e") || std.mem.eql(u8, arg, "--expose")) {
            opts.expose = true;
        } else if (std.mem.eql(u8, arg, "--disable-access-log")) {
            opts.disable_access_log = true;
        } else if (std.mem.eql(u8, arg, "--https")) {
            opts.enable_https = true;
        } else if (std.mem.eql(u8, arg, "-p") || std.mem.eql(u8, arg, "--port")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            opts.port = std.fmt.parseInt(u16, args[i], 10) catch return error.InvalidRequirement;
        } else if (std.mem.startsWith(u8, arg, "--port=")) {
            opts.port = std.fmt.parseInt(u16, arg[7..], 10) catch return error.InvalidRequirement;
        } else if (std.mem.eql(u8, arg, "--host")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            const hc = try unsafe { alloc.dupe(u8, args[i]) };
            if (opts.host.len > 0) unsafe { alloc.free(opts.host); }
            opts.host = hc;
        } else if (std.mem.startsWith(u8, arg, "--host=")) {
            const hc = try unsafe { alloc.dupe(u8, arg[7..]) };
            if (opts.host.len > 0) unsafe { alloc.free(opts.host); }
            opts.host = hc;
        } else if (std.mem.eql(u8, arg, "-m") || std.mem.eql(u8, arg, "--static-mock-dir")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            const dc = try unsafe { alloc.dupe(u8, args[i]) };
            if (old := opts.static_mock_dir) unsafe { alloc.free(old); }
            opts.static_mock_dir = dc;
        } else if (std.mem.startsWith(u8, arg, "--static-mock-dir=")) {
            const dc = try unsafe { alloc.dupe(u8, arg[18..]) };
            if (old := opts.static_mock_dir) unsafe { alloc.free(old); }
            opts.static_mock_dir = dc;
        } else if (std.mem.eql(u8, arg, "--extra-sans")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            const sc = try unsafe { alloc.dupe(u8, args[i]) };
            if (old := opts.extra_sans) unsafe { alloc.free(old); }
            opts.extra_sans = sc;
        } else if (std.mem.eql(u8, arg, "--max-history")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            opts.max_history_len = std.fmt.parseInt(usize, args[i], 10) catch return error.InvalidRequirement;
        } else if (std.mem.eql(u8, arg, "--ca-cert")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            const cc = try unsafe { alloc.dupe(u8, args[i]) };
            if (old := opts.ca_cert_path) unsafe { alloc.free(old); }
            opts.ca_cert_path = cc;
        } else if (std.mem.eql(u8, arg, "--ca-key")) {
            i += 1;
            if (i >= args.len) return error.InvalidRequirement;
            const kc = try unsafe { alloc.dupe(u8, args[i]) };
            if (old := opts.ca_key_path) unsafe { alloc.free(old); }
            opts.ca_key_path = kc;
        } else {
            return error.InvalidRequirement;
        }
    }

    return opts;
}

/// Format CLI usage text for standalone `httpmock` server.
pub fn formatStandaloneHelp(): []const u8 {
    const text =
        \\httpmock standalone mock server (v0.9.0)
        \\
        \\USAGE:
        \\    httpmock [OPTIONS]
        \\
        \\OPTIONS:
        \\    -p, --port <PORT>                Port to listen on (default: 5000)
        \\        --host <HOST>                Host interface to bind (default: 127.0.0.1)
        \\    -e, --expose                     Bind to 0.0.0.0 for external access
        \\    -m, --static-mock-dir <DIR>      Directory containing YAML static mock files
        \\        --https                      Enable HTTPS listener with dynamic SAN certs
        \\        --ca-cert <PATH>             Custom CA certificate PEM path
        \\        --ca-key <PATH>              Custom CA private key PEM path
        \\        --extra-sans <LIST>          Comma-separated extra SAN entries
        \\        --max-history <N>            Maximum request history entries (default: 1000)
        \\        --disable-access-log         Disable HTTP access logging
        \\    -h, --help                       Print help information
        \\    -V, --version                    Print version information
        \\
    ;
    return text;
}

// ============================================================================
// Access Log & Debug Diagnostic Formatters
// ============================================================================

/// Format an HTTP request/response pair in Common/Combined Log Format.
pub fn formatAccessLogLine(
    alloc: std.mem.Allocator,
    client_addr: []const u8,
    req: *const HttpMockRequest,
    resp: *const HttpMockResponse,
    latency_ms: u64,
): []u8! {
    const origin = try req.uri.formatOriginForm(alloc);
    defer { unsafe { alloc.free(origin); } }
    const ua = req.headerValue("user-agent") ?? "-";
    return try std.fmt.allocPrint(
        alloc,
        "{s} \"{s} {s} HTTP/1.1\" {d} {d} {d}ms \"{s}\"",
        .{ client_addr, req.methodStr(), origin, resp.status, resp.body.len(), latency_ms, ua },
    );
}

/// Format an HTTP request/response pair as a structured JSON access log entry.
pub fn formatAccessLogJson(
    alloc: std.mem.Allocator,
    client_addr: []const u8,
    req: *const HttpMockRequest,
    resp: *const HttpMockResponse,
    latency_ms: u64,
): []u8! {
    const origin = try req.uri.formatOriginForm(alloc);
    defer { unsafe { alloc.free(origin); } }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"client\":");
    try writeJsonEscapedString(alloc, &out, client_addr);
    try out.appendSlice(alloc, ",\"method\":");
    try writeJsonEscapedString(alloc, &out, req.methodStr());
    try out.appendSlice(alloc, ",\"target\":");
    try writeJsonEscapedString(alloc, &out, origin);
    const tail = try std.fmt.allocPrint(
        alloc,
        ",\"status\":{d},\"bytes\":{d},\"latency_ms\":{d}}}",
        .{ resp.status, resp.body.len(), latency_ms },
    );
    defer { unsafe { alloc.free(tail); } }
    try out.appendSlice(alloc, tail);
    return try out.toOwnedSlice(alloc);
}

/// Pretty-print an `HttpMockRequest` for debugging and trace output.
pub fn formatRequestDebug(alloc: std.mem.Allocator, req: *const HttpMockRequest): []u8! {
    let out = OwnedBytes.init(alloc);

    const origin = try req.uri.formatOriginForm(alloc);
    defer { unsafe { alloc.free(origin); } }

    const first = try std.fmt.allocPrint(alloc, ">>> {s} {s}\n", .{ req.methodStr(), origin });
    defer { unsafe { alloc.free(first); } }
    try out.appendSlice(first);

    if (sch := req.scheme()) {
        const line = try std.fmt.allocPrint(alloc, "    scheme: {s}\n", .{sch});
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(line);
    }
    if (h := req.host()) {
        const line = try std.fmt.allocPrint(alloc, "    host:   {s}\n", .{h});
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(line);
    }
    if (p := req.port()) {
        const line = try std.fmt.allocPrint(alloc, "    port:   {d}\n", .{p});
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(line);
    }
    for (hdr of req.headers.items) {
        const line = try std.fmt.allocPrint(alloc, "    {s}: {s}\n", .{ hdr.key, hdr.value });
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(line);
    }
    if (!req.body.isEmpty()) {
        try out.appendSlice("\n");
        if (req.body.isUtf8()) {
            try out.appendSlice(req.body.asSlice());
        } else {
            const hex = try req.body.toHexString(alloc);
            defer { unsafe { alloc.free(hex); } }
            try out.appendSlice("<binary:0x");
            try out.appendSlice(hex);
            try out.appendByte('>');
        }
        try out.appendByte('\n');
    }
    return try out.toOwnedSlice();
}

/// Pretty-print an `HttpMockResponse` for debugging and trace output.
pub fn formatResponseDebug(alloc: std.mem.Allocator, resp: *const HttpMockResponse): []u8! {
    let out = OwnedBytes.init(alloc);

    const first = try std.fmt.allocPrint(
        alloc,
        "<<< HTTP/1.1 {d} {s}\n",
        .{ resp.status, statusReasonPhrase(resp.status) },
    );
    defer { unsafe { alloc.free(first); } }
    try out.appendSlice(first);

    for (hdr of resp.headers.items) {
        const line = try std.fmt.allocPrint(alloc, "    {s}: {s}\n", .{ hdr.key, hdr.value });
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(line);
    }
    if (!resp.body.isEmpty()) {
        try out.appendByte('\n');
        if (resp.body.isUtf8()) {
            try out.appendSlice(resp.body.asSlice());
        } else {
            const hex = try resp.body.toHexString(alloc);
            defer { unsafe { alloc.free(hex); } }
            try out.appendSlice("<binary:0x");
            try out.appendSlice(hex);
            try out.appendByte('>');
        }
        try out.appendByte('\n');
    }
    return try out.toOwnedSlice();
}
