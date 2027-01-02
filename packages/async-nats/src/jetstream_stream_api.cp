// JetStream Stream API DTOs, Builders, Validators, and JSON Codecs (ported from jetstream/stream.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { NatsErr } from "./errors.cp";

fn appendJsonStr(alloc: std.mem.Allocator, out: *OwnedBytes, s: string): !void {
    * = alloc;
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice("\\\"")?; }
        else if (c == '\\') { out.appendSlice("\\\\")?; }
        else if (c == '\n') { out.appendSlice("\\n")?; }
        else if (c == '\r') { out.appendSlice("\\r")?; }
        else if (c == '\t') { out.appendSlice("\\t")?; }
        else { out.appendByte(c)?; }
        i += 1;
    }
    out.appendByte('"')?;
}

fn appendJsonI64(alloc: std.mem.Allocator, out: *OwnedBytes, v: i64): !void {
    * = alloc;
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(s)?;
}

fn appendJsonU64(alloc: std.mem.Allocator, out: *OwnedBytes, v: u64): !void {
    * = alloc;
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(s)?;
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"cluster\":")?;
        appendJsonStr(alloc, &out, _.cluster)?;
        out.appendByte(',')?;
        out.appendSlice("\"tag_primary\":")?;
        appendJsonStr(alloc, &out, _.tag_primary)?;
        out.appendByte(',')?;
        out.appendSlice("\"tag_secondary\":")?;
        appendJsonStr(alloc, &out, _.tag_secondary)?;
        out.appendByte(',')?;
        out.appendSlice("\"region\":")?;
        appendJsonStr(alloc, &out, _.region)?;
        out.appendByte(',')?;
        out.appendSlice("\"zone\":")?;
        appendJsonStr(alloc, &out, _.zone)?;
        out.appendByte(',')?;
        out.appendSlice("\"prefer_local\":")?;
        out.appendSlice(if (_.prefer_local) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"api_prefix\":")?;
        appendJsonStr(alloc, &out, _.api_prefix)?;
        out.appendByte(',')?;
        out.appendSlice("\"deliver_prefix\":")?;
        appendJsonStr(alloc, &out, _.deliver_prefix)?;
        out.appendByte(',')?;
        out.appendSlice("\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.appendByte(',')?;
        out.appendSlice("\"account\":")?;
        appendJsonStr(alloc, &out, _.account)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source_name\":")?;
        appendJsonStr(alloc, &out, _.source_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"opt_start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.opt_start_time_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.appendByte(',')?;
        out.appendSlice("\"external_api\":")?;
        appendJsonStr(alloc, &out, _.external_api)?;
        out.appendByte(',')?;
        out.appendSlice("\"external_deliver\":")?;
        appendJsonStr(alloc, &out, _.external_deliver)?;
        out.appendByte(',')?;
        out.appendSlice("\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.appendByte(',')?;
        out.appendSlice("\"subject_transform_src\":")?;
        appendJsonStr(alloc, &out, _.subject_transform_src)?;
        out.appendByte(',')?;
        out.appendSlice("\"subject_transform_dest\":")?;
        appendJsonStr(alloc, &out, _.subject_transform_dest)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source_name\":")?;
        appendJsonStr(alloc, &out, _.source_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"opt_start_seq\":")?;
        appendJsonU64(alloc, &out, _.opt_start_seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"opt_start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.opt_start_time_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"filter_subject\":")?;
        appendJsonStr(alloc, &out, _.filter_subject)?;
        out.appendByte(',')?;
        out.appendSlice("\"external_api\":")?;
        appendJsonStr(alloc, &out, _.external_api)?;
        out.appendByte(',')?;
        out.appendSlice("\"external_deliver\":")?;
        appendJsonStr(alloc, &out, _.external_deliver)?;
        out.appendByte(',')?;
        out.appendSlice("\"domain\":")?;
        appendJsonStr(alloc, &out, _.domain)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_pending\":")?;
        appendJsonU64(alloc, &out, _.max_pending as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source\":")?;
        appendJsonStr(alloc, &out, _.source)?;
        out.appendByte(',')?;
        out.appendSlice("\"destination\":")?;
        appendJsonStr(alloc, &out, _.destination)?;
        out.appendByte(',')?;
        out.appendSlice("\"headers_only\":")?;
        out.appendSlice(if (_.headers_only) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"source\":")?;
        appendJsonStr(alloc, &out, _.source)?;
        out.appendByte(',')?;
        out.appendSlice("\"destination\":")?;
        appendJsonStr(alloc, &out, _.destination)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"inactive_threshold_ns\":")?;
        appendJsonU64(alloc, &out, _.inactive_threshold_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_ack_pending\":")?;
        appendJsonI64(alloc, &out, _.max_ack_pending as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_deliver\":")?;
        appendJsonI64(alloc, &out, _.max_deliver as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_waiting\":")?;
        appendJsonI64(alloc, &out, _.max_waiting as i64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"filter\":")?;
        appendJsonStr(alloc, &out, _.filter)?;
        out.appendByte(',')?;
        out.appendSlice("\"seq\":")?;
        appendJsonU64(alloc, &out, _.seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"keep\":")?;
        appendJsonU64(alloc, &out, _.keep as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"success\":")?;
        out.appendSlice(if (_.success) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"purged\":")?;
        appendJsonU64(alloc, &out, _.purged as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"seq\":")?;
        appendJsonU64(alloc, &out, _.seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"no_erase\":")?;
        out.appendSlice(if (_.no_erase) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"success\":")?;
        out.appendSlice(if (_.success) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"seq\":")?;
        appendJsonU64(alloc, &out, _.seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"last_by_subj\":")?;
        appendJsonStr(alloc, &out, _.last_by_subj)?;
        out.appendByte(',')?;
        out.appendSlice("\"next_by_subj\":")?;
        appendJsonStr(alloc, &out, _.next_by_subj)?;
        out.appendByte(',')?;
        out.appendSlice("\"batch\":")?;
        appendJsonU64(alloc, &out, _.batch as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_bytes\":")?;
        appendJsonU64(alloc, &out, _.max_bytes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"start_time_ns\":")?;
        appendJsonI64(alloc, &out, _.start_time_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"up_to_seq\":")?;
        appendJsonU64(alloc, &out, _.up_to_seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"multi_last\":")?;
        out.appendSlice(if (_.multi_last) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"current\":")?;
        out.appendSlice(if (_.current) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"offline\":")?;
        out.appendSlice(if (_.offline) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"active_ns\":")?;
        appendJsonU64(alloc, &out, _.active_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"lag\":")?;
        appendJsonU64(alloc, &out, _.lag as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"leader\":")?;
        appendJsonStr(alloc, &out, _.leader)?;
        out.appendByte(',')?;
        out.appendSlice("\"raft_group\":")?;
        appendJsonStr(alloc, &out, _.raft_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"replica_count\":")?;
        appendJsonU64(alloc, &out, _.replica_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"leader_since_ns\":")?;
        appendJsonI64(alloc, &out, _.leader_since_ns as i64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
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
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"created_ns\":")?;
        appendJsonI64(alloc, &out, _.created_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"messages\":")?;
        appendJsonU64(alloc, &out, _.messages as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"bytes\":")?;
        appendJsonU64(alloc, &out, _.bytes as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"first_seq\":")?;
        appendJsonU64(alloc, &out, _.first_seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"last_seq\":")?;
        appendJsonU64(alloc, &out, _.last_seq as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"consumer_count\":")?;
        appendJsonU64(alloc, &out, _.consumer_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"num_subjects\":")?;
        appendJsonU64(alloc, &out, _.num_subjects as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"num_deleted\":")?;
        appendJsonU64(alloc, &out, _.num_deleted as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"sealed\":")?;
        out.appendSlice(if (_.sealed) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"deny_delete\":")?;
        out.appendSlice(if (_.deny_delete) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"deny_purge\":")?;
        out.appendSlice(if (_.deny_purge) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"allow_direct\":")?;
        out.appendSlice(if (_.allow_direct) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"allow_rollup\":")?;
        out.appendSlice(if (_.allow_rollup) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"allow_msg_ttl\":")?;
        out.appendSlice(if (_.allow_msg_ttl) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"allow_atomic_publish\":")?;
        out.appendSlice(if (_.allow_atomic_publish) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

