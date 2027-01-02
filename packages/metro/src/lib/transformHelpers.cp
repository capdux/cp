// packages/metro/src/lib/transformHelpers.cp — Transform option calculation, inline-requires blocklist,
// transform profile resolution, and WebSocket server handshake/frame helpers.
// Ports:
//   - src/lib/transformHelpers.js
//   - src/lib/createWebsocketServer.js
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

import { strEq } from "cap:ascii";
import { sha1Raw } from "cap:crypto";
import { JsTransformerConfig } from "../../../metro-transform-worker/src/index.cp";
import {
    MetroError,
    KeyValue,
    MetroTransformOptions,
    MetroResolverOptions,
    GraphTraversalOptions,
} from "../types.cp";
import { Bundler } from "../bundler.cp";
import { DependencyGraph, ResolutionResult } from "../nodeHaste.cp";

// ---------------------------------------------------------------------------
// transformHelpers.js — Transformer option resolution & profile configuration
// ---------------------------------------------------------------------------

pub enum TransformProfile {
    Default = 0,
    HermesStable = 1,
    HermesCanary = 2,
}

pub fn parseTransformProfile(name: []const u8): TransformProfile {
    if (strEq(name, "hermes-stable")) { return TransformProfile.HermesStable; }
    if (strEq(name, "hermes-canary")) { return TransformProfile.HermesCanary; }
    return TransformProfile.Default;
}

pub fn transformProfileToString(profile: TransformProfile): []const u8 {
    return switch (profile) {
        TransformProfile.Default => "default",
        TransformProfile.HermesStable => "hermes-stable",
        TransformProfile.HermesCanary => "hermes-canary",
    };
}

/// Inline-requires configuration matching Metro's `getTransformOptions`.
pub struct InlineRequiresConfig {
    pub enabled: bool = false,
    pub block_list: ManagedStringMap<bool> = ManagedStringMap<bool>.init(std.heap.page_allocator),
    pub non_inlined_requires: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),

    pub static fn init(enabled: bool): InlineRequiresConfig {
        return InlineRequiresConfig{
            enabled: enabled,
            block_list: ManagedStringMap<bool>.init(std.heap.page_allocator),
            non_inlined_requires: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.block_list.deinit();
        _.non_inlined_requires.deinit();
    }

    pub fn addBlockedModule(*_, allocator: std.mem.Allocator, module_path: []const u8): !void {
        if (_.block_list.capacity() == 0) { _.block_list.alloc = allocator; }
        try _.block_list.put(module_path, true);
    }

    pub fn isBlocked(module_path: []const u8): bool {
        return _.block_list.contains(module_path);
    }

    pub fn shouldInlineForModule(module_path: []const u8): bool {
        if (!_.enabled) {
            return false;
        }
        return !_.block_list.contains(module_path);
    }
}

/// Computed per-module transformer options produced by `calcTransformerOptions`.
pub struct CalculatedTransformOptions {
    pub base: MetroTransformOptions = MetroTransformOptions{},
    pub profile: TransformProfile = TransformProfile.Default,
    pub inline_requires_enabled: bool = false,
    pub preloaded_modules: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub ram_groups: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub enable_babel_runtime: bool = true,

    pub static fn init(base: MetroTransformOptions): CalculatedTransformOptions {
        return CalculatedTransformOptions{
            base: base,
            profile: parseTransformProfile(base.unstable_transform_profile),
            inline_requires_enabled: base.inline_requires,
            preloaded_modules: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            ram_groups: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            enable_babel_runtime: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.preloaded_modules.deinit();
        _.ram_groups.deinit();
    }
}

/// Compute effective transformer options for an entry file and transform profile.
pub fn calcTransformerOptions(
    allocator: std.mem.Allocator,
    entry_files: []const []const u8,
    base_options: MetroTransformOptions,
    inline_cfg: InlineRequiresConfig,
    preloaded_modules: []const []const u8,
    ram_groups: []const []const u8,
): !CalculatedTransformOptions {
    const inline_enabled = base_options.inline_requires || inline_cfg.enabled;
    const eff_base = MetroTransformOptions{
        custom_transform_options: base_options.custom_transform_options,
        dev: base_options.dev,
        experimental_import_support: base_options.experimental_import_support,
        hot: base_options.hot,
        inline_platform: base_options.inline_platform,
        inline_requires: inline_enabled,
        minify: base_options.minify,
        platform: base_options.platform,
        type_kind: base_options.type_kind,
        unstable_transform_profile: base_options.unstable_transform_profile,
    };
    let calc = CalculatedTransformOptions.init(eff_base);
    calc.preloaded_modules.alloc = allocator;
    calc.ram_groups.alloc = allocator;
    errdefer calc.deinit(allocator);
    calc.inline_requires_enabled = inline_enabled;

    // Hermes profiles disable certain Babel runtime transforms and adjust defaults
    if (calc.profile == TransformProfile.HermesStable || calc.profile == TransformProfile.HermesCanary) {
        calc.enable_babel_runtime = false;
    }

    for (pm of preloaded_modules) {
        try calc.preloaded_modules.push(pm);
    }
    for (rg of ram_groups) {
        try calc.ram_groups.push(rg);
    }
    * = entry_files;

    return calc;
}

/// Remove inlineRequires blockList for a specific file path (port of `removeInlineRequiresBlockListFromOptions`).
pub fn resolveInlineRequiresForPath(
    base_options: MetroTransformOptions,
    inline_cfg: InlineRequiresConfig,
    file_path: []const u8,
): MetroTransformOptions {
    return MetroTransformOptions{
        custom_transform_options: base_options.custom_transform_options,
        dev: base_options.dev,
        experimental_import_support: base_options.experimental_import_support,
        hot: base_options.hot,
        inline_platform: base_options.inline_platform,
        inline_requires: inline_cfg.shouldInlineForModule(file_path),
        minify: base_options.minify,
        platform: base_options.platform,
        type_kind: base_options.type_kind,
        unstable_transform_profile: base_options.unstable_transform_profile,
    };
}

/// Resolve a dependency using a Bundler's DependencyGraph (port of `getResolveDependencyFn`).
pub fn resolveDependencyWithBundler(
    allocator: std.mem.Allocator,
    bundler: *Bundler,
    from_file: []const u8,
    to_specifier: []const u8,
    platform: ([]const u8)?,
    resolver_options: MetroResolverOptions,
): !ResolutionResult {
    * = resolver_options;
    return try bundler.dep_graph.resolveDependency(allocator, from_file, to_specifier, platform);
}

/// Transform a single file using a Bundler with per-module inline-requires resolution.
pub fn transformFileWithHelpers(
    allocator: std.mem.Allocator,
    bundler: *Bundler,
    file_path: []const u8,
    base_options: MetroTransformOptions,
    inline_cfg: InlineRequiresConfig,
): ![]const u8 {
    const per_file_opts = resolveInlineRequiresForPath(base_options, inline_cfg, file_path);
    let tx = try bundler.transformFile(allocator, file_path, per_file_opts);
    defer tx.deinit(allocator);
    if (tx.output.items.len == 0) {
        return MetroError.TransformFailed;
    }
    return tx.output.items[0].code;
}

// ---------------------------------------------------------------------------
// createWebsocketServer.js — RFC 6455 WebSocket handshake & frame codec for Metro HMR/Inspector
// ---------------------------------------------------------------------------

pub const WS_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

pub enum WsOpcode {
    Continuation = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
}

pub struct WsFrame {
    pub fin: bool = true,
    pub opcode: WsOpcode = WsOpcode.Text,
    pub masked: bool = false,
    pub payload: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.payload.len > 0) {
            unsafe { allocator.free(_.payload); }
            _.payload = &.{};
        }
    }
}

/// Compute RFC 6455 `Sec-WebSocket-Accept` header value from `Sec-WebSocket-Key`.
pub fn computeWebSocketAcceptKey(allocator: std.mem.Allocator, client_key: []const u8): ![]u8 {
    const trimmed = std.mem.trim(u8, client_key, " \t\r\n");
    const combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ trimmed, WS_GUID });
    defer { unsafe { allocator.free(combined); } }
    let digest: [20]u8 = std.mem.zeroes([20]u8);
    sha1Raw(&digest, combined);
    const enc = std.base64.standard.Encoder;
    let out = try unsafe { allocator.alloc(u8, enc.calcSize(digest.len)) };
    * = enc.encode(out, &digest);
    return out;
}

/// Build an HTTP 101 Switching Protocols response for a WebSocket upgrade request.
pub fn buildWebSocketHandshakeResponse(allocator: std.mem.Allocator, client_key: []const u8): ![]u8 {
    const accept = try computeWebSocketAcceptKey(allocator, client_key);
    defer { unsafe { allocator.free(accept); } }
    return try std.fmt.allocPrint(
        allocator,
        "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {s}\r\n\r\n",
        .{accept},
    );
}

/// Encode a server-to-client (unmasked) WebSocket frame.
pub fn encodeWebSocketFrame(allocator: std.mem.Allocator, opcode: WsOpcode, payload: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const first_byte: u8 = 0x80 | @as(u8, @intFromEnum(opcode));
    try out.appendByte(first_byte);

    if (payload.len < 126) {
        try out.appendByte(@as(u8, @intCast(payload.len)));
    } else if (payload.len <= 65535) {
        try out.appendByte(126);
        try out.appendByte(@as(u8, @intCast((payload.len >> 8) & 0xFF)));
        try out.appendByte(@as(u8, @intCast(payload.len & 0xFF)));
    } else {
        try out.appendByte(127);
        const len64: u64 = @intCast(payload.len);
        let shift: u6 = 56;
        let b_idx: usize = 0;
        while (b_idx < 8) : (b_idx += 1) {
            try out.appendByte(@as(u8, @truncate((len64 >> shift) & 0xFF)));
            if (shift >= 8) { shift -= 8; }
        }
    }

    try out.appendSlice(payload);
    return try out.toOwnedSlice();
}

/// Decode a single WebSocket frame (masked or unmasked).
pub fn decodeWebSocketFrame(allocator: std.mem.Allocator, raw: []const u8): !WsFrame {
    if (raw.len < 2) {
        return MetroError.BadRequest;
    }
    const fin = (raw[0] & 0x80) != 0;
    const op_bits = raw[0] & 0x0F;
    const opcode: WsOpcode = switch (op_bits) {
        0x0 => WsOpcode.Continuation,
        0x1 => WsOpcode.Text,
        0x2 => WsOpcode.Binary,
        0x8 => WsOpcode.Close,
        0x9 => WsOpcode.Ping,
        0xA => WsOpcode.Pong,
        else => return MetroError.BadRequest,
    };

    const masked = (raw[1] & 0x80) != 0;
    let payload_len: usize = @as(usize, raw[1] & 0x7F);
    let off: usize = 2;

    if (payload_len == 126) {
        if (raw.len < 4) { return MetroError.BadRequest; }
        payload_len = (@as(usize, raw[2]) << 8) | @as(usize, raw[3]);
        off = 4;
    } else if (payload_len == 127) {
        if (raw.len < 10) { return MetroError.BadRequest; }
        let len64: u64 = 0;
        let k: usize = 0;
        while (k < 8) : (k += 1) {
            len64 = (len64 << 8) | @as(u64, raw[2 + k]);
        }
        payload_len = @intCast(len64);
        off = 10;
    }

    let mask_key: [4]u8 = std.mem.zeroes([4]u8);
    if (masked) {
        if (raw.len < off + 4) { return MetroError.BadRequest; }
        @memcpy(&mask_key, raw[off .. off + 4]);
        off += 4;
    }

    if (raw.len < off + payload_len) {
        return MetroError.BadRequest;
    }

    let payload = try unsafe { allocator.alloc(u8, payload_len) };
    let i: usize = 0;
    while (i < payload_len) : (i += 1) {
        payload[i] = if (masked) raw[off + i] ^ mask_key[i % 4] else raw[off + i];
    }

    return WsFrame{
        fin: fin,
        opcode: opcode,
        masked: masked,
        payload: payload,
    };
}

/// Manages WebSocket endpoints (e.g. `/hot`, `/message`, `/inspector/device`) on Metro Server.
pub struct WebSocketEndpointRegistry {
    pub endpoints: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    pub total_connections: usize = 0,
    pub active_connections: usize = 0,

    pub static fn init(): WebSocketEndpointRegistry {
        return WebSocketEndpointRegistry{
            endpoints: ManagedStringMap<usize>.init(std.heap.page_allocator),
            total_connections: 0,
            active_connections: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.endpoints.deinit();
    }

    pub fn registerEndpoint(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        if (_.endpoints.capacity() == 0) { _.endpoints.alloc = allocator; }
        if (!_.endpoints.contains(path)) {
            try _.endpoints.put(path, 0);
        }
    }

    pub fn hasEndpoint(path: []const u8): bool {
        return _.endpoints.contains(path);
    }

    pub fn recordConnect(*_, path: []const u8): bool {
        if (cnt := _.endpoints.getPtr(path)) {
            cnt.* += 1;
            _.total_connections += 1;
            _.active_connections += 1;
            return true;
        }
        return false;
    }

    pub fn recordDisconnect(*_, path: []const u8) {
        if (cnt := _.endpoints.getPtr(path)) {
            if (cnt.* > 0) { cnt.* -= 1; }
        }
        if (_.active_connections > 0) {
            _.active_connections -= 1;
        }
    }
}
