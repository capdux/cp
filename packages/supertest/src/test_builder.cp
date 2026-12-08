// Fluent HTTP Test request/assertion builder for supertest.
import { eqIgnoreCase } from "cap:ascii";
const std = @import("std");
import {
    HttpMethod,
    RequestData,
    ResponseData,
    AppHandler,
    SupertestError,
    statusText,
} from "./types.cp";
import { CookieAssertion, CookieJar } from "./cookies.cp";

pub const CustomAssertFn = *const fn (res: *const ResponseData, ctx: usize) anyerror!void;

pub enum ExpectationKind {
    Status,
    HeaderExact,
    HeaderContains,
    HeaderExists,
    BodyExact,
    BodyContains,
    CustomFn,
}

pub struct Expectation {
    kind: ExpectationKind,
    expected_status: u16 = 0,
    field: []const u8 = "",
    expected_value: []const u8 = "",
    custom_fn: CustomAssertFn? = null,
    custom_ctx: usize = 0,
}

pub struct Test {
    allocator: std.mem.Allocator,
    handler: AppHandler,
    handler_ctx: usize = 0,
    req: RequestData,
    expectations: std.ArrayListUnmanaged(Expectation) = .empty,
    cookie_assertions: std.ArrayListUnmanaged(*const CookieAssertion) = .empty,
    jar: (*CookieJar)? = null,
    max_redirects: u8 = 0,
    last_error_detail: []u8 = &.{},

    pub static fn init(
        allocator: std.mem.Allocator,
        handler: AppHandler,
        handler_ctx: usize,
        method: HttpMethod,
        url: []const u8,
    ): !Test {
        return Test{
            .allocator = allocator,
            .handler = handler,
            .handler_ctx = handler_ctx,
            .req = try RequestData.init(allocator, method, url),
            .expectations = .empty,
            .cookie_assertions = .empty,
            .jar = null,
            .max_redirects = 0,
            .last_error_detail = &.{},
        };
    }

    pub fn deinit(*_) {
        _.req.deinit();
        _.expectations.deinit(_.allocator);
        _.cookie_assertions.deinit(_.allocator);
        if (_.last_error_detail.len > 0) {
            _.allocator.free(_.last_error_detail);
            _.last_error_detail = &.{};
        }
    }

    pub fn attachCookieJar(*_, jar: *CookieJar) {
        _.jar = jar;
    }

    pub fn http2(*_): *Test {
        _.req.is_http2 = true;
        return _;
    }

    pub fn redirects(*_, count: u8): *Test {
        _.max_redirects = count;
        return _;
    }

    pub fn set(*_, field: []const u8, value: []const u8): !*Test {
        try _.req.setHeader(field, value);
        return _;
    }

    pub fn setType(*_, content_type: []const u8): !*Test {
        const mapped = if (std.mem.eql(u8, content_type, "json"))
            "application/json"
        else if (std.mem.eql(u8, content_type, "form"))
            "application/x-www-form-urlencoded"
        else if (std.mem.eql(u8, content_type, "text"))
            "text/plain"
        else if (std.mem.eql(u8, content_type, "html"))
            "text/html"
        else
            content_type;
        try _.req.setHeader("Content-Type", mapped);
        return _;
    }

    pub fn accept(*_, accept_val: []const u8): !*Test {
        const mapped = if (std.mem.eql(u8, accept_val, "json"))
            "application/json"
        else if (std.mem.eql(u8, accept_val, "html"))
            "text/html"
        else
            accept_val;
        try _.req.setHeader("Accept", mapped);
        return _;
    }

    pub fn authBasic(*_, user: []const u8, pass: []const u8): !*Test {
        const raw = try std.fmt.allocPrint(_.allocator, "{s}:{s}", .{ user, pass });
        defer _.allocator.free(raw);
        const enc_len = std.base64.standard.Encoder.calcSize(raw.len);
        const enc = try _.allocator.alloc(u8, enc_len);
        defer _.allocator.free(enc);
        const b64 = std.base64.standard.Encoder.encode(enc, raw);
        const hdr = try std.fmt.allocPrint(_.allocator, "Basic {s}", .{b64});
        defer _.allocator.free(hdr);
        try _.req.setHeader("Authorization", hdr);
        return _;
    }

    pub fn authBearer(*_, token: []const u8): !*Test {
        const hdr = try std.fmt.allocPrint(_.allocator, "Bearer {s}", .{token});
        defer _.allocator.free(hdr);
        try _.req.setHeader("Authorization", hdr);
        return _;
    }

    pub fn query(*_, key: []const u8, value: []const u8): !*Test {
        try _.req.appendQuery(key, value);
        return _;
    }

    pub fn send(*_, payload: []const u8): !*Test {
        try _.req.setBody(payload);
        return _;
    }

    pub fn sendJson(*_, json_payload: []const u8): !*Test {
        try _.req.setHeader("Content-Type", "application/json");
        try _.req.setBody(json_payload);
        return _;
    }

    pub fn expectStatus(*_, status: u16): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.Status,
            .expected_status = status,
        });
        return _;
    }

    pub fn expectHeader(*_, field: []const u8, expected: []const u8): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.HeaderExact,
            .field = field,
            .expected_value = expected,
        });
        return _;
    }

    pub fn expectHeaderContains(*_, field: []const u8, substr: []const u8): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.HeaderContains,
            .field = field,
            .expected_value = substr,
        });
        return _;
    }

    pub fn expectHeaderExists(*_, field: []const u8): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.HeaderExists,
            .field = field,
        });
        return _;
    }

    pub fn expectBody(*_, expected: []const u8): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.BodyExact,
            .expected_value = expected,
        });
        return _;
    }

    pub fn expectBodyContains(*_, substr: []const u8): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.BodyContains,
            .expected_value = substr,
        });
        return _;
    }

    pub fn expectFn(*_, assert_fn: CustomAssertFn, ctx: usize): !*Test {
        try _.expectations.append(_.allocator, Expectation{
            .kind = ExpectationKind.CustomFn,
            .custom_fn = assert_fn,
            .custom_ctx = ctx,
        });
        return _;
    }

    pub fn expectCookies(*_, ca: *const CookieAssertion): !*Test {
        try _.cookie_assertions.append(_.allocator, ca);
        return _;
    }

    pub fn lastErrorDetail(): []const u8 {
        return _.last_error_detail;
    }

    fn setDetail(*_, msg: []u8) {
        if (_.last_error_detail.len > 0) _.allocator.free(_.last_error_detail);
        _.last_error_detail = msg;
    }

    /// Execute the HTTP request against the target app handler (following configured redirects)
    /// and run all queued expectations. Returns the ResponseData on success.
    pub fn end(*_): !ResponseData {
        let hops: u8 = 0;
        while (true) {
            if (jar := _.jar) {
                if (jar.count() > 0) {
                    const hdr = try jar.toCookieHeader(_.allocator);
                    defer _.allocator.free(hdr);
                    try _.req.setHeader("Cookie", hdr);
                }
            }

            let res = ResponseData.init(_.allocator, 200);
            errdefer res.deinit();
            try _.handler(_.allocator, &_.req, &res, _.handler_ctx);

            if (jar := _.jar) {
                try jar.saveFromResponse(&res);
            }

            if (res.isRedirect() and hops < _.max_redirects) {
                if (loc := res.getHeader("Location")) {
                    const next_url = try _.allocator.dupe(u8, loc);
                    _.allocator.free(_.req.url);
                    _.req.url = next_url;
                    if (res.status == 303) {
                        _.req.method = HttpMethod.GET;
                        _.req.body.clearRetainingCapacity();
                    }
                    res.deinit();
                    hops += 1;
                    continue;
                }
            }

            try _.assertResponse(&res);
            return res;
        }
    }

    /// Verify all expectations and cookie assertions against `res`.
    pub fn assertResponse(*_, res: *const ResponseData): !void {
        for (exp of _.expectations.items) {
            switch (exp.kind) {
                ExpectationKind.Status => {
                    if (res.status != exp.expected_status) {
                        const msg = try std.fmt.allocPrint(
                            _.allocator,
                            "expected {d} \"{s}\", got {d} \"{s}\"",
                            .{ exp.expected_status, statusText(exp.expected_status), res.status, statusText(res.status) },
                        );
                        _.setDetail(msg);
                        return SupertestError.StatusMismatch;
                    }
                },
                ExpectationKind.HeaderExact => {
                    const actual = res.getHeader(exp.field) orelse {
                        const msg = try std.fmt.allocPrint(_.allocator, "expected \"{s}\" header field", .{exp.field});
                        _.setDetail(msg);
                        return SupertestError.HeaderMissing;
                    };
                    if (!std.mem.eql(u8, actual, exp.expected_value)) {
                        const msg = try std.fmt.allocPrint(
                            _.allocator,
                            "expected \"{s}\" of \"{s}\", got \"{s}\"",
                            .{ exp.field, exp.expected_value, actual },
                        );
                        _.setDetail(msg);
                        return SupertestError.HeaderMismatch;
                    }
                },
                ExpectationKind.HeaderContains => {
                    const actual = res.getHeader(exp.field) orelse {
                        const msg = try std.fmt.allocPrint(_.allocator, "expected \"{s}\" header field", .{exp.field});
                        _.setDetail(msg);
                        return SupertestError.HeaderMissing;
                    };
                    if (std.mem.indexOf(u8, actual, exp.expected_value) == null) {
                        const msg = try std.fmt.allocPrint(
                            _.allocator,
                            "expected \"{s}\" matching \"{s}\", got \"{s}\"",
                            .{ exp.field, exp.expected_value, actual },
                        );
                        _.setDetail(msg);
                        return SupertestError.HeaderMismatch;
                    }
                },
                ExpectationKind.HeaderExists => {
                    if (res.getHeader(exp.field) == null) {
                        const msg = try std.fmt.allocPrint(_.allocator, "expected \"{s}\" header field", .{exp.field});
                        _.setDetail(msg);
                        return SupertestError.HeaderMissing;
                    }
                },
                ExpectationKind.BodyExact => {
                    if (!std.mem.eql(u8, res.text(), exp.expected_value)) {
                        const msg = try std.fmt.allocPrint(
                            _.allocator,
                            "expected body \"{s}\", got \"{s}\"",
                            .{ exp.expected_value, res.text() },
                        );
                        _.setDetail(msg);
                        return SupertestError.BodyMismatch;
                    }
                },
                ExpectationKind.BodyContains => {
                    if (std.mem.indexOf(u8, res.text(), exp.expected_value) == null) {
                        const msg = try std.fmt.allocPrint(
                            _.allocator,
                            "expected body containing \"{s}\", got \"{s}\"",
                            .{ exp.expected_value, res.text() },
                        );
                        _.setDetail(msg);
                        return SupertestError.BodyMismatch;
                    }
                },
                ExpectationKind.CustomFn => {
                    if (cb := exp.custom_fn) {
                        cb(res, exp.custom_ctx) catch return SupertestError.CustomAssertionFailed;
                    }
                },
            }
        }

        for (ca of _.cookie_assertions.items) {
            try ca.verify(res);
        }
    }
}
