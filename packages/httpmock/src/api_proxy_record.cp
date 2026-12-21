// packages/httpmock/src/api_proxy_record.cp
// High-level API handles and builders for ForwardingRule, ProxyRule, and Recording.
// Mirrors crates.io/httpmock@0.9.0 src/api/{proxy.rs, record.rs}.
const std = @import("std");
import { KeyValuePair } from "./common_types.cp";
import {
    RequestRequirements,
    ForwardingRuleConfig,
    ProxyRuleConfig,
    RecordingRuleConfig,
} from "./common_model.cp";
import { When } from "./api_spec_when.cp";
import { ServerAdapter } from "./api_adapter.cp";

// ============================================================================
// ForwardingRule & ForwardingRuleBuilder
// ============================================================================

/// Active forwarding rule handle registered on a `MockServer`.
pub struct ForwardingRule {
    id: usize,
    adapter: *ServerAdapter,

    pub fn ruleId(): usize {
        return _.id;
    }

    pub fn delete(*_): bool {
        return _.adapter.deleteForwardingRule(_.id);
    }
}

/// Fluent builder for `ForwardingRuleConfig`.
pub struct ForwardingRuleBuilder {
    alloc: std.mem.Allocator,
    config: ForwardingRuleConfig,

    pub static fn init(alloc: std.mem.Allocator, target_base_url: []const u8): ForwardingRuleBuilder! {
        return ForwardingRuleBuilder {
            alloc: alloc,
            config: try ForwardingRuleConfig.init(alloc, target_base_url),
        };
    }

    pub fn deinit(*_) {
        _.config.deinit(_.alloc);
    }

    /// Add a request filter requirement built via `When`.
    pub fn filter(*_, req: RequestRequirements): *ForwardingRuleBuilder {
        _.config.request_requirements.deinit(_.alloc);
        _.config.request_requirements = req;
        return _;
    }

    /// Inject an additional HTTP header onto forwarded requests.
    pub fn addRequestHeader(*_, name: []const u8, value: []const u8): (*ForwardingRuleBuilder)! {
        try _.config.request_header.append(_.alloc, try KeyValuePair.init(_.alloc, name, value));
        return _;
    }

    /// Consume the builder and return the owned `ForwardingRuleConfig`.
    pub fn build(*_): ForwardingRuleConfig {
        const out = _.config;
        _.config = ForwardingRuleConfig {};
        return out;
    }
}

// ============================================================================
// ProxyRule & ProxyRuleBuilder
// ============================================================================

/// Active proxy rule handle registered on a `MockServer`.
pub struct ProxyRule {
    id: usize,
    adapter: *ServerAdapter,

    pub fn ruleId(): usize {
        return _.id;
    }

    pub fn delete(*_): bool {
        return _.adapter.deleteProxyRule(_.id);
    }
}

/// Fluent builder for `ProxyRuleConfig`.
pub struct ProxyRuleBuilder {
    alloc: std.mem.Allocator,
    config: ProxyRuleConfig,

    pub static fn init(alloc: std.mem.Allocator): ProxyRuleBuilder {
        return ProxyRuleBuilder {
            alloc: alloc,
            config: ProxyRuleConfig.init(),
        };
    }

    pub fn deinit(*_) {
        _.config.deinit(_.alloc);
    }

    /// Add a request filter requirement built via `When`.
    pub fn filter(*_, req: RequestRequirements): *ProxyRuleBuilder {
        _.config.request_requirements.deinit(_.alloc);
        _.config.request_requirements = req;
        return _;
    }

    /// Inject an additional HTTP header onto proxied requests.
    pub fn addRequestHeader(*_, name: []const u8, value: []const u8): (*ProxyRuleBuilder)! {
        try _.config.request_header.append(_.alloc, try KeyValuePair.init(_.alloc, name, value));
        return _;
    }

    /// Consume the builder and return the owned `ProxyRuleConfig`.
    pub fn build(*_): ProxyRuleConfig {
        const out = _.config;
        _.config = ProxyRuleConfig.init();
        return out;
    }
}

// ============================================================================
// Recording & RecordingRuleBuilder
// ============================================================================

/// Active traffic recording handle registered on a `MockServer`.
pub struct Recording {
    id: usize,
    adapter: *ServerAdapter,

    pub fn recordingId(): usize {
        return _.id;
    }

    /// Export all recorded request/response exchanges as multi-document YAML.
    pub fn toYamlString(alloc: std.mem.Allocator): []u8! {
        return try _.adapter.exportRecordingYaml(alloc, _.id);
    }

    /// Delete this recording session from the server.
    pub fn delete(*_): bool {
        return _.adapter.deleteRecordingRule(_.id);
    }
}

/// Fluent builder for `RecordingRuleConfig`.
pub struct RecordingRuleBuilder {
    alloc: std.mem.Allocator,
    config: RecordingRuleConfig,

    pub static fn init(alloc: std.mem.Allocator): RecordingRuleBuilder {
        return RecordingRuleBuilder {
            alloc: alloc,
            config: RecordingRuleConfig.init(),
        };
    }

    pub fn deinit(*_) {
        _.config.deinit(_.alloc);
    }

    /// Filter which requests should be captured by this recording.
    pub fn filter(*_, req: RequestRequirements): *RecordingRuleBuilder {
        _.config.request_requirements.deinit(_.alloc);
        _.config.request_requirements = req;
        return _;
    }

    /// Specify a request header name to include in recorded mock definitions.
    pub fn recordRequestHeader(*_, header_name: []const u8): (*RecordingRuleBuilder)! {
        try _.config.record_headers.append(_.alloc, try unsafe { _.alloc.dupe(u8, header_name) });
        return _;
    }

    /// Capture observed response delays in recorded mock definitions.
    pub fn recordResponseDelays(*_, enabled: bool): *RecordingRuleBuilder {
        _.config.record_response_delays = enabled;
        return _;
    }

    /// Consume the builder and return the owned `RecordingRuleConfig`.
    pub fn build(*_): RecordingRuleConfig {
        const out = _.config;
        _.config = RecordingRuleConfig.init();
        return out;
    }
}
