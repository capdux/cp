// GraphQL Extensions Framework (ApolloTracing, APQ, Analyzer, Logger, OpenTelemetry)
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct ApolloTracingConfig {
    pub enabled: bool = true;
    pub version: u32 = 1;
    pub start_time_ns: i64 = 0;
    pub end_time_ns: i64 = 0;
    pub duration_ns: u64 = 0;

    pub static fn init(): ApolloTracingConfig { return ApolloTracingConfig{}; }

    pub fn withEnabled(*_, val: bool): *ApolloTracingConfig {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn withVersion(*_, val: u32): *ApolloTracingConfig {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u32 {
        return _.version;
    }

    pub fn withStartTimeNs(*_, val: i64): *ApolloTracingConfig {
        _.start_time_ns = val;
        return _;
    }

    pub fn getStartTimeNs(): i64 {
        return _.start_time_ns;
    }

    pub fn withEndTimeNs(*_, val: i64): *ApolloTracingConfig {
        _.end_time_ns = val;
        return _;
    }

    pub fn getEndTimeNs(): i64 {
        return _.end_time_ns;
    }

    pub fn withDurationNs(*_, val: u64): *ApolloTracingConfig {
        _.duration_ns = val;
        return _;
    }

    pub fn getDurationNs(): u64 {
        return _.duration_ns;
    }

    pub fn reset(*_) {
        _.enabled = true;
        _.version = 1;
        _.start_time_ns = 0;
        _.end_time_ns = 0;
        _.duration_ns = 0;
    }

    pub fn eql(other: ApolloTracingConfig): bool {
        if (_.enabled != other.enabled) { return false; }
        if (_.version != other.version) { return false; }
        if (_.start_time_ns != other.start_time_ns) { return false; }
        if (_.end_time_ns != other.end_time_ns) { return false; }
        if (_.duration_ns != other.duration_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushGqlU64(alloc, &out, _.version as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_time_ns\":")?;
        pushGqlI64(alloc, &out, _.start_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"end_time_ns\":")?;
        pushGqlI64(alloc, &out, _.end_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_ns\":")?;
        pushGqlU64(alloc, &out, _.duration_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ApolloTracingStep {
    pub phase: string = "parsing";
    pub start_offset_ns: u64 = 0;
    pub duration_ns: u64 = 0;

    pub static fn init(): ApolloTracingStep { return ApolloTracingStep{}; }

    pub fn withPhase(*_, val: string): *ApolloTracingStep {
        _.phase = val;
        return _;
    }

    pub fn getPhase(): string {
        return _.phase;
    }

    pub fn withStartOffsetNs(*_, val: u64): *ApolloTracingStep {
        _.start_offset_ns = val;
        return _;
    }

    pub fn getStartOffsetNs(): u64 {
        return _.start_offset_ns;
    }

    pub fn withDurationNs(*_, val: u64): *ApolloTracingStep {
        _.duration_ns = val;
        return _;
    }

    pub fn getDurationNs(): u64 {
        return _.duration_ns;
    }

    pub fn reset(*_) {
        _.phase = "parsing";
        _.start_offset_ns = 0;
        _.duration_ns = 0;
    }

    pub fn eql(other: ApolloTracingStep): bool {
        if (!std.mem.eql(u8, _.phase, other.phase)) { return false; }
        if (_.start_offset_ns != other.start_offset_ns) { return false; }
        if (_.duration_ns != other.duration_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"phase\":")?;
        appendEscapedJsonString(alloc, &out, _.phase)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_offset_ns\":")?;
        pushGqlU64(alloc, &out, _.start_offset_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_ns\":")?;
        pushGqlU64(alloc, &out, _.duration_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ApolloTracingResolver {
    pub path: string = "";
    pub parent_type: string = "";
    pub field_name: string = "";
    pub return_type: string = "";
    pub start_offset_ns: u64 = 0;
    pub duration_ns: u64 = 0;

    pub static fn init(): ApolloTracingResolver { return ApolloTracingResolver{}; }

    pub fn withPath(*_, val: string): *ApolloTracingResolver {
        _.path = val;
        return _;
    }

    pub fn getPath(): string {
        return _.path;
    }

    pub fn withParentType(*_, val: string): *ApolloTracingResolver {
        _.parent_type = val;
        return _;
    }

    pub fn getParentType(): string {
        return _.parent_type;
    }

    pub fn withFieldName(*_, val: string): *ApolloTracingResolver {
        _.field_name = val;
        return _;
    }

    pub fn getFieldName(): string {
        return _.field_name;
    }

    pub fn withReturnType(*_, val: string): *ApolloTracingResolver {
        _.return_type = val;
        return _;
    }

    pub fn getReturnType(): string {
        return _.return_type;
    }

    pub fn withStartOffsetNs(*_, val: u64): *ApolloTracingResolver {
        _.start_offset_ns = val;
        return _;
    }

    pub fn getStartOffsetNs(): u64 {
        return _.start_offset_ns;
    }

    pub fn withDurationNs(*_, val: u64): *ApolloTracingResolver {
        _.duration_ns = val;
        return _;
    }

    pub fn getDurationNs(): u64 {
        return _.duration_ns;
    }

    pub fn reset(*_) {
        _.path = "";
        _.parent_type = "";
        _.field_name = "";
        _.return_type = "";
        _.start_offset_ns = 0;
        _.duration_ns = 0;
    }

    pub fn eql(other: ApolloTracingResolver): bool {
        if (!std.mem.eql(u8, _.path, other.path)) { return false; }
        if (!std.mem.eql(u8, _.parent_type, other.parent_type)) { return false; }
        if (!std.mem.eql(u8, _.field_name, other.field_name)) { return false; }
        if (!std.mem.eql(u8, _.return_type, other.return_type)) { return false; }
        if (_.start_offset_ns != other.start_offset_ns) { return false; }
        if (_.duration_ns != other.duration_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"path\":")?;
        appendEscapedJsonString(alloc, &out, _.path)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"parent_type\":")?;
        appendEscapedJsonString(alloc, &out, _.parent_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_name\":")?;
        appendEscapedJsonString(alloc, &out, _.field_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"return_type\":")?;
        appendEscapedJsonString(alloc, &out, _.return_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_offset_ns\":")?;
        pushGqlU64(alloc, &out, _.start_offset_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_ns\":")?;
        pushGqlU64(alloc, &out, _.duration_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ApqConfig {
    pub enabled: bool = true;
    pub version: u32 = 1;
    pub cache_capacity: usize = 1024;
    pub hits: u64 = 0;
    pub misses: u64 = 0;

    pub static fn init(): ApqConfig { return ApqConfig{}; }

    pub fn withEnabled(*_, val: bool): *ApqConfig {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn withVersion(*_, val: u32): *ApqConfig {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u32 {
        return _.version;
    }

    pub fn withCacheCapacity(*_, val: usize): *ApqConfig {
        _.cache_capacity = val;
        return _;
    }

    pub fn getCacheCapacity(): usize {
        return _.cache_capacity;
    }

    pub fn withHits(*_, val: u64): *ApqConfig {
        _.hits = val;
        return _;
    }

    pub fn getHits(): u64 {
        return _.hits;
    }

    pub fn withMisses(*_, val: u64): *ApqConfig {
        _.misses = val;
        return _;
    }

    pub fn getMisses(): u64 {
        return _.misses;
    }

    pub fn reset(*_) {
        _.enabled = true;
        _.version = 1;
        _.cache_capacity = 1024;
        _.hits = 0;
        _.misses = 0;
    }

    pub fn eql(other: ApqConfig): bool {
        if (_.enabled != other.enabled) { return false; }
        if (_.version != other.version) { return false; }
        if (_.cache_capacity != other.cache_capacity) { return false; }
        if (_.hits != other.hits) { return false; }
        if (_.misses != other.misses) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushGqlU64(alloc, &out, _.version as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_capacity\":")?;
        pushGqlU64(alloc, &out, _.cache_capacity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hits\":")?;
        pushGqlU64(alloc, &out, _.hits as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"misses\":")?;
        pushGqlU64(alloc, &out, _.misses as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ApqRequestMeta {
    pub version: u32 = 1;
    pub sha256_hash: string = "";
    pub has_query: bool = false;
    pub cache_hit: bool = false;

    pub static fn init(): ApqRequestMeta { return ApqRequestMeta{}; }

    pub fn withVersion(*_, val: u32): *ApqRequestMeta {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u32 {
        return _.version;
    }

    pub fn withSha256Hash(*_, val: string): *ApqRequestMeta {
        _.sha256_hash = val;
        return _;
    }

    pub fn getSha256Hash(): string {
        return _.sha256_hash;
    }

    pub fn withHasQuery(*_, val: bool): *ApqRequestMeta {
        _.has_query = val;
        return _;
    }

    pub fn getHasQuery(): bool {
        return _.has_query;
    }

    pub fn withCacheHit(*_, val: bool): *ApqRequestMeta {
        _.cache_hit = val;
        return _;
    }

    pub fn getCacheHit(): bool {
        return _.cache_hit;
    }

    pub fn reset(*_) {
        _.version = 1;
        _.sha256_hash = "";
        _.has_query = false;
        _.cache_hit = false;
    }

    pub fn eql(other: ApqRequestMeta): bool {
        if (_.version != other.version) { return false; }
        if (!std.mem.eql(u8, _.sha256_hash, other.sha256_hash)) { return false; }
        if (_.has_query != other.has_query) { return false; }
        if (_.cache_hit != other.cache_hit) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushGqlU64(alloc, &out, _.version as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sha256_hash\":")?;
        appendEscapedJsonString(alloc, &out, _.sha256_hash)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_query\":")?;
        out.appendSlice(alloc, if (_.has_query) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cache_hit\":")?;
        out.appendSlice(alloc, if (_.cache_hit) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AnalyzerExtensionOutput {
    pub complexity: usize = 0;
    pub depth: usize = 0;
    pub directives: usize = 0;
    pub fields_visited: usize = 0;

    pub static fn init(): AnalyzerExtensionOutput { return AnalyzerExtensionOutput{}; }

    pub fn withComplexity(*_, val: usize): *AnalyzerExtensionOutput {
        _.complexity = val;
        return _;
    }

    pub fn getComplexity(): usize {
        return _.complexity;
    }

    pub fn withDepth(*_, val: usize): *AnalyzerExtensionOutput {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn withDirectives(*_, val: usize): *AnalyzerExtensionOutput {
        _.directives = val;
        return _;
    }

    pub fn getDirectives(): usize {
        return _.directives;
    }

    pub fn withFieldsVisited(*_, val: usize): *AnalyzerExtensionOutput {
        _.fields_visited = val;
        return _;
    }

    pub fn getFieldsVisited(): usize {
        return _.fields_visited;
    }

    pub fn reset(*_) {
        _.complexity = 0;
        _.depth = 0;
        _.directives = 0;
        _.fields_visited = 0;
    }

    pub fn eql(other: AnalyzerExtensionOutput): bool {
        if (_.complexity != other.complexity) { return false; }
        if (_.depth != other.depth) { return false; }
        if (_.directives != other.directives) { return false; }
        if (_.fields_visited != other.fields_visited) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"complexity\":")?;
        pushGqlU64(alloc, &out, _.complexity as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"depth\":")?;
        pushGqlU64(alloc, &out, _.depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"directives\":")?;
        pushGqlU64(alloc, &out, _.directives as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fields_visited\":")?;
        pushGqlU64(alloc, &out, _.fields_visited as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct LoggerExtensionConfig {
    pub log_queries: bool = true;
    pub log_variables: bool = false;
    pub log_errors: bool = true;
    pub log_timings: bool = true;

    pub static fn init(): LoggerExtensionConfig { return LoggerExtensionConfig{}; }

    pub fn withLogQueries(*_, val: bool): *LoggerExtensionConfig {
        _.log_queries = val;
        return _;
    }

    pub fn getLogQueries(): bool {
        return _.log_queries;
    }

    pub fn withLogVariables(*_, val: bool): *LoggerExtensionConfig {
        _.log_variables = val;
        return _;
    }

    pub fn getLogVariables(): bool {
        return _.log_variables;
    }

    pub fn withLogErrors(*_, val: bool): *LoggerExtensionConfig {
        _.log_errors = val;
        return _;
    }

    pub fn getLogErrors(): bool {
        return _.log_errors;
    }

    pub fn withLogTimings(*_, val: bool): *LoggerExtensionConfig {
        _.log_timings = val;
        return _;
    }

    pub fn getLogTimings(): bool {
        return _.log_timings;
    }

    pub fn reset(*_) {
        _.log_queries = true;
        _.log_variables = false;
        _.log_errors = true;
        _.log_timings = true;
    }

    pub fn eql(other: LoggerExtensionConfig): bool {
        if (_.log_queries != other.log_queries) { return false; }
        if (_.log_variables != other.log_variables) { return false; }
        if (_.log_errors != other.log_errors) { return false; }
        if (_.log_timings != other.log_timings) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"log_queries\":")?;
        out.appendSlice(alloc, if (_.log_queries) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"log_variables\":")?;
        out.appendSlice(alloc, if (_.log_variables) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"log_errors\":")?;
        out.appendSlice(alloc, if (_.log_errors) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"log_timings\":")?;
        out.appendSlice(alloc, if (_.log_timings) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct OtelSpanMeta {
    pub trace_id: string = "";
    pub span_id: string = "";
    pub operation_name: string = "";
    pub operation_type: string = "query";
    pub error_count: usize = 0;
    pub duration_us: u64 = 0;

    pub static fn init(): OtelSpanMeta { return OtelSpanMeta{}; }

    pub fn withTraceId(*_, val: string): *OtelSpanMeta {
        _.trace_id = val;
        return _;
    }

    pub fn getTraceId(): string {
        return _.trace_id;
    }

    pub fn withSpanId(*_, val: string): *OtelSpanMeta {
        _.span_id = val;
        return _;
    }

    pub fn getSpanId(): string {
        return _.span_id;
    }

    pub fn withOperationName(*_, val: string): *OtelSpanMeta {
        _.operation_name = val;
        return _;
    }

    pub fn getOperationName(): string {
        return _.operation_name;
    }

    pub fn withOperationType(*_, val: string): *OtelSpanMeta {
        _.operation_type = val;
        return _;
    }

    pub fn getOperationType(): string {
        return _.operation_type;
    }

    pub fn withErrorCount(*_, val: usize): *OtelSpanMeta {
        _.error_count = val;
        return _;
    }

    pub fn getErrorCount(): usize {
        return _.error_count;
    }

    pub fn withDurationUs(*_, val: u64): *OtelSpanMeta {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn reset(*_) {
        _.trace_id = "";
        _.span_id = "";
        _.operation_name = "";
        _.operation_type = "query";
        _.error_count = 0;
        _.duration_us = 0;
    }

    pub fn eql(other: OtelSpanMeta): bool {
        if (!std.mem.eql(u8, _.trace_id, other.trace_id)) { return false; }
        if (!std.mem.eql(u8, _.span_id, other.span_id)) { return false; }
        if (!std.mem.eql(u8, _.operation_name, other.operation_name)) { return false; }
        if (!std.mem.eql(u8, _.operation_type, other.operation_type)) { return false; }
        if (_.error_count != other.error_count) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"trace_id\":")?;
        appendEscapedJsonString(alloc, &out, _.trace_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"span_id\":")?;
        appendEscapedJsonString(alloc, &out, _.span_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_name\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"operation_type\":")?;
        appendEscapedJsonString(alloc, &out, _.operation_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_count\":")?;
        pushGqlU64(alloc, &out, _.error_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExtensionHookStats {
    pub parse_calls: u64 = 0;
    pub validation_calls: u64 = 0;
    pub execute_calls: u64 = 0;
    pub resolve_calls: u64 = 0;
    pub error_events: u64 = 0;

    pub static fn init(): ExtensionHookStats { return ExtensionHookStats{}; }

    pub fn withParseCalls(*_, val: u64): *ExtensionHookStats {
        _.parse_calls = val;
        return _;
    }

    pub fn getParseCalls(): u64 {
        return _.parse_calls;
    }

    pub fn withValidationCalls(*_, val: u64): *ExtensionHookStats {
        _.validation_calls = val;
        return _;
    }

    pub fn getValidationCalls(): u64 {
        return _.validation_calls;
    }

    pub fn withExecuteCalls(*_, val: u64): *ExtensionHookStats {
        _.execute_calls = val;
        return _;
    }

    pub fn getExecuteCalls(): u64 {
        return _.execute_calls;
    }

    pub fn withResolveCalls(*_, val: u64): *ExtensionHookStats {
        _.resolve_calls = val;
        return _;
    }

    pub fn getResolveCalls(): u64 {
        return _.resolve_calls;
    }

    pub fn withErrorEvents(*_, val: u64): *ExtensionHookStats {
        _.error_events = val;
        return _;
    }

    pub fn getErrorEvents(): u64 {
        return _.error_events;
    }

    pub fn reset(*_) {
        _.parse_calls = 0;
        _.validation_calls = 0;
        _.execute_calls = 0;
        _.resolve_calls = 0;
        _.error_events = 0;
    }

    pub fn eql(other: ExtensionHookStats): bool {
        if (_.parse_calls != other.parse_calls) { return false; }
        if (_.validation_calls != other.validation_calls) { return false; }
        if (_.execute_calls != other.execute_calls) { return false; }
        if (_.resolve_calls != other.resolve_calls) { return false; }
        if (_.error_events != other.error_events) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"parse_calls\":")?;
        pushGqlU64(alloc, &out, _.parse_calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"validation_calls\":")?;
        pushGqlU64(alloc, &out, _.validation_calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"execute_calls\":")?;
        pushGqlU64(alloc, &out, _.execute_calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolve_calls\":")?;
        pushGqlU64(alloc, &out, _.resolve_calls as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_events\":")?;
        pushGqlU64(alloc, &out, _.error_events as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct CacheControlPolicy {
    pub max_age_secs: u64 = 0;
    pub is_public: bool = true;
    pub no_cache: bool = false;
    pub stale_while_revalidate: u64 = 0;

    pub static fn init(): CacheControlPolicy { return CacheControlPolicy{}; }

    pub fn withMaxAgeSecs(*_, val: u64): *CacheControlPolicy {
        _.max_age_secs = val;
        return _;
    }

    pub fn getMaxAgeSecs(): u64 {
        return _.max_age_secs;
    }

    pub fn withIsPublic(*_, val: bool): *CacheControlPolicy {
        _.is_public = val;
        return _;
    }

    pub fn getIsPublic(): bool {
        return _.is_public;
    }

    pub fn withNoCache(*_, val: bool): *CacheControlPolicy {
        _.no_cache = val;
        return _;
    }

    pub fn getNoCache(): bool {
        return _.no_cache;
    }

    pub fn withStaleWhileRevalidate(*_, val: u64): *CacheControlPolicy {
        _.stale_while_revalidate = val;
        return _;
    }

    pub fn getStaleWhileRevalidate(): u64 {
        return _.stale_while_revalidate;
    }

    pub fn reset(*_) {
        _.max_age_secs = 0;
        _.is_public = true;
        _.no_cache = false;
        _.stale_while_revalidate = 0;
    }

    pub fn eql(other: CacheControlPolicy): bool {
        if (_.max_age_secs != other.max_age_secs) { return false; }
        if (_.is_public != other.is_public) { return false; }
        if (_.no_cache != other.no_cache) { return false; }
        if (_.stale_while_revalidate != other.stale_while_revalidate) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_age_secs\":")?;
        pushGqlU64(alloc, &out, _.max_age_secs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_public\":")?;
        out.appendSlice(alloc, if (_.is_public) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_cache\":")?;
        out.appendSlice(alloc, if (_.no_cache) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"stale_while_revalidate\":")?;
        pushGqlU64(alloc, &out, _.stale_while_revalidate as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

