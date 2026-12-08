// light-my-request core inject, fluent Chain builder, bindInject, and isInjection (index.js 1:1 port)
const std = @import("std");
import { QueryParam } from "./parse_url.cp";
import { RequestCookie } from "./cookies.cp";
import { FormData } from "./form_data.cp";
import { validateInjectFields } from "./validator.cp";
import {
    HeaderPair,
    SimulateOptions,
    InjectOptions,
    InjectRequest,
} from "./request.cp";
import { InjectResponse, CompletedResponse } from "./response.cp";

pub err InjectError {
    InvalidOptions,
    AlreadyInvoked,
    RequestAborted,
    ConnectionReset,
}

/// HTTP server dispatch handler signature: `(req, res, ctx) -> !void`.
pub type DispatchFn = fn(*InjectRequest, *InjectResponse, *anyopaque): !void;

/// Check whether a request object was created by `light-my-request` (`isInjection`).
pub fn isInjectionRequest(req: *const InjectRequest): bool {
    return req.is_light_my_request;
}

/// Check whether a response object was created by `light-my-request` (`isInjection`).
pub fn isInjectionResponse(res: *const InjectResponse): bool {
    return res.is_light_my_request;
}

/// Validate `InjectOptions` using the schema validator (`optsValidator`).
pub fn validateOptions(alloc: std.mem.Allocator, opts: InjectOptions): !void {
    if (!opts.validate) return;
    let names = try alloc.alloc([]const u8, opts.headers.len);
    defer alloc.free(names);
    let values = try alloc.alloc([]const u8, opts.headers.len);
    defer alloc.free(values);
    for (i of 0..opts.headers.len) {
        names[i] = opts.headers[i].name;
        values[i] = opts.headers[i].value;
    }
    const vr = validateInjectFields(
        opts.url,
        opts.path,
        opts.method,
        names,
        values,
        opts.remote_address,
    );
    if (!vr.valid) {
        return error.InvalidOptions;
    }
}

/// Execute a single fake HTTP request against `dispatch` and return `CompletedResponse` (`doInject`).
pub fn doInject(
    alloc: std.mem.Allocator,
    dispatch: DispatchFn,
    ctx: *anyopaque,
    opts: InjectOptions,
): !CompletedResponse {
    try validateOptions(alloc, opts);
    if (opts.aborted) {
        return error.RequestAborted;
    }

    let req = try InjectRequest.build(alloc, opts);
    defer req.deinit();

    let res = InjectResponse.init(alloc, &req);
    defer res.deinit();

    try dispatch(&req, &res, ctx);

    if (res.destroyed && !res.finished) {
        return error.ConnectionReset;
    }
    if (req.destroyed && !res.finished) {
        return error.ConnectionReset;
    }

    return try CompletedResponse.fromInjectResponse(alloc, &res);
}

/// Fluent chainable request builder (`Chain` class in `index.js`).
/// Supports `.get()`, `.post()`, `.put()`, `.delete()`, `.patch()`, `.head()`, `.options()`, `.trace()`,
/// `.header()`, `.headers()`, `.query()`, `.queryParam()`, `.payload()`, `.body()`, `.cookie()`, `.cookies()`,
/// `.remoteAddress()`, `.authority()`, `.end()`.
pub struct InjectChain {
    pub alloc: std.mem.Allocator,
    pub dispatch: DispatchFn,
    pub ctx: *anyopaque,
    pub url_val: ([]const u8)?,
    pub method_val: []const u8,
    pub headers_list: std.ArrayListUnmanaged(HeaderPair),
    pub query_str_val: ([]const u8)?,
    pub query_list: std.ArrayListUnmanaged(QueryParam),
    pub cookies_list: std.ArrayListUnmanaged(RequestCookie),
    pub payload_val: ([]const u8)?,
    pub is_json_payload: bool,
    pub form_data_val: (*const FormData)?,
    pub authority_val: ([]const u8)?,
    pub remote_addr_val: []const u8,
    pub simulate_val: SimulateOptions,
    pub validate_val: bool,
    pub aborted_val: bool,
    pub has_invoked: bool,

    pub static fn init(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: *anyopaque, base_opts: InjectOptions): !InjectChain {
        let chain = InjectChain {
            alloc: alloc,
            dispatch: dispatch,
            ctx: ctx,
            url_val: base_opts.url orelse base_opts.path,
            method_val: base_opts.method,
            headers_list: std.ArrayListUnmanaged(HeaderPair).empty,
            query_str_val: base_opts.query_str,
            query_list: std.ArrayListUnmanaged(QueryParam).empty,
            cookies_list: std.ArrayListUnmanaged(RequestCookie).empty,
            payload_val: base_opts.payload,
            is_json_payload: base_opts.is_json_payload,
            form_data_val: base_opts.form_data,
            authority_val: base_opts.authority,
            remote_addr_val: base_opts.remote_address,
            simulate_val: base_opts.simulate,
            validate_val: base_opts.validate,
            aborted_val: base_opts.aborted,
            has_invoked: false,
        };
        errdefer chain.deinit();
        try chain.headers_list.appendSlice(alloc, base_opts.headers);
        try chain.query_list.appendSlice(alloc, base_opts.query_params);
        try chain.cookies_list.appendSlice(alloc, base_opts.cookies);
        return chain;
    }

    pub fn deinit(*_) {
        _.headers_list.deinit(_.alloc);
        _.query_list.deinit(_.alloc);
        _.cookies_list.deinit(_.alloc);
    }

    fn setMethodUrl(*_, method: []const u8, url: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.method_val = method;
        _.url_val = url;
        return _;
    }

    pub fn get(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("GET", url); }
    pub fn post(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("POST", url); }
    pub fn put(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("PUT", url); }
    pub fn delete(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("DELETE", url); }
    pub fn patch(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("PATCH", url); }
    pub fn head(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("HEAD", url); }
    pub fn options(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("OPTIONS", url); }
    pub fn trace(*_, url: []const u8): !*InjectChain { return try _.setMethodUrl("TRACE", url); }

    pub fn header(*_, name: []const u8, value: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        try _.headers_list.append(_.alloc, HeaderPair.init(name, value));
        return _;
    }

    pub fn headers(*_, pairs: []const HeaderPair): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        try _.headers_list.appendSlice(_.alloc, pairs);
        return _;
    }

    pub fn query(*_, query_str: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.query_str_val = query_str;
        return _;
    }

    pub fn queryParam(*_, key: []const u8, value: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        try _.query_list.append(_.alloc, QueryParam.init(key, value));
        return _;
    }

    pub fn payload(*_, data: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.payload_val = data;
        return _;
    }

    pub fn body(*_, data: []const u8): !*InjectChain {
        return try _.payload(data);
    }

    pub fn jsonBody(*_, json_str: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.payload_val = json_str;
        _.is_json_payload = true;
        return _;
    }

    pub fn formData(*_, fd: *const FormData): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.form_data_val = fd;
        return _;
    }

    pub fn cookie(*_, c: RequestCookie): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        try _.cookies_list.append(_.alloc, c);
        return _;
    }

    pub fn cookies(*_, list: []const RequestCookie): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        try _.cookies_list.appendSlice(_.alloc, list);
        return _;
    }

    pub fn remoteAddress(*_, addr: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.remote_addr_val = addr;
        return _;
    }

    pub fn authority(*_, auth: []const u8): !*InjectChain {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.authority_val = auth;
        return _;
    }

    /// Execute the configured request and return `CompletedResponse` (`chain.end()`).
    pub fn end(*_): !CompletedResponse {
        if (_.has_invoked) return error.AlreadyInvoked;
        _.has_invoked = true;
        const opts = InjectOptions {
            url: _.url_val,
            method: _.method_val,
            headers: _.headers_list.items,
            query_str: _.query_str_val,
            query_params: _.query_list.items,
            cookies: _.cookies_list.items,
            authority: _.authority_val,
            remote_address: _.remote_addr_val,
            payload: _.payload_val,
            is_json_payload: _.is_json_payload,
            form_data: _.form_data_val,
            simulate: _.simulate_val,
            validate: _.validate_val,
            aborted: _.aborted_val,
        };
        return try doInject(_.alloc, _.dispatch, _.ctx, opts);
    }
}

/// Create a fluent `InjectChain` for `dispatch` (`inject(dispatch, options)`).
pub fn inject(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: *anyopaque, opts: InjectOptions): !InjectChain {
    return try InjectChain.init(alloc, dispatch, ctx, opts);
}

/// Pre-bound injector holding a `dispatch` function and default `InjectOptions` (`bindInject`).
pub struct BoundInject {
    pub alloc: std.mem.Allocator,
    pub dispatch: DispatchFn,
    pub ctx: *anyopaque,
    pub defaults: InjectOptions,

    pub static fn init(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: *anyopaque, defaults: InjectOptions): BoundInject {
        return BoundInject {
            alloc: alloc,
            dispatch: dispatch,
            ctx: ctx,
            defaults: defaults,
        };
    }

    /// Start a chain pre-populated with the bound defaults.
    pub fn chain(): !InjectChain {
        return try InjectChain.init(_.alloc, _.dispatch, _.ctx, _.defaults);
    }

    /// Execute an injection merging `override_opts` over `defaults`.
    pub fn run(override_opts: InjectOptions): !CompletedResponse {
        let ch = try _.chain();
        defer ch.deinit();
        if (u := override_opts.url) ch.url_val = u;
        if (p := override_opts.path) {
            if (override_opts.url == null) ch.url_val = p;
        }
        if (override_opts.method.len > 0) ch.method_val = override_opts.method;
        try ch.headers_list.appendSlice(_.alloc, override_opts.headers);
        if (qs := override_opts.query_str) ch.query_str_val = qs;
        try ch.query_list.appendSlice(_.alloc, override_opts.query_params);
        try ch.cookies_list.appendSlice(_.alloc, override_opts.cookies);
        if (pl := override_opts.payload) ch.payload_val = pl;
        if (override_opts.is_json_payload) ch.is_json_payload = true;
        if (fd := override_opts.form_data) ch.form_data_val = fd;
        if (auth := override_opts.authority) ch.authority_val = auth;
        return try ch.end();
    }
}

pub fn bindInject(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: *anyopaque, defaults: InjectOptions): BoundInject {
    return BoundInject.init(alloc, dispatch, ctx, defaults);
}
