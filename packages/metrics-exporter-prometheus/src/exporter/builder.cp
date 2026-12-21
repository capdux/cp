// packages/metrics-exporter-prometheus/src/exporter/builder.cp
// Fluent `PrometheusBuilder` for configuring and constructing `PrometheusRecorder`,
// `HttpExporterHandler`, and `PushGatewayConfig`.
const std = @import("std");
import { Matcher, MetricKindMask, OwnedLabel } from "../common.cp";
import { NativeHistogramConfig } from "../native_histogram.cp";
import { DistributionBuilder, BucketOverride, NativeHistogramOverride } from "../distribution.cp";
import { PrometheusRecorder } from "../recorder.cp";
import { HttpExporterHandler, IpCidr } from "./http_listener.cp";
import { PushGatewayConfig, parsePushEndpoint } from "./push_gateway.cp";

pub const ExporterMode = enum {
    unconfigured,
    http_listener,
    push_gateway,
};

/// Fluent builder mirroring upstream `metrics_exporter_prometheus::PrometheusBuilder`.
pub struct PrometheusBuilder {
    alloc: std.mem.Allocator,
    mode: ExporterMode = .http_listener,
    listen_host: []u8,
    listen_port: u16 = 9000,
    allowed_addresses: std.ArrayList(IpCidr),
    push_config: PushGatewayConfig? = null,
    quantiles: ([]f64)? = null,
    global_buckets: ([]f64)? = null,
    bucket_duration_ns: u64? = null,
    bucket_count: u32? = null,
    bucket_overrides: std.ArrayList(BucketOverride),
    native_histogram_overrides: std.ArrayList(NativeHistogramOverride),
    idle_timeout_ns: u64? = null,
    recency_mask: MetricKindMask = MetricKindMask.NONE,
    upkeep_timeout_ns: u64 = 5_000_000_000,
    global_labels: std.ArrayList(OwnedLabel),
    enable_recommended_naming: bool = false,
    enable_unit_suffix_flag: bool = false,

    pub static fn new(alloc: std.mem.Allocator): !PrometheusBuilder {
        return PrometheusBuilder{
            .alloc = alloc,
            .listen_host = unsafe { alloc.dupe(u8, "0.0.0.0") }?,
            .allowed_addresses = .empty,
            .bucket_overrides = .empty,
            .native_histogram_overrides = .empty,
            .global_labels = .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.listen_host); }
        _.allowed_addresses.deinit(_.alloc);
        if (_.push_config != null) {
            _.push_config.?.deinit();
        }
        if (q := _.quantiles) unsafe { _.alloc.free(q); }
        if (b := _.global_buckets) unsafe { _.alloc.free(b); }
        for (*bo of _.bucket_overrides.items) bo.deinit(_.alloc);
        _.bucket_overrides.deinit(_.alloc);
        for (*no of _.native_histogram_overrides.items) no.deinit(_.alloc);
        _.native_histogram_overrides.deinit(_.alloc);
        for (*gl of _.global_labels.items) gl.deinit(_.alloc);
        _.global_labels.deinit(_.alloc);
    }

    /// Configure the HTTP scrape listener host and port (default `0.0.0.0:9000`).
    pub fn withHttpListener(*_, host: []const u8, port: u16): !*PrometheusBuilder {
        const dup = unsafe { _.alloc.dupe(u8, host) }?;
        unsafe { _.alloc.free(_.listen_host); }
        _.listen_host = dup;
        _.listen_port = port;
        _.mode = .http_listener;
        return _;
    }

    /// Add an allowed IPv4 address or CIDR range to the HTTP listener allowlist.
    pub fn addAllowedAddress(*_, cidr_str: []const u8): !*PrometheusBuilder {
        const cidr = IpCidr.parse(cidr_str)?;
        _.allowed_addresses.append(_.alloc, cidr)?;
        return _;
    }

    /// Configure Push Gateway mode with endpoint, interval (ms), optional basic auth, and PUT/POST mode.
    pub fn withPushGateway(
        *_,
        endpoint: []const u8,
        interval_ms: u64,
        username: ([]const u8)?,
        password: ([]const u8)?,
        use_http_post: bool,
    ): !*PrometheusBuilder {
        const cfg = PushGatewayConfig.init(_.alloc, endpoint, interval_ms, username, password, use_http_post)?;
        if (_.push_config != null) {
            _.push_config.?.deinit();
        }
        _.push_config = cfg;
        _.mode = .push_gateway;
        return _;
    }

    /// Set custom summary quantiles (must be non-empty).
    pub fn setQuantiles(*_, quantiles: []const f64): !*PrometheusBuilder {
        if (quantiles.len == 0) return error.EmptyBucketsOrQuantiles;
        const dup = unsafe { _.alloc.dupe(f64, quantiles) }?;
        if (old := _.quantiles) unsafe { _.alloc.free(old); }
        _.quantiles = dup;
        return _;
    }

    /// Set global fixed histogram buckets (switches default distributions from Summary to Histogram).
    pub fn setBuckets(*_, buckets: []const f64): !*PrometheusBuilder {
        if (buckets.len == 0) return error.EmptyBucketsOrQuantiles;
        const dup = unsafe { _.alloc.dupe(f64, buckets) }?;
        if (old := _.global_buckets) unsafe { _.alloc.free(old); }
        _.global_buckets = dup;
        return _;
    }

    /// Override histogram buckets for metric names matching `matcher`.
    pub fn setBucketsForMetric(*_, matcher: Matcher, buckets: []const f64): !*PrometheusBuilder {
        if (buckets.len == 0) {
            let m = matcher;
            m.deinit(_.alloc);
            return error.EmptyBucketsOrQuantiles;
        }
        const san = matcher.sanitized(_.alloc)?;
        errdefer {
            let s = san;
            s.deinit(_.alloc);
        }
        let m_in = matcher;
        m_in.deinit(_.alloc);
        const b = unsafe { _.alloc.dupe(f64, buckets) }?;
        _.bucket_overrides.append(_.alloc, BucketOverride{ .matcher = san, .buckets = b })?;
        return _;
    }

    /// Override matching metrics to use Prometheus Native Histograms with `config`.
    pub fn setNativeHistogramForMetric(*_, matcher: Matcher, config: NativeHistogramConfig): !*PrometheusBuilder {
        const san = matcher.sanitized(_.alloc)?;
        let m_in = matcher;
        m_in.deinit(_.alloc);
        _.native_histogram_overrides.append(_.alloc, NativeHistogramOverride{
            .matcher = san,
            .config = config,
        })?;
        return _;
    }

    pub fn setBucketDurationNs(*_, duration_ns: u64): !*PrometheusBuilder {
        if (duration_ns == 0) return error.ZeroBucketDuration;
        _.bucket_duration_ns = duration_ns;
        return _;
    }

    pub fn setBucketCount(*_, count: u32): !*PrometheusBuilder {
        if (count == 0) return error.ZeroBucketDuration;
        _.bucket_count = count;
        return _;
    }

    pub fn idleTimeout(*_, mask: MetricKindMask, timeout_ns: u64?): *PrometheusBuilder {
        _.recency_mask = mask;
        _.idle_timeout_ns = timeout_ns;
        return _;
    }

    pub fn upkeepTimeoutNs(*_, timeout_ns: u64): *PrometheusBuilder {
        _.upkeep_timeout_ns = timeout_ns;
        return _;
    }

    pub fn addGlobalLabel(*_, key: []const u8, value: []const u8): !*PrometheusBuilder {
        _.global_labels.append(_.alloc, OwnedLabel.init(_.alloc, key, value)?)?;
        return _;
    }

    /// Enable Prometheus recommended naming (`_total` counter suffix + unit suffixes).
    pub fn withRecommendedNaming(*_, enabled: bool): *PrometheusBuilder {
        _.enable_recommended_naming = enabled;
        return _;
    }

    pub fn enableUnitSuffix(*_, enabled: bool): *PrometheusBuilder {
        _.enable_unit_suffix_flag = enabled;
        return _;
    }

    /// Build a standalone `PrometheusRecorder` configured from this builder.
    pub fn buildRecorder(alloc: std.mem.Allocator): !PrometheusRecorder {
        let rec = PrometheusRecorder.init(alloc)?;
        errdefer rec.deinit();

        rec.enable_unit_suffix = _.enable_unit_suffix_flag or _.enable_recommended_naming;
        rec.counter_suffix = if (_.enable_recommended_naming) "total" else null;
        rec.registry.idle_timeout_ns = _.idle_timeout_ns;
        rec.registry.recency_mask = _.recency_mask;

        if (qs := _.quantiles) {
            rec.dist_builder.setQuantiles(qs)?;
        }
        if (gb := _.global_buckets) {
            rec.dist_builder.setGlobalBuckets(gb)?;
        }
        if (bd := _.bucket_duration_ns) {
            rec.dist_builder.setBucketDurationNs(bd)?;
        }
        if (bc := _.bucket_count) {
            rec.dist_builder.setBucketCount(bc)?;
        }
        for (bo of _.bucket_overrides.items) {
            const m = bo.matcher.clone(alloc)?;
            rec.dist_builder.addBucketOverride(m, bo.buckets)?;
        }
        for (no of _.native_histogram_overrides.items) {
            const m = no.matcher.clone(alloc)?;
            rec.dist_builder.addNativeHistogramOverride(m, no.config)?;
        }
        for (gl of _.global_labels.items) {
            rec.addGlobalLabel(gl.key, gl.value)?;
        }
        return rec;
    }

    /// Build an `HttpExporterHandler` matching this builder's listen host/port and CIDR allowlist.
    pub fn buildHttpHandler(alloc: std.mem.Allocator): !HttpExporterHandler {
        if (_.mode != .http_listener) return error.MissingExporterConfiguration;
        let handler = HttpExporterHandler.init(alloc, _.listen_host, _.listen_port)?;
        errdefer handler.deinit();
        for (cidr of _.allowed_addresses.items) {
            handler.allowed_addresses.append(alloc, cidr)?;
        }
        return handler;
    }

    /// Build an HTTP/1.1 push request using this builder's Push Gateway configuration.
    pub fn buildPushRequest(alloc: std.mem.Allocator, recorder: *PrometheusRecorder): ![]u8 {
        if (_.mode != .push_gateway or _.push_config == null) {
            return error.MissingExporterConfiguration;
        }
        return _.push_config.?.buildPushRequest(alloc, recorder);
    }
}
