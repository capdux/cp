// packages/mockito/src/server.cp
// Mock HTTP server state, Mock builder handle, in-process dispatch, and optional loopback TCP HTTP/1.1 listener.
const std = @import("std");
import mutexMod from "cap:sync/mutex";
const Mutex = mutexMod.Mutex;
import { Request } from "./request.cp";
import { Matcher, PathAndQueryMatcher, RequestMatcherFn, BinaryBody } from "./matcher.cp";
import { Response, ResolvedResponse, StatusCodeFn, HeaderValueFn, BodyWithRequestFn } from "./response.cp";
import { InnerMock, RemoteMock, HeaderMatcherEntry, AssertionReport, buildAssertionReport } from "./mock.cp";
import { isValidHeaderName } from "./error.cp";

/// Options to configure a mockito `Server`.
pub struct ServerOpts {
    pub host: []const u8 = "127.0.0.1",
    pub port: u16 = 0,
    pub assert_on_drop: bool = false,

    pub static fn default(): ServerOpts {
        return ServerOpts{};
    }
}

/// Shared mutable state holding registered mocks and unmatched requests for a `Server`.
pub struct ServerState {
    mutex: Mutex = .{},
    mocks: std.ArrayList(RemoteMock),
    unmatched_requests: std.ArrayList(Request),
    next_id: u64 = 1,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ServerState {
        return ServerState{
            .mocks = .empty,
            .unmatched_requests = .empty,
            .next_id = 1,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (*m of _.mocks.items) m.deinit();
        _.mocks.deinit(_.alloc);
        for (*r of _.unmatched_requests.items) r.deinit();
        _.unmatched_requests.deinit(_.alloc);
    }

    pub fn nextMockId(*_): ![]u8 {
        _.mutex.lock();
        defer _.mutex.unlock();
        const id = _.next_id;
        _.next_id += 1;
        return std.fmt.allocPrint(_.alloc, "mock-{d}", .{id});
    }

    pub fn registerMock(*_, inner: InnerMock): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.mocks.append(_.alloc, RemoteMock.new(inner))?;
    }

    pub fn getMockHits(*_, mock_id: []const u8): usize? {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (m of _.mocks.items) {
            if (std.mem.eql(u8, m.inner.id, mock_id)) {
                return m.inner.hits;
            }
        }
        return null;
    }

    pub fn removeMock(*_, mock_id: []const u8): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        let i: usize = 0;
        while (i < _.mocks.items.len) {
            if (std.mem.eql(u8, _.mocks.items[i].inner.id, mock_id)) {
                let removed = _.mocks.orderedRemove(i);
                removed.deinit();
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getLastUnmatchedRequest(*_, alloc: std.mem.Allocator): !([]u8)? {
        _.mutex.lock();
        defer _.mutex.unlock();
        if (_.unmatched_requests.items.len == 0) return null;
        const last = &_.unmatched_requests.items[_.unmatched_requests.items.len - 1];
        return last.formatted(alloc)?;
    }

    pub fn unmatchedCount(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.unmatched_requests.items.len;
    }

    pub fn mockCount(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.mocks.items.len;
    }

    pub fn reset(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (*m of _.mocks.items) m.deinit();
        _.mocks.clearRetainingCapacity();
        for (*r of _.unmatched_requests.items) r.deinit();
        _.unmatched_requests.clearRetainingCapacity();
    }

    /// Dispatch an incoming `Request` against registered mocks in reverse registration order
    /// (matching upstream mockito: last matching mock that still needs hits wins; else last matching mock; else 501).
    pub fn dispatch(*_, alloc: std.mem.Allocator, req: *const Request): !ResolvedResponse {
        _.mutex.lock();
        defer _.mutex.unlock();

        let fallback_idx: usize? = null;
        let i: usize = _.mocks.items.len;
        while (i > 0) {
            i -= 1;
            const m = &_.mocks.items[i];
            if (m.matches(alloc, req)) {
                if (m.isMissingHits()) {
                    m.inner.hits += 1;
                    return m.inner.response.resolve(alloc, req);
                }
                if (fallback_idx == null) {
                    fallback_idx = i;
                }
            }
        }

        if (fi := fallback_idx) {
            const m = &_.mocks.items[fi];
            m.inner.hits += 1;
            return m.inner.response.resolve(alloc, req);
        }

        // Unmatched request: record it and respond with 501 Not Implemented.
        const req_copy = req.clone(_.alloc)?;
        _.unmatched_requests.append(_.alloc, req_copy)?;

        let resp_tmpl = Response.init(alloc)?;
        defer resp_tmpl.deinit();
        resp_tmpl.setStatus(501)?;
        return resp_tmpl.resolve(alloc, req);
    }
}

/// Fluent builder & assertion handle for a single mocked endpoint on a `Server`.
pub struct Mock {
    state: *ServerState,
    inner: InnerMock,
    created: bool = false,
    assert_on_drop: bool = false,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Match a request header by name (case-insensitive) and `Matcher`.
    pub fn matchHeader(*_, name: []const u8, matcher: Matcher): !*Mock {
        if (!isValidHeaderName(name)) {
            let m = matcher;
            m.deinit(_.alloc);
            return error.InvalidHeaderName;
        }
        const n = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(n); } }
        _.inner.headers.append(_.alloc, HeaderMatcherEntry{
            .name = n,
            .matcher = matcher,
        })?;
        return _;
    }

    /// Convenience: match a request header with an exact string value.
    pub fn matchHeaderExact(*_, name: []const u8, value: []const u8): !*Mock {
        const m = Matcher.fromExact(_.alloc, value)?;
        return _.matchHeader(name, m);
    }

    /// Match the request body with a `Matcher`.
    pub fn matchBody(*_, matcher: Matcher): *Mock {
        _.inner.body.deinit(_.alloc);
        _.inner.body = matcher;
        return _;
    }

    /// Convenience: match the request body with an exact string.
    pub fn matchBodyExact(*_, body: []const u8): !*Mock {
        const m = Matcher.fromExact(_.alloc, body)?;
        return _.matchBody(m);
    }

    /// Match the query string portion of the request URI separately from the path.
    pub fn matchQuery(*_, query_matcher: Matcher): !*Mock {
        switch (_.inner.path) {
            .unified => |p| {
                const p_clone = p.clone(_.alloc)?;
                _.inner.path.deinit(_.alloc);
                _.inner.path = .{ .split = .{ .path = p_clone, .query = query_matcher } };
            },
            .split => |*s| {
                s.query.deinit(_.alloc);
                s.query = query_matcher;
            },
        }
        return _;
    }

    /// Attach a custom predicate function `fn(*const Request) bool`.
    pub fn matchRequest(*_, predicate: RequestMatcherFn): *Mock {
        _.inner.request_matcher = predicate;
        return _;
    }

    /// Set the mock HTTP response status code (100..=599).
    pub fn withStatus(*_, status: u16): !*Mock {
        _.inner.response.setStatus(status)?;
        return _;
    }

    /// Set a dynamic status code callback computed from the incoming request.
    pub fn withStatusFromRequest(*_, f: StatusCodeFn): *Mock {
        _.inner.response.setStatusFromRequest(f);
        return _;
    }

    /// Set a response header with a static string value.
    pub fn withHeader(*_, name: []const u8, value: []const u8): !*Mock {
        if (!isValidHeaderName(name)) return error.InvalidHeaderName;
        _.inner.response.setHeader(name, value)?;
        return _;
    }

    /// Set a response header computed dynamically from the incoming request.
    pub fn withHeaderFromRequest(*_, name: []const u8, f: HeaderValueFn): !*Mock {
        if (!isValidHeaderName(name)) return error.InvalidHeaderName;
        _.inner.response.setHeaderFromRequest(name, f)?;
        return _;
    }

    /// Set a static response body.
    pub fn withBody(*_, body: []const u8): !*Mock {
        _.inner.response.setBody(body)?;
        return _;
    }

    /// Set a response body computed dynamically from the incoming request.
    pub fn withBodyFromRequest(*_, f: BodyWithRequestFn): *Mock {
        _.inner.response.setBodyFromRequest(f);
        return _;
    }

    /// Load the response body from a file on disk.
    pub fn withBodyFromFile(*_, file_path: []const u8): !*Mock {
        let bb = BinaryBody.fromPath(_.alloc, file_path)?;
        defer bb.deinit();
        _.inner.response.setBody(bb.content)?;
        return _;
    }

    /// Set a chunked transfer-encoded response body.
    pub fn withChunkedBody(*_, chunks: []const []const u8): !*Mock {
        _.inner.response.setChunkedBody(chunks)?;
        return _;
    }

    /// Expect exactly `hits` requests to match this mock.
    pub fn expect(*_, expected_hits: usize): *Mock {
        _.inner.expected_hits_at_least = expected_hits;
        _.inner.expected_hits_at_most = expected_hits;
        return _;
    }

    /// Expect at least `hits` requests to match this mock.
    pub fn expectAtLeast(*_, expected_hits: usize): *Mock {
        _.inner.expected_hits_at_least = expected_hits;
        return _;
    }

    /// Expect at most `hits` requests to match this mock.
    pub fn expectAtMost(*_, expected_hits: usize): *Mock {
        _.inner.expected_hits_at_most = expected_hits;
        return _;
    }

    /// Register this mock on the `Server` so it begins matching incoming requests.
    pub fn create(*_): !*Mock {
        if (_.created) return _;
        const cloned = _.inner.clone(_.alloc)?;
        _.state.registerMock(cloned)?;
        _.created = true;
        return _;
    }

    /// Return the current hit count recorded on the server for this mock.
    pub fn hits(): usize {
        return _.state.getMockHits(_.inner.id) orelse 0;
    }

    /// Return `true` if this mock has been called the expected number of times.
    pub fn matched(): bool {
        const h = _.hits();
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

    /// Produce a full `AssertionReport` (with diff against last unmatched request if failed).
    pub fn assertReport(*_, alloc: std.mem.Allocator): !AssertionReport {
        const h = _.hits();
        const last_unmatched = _.state.getLastUnmatchedRequest(alloc)?;
        defer if (u := last_unmatched) unsafe { alloc.free(u); }
        return buildAssertionReport(alloc, &_.inner, h, last_unmatched);
    }

    /// Assert that expectations were met; returns `error.AssertionFailed` if not.
    pub fn assert(): !void {
        if (!_.matched()) {
            return error.AssertionFailed;
        }
    }

    /// Remove this mock from the server.
    pub fn remove(*_): bool {
        _.created = false;
        return _.state.removeMock(_.inner.id);
    }
}

/// One instance of a mockito HTTP mock server.
pub struct Server {
    alloc: std.mem.Allocator,
    opts: ServerOpts,
    state: *ServerState,
    bound_port: u16,

    /// Create a new mock server with default options (`127.0.0.1`, ephemeral port).
    pub static fn new(alloc: std.mem.Allocator): !Server {
        return Server.newWithOpts(alloc, ServerOpts.default());
    }

    /// Create a new mock server with custom `ServerOpts`.
    pub static fn newWithOpts(alloc: std.mem.Allocator, opts: ServerOpts): !Server {
        let st = unsafe { alloc.create(ServerState) }?;
        st.* = ServerState.init(alloc);
        const port_val: u16 = if (opts.port == 0) 18080 else opts.port;
        return Server{
            .alloc = alloc,
            .opts = opts,
            .state = st,
            .bound_port = port_val,
        };
    }

    pub fn deinit(*_) {
        _.state.deinit();
        unsafe { _.alloc.destroy(_.state); }
    }

    /// Return the base URL of this mock server (e.g. `"http://127.0.0.1:18080"`).
    pub fn url(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ _.opts.host, _.bound_port });
    }

    /// Return `"host:port"` (e.g. `"127.0.0.1:18080"`).
    pub fn hostWithPort(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.opts.host, _.bound_port });
    }

    pub fn host(): []const u8 {
        return _.opts.host;
    }

    pub fn port(): u16 {
        return _.bound_port;
    }

    /// Initialize a new `Mock` builder for `method` and `path_matcher` (call `.create()` to activate).
    pub fn mock(*_, method_str: []const u8, path_matcher: Matcher): !Mock {
        const id_str = _.state.nextMockId()?;
        defer { unsafe { _.alloc.free(id_str); } }
        const inner = InnerMock.init(_.alloc, id_str, method_str, path_matcher)?;
        return Mock{
            .state = _.state,
            .inner = inner,
            .created = false,
            .assert_on_drop = _.opts.assert_on_drop,
            .alloc = _.alloc,
        };
    }

    /// Convenience: initialize a `Mock` with an exact path string (e.g. `server.mockExact("GET", "/hello")`).
    pub fn mockExact(*_, method_str: []const u8, path_str: []const u8): !Mock {
        const pm = Matcher.fromExact(_.alloc, path_str)?;
        return _.mock(method_str, pm);
    }

    /// Dispatch a `Request` directly against this server and return the `ResolvedResponse`.
    pub fn handleRequest(*_, alloc: std.mem.Allocator, req: *const Request): !ResolvedResponse {
        return _.state.dispatch(alloc, req);
    }

    /// Parse a raw HTTP/1.1 request, dispatch against mocks, and serialize the HTTP/1.1 response.
    pub fn handleRawHttp1(*_, alloc: std.mem.Allocator, raw_req: []const u8): ![]u8 {
        let req = Request.parseHttp1(alloc, raw_req)?;
        defer req.deinit();
        let resp = _.state.dispatch(alloc, &req)?;
        defer resp.deinit();
        return resp.toHttp1Bytes(alloc);
    }

    /// Remove all mocks and unmatched requests from this server.
    pub fn reset(*_) {
        _.state.reset();
    }

    pub fn mockCount(): usize {
        return _.state.mockCount();
    }

    pub fn unmatchedCount(): usize {
        return _.state.unmatchedCount();
    }

    pub fn hasUnmatchedRequests(): bool {
        return _.state.unmatchedCount() > 0;
    }

    /// Return the formatted representation of the most recent unmatched request, if any.
    pub fn lastUnmatchedRequest(alloc: std.mem.Allocator): !([]u8)? {
        return _.state.getLastUnmatchedRequest(alloc);
    }

    /// Convenience: initialize a `Mock` matching path with a regular expression pattern.
    pub fn mockRegex(*_, method_str: []const u8, pattern: []const u8): !Mock {
        const pm = Matcher.fromRegex(_.alloc, pattern)?;
        return _.mock(method_str, pm);
    }

    /// Convenience: initialize a `Mock` matching any path.
    pub fn mockAny(*_, method_str: []const u8): !Mock {
        return _.mock(method_str, .any);
    }

    /// Check whether every currently registered mock on this server has satisfied its hit expectations.
    pub fn allMocksMatched(): bool {
        _.state.mutex.lock();
        defer _.state.mutex.unlock();
        for (m of _.state.mocks.items) {
            if (!m.hitsSatisfied()) return false;
        }
        return true;
    }

    /// Assert that all registered mocks on this server have satisfied their hit expectations.
    pub fn assertAll(): !void {
        if (!_.allMocksMatched()) {
            return error.AssertionFailed;
        }
    }

    /// Dispatch a batch of raw HTTP/1.1 requests sequentially and return their serialized responses.
    pub fn handleRawHttp1Batch(*_, alloc: std.mem.Allocator, raw_reqs: []const []const u8): ![][]u8 {
        let out = unsafe { alloc.alloc([]u8, raw_reqs.len) }?;
        let i: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < i) {
                unsafe { alloc.free(out[k]); }
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        while (i < raw_reqs.len) {
            out[i] = _.handleRawHttp1(alloc, raw_reqs[i])?;
            i += 1;
        }
        return out;
    }
}
