// metro-cache/src/httpStore.cp — HttpStore & HttpGetStore with framing, retry policy & URL resolution
const std = @import("std");
import { strEq } from "cap:ascii";
import { CacheValue, CacheValueKind, HttpError, NetworkError } from "./types.cp";
import { bytesToHex } from "./stableHash.cp";

pub const NULL_BYTE: u8 = 0x00;
pub const DEFAULT_TIMEOUT_MS: u32 = 5000;
pub const DEFAULT_MAX_SOCKETS: u32 = 64;
pub const DEFAULT_MAX_DELAY_MS: u32 = 30000;

pub struct KeyValuePair {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct HttpEndpointOptions {
    pub endpoint: []const u8,
    pub timeout: u32 = DEFAULT_TIMEOUT_MS,
    pub max_sockets: u32 = DEFAULT_MAX_SOCKETS,
    pub max_attempts: u32 = 1,
    pub debug: bool = false,
    pub retry_network_errors: bool = false,
    pub headers: []const KeyValuePair = &.{},
    pub params: []const KeyValuePair = &.{},
    pub additional_success_statuses: []const u16 = &.{},
    pub retry_statuses: []const u16 = &.{},
    pub proxy: ([]const u8)? = null,
}

pub struct HttpEndpointConfig {
    pub scheme: []const u8,
    pub host: []const u8,
    pub port: u16,
    pub path: []const u8,
    pub timeout: u32,
    pub max_sockets: u32,
    pub max_attempts: u32,
    pub debug: bool,
    pub retry_network_errors: bool,
    pub headers: []const KeyValuePair,
    pub params: []const KeyValuePair,
    pub additional_success_statuses: []const u16,
    pub retry_statuses: []const u16,
    pub proxy: ([]const u8)?,

    pub static fn parse(options: HttpEndpointOptions): !HttpEndpointConfig {
        const uri = std.Uri.parse(options.endpoint) catch return error.InvalidEndpoint;
        const host_comp = uri.host orelse return error.InvalidEndpoint;
        const host_str = switch (host_comp) {
            .raw => |s| s,
            .percent_encoded => |s| s,
        };
        if (host_str.len == 0) return error.InvalidEndpoint;
        const path_str = switch (uri.path) {
            .raw => |s| s,
            .percent_encoded => |s| s,
        };
        const is_https = strEq(uri.scheme, "https");
        const is_http = strEq(uri.scheme, "http");
        if (!is_http && !is_https) return error.InvalidEndpoint;
        const default_port: u16 = if (is_https) 443 else 80;
        return HttpEndpointConfig{
            scheme: uri.scheme,
            host: host_str,
            port: uri.port orelse default_port,
            path: if (path_str.len == 0) "/" else path_str,
            timeout: if (options.timeout == 0) DEFAULT_TIMEOUT_MS else options.timeout,
            max_sockets: if (options.max_sockets == 0) DEFAULT_MAX_SOCKETS else options.max_sockets,
            max_attempts: if (options.max_attempts == 0) 1 else options.max_attempts,
            debug: options.debug,
            retry_network_errors: options.retry_network_errors,
            headers: options.headers,
            params: options.params,
            additional_success_statuses: options.additional_success_statuses,
            retry_statuses: options.retry_statuses,
            proxy: options.proxy,
        };
    }

    pub fn isAdditionalSuccessStatus(code: u16): bool {
        for (s of _.additional_success_statuses) { if (s == code) return true; }
        return false;
    }
    pub fn shouldRetryHttpStatus(code: u16): bool {
        for (s of _.retry_statuses) { if (s == code) return true; }
        return false;
    }

    pub fn buildRequestPath(allocator: std.mem.Allocator, key: []const u8, extra_params: []const KeyValuePair): ![]u8 {
        const hex_key = try bytesToHex(allocator, key);
        defer allocator.free(hex_key);
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        try out.appendSlice(allocator, _.path);
        if (_.path.len == 0 || _.path[_.path.len - 1] != '/') {
            try out.append(allocator, '/');
        }
        try out.appendSlice(allocator, hex_key);

        if (_.params.len + extra_params.len > 0) {
            try out.append(allocator, '?');
            let first = true;
            for (p of _.params) {
                if (!first) try out.append(allocator, '&');
                try out.appendSlice(allocator, p.key);
                try out.append(allocator, '=');
                try out.appendSlice(allocator, p.value);
                first = false;
            }
            for (p of extra_params) {
                if (!first) try out.append(allocator, '&');
                try out.appendSlice(allocator, p.key);
                try out.append(allocator, '=');
                try out.appendSlice(allocator, p.value);
                first = false;
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct HttpResponseMock {
    pub status_code: u16,
    pub body: []const u8,
    pub network_error: ([]const u8)? = null,
}

pub fn encodeWirePayload(allocator: std.mem.Allocator, value: *const CacheValue): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    if (value.kind == CacheValueKind.Binary) {
        try out.append(allocator, NULL_BYTE);
        try out.appendSlice(allocator, value.data);
    } else {
        try out.appendSlice(allocator, if (value.data.len == 0) "null" else value.data);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn decodeWirePayload(allocator: std.mem.Allocator, raw: []const u8): !CacheValue {
    if (raw.len > 0 && raw[0] == NULL_BYTE) {
        return try CacheValue.binary(allocator, raw[1..]);
    }
    let parsed = std.json.parseFromSlice(std.json.Value, allocator, raw, .{}) catch {
        return error.InvalidJson;
    };
    parsed.deinit();
    return try CacheValue.json(allocator, raw);
}

pub fn computeBackoffDelayMs(attempt: u32, base_delay_ms: u32, max_delay_ms: u32): u32 {
    if (attempt <= 1) return base_delay_ms;
    const shift: u5 = @intCast(@min(attempt - 1, 16));
    const doubled: u64 = @as(u64, base_delay_ms) << shift;
    if (doubled > max_delay_ms) return max_delay_ms;
    return @intCast(doubled);
}

pub struct HttpStoreOptions {
    pub endpoint: []const u8,
    pub timeout: u32 = DEFAULT_TIMEOUT_MS,
    pub max_sockets: u32 = DEFAULT_MAX_SOCKETS,
    pub max_attempts: u32 = 1,
    pub debug: bool = false,
    pub retry_network_errors: bool = false,
    pub headers: []const KeyValuePair = &.{},
    pub params: []const KeyValuePair = &.{},
    pub additional_success_statuses: []const u16 = &.{},
    pub retry_statuses: []const u16 = &.{},
    pub get_options: HttpEndpointOptions? = null,
    pub set_options: HttpEndpointOptions? = null,
    pub max_in_flight_reads: usize = 0,
}

pub struct HttpStore {
    pub get_endpoint: HttpEndpointConfig,
    pub set_endpoint: HttpEndpointConfig,
    pub name: []const u8 = "HttpStore",
    pub last_http_error: HttpError? = null,
    pub last_network_error: NetworkError? = null,
    pub memory_backing: std.StringHashMapUnmanaged([]u8) = .{},

    pub static fn init(options: HttpStoreOptions): !HttpStore {
        const base = HttpEndpointOptions{
            endpoint: options.endpoint,
            timeout: options.timeout,
            max_sockets: options.max_sockets,
            max_attempts: options.max_attempts,
            debug: options.debug,
            retry_network_errors: options.retry_network_errors,
            headers: options.headers,
            params: options.params,
            additional_success_statuses: options.additional_success_statuses,
            retry_statuses: options.retry_statuses,
        };
        return HttpStore{
            get_endpoint: try HttpEndpointConfig.parse(options.get_options orelse base),
            set_endpoint: try HttpEndpointConfig.parse(options.set_options orelse base),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let it = _.memory_backing.iterator();
        while (entry := it.next()) {
            allocator.free(entry.key_ptr.*);
            allocator.free(entry.value_ptr.*);
        }
        _.memory_backing.deinit(allocator);
    }

    pub fn handleGetResponse(*_, allocator: std.mem.Allocator, res: HttpResponseMock): !CacheValue? {
        if (net_err := res.network_error) {
            _.last_network_error = NetworkError.init(net_err, "ENETWORK");
            return error.NetworkFailure;
        }
        if (res.status_code == 404) return null;
        if (res.status_code != 200 && !_.get_endpoint.isAdditionalSuccessStatus(res.status_code)) {
            _.last_http_error = HttpError.init("HTTP error", res.status_code);
            return error.HttpFailure;
        }
        return try decodeWirePayload(allocator, res.body);
    }

    pub fn handleSetResponse(*_, res: HttpResponseMock): !void {
        if (net_err := res.network_error) {
            _.last_network_error = NetworkError.init(net_err, "ENETWORK");
            return error.NetworkFailure;
        }
        const ok = (res.status_code >= 200 && res.status_code <= 299) ||
            _.set_endpoint.isAdditionalSuccessStatus(res.status_code);
        if (!ok) {
            _.last_http_error = HttpError.init("HTTP error", res.status_code);
            return error.HttpFailure;
        }
    }

    pub fn get(allocator: std.mem.Allocator, key: []const u8): !CacheValue? {
        const path = try _.get_endpoint.buildRequestPath(allocator, key, &.{});
        defer allocator.free(path);
        if (raw := _.memory_backing.get(path)) return try decodeWirePayload(allocator, raw);
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: *const CacheValue): !void {
        const path = try _.set_endpoint.buildRequestPath(allocator, key, &.{});
        errdefer allocator.free(path);
        const wire = try encodeWirePayload(allocator, value);
        errdefer allocator.free(wire);
        if (old := _.memory_backing.fetchRemove(path)) {
            allocator.free(old.key);
            allocator.free(old.value);
        }
        try _.memory_backing.put(allocator, path, wire);
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let it = _.memory_backing.iterator();
        while (entry := it.next()) {
            allocator.free(entry.key_ptr.*);
            allocator.free(entry.value_ptr.*);
        }
        _.memory_backing.clearRetainingCapacity();
    }
}

pub struct HttpGetStore {
    pub store: HttpStore,
    pub warned: bool = false,
    pub max_in_flight_reads: usize = 0,
    pub in_flight_reads: usize = 0,
    pub warning_count: usize = 0,
    pub name: []const u8 = "HttpGetStore",

    pub static fn init(options: HttpStoreOptions): !HttpGetStore {
        return HttpGetStore{ store: try HttpStore.init(options), max_in_flight_reads: options.max_in_flight_reads };
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.store.deinit(allocator); }

    pub fn get(*_, allocator: std.mem.Allocator, key: []const u8): !CacheValue? {
        if (_.max_in_flight_reads > 0 && _.in_flight_reads >= _.max_in_flight_reads) return null;
        _.in_flight_reads += 1;
        defer _.in_flight_reads -= 1;
        return _.store.get(allocator, key) catch |e| {
            if (e == error.HttpFailure || e == error.NetworkFailure) {
                _.recordWarning();
                return null;
            }
            return e;
        };
    }

    pub fn set(*_, _: std.mem.Allocator, _: []const u8, _: *const CacheValue): !void {}

    pub fn recordWarning(*_) {
        if (!_.warned) {
            _.warned = true;
            _.warning_count += 1;
        }
    }
}
