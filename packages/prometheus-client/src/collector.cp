// Custom Collector interface, built-in Process/BuildInfo collectors, and HTTP Accept negotiator.
// Mirrors `src/collector.rs` and exposition format negotiation in Prometheus HTTP endpoints.

const std = @import("std");
import { readFile } from "cap:sys";
import { DescriptorEncoder } from "./encoding.cp";
import { encodeOpenMetricsProtobuf, encodePrometheusProtobuf } from "./protobuf_encoder.cp";
import { Registry } from "./registry.cp";
import { encodeOpenMetricsText, encodePrometheusText } from "./text_encoder.cp";
import {
    LabelPair,
    MetricType,
    OPENMETRICS_PROTOBUF_CONTENT_TYPE,
    OPENMETRICS_TEXT_CONTENT_TYPE,
    PROMETHEUS_PROTOBUF_CONTENT_TYPE,
    PROMETHEUS_TEXT_CONTENT_TYPE,
    PrometheusError,
    Unit,
} from "./types.cp";

/// Callback signature for a dynamic custom `Collector`.
pub type CollectFn = *const fn (*anyopaque, *DescriptorEncoder) PrometheusError!void;

/// A custom dynamic metric collector (mirrors `collector::Collector` trait).
pub struct Collector {
    pub ctx: *anyopaque,
    pub collect_fn: CollectFn,

    pub static fn init(ctx: *anyopaque, collect_fn: CollectFn): Collector {
        return Collector { ctx: ctx, collect_fn: collect_fn };
    }

    pub fn collect(encoder: *DescriptorEncoder): void ! PrometheusError {
        try _.collect_fn(_.ctx, encoder);
    }
}

/// Snapshot of Linux `/proc/self/statm` & `/proc/self/status` process metrics.
pub struct ProcessMetricsSnapshot {
    pub virtual_memory_bytes: u64,
    pub resident_memory_bytes: u64,
    pub open_fds: u64,
    pub threads: u64,

    /// Read current process memory & thread metrics from `/proc/self/statm` (Linux).
    pub static fn readCurrent(alloc: std.mem.Allocator): ProcessMetricsSnapshot {
        let snap = ProcessMetricsSnapshot {
            virtual_memory_bytes: 0,
            resident_memory_bytes: 0,
            open_fds: 0,
            threads: 1,
        };

        if (statm := readFile(alloc, "/proc/self/statm") catch null) {
            defer { unsafe { alloc.free(statm); } }
            let it = std.mem.tokenizeAny(u8, statm, " \t\r\n");
            if (vsize_str := it.next()) {
                const pages = std.fmt.parseInt(u64, vsize_str, 10) catch 0;
                snap.virtual_memory_bytes = pages * 4096;
            }
            if (rss_str := it.next()) {
                const pages = std.fmt.parseInt(u64, rss_str, 10) catch 0;
                snap.resident_memory_bytes = pages * 4096;
            }
        }

        const io = std.Io.Threaded.global_single_threaded.io();
        if (fd_dir_val := std.Io.Dir.openDir(.cwd(), io, "/proc/self/fd", .{ .iterate = true }) catch null) {
            let fd_dir = fd_dir_val;
            defer fd_dir.close(io);
            let it = fd_dir.iterate();
            let count: u64 = 0;
            while (fd_entry := it.next(io) catch null) {
                * = fd_entry;
                count += 1;
            }
            snap.open_fds = count;
        }

        return snap;
    }

    /// Encode this process snapshot directly into a `DescriptorEncoder`.
    pub fn encode(encoder: *DescriptorEncoder): void ! PrometheusError {
        const empty_labels: [0]LabelPair = [];

        let vm_enc = try encoder.*.encodeDescriptor(
            "process_virtual_memory_bytes",
            "Virtual memory size in bytes.",
            Unit { .bytes = {} },
            .Gauge,
            &empty_labels,
        );
        try vm_enc.encodeGaugeI64(&empty_labels, @intCast(_.virtual_memory_bytes));

        let rss_enc = try encoder.*.encodeDescriptor(
            "process_resident_memory_bytes",
            "Resident memory size in bytes.",
            Unit { .bytes = {} },
            .Gauge,
            &empty_labels,
        );
        try rss_enc.encodeGaugeI64(&empty_labels, @intCast(_.resident_memory_bytes));

        let fd_enc = try encoder.*.encodeDescriptor(
            "process_open_fds",
            "Number of open file descriptors.",
            null,
            .Gauge,
            &empty_labels,
        );
        try fd_enc.encodeGaugeI64(&empty_labels, @intCast(_.open_fds));
    }
}

/// Application build metadata collector emitting `<prefix>_build_info`.
pub struct BuildInfo {
    pub version: []const u8,
    pub revision: []const u8,
    pub branch: []const u8,
    pub compiler: []const u8,

    pub static fn init(
        version: []const u8,
        revision: []const u8,
        branch: []const u8,
        compiler: []const u8,
    ): BuildInfo {
        return BuildInfo {
            version: version,
            revision: revision,
            branch: branch,
            compiler: compiler,
        };
    }

    /// Encode this `BuildInfo` as an OpenMetrics `Info` family into `encoder`.
    pub fn encode(encoder: *DescriptorEncoder, metric_name: []const u8): void ! PrometheusError {
        const empty_const: [0]LabelPair = [];
        const labels: [4]LabelPair = [
            LabelPair.init("version", _.version),
            LabelPair.init("revision", _.revision),
            LabelPair.init("branch", _.branch),
            LabelPair.init("compiler", _.compiler),
        ];
        let me = try encoder.*.encodeDescriptor(
            metric_name,
            "Build information metadata.",
            null,
            .Info,
            &empty_const,
        );
        try me.encodeInfo(&labels);
    }
}

// ============================================================================
// Exposition Format Negotiation (HTTP `Accept` Header)
// ============================================================================

/// Supported Prometheus / OpenMetrics wire exposition formats.
pub enum ExpositionFormat {
    OpenMetricsText,
    PrometheusText,
    OpenMetricsProtobuf,
    PrometheusProtobuf,

    /// Return the HTTP `Content-Type` header string for this format.
    pub fn contentType(): []const u8 {
        return switch (_) {
            .OpenMetricsText => OPENMETRICS_TEXT_CONTENT_TYPE,
            .PrometheusText => PROMETHEUS_TEXT_CONTENT_TYPE,
            .OpenMetricsProtobuf => OPENMETRICS_PROTOBUF_CONTENT_TYPE,
            .PrometheusProtobuf => PROMETHEUS_PROTOBUF_CONTENT_TYPE,
        };
    }
}

/// Encoded scrape response pairing HTTP `Content-Type` and owned payload bytes.
pub struct ExpositionPayload {
    pub format: ExpositionFormat,
    pub content_type: []const u8,
    pub body: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.body.len > 0) {
            unsafe { alloc.free(_.body); }
            _.body = _.body[0..0];
        }
    }
}

/// Parse an HTTP `Accept` header (including `q=` weights) and choose the best
/// `ExpositionFormat` per Prometheus scrape negotiation rules.
pub fn negotiateExpositionFormat(accept_header: []const u8): ExpositionFormat {
    if (accept_header.len == 0) {
        return .PrometheusText;
    }

    let best_format = ExpositionFormat.PrometheusText;
    let best_q: f64 = -1.0;

    let parts = std.mem.splitScalar(u8, accept_header, ',');
    while (raw_part := parts.next()) {
        const part = std.mem.trim(u8, raw_part, " \t");
        if (part.len == 0) {
            continue;
        }
        const q = parseQualityParam(part);
        if (q <= 0.0) {
            continue;
        }

        let candidate: ExpositionFormat? = null;
        if (containsIgnoreCase(part, "application/openmetrics-protobuf")) {
            candidate = .OpenMetricsProtobuf;
        } else if (containsIgnoreCase(part, "application/vnd.google.protobuf")) {
            candidate = .PrometheusProtobuf;
        } else if (containsIgnoreCase(part, "application/openmetrics-text")) {
            candidate = .OpenMetricsText;
        } else if (containsIgnoreCase(part, "text/plain") || containsIgnoreCase(part, "*/*")) {
            candidate = .PrometheusText;
        }

        if (fmt := candidate) {
            if (q > best_q) {
                best_q = q;
                best_format = fmt;
            }
        }
    }

    return best_format;
}

fn parseQualityParam(media_range: []const u8): f64 {
    let params = std.mem.splitScalar(u8, media_range, ';');
    * = params.next(); // skip media type
    while (param_raw := params.next()) {
        const param = std.mem.trim(u8, param_raw, " \t");
        if (param.len >= 2 && (param[0] == 'q' || param[0] == 'Q') && param[1] == '=') {
            const val_str = std.mem.trim(u8, param[2..], " \t");
            return std.fmt.parseFloat(f64, val_str) catch 1.0;
        }
    }
    return 1.0;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) {
        return true;
    }
    if (needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Encode `registry` using the negotiated `ExpositionFormat` for `accept_header`.
pub fn encodeForAcceptHeader(
    alloc: std.mem.Allocator,
    registry: *const Registry,
    accept_header: []const u8,
): ExpositionPayload ! PrometheusError {
    const fmt = negotiateExpositionFormat(accept_header);
    const body = switch (fmt) {
        .OpenMetricsText => try encodeOpenMetricsText(alloc, registry),
        .PrometheusText => try encodePrometheusText(alloc, registry),
        .OpenMetricsProtobuf => try encodeOpenMetricsProtobuf(alloc, registry),
        .PrometheusProtobuf => try encodePrometheusProtobuf(alloc, registry),
    };
    return ExpositionPayload {
        .format = fmt,
        .content_type = fmt.contentType(),
        .body = body,
    };
}
