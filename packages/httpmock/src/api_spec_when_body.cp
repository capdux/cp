// packages/httpmock/src/api_spec_when_body.cp
// Body, JSON body, and custom predicate expectation helpers for RequestRequirements.
// Mirrors crates.io/httpmock@0.9.0 src/api/spec.rs (body & JSON matchers section).
const std = @import("std");
import { HttpMockBytes, HttpMockRegex, RequestPredicateFn } from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import { RequestRequirements } from "./common_model.cp";

// ============================================================================
// Body Expectation Helpers
// ============================================================================

pub fn setBody(alloc: std.mem.Allocator, req: *RequestRequirements, data: []const u8): void! {
    const nb = try HttpMockBytes.fromSlice(alloc, data);
    if (req.body != null) req.body.?.deinit(alloc);
    req.body = nb;
}

pub fn addBodyNot(alloc: std.mem.Allocator, req: *RequestRequirements, data: []const u8): void! {
    try req.body_not.append(alloc, try HttpMockBytes.fromSlice(alloc, data));
}

pub fn addBodyIncludes(alloc: std.mem.Allocator, req: *RequestRequirements, sub: []const u8): void! {
    try req.body_includes.append(alloc, try HttpMockBytes.fromSlice(alloc, sub));
}

pub fn addBodyExcludes(alloc: std.mem.Allocator, req: *RequestRequirements, sub: []const u8): void! {
    try req.body_excludes.append(alloc, try HttpMockBytes.fromSlice(alloc, sub));
}

pub fn addBodyPrefix(alloc: std.mem.Allocator, req: *RequestRequirements, pfx: []const u8): void! {
    try req.body_prefix.append(alloc, try HttpMockBytes.fromSlice(alloc, pfx));
}

pub fn addBodySuffix(alloc: std.mem.Allocator, req: *RequestRequirements, sfx: []const u8): void! {
    try req.body_suffix.append(alloc, try HttpMockBytes.fromSlice(alloc, sfx));
}

pub fn addBodyPrefixNot(alloc: std.mem.Allocator, req: *RequestRequirements, pfx: []const u8): void! {
    try req.body_prefix_not.append(alloc, try HttpMockBytes.fromSlice(alloc, pfx));
}

pub fn addBodySuffixNot(alloc: std.mem.Allocator, req: *RequestRequirements, sfx: []const u8): void! {
    try req.body_suffix_not.append(alloc, try HttpMockBytes.fromSlice(alloc, sfx));
}

pub fn addBodyMatches(alloc: std.mem.Allocator, req: *RequestRequirements, pattern: []const u8): void! {
    try req.body_matches.append(alloc, try HttpMockRegex.init(alloc, pattern));
}

// ============================================================================
// JSON Body Expectation Helpers
// ============================================================================

pub fn setJsonBodyStr(alloc: std.mem.Allocator, req: *RequestRequirements, json_str: []const u8): void! {
    const val = try JsonValue.parse(alloc, json_str);
    if (req.json_body != null) req.json_body.?.deinit(alloc);
    req.json_body = val;
}

pub fn setJsonBodyValue(alloc: std.mem.Allocator, req: *RequestRequirements, val: *const JsonValue): void! {
    const copy = try val.clone(alloc);
    if (req.json_body != null) req.json_body.?.deinit(alloc);
    req.json_body = copy;
}

pub fn setJsonBodyNotStr(alloc: std.mem.Allocator, req: *RequestRequirements, json_str: []const u8): void! {
    const val = try JsonValue.parse(alloc, json_str);
    if (req.json_body_not != null) req.json_body_not.?.deinit(alloc);
    req.json_body_not = val;
}

pub fn setJsonBodyNotValue(alloc: std.mem.Allocator, req: *RequestRequirements, val: *const JsonValue): void! {
    const copy = try val.clone(alloc);
    if (req.json_body_not != null) req.json_body_not.?.deinit(alloc);
    req.json_body_not = copy;
}

pub fn addJsonBodyIncludesStr(alloc: std.mem.Allocator, req: *RequestRequirements, json_str: []const u8): void! {
    try req.json_body_includes.append(alloc, try JsonValue.parse(alloc, json_str));
}

pub fn addJsonBodyIncludesValue(alloc: std.mem.Allocator, req: *RequestRequirements, val: *const JsonValue): void! {
    try req.json_body_includes.append(alloc, try val.clone(alloc));
}

pub fn addJsonBodyExcludesStr(alloc: std.mem.Allocator, req: *RequestRequirements, json_str: []const u8): void! {
    try req.json_body_excludes.append(alloc, try JsonValue.parse(alloc, json_str));
}

pub fn addJsonBodyExcludesValue(alloc: std.mem.Allocator, req: *RequestRequirements, val: *const JsonValue): void! {
    try req.json_body_excludes.append(alloc, try val.clone(alloc));
}

// ============================================================================
// Custom Predicate Helpers
// ============================================================================

pub fn addIsTrue(alloc: std.mem.Allocator, req: *RequestRequirements, pred: RequestPredicateFn): void! {
    try req.is_true.append(alloc, pred);
}

pub fn addIsFalse(alloc: std.mem.Allocator, req: *RequestRequirements, pred: RequestPredicateFn): void! {
    try req.is_false.append(alloc, pred);
}
