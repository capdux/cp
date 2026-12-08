// packages/mockito/src/mock.cp
// Mock definition, header/body/query/request matching, expectations, assertions, and diff reporting.
const std = @import("std");
import { Request } from "./request.cp";
import { Matcher, PathAndQueryMatcher, RequestMatcherFn, BinaryBody } from "./matcher.cp";
import { Response, StatusCodeFn, HeaderValueFn, BodyWithRequestFn } from "./response.cp";
import { isValidHeaderName } from "./error.cp";
import diffMod from "./diff.cp";

pub struct HeaderMatcherEntry {
    pub name: []u8,
    pub matcher: Matcher,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.name);
        _.matcher.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !HeaderMatcherEntry {
        const n = alloc.dupe(u8, _.name)?;
        errdefer alloc.free(n);
        const m = _.matcher.clone(alloc)?;
        return HeaderMatcherEntry{ .name = n, .matcher = m };
    }
}

/// Core mock specification stored both in a `Mock` handle and inside `ServerState`.
pub struct InnerMock {
    pub id: []u8,
    pub method: []u8,
    pub path: PathAndQueryMatcher,
    pub headers: std.ArrayList(HeaderMatcherEntry),
    pub body: Matcher,
    pub request_matcher: RequestMatcherFn? = null,
    pub response: Response,
    pub hits: usize = 0,
    pub expected_hits_at_least: usize? = null,
    pub expected_hits_at_most: usize? = null,
    alloc: std.mem.Allocator,

    pub static fn init(
        alloc: std.mem.Allocator,
        id_str: []const u8,
        method_str: []const u8,
        path_matcher: Matcher,
    ): !InnerMock {
        const id_dup = alloc.dupe(u8, id_str)?;
        errdefer alloc.free(id_dup);
        const m_dup = alloc.dupe(u8, method_str)?;
        errdefer alloc.free(m_dup);
        const resp = Response.init(alloc)?;
        return InnerMock{
            .id = id_dup,
            .method = m_dup,
            .path = .{ .unified = path_matcher },
            .headers = .empty,
            .body = .any,
            .request_matcher = null,
            .response = resp,
            .hits = 0,
            .expected_hits_at_least = null,
            .expected_hits_at_most = null,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        _.alloc.free(_.id);
        _.alloc.free(_.method);
        _.path.deinit(_.alloc);
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        _.body.deinit(_.alloc);
        _.response.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !InnerMock {
        const id_dup = alloc.dupe(u8, _.id)?;
        errdefer alloc.free(id_dup);
        const m_dup = alloc.dupe(u8, _.method)?;
        errdefer alloc.free(m_dup);
        let p_copy = _.path.clone(alloc)?;
        errdefer p_copy.deinit(alloc);
        let hdrs: std.ArrayList(HeaderMatcherEntry) = .empty;
        errdefer {
            for (*h of hdrs.items) h.deinit(alloc);
            hdrs.deinit(alloc);
        }
        for (h of _.headers.items) {
            hdrs.append(alloc, h.clone(alloc)?)?;
        }
        let b_copy = _.body.clone(alloc)?;
        errdefer b_copy.deinit(alloc);
        const r_copy = _.response.clone(alloc)?;
        return InnerMock{
            .id = id_dup,
            .method = m_dup,
            .path = p_copy,
            .headers = hdrs,
            .body = b_copy,
            .request_matcher = _.request_matcher,
            .response = r_copy,
            .hits = _.hits,
            .expected_hits_at_least = _.expected_hits_at_least,
            .expected_hits_at_most = _.expected_hits_at_most,
            .alloc = alloc,
        };
    }

    /// Format this mock's expected HTTP request signature for mismatch diff reporting.
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, "\r\n")?;
        out.appendSlice(alloc, _.method)?;
        out.append(alloc, ' ')?;
        const pstr = _.path.format(alloc)?;
        defer alloc.free(pstr);
        out.appendSlice(alloc, pstr)?;
        for (h of _.headers.items) {
            out.appendSlice(alloc, h.name)?;
            out.appendSlice(alloc, ": ")?;
            const mstr = h.matcher.format(alloc)?;
            defer alloc.free(mstr);
            out.appendSlice(alloc, mstr)?;
            out.appendSlice(alloc, "\r\n")?;
        }
        switch (_.body) {
            .any => {},
            else => {
                const bstr = _.body.format(alloc)?;
                defer alloc.free(bstr);
                out.appendSlice(alloc, bstr)?;
                out.appendSlice(alloc, "\r\n")?;
            },
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Server-side registered mock with matching and hit-count evaluation.
pub struct RemoteMock {
    pub inner: InnerMock,

    pub static fn new(inner: InnerMock): RemoteMock {
        return RemoteMock{ .inner = inner };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn matches(alloc: std.mem.Allocator, req: *const Request): bool {
        return _.methodMatches(req) and
            _.pathMatches(alloc, req) and
            _.headersMatch(alloc, req) and
            _.bodyMatches(alloc, req) and
            _.requestMatches(req);
    }

    pub fn methodMatches(req: *const Request): bool {
        return std.mem.eql(u8, _.inner.method, req.method());
    }

    pub fn pathMatches(alloc: std.mem.Allocator, req: *const Request): bool {
        return _.inner.path.matchesValue(alloc, req.pathAndQuery());
    }

    pub fn headersMatch(alloc: std.mem.Allocator, req: *const Request): bool {
        for (entry of _.inner.headers.items) {
            const vals = req.header(alloc, entry.name) catch return false;
            defer alloc.free(vals);
            if (!entry.matcher.matchesValues(alloc, vals)) {
                return false;
            }
        }
        return true;
    }

    pub fn bodyMatches(alloc: std.mem.Allocator, req: *const Request): bool {
        const b = req.body() catch "";
        if (_.inner.body.matchesBinaryValue(b)) {
            return true;
        }
        return _.inner.body.matchesValue(alloc, b);
    }

    pub fn requestMatches(req: *const Request): bool {
        if (f := _.inner.request_matcher) {
            return f(req);
        }
        return true;
    }

    /// True when this mock still expects more hits before being considered exhausted.
    pub fn isMissingHits(): bool {
        if (_.inner.expected_hits_at_most != null) {
            return _.inner.hits < _.inner.expected_hits_at_most.?;
        }
        if (_.inner.expected_hits_at_least != null) {
            return _.inner.hits < _.inner.expected_hits_at_least.?;
        }
        return _.inner.hits < 1;
    }

    /// Check whether actual hit count satisfies `expected_hits_at_least` / `expected_hits_at_most`.
    pub fn hitsSatisfied(): bool {
        const h = _.inner.hits;
        if (_.inner.expected_hits_at_least == null and _.inner.expected_hits_at_most == null) {
            return h == 1;
        }
        if (lo := _.inner.expected_hits_at_least) {
            if (h < lo) return false;
        }
        if (hi := _.inner.expected_hits_at_most) {
            if (h > hi) return false;
        }
        return true;
    }
}

/// Result of calling `Mock.checkAssertion`, including diff report on failure.
pub struct AssertionReport {
    pub passed: bool,
    pub hits: usize,
    pub message: []u8,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        _.alloc.free(_.message);
    }
}

/// Build an assertion report comparing expected hit bounds and (if unmatched) diffing against last unmatched request.
pub fn buildAssertionReport(
    alloc: std.mem.Allocator,
    inner: *const InnerMock,
    hits: usize,
    last_unmatched: ([]const u8)?,
): !AssertionReport {
    let passed = true;
    if (inner.expected_hits_at_least == null and inner.expected_hits_at_most == null) {
        passed = (hits == 1);
    } else {
        if (lo := inner.expected_hits_at_least) {
            if (hits < lo) passed = false;
        }
        if (hi := inner.expected_hits_at_most) {
            if (hits > hi) passed = false;
        }
    }
    if (passed) {
        return AssertionReport{
            .passed = true,
            .hits = hits,
            .message = alloc.dupe(u8, "OK")?,
            .alloc = alloc,
        };
    }

    let msg: std.ArrayList(u8) = .empty;
    errdefer msg.deinit(alloc);
    const expected_desc = inner.format(alloc)?;
    defer alloc.free(expected_desc);

    const header_msg = std.fmt.allocPrint(
        alloc,
        "Expected hit(s) not satisfied (actual hits: {d}) for mock:{s}",
        .{ hits, expected_desc },
    )?;
    defer alloc.free(header_msg);
    msg.appendSlice(alloc, header_msg)?;

    if (unmatched := last_unmatched) {
        const diff_str = diffMod.compare(alloc, expected_desc, unmatched)?;
        defer alloc.free(diff_str);
        msg.appendSlice(alloc, "\nLast unmatched request diff:\n")?;
        msg.appendSlice(alloc, diff_str)?;
    }
    return AssertionReport{
        .passed = false,
        .hits = hits,
        .message = msg.toOwnedSlice(alloc)?,
        .alloc = alloc,
    };
}
