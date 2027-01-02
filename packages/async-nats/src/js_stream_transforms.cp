// NATS Subject Mapping, Weighted Traffic Splitting, Deterministic Partitioning, and Pedantic Validators
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { NatsErr } from "./errors.cp";

fn pushJsonStr(alloc: std.mem.Allocator, out: *OwnedBytes, s: string): !void {
    * = alloc;
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice("\\\"")?; }
        else if (c == '\\') { out.appendSlice("\\\\")?; }
        else if (c == '\n') { out.appendSlice("\\n")?; }
        else if (c == '\r') { out.appendSlice("\\r")?; }
        else { out.appendByte(c)?; }
        i += 1;
    }
    out.appendByte('"')?;
}

fn pushJsonU64(alloc: std.mem.Allocator, out: *OwnedBytes, v: u64): !void {
    * = alloc;
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn pushJsonI64(alloc: std.mem.Allocator, out: *OwnedBytes, v: i64): !void {
    * = alloc;
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(s)?;
}

pub struct WeightedMappingDest {
    pub destination: string = "";
    pub weight_pct: u8 = 100;
    pub cluster: string = "";
    pub active: bool = true;

    pub static fn init(): WeightedMappingDest { return WeightedMappingDest{}; }

    pub fn setDestination(*_, val: string): *WeightedMappingDest {
        _.destination = val;
        return _;
    }

    pub fn getDestination(): string {
        return _.destination;
    }

    pub fn setWeightPct(*_, val: u8): *WeightedMappingDest {
        _.weight_pct = val;
        return _;
    }

    pub fn getWeightPct(): u8 {
        return _.weight_pct;
    }

    pub fn setCluster(*_, val: string): *WeightedMappingDest {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setActive(*_, val: bool): *WeightedMappingDest {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.destination = "";
        _.weight_pct = 100;
        _.cluster = "";
        _.active = true;
    }

    pub fn eql(other: WeightedMappingDest): bool {
        if (!std.mem.eql(u8, _.destination, other.destination)) { return false; }
        if (_.weight_pct != other.weight_pct) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"destination\":")?;
        pushJsonStr(alloc, &out, _.destination)?;
        out.appendByte(',')?;
        out.appendSlice("\"weight_pct\":")?;
        pushJsonU64(alloc, &out, _.weight_pct as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.appendByte(',')?;
        out.appendSlice("\"active\":")?;
        out.appendSlice(if (_.active) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct SubjectMappingRule {
    pub source: string = "";
    pub destination: string = "";
    pub weight_pct: u8 = 100;
    pub cluster: string = "";
    pub partition_count: u32 = 0;
    pub partition_token_idx: usize = 0;

    pub static fn init(): SubjectMappingRule { return SubjectMappingRule{}; }

    pub fn setSource(*_, val: string): *SubjectMappingRule {
        _.source = val;
        return _;
    }

    pub fn getSource(): string {
        return _.source;
    }

    pub fn setDestination(*_, val: string): *SubjectMappingRule {
        _.destination = val;
        return _;
    }

    pub fn getDestination(): string {
        return _.destination;
    }

    pub fn setWeightPct(*_, val: u8): *SubjectMappingRule {
        _.weight_pct = val;
        return _;
    }

    pub fn getWeightPct(): u8 {
        return _.weight_pct;
    }

    pub fn setCluster(*_, val: string): *SubjectMappingRule {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setPartitionCount(*_, val: u32): *SubjectMappingRule {
        _.partition_count = val;
        return _;
    }

    pub fn getPartitionCount(): u32 {
        return _.partition_count;
    }

    pub fn setPartitionTokenIdx(*_, val: usize): *SubjectMappingRule {
        _.partition_token_idx = val;
        return _;
    }

    pub fn getPartitionTokenIdx(): usize {
        return _.partition_token_idx;
    }

    pub fn reset(*_) {
        _.source = "";
        _.destination = "";
        _.weight_pct = 100;
        _.cluster = "";
        _.partition_count = 0;
        _.partition_token_idx = 0;
    }

    pub fn eql(other: SubjectMappingRule): bool {
        if (!std.mem.eql(u8, _.source, other.source)) { return false; }
        if (!std.mem.eql(u8, _.destination, other.destination)) { return false; }
        if (_.weight_pct != other.weight_pct) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (_.partition_count != other.partition_count) { return false; }
        if (_.partition_token_idx != other.partition_token_idx) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source\":")?;
        pushJsonStr(alloc, &out, _.source)?;
        out.appendByte(',')?;
        out.appendSlice("\"destination\":")?;
        pushJsonStr(alloc, &out, _.destination)?;
        out.appendByte(',')?;
        out.appendSlice("\"weight_pct\":")?;
        pushJsonU64(alloc, &out, _.weight_pct as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.appendByte(',')?;
        out.appendSlice("\"partition_count\":")?;
        pushJsonU64(alloc, &out, _.partition_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"partition_token_idx\":")?;
        pushJsonU64(alloc, &out, _.partition_token_idx as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct PartitionTransformRule {
    pub source_pattern: string = "";
    pub dest_pattern: string = "";
    pub num_partitions: u32 = 1;
    pub token_index: usize = 1;
    pub hash_seed: u64 = 0;

    pub static fn init(): PartitionTransformRule { return PartitionTransformRule{}; }

    pub fn setSourcePattern(*_, val: string): *PartitionTransformRule {
        _.source_pattern = val;
        return _;
    }

    pub fn getSourcePattern(): string {
        return _.source_pattern;
    }

    pub fn setDestPattern(*_, val: string): *PartitionTransformRule {
        _.dest_pattern = val;
        return _;
    }

    pub fn getDestPattern(): string {
        return _.dest_pattern;
    }

    pub fn setNumPartitions(*_, val: u32): *PartitionTransformRule {
        _.num_partitions = val;
        return _;
    }

    pub fn getNumPartitions(): u32 {
        return _.num_partitions;
    }

    pub fn setTokenIndex(*_, val: usize): *PartitionTransformRule {
        _.token_index = val;
        return _;
    }

    pub fn getTokenIndex(): usize {
        return _.token_index;
    }

    pub fn setHashSeed(*_, val: u64): *PartitionTransformRule {
        _.hash_seed = val;
        return _;
    }

    pub fn getHashSeed(): u64 {
        return _.hash_seed;
    }

    pub fn reset(*_) {
        _.source_pattern = "";
        _.dest_pattern = "";
        _.num_partitions = 1;
        _.token_index = 1;
        _.hash_seed = 0;
    }

    pub fn eql(other: PartitionTransformRule): bool {
        if (!std.mem.eql(u8, _.source_pattern, other.source_pattern)) { return false; }
        if (!std.mem.eql(u8, _.dest_pattern, other.dest_pattern)) { return false; }
        if (_.num_partitions != other.num_partitions) { return false; }
        if (_.token_index != other.token_index) { return false; }
        if (_.hash_seed != other.hash_seed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source_pattern\":")?;
        pushJsonStr(alloc, &out, _.source_pattern)?;
        out.appendByte(',')?;
        out.appendSlice("\"dest_pattern\":")?;
        pushJsonStr(alloc, &out, _.dest_pattern)?;
        out.appendByte(',')?;
        out.appendSlice("\"num_partitions\":")?;
        pushJsonU64(alloc, &out, _.num_partitions as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"token_index\":")?;
        pushJsonU64(alloc, &out, _.token_index as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"hash_seed\":")?;
        pushJsonU64(alloc, &out, _.hash_seed as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct RepublishRuleState {
    pub source: string = "";
    pub destination: string = "";
    pub headers_only: bool = false;
    pub republished_msgs: u64 = 0;
    pub republished_bytes: u64 = 0;

    pub static fn init(): RepublishRuleState { return RepublishRuleState{}; }

    pub fn setSource(*_, val: string): *RepublishRuleState {
        _.source = val;
        return _;
    }

    pub fn getSource(): string {
        return _.source;
    }

    pub fn setDestination(*_, val: string): *RepublishRuleState {
        _.destination = val;
        return _;
    }

    pub fn getDestination(): string {
        return _.destination;
    }

    pub fn setHeadersOnly(*_, val: bool): *RepublishRuleState {
        _.headers_only = val;
        return _;
    }

    pub fn getHeadersOnly(): bool {
        return _.headers_only;
    }

    pub fn setRepublishedMsgs(*_, val: u64): *RepublishRuleState {
        _.republished_msgs = val;
        return _;
    }

    pub fn getRepublishedMsgs(): u64 {
        return _.republished_msgs;
    }

    pub fn setRepublishedBytes(*_, val: u64): *RepublishRuleState {
        _.republished_bytes = val;
        return _;
    }

    pub fn getRepublishedBytes(): u64 {
        return _.republished_bytes;
    }

    pub fn reset(*_) {
        _.source = "";
        _.destination = "";
        _.headers_only = false;
        _.republished_msgs = 0;
        _.republished_bytes = 0;
    }

    pub fn eql(other: RepublishRuleState): bool {
        if (!std.mem.eql(u8, _.source, other.source)) { return false; }
        if (!std.mem.eql(u8, _.destination, other.destination)) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        if (_.republished_msgs != other.republished_msgs) { return false; }
        if (_.republished_bytes != other.republished_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source\":")?;
        pushJsonStr(alloc, &out, _.source)?;
        out.appendByte(',')?;
        out.appendSlice("\"destination\":")?;
        pushJsonStr(alloc, &out, _.destination)?;
        out.appendByte(',')?;
        out.appendSlice("\"headers_only\":")?;
        out.appendSlice(if (_.headers_only) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"republished_msgs\":")?;
        pushJsonU64(alloc, &out, _.republished_msgs as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"republished_bytes\":")?;
        pushJsonU64(alloc, &out, _.republished_bytes as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct StreamPedanticReport {
    pub stream_name: string = "";
    pub valid: bool = true;
    pub subject_count: usize = 0;
    pub overlap_detected: bool = false;
    pub invalid_subject_idx: usize = 0;
    pub warning_count: usize = 0;

    pub static fn init(): StreamPedanticReport { return StreamPedanticReport{}; }

    pub fn setStreamName(*_, val: string): *StreamPedanticReport {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setValid(*_, val: bool): *StreamPedanticReport {
        _.valid = val;
        return _;
    }

    pub fn getValid(): bool {
        return _.valid;
    }

    pub fn setSubjectCount(*_, val: usize): *StreamPedanticReport {
        _.subject_count = val;
        return _;
    }

    pub fn getSubjectCount(): usize {
        return _.subject_count;
    }

    pub fn setOverlapDetected(*_, val: bool): *StreamPedanticReport {
        _.overlap_detected = val;
        return _;
    }

    pub fn getOverlapDetected(): bool {
        return _.overlap_detected;
    }

    pub fn setInvalidSubjectIdx(*_, val: usize): *StreamPedanticReport {
        _.invalid_subject_idx = val;
        return _;
    }

    pub fn getInvalidSubjectIdx(): usize {
        return _.invalid_subject_idx;
    }

    pub fn setWarningCount(*_, val: usize): *StreamPedanticReport {
        _.warning_count = val;
        return _;
    }

    pub fn getWarningCount(): usize {
        return _.warning_count;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.valid = true;
        _.subject_count = 0;
        _.overlap_detected = false;
        _.invalid_subject_idx = 0;
        _.warning_count = 0;
    }

    pub fn eql(other: StreamPedanticReport): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (_.valid != other.valid) { return false; }
        if (_.subject_count != other.subject_count) { return false; }
        if (_.overlap_detected != other.overlap_detected) { return false; }
        if (_.invalid_subject_idx != other.invalid_subject_idx) { return false; }
        if (_.warning_count != other.warning_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"valid\":")?;
        out.appendSlice(if (_.valid) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"subject_count\":")?;
        pushJsonU64(alloc, &out, _.subject_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"overlap_detected\":")?;
        out.appendSlice(if (_.overlap_detected) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"invalid_subject_idx\":")?;
        pushJsonU64(alloc, &out, _.invalid_subject_idx as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"warning_count\":")?;
        pushJsonU64(alloc, &out, _.warning_count as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ConsumerFilterMatrix {
    pub stream_name: string = "";
    pub consumer_name: string = "";
    pub filter_count: usize = 0;
    pub has_wildcards: bool = false;
    pub matched_msgs: u64 = 0;
    pub skipped_msgs: u64 = 0;

    pub static fn init(): ConsumerFilterMatrix { return ConsumerFilterMatrix{}; }

    pub fn setStreamName(*_, val: string): *ConsumerFilterMatrix {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setConsumerName(*_, val: string): *ConsumerFilterMatrix {
        _.consumer_name = val;
        return _;
    }

    pub fn getConsumerName(): string {
        return _.consumer_name;
    }

    pub fn setFilterCount(*_, val: usize): *ConsumerFilterMatrix {
        _.filter_count = val;
        return _;
    }

    pub fn getFilterCount(): usize {
        return _.filter_count;
    }

    pub fn setHasWildcards(*_, val: bool): *ConsumerFilterMatrix {
        _.has_wildcards = val;
        return _;
    }

    pub fn getHasWildcards(): bool {
        return _.has_wildcards;
    }

    pub fn setMatchedMsgs(*_, val: u64): *ConsumerFilterMatrix {
        _.matched_msgs = val;
        return _;
    }

    pub fn getMatchedMsgs(): u64 {
        return _.matched_msgs;
    }

    pub fn setSkippedMsgs(*_, val: u64): *ConsumerFilterMatrix {
        _.skipped_msgs = val;
        return _;
    }

    pub fn getSkippedMsgs(): u64 {
        return _.skipped_msgs;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.consumer_name = "";
        _.filter_count = 0;
        _.has_wildcards = false;
        _.matched_msgs = 0;
        _.skipped_msgs = 0;
    }

    pub fn eql(other: ConsumerFilterMatrix): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (!std.mem.eql(u8, _.consumer_name, other.consumer_name)) { return false; }
        if (_.filter_count != other.filter_count) { return false; }
        if (_.has_wildcards != other.has_wildcards) { return false; }
        if (_.matched_msgs != other.matched_msgs) { return false; }
        if (_.skipped_msgs != other.skipped_msgs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"consumer_name\":")?;
        pushJsonStr(alloc, &out, _.consumer_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"filter_count\":")?;
        pushJsonU64(alloc, &out, _.filter_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"has_wildcards\":")?;
        out.appendSlice(if (_.has_wildcards) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"matched_msgs\":")?;
        pushJsonU64(alloc, &out, _.matched_msgs as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"skipped_msgs\":")?;
        pushJsonU64(alloc, &out, _.skipped_msgs as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct SubjectTreeStats {
    pub total_nodes: usize = 0;
    pub leaf_subjects: usize = 0;
    pub wildcard_nodes: usize = 0;
    pub max_depth: usize = 0;
    pub lookup_hits: u64 = 0;
    pub lookup_misses: u64 = 0;

    pub static fn init(): SubjectTreeStats { return SubjectTreeStats{}; }

    pub fn setTotalNodes(*_, val: usize): *SubjectTreeStats {
        _.total_nodes = val;
        return _;
    }

    pub fn getTotalNodes(): usize {
        return _.total_nodes;
    }

    pub fn setLeafSubjects(*_, val: usize): *SubjectTreeStats {
        _.leaf_subjects = val;
        return _;
    }

    pub fn getLeafSubjects(): usize {
        return _.leaf_subjects;
    }

    pub fn setWildcardNodes(*_, val: usize): *SubjectTreeStats {
        _.wildcard_nodes = val;
        return _;
    }

    pub fn getWildcardNodes(): usize {
        return _.wildcard_nodes;
    }

    pub fn setMaxDepth(*_, val: usize): *SubjectTreeStats {
        _.max_depth = val;
        return _;
    }

    pub fn getMaxDepth(): usize {
        return _.max_depth;
    }

    pub fn setLookupHits(*_, val: u64): *SubjectTreeStats {
        _.lookup_hits = val;
        return _;
    }

    pub fn getLookupHits(): u64 {
        return _.lookup_hits;
    }

    pub fn setLookupMisses(*_, val: u64): *SubjectTreeStats {
        _.lookup_misses = val;
        return _;
    }

    pub fn getLookupMisses(): u64 {
        return _.lookup_misses;
    }

    pub fn reset(*_) {
        _.total_nodes = 0;
        _.leaf_subjects = 0;
        _.wildcard_nodes = 0;
        _.max_depth = 0;
        _.lookup_hits = 0;
        _.lookup_misses = 0;
    }

    pub fn eql(other: SubjectTreeStats): bool {
        if (_.total_nodes != other.total_nodes) { return false; }
        if (_.leaf_subjects != other.leaf_subjects) { return false; }
        if (_.wildcard_nodes != other.wildcard_nodes) { return false; }
        if (_.max_depth != other.max_depth) { return false; }
        if (_.lookup_hits != other.lookup_hits) { return false; }
        if (_.lookup_misses != other.lookup_misses) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"total_nodes\":")?;
        pushJsonU64(alloc, &out, _.total_nodes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"leaf_subjects\":")?;
        pushJsonU64(alloc, &out, _.leaf_subjects as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"wildcard_nodes\":")?;
        pushJsonU64(alloc, &out, _.wildcard_nodes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_depth\":")?;
        pushJsonU64(alloc, &out, _.max_depth as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"lookup_hits\":")?;
        pushJsonU64(alloc, &out, _.lookup_hits as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"lookup_misses\":")?;
        pushJsonU64(alloc, &out, _.lookup_misses as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct StreamQuotaReport {
    pub stream_name: string = "";
    pub msgs_used: u64 = 0;
    pub msgs_limit: i64 = -1;
    pub bytes_used: u64 = 0;
    pub bytes_limit: i64 = -1;
    pub utilization_bps: u32 = 0;

    pub static fn init(): StreamQuotaReport { return StreamQuotaReport{}; }

    pub fn setStreamName(*_, val: string): *StreamQuotaReport {
        _.stream_name = val;
        return _;
    }

    pub fn getStreamName(): string {
        return _.stream_name;
    }

    pub fn setMsgsUsed(*_, val: u64): *StreamQuotaReport {
        _.msgs_used = val;
        return _;
    }

    pub fn getMsgsUsed(): u64 {
        return _.msgs_used;
    }

    pub fn setMsgsLimit(*_, val: i64): *StreamQuotaReport {
        _.msgs_limit = val;
        return _;
    }

    pub fn getMsgsLimit(): i64 {
        return _.msgs_limit;
    }

    pub fn setBytesUsed(*_, val: u64): *StreamQuotaReport {
        _.bytes_used = val;
        return _;
    }

    pub fn getBytesUsed(): u64 {
        return _.bytes_used;
    }

    pub fn setBytesLimit(*_, val: i64): *StreamQuotaReport {
        _.bytes_limit = val;
        return _;
    }

    pub fn getBytesLimit(): i64 {
        return _.bytes_limit;
    }

    pub fn setUtilizationBps(*_, val: u32): *StreamQuotaReport {
        _.utilization_bps = val;
        return _;
    }

    pub fn getUtilizationBps(): u32 {
        return _.utilization_bps;
    }

    pub fn reset(*_) {
        _.stream_name = "";
        _.msgs_used = 0;
        _.msgs_limit = -1;
        _.bytes_used = 0;
        _.bytes_limit = -1;
        _.utilization_bps = 0;
    }

    pub fn eql(other: StreamQuotaReport): bool {
        if (!std.mem.eql(u8, _.stream_name, other.stream_name)) { return false; }
        if (_.msgs_used != other.msgs_used) { return false; }
        if (_.msgs_limit != other.msgs_limit) { return false; }
        if (_.bytes_used != other.bytes_used) { return false; }
        if (_.bytes_limit != other.bytes_limit) { return false; }
        if (_.utilization_bps != other.utilization_bps) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"stream_name\":")?;
        pushJsonStr(alloc, &out, _.stream_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"msgs_used\":")?;
        pushJsonU64(alloc, &out, _.msgs_used as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"msgs_limit\":")?;
        pushJsonI64(alloc, &out, _.msgs_limit as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"bytes_used\":")?;
        pushJsonU64(alloc, &out, _.bytes_used as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"bytes_limit\":")?;
        pushJsonI64(alloc, &out, _.bytes_limit as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"utilization_bps\":")?;
        pushJsonU64(alloc, &out, _.utilization_bps as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

// Deterministic FNV-1a subject partitioner matching NATS {{partition(N, token)}}
pub fn computeSubjectPartition(token: string, num_partitions: u32): u32 {
    if (num_partitions <= 1) { return 0; }
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < token.len) {
        h ^= token[i] as u64;
        h = h *% 0x100000001b3;
        i += 1;
    }
    return (h % (num_partitions as u64)) as u32;
}
