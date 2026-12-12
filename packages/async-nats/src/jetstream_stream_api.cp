// JetStream Stream API DTOs, Builders, Validators, and JSON Codecs (ported from jetstream/stream.rs)
const std = @import("std");
import { NatsErr } from "./errors.cp";

fn appendJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice(alloc, "\\\"")?; }
        else if (c == '\\') { out.appendSlice(alloc, "\\\\")?; }
        else if (c == '\n') { out.appendSlice(alloc, "\\n")?; }
        else if (c == '\r') { out.appendSlice(alloc, "\\r")?; }
        else if (c == '\t') { out.appendSlice(alloc, "\\t")?; }
        else { out.append(alloc, c)?; }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn appendJsonI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn appendJsonU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct PlacementConfig {
    pub cluster: string = "";
    pub tag_primary: string = "";
    pub tag_secondary: string = "";
    pub region: string = "";
    pub zone: string = "";
    pub prefer_local: bool = false;

    pub static fn init(): PlacementConfig {
        return PlacementConfig{};
    }

    pub fn withCluster(*_, val: string): *PlacementConfig {
        _.cluster = val;
        return _;
    }

    pub fn withTagPrimary(*_, val: string): *PlacementConfig {
        _.tag_primary = val;
        return _;
    }

    pub fn withTagSecondary(*_, val: string): *PlacementConfig {
        _.tag_secondary = val;
        return _;
    }

    pub fn withRegion(*_, val: string): *PlacementConfig {
        _.region = val;
        return _;
    }

    pub fn withZone(*_, val: string): *PlacementConfig {
        _.zone = val;
        return _;
    }

    pub fn withPreferLocal(*_, val: bool): *PlacementConfig {
        _.prefer_local = val;
        return _;
    }

    pub fn eql(other: PlacementConfig): bool {
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (!std.mem.eql(u8, _.tag_primary, other.tag_primary)) { return false; }
        if (!std.mem.eql(u8, _.tag_secondary, other.tag_secondary)) { return false; }
        if (!std.mem.eql(u8, _.region, other.region)) { return false; }
        if (!std.mem.eql(u8, _.zone, other.zone)) { return false; }
        if (_.prefer_local != other.prefer_local) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        appendJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tag_primary\":")?;
        appendJsonStr(alloc, &out, _.tag_primary)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tag_secondary\":")?;
        appendJsonStr(alloc, &out, _.tag_secondary)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"region\":")?;
        appendJsonStr(alloc, &out, _.region)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"zone\":")?;
        appendJsonStr(alloc, &out, _.zone)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"prefer_local\":")?;
        out.appendSlice(alloc, if (_.prefer_local) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ExternalStreamConfig {
    pub api_prefix: string = "$JS.API";
    pub deliver_prefix: string = "";
    pub domain: string = "";
    pub account: string = "";

    pub static fn init(): ExternalStreamConfig {
        return ExternalStreamConfig{};
    }

    pub fn withApiPrefix(*_, val: string): *ExternalStreamConfig {
        _.api_prefix = val;
        return _;
    }

    pub fn withDeliverPrefix(*_, val: string): *ExternalStreamConfig {
        _.deliver_prefix = val;
        return _;
    }

    pub fn withDomain(*_, val: string): *ExternalStreamConfig {
        _.domain = val;
        return _;
    }

    pub fn withAccount(*_, val: string): *ExternalStreamConfig {
        _.account = val;
        return _;
    }

    pub fn eql(other: ExternalStreamConfig): bool {
        if (!std.mem.eql(u8, _.api_prefix, other.api_prefix)) { return false; }
        if (!std.mem.eql(u8, _.deliver_prefix, other.deliver_prefix)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"api_prefix\":")?;
        appendJsonStr(alloc, &out, _.api_prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deliver_prefix\":")?;
        appendJsonStr(alloc, &out, _.deliver_prefix)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account\":")?;
        appendJsonStr(alloc, &out, _.account)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SourceConfig {
    pub source_name: string = "";
    pub opt_start_seq: u64 = 0;
    pub opt_start_time_ns: i64 = 0;
    pub filter_subject: string = "";
    pub external_api: string = "";
    pub external_deliver: string = "";
    pub domain: string = "";
    pub subject_transform_src: string = "";
    pub subject_transform_dest: string = "";

    pub static fn init(): SourceConfig {
        return SourceConfig{};
    }

    pub fn withSourceName(*_, val: string): *SourceConfig {
        _.source_name = val;
        return _;
    }

    pub fn withOptStartSeq(*_, val: u64): *SourceConfig {
        _.opt_start_seq = val;
        return _;
    }

    pub fn withOptStartTimeNs(*_, val: i64): *SourceConfig {
        _.opt_start_time_ns = val;
        return _;
    }

    pub fn withFilterSubject(*_, val: string): *SourceConfig {
        _.filter_subject = val;
        return _;
    }

    pub fn withExternalApi(*_, val: string): *SourceConfig {
        _.external_api = val;
        return _;
    }

    pub fn withExternalDeliver(*_, val: string): *SourceConfig {
        _.external_deliver = val;
        return _;
    }

    pub fn withDomain(*_, val: string): *SourceConfig {
        _.domain = val;
        return _;
    }

    pub fn withSubjectTransformSrc(*_, val: string): *SourceConfig {
        _.subject_transform_src = val;
        return _;
    }

    pub fn withSubjectTransformDest(*_, val: string): *SourceConfig {
        _.subject_transform_dest = val;
        return _;
    }

    pub fn eql(other: SourceConfig): bool {
        if (!std.mem.eql(u8, _.source_name, other.source_name)) { return false; }
        if (_.opt_start_seq != other.opt_start_seq) { return false; }
        if (_.opt_start_time_ns != other.opt_start_time_ns) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (!std.mem.eql(u8, _.external_api, other.external_api)) { return false; }
        if (!std.mem.eql(u8, _.external_deliver, other.external_deliver)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (!std.mem.eql(u8, _.subject_transform_src, other.subject_transform_src)) { return false; }
        if (!std.mem.eql(u8, _.subject_transform_dest, other.subject_transform_dest)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.source_name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"source_name\":")?;
        appendJsonStr(alloc, &out, _.source_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.opt_start_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"external_api\":")?;
        appendJsonStr(alloc, &out, _.external_api)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"external_deliver\":")?;
        appendJsonStr(alloc, &out, _.external_deliver)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject_transform_src\":")?;
        appendJsonStr(alloc, &out, _.subject_transform_src)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject_transform_dest\":")?;
        appendJsonStr(alloc, &out, _.subject_transform_dest)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct MirrorConfig {
    pub source_name: string = "";
    pub opt_start_seq: u64 = 0;
    pub opt_start_time_ns: i64 = 0;
    pub filter_subject: string = "";
    pub external_api: string = "";
    pub external_deliver: string = "";
    pub domain: string = "";
    pub max_pending: u64 = 0;

    pub static fn init(): MirrorConfig {
        return MirrorConfig{};
    }

    pub fn withSourceName(*_, val: string): *MirrorConfig {
        _.source_name = val;
        return _;
    }

    pub fn withOptStartSeq(*_, val: u64): *MirrorConfig {
        _.opt_start_seq = val;
        return _;
    }

    pub fn withOptStartTimeNs(*_, val: i64): *MirrorConfig {
        _.opt_start_time_ns = val;
        return _;
    }

    pub fn withFilterSubject(*_, val: string): *MirrorConfig {
        _.filter_subject = val;
        return _;
    }

    pub fn withExternalApi(*_, val: string): *MirrorConfig {
        _.external_api = val;
        return _;
    }

    pub fn withExternalDeliver(*_, val: string): *MirrorConfig {
        _.external_deliver = val;
        return _;
    }

    pub fn withDomain(*_, val: string): *MirrorConfig {
        _.domain = val;
        return _;
    }

    pub fn withMaxPending(*_, val: u64): *MirrorConfig {
        _.max_pending = val;
        return _;
    }

    pub fn eql(other: MirrorConfig): bool {
        if (!std.mem.eql(u8, _.source_name, other.source_name)) { return false; }
        if (_.opt_start_seq != other.opt_start_seq) { return false; }
        if (_.opt_start_time_ns != other.opt_start_time_ns) { return false; }
        if (!std.mem.eql(u8, _.filter_subject, other.filter_subject)) { return false; }
        if (!std.mem.eql(u8, _.external_api, other.external_api)) { return false; }
        if (!std.mem.eql(u8, _.external_deliver, other.external_deliver)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        if (_.max_pending != other.max_pending) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.source_name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"source_name\":")?;
        appendJsonStr(alloc, &out, _.source_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opt_start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.opt_start_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"external_api\":")?;
        appendJsonStr(alloc, &out, _.external_api)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"external_deliver\":")?;
        appendJsonStr(alloc, &out, _.external_deliver)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_pending\":")?;
        appendJsonU64(alloc, &out, _.max_pending as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct RepublishConfig {
    pub source: string = "";
    pub destination: string = "";
    pub headers_only: bool = false;

    pub static fn init(): RepublishConfig {
        return RepublishConfig{};
    }

    pub fn withSource(*_, val: string): *RepublishConfig {
        _.source = val;
        return _;
    }

    pub fn withDestination(*_, val: string): *RepublishConfig {
        _.destination = val;
        return _;
    }

    pub fn withHeadersOnly(*_, val: bool): *RepublishConfig {
        _.headers_only = val;
        return _;
    }

    pub fn eql(other: RepublishConfig): bool {
        if (!std.mem.eql(u8, _.source, other.source)) { return false; }
        if (!std.mem.eql(u8, _.destination, other.destination)) { return false; }
        if (_.headers_only != other.headers_only) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"source\":")?;
        appendJsonStr(alloc, &out, _.source)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"destination\":")?;
        appendJsonStr(alloc, &out, _.destination)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers_only\":")?;
        out.appendSlice(alloc, if (_.headers_only) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubjectTransformConfig {
    pub source: string = "";
    pub destination: string = "";

    pub static fn init(): SubjectTransformConfig {
        return SubjectTransformConfig{};
    }

    pub fn withSource(*_, val: string): *SubjectTransformConfig {
        _.source = val;
        return _;
    }

    pub fn withDestination(*_, val: string): *SubjectTransformConfig {
        _.destination = val;
        return _;
    }

    pub fn eql(other: SubjectTransformConfig): bool {
        if (!std.mem.eql(u8, _.source, other.source)) { return false; }
        if (!std.mem.eql(u8, _.destination, other.destination)) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"source\":")?;
        appendJsonStr(alloc, &out, _.source)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"destination\":")?;
        appendJsonStr(alloc, &out, _.destination)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamConsumerLimits {
    pub inactive_threshold_ns: u64 = 0;
    pub max_ack_pending: i64 = -1;
    pub max_deliver: i64 = -1;
    pub max_waiting: i64 = -1;

    pub static fn init(): StreamConsumerLimits {
        return StreamConsumerLimits{};
    }

    pub fn withInactiveThresholdNs(*_, val: u64): *StreamConsumerLimits {
        _.inactive_threshold_ns = val;
        return _;
    }

    pub fn withMaxAckPending(*_, val: i64): *StreamConsumerLimits {
        _.max_ack_pending = val;
        return _;
    }

    pub fn withMaxDeliver(*_, val: i64): *StreamConsumerLimits {
        _.max_deliver = val;
        return _;
    }

    pub fn withMaxWaiting(*_, val: i64): *StreamConsumerLimits {
        _.max_waiting = val;
        return _;
    }

    pub fn eql(other: StreamConsumerLimits): bool {
        if (_.inactive_threshold_ns != other.inactive_threshold_ns) { return false; }
        if (_.max_ack_pending != other.max_ack_pending) { return false; }
        if (_.max_deliver != other.max_deliver) { return false; }
        if (_.max_waiting != other.max_waiting) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"inactive_threshold_ns\":")?;
        appendJsonU64(alloc, &out, _.inactive_threshold_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_ack_pending\":")?;
        appendJsonI64(alloc, &out, _.max_ack_pending as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_deliver\":")?;
        appendJsonI64(alloc, &out, _.max_deliver as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_waiting\":")?;
        appendJsonI64(alloc, &out, _.max_waiting as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamPurgeRequest {
    pub filter: string = "";
    pub seq: u64 = 0;
    pub keep: u64 = 0;

    pub static fn init(): StreamPurgeRequest {
        return StreamPurgeRequest{};
    }

    pub fn withFilter(*_, val: string): *StreamPurgeRequest {
        _.filter = val;
        return _;
    }

    pub fn withSeq(*_, val: u64): *StreamPurgeRequest {
        _.seq = val;
        return _;
    }

    pub fn withKeep(*_, val: u64): *StreamPurgeRequest {
        _.keep = val;
        return _;
    }

    pub fn eql(other: StreamPurgeRequest): bool {
        if (!std.mem.eql(u8, _.filter, other.filter)) { return false; }
        if (_.seq != other.seq) { return false; }
        if (_.keep != other.keep) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"filter\":")?;
        appendJsonStr(alloc, &out, _.filter)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"seq\":")?;
        appendJsonU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keep\":")?;
        appendJsonU64(alloc, &out, _.keep as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamPurgeResponse {
    pub success: bool = true;
    pub purged: u64 = 0;

    pub static fn init(): StreamPurgeResponse {
        return StreamPurgeResponse{};
    }

    pub fn withSuccess(*_, val: bool): *StreamPurgeResponse {
        _.success = val;
        return _;
    }

    pub fn withPurged(*_, val: u64): *StreamPurgeResponse {
        _.purged = val;
        return _;
    }

    pub fn eql(other: StreamPurgeResponse): bool {
        if (_.success != other.success) { return false; }
        if (_.purged != other.purged) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"success\":")?;
        out.appendSlice(alloc, if (_.success) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"purged\":")?;
        appendJsonU64(alloc, &out, _.purged as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamDeleteMsgRequest {
    pub seq: u64 = 0;
    pub no_erase: bool = false;

    pub static fn init(): StreamDeleteMsgRequest {
        return StreamDeleteMsgRequest{};
    }

    pub fn withSeq(*_, val: u64): *StreamDeleteMsgRequest {
        _.seq = val;
        return _;
    }

    pub fn withNoErase(*_, val: bool): *StreamDeleteMsgRequest {
        _.no_erase = val;
        return _;
    }

    pub fn eql(other: StreamDeleteMsgRequest): bool {
        if (_.seq != other.seq) { return false; }
        if (_.no_erase != other.no_erase) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"seq\":")?;
        appendJsonU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"no_erase\":")?;
        out.appendSlice(alloc, if (_.no_erase) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamDeleteMsgResponse {
    pub success: bool = true;

    pub static fn init(): StreamDeleteMsgResponse {
        return StreamDeleteMsgResponse{};
    }

    pub fn withSuccess(*_, val: bool): *StreamDeleteMsgResponse {
        _.success = val;
        return _;
    }

    pub fn eql(other: StreamDeleteMsgResponse): bool {
        if (_.success != other.success) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"success\":")?;
        out.appendSlice(alloc, if (_.success) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamDirectGetRequest {
    pub seq: u64 = 0;
    pub last_by_subj: string = "";
    pub next_by_subj: string = "";
    pub batch: u64 = 1;
    pub max_bytes: u64 = 0;
    pub start_time_ns: i64 = 0;
    pub up_to_seq: u64 = 0;
    pub multi_last: bool = false;

    pub static fn init(): StreamDirectGetRequest {
        return StreamDirectGetRequest{};
    }

    pub fn withSeq(*_, val: u64): *StreamDirectGetRequest {
        _.seq = val;
        return _;
    }

    pub fn withLastBySubj(*_, val: string): *StreamDirectGetRequest {
        _.last_by_subj = val;
        return _;
    }

    pub fn withNextBySubj(*_, val: string): *StreamDirectGetRequest {
        _.next_by_subj = val;
        return _;
    }

    pub fn withBatch(*_, val: u64): *StreamDirectGetRequest {
        _.batch = val;
        return _;
    }

    pub fn withMaxBytes(*_, val: u64): *StreamDirectGetRequest {
        _.max_bytes = val;
        return _;
    }

    pub fn withStartTimeNs(*_, val: i64): *StreamDirectGetRequest {
        _.start_time_ns = val;
        return _;
    }

    pub fn withUpToSeq(*_, val: u64): *StreamDirectGetRequest {
        _.up_to_seq = val;
        return _;
    }

    pub fn withMultiLast(*_, val: bool): *StreamDirectGetRequest {
        _.multi_last = val;
        return _;
    }

    pub fn eql(other: StreamDirectGetRequest): bool {
        if (_.seq != other.seq) { return false; }
        if (!std.mem.eql(u8, _.last_by_subj, other.last_by_subj)) { return false; }
        if (!std.mem.eql(u8, _.next_by_subj, other.next_by_subj)) { return false; }
        if (_.batch != other.batch) { return false; }
        if (_.max_bytes != other.max_bytes) { return false; }
        if (_.start_time_ns != other.start_time_ns) { return false; }
        if (_.up_to_seq != other.up_to_seq) { return false; }
        if (_.multi_last != other.multi_last) { return false; }
        return true;
    }

    pub fn validate(): !void {
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"seq\":")?;
        appendJsonU64(alloc, &out, _.seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_by_subj\":")?;
        appendJsonStr(alloc, &out, _.last_by_subj)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"next_by_subj\":")?;
        appendJsonStr(alloc, &out, _.next_by_subj)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"batch\":")?;
        appendJsonU64(alloc, &out, _.batch as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.start_time_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"up_to_seq\":")?;
        appendJsonU64(alloc, &out, _.up_to_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"multi_last\":")?;
        out.appendSlice(alloc, if (_.multi_last) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ClusterPeerInfo {
    pub name: string = "";
    pub current: bool = true;
    pub offline: bool = false;
    pub active_ns: u64 = 0;
    pub lag: u64 = 0;

    pub static fn init(): ClusterPeerInfo {
        return ClusterPeerInfo{};
    }

    pub fn withName(*_, val: string): *ClusterPeerInfo {
        _.name = val;
        return _;
    }

    pub fn withCurrent(*_, val: bool): *ClusterPeerInfo {
        _.current = val;
        return _;
    }

    pub fn withOffline(*_, val: bool): *ClusterPeerInfo {
        _.offline = val;
        return _;
    }

    pub fn withActiveNs(*_, val: u64): *ClusterPeerInfo {
        _.active_ns = val;
        return _;
    }

    pub fn withLag(*_, val: u64): *ClusterPeerInfo {
        _.lag = val;
        return _;
    }

    pub fn eql(other: ClusterPeerInfo): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.current != other.current) { return false; }
        if (_.offline != other.offline) { return false; }
        if (_.active_ns != other.active_ns) { return false; }
        if (_.lag != other.lag) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"current\":")?;
        out.appendSlice(alloc, if (_.current) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"offline\":")?;
        out.appendSlice(alloc, if (_.offline) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active_ns\":")?;
        appendJsonU64(alloc, &out, _.active_ns as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"lag\":")?;
        appendJsonU64(alloc, &out, _.lag as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamClusterInfo {
    pub name: string = "";
    pub leader: string = "";
    pub raft_group: string = "";
    pub replica_count: usize = 1;
    pub leader_since_ns: i64 = 0;

    pub static fn init(): StreamClusterInfo {
        return StreamClusterInfo{};
    }

    pub fn withName(*_, val: string): *StreamClusterInfo {
        _.name = val;
        return _;
    }

    pub fn withLeader(*_, val: string): *StreamClusterInfo {
        _.leader = val;
        return _;
    }

    pub fn withRaftGroup(*_, val: string): *StreamClusterInfo {
        _.raft_group = val;
        return _;
    }

    pub fn withReplicaCount(*_, val: usize): *StreamClusterInfo {
        _.replica_count = val;
        return _;
    }

    pub fn withLeaderSinceNs(*_, val: i64): *StreamClusterInfo {
        _.leader_since_ns = val;
        return _;
    }

    pub fn eql(other: StreamClusterInfo): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.leader, other.leader)) { return false; }
        if (!std.mem.eql(u8, _.raft_group, other.raft_group)) { return false; }
        if (_.replica_count != other.replica_count) { return false; }
        if (_.leader_since_ns != other.leader_since_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leader\":")?;
        appendJsonStr(alloc, &out, _.leader)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"raft_group\":")?;
        appendJsonStr(alloc, &out, _.raft_group)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"replica_count\":")?;
        appendJsonU64(alloc, &out, _.replica_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"leader_since_ns\":")?;
        appendJsonI64(alloc, &out, _.leader_since_ns as i64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct StreamInfoDto {
    pub name: string = "";
    pub created_ns: i64 = 0;
    pub messages: u64 = 0;
    pub bytes: u64 = 0;
    pub first_seq: u64 = 0;
    pub last_seq: u64 = 0;
    pub consumer_count: usize = 0;
    pub num_subjects: usize = 0;
    pub num_deleted: u64 = 0;
    pub sealed: bool = false;
    pub deny_delete: bool = false;
    pub deny_purge: bool = false;
    pub allow_direct: bool = true;
    pub allow_rollup: bool = false;
    pub allow_msg_ttl: bool = false;
    pub allow_atomic_publish: bool = false;

    pub static fn init(): StreamInfoDto {
        return StreamInfoDto{};
    }

    pub fn withName(*_, val: string): *StreamInfoDto {
        _.name = val;
        return _;
    }

    pub fn withCreatedNs(*_, val: i64): *StreamInfoDto {
        _.created_ns = val;
        return _;
    }

    pub fn withMessages(*_, val: u64): *StreamInfoDto {
        _.messages = val;
        return _;
    }

    pub fn withBytes(*_, val: u64): *StreamInfoDto {
        _.bytes = val;
        return _;
    }

    pub fn withFirstSeq(*_, val: u64): *StreamInfoDto {
        _.first_seq = val;
        return _;
    }

    pub fn withLastSeq(*_, val: u64): *StreamInfoDto {
        _.last_seq = val;
        return _;
    }

    pub fn withConsumerCount(*_, val: usize): *StreamInfoDto {
        _.consumer_count = val;
        return _;
    }

    pub fn withNumSubjects(*_, val: usize): *StreamInfoDto {
        _.num_subjects = val;
        return _;
    }

    pub fn withNumDeleted(*_, val: u64): *StreamInfoDto {
        _.num_deleted = val;
        return _;
    }

    pub fn withSealed(*_, val: bool): *StreamInfoDto {
        _.sealed = val;
        return _;
    }

    pub fn withDenyDelete(*_, val: bool): *StreamInfoDto {
        _.deny_delete = val;
        return _;
    }

    pub fn withDenyPurge(*_, val: bool): *StreamInfoDto {
        _.deny_purge = val;
        return _;
    }

    pub fn withAllowDirect(*_, val: bool): *StreamInfoDto {
        _.allow_direct = val;
        return _;
    }

    pub fn withAllowRollup(*_, val: bool): *StreamInfoDto {
        _.allow_rollup = val;
        return _;
    }

    pub fn withAllowMsgTtl(*_, val: bool): *StreamInfoDto {
        _.allow_msg_ttl = val;
        return _;
    }

    pub fn withAllowAtomicPublish(*_, val: bool): *StreamInfoDto {
        _.allow_atomic_publish = val;
        return _;
    }

    pub fn eql(other: StreamInfoDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.created_ns != other.created_ns) { return false; }
        if (_.messages != other.messages) { return false; }
        if (_.bytes != other.bytes) { return false; }
        if (_.first_seq != other.first_seq) { return false; }
        if (_.last_seq != other.last_seq) { return false; }
        if (_.consumer_count != other.consumer_count) { return false; }
        if (_.num_subjects != other.num_subjects) { return false; }
        if (_.num_deleted != other.num_deleted) { return false; }
        if (_.sealed != other.sealed) { return false; }
        if (_.deny_delete != other.deny_delete) { return false; }
        if (_.deny_purge != other.deny_purge) { return false; }
        if (_.allow_direct != other.allow_direct) { return false; }
        if (_.allow_rollup != other.allow_rollup) { return false; }
        if (_.allow_msg_ttl != other.allow_msg_ttl) { return false; }
        if (_.allow_atomic_publish != other.allow_atomic_publish) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"created_ns\":")?;
        appendJsonI64(alloc, &out, _.created_ns as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"messages\":")?;
        appendJsonU64(alloc, &out, _.messages as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes\":")?;
        appendJsonU64(alloc, &out, _.bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"first_seq\":")?;
        appendJsonU64(alloc, &out, _.first_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_seq\":")?;
        appendJsonU64(alloc, &out, _.last_seq as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"consumer_count\":")?;
        appendJsonU64(alloc, &out, _.consumer_count as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_subjects\":")?;
        appendJsonU64(alloc, &out, _.num_subjects as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"num_deleted\":")?;
        appendJsonU64(alloc, &out, _.num_deleted as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sealed\":")?;
        out.appendSlice(alloc, if (_.sealed) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deny_delete\":")?;
        out.appendSlice(alloc, if (_.deny_delete) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"deny_purge\":")?;
        out.appendSlice(alloc, if (_.deny_purge) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_direct\":")?;
        out.appendSlice(alloc, if (_.allow_direct) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_rollup\":")?;
        out.appendSlice(alloc, if (_.allow_rollup) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_msg_ttl\":")?;
        out.appendSlice(alloc, if (_.allow_msg_ttl) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_atomic_publish\":")?;
        out.appendSlice(alloc, if (_.allow_atomic_publish) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

