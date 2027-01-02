// NATS Micro Services Router, Nested Groups, Discovery Protocol ($SRV.*), and Latency Telemetry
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

pub struct ServiceDiscoveryQuery {
    pub verb: string = "PING";
    pub service_name: string = "";
    pub instance_id: string = "";
    pub timeout_ms: u64 = 2000;

    pub static fn init(): ServiceDiscoveryQuery { return ServiceDiscoveryQuery{}; }

    pub fn setVerb(*_, val: string): *ServiceDiscoveryQuery {
        _.verb = val;
        return _;
    }

    pub fn getVerb(): string {
        return _.verb;
    }

    pub fn setServiceName(*_, val: string): *ServiceDiscoveryQuery {
        _.service_name = val;
        return _;
    }

    pub fn getServiceName(): string {
        return _.service_name;
    }

    pub fn setInstanceId(*_, val: string): *ServiceDiscoveryQuery {
        _.instance_id = val;
        return _;
    }

    pub fn getInstanceId(): string {
        return _.instance_id;
    }

    pub fn setTimeoutMs(*_, val: u64): *ServiceDiscoveryQuery {
        _.timeout_ms = val;
        return _;
    }

    pub fn getTimeoutMs(): u64 {
        return _.timeout_ms;
    }

    pub fn reset(*_) {
        _.verb = "PING";
        _.service_name = "";
        _.instance_id = "";
        _.timeout_ms = 2000;
    }

    pub fn eql(other: ServiceDiscoveryQuery): bool {
        if (!std.mem.eql(u8, _.verb, other.verb)) { return false; }
        if (!std.mem.eql(u8, _.service_name, other.service_name)) { return false; }
        if (!std.mem.eql(u8, _.instance_id, other.instance_id)) { return false; }
        if (_.timeout_ms != other.timeout_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"verb\":")?;
        pushJsonStr(alloc, &out, _.verb)?;
        out.appendByte(',')?;
        out.appendSlice("\"service_name\":")?;
        pushJsonStr(alloc, &out, _.service_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"instance_id\":")?;
        pushJsonStr(alloc, &out, _.instance_id)?;
        out.appendByte(',')?;
        out.appendSlice("\"timeout_ms\":")?;
        pushJsonU64(alloc, &out, _.timeout_ms as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceInstanceMeta {
    pub id: string = "";
    pub name: string = "";
    pub version: string = "1.0.0";
    pub description: string = "";
    pub started_rfc3339: string = "";
    pub endpoint_count: usize = 0;
    pub healthy: bool = true;

    pub static fn init(): ServiceInstanceMeta { return ServiceInstanceMeta{}; }

    pub fn setId(*_, val: string): *ServiceInstanceMeta {
        _.id = val;
        return _;
    }

    pub fn getId(): string {
        return _.id;
    }

    pub fn setName(*_, val: string): *ServiceInstanceMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setVersion(*_, val: string): *ServiceInstanceMeta {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn setDescription(*_, val: string): *ServiceInstanceMeta {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn setStartedRfc3339(*_, val: string): *ServiceInstanceMeta {
        _.started_rfc3339 = val;
        return _;
    }

    pub fn getStartedRfc3339(): string {
        return _.started_rfc3339;
    }

    pub fn setEndpointCount(*_, val: usize): *ServiceInstanceMeta {
        _.endpoint_count = val;
        return _;
    }

    pub fn getEndpointCount(): usize {
        return _.endpoint_count;
    }

    pub fn setHealthy(*_, val: bool): *ServiceInstanceMeta {
        _.healthy = val;
        return _;
    }

    pub fn getHealthy(): bool {
        return _.healthy;
    }

    pub fn reset(*_) {
        _.id = "";
        _.name = "";
        _.version = "1.0.0";
        _.description = "";
        _.started_rfc3339 = "";
        _.endpoint_count = 0;
        _.healthy = true;
    }

    pub fn eql(other: ServiceInstanceMeta): bool {
        if (!std.mem.eql(u8, _.id, other.id)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (!std.mem.eql(u8, _.started_rfc3339, other.started_rfc3339)) { return false; }
        if (_.endpoint_count != other.endpoint_count) { return false; }
        if (_.healthy != other.healthy) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"id\":")?;
        pushJsonStr(alloc, &out, _.id)?;
        out.appendByte(',')?;
        out.appendSlice("\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.appendByte(',')?;
        out.appendSlice("\"version\":")?;
        pushJsonStr(alloc, &out, _.version)?;
        out.appendByte(',')?;
        out.appendSlice("\"description\":")?;
        pushJsonStr(alloc, &out, _.description)?;
        out.appendByte(',')?;
        out.appendSlice("\"started_rfc3339\":")?;
        pushJsonStr(alloc, &out, _.started_rfc3339)?;
        out.appendByte(',')?;
        out.appendSlice("\"endpoint_count\":")?;
        pushJsonU64(alloc, &out, _.endpoint_count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"healthy\":")?;
        out.appendSlice(if (_.healthy) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceEndpointRoute {
    pub group_prefix: string = "";
    pub endpoint_name: string = "";
    pub full_subject: string = "";
    pub queue_group: string = "q";
    pub enabled: bool = true;

    pub static fn init(): ServiceEndpointRoute { return ServiceEndpointRoute{}; }

    pub fn setGroupPrefix(*_, val: string): *ServiceEndpointRoute {
        _.group_prefix = val;
        return _;
    }

    pub fn getGroupPrefix(): string {
        return _.group_prefix;
    }

    pub fn setEndpointName(*_, val: string): *ServiceEndpointRoute {
        _.endpoint_name = val;
        return _;
    }

    pub fn getEndpointName(): string {
        return _.endpoint_name;
    }

    pub fn setFullSubject(*_, val: string): *ServiceEndpointRoute {
        _.full_subject = val;
        return _;
    }

    pub fn getFullSubject(): string {
        return _.full_subject;
    }

    pub fn setQueueGroup(*_, val: string): *ServiceEndpointRoute {
        _.queue_group = val;
        return _;
    }

    pub fn getQueueGroup(): string {
        return _.queue_group;
    }

    pub fn setEnabled(*_, val: bool): *ServiceEndpointRoute {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn reset(*_) {
        _.group_prefix = "";
        _.endpoint_name = "";
        _.full_subject = "";
        _.queue_group = "q";
        _.enabled = true;
    }

    pub fn eql(other: ServiceEndpointRoute): bool {
        if (!std.mem.eql(u8, _.group_prefix, other.group_prefix)) { return false; }
        if (!std.mem.eql(u8, _.endpoint_name, other.endpoint_name)) { return false; }
        if (!std.mem.eql(u8, _.full_subject, other.full_subject)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (_.enabled != other.enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"group_prefix\":")?;
        pushJsonStr(alloc, &out, _.group_prefix)?;
        out.appendByte(',')?;
        out.appendSlice("\"endpoint_name\":")?;
        pushJsonStr(alloc, &out, _.endpoint_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"full_subject\":")?;
        pushJsonStr(alloc, &out, _.full_subject)?;
        out.appendByte(',')?;
        out.appendSlice("\"queue_group\":")?;
        pushJsonStr(alloc, &out, _.queue_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"enabled\":")?;
        out.appendSlice(if (_.enabled) "true" else "false")?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceLatencyStats {
    pub endpoint_name: string = "";
    pub count: u64 = 0;
    pub min_ns: u64 = 0;
    pub max_ns: u64 = 0;
    pub sum_ns: u64 = 0;
    pub errors: u64 = 0;

    pub static fn init(): ServiceLatencyStats { return ServiceLatencyStats{}; }

    pub fn setEndpointName(*_, val: string): *ServiceLatencyStats {
        _.endpoint_name = val;
        return _;
    }

    pub fn getEndpointName(): string {
        return _.endpoint_name;
    }

    pub fn setCount(*_, val: u64): *ServiceLatencyStats {
        _.count = val;
        return _;
    }

    pub fn getCount(): u64 {
        return _.count;
    }

    pub fn setMinNs(*_, val: u64): *ServiceLatencyStats {
        _.min_ns = val;
        return _;
    }

    pub fn getMinNs(): u64 {
        return _.min_ns;
    }

    pub fn setMaxNs(*_, val: u64): *ServiceLatencyStats {
        _.max_ns = val;
        return _;
    }

    pub fn getMaxNs(): u64 {
        return _.max_ns;
    }

    pub fn setSumNs(*_, val: u64): *ServiceLatencyStats {
        _.sum_ns = val;
        return _;
    }

    pub fn getSumNs(): u64 {
        return _.sum_ns;
    }

    pub fn setErrors(*_, val: u64): *ServiceLatencyStats {
        _.errors = val;
        return _;
    }

    pub fn getErrors(): u64 {
        return _.errors;
    }

    pub fn reset(*_) {
        _.endpoint_name = "";
        _.count = 0;
        _.min_ns = 0;
        _.max_ns = 0;
        _.sum_ns = 0;
        _.errors = 0;
    }

    pub fn eql(other: ServiceLatencyStats): bool {
        if (!std.mem.eql(u8, _.endpoint_name, other.endpoint_name)) { return false; }
        if (_.count != other.count) { return false; }
        if (_.min_ns != other.min_ns) { return false; }
        if (_.max_ns != other.max_ns) { return false; }
        if (_.sum_ns != other.sum_ns) { return false; }
        if (_.errors != other.errors) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"endpoint_name\":")?;
        pushJsonStr(alloc, &out, _.endpoint_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"count\":")?;
        pushJsonU64(alloc, &out, _.count as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"min_ns\":")?;
        pushJsonU64(alloc, &out, _.min_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"max_ns\":")?;
        pushJsonU64(alloc, &out, _.max_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"sum_ns\":")?;
        pushJsonU64(alloc, &out, _.sum_ns as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"errors\":")?;
        pushJsonU64(alloc, &out, _.errors as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceErrorHeaderDto {
    pub error_message: string = "";
    pub error_code: u16 = 500;
    pub endpoint: string = "";
    pub trace_id: string = "";

    pub static fn init(): ServiceErrorHeaderDto { return ServiceErrorHeaderDto{}; }

    pub fn setErrorMessage(*_, val: string): *ServiceErrorHeaderDto {
        _.error_message = val;
        return _;
    }

    pub fn getErrorMessage(): string {
        return _.error_message;
    }

    pub fn setErrorCode(*_, val: u16): *ServiceErrorHeaderDto {
        _.error_code = val;
        return _;
    }

    pub fn getErrorCode(): u16 {
        return _.error_code;
    }

    pub fn setEndpoint(*_, val: string): *ServiceErrorHeaderDto {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn setTraceId(*_, val: string): *ServiceErrorHeaderDto {
        _.trace_id = val;
        return _;
    }

    pub fn getTraceId(): string {
        return _.trace_id;
    }

    pub fn reset(*_) {
        _.error_message = "";
        _.error_code = 500;
        _.endpoint = "";
        _.trace_id = "";
    }

    pub fn eql(other: ServiceErrorHeaderDto): bool {
        if (!std.mem.eql(u8, _.error_message, other.error_message)) { return false; }
        if (_.error_code != other.error_code) { return false; }
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.trace_id, other.trace_id)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"error_message\":")?;
        pushJsonStr(alloc, &out, _.error_message)?;
        out.appendByte(',')?;
        out.appendSlice("\"error_code\":")?;
        pushJsonU64(alloc, &out, _.error_code as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"endpoint\":")?;
        pushJsonStr(alloc, &out, _.endpoint)?;
        out.appendByte(',')?;
        out.appendSlice("\"trace_id\":")?;
        pushJsonStr(alloc, &out, _.trace_id)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceLifecycleState {
    pub service_name: string = "";
    pub running: bool = false;
    pub draining: bool = false;
    pub stopped: bool = false;
    pub active_handlers: usize = 0;
    pub total_handled: u64 = 0;

    pub static fn init(): ServiceLifecycleState { return ServiceLifecycleState{}; }

    pub fn setServiceName(*_, val: string): *ServiceLifecycleState {
        _.service_name = val;
        return _;
    }

    pub fn getServiceName(): string {
        return _.service_name;
    }

    pub fn setRunning(*_, val: bool): *ServiceLifecycleState {
        _.running = val;
        return _;
    }

    pub fn getRunning(): bool {
        return _.running;
    }

    pub fn setDraining(*_, val: bool): *ServiceLifecycleState {
        _.draining = val;
        return _;
    }

    pub fn getDraining(): bool {
        return _.draining;
    }

    pub fn setStopped(*_, val: bool): *ServiceLifecycleState {
        _.stopped = val;
        return _;
    }

    pub fn getStopped(): bool {
        return _.stopped;
    }

    pub fn setActiveHandlers(*_, val: usize): *ServiceLifecycleState {
        _.active_handlers = val;
        return _;
    }

    pub fn getActiveHandlers(): usize {
        return _.active_handlers;
    }

    pub fn setTotalHandled(*_, val: u64): *ServiceLifecycleState {
        _.total_handled = val;
        return _;
    }

    pub fn getTotalHandled(): u64 {
        return _.total_handled;
    }

    pub fn reset(*_) {
        _.service_name = "";
        _.running = false;
        _.draining = false;
        _.stopped = false;
        _.active_handlers = 0;
        _.total_handled = 0;
    }

    pub fn eql(other: ServiceLifecycleState): bool {
        if (!std.mem.eql(u8, _.service_name, other.service_name)) { return false; }
        if (_.running != other.running) { return false; }
        if (_.draining != other.draining) { return false; }
        if (_.stopped != other.stopped) { return false; }
        if (_.active_handlers != other.active_handlers) { return false; }
        if (_.total_handled != other.total_handled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"service_name\":")?;
        pushJsonStr(alloc, &out, _.service_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"running\":")?;
        out.appendSlice(if (_.running) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"draining\":")?;
        out.appendSlice(if (_.draining) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"stopped\":")?;
        out.appendSlice(if (_.stopped) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"active_handlers\":")?;
        pushJsonU64(alloc, &out, _.active_handlers as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"total_handled\":")?;
        pushJsonU64(alloc, &out, _.total_handled as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceGroupHierarchy {
    pub root_prefix: string = "";
    pub sub_prefix: string = "";
    pub queue_group: string = "q";
    pub depth: usize = 0;

    pub static fn init(): ServiceGroupHierarchy { return ServiceGroupHierarchy{}; }

    pub fn setRootPrefix(*_, val: string): *ServiceGroupHierarchy {
        _.root_prefix = val;
        return _;
    }

    pub fn getRootPrefix(): string {
        return _.root_prefix;
    }

    pub fn setSubPrefix(*_, val: string): *ServiceGroupHierarchy {
        _.sub_prefix = val;
        return _;
    }

    pub fn getSubPrefix(): string {
        return _.sub_prefix;
    }

    pub fn setQueueGroup(*_, val: string): *ServiceGroupHierarchy {
        _.queue_group = val;
        return _;
    }

    pub fn getQueueGroup(): string {
        return _.queue_group;
    }

    pub fn setDepth(*_, val: usize): *ServiceGroupHierarchy {
        _.depth = val;
        return _;
    }

    pub fn getDepth(): usize {
        return _.depth;
    }

    pub fn reset(*_) {
        _.root_prefix = "";
        _.sub_prefix = "";
        _.queue_group = "q";
        _.depth = 0;
    }

    pub fn eql(other: ServiceGroupHierarchy): bool {
        if (!std.mem.eql(u8, _.root_prefix, other.root_prefix)) { return false; }
        if (!std.mem.eql(u8, _.sub_prefix, other.sub_prefix)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (_.depth != other.depth) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"root_prefix\":")?;
        pushJsonStr(alloc, &out, _.root_prefix)?;
        out.appendByte(',')?;
        out.appendSlice("\"sub_prefix\":")?;
        pushJsonStr(alloc, &out, _.sub_prefix)?;
        out.appendByte(',')?;
        out.appendSlice("\"queue_group\":")?;
        pushJsonStr(alloc, &out, _.queue_group)?;
        out.appendByte(',')?;
        out.appendSlice("\"depth\":")?;
        pushJsonU64(alloc, &out, _.depth as u64)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

pub struct ServiceHealthCheck {
    pub service_name: string = "";
    pub instance_id: string = "";
    pub rtt_us: u64 = 0;
    pub reachable: bool = true;
    pub version: string = "1.0.0";

    pub static fn init(): ServiceHealthCheck { return ServiceHealthCheck{}; }

    pub fn setServiceName(*_, val: string): *ServiceHealthCheck {
        _.service_name = val;
        return _;
    }

    pub fn getServiceName(): string {
        return _.service_name;
    }

    pub fn setInstanceId(*_, val: string): *ServiceHealthCheck {
        _.instance_id = val;
        return _;
    }

    pub fn getInstanceId(): string {
        return _.instance_id;
    }

    pub fn setRttUs(*_, val: u64): *ServiceHealthCheck {
        _.rtt_us = val;
        return _;
    }

    pub fn getRttUs(): u64 {
        return _.rtt_us;
    }

    pub fn setReachable(*_, val: bool): *ServiceHealthCheck {
        _.reachable = val;
        return _;
    }

    pub fn getReachable(): bool {
        return _.reachable;
    }

    pub fn setVersion(*_, val: string): *ServiceHealthCheck {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn reset(*_) {
        _.service_name = "";
        _.instance_id = "";
        _.rtt_us = 0;
        _.reachable = true;
        _.version = "1.0.0";
    }

    pub fn eql(other: ServiceHealthCheck): bool {
        if (!std.mem.eql(u8, _.service_name, other.service_name)) { return false; }
        if (!std.mem.eql(u8, _.instance_id, other.instance_id)) { return false; }
        if (_.rtt_us != other.rtt_us) { return false; }
        if (_.reachable != other.reachable) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{')?;
        out.appendSlice("\"service_name\":")?;
        pushJsonStr(alloc, &out, _.service_name)?;
        out.appendByte(',')?;
        out.appendSlice("\"instance_id\":")?;
        pushJsonStr(alloc, &out, _.instance_id)?;
        out.appendByte(',')?;
        out.appendSlice("\"rtt_us\":")?;
        pushJsonU64(alloc, &out, _.rtt_us as u64)?;
        out.appendByte(',')?;
        out.appendSlice("\"reachable\":")?;
        out.appendSlice(if (_.reachable) "true" else "false")?;
        out.appendByte(',')?;
        out.appendSlice("\"version\":")?;
        pushJsonStr(alloc, &out, _.version)?;
        out.appendByte('}')?;
        return out.toOwnedSlice();
    }
}

