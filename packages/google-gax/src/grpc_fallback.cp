// packages/google-gax/src/grpc_fallback.cp
// Pure-CP port of `google-gax@6.18.0` `grpc.js`, `fallback.js`, `fallbackRest.js`,
// `fallbackServiceStub.js`, and `protobuf.js`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { KeyValueParam } from "./routing_header.cp";

pub const DEFAULT_UNIVERSE_DOMAIN: string = "googleapis.com";

/// Client transport mode (`grpc` vs `rest` / `proto3-json` fallback).
pub enum TransportMode {
    Grpc = 0,
    FallbackProto = 1,
    FallbackRest = 2,
}

/// Client initialization options (`GrpcClientOptions` / `ClientOptions`).
pub struct GrpcClientOptions {
    pub servicePath: string = "";
    pub port: u16 = 443;
    pub universeDomain: string = DEFAULT_UNIVERSE_DOMAIN;
    pub apiEndpoint: string = "";
    pub apiKey: string = "";
    pub quotaProjectId: string = "";
    pub fallback: TransportMode = TransportMode.Grpc;
    pub useMtls: bool = false;
    pub clientLibName: string = "gax";
    pub clientLibVersion: string = "6.18.0";
}

/// Resolve effective API endpoint respecting `apiEndpoint`, `universeDomain`, and mTLS (`determineEndpoint`).
pub fn resolveApiEndpoint(alloc: std.mem.Allocator, opts: GrpcClientOptions, defaultServiceHost: string): []u8! {
    if (opts.apiEndpoint.len > 0) return unsafe { alloc.dupe(u8, opts.apiEndpoint) };
    const domain = if (opts.universeDomain.len > 0) opts.universeDomain else DEFAULT_UNIVERSE_DOMAIN;

    // Replace trailing `.googleapis.com` with custom universeDomain if different
    let host = defaultServiceHost;
    if (std.mem.endsWith(u8, host, ".googleapis.com") && !std.mem.eql(u8, domain, DEFAULT_UNIVERSE_DOMAIN)) {
        const prefix = host[0 .. host.len - "googleapis.com".len];
        if (opts.useMtls) {
            return std.fmt.allocPrint(alloc, "{s}mtls.{s}", .{ prefix, domain });
        }
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, domain });
    }
    if (opts.useMtls && std.mem.endsWith(u8, host, ".googleapis.com")) {
        const prefix = host[0 .. host.len - "googleapis.com".len];
        return std.fmt.allocPrint(alloc, "{s}mtls.googleapis.com", .{ prefix });
    }
    return unsafe { alloc.dupe(u8, host) };
}

/// Build standard `x-goog-api-client` metadata header (`gl-cp/0.1 gax/6.18.0 grpc/1.0`).
pub fn buildApiClientHeader(alloc: std.mem.Allocator, libName: string, libVer: string, transport: TransportMode): []u8! {
    const tr = switch (transport) {
        TransportMode.Grpc => "grpc/1.0",
        TransportMode.FallbackProto => "gax-fallback/6.18.0",
        TransportMode.FallbackRest => "rest/6.18.0",
    };
    return std.fmt.allocPrint(alloc, "gl-cp/0.1 {s}/{s} {s}", .{ libName, libVer, tr });
}

/// Build standard RPC request headers (`x-goog-api-client`, `x-goog-user-project`, `x-goog-api-key`, `Authorization`).
pub fn buildRpcHeaders(
    alloc: std.mem.Allocator,
    opts: GrpcClientOptions,
    bearerToken: string,
    routingHeader: string,
): ManagedVec<KeyValueParam>! {
    let headers = ManagedVec<KeyValueParam>.init(alloc);
    errdefer headers.deinit();

    if (bearerToken.len > 0) {
        try headers.push(KeyValueParam{ key: "authorization", value: bearerToken });
    }
    if (opts.quotaProjectId.len > 0) {
        try headers.push(KeyValueParam{ key: "x-goog-user-project", value: opts.quotaProjectId });
    }
    if (opts.apiKey.len > 0) {
        try headers.push(KeyValueParam{ key: "x-goog-api-key", value: opts.apiKey });
    }
    if (routingHeader.len > 0) {
        try headers.push(KeyValueParam{ key: "x-goog-request-params", value: routingHeader });
    }
    return headers;
}

/// Construct a gRPC HTTP/2 `:path` (`/<package>.<Service>/<Method>`).
pub fn buildGrpcMethodPath(alloc: std.mem.Allocator, fullServiceName: string, methodName: string): []u8! {
    return std.fmt.allocPrint(alloc, "/{s}/{s}", .{ fullServiceName, methodName });
}

/// Construct a fallback-proto HTTP URL (`https://<host>:<port>/$rpc/<service>/<method>`).
pub fn buildFallbackRpcUrl(alloc: std.mem.Allocator, host: string, port: u16, fullServiceName: string, methodName: string): []u8! {
    if (port == 443) {
        return std.fmt.allocPrint(alloc, "https://{s}/$rpc/{s}/{s}", .{ host, fullServiceName, methodName });
    }
    return std.fmt.allocPrint(alloc, "https://{s}:{d}/$rpc/{s}/{s}", .{ host, port, fullServiceName, methodName });
}

/// Protobuf wire types (`src/protobuf.js`).
pub enum ProtoWireType {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    Fixed32 = 5,
}

/// Encode unsigned 64-bit integer as Protobuf base-128 varint.
pub fn encodeVarint(alloc: std.mem.Allocator, out: *OwnedBytes, valIn: u64): void! {
    * = alloc;
    let v = valIn;
    while (v >= 0x80) {
        try out.appendByte(u8((v & 0x7f) | 0x80));
        v >>= 7;
    }
    try out.appendByte(u8(v));
}

/// Decoded varint result.
pub struct VarintResult {
    pub value: u64 = 0;
    pub bytesRead: usize = 0;
}

/// Decode Protobuf base-128 varint from `data`.
pub fn decodeVarint(data: []const u8): VarintResult? {
    let result: u64 = 0;
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < data.len && i < 10) {
        const b = data[i];
        result |= u64(b & 0x7f) << shift;
        i += 1;
        if ((b & 0x80) == 0) {
            return VarintResult{ value: result, bytesRead: i };
        }
        shift += 7;
    }
    return null;
}

/// ZigZag encode signed 64-bit integer (`sint64`).
pub fn zigzagEncode64(v: i64): u64 {
    const u: u64 = @bitCast(v);
    const sign: u64 = @bitCast(v >> 63);
    return (u << 1) ^ sign;
}

/// ZigZag decode unsigned 64-bit integer back to `i64`.
pub fn zigzagDecode64(u: u64): i64 {
    const shifted = u >> 1;
    const mask = @as(u64, 0) -% (u & 1);
    return @bitCast(shifted ^ mask);
}

/// Encode a Protobuf field tag `(fieldNumber << 3) | wireType`.
pub fn encodeProtoTag(alloc: std.mem.Allocator, out: *OwnedBytes, fieldNum: u32, wireType: ProtoWireType): void! {
    const tag: u64 = (u64(fieldNum) << 3) | u64(@intFromEnum(wireType));
    try encodeVarint(alloc, out, tag);
}

/// Append a length-delimited string/bytes field to a Protobuf buffer.
pub fn writeProtoBytesField(alloc: std.mem.Allocator, out: *OwnedBytes, fieldNum: u32, payload: []const u8): void! {
    try encodeProtoTag(alloc, out, fieldNum, ProtoWireType.LengthDelimited);
    try encodeVarint(alloc, out, u64(payload.len));
    try out.appendSlice(payload);
}

/// Append a varint field to a Protobuf buffer.
pub fn writeProtoVarintField(alloc: std.mem.Allocator, out: *OwnedBytes, fieldNum: u32, val: u64): void! {
    try encodeProtoTag(alloc, out, fieldNum, ProtoWireType.Varint);
    try encodeVarint(alloc, out, val);
}

/// Encode a `google.protobuf.Any` message (`type_url` = field 1, `value` = field 2).
pub fn encodeProtoAny(alloc: std.mem.Allocator, typeUrl: string, valueBytes: []const u8): []u8! {
    let out = OwnedBytes.init(alloc);
    try writeProtoBytesField(alloc, &out, 1, typeUrl);
    try writeProtoBytesField(alloc, &out, 2, valueBytes);
    return out.toOwnedSlice();
}

/// Decoded `google.protobuf.Any` message.
pub struct ProtoAny {
    pub typeUrl: string = "";
    pub value: []const u8 = "";
}

/// Decode a `google.protobuf.Any` wire payload.
pub fn decodeProtoAny(data: []const u8): ProtoAny {
    let out = ProtoAny{};
    let pos: usize = 0;
    while (pos < data.len) {
        const tagRes = decodeVarint(data[pos..]) orelse break;
        pos += tagRes.bytesRead;
        const fieldNum = tagRes.value >> 3;
        const wireType = tagRes.value & 0x7;
        if (wireType == 2) {
            const lenRes = decodeVarint(data[pos..]) orelse break;
            pos += lenRes.bytesRead;
            const n = usize(lenRes.value);
            if (pos + n > data.len) break;
            if (fieldNum == 1) out.typeUrl = data[pos .. pos + n];
            if (fieldNum == 2) out.value = data[pos .. pos + n];
            pos += n;
        } else if (wireType == 0) {
            const vRes = decodeVarint(data[pos..]) orelse break;
            pos += vRes.bytesRead;
        } else {
            break;
        }
    }
    return out;
}

/// Stub registry for gRPC / Fallback service methods (`GrpcClient` / `FallbackServiceStub`).
pub struct ServiceMethodStub {
    pub serviceName: string = "";
    pub methodName: string = "";
    pub transport: TransportMode = TransportMode.Grpc;
    pub requestCount: u64 = 0;
}

pub struct GrpcClient {
    pub options: GrpcClientOptions;
    pub stubs: ManagedVec<ServiceMethodStub>? = null;

    pub static fn init(opts: GrpcClientOptions): GrpcClient {
        return GrpcClient{
            options: opts,
            stubs: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.stubs != null) {
            const v = &_.stubs.?;
            v.deinit();
            _.stubs = null;
        }
    }

    pub fn registerStub(*_, alloc: std.mem.Allocator, serviceName: string, methodName: string): void! {
        if (_.stubs == null) {
            _.stubs = ManagedVec<ServiceMethodStub>.init(alloc);
        }
        const v = &_.stubs.?;
        try v.push(ServiceMethodStub{
            serviceName: serviceName,
            methodName: methodName,
            transport: _.options.fallback,
        });
    }

    pub fn recordInvocation(*_, serviceName: string, methodName: string): bool {
        if (_.stubs != null) {
            const v = &_.stubs.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].serviceName, serviceName) &&
                    std.mem.eql(u8, slice[i].methodName, methodName)) {
                    slice[i].requestCount += 1;
                    return true;
                }
                i += 1;
            }
        }
        return false;
    }
}
