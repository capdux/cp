// OpenTelemetry Metrics Views, Stream Selectors, Attribute Filters, and Exponential Histograms.
// Implements the OTel Metrics SDK/API View specification for instrument filtering and aggregation.

import { KeyValue, InstrumentationScope } from "./common.cp";
import { InstrumentKind, InstrumentDescriptor, Unit } from "./metrics_api.cp";

/// Aggregation strategy applied by a Metric View.
pub enum AggregationKind {
    Default,
    Drop,
    Sum,
    LastValue,
    ExplicitBucketHistogram,
    Base2ExponentialHistogram,

    pub fn name(): string {
        match (_) {
            .Default => return "Default",
            .Drop => return "Drop",
            .Sum => return "Sum",
            .LastValue => return "LastValue",
            .ExplicitBucketHistogram => return "ExplicitBucketHistogram",
            .Base2ExponentialHistogram => return "Base2ExponentialHistogram",
        }
    }

    pub fn eq(other: AggregationKind): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Wildcard pattern matcher supporting `*` (any sequence) and `?` (single char) per OTel View spec.
pub fn matchWildcard(pattern: string, text: string): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize = pattern.len;
    let star_ti: usize = 0;
    let has_star: bool = false;

    while (ti < text.len) {
        if (pi < pattern.len && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len && pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            has_star = true;
            pi += 1;
        } else if (has_star) {
            pi = star_pi + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.len && pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

/// Criteria selecting which metric instruments a `MetricView` applies to.
pub struct InstrumentSelector {
    pub name_pattern: string?,
    pub kind: InstrumentKind?,
    pub unit_filter: string?,
    pub meter_name: string?,
    pub meter_version: string?,
    pub meter_schema_url: string?,

    pub static fn any(): InstrumentSelector {
        return InstrumentSelector {
            name_pattern: null,
            kind: null,
            unit_filter: null,
            meter_name: null,
            meter_version: null,
            meter_schema_url: null,
        };
    }

    pub static fn byName(pattern: string): InstrumentSelector {
        let s = InstrumentSelector.any();
        s.name_pattern = pattern;
        return s;
    }

    pub static fn byKind(kind: InstrumentKind): InstrumentSelector {
        let s = InstrumentSelector.any();
        s.kind = kind;
        return s;
    }

    pub fn matches(desc: InstrumentDescriptor, scope: InstrumentationScope): bool {
        if (pat := _.name_pattern) {
            if (!matchWildcard(pat, desc.name)) { return false; }
        }
        if (k := _.kind) {
            if (@intFromEnum(k) != @intFromEnum(desc.kind)) { return false; }
        }
        if (u := _.unit_filter) {
            if (!std.mem.eql(u8, u, desc.unit.raw)) { return false; }
        }
        if (mn := _.meter_name) {
            if (!std.mem.eql(u8, mn, scope.name)) { return false; }
        }
        if (mv := _.meter_version) {
            if (sv := scope.version) {
                if (!std.mem.eql(u8, mv, sv)) { return false; }
            } else {
                return false;
            }
        }
        if (ms := _.meter_schema_url) {
            if (su := scope.schema_url) {
                if (!std.mem.eql(u8, ms, su)) { return false; }
            } else {
                return false;
            }
        }
        return true;
    }
}

/// Attribute filter mode for Metric Views.
pub enum AttributeFilterMode {
    AllowAll,
    AllowList,
    DenyList,
}

/// Filters attribute keys on metric observations.
pub struct AttributeKeyFilter {
    pub mode: AttributeFilterMode,
    pub keys: std.ArrayListUnmanaged(string),

    pub static fn allowAll(): AttributeKeyFilter {
        return AttributeKeyFilter {
            mode: AttributeFilterMode.AllowAll,
            keys: std.ArrayListUnmanaged(string).empty,
        };
    }

    pub static fn allowList(): AttributeKeyFilter {
        return AttributeKeyFilter {
            mode: AttributeFilterMode.AllowList,
            keys: std.ArrayListUnmanaged(string).empty,
        };
    }

    pub static fn denyList(): AttributeKeyFilter {
        return AttributeKeyFilter {
            mode: AttributeFilterMode.DenyList,
            keys: std.ArrayListUnmanaged(string).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.keys.deinit(allocator);
    }

    pub fn addKey(*_, allocator: std.mem.Allocator, key: string): !void {
        try _.keys.append(allocator, key);
    }

    pub fn allows(key: string): bool {
        match (_.mode) {
            .AllowAll => return true,
            .AllowList => {
                let i: usize = 0;
                while (i < _.keys.items.len) : (i += 1) {
                    if (std.mem.eql(u8, _.keys.items[i], key)) { return true; }
                }
                return false;
            },
            .DenyList => {
                let i: usize = 0;
                while (i < _.keys.items.len) : (i += 1) {
                    if (std.mem.eql(u8, _.keys.items[i], key)) { return false; }
                }
                return true;
            },
        }
    }

    pub fn filterAttributes(
        allocator: std.mem.Allocator,
        input: []const KeyValue,
    ): !std.ArrayListUnmanaged(KeyValue) {
        let out = std.ArrayListUnmanaged(KeyValue).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < input.len) : (i += 1) {
            if (_.allows(input[i].key.name)) {
                try out.append(allocator, input[i]);
            }
        }
        return out;
    }
}

/// Output stream customization defined by a `MetricView`.
pub struct ViewStream {
    pub rename_to: string?,
    pub description_override: string?,
    pub unit_override: Unit?,
    pub aggregation: AggregationKind,
    pub attribute_filter: AttributeKeyFilter,
    pub cardinality_limit: usize,

    pub static fn default(): ViewStream {
        return ViewStream {
            rename_to: null,
            description_override: null,
            unit_override: null,
            aggregation: AggregationKind.Default,
            attribute_filter: AttributeKeyFilter.allowAll(),
            cardinality_limit: 2000,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attribute_filter.deinit(allocator);
    }

    /// Apply this view stream's overrides onto an `InstrumentDescriptor`.
    pub fn applyToDescriptor(desc: InstrumentDescriptor): InstrumentDescriptor {
        let eff_name: string = desc.name;
        if (rn := _.rename_to) { eff_name = rn; }
        let eff_desc: string = desc.description;
        if (do_str := _.description_override) { eff_desc = do_str; }
        let eff_unit: Unit = desc.unit;
        if (uo := _.unit_override) { eff_unit = uo; }
        return InstrumentDescriptor {
            name: eff_name,
            description: eff_desc,
            unit: eff_unit,
            kind: desc.kind,
        };
    }
}

/// A single Metric View pairing an `InstrumentSelector` with a `ViewStream`.
pub struct MetricView {
    pub selector: InstrumentSelector,
    pub stream: ViewStream,

    pub static fn new(selector: InstrumentSelector, stream: ViewStream): MetricView {
        return MetricView { selector: selector, stream: stream };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.stream.deinit(allocator);
    }
}

/// Resolved view output after evaluating a `ViewPipeline`.
pub struct ResolvedStream {
    pub descriptor: InstrumentDescriptor,
    pub aggregation: AggregationKind,
    pub dropped: bool,
    pub cardinality_limit: usize,
}

/// Pipeline evaluating registered `MetricView` rules against instruments.
pub struct ViewPipeline {
    pub views: std.ArrayListUnmanaged(MetricView),

    pub static fn empty(): ViewPipeline {
        return ViewPipeline {
            views: std.ArrayListUnmanaged(MetricView).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.views.items.len) : (i += 1) {
            _.views.items[i].deinit(allocator);
        }
        _.views.deinit(allocator);
    }

    pub fn addView(*_, allocator: std.mem.Allocator, view: MetricView): !void {
        try _.views.append(allocator, view);
    }

    /// Resolve all matching views for `(desc, scope)`. If none match, returns default pass-through.
    pub fn resolve(
        allocator: std.mem.Allocator,
        desc: InstrumentDescriptor,
        scope: InstrumentationScope,
    ): !std.ArrayListUnmanaged(ResolvedStream) {
        let out = std.ArrayListUnmanaged(ResolvedStream).empty;
        errdefer out.deinit(allocator);

        let i: usize = 0;
        while (i < _.views.items.len) : (i += 1) {
            let v = &_.views.items[i];
            if (v.selector.matches(desc, scope)) {
                let effective_desc = v.stream.applyToDescriptor(desc);
                try out.append(allocator, ResolvedStream {
                    descriptor: effective_desc,
                    aggregation: v.stream.aggregation,
                    dropped: v.stream.aggregation.eq(AggregationKind.Drop),
                    cardinality_limit: v.stream.cardinality_limit,
                });
            }
        }

        if (out.items.len == 0) {
            try out.append(allocator, ResolvedStream {
                descriptor: desc,
                aggregation: AggregationKind.Default,
                dropped: false,
                cardinality_limit: 2000,
            });
        }
        return out;
    }
}

/// Base-2 Exponential Histogram bucket array (positive or negative half).
pub struct ExpBuckets {
    pub offset: i32,
    pub counts: [160]u64,
    pub len: usize,

    pub static fn empty(): ExpBuckets {
        return ExpBuckets {
            offset: 0,
            counts: [0; 160],
            len: 0,
        };
    }

    pub fn totalCount(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            sum += _.counts[i];
        }
        return sum;
    }
}

/// Base-2 Exponential Histogram per OpenTelemetry Metrics Data Model.
pub struct ExponentialHistogram {
    pub name: string,
    pub scale: i32,
    pub max_buckets: usize,
    pub zero_count: u64,
    pub zero_threshold: f64,
    pub count: u64,
    pub sum: f64,
    pub min_val: f64,
    pub max_val: f64,
    pub positive: ExpBuckets,

    pub static fn new(name: string, max_buckets: usize): ExponentialHistogram {
        let cap: usize = if (max_buckets == 0 || max_buckets > 160) { 160 } else { max_buckets };
        return ExponentialHistogram {
            name: name,
            scale: 0,
            max_buckets: cap,
            zero_count: 0,
            zero_threshold: 1e-9,
            count: 0,
            sum: 0.0,
            min_val: 0.0,
            max_val: 0.0,
            positive: ExpBuckets.empty(),
        };
    }

    /// Map a positive f64 to its base-2 bucket index at current `scale = 0` (floor(log2(v))).
    fn mapToIndex(value: f64): i32 {
        let bits: u64 = @bitCast(value);
        let exp: i32 = @as(i32, @intCast((bits >> 52) & 0x7FF)) - 1023;
        return exp;
    }

    /// Record a non-negative observation into the exponential histogram.
    pub fn record(*_, value: f64) {
        if (value < 0.0) { return; }
        if (_.count == 0) {
            _.min_val = value;
            _.max_val = value;
        } else {
            if (value < _.min_val) { _.min_val = value; }
            if (value > _.max_val) { _.max_val = value; }
        }
        _.count += 1;
        _.sum += value;
        if (value <= _.zero_threshold) {
            _.zero_count += 1;
            return;
        }
        let idx: i32 = _.mapToIndex(value);
        if (_.positive.len == 0) {
            _.positive.offset = idx;
            _.positive.counts[0] = 1;
            _.positive.len = 1;
            return;
        }
        if (idx >= _.positive.offset) {
            let rel: usize = @as(usize, @intCast(idx - _.positive.offset));
            if (rel < _.max_buckets) {
                if (rel + 1 > _.positive.len) {
                    _.positive.len = rel + 1;
                }
                _.positive.counts[rel] += 1;
            } else {
                _.positive.counts[_.max_buckets - 1] += 1;
                _.positive.len = _.max_buckets;
            }
        } else {
            let shift: usize = @as(usize, @intCast(_.positive.offset - idx));
            if (shift + _.positive.len <= _.max_buckets) {
                let k: usize = _.positive.len;
                while (k > 0) {
                    k -= 1;
                    _.positive.counts[k + shift] = _.positive.counts[k];
                    _.positive.counts[k] = 0;
                }
                _.positive.offset = idx;
                _.positive.len += shift;
                _.positive.counts[0] = 1;
            } else {
                _.positive.counts[0] += 1;
            }
        }
    }

    pub fn mean(): f64 {
        if (_.count == 0) { return 0.0; }
        return _.sum / @as(f64, @floatFromInt(_.count));
    }
}
