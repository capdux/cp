// NATS Micro Services Framework DTOs ($SRV.PING / $SRV.INFO / $SRV.STATS, Groups, Endpoints, Schema)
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

pub struct ServiceConfigDto {
    pub name: string = "";
    pub version: string = "0.0.1";
    pub description: string = "";
    pub queue_group: string = "q";
    pub stats_enabled: bool = true;

    pub static fn init(): ServiceConfigDto {
        return ServiceConfigDto{};
    }

    pub fn withName(*_, val: string): *ServiceConfigDto {
        _.name = val;
        return _;
    }

    pub fn withVersion(*_, val: string): *ServiceConfigDto {
        _.version = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *ServiceConfigDto {
        _.description = val;
        return _;
    }

    pub fn withQueueGroup(*_, val: string): *ServiceConfigDto {
        _.queue_group = val;
        return _;
    }

    pub fn withStatsEnabled(*_, val: bool): *ServiceConfigDto {
        _.stats_enabled = val;
        return _;
    }

    pub fn eql(other: ServiceConfigDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (_.stats_enabled != other.stats_enabled) { return false; }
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
        out.appendSlice("\"version\":")?;
        appendJsonStr(alloc, &out, _.version)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"queue_group\":")?;
        appendJsonStr(alloc, &out, _.queue_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"stats_enabled\":")?;
        out.appendSlice(if (_.stats_enabled) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct EndpointConfigDto {
    pub name: string = "";
    pub subject: string = "";
    pub queue_group: string = "q";
    pub description: string = "";

    pub static fn init(): EndpointConfigDto {
        return EndpointConfigDto{};
    }

    pub fn withName(*_, val: string): *EndpointConfigDto {
        _.name = val;
        return _;
    }

    pub fn withSubject(*_, val: string): *EndpointConfigDto {
        _.subject = val;
        return _;
    }

    pub fn withQueueGroup(*_, val: string): *EndpointConfigDto {
        _.queue_group = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *EndpointConfigDto {
        _.description = val;
        return _;
    }

    pub fn eql(other: EndpointConfigDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
        if (_.subject.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"subject\":")?;
        appendJsonStr(alloc, &out, _.subject)?;
        out.appendByte(',')?;
        out.appendSlice("\"queue_group\":")?;
        appendJsonStr(alloc, &out, _.queue_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceGroupConfig {
    pub name: string = "";
    pub queue_group: string = "q";
    pub prefix: string = "";

    pub static fn init(): ServiceGroupConfig {
        return ServiceGroupConfig{};
    }

    pub fn withName(*_, val: string): *ServiceGroupConfig {
        _.name = val;
        return _;
    }

    pub fn withQueueGroup(*_, val: string): *ServiceGroupConfig {
        _.queue_group = val;
        return _;
    }

    pub fn withPrefix(*_, val: string): *ServiceGroupConfig {
        _.prefix = val;
        return _;
    }

    pub fn eql(other: ServiceGroupConfig): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (!std.mem.eql(u8, _.prefix, other.prefix)) { return false; }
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
        out.appendSlice("\"queue_group\":")?;
        appendJsonStr(alloc, &out, _.queue_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"prefix\":")?;
        appendJsonStr(alloc, &out, _.prefix)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServicePingResponse {
    pub service_type: string = "io.nats.micro.v1.ping_response";
    pub name: string = "";
    pub id: string = "";
    pub version: string = "0.0.1";

    pub static fn init(): ServicePingResponse {
        return ServicePingResponse{};
    }

    pub fn withServiceType(*_, val: string): *ServicePingResponse {
        _.service_type = val;
        return _;
    }

    pub fn withName(*_, val: string): *ServicePingResponse {
        _.name = val;
        return _;
    }

    pub fn withId(*_, val: string): *ServicePingResponse {
        _.id = val;
        return _;
    }

    pub fn withVersion(*_, val: string): *ServicePingResponse {
        _.version = val;
        return _;
    }

    pub fn eql(other: ServicePingResponse): bool {
        if (!std.mem.eql(u8, _.service_type, other.service_type)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.id, other.id)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"service_type\":")?;
        appendJsonStr(alloc, &out, _.service_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"id\":")?;
        appendJsonStr(alloc, &out, _.id)?;
        out.appendByte(',')?;
        out.appendSlice("\"version\":")?;
        appendJsonStr(alloc, &out, _.version)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceInfoResponse {
    pub service_type: string = "io.nats.micro.v1.info_response";
    pub name: string = "";
    pub id: string = "";
    pub version: string = "0.0.1";
    pub description: string = "";
    pub endpoint_count: usize = 0;

    pub static fn init(): ServiceInfoResponse {
        return ServiceInfoResponse{};
    }

    pub fn withServiceType(*_, val: string): *ServiceInfoResponse {
        _.service_type = val;
        return _;
    }

    pub fn withName(*_, val: string): *ServiceInfoResponse {
        _.name = val;
        return _;
    }

    pub fn withId(*_, val: string): *ServiceInfoResponse {
        _.id = val;
        return _;
    }

    pub fn withVersion(*_, val: string): *ServiceInfoResponse {
        _.version = val;
        return _;
    }

    pub fn withDescription(*_, val: string): *ServiceInfoResponse {
        _.description = val;
        return _;
    }

    pub fn withEndpointCount(*_, val: usize): *ServiceInfoResponse {
        _.endpoint_count = val;
        return _;
    }

    pub fn eql(other: ServiceInfoResponse): bool {
        if (!std.mem.eql(u8, _.service_type, other.service_type)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.id, other.id)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.endpoint_count != other.endpoint_count) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"service_type\":")?;
        appendJsonStr(alloc, &out, _.service_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"id\":")?;
        appendJsonStr(alloc, &out, _.id)?;
        out.appendByte(',')?;
        out.appendSlice("\"version\":")?;
        appendJsonStr(alloc, &out, _.version)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        appendJsonStr(alloc, &out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"endpoint_count\":")?;
        appendJsonU64(alloc, &out, _.endpoint_count as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct EndpointStatsDto {
    pub name: string = "";
    pub subject: string = "";
    pub queue_group: string = "q";
    pub num_requests: u64 = 0;
    pub num_errors: u64 = 0;
    pub last_error: string = "";
    pub processing_time_ns: u64 = 0;
    pub average_processing_time_ns: u64 = 0;

    pub static fn init(): EndpointStatsDto {
        return EndpointStatsDto{};
    }

    pub fn withName(*_, val: string): *EndpointStatsDto {
        _.name = val;
        return _;
    }

    pub fn withSubject(*_, val: string): *EndpointStatsDto {
        _.subject = val;
        return _;
    }

    pub fn withQueueGroup(*_, val: string): *EndpointStatsDto {
        _.queue_group = val;
        return _;
    }

    pub fn withNumRequests(*_, val: u64): *EndpointStatsDto {
        _.num_requests = val;
        return _;
    }

    pub fn withNumErrors(*_, val: u64): *EndpointStatsDto {
        _.num_errors = val;
        return _;
    }

    pub fn withLastError(*_, val: string): *EndpointStatsDto {
        _.last_error = val;
        return _;
    }

    pub fn withProcessingTimeNs(*_, val: u64): *EndpointStatsDto {
        _.processing_time_ns = val;
        return _;
    }

    pub fn withAverageProcessingTimeNs(*_, val: u64): *EndpointStatsDto {
        _.average_processing_time_ns = val;
        return _;
    }

    pub fn eql(other: EndpointStatsDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (_.num_requests != other.num_requests) { return false; }
        if (_.num_errors != other.num_errors) { return false; }
        if (!std.mem.eql(u8, _.last_error, other.last_error)) { return false; }
        if (_.processing_time_ns != other.processing_time_ns) { return false; }
        if (_.average_processing_time_ns != other.average_processing_time_ns) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
        if (_.subject.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"subject\":")?;
        appendJsonStr(alloc, &out, _.subject)?;
        out.appendByte(',')?;
        out.appendSlice("\"queue_group\":")?;
        appendJsonStr(alloc, &out, _.queue_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"num_requests\":")?;
        appendJsonU64(alloc, &out, _.num_requests as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"num_errors\":")?;
        appendJsonU64(alloc, &out, _.num_errors as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"last_error\":")?;
        appendJsonStr(alloc, &out, _.last_error)?;
        out.appendByte(',')?;
        out.appendSlice("\"processing_time_ns\":")?;
        appendJsonU64(alloc, &out, _.processing_time_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"average_processing_time_ns\":")?;
        appendJsonU64(alloc, &out, _.average_processing_time_ns as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceStatsResponse {
    pub service_type: string = "io.nats.micro.v1.stats_response";
    pub name: string = "";
    pub id: string = "";
    pub version: string = "0.0.1";
    pub started_ns: i64 = 0;
    pub total_requests: u64 = 0;
    pub total_errors: u64 = 0;

    pub static fn init(): ServiceStatsResponse {
        return ServiceStatsResponse{};
    }

    pub fn withServiceType(*_, val: string): *ServiceStatsResponse {
        _.service_type = val;
        return _;
    }

    pub fn withName(*_, val: string): *ServiceStatsResponse {
        _.name = val;
        return _;
    }

    pub fn withId(*_, val: string): *ServiceStatsResponse {
        _.id = val;
        return _;
    }

    pub fn withVersion(*_, val: string): *ServiceStatsResponse {
        _.version = val;
        return _;
    }

    pub fn withStartedNs(*_, val: i64): *ServiceStatsResponse {
        _.started_ns = val;
        return _;
    }

    pub fn withTotalRequests(*_, val: u64): *ServiceStatsResponse {
        _.total_requests = val;
        return _;
    }

    pub fn withTotalErrors(*_, val: u64): *ServiceStatsResponse {
        _.total_errors = val;
        return _;
    }

    pub fn eql(other: ServiceStatsResponse): bool {
        if (!std.mem.eql(u8, _.service_type, other.service_type)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.id, other.id)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (_.started_ns != other.started_ns) { return false; }
        if (_.total_requests != other.total_requests) { return false; }
        if (_.total_errors != other.total_errors) { return false; }
        return true;
    }

    pub fn validate(): !void {
        if (_.name.len == 0) { return NatsErr.InvalidSubject; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"service_type\":")?;
        appendJsonStr(alloc, &out, _.service_type)?;
        out.appendByte(',')?;
        out.appendSlice("\"name\":")?;
        appendJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"id\":")?;
        appendJsonStr(alloc, &out, _.id)?;
        out.appendByte(',')?;
        out.appendSlice("\"version\":")?;
        appendJsonStr(alloc, &out, _.version)?;
        out.appendByte(',')?;
        out.appendSlice("\"started_ns\":")?;
        appendJsonI64(alloc, &out, _.started_ns as i64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_requests\":")?;
        appendJsonU64(alloc, &out, _.total_requests as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_errors\":")?;
        appendJsonU64(alloc, &out, _.total_errors as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

