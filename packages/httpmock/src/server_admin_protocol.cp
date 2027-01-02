// packages/httpmock/src/server_admin_protocol.cp
// Complete JSON REST admin control-plane request/response handlers and remote
// client wire builders for standalone httpmock servers.
// Mirrors crates.io/httpmock@0.9.0 src/server/handler.rs & src/api/adapter/remote.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    HttpMockRequest,
    HttpMockResponse,
    HttpMockBytes,
    KeyValuePair,
    ErrorResponse,
} from "./common_types.cp";
import { JsonValue, JsonTag } from "./common_util.cp";
import {
    MockDefinition,
    ForwardingRuleConfig,
    ProxyRuleConfig,
    RecordingRuleConfig,
} from "./common_model.cp";
import { HttpMockStateManager } from "./server_state.cp";
import {
    mockDefinitionToJson,
    mockDefinitionFromJson,
    activeMockToJson,
    closestMatchToJson,
    requestRequirementsFromJsonValue,
    forwardingRuleConfigToJson,
    proxyRuleConfigToJson,
    recordingRuleConfigToJson,
} from "./api_json_codec.cp";

pub const ADMIN_BASE_PATH: []const u8 = "/__httpmock__";

/// Handle full JSON admin REST API requests against `state`:
/// - `POST /__httpmock__/mocks` -> create mock from JSON `MockDefinition`, returns 201 + `{"id": N}`
/// - `GET  /__httpmock__/mocks/{id}` -> returns 200 + `ActiveMock` JSON
/// - `PUT  /__httpmock__/mocks/{id}/up_to_n_times` -> updates limit from `{"up_to_n_times": N}`
/// - `DELETE /__httpmock__/mocks/{id}` -> deletes mock
/// - `DELETE /__httpmock__/mocks` -> deletes all dynamic mocks
/// - `POST /__httpmock__/verify` -> finds closest match for `RequestRequirements` JSON
/// - `DELETE /__httpmock__/history` -> clears request history
/// - `POST /__httpmock__/forwarding_rules` -> registers forwarding rule
/// - `POST /__httpmock__/proxy_rules` -> registers proxy rule
/// - `POST /__httpmock__/recordings` -> registers recording rule
/// - `GET  /__httpmock__/recordings/{id}/export` -> exports recorded YAML
/// - `GET  /__httpmock__/ping` -> returns `200 pong`
pub fn dispatchAdminJsonRequest(
    alloc: std.mem.Allocator,
    state: *HttpMockStateManager,
    req: *const HttpMockRequest,
): HttpMockResponse! {
    const path = req.path();
    const method = req.methodStr();

    if (!std.mem.startsWith(u8, path, ADMIN_BASE_PATH)) {
        return try jsonErrorResp(alloc, 404, "Not an admin route");
    }
    const sub = path[ADMIN_BASE_PATH.len..];

    if (std.mem.eql(u8, sub, "/ping") && std.ascii.eqlIgnoreCase(method, "GET")) {
        return try plainResp(alloc, 200, "pong");
    }

    if (std.mem.eql(u8, sub, "/mocks")) {
        if (std.ascii.eqlIgnoreCase(method, "POST")) {
            const def = mockDefinitionFromJson(alloc, req.bodyBytes()) catch {
                return try jsonErrorResp(alloc, 400, "Invalid MockDefinition JSON");
            };
            const id = state.addMock(def, false) catch {
                return try jsonErrorResp(alloc, 422, "Invalid mock request requirements or up_to_n_times");
            };
            const body = try std.fmt.allocPrint(alloc, "{{\"id\":{d}}}", .{id});
            defer { unsafe { alloc.free(body); } }
            return try jsonResp(alloc, 201, body);
        }
        if (std.ascii.eqlIgnoreCase(method, "DELETE")) {
            state.deleteAllMocks();
            return try plainResp(alloc, 202, "");
        }
    }

    if (std.mem.startsWith(u8, sub, "/mocks/")) {
        const rest = sub[7..];
        if (std.mem.endsWith(u8, rest, "/up_to_n_times") && std.ascii.eqlIgnoreCase(method, "PUT")) {
            const id_s = rest[0 .. rest.len - 14];
            const id = std.fmt.parseInt(usize, id_s, 10) catch {
                return try jsonErrorResp(alloc, 400, "Invalid mock id");
            };
            let parsed = JsonValue.parse(alloc, req.bodyBytes()) catch {
                return try jsonErrorResp(alloc, 400, "Invalid JSON payload");
            };
            defer parsed.deinit(alloc);
            const nv = parsed.objectGet("up_to_n_times") ?? {
                return try jsonErrorResp(alloc, 400, "Missing up_to_n_times field");
            };
            if (nv.tag != JsonTag.Int || nv.int_val <= 0) {
                return try jsonErrorResp(alloc, 422, "up_to_n_times must be >= 1");
            }
            state.setMockUpToNTimes(id, @as(usize, @intCast(nv.int_val))) catch {
                return try jsonErrorResp(alloc, 404, "Mock not found");
            };
            return try plainResp(alloc, 200, "");
        }

        const id = std.fmt.parseInt(usize, rest, 10) catch {
            return try jsonErrorResp(alloc, 400, "Invalid mock id");
        };
        if (std.ascii.eqlIgnoreCase(method, "GET")) {
            if (active := state.readMock(id)) {
                const body = try activeMockToJson(alloc, &active);
                defer { unsafe { alloc.free(body); } }
                return try jsonResp(alloc, 200, body);
            }
            return try jsonErrorResp(alloc, 404, "Mock not found");
        }
        if (std.ascii.eqlIgnoreCase(method, "DELETE")) {
            if (state.deleteMock(id)) return try plainResp(alloc, 202, "");
            return try jsonErrorResp(alloc, 404, "Mock not found");
        }
    }

    if (std.mem.eql(u8, sub, "/verify") && std.ascii.eqlIgnoreCase(method, "POST")) {
        let parsed = JsonValue.parse(alloc, req.bodyBytes()) catch {
            return try jsonErrorResp(alloc, 400, "Invalid RequestRequirements JSON");
        };
        defer parsed.deinit(alloc);
        let reqs = requestRequirementsFromJsonValue(alloc, &parsed) catch {
            return try jsonErrorResp(alloc, 400, "Failed to decode RequestRequirements");
        };
        defer reqs.deinit(alloc);

        let cm = try state.findClosestMatch(alloc, &reqs);
        defer if (cm != null) cm.?.deinit(alloc);
        if (found := cm) {
            const body = try closestMatchToJson(alloc, &found);
            defer { unsafe { alloc.free(body); } }
            return try jsonResp(alloc, 200, body);
        }
        return try jsonResp(alloc, 200, "null");
    }

    if (std.mem.eql(u8, sub, "/history") && std.ascii.eqlIgnoreCase(method, "DELETE")) {
        state.resetHistory();
        return try plainResp(alloc, 202, "");
    }

    if (std.mem.eql(u8, sub, "/forwarding_rules") && std.ascii.eqlIgnoreCase(method, "POST")) {
        let parsed = JsonValue.parse(alloc, req.bodyBytes()) catch {
            return try jsonErrorResp(alloc, 400, "Invalid ForwardingRuleConfig JSON");
        };
        defer parsed.deinit(alloc);
        const url_v = parsed.objectGet("target_base_url") ?? {
            return try jsonErrorResp(alloc, 400, "Missing target_base_url");
        };
        if (url_v.tag != JsonTag.String) {
            return try jsonErrorResp(alloc, 400, "target_base_url must be a string");
        }
        let cfg = try ForwardingRuleConfig.init(alloc, url_v.str_val);
        errdefer cfg.deinit(alloc);
        if (rr := parsed.objectGet("request_requirements")) {
            cfg.request_requirements = try requestRequirementsFromJsonValue(alloc, rr);
        }
        const id = try state.addForwardingRule(cfg);
        const body = try std.fmt.allocPrint(alloc, "{{\"id\":{d}}}", .{id});
        defer { unsafe { alloc.free(body); } }
        return try jsonResp(alloc, 201, body);
    }

    if (std.mem.eql(u8, sub, "/proxy_rules") && std.ascii.eqlIgnoreCase(method, "POST")) {
        let parsed = JsonValue.parse(alloc, req.bodyBytes()) catch {
            return try jsonErrorResp(alloc, 400, "Invalid ProxyRuleConfig JSON");
        };
        defer parsed.deinit(alloc);
        let cfg = ProxyRuleConfig.init();
        errdefer cfg.deinit(alloc);
        if (rr := parsed.objectGet("request_requirements")) {
            cfg.request_requirements = try requestRequirementsFromJsonValue(alloc, rr);
        }
        const id = try state.addProxyRule(cfg);
        const body = try std.fmt.allocPrint(alloc, "{{\"id\":{d}}}", .{id});
        defer { unsafe { alloc.free(body); } }
        return try jsonResp(alloc, 201, body);
    }

    if (std.mem.eql(u8, sub, "/recordings") && std.ascii.eqlIgnoreCase(method, "POST")) {
        let parsed = JsonValue.parse(alloc, req.bodyBytes()) catch {
            return try jsonErrorResp(alloc, 400, "Invalid RecordingRuleConfig JSON");
        };
        defer parsed.deinit(alloc);
        let cfg = RecordingRuleConfig.init();
        errdefer cfg.deinit(alloc);
        if (rr := parsed.objectGet("request_requirements")) {
            cfg.request_requirements = try requestRequirementsFromJsonValue(alloc, rr);
        }
        if (rd := parsed.objectGet("record_response_delays")) {
            if (rd.tag == JsonTag.Bool) cfg.record_response_delays = rd.bool_val;
        }
        const id = try state.addRecordingRule(cfg);
        const body = try std.fmt.allocPrint(alloc, "{{\"id\":{d}}}", .{id});
        defer { unsafe { alloc.free(body); } }
        return try jsonResp(alloc, 201, body);
    }

    if (std.mem.startsWith(u8, sub, "/recordings/")) {
        const rest = sub[12..];
        if (std.mem.endsWith(u8, rest, "/export") && std.ascii.eqlIgnoreCase(method, "GET")) {
            const id = std.fmt.parseInt(usize, rest[0 .. rest.len - 7], 10) catch {
                return try jsonErrorResp(alloc, 400, "Invalid recording id");
            };
            const yaml = state.exportRecordingYaml(alloc, id) catch {
                return try jsonErrorResp(alloc, 404, "Recording not found");
            };
            defer { unsafe { alloc.free(yaml); } }
            let resp = HttpMockResponse { status: 200, headers: ManagedVec<KeyValuePair>.init(alloc), body: HttpMockBytes.empty() };
            errdefer resp.deinit(alloc);
            try resp.headers.push(try KeyValuePair.init(alloc, "content-type", "application/yaml"));
            resp.body = try HttpMockBytes.fromSlice(alloc, yaml);
            return resp;
        }
    }

    return try jsonErrorResp(alloc, 404, "Unknown admin endpoint");
}

// ============================================================================
// Remote Admin Client Request Builders (mirrors api/adapter/remote.rs)
// ============================================================================

/// Helper constructing HTTP wire requests for the remote standalone admin API.
pub struct RemoteAdminRequestBuilder {
    alloc: std.mem.Allocator,
    base_url: []u8,

    pub static fn init(
        alloc: std.mem.Allocator,
        host_in: []const u8,
        port_in: u16,
        https: bool,
    ): RemoteAdminRequestBuilder! {
        const sch: []const u8 = if (https) "https" else "http";
        const base = try std.fmt.allocPrint(alloc, "{s}://{s}:{d}{s}", .{ sch, host_in, port_in, ADMIN_BASE_PATH });
        return RemoteAdminRequestBuilder { alloc: alloc, base_url: base };
    }

    pub fn deinit(*_) {
        if (_.base_url.len > 0) unsafe { _.alloc.free(_.base_url); }
        _.base_url = "";
    }

    pub fn createMockRequest(def: *const MockDefinition): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/mocks", .{_.base_url});
        defer { unsafe { _.alloc.free(u); } }
        let req = try HttpMockRequest.init(_.alloc, "POST", u);
        errdefer req.deinit(_.alloc);
        try req.withHeader(_.alloc, "content-type", "application/json");
        const body = try mockDefinitionToJson(_.alloc, def);
        defer { unsafe { _.alloc.free(body); } }
        try req.setBody(_.alloc, body);
        return req;
    }

    pub fn readMockRequest(id: usize): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/mocks/{d}", .{ _.base_url, id });
        defer { unsafe { _.alloc.free(u); } }
        return try HttpMockRequest.init(_.alloc, "GET", u);
    }

    pub fn updateUpToNTimesRequest(id: usize, count: usize): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/mocks/{d}/up_to_n_times", .{ _.base_url, id });
        defer { unsafe { _.alloc.free(u); } }
        let req = try HttpMockRequest.init(_.alloc, "PUT", u);
        errdefer req.deinit(_.alloc);
        try req.withHeader(_.alloc, "content-type", "application/json");
        const body = try std.fmt.allocPrint(_.alloc, "{{\"up_to_n_times\":{d}}}", .{count});
        defer { unsafe { _.alloc.free(body); } }
        try req.setBody(_.alloc, body);
        return req;
    }

    pub fn deleteMockRequest(id: usize): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/mocks/{d}", .{ _.base_url, id });
        defer { unsafe { _.alloc.free(u); } }
        return try HttpMockRequest.init(_.alloc, "DELETE", u);
    }

    pub fn createForwardingRuleRequest(cfg: *const ForwardingRuleConfig): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/forwarding_rules", .{_.base_url});
        defer { unsafe { _.alloc.free(u); } }
        let req = try HttpMockRequest.init(_.alloc, "POST", u);
        errdefer req.deinit(_.alloc);
        try req.withHeader(_.alloc, "content-type", "application/json");
        const body = try forwardingRuleConfigToJson(_.alloc, cfg);
        defer { unsafe { _.alloc.free(body); } }
        try req.setBody(_.alloc, body);
        return req;
    }

    pub fn createProxyRuleRequest(cfg: *const ProxyRuleConfig): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/proxy_rules", .{_.base_url});
        defer { unsafe { _.alloc.free(u); } }
        let req = try HttpMockRequest.init(_.alloc, "POST", u);
        errdefer req.deinit(_.alloc);
        try req.withHeader(_.alloc, "content-type", "application/json");
        const body = try proxyRuleConfigToJson(_.alloc, cfg);
        defer { unsafe { _.alloc.free(body); } }
        try req.setBody(_.alloc, body);
        return req;
    }

    pub fn createRecordingRuleRequest(cfg: *const RecordingRuleConfig): HttpMockRequest! {
        const u = try std.fmt.allocPrint(_.alloc, "{s}/recordings", .{_.base_url});
        defer { unsafe { _.alloc.free(u); } }
        let req = try HttpMockRequest.init(_.alloc, "POST", u);
        errdefer req.deinit(_.alloc);
        try req.withHeader(_.alloc, "content-type", "application/json");
        const body = try recordingRuleConfigToJson(_.alloc, cfg);
        defer { unsafe { _.alloc.free(body); } }
        try req.setBody(_.alloc, body);
        return req;
    }
}

/// Extract numeric `"id"` field from a `201 Created` admin JSON response.
pub fn parseCreatedIdFromResponse(alloc: std.mem.Allocator, resp: *const HttpMockResponse): usize! {
    let parsed = try JsonValue.parse(alloc, resp.bodyBytes());
    defer parsed.deinit(alloc);
    const id_v = parsed.objectGet("id") ?? return error.DeserializationError;
    if (id_v.tag != JsonTag.Int || id_v.int_val < 0) return error.DeserializationError;
    return @as(usize, @intCast(id_v.int_val));
}

fn plainResp(alloc: std.mem.Allocator, status: u16, body: []const u8): HttpMockResponse! {
    let resp = HttpMockResponse { status: status, headers: ManagedVec<KeyValuePair>.init(alloc), body: HttpMockBytes.empty() };
    errdefer resp.deinit(alloc);
    try resp.headers.push(try KeyValuePair.init(alloc, "content-type", "text/plain"));
    if (body.len > 0) resp.body = try HttpMockBytes.fromSlice(alloc, body);
    return resp;
}

fn jsonResp(alloc: std.mem.Allocator, status: u16, body: []const u8): HttpMockResponse! {
    let resp = HttpMockResponse { status: status, headers: ManagedVec<KeyValuePair>.init(alloc), body: HttpMockBytes.empty() };
    errdefer resp.deinit(alloc);
    try resp.headers.push(try KeyValuePair.init(alloc, "content-type", "application/json"));
    if (body.len > 0) resp.body = try HttpMockBytes.fromSlice(alloc, body);
    return resp;
}

fn jsonErrorResp(alloc: std.mem.Allocator, status: u16, msg: []const u8): HttpMockResponse! {
    let er = try ErrorResponse.init(alloc, msg);
    defer er.deinit(alloc);
    const body = try er.toJson(alloc);
    defer { unsafe { alloc.free(body); } }
    return try jsonResp(alloc, status, body);
}
