// packages/httpmock/src/server_scenario.cp
// Stateful mock scenarios (ordered response sequences, state transitions),
// fault-injection profiles, and MockServerPool for parallel test isolation.
// Complements crates.io/httpmock@0.9.0 src/common/pool.rs & server orchestration.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    HttpMockRequest,
    HttpMockResponse,
    HttpMockBytes,
    KeyValuePair,
    MockServerHttpResponse,
} from "./common_types.cp";
import { RequestRequirements } from "./common_model.cp";
import { requestMatches } from "./server_matchers.cp";
import { MockServer } from "./api_server.cp";
import { MockServerConfig } from "./server_builder_tls.cp";

// ============================================================================
// Stateful Scenario Engine (Ordered State-Machine Mock Transitions)
// ============================================================================

/// A single transition rule inside a `MockScenario`.
pub struct ScenarioStep {
    required_state: []u8,
    next_state: ([]u8)? = null,
    requirements: RequestRequirements,
    response: MockServerHttpResponse,
    hit_count: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.required_state.len > 0) unsafe { alloc.free(_.required_state); }
        if (ns := _.next_state) unsafe { alloc.free(ns); }
        _.requirements.deinit(alloc);
        _.response.deinit(alloc);
        _.required_state = "";
        _.next_state = null;
    }
}

/// Finite-state mock scenario allowing multi-step workflows (e.g. "initial" -> "authenticated" -> "done").
pub struct MockScenario {
    alloc: std.mem.Allocator,
    name: []u8,
    current_state: []u8,
    initial_state: []u8,
    steps: ManagedVec<ScenarioStep> = ManagedVec<ScenarioStep>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, initial_state: []const u8): MockScenario! {
        const nc = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(nc); } }
        const cur = try unsafe { alloc.dupe(u8, initial_state) };
        errdefer { unsafe { alloc.free(cur); } }
        const init_s = try unsafe { alloc.dupe(u8, initial_state) };
        return MockScenario {
            alloc: alloc,
            name: nc,
            current_state: cur,
            initial_state: init_s,
            steps: ManagedVec<ScenarioStep>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.name.len > 0) unsafe { _.alloc.free(_.name); }
        if (_.current_state.len > 0) unsafe { _.alloc.free(_.current_state); }
        if (_.initial_state.len > 0) unsafe { _.alloc.free(_.initial_state); }
        for (*s of _.steps.items) s.deinit(_.alloc);
        _.steps.deinit();
        _.name = "";
        _.current_state = "";
        _.initial_state = "";
    }

    pub fn stateName(): []const u8 {
        return _.current_state;
    }

    pub fn reset(*_): void! {
        const copy = try unsafe { _.alloc.dupe(u8, _.initial_state) };
        if (_.current_state.len > 0) unsafe { _.alloc.free(_.current_state); }
        _.current_state = copy;
        for (*s of _.steps.items) s.hit_count = 0;
    }

    /// Add a state-gated mock step that optionally transitions to `next_state`.
    pub fn addStep(
        *_,
        required_state: []const u8,
        next_state: ([]const u8)?,
        requirements: RequestRequirements,
        response: MockServerHttpResponse,
    ): void! {
        const rs = try unsafe { _.alloc.dupe(u8, required_state) };
        errdefer { unsafe { _.alloc.free(rs); } }
        const ns: ([]u8)? = if (n := next_state) try unsafe { _.alloc.dupe(u8, n) } else null;
        errdefer if (n := ns) unsafe { _.alloc.free(n); }
        try _.steps.push(ScenarioStep {
            required_state: rs,
            next_state: ns,
            requirements: requirements,
            response: response,
            hit_count: 0,
        });
    }

    /// Attempt to handle `req` in the scenario's current state, advancing state if matched.
    pub fn handleRequest(*_, req: *const HttpMockRequest): HttpMockResponse?! {
        for (*step of _.steps.items) {
            if (!std.mem.eql(u8, step.required_state, _.current_state)) continue;
            if (try requestMatches(_.alloc, req, &step.requirements)) {
                step.hit_count += 1;
                const resp = try step.response.toHttpMockResponse(_.alloc, req);
                if (ns := step.next_state) {
                    const copy = try unsafe { _.alloc.dupe(u8, ns) };
                    if (_.current_state.len > 0) unsafe { _.alloc.free(_.current_state); }
                    _.current_state = copy;
                }
                return resp;
            }
        }
        return null;
    }

    pub fn totalHits(): usize {
        let sum: usize = 0;
        for (s of _.steps.items) sum += s.hit_count;
        return sum;
    }
}

// ============================================================================
// Fault Injection & Resilience Simulation
// ============================================================================

pub enum FaultKind: u8 {
    None,
    DelayOnly,
    ServiceUnavailable503,
    GatewayTimeout504,
    TooManyRequests429,
    TruncatedBody,
    CorruptJson,
}

/// Deterministic fault injection policy for testing client retry/backoff logic.
pub struct FaultInjector {
    kind: FaultKind = FaultKind.None,
    every_n_requests: usize = 1,
    delay_ms: u64 = 0,
    counter: usize = 0,

    pub static fn init(kind: FaultKind, every_n: usize, delay_ms: u64): FaultInjector {
        return FaultInjector {
            kind: kind,
            every_n_requests: if (every_n == 0) 1 else every_n,
            delay_ms: delay_ms,
            counter: 0,
        };
    }

    pub fn reset(*_) {
        _.counter = 0;
    }

    /// Evaluate the next request slot; returns a synthetic fault `HttpMockResponse` when triggered,
    /// or `null` if the request should proceed normally.
    pub fn maybeInject(*_, alloc: std.mem.Allocator): HttpMockResponse?! {
        _.counter += 1;
        if (_.kind == FaultKind.None || _.kind == FaultKind.DelayOnly) return null;
        if ((_.counter % _.every_n_requests) != 0) return null;

        switch (_.kind) {
            FaultKind.ServiceUnavailable503 => {
                return try makeFaultResp(alloc, 503, "application/json", "{\"error\":\"service_unavailable\"}");
            },
            FaultKind.GatewayTimeout504 => {
                return try makeFaultResp(alloc, 504, "application/json", "{\"error\":\"gateway_timeout\"}");
            },
            FaultKind.TooManyRequests429 => {
                let r = try makeFaultResp(alloc, 429, "application/json", "{\"error\":\"too_many_requests\"}");
                errdefer r.deinit(alloc);
                try r.headers.push(try KeyValuePair.init(alloc, "retry-after", "1"));
                return r;
            },
            FaultKind.TruncatedBody => {
                return try makeFaultResp(alloc, 200, "text/plain", "partial");
            },
            FaultKind.CorruptJson => {
                return try makeFaultResp(alloc, 200, "application/json", "{\"broken\":");
            },
            else => return null,
        }
    }
}

fn makeFaultResp(
    alloc: std.mem.Allocator,
    status: u16,
    content_type: []const u8,
    body: []const u8,
): HttpMockResponse! {
    let r = HttpMockResponse { status: status, headers: ManagedVec<KeyValuePair>.init(alloc), body: HttpMockBytes.empty() };
    errdefer r.deinit(alloc);
    try r.headers.push(try KeyValuePair.init(alloc, "content-type", content_type));
    r.body = try HttpMockBytes.fromSlice(alloc, body);
    return r;
}

// ============================================================================
// MockServerPool (Reusable Parallel Test Server Pool)
// ============================================================================

/// Pool of reusable `MockServer` instances mirroring `httpmock`'s global server pool.
/// Returning a server resets its dynamic mocks & history so tests remain isolated.
pub struct MockServerPool {
    alloc: std.mem.Allocator,
    idle: ManagedVec<MockServer> = ManagedVec<MockServer>.init(std.heap.page_allocator),
    next_port: u16 = 18080,
    max_idle: usize = 8,

    pub static fn init(alloc: std.mem.Allocator, base_port: u16, max_idle: usize): MockServerPool {
        return MockServerPool {
            alloc: alloc,
            idle: ManagedVec<MockServer>.init(alloc),
            next_port: if (base_port == 0) 18080 else base_port,
            max_idle: if (max_idle == 0) 1 else max_idle,
        };
    }

    pub fn deinit(*_) {
        for (*s of _.idle.items) s.deinit();
        _.idle.deinit();
    }

    /// Checkout a clean `MockServer` from the pool (or create a fresh one on a new port).
    pub fn checkout(*_): MockServer! {
        if (srv_val := _.idle.pop()) {
            let srv = srv_val;
            srv.reset();
            return srv;
        }
        let cfg = try MockServerConfig.initDefault(_.alloc);
        cfg.port = _.next_port;
        _.next_port +%= 1;
        return try MockServer.startWithConfig(_.alloc, cfg);
    }

    /// Return a `MockServer` to the pool (resets state; drops if pool is at capacity).
    pub fn checkin(*_, server: MockServer): void! {
        try _.idle.push(server);
        const last_idx = _.idle.items.len - 1;
        _.idle.items[last_idx].reset();
        if (_.idle.items.len > _.max_idle) {
            if (extra := _.idle.pop()) {
                let extra_srv = extra;
                extra_srv.deinit();
            }
        }
    }

    pub fn idleCount(): usize {
        return _.idle.items.len;
    }
}
