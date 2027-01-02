// packages/httpmock/src/server_state.cp
// Server state manager handling active mocks, request history, closest-match
// diagnostics, forwarding rules, proxy rules, and traffic recording.
// Mirrors crates.io/httpmock@0.9.0 src/server/state/{mod.rs, proxy.rs, record.rs}.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import {
    HttpMockRequest,
    HttpMockResponse,
    HttpMockBytes,
    KeyValuePair,
    MockServerHttpResponse,
} from "./common_types.cp";
import {
    RequestRequirements,
    MockDefinition,
    ActiveMock,
    ForwardingRuleConfig,
    ActiveForwardingRule,
    ProxyRuleConfig,
    ActiveProxyRule,
    RecordingRuleConfig,
    ActiveRecording,
    ClosestMatch,
    Mismatch,
} from "./common_model.cp";
import { StaticMockDefinition } from "./common_static_mock.cp";
import {
    requestMatches,
    getRequestDistance,
    getRequestMismatches,
} from "./server_matchers.cp";

/// Result of matching an incoming HTTP request against active mocks.
pub struct MockMatchResult {
    mock_id: usize,
    response: HttpMockResponse,
    delay_ms: u64? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.response.deinit(alloc);
    }
}

/// Server statistics snapshot.
pub struct ServerStats {
    active_mocks: usize,
    static_mocks: usize,
    recorded_history_len: usize,
    forwarding_rules: usize,
    proxy_rules: usize,
    active_recordings: usize,
}

/// Core in-memory state container for an `HttpMockServer` instance.
pub struct HttpMockStateManager {
    alloc: std.mem.Allocator,
    mocks: ManagedVec<ActiveMock> = ManagedVec<ActiveMock>.init(std.heap.page_allocator),
    history: ManagedVec<HttpMockRequest> = ManagedVec<HttpMockRequest>.init(std.heap.page_allocator),
    forwarding_rules: ManagedVec<ActiveForwardingRule> = ManagedVec<ActiveForwardingRule>.init(std.heap.page_allocator),
    proxy_rules: ManagedVec<ActiveProxyRule> = ManagedVec<ActiveProxyRule>.init(std.heap.page_allocator),
    recordings: ManagedVec<ActiveRecording> = ManagedVec<ActiveRecording>.init(std.heap.page_allocator),
    next_mock_id: usize = 0,
    next_forwarding_id: usize = 0,
    next_proxy_id: usize = 0,
    next_recording_id: usize = 0,
    max_history_len: usize = 1000,

    pub static fn init(alloc: std.mem.Allocator): HttpMockStateManager {
        return HttpMockStateManager { alloc: alloc };
    }

    pub fn deinit(*_) {
        for (*m of _.mocks.items) m.deinit(_.alloc);
        _.mocks.deinit();
        for (*r of _.history.items) r.deinit(_.alloc);
        _.history.deinit();
        for (*f of _.forwarding_rules.items) f.deinit(_.alloc);
        _.forwarding_rules.deinit();
        for (*p of _.proxy_rules.items) p.deinit(_.alloc);
        _.proxy_rules.deinit();
        for (*rec of _.recordings.items) rec.deinit(_.alloc);
        _.recordings.deinit();
    }

    // ------------------------------------------------------------------------
    // Mock CRUD & Validation
    // ------------------------------------------------------------------------

    /// Validate and register a new mock definition, returning the assigned mock ID.
    pub fn addMock(*_, definition: MockDefinition, is_static: bool): usize! {
        let def = definition;

        try validateRequestRequirements(&def.request);
        const validated_limit: usize? = if (n := def.up_to_n_times)
            try validateUpToNTimes(n)
        else
            null;

        const id = _.next_mock_id;
        _.next_mock_id += 1;

        const active = ActiveMock {
            id: id,
            call_counter: 0,
            definition: def,
            is_static: is_static,
            up_to_n_times: validated_limit,
        };
        try _.mocks.push(active);
        return id;
    }

    /// Read a snapshot of an active mock by ID.
    pub fn readMock(id: usize): ActiveMock? {
        for (m of _.mocks.items) {
            if (m.id == id) return m;
        }
        return null;
    }

    /// Read a mutable pointer to an active mock by ID.
    pub fn getMockMut(*_, id: usize): (*ActiveMock)? {
        for (*m of _.mocks.items) {
            if (m.id == id) return m;
        }
        return null;
    }

    /// Read the hit counter of a mock by ID.
    pub fn mockHits(id: usize): usize! {
        for (m of _.mocks.items) {
            if (m.id == id) return m.call_counter;
        }
        return error.MockNotFound;
    }

    /// Update `up_to_n_times` on an existing mock.
    pub fn setMockUpToNTimes(*_, id: usize, count: usize): void! {
        const validated = try validateUpToNTimes(count);
        for (*m of _.mocks.items) {
            if (m.id == id) {
                m.up_to_n_times = validated;
                m.definition.up_to_n_times = validated;
                return;
            }
        }
        return error.MockNotFound;
    }

    /// Delete a specific mock by ID.
    pub fn deleteMock(*_, id: usize): bool {
        let i: usize = 0;
        while (i < _.mocks.items.len) : (i += 1) {
            if (_.mocks.items[i].id == id) {
                _.mocks.items[i].deinit(_.alloc);
                * = _.mocks.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    /// Delete all non-static mocks (mirrors upstream `delete_all_mocks`).
    pub fn deleteAllMocks(*_) {
        let i: usize = 0;
        while (i < _.mocks.items.len) {
            if (!_.mocks.items[i].is_static) {
                _.mocks.items[i].deinit(_.alloc);
                * = _.mocks.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    /// Reset all non-static mocks, history, proxy/forwarding rules, and recordings.
    pub fn reset(*_) {
        _.deleteAllMocks();
        _.resetHistory();
        _.deleteAllForwardingRules();
        _.deleteAllProxyRules();
        _.deleteAllRecordings();
    }

    /// Clear recorded request history.
    pub fn resetHistory(*_) {
        for (*r of _.history.items) r.deinit(_.alloc);
        _.history.clearRetainingCapacity();
    }

    /// Record an incoming request into server history (FIFO bounded by `max_history_len`).
    pub fn recordHistory(*_, req: *const HttpMockRequest): void! {
        if (_.max_history_len > 0 && _.history.items.len >= _.max_history_len) {
            _.history.items[0].deinit(_.alloc);
            * = _.history.orderedRemove(0);
        }
        try _.history.push(try req.clone(_.alloc));
    }

    // ------------------------------------------------------------------------
    // Request Matching & Closest-Match Verification
    // ------------------------------------------------------------------------

    /// Match an incoming request against active mocks (in registration order).
    /// Increments the matched mock's call counter and returns the generated response.
    pub fn matchRequest(*_, req: *const HttpMockRequest): MockMatchResult?! {
        for (*m of _.mocks.items) {
            if (m.isExhausted()) continue;
            if (try requestMatches(_.alloc, req, &m.definition.request)) {
                m.call_counter += 1;
                const resp = try m.definition.response.toHttpMockResponse(_.alloc, req);
                return MockMatchResult {
                    mock_id: m.id,
                    response: resp,
                    delay_ms: m.definition.response.delay_ms,
                };
            }
        }
        return null;
    }

    /// Find the closest unmatched historical request for `requirements`, computing
    /// full mismatch diagnostics against that request.
    /// Mirrors `HttpMockStateManager::verify` in upstream `server/state/mod.rs`.
    pub fn findClosestMatch(
        alloc: std.mem.Allocator,
        requirements: *const RequestRequirements,
    ): ClosestMatch?! {
        if (_.history.items.len == 0) return null;

        let best_idx: usize? = null;
        let best_dist: usize = std.math.maxInt(usize);

        for (i of 0.._.history.items.len) {
            const req = &_.history.items[i];
            const dist = try getRequestDistance(alloc, req, requirements);
            if (dist == 0) continue; // skip already-matching requests
            if (dist < best_dist) {
                best_dist = dist;
                best_idx = @as(usize, @intCast(i));
            }
        }

        const idx = best_idx ?? return null;
        const req = &_.history.items[idx];
        const mismatches = try getRequestMismatches(alloc, req, requirements);
        return ClosestMatch {
            request_index: idx,
            mismatches: mismatches,
        };
    }

    /// Verify a registered mock by ID and return its closest unmatched request if any.
    pub fn verifyMock(alloc: std.mem.Allocator, id: usize): ClosestMatch?! {
        for (m of _.mocks.items) {
            if (m.id == id) {
                return try _.findClosestMatch(alloc, &m.definition.request);
            }
        }
        return error.MockNotFound;
    }

    // ------------------------------------------------------------------------
    // Forwarding & Proxy Rules (mirrors server/state/proxy.rs)
    // ------------------------------------------------------------------------

    pub fn addForwardingRule(*_, config: ForwardingRuleConfig): usize! {
        let cfg = config;
        try validateRequestRequirements(&cfg.request_requirements);
        const id = _.next_forwarding_id;
        _.next_forwarding_id += 1;
        try _.forwarding_rules.push(ActiveForwardingRule { id: id, config: cfg });
        return id;
    }

    pub fn deleteForwardingRule(*_, id: usize): bool {
        let i: usize = 0;
        while (i < _.forwarding_rules.items.len) : (i += 1) {
            if (_.forwarding_rules.items[i].id == id) {
                _.forwarding_rules.items[i].deinit(_.alloc);
                * = _.forwarding_rules.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn deleteAllForwardingRules(*_) {
        for (*r of _.forwarding_rules.items) r.deinit(_.alloc);
        _.forwarding_rules.clearRetainingCapacity();
    }

    pub fn matchForwardingRule(req: *const HttpMockRequest): (*const ActiveForwardingRule)? {
        const items = _.forwarding_rules.items;
        for (i of 0..items.len) {
            const matched = requestMatches(_.alloc, req, &items[i].config.request_requirements) catch false;
            if (matched) return &items[i];
        }
        return null;
    }

    pub fn addProxyRule(*_, config: ProxyRuleConfig): usize! {
        let cfg = config;
        try validateRequestRequirements(&cfg.request_requirements);
        const id = _.next_proxy_id;
        _.next_proxy_id += 1;
        try _.proxy_rules.push(ActiveProxyRule { id: id, config: cfg });
        return id;
    }

    pub fn deleteProxyRule(*_, id: usize): bool {
        let i: usize = 0;
        while (i < _.proxy_rules.items.len) : (i += 1) {
            if (_.proxy_rules.items[i].id == id) {
                _.proxy_rules.items[i].deinit(_.alloc);
                * = _.proxy_rules.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn deleteAllProxyRules(*_) {
        for (*r of _.proxy_rules.items) r.deinit(_.alloc);
        _.proxy_rules.clearRetainingCapacity();
    }

    pub fn matchProxyRule(req: *const HttpMockRequest): (*const ActiveProxyRule)? {
        const items = _.proxy_rules.items;
        for (i of 0..items.len) {
            const matched = requestMatches(_.alloc, req, &items[i].config.request_requirements) catch false;
            if (matched) return &items[i];
        }
        return null;
    }

    // ------------------------------------------------------------------------
    // Recording Rules (mirrors server/state/record.rs)
    // ------------------------------------------------------------------------

    pub fn addRecordingRule(*_, config: RecordingRuleConfig): usize! {
        let cfg = config;
        try validateRequestRequirements(&cfg.request_requirements);
        const id = _.next_recording_id;
        _.next_recording_id += 1;
        try _.recordings.push(ActiveRecording {
            id: id,
            config: cfg,
            mocks: ManagedVec<MockDefinition>.init(_.alloc),
        });
        return id;
    }

    pub fn deleteRecordingRule(*_, id: usize): bool {
        let i: usize = 0;
        while (i < _.recordings.items.len) : (i += 1) {
            if (_.recordings.items[i].id == id) {
                _.recordings.items[i].deinit(_.alloc);
                * = _.recordings.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn deleteAllRecordings(*_) {
        for (*r of _.recordings.items) r.deinit(_.alloc);
        _.recordings.clearRetainingCapacity();
    }

    /// Record a `(request, response, elapsed_ms)` exchange into every matching active recording.
    pub fn recordInteraction(
        *_,
        req: *const HttpMockRequest,
        resp: *const HttpMockResponse,
        elapsed_ms: u64?,
    ): void! {
        for (*rec of _.recordings.items) {
            const matched = try requestMatches(_.alloc, req, &rec.config.request_requirements);
            if (!matched) continue;
            const def = try buildRecordedMockDefinition(_.alloc, &rec.config, req, resp, elapsed_ms);
            try rec.mocks.push(def);
        }
    }

    /// Export all recorded mocks for recording `id` as multi-document YAML (`---` separated).
    pub fn exportRecordingYaml(alloc: std.mem.Allocator, id: usize): []u8! {
        for (rec of _.recordings.items) {
            if (rec.id == id) {
                return try serializeMockDefsToYaml(alloc, rec.mocks.items);
            }
        }
        return error.RecordingNotFound;
    }

    /// Read count of recorded interactions for recording `id`.
    pub fn recordingCount(id: usize): usize! {
        for (rec of _.recordings.items) {
            if (rec.id == id) return rec.mocks.items.len;
        }
        return error.RecordingNotFound;
    }

    pub fn stats(): ServerStats {
        let static_cnt: usize = 0;
        for (m of _.mocks.items) {
            if (m.is_static) static_cnt += 1;
        }
        return ServerStats {
            active_mocks: _.mocks.items.len,
            static_mocks: static_cnt,
            recorded_history_len: _.history.items.len,
            forwarding_rules: _.forwarding_rules.items.len,
            proxy_rules: _.proxy_rules.items.len,
            active_recordings: _.recordings.items.len,
        };
    }
}

// ============================================================================
// Validation & Recording Helpers
// ============================================================================

pub fn validateRequestRequirements(req: *const RequestRequirements): void! {
    if (req.port != null) {
        for (pn of req.port_not.items) {
            if (pn == req.port.?) return error.InvalidRequirement;
        }
    }
    if (req.scheme != null && req.scheme_not != null) {
        if (std.ascii.eqlIgnoreCase(req.scheme.?, req.scheme_not.?)) {
            return error.InvalidRequirement;
        }
    }
}

pub fn validateUpToNTimes(count: usize): usize! {
    if (count == 0) return error.ZeroUpToNTimes;
    return count;
}

/// Build a replayable `MockDefinition` from a recorded `(request, response)` exchange.
/// Mirrors `server/state/record.rs::build_mock_definition`.
pub fn buildRecordedMockDefinition(
    alloc: std.mem.Allocator,
    config: *const RecordingRuleConfig,
    req: *const HttpMockRequest,
    resp: *const HttpMockResponse,
    elapsed_ms: u64?,
): MockDefinition! {
    let def = MockDefinition.init();
    errdefer def.deinit(alloc);

    if (sch := req.scheme()) def.request.scheme = try unsafe { alloc.dupe(u8, sch) };
    if (h := req.host()) def.request.host = try unsafe { alloc.dupe(u8, h) };
    def.request.port = req.port();
    def.request.method = try unsafe { alloc.dupe(u8, req.methodStr()) };
    def.request.path = try unsafe { alloc.dupe(u8, req.path()) };

    // Record query params
    let qps = try req.queryParams(alloc);
    defer {
        for (*q of qps.items) q.deinit(alloc);
        qps.deinit();
    }
    for (q of qps.items) {
        try def.request.query_param.push(try q.clone(alloc));
    }

    // Record configured request headers (or all headers if filter list is empty)
    for (h of req.headers.items) {
        if (shouldRecordHeader(config.record_headers.items, h.key)) {
            try def.request.header.push(try h.clone(alloc));
        }
    }

    // Record request body if non-empty
    if (!req.body.isEmpty()) {
        def.request.body = try req.body.clone(alloc);
    }

    // Record response
    def.response.status = resp.status;
    for (h of resp.headers.items) {
        try def.response.headers.push(try h.clone(alloc));
    }
    if (!resp.body.isEmpty()) {
        def.response.body = try resp.body.clone(alloc);
    }
    if (config.record_response_delays) {
        def.response.delay_ms = elapsed_ms;
    }

    return def;
}

fn shouldRecordHeader(allow_list: []const []u8, header_name: []const u8): bool {
    if (allow_list.len == 0) return true;
    for (allowed of allow_list) {
        if (std.ascii.eqlIgnoreCase(allowed, header_name)) return true;
    }
    return false;
}

/// Serialize a slice of `MockDefinition`s to multi-document YAML (`---` separated).
pub fn serializeMockDefsToYaml(alloc: std.mem.Allocator, mocks: []const MockDefinition): []u8! {
    let out = OwnedBytes.init(alloc);
    for (i of 0..mocks.len) {
        if (i > 0) try out.appendSlice("---\n");
        let st = try StaticMockDefinition.fromMockDefinition(alloc, &mocks[i]);
        defer st.deinit(alloc);
        const doc = try st.toYaml(alloc);
        defer { unsafe { alloc.free(doc); } }
        try out.appendSlice(doc);
    }
    return try out.toOwnedSlice();
}
