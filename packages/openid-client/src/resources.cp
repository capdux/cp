// openid-client/src/resources.cp — UserInfo, Introspection, Revocation & Protected Resource requests
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    HttpRequest,
    HttpResponse,
    RequestOptions,
    userInfoRequest,
    processUserInfoResponse,
    introspectionRequest,
    processIntrospectionResponse,
    revocationRequest,
    processRevocationResponse,
    protectedResourceRequest,
} from "../../oauth4webapi/src/index.cp";
import { skipSubjectCheck, DPoPHandle } from "./auth.cp";
import { Configuration } from "./config.cp";

pub fn buildUserInfoRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    access_token: []const u8,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    const ep = config.server.userinfo_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(ep);

    let dpop_proof: ([]u8)? = null;
    defer if (p := dpop_proof) unsafe { allocator.free(p); }
    if (dp := dpop) dpop_proof = try dp.buildProof(allocator, "GET", ep, access_token, now_sec);

    const opts = RequestOptions{
        allow_insecure_requests: config.allow_insecure_requests,
        dpop_proof: dpop_proof,
        now_epoch: now_sec,
    };
    return try userInfoRequest(allocator, config.server, access_token, opts);
}

pub fn parseUserInfoResponse(
    allocator: std.mem.Allocator,
    response: *const HttpResponse,
    expected_subject: []const u8,
): ![]u8 {
    const sub_opt: ([]const u8)? = if (expected_subject.len == 0 || strEq(expected_subject, skipSubjectCheck)) null else expected_subject;
    return try processUserInfoResponse(allocator, sub_opt, response.*);
}

pub fn buildTokenIntrospectionRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    token: []const u8,
    token_type_hint: ([]const u8)?,
    now_sec: i64,
): !HttpRequest {
    const ep = config.server.introspection_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(ep);
    const auth = try config.client_auth.toOAuthClientAuth(config.client);
    const opts = RequestOptions{ allow_insecure_requests: config.allow_insecure_requests, now_epoch: now_sec };
    return try introspectionRequest(allocator, config.server, config.client, auth, token, token_type_hint, opts);
}

pub fn parseTokenIntrospectionResponse(
    allocator: std.mem.Allocator,
    response: *const HttpResponse,
): !bool {
    let info = try processIntrospectionResponse(allocator, response.*);
    defer info.deinit(allocator);
    return info.active;
}

pub fn buildTokenRevocationRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    token: []const u8,
    token_type_hint: ([]const u8)?,
    now_sec: i64,
): !HttpRequest {
    const ep = config.server.revocation_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(ep);
    const auth = try config.client_auth.toOAuthClientAuth(config.client);
    const opts = RequestOptions{ allow_insecure_requests: config.allow_insecure_requests, now_epoch: now_sec };
    return try revocationRequest(allocator, config.server, config.client, auth, token, token_type_hint, opts);
}

pub fn verifyTokenRevocationResponse(allocator: std.mem.Allocator, response: *const HttpResponse): !void {
    try processRevocationResponse(allocator, response.*);
}

pub fn buildProtectedResourceRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    access_token: []const u8,
    method: []const u8,
    url: []const u8,
    body: ([]const u8)?,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    try config.validateUrlSecurity(url);
    let dpop_proof: ([]u8)? = null;
    defer if (p := dpop_proof) unsafe { allocator.free(p); }
    if (dp := dpop) dpop_proof = try dp.buildProof(allocator, method, url, access_token, now_sec);

    const opts = RequestOptions{
        allow_insecure_requests: config.allow_insecure_requests,
        dpop_proof: dpop_proof,
        now_epoch: now_sec,
    };
    let req = try protectedResourceRequest(allocator, access_token, method, url, opts);
    errdefer req.deinit(allocator);
    if (b := body) {
        req.body = try unsafe { allocator.dupe(u8, b) };
    }
    return req;
}
