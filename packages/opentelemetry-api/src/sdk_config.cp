// OpenTelemetry Environment & SDK Configuration Parser (OTEL_* standard environment variables).
// Parses OTEL_SERVICE_NAME, OTEL_RESOURCE_ATTRIBUTES, OTEL_TRACES_SAMPLER, OTEL_PROPAGATORS,
// OTEL_EXPORTER_OTLP_ENDPOINT, OTEL_BSP_*, and OTEL_SPAN_* configuration.

import { KeyValue } from "./common.cp";
import { Resource, ATTR_SERVICE_NAME } from "./semconv.cp";
import { SpanLimits } from "./trace_api.cp";
import { Sampler, BatchSpanProcessorConfig } from "./trace_sampling.cp";

/// OTLP transport protocol selection (`OTEL_EXPORTER_OTLP_PROTOCOL`).
pub enum OtlpProtocol {
    Grpc,
    HttpProtobuf,
    HttpJson,

    pub static fn parse(raw: string): OtlpProtocol {
        let s = std.mem.trim(u8, raw, " \t");
        if (std.ascii.eqlIgnoreCase(s, "grpc")) { return OtlpProtocol.Grpc; }
        if (std.ascii.eqlIgnoreCase(s, "http/json")) { return OtlpProtocol.HttpJson; }
        return OtlpProtocol.HttpProtobuf;
    }

    pub fn name(): string {
        match (_) {
            .Grpc => return "grpc",
            .HttpProtobuf => return "http/protobuf",
            .HttpJson => return "http/json",
        }
    }
}

/// Compression algorithm for OTLP exporters (`OTEL_EXPORTER_OTLP_COMPRESSION`).
pub enum OtlpCompression {
    None,
    Gzip,

    pub static fn parse(raw: string): OtlpCompression {
        if (std.ascii.eqlIgnoreCase(std.mem.trim(u8, raw, " \t"), "gzip")) {
            return OtlpCompression.Gzip;
        }
        return OtlpCompression.None;
    }
}

/// Complete OpenTelemetry SDK configuration parsed from key-value env pairs.
pub struct OtelSdkConfig {
    pub service_name: string,
    pub otlp_endpoint: string,
    pub otlp_protocol: OtlpProtocol,
    pub otlp_compression: OtlpCompression,
    pub otlp_timeout_ms: u64,
    pub sdk_disabled: bool,
    pub sampler: Sampler,
    pub span_limits: SpanLimits,
    pub bsp_config: BatchSpanProcessorConfig,
    pub enable_tracecontext: bool,
    pub enable_baggage: bool,
    pub enable_b3: bool,
    pub enable_jaeger: bool,

    pub static fn default(): OtelSdkConfig {
        return OtelSdkConfig {
            service_name: "unknown_service",
            otlp_endpoint: "http://localhost:4318",
            otlp_protocol: OtlpProtocol.HttpProtobuf,
            otlp_compression: OtlpCompression.None,
            otlp_timeout_ms: 10000,
            sdk_disabled: false,
            sampler: Sampler.parentBased(1.0),
            span_limits: SpanLimits.default(),
            bsp_config: BatchSpanProcessorConfig.default(),
            enable_tracecontext: true,
            enable_baggage: true,
            enable_b3: false,
            enable_jaeger: false,
        };
    }

    /// Apply a single `(env_key, env_value)` pair following OpenTelemetry Environment Variable Specification.
    pub fn applyEnvVar(*_, key: string, value: string) {
        let val = std.mem.trim(u8, value, " \t");
        if (std.mem.eql(u8, key, "OTEL_SERVICE_NAME") && val.len > 0) {
            _.service_name = val;
        } else if (std.mem.eql(u8, key, "OTEL_EXPORTER_OTLP_ENDPOINT") && val.len > 0) {
            _.otlp_endpoint = val;
        } else if (std.mem.eql(u8, key, "OTEL_EXPORTER_OTLP_PROTOCOL")) {
            _.otlp_protocol = OtlpProtocol.parse(val);
        } else if (std.mem.eql(u8, key, "OTEL_EXPORTER_OTLP_COMPRESSION")) {
            _.otlp_compression = OtlpCompression.parse(val);
        } else if (std.mem.eql(u8, key, "OTEL_SDK_DISABLED")) {
            _.sdk_disabled = std.ascii.eqlIgnoreCase(val, "true");
        } else if (std.mem.eql(u8, key, "OTEL_EXPORTER_OTLP_TIMEOUT")) {
            let parsed = std.fmt.parseInt(u64, val, 10) catch _.otlp_timeout_ms;
            _.otlp_timeout_ms = parsed;
        } else if (std.mem.eql(u8, key, "OTEL_TRACES_SAMPLER")) {
            if (std.mem.eql(u8, val, "always_on")) {
                _.sampler = Sampler.alwaysOn();
            } else if (std.mem.eql(u8, val, "always_off")) {
                _.sampler = Sampler.alwaysOff();
            } else if (std.mem.eql(u8, val, "traceidratio")) {
                _.sampler = Sampler.traceIdRatioBased(1.0);
            } else if (std.mem.eql(u8, val, "parentbased_always_on")) {
                _.sampler = Sampler.parentBased(1.0);
            } else if (std.mem.eql(u8, val, "parentbased_always_off")) {
                _.sampler = Sampler.parentBased(0.0);
            }
        } else if (std.mem.eql(u8, key, "OTEL_TRACES_SAMPLER_ARG")) {
            let ratio = std.fmt.parseFloat(f64, val) catch 1.0;
            _.sampler = Sampler.traceIdRatioBased(ratio);
        } else if (std.mem.eql(u8, key, "OTEL_BSP_MAX_QUEUE_SIZE")) {
            let v = std.fmt.parseInt(usize, val, 10) catch _.bsp_config.max_queue_size;
            _.bsp_config.max_queue_size = v;
        } else if (std.mem.eql(u8, key, "OTEL_BSP_MAX_EXPORT_BATCH_SIZE")) {
            let v = std.fmt.parseInt(usize, val, 10) catch _.bsp_config.max_export_batch_size;
            _.bsp_config.max_export_batch_size = v;
        } else if (std.mem.eql(u8, key, "OTEL_BSP_SCHEDULE_DELAY")) {
            let v = std.fmt.parseInt(u64, val, 10) catch _.bsp_config.scheduled_delay_ms;
            _.bsp_config.scheduled_delay_ms = v;
        } else if (std.mem.eql(u8, key, "OTEL_SPAN_ATTRIBUTE_COUNT_LIMIT")) {
            let v = std.fmt.parseInt(usize, val, 10) catch _.span_limits.max_attributes_per_span;
            _.span_limits.max_attributes_per_span = v;
        } else if (std.mem.eql(u8, key, "OTEL_SPAN_EVENT_COUNT_LIMIT")) {
            let v = std.fmt.parseInt(usize, val, 10) catch _.span_limits.max_events_per_span;
            _.span_limits.max_events_per_span = v;
        } else if (std.mem.eql(u8, key, "OTEL_SPAN_LINK_COUNT_LIMIT")) {
            let v = std.fmt.parseInt(usize, val, 10) catch _.span_limits.max_links_per_span;
            _.span_limits.max_links_per_span = v;
        } else if (std.mem.eql(u8, key, "OTEL_PROPAGATORS")) {
            _.enable_tracecontext = false;
            _.enable_baggage = false;
            _.enable_b3 = false;
            _.enable_jaeger = false;
            let it = std.mem.splitScalar(u8, val, ',');
            while (item := it.next()) {
                let p = std.mem.trim(u8, item, " \t");
                if (std.mem.eql(u8, p, "tracecontext")) { _.enable_tracecontext = true; }
                if (std.mem.eql(u8, p, "baggage")) { _.enable_baggage = true; }
                if (std.mem.eql(u8, p, "b3") || std.mem.eql(u8, p, "b3multi")) { _.enable_b3 = true; }
                if (std.mem.eql(u8, p, "jaeger")) { _.enable_jaeger = true; }
            }
        }
    }

    /// Build a `Resource` from `OTEL_RESOURCE_ATTRIBUTES` string (`k1=v1,k2=v2`) plus `service_name`.
    pub fn buildResource(allocator: std.mem.Allocator, raw_attrs: string): !Resource {
        let res = Resource.empty();
        errdefer res.deinit(allocator);
        try res.setAttribute(allocator, KeyValue.str(ATTR_SERVICE_NAME, _.service_name));
        let it = std.mem.splitScalar(u8, raw_attrs, ',');
        while (pair := it.next()) {
            let trimmed = std.mem.trim(u8, pair, " \t");
            if (trimmed.len == 0) { continue; }
            if (eq_pos := std.mem.indexOfScalar(u8, trimmed, '=')) {
                let k = std.mem.trim(u8, trimmed[0..eq_pos], " \t");
                let v = std.mem.trim(u8, trimmed[eq_pos + 1 ..], " \t");
                if (k.len > 0) {
                    try res.setAttribute(allocator, KeyValue.str(k, v));
                }
            }
        }
        return res;
    }
}
