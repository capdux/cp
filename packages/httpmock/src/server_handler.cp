// packages/httpmock/src/server_handler.cp
// HTTP request handler, admin control-plane router (/__httpmock__/*),
// forwarding/proxy/recording pipeline, URI form normalization, and YAML persistence.
// Mirrors crates.io/httpmock@0.9.0 src/server/{handler.rs, persistence.rs}.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    HttpMockRequest,
    HttpMockResponse,
    HttpMockBytes,
    KeyValuePair,
    ErrorResponse,
    Method,
} from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import { MockDefinition, ActiveMock } from "./common_model.cp";
import { StaticMockDefinition, parseStaticMocksYaml } from "./common_static_mock.cp";
import { HttpMockStateManager, serializeMockDefsToYaml } from "./server_state.cp";

pub const ADMIN_PREFIX: []const u8 = "/__httpmock__";

/// Admin control-plane route classification mirroring `server/handler.rs::RoutePath`.
pub enum AdminRouteKind: u8 {
    NotAdmin,
    Ping,
    CreateMock,
    ReadMock,
    DeleteMock,
    DeleteAllMocks,
    DeleteHistory,
    VerifyMock,
    AddStaticMocks,
    DeleteForwardingRule,
    DeleteProxyRule,
    ExportRecording,
    DeleteRecording,
    ServerStats,
    UnknownAdminRoute,
}

pub struct ParsedAdminRoute {
    kind: AdminRouteKind,
    id: usize? = null,
}

/// Optional upstream transport hook for forwarding & proxy requests.
pub type ForwardTransportFn = *const fn (
    alloc: std.mem.Allocator,
    target_url: []const u8,
    req: *const HttpMockRequest,
) anyerror!HttpMockResponse;

pub fn invokeForwardTransport(
    f: ForwardTransportFn,
    alloc: std.mem.Allocator,
    target_url: []const u8,
    req: *const HttpMockRequest,
): HttpMockResponse ! anyerror {
    return try f(alloc, target_url, req);
}

/// Core HTTP request handler dispatching admin routes, mock matching,
/// forwarding rules, proxy rules, and traffic recording.
pub struct Handler {
    alloc: std.mem.Allocator,
    state: *HttpMockStateManager,
    forward_transport: ForwardTransportFn? = null,
    expose_admin_api: bool = true,

    pub static fn init(alloc: std.mem.Allocator, state: *HttpMockStateManager): Handler {
        return Handler {
            alloc: alloc,
            state: state,
            forward_transport: null,
            expose_admin_api: true,
        };
    }

    pub fn setForwardTransport(*_, transport: ForwardTransportFn) {
        _.forward_transport = transport;
    }

    /// Main entry point: handle an incoming `HttpMockRequest` and produce an `HttpMockResponse`.
    pub fn handle(*_, req: *const HttpMockRequest): HttpMockResponse! {
        if (_.expose_admin_api) {
            const route = matchAdminRoute(req.methodStr(), req.path());
            if (route.kind != AdminRouteKind.NotAdmin) {
                return try _.handleAdminRoute(route, req);
            }
        }

        // 1. Record into server history
        try _.state.recordHistory(req);

        // 2. Try matching registered mocks
        if (match_opt := try _.state.matchRequest(req)) {
            let matched = match_opt;
            try _.state.recordInteraction(req, &matched.response, matched.delay_ms);
            return matched.response;
        }

        // 3. Try matching forwarding rules
        if (fwd := _.state.matchForwardingRule(req)) {
            const target = try buildForwardedTargetUrl(_.alloc, fwd.config.target_base_url, req);
            defer { unsafe { _.alloc.free(target); } }

            let fwd_req = try req.clone(_.alloc);
            defer fwd_req.deinit(_.alloc);
            for (h of fwd.config.request_header.items) {
                try fwd_req.withHeader(_.alloc, h.key, h.value);
            }

            if (transport := _.forward_transport) {
                const resp = try invokeForwardTransport(transport, _.alloc, target, &fwd_req);
                try _.state.recordInteraction(req, &resp, null);
                return resp;
            }
            return try buildJsonErrorResponse(
                _.alloc,
                502,
                "Forwarding rule matched but no upstream transport is configured",
            );
        }

        // 4. Try matching proxy rules
        if (prx := _.state.matchProxyRule(req)) {
            const target = try req.uri.formatAbsoluteForm(_.alloc);
            defer { unsafe { _.alloc.free(target); } }

            let prx_req = try req.clone(_.alloc);
            defer prx_req.deinit(_.alloc);
            for (h of prx.config.request_header.items) {
                try prx_req.withHeader(_.alloc, h.key, h.value);
            }

            if (transport := _.forward_transport) {
                const resp = try invokeForwardTransport(transport, _.alloc, target, &prx_req);
                try _.state.recordInteraction(req, &resp, null);
                return resp;
            }
            return try buildJsonErrorResponse(
                _.alloc,
                502,
                "Proxy rule matched but no upstream transport is configured",
            );
        }

        // 5. No mock or rule matched -> 404 Not Found with diagnostic JSON
        return try buildJsonErrorResponse(
            _.alloc,
            404,
            "Request did not match any route or mock",
        );
    }

    fn handleAdminRoute(*_, route: ParsedAdminRoute, req: *const HttpMockRequest): HttpMockResponse! {
        switch (route.kind) {
            AdminRouteKind.Ping => {
                return try buildTextResponse(_.alloc, 200, "pong");
            },
            AdminRouteKind.DeleteAllMocks => {
                _.state.deleteAllMocks();
                return try buildTextResponse(_.alloc, 202, "");
            },
            AdminRouteKind.DeleteHistory => {
                _.state.resetHistory();
                return try buildTextResponse(_.alloc, 202, "");
            },
            AdminRouteKind.ReadMock => {
                const id = route.id ?? return try buildJsonErrorResponse(_.alloc, 400, "Missing mock id");
                const hits = _.state.mockHits(id) catch {
                    return try buildJsonErrorResponse(_.alloc, 404, "Mock not found");
                };
                const body = try std.fmt.allocPrint(_.alloc, "{{\"id\":{d},\"call_counter\":{d}}}", .{ id, hits });
                defer { unsafe { _.alloc.free(body); } }
                return try buildJsonResponse(_.alloc, 200, body);
            },
            AdminRouteKind.DeleteMock => {
                const id = route.id ?? return try buildJsonErrorResponse(_.alloc, 400, "Missing mock id");
                if (_.state.deleteMock(id)) {
                    return try buildTextResponse(_.alloc, 202, "");
                }
                return try buildJsonErrorResponse(_.alloc, 404, "Mock not found");
            },
            AdminRouteKind.AddStaticMocks => {
                const yaml = req.bodyBytes();
                const count = try loadStaticMocksFromYaml(_.alloc, yaml, _.state);
                const body = try std.fmt.allocPrint(_.alloc, "{{\"loaded\":{d}}}", .{count});
                defer { unsafe { _.alloc.free(body); } }
                return try buildJsonResponse(_.alloc, 201, body);
            },
            AdminRouteKind.DeleteForwardingRule => {
                const id = route.id ?? return try buildJsonErrorResponse(_.alloc, 400, "Missing rule id");
                if (_.state.deleteForwardingRule(id)) {
                    return try buildTextResponse(_.alloc, 202, "");
                }
                return try buildJsonErrorResponse(_.alloc, 404, "Forwarding rule not found");
            },
            AdminRouteKind.DeleteProxyRule => {
                const id = route.id ?? return try buildJsonErrorResponse(_.alloc, 400, "Missing rule id");
                if (_.state.deleteProxyRule(id)) {
                    return try buildTextResponse(_.alloc, 202, "");
                }
                return try buildJsonErrorResponse(_.alloc, 404, "Proxy rule not found");
            },
            AdminRouteKind.ExportRecording => {
                const id = route.id ?? return try buildJsonErrorResponse(_.alloc, 400, "Missing recording id");
                const yaml = _.state.exportRecordingYaml(_.alloc, id) catch {
                    return try buildJsonErrorResponse(_.alloc, 404, "Recording not found");
                };
                defer { unsafe { _.alloc.free(yaml); } }
                let resp = HttpMockResponse { status: 200, headers: ManagedVec<KeyValuePair>.init(_.alloc), body: HttpMockBytes.empty() };
                errdefer resp.deinit(_.alloc);
                try resp.headers.push(try KeyValuePair.init(_.alloc, "content-type", "application/yaml"));
                resp.body = try HttpMockBytes.fromSlice(_.alloc, yaml);
                return resp;
            },
            AdminRouteKind.DeleteRecording => {
                const id = route.id ?? return try buildJsonErrorResponse(_.alloc, 400, "Missing recording id");
                if (_.state.deleteRecordingRule(id)) {
                    return try buildTextResponse(_.alloc, 202, "");
                }
                return try buildJsonErrorResponse(_.alloc, 404, "Recording not found");
            },
            AdminRouteKind.ServerStats => {
                const st = _.state.stats();
                const body = try std.fmt.allocPrint(
                    _.alloc,
                    "{{\"active_mocks\":{d},\"static_mocks\":{d},\"history\":{d},\"forwarding_rules\":{d},\"proxy_rules\":{d},\"recordings\":{d}}}",
                    .{ st.active_mocks, st.static_mocks, st.recorded_history_len, st.forwarding_rules, st.proxy_rules, st.active_recordings },
                );
                defer { unsafe { _.alloc.free(body); } }
                return try buildJsonResponse(_.alloc, 200, body);
            },
            else => {
                return try buildJsonErrorResponse(_.alloc, 404, "Unknown admin route");
            },
        }
    }
}

/// Match an admin API path under `/__httpmock__`.
pub fn matchAdminRoute(method: []const u8, path: []const u8): ParsedAdminRoute {
    if (!std.mem.startsWith(u8, path, ADMIN_PREFIX)) {
        return ParsedAdminRoute { kind: AdminRouteKind.NotAdmin };
    }
    const sub = path[ADMIN_PREFIX.len..];
    if (std.mem.eql(u8, sub, "/ping") && std.ascii.eqlIgnoreCase(method, "GET")) {
        return ParsedAdminRoute { kind: AdminRouteKind.Ping };
    }
    if (std.mem.eql(u8, sub, "/stats") && std.ascii.eqlIgnoreCase(method, "GET")) {
        return ParsedAdminRoute { kind: AdminRouteKind.ServerStats };
    }
    if (std.mem.eql(u8, sub, "/mocks") && std.ascii.eqlIgnoreCase(method, "DELETE")) {
        return ParsedAdminRoute { kind: AdminRouteKind.DeleteAllMocks };
    }
    if (std.mem.eql(u8, sub, "/history") && std.ascii.eqlIgnoreCase(method, "DELETE")) {
        return ParsedAdminRoute { kind: AdminRouteKind.DeleteHistory };
    }
    if (std.mem.eql(u8, sub, "/static_mocks") && std.ascii.eqlIgnoreCase(method, "POST")) {
        return ParsedAdminRoute { kind: AdminRouteKind.AddStaticMocks };
    }
    if (std.mem.startsWith(u8, sub, "/mocks/")) {
        const id_str = sub[7..];
        const id = std.fmt.parseInt(usize, id_str, 10) catch {
            return ParsedAdminRoute { kind: AdminRouteKind.UnknownAdminRoute };
        };
        if (std.ascii.eqlIgnoreCase(method, "GET")) {
            return ParsedAdminRoute { kind: AdminRouteKind.ReadMock, id: id };
        }
        if (std.ascii.eqlIgnoreCase(method, "DELETE")) {
            return ParsedAdminRoute { kind: AdminRouteKind.DeleteMock, id: id };
        }
    }
    if (std.mem.startsWith(u8, sub, "/forwarding_rules/") && std.ascii.eqlIgnoreCase(method, "DELETE")) {
        const id = std.fmt.parseInt(usize, sub[18..], 10) catch {
            return ParsedAdminRoute { kind: AdminRouteKind.UnknownAdminRoute };
        };
        return ParsedAdminRoute { kind: AdminRouteKind.DeleteForwardingRule, id: id };
    }
    if (std.mem.startsWith(u8, sub, "/proxy_rules/") && std.ascii.eqlIgnoreCase(method, "DELETE")) {
        const id = std.fmt.parseInt(usize, sub[13..], 10) catch {
            return ParsedAdminRoute { kind: AdminRouteKind.UnknownAdminRoute };
        };
        return ParsedAdminRoute { kind: AdminRouteKind.DeleteProxyRule, id: id };
    }
    if (std.mem.startsWith(u8, sub, "/recordings/")) {
        const rest = sub[12..];
        if (std.mem.endsWith(u8, rest, "/export") && std.ascii.eqlIgnoreCase(method, "GET")) {
            const id_s = rest[0 .. rest.len - 7];
            const id = std.fmt.parseInt(usize, id_s, 10) catch {
                return ParsedAdminRoute { kind: AdminRouteKind.UnknownAdminRoute };
            };
            return ParsedAdminRoute { kind: AdminRouteKind.ExportRecording, id: id };
        }
        if (std.ascii.eqlIgnoreCase(method, "DELETE")) {
            const id = std.fmt.parseInt(usize, rest, 10) catch {
                return ParsedAdminRoute { kind: AdminRouteKind.UnknownAdminRoute };
            };
            return ParsedAdminRoute { kind: AdminRouteKind.DeleteRecording, id: id };
        }
    }
    return ParsedAdminRoute { kind: AdminRouteKind.UnknownAdminRoute };
}

// ============================================================================
// Persistence & YAML Static Mock Loader (mirrors server/persistence.rs)
// ============================================================================

/// Deserialize YAML static mock definitions and register them as static mocks on `state`.
pub fn loadStaticMocksFromYaml(
    alloc: std.mem.Allocator,
    yaml_content: []const u8,
    state: *HttpMockStateManager,
): usize! {
    let static_defs = try parseStaticMocksYaml(alloc, yaml_content);
    defer {
        for (*d of static_defs.items) d.deinit(alloc);
        static_defs.deinit();
    }

    let loaded: usize = 0;
    for (sd of static_defs.items) {
        const def = try sd.toMockDefinition(alloc);
        * = try state.addMock(def, true);
        loaded += 1;
    }
    return loaded;
}

/// Deserialize YAML string into `StaticMockDefinition` list.
pub fn deserializeMockDefsFromYaml(
    alloc: std.mem.Allocator,
    yaml_content: []const u8,
): ManagedVec<StaticMockDefinition>! {
    return try parseStaticMocksYaml(alloc, yaml_content);
}

// ============================================================================
// URI & Response Helpers
// ============================================================================

/// Convert a request URI to origin-form (`/path?query`) mirroring `to_origin_form`.
pub fn toOriginForm(alloc: std.mem.Allocator, req: *const HttpMockRequest): []u8! {
    return try req.uri.formatOriginForm(alloc);
}

/// Convert a request URI to absolute-form (`scheme://host[:port]/path?query`).
pub fn toAbsoluteFormUri(alloc: std.mem.Allocator, req: *const HttpMockRequest): []u8! {
    return try req.uri.formatAbsoluteForm(alloc);
}

/// Combine a forwarding `target_base_url` with an incoming request's origin-form path & query.
pub fn buildForwardedTargetUrl(
    alloc: std.mem.Allocator,
    target_base_url: []const u8,
    req: *const HttpMockRequest,
): []u8! {
    const base = if (target_base_url.len > 0 && target_base_url[target_base_url.len - 1] == '/')
        target_base_url[0 .. target_base_url.len - 1]
    else
        target_base_url;
    const origin = try req.uri.formatOriginForm(alloc);
    defer { unsafe { alloc.free(origin); } }
    return try std.fmt.allocPrint(alloc, "{s}{s}", .{ base, origin });
}

fn buildTextResponse(alloc: std.mem.Allocator, status: u16, body: []const u8): HttpMockResponse! {
    let resp = HttpMockResponse {
        status: status,
        headers: ManagedVec<KeyValuePair>.init(alloc),
        body: HttpMockBytes.empty(),
    };
    errdefer resp.deinit(alloc);
    try resp.headers.push(try KeyValuePair.init(alloc, "content-type", "text/plain"));
    if (body.len > 0) {
        resp.body = try HttpMockBytes.fromSlice(alloc, body);
    }
    return resp;
}

fn buildJsonResponse(alloc: std.mem.Allocator, status: u16, json_body: []const u8): HttpMockResponse! {
    let resp = HttpMockResponse {
        status: status,
        headers: ManagedVec<KeyValuePair>.init(alloc),
        body: HttpMockBytes.empty(),
    };
    errdefer resp.deinit(alloc);
    try resp.headers.push(try KeyValuePair.init(alloc, "content-type", "application/json"));
    if (json_body.len > 0) {
        resp.body = try HttpMockBytes.fromSlice(alloc, json_body);
    }
    return resp;
}

fn buildJsonErrorResponse(alloc: std.mem.Allocator, status: u16, msg: []const u8): HttpMockResponse! {
    let er = try ErrorResponse.init(alloc, msg);
    defer er.deinit(alloc);
    const json = try er.toJson(alloc);
    defer { unsafe { alloc.free(json); } }
    return try buildJsonResponse(alloc, status, json);
}
