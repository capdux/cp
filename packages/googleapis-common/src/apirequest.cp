// googleapis-common/src/apirequest.cp — createAPIRequest, parameter validation, multipart upload & option merging
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";
import { fillRandom } from "cap:crypto";
import {
    GlobalOptions,
    APIRequestParams,
    PreparedRequest,
    ParamEntry,
    UserAgentDirective,
} from "./schema.cp";
import {
    extractWildcards,
    expandUrlTemplate,
    serializeQueryParams,
    formatUserAgent,
} from "./transcoding.cp";

pub const PACKAGE_VERSION: []const u8 = "9.4.0";

pub fn getMissingParams(
    allocator: std.mem.Allocator,
    params: []const ParamEntry,
    required: []const []const u8,
): !([][]const u8)? {
    let missing: std.ArrayList([]const u8) = .empty;
    errdefer missing.deinit(allocator);

    for (req_name of required) {
        let found = false;
        for (p of params) {
            if (strEq(p.key, req_name)) {
                found = true;
                break;
            }
        }
        if (!found) {
            try missing.append(allocator, req_name);
        }
    }
    if (missing.items.len == 0) {
        missing.deinit(allocator);
        return null;
    }
    return try missing.toOwnedSlice(allocator);
}

pub fn mergeGlobalOptions(base: GlobalOptions, service: GlobalOptions, call: GlobalOptions): GlobalOptions {
    return GlobalOptions{
        root_url: call.root_url orelse (service.root_url orelse base.root_url),
        api_key: call.api_key orelse (service.api_key orelse base.api_key),
        access_token: call.access_token orelse (service.access_token orelse base.access_token),
        user_agent_directives: if (call.user_agent_directives.len > 0) call.user_agent_directives else if (service.user_agent_directives.len > 0) service.user_agent_directives else base.user_agent_directives,
        timeout_ms: if (call.timeout_ms != 30000) call.timeout_ms else if (service.timeout_ms != 30000) service.timeout_ms else base.timeout_ms,
        retry: call.retry || service.retry || base.retry,
        http2: call.http2 || service.http2 || base.http2,
        quota_project_id: call.quota_project_id orelse (service.quota_project_id orelse base.quota_project_id),
        universe_domain: if (!strEq(call.universe_domain, "googleapis.com")) call.universe_domain else if (!strEq(service.universe_domain, "googleapis.com")) service.universe_domain else base.universe_domain,
    };
}

pub fn generateBoundary(allocator: std.mem.Allocator): ![]u8 {
    let bytes: [16]u8 = undefined;
    fillRandom(&bytes);
    const hex = "0123456789abcdef";
    let out = try unsafe { allocator.alloc(u8, 32) };
    let i: usize = 0;
    while (i < 16) {
        out[i * 2] = hex[(bytes[i] >> 4) & 0x0f];
        out[i * 2 + 1] = hex[bytes[i] & 0x0f];
        i += 1;
    }
    return out;
}

pub struct MultipartPayload {
    pub boundary: []u8,
    pub content_type: []u8,
    pub body: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.boundary); }
        unsafe { allocator.free(_.content_type); }
        unsafe { allocator.free(_.body); }
    }
}

pub fn buildMultipartRelatedBody(
    allocator: std.mem.Allocator,
    metadata_json: []const u8,
    media_mime: []const u8,
    media_body: []const u8,
): !MultipartPayload {
    const boundary = try generateBoundary(allocator);
    errdefer { unsafe { allocator.free(boundary); } }
    const content_type = try std.fmt.allocPrint(allocator, "multipart/related; boundary={s}", .{boundary});
    errdefer { unsafe { allocator.free(content_type); } }

    let out = OwnedBytes.init(allocator);

    try out.appendSlice("--");
    try out.appendSlice(boundary);
    try out.appendSlice("\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n");
    try out.appendSlice(metadata_json);
    try out.appendSlice("\r\n--");
    try out.appendSlice(boundary);
    try out.appendSlice("\r\nContent-Type: ");
    try out.appendSlice(media_mime);
    try out.appendSlice("\r\n\r\n");
    try out.appendSlice(media_body);
    try out.appendSlice("\r\n--");
    try out.appendSlice(boundary);
    try out.appendSlice("--\r\n");

    return MultipartPayload{
        boundary: boundary,
        content_type: content_type,
        body: try out.toOwnedSlice(),
    };
}

pub fn createAPIRequest(allocator: std.mem.Allocator, parameters: APIRequestParams): !PreparedRequest {
    const opts = mergeGlobalOptions(parameters.global_options, parameters.service_options, parameters.call_options);

    // 1. Validate required parameters
    if (missing := try getMissingParams(allocator, parameters.params, parameters.required_params)) {
        unsafe { allocator.free(missing); }
        return error.MissingRequiredParameter;
    }

    // 2. Resolve body: requestBody takes precedence over legacy `resource`
    const json_body = parameters.request_body orelse parameters.resource_body;

    // 3. Determine target URL (mediaUrl when uploading media) and uploadType
    let base_template = parameters.url;
    let upload_type: ([]const u8)? = null;
    let req_body: ([]u8)? = null;
    errdefer if (b := req_body) unsafe { allocator.free(b); }
    let content_type: ([]u8)? = null;
    errdefer if (ct := content_type) unsafe { allocator.free(ct); }

    if (media := parameters.media) {
        if (m_body := media.body) {
            if (m_url := parameters.media_url) base_template = m_url;
            const mime = media.mime_type orelse "application/octet-stream";
            if (meta_json := json_body) {
                upload_type = "multipart";
                let mp = try buildMultipartRelatedBody(allocator, meta_json, mime, m_body);
                defer mp.deinit(allocator);
                req_body = try unsafe { allocator.dupe(u8, mp.body) };
                content_type = try unsafe { allocator.dupe(u8, mp.content_type) };
            } else {
                upload_type = "media";
                req_body = try unsafe { allocator.dupe(u8, m_body) };
                content_type = try unsafe { allocator.dupe(u8, mime) };
            }
        }
    } else if (jb := json_body) {
        req_body = try unsafe { allocator.dupe(u8, jb) };
        content_type = try unsafe { allocator.dupe(u8, "application/json") };
    }

    // 4. Collect path template wildcards so they are excluded from query string
    const wildcards = try extractWildcards(allocator, base_template);
    defer {
        let i: usize = 0;
        while (i < wildcards.len) {
            wildcards[i].deinit(allocator);
            i += 1;
        }
        unsafe { allocator.free(wildcards); }
    }

    let exclude_keys = ManagedVec<[]const u8>.init(allocator);
    for (p of parameters.path_params) try exclude_keys.push(p);
    for (w of wildcards) try exclude_keys.push(w.name);

    const expanded_url = try expandUrlTemplate(allocator, base_template, parameters.params);
    defer { unsafe { allocator.free(expanded_url); } }

    // 5. Build query parameters (non-path params + uploadType + API key)
    let query_params = ManagedVec<ParamEntry>.init(allocator);
    for (p of parameters.params) try query_params.push(p);

    let ut_val: ([]u8)? = null;
    defer if (v := ut_val) unsafe { allocator.free(v); }
    let ut_key: ([]u8)? = null;
    defer if (v := ut_key) unsafe { allocator.free(v); }
    if (ut := upload_type) {
        ut_key = try unsafe { allocator.dupe(u8, "uploadType") };
        ut_val = try unsafe { allocator.dupe(u8, ut) };
        try query_params.push(ParamEntry{ key: ut_key.?, value: ut_val.? });
    }

    let ak_key: ([]u8)? = null;
    defer if (v := ak_key) unsafe { allocator.free(v); }
    let ak_val: ([]u8)? = null;
    defer if (v := ak_val) unsafe { allocator.free(v); }
    if (api_key := opts.api_key) {
        ak_key = try unsafe { allocator.dupe(u8, "key") };
        ak_val = try unsafe { allocator.dupe(u8, api_key) };
        try query_params.push(ParamEntry{ key: ak_key.?, value: ak_val.? });
    }

    const qs = try serializeQueryParams(allocator, query_params.items, exclude_keys.items);
    defer { unsafe { allocator.free(qs); } }

    let final_url: []u8 = undefined;
    if (qs.len > 0) {
        const sep: []const u8 = if (std.mem.indexOfScalar(u8, expanded_url, '?') != null) "&" else "?";
        final_url = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ expanded_url, sep, qs });
    } else {
        final_url = try unsafe { allocator.dupe(u8, expanded_url) };
    }

    let req = PreparedRequest{
        method: parameters.method,
        url: final_url,
        body: req_body,
        use_http2: opts.http2,
        timeout_ms: opts.timeout_ms,
    };
    req_body = null;
    errdefer req.deinit(allocator);

    // 6. Populate headers: custom, Content-Type, Authorization, x-goog-user-project, User-Agent, x-goog-api-client
    for (h of parameters.headers) try req.setHeader(allocator, h.name, h.value);
    if (ct := content_type) try req.setHeader(allocator, "Content-Type", ct);
    if (tok := opts.access_token) {
        const auth_v = try std.fmt.allocPrint(allocator, "Bearer {s}", .{tok});
        defer { unsafe { allocator.free(auth_v); } }
        try req.setHeader(allocator, "Authorization", auth_v);
    }
    if (qp := opts.quota_project_id) {
        try req.setHeader(allocator, "x-goog-user-project", qp);
    }

    const default_ua: [1]UserAgentDirective = [UserAgentDirective{
        product: "google-api-cp-client",
        version: PACKAGE_VERSION,
        comment: "gzip",
    }];
    const directives = if (opts.user_agent_directives.len > 0) opts.user_agent_directives else &default_ua;
    const ua_str = try formatUserAgent(allocator, directives);
    defer { unsafe { allocator.free(ua_str); } }
    try req.setHeader(allocator, "User-Agent", ua_str);
    try req.setHeader(allocator, "x-goog-api-client", "gdcl/9.4.0 cp/1.0");
    try req.setHeader(allocator, "Accept-Encoding", "gzip");

    return req;
}
