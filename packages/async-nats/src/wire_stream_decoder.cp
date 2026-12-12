// Incremental NATS TCP Wire Stream Decoder, RFC 6455 WebSocket Framer, and Protocol Telemetry
const std = @import("std");
import { NatsErr } from "./errors.cp";

fn pushJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice(alloc, "\\\"")?; }
        else if (c == '\\') { out.appendSlice(alloc, "\\\\")?; }
        else if (c == '\n') { out.appendSlice(alloc, "\\n")?; }
        else if (c == '\r') { out.appendSlice(alloc, "\\r")?; }
        else { out.append(alloc, c)?; }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn pushJsonU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushJsonI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct WsFrameHeader {
    pub fin: bool = true;
    pub opcode: u8 = 2;
    pub masked: bool = true;
    pub payload_len: u64 = 0;
    pub mask_key: u32 = 0;
    pub header_len: usize = 2;

    pub static fn init(): WsFrameHeader { return WsFrameHeader{}; }

    pub fn setFin(*_, val: bool): *WsFrameHeader {
        _.fin = val;
        return _;
    }

    pub fn getFin(): bool {
        return _.fin;
    }

    pub fn setOpcode(*_, val: u8): *WsFrameHeader {
        _.opcode = val;
        return _;
    }

    pub fn getOpcode(): u8 {
        return _.opcode;
    }

    pub fn setMasked(*_, val: bool): *WsFrameHeader {
        _.masked = val;
        return _;
    }

    pub fn getMasked(): bool {
        return _.masked;
    }

    pub fn setPayloadLen(*_, val: u64): *WsFrameHeader {
        _.payload_len = val;
        return _;
    }

    pub fn getPayloadLen(): u64 {
        return _.payload_len;
    }

    pub fn setMaskKey(*_, val: u32): *WsFrameHeader {
        _.mask_key = val;
        return _;
    }

    pub fn getMaskKey(): u32 {
        return _.mask_key;
    }

    pub fn setHeaderLen(*_, val: usize): *WsFrameHeader {
        _.header_len = val;
        return _;
    }

    pub fn getHeaderLen(): usize {
        return _.header_len;
    }

    pub fn reset(*_) {
        _.fin = true;
        _.opcode = 2;
        _.masked = true;
        _.payload_len = 0;
        _.mask_key = 0;
        _.header_len = 2;
    }

    pub fn eql(other: WsFrameHeader): bool {
        if (_.fin != other.fin) { return false; }
        if (_.opcode != other.opcode) { return false; }
        if (_.masked != other.masked) { return false; }
        if (_.payload_len != other.payload_len) { return false; }
        if (_.mask_key != other.mask_key) { return false; }
        if (_.header_len != other.header_len) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"fin\":")?;
        out.appendSlice(alloc, if (_.fin) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"opcode\":")?;
        pushJsonU64(alloc, &out, _.opcode as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"masked\":")?;
        out.appendSlice(alloc, if (_.masked) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"payload_len\":")?;
        pushJsonU64(alloc, &out, _.payload_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"mask_key\":")?;
        pushJsonU64(alloc, &out, _.mask_key as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"header_len\":")?;
        pushJsonU64(alloc, &out, _.header_len as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WireParseMetrics {
    pub info_frames: u64 = 0;
    pub msg_frames: u64 = 0;
    pub hmsg_frames: u64 = 0;
    pub ping_frames: u64 = 0;
    pub pong_frames: u64 = 0;
    pub ok_frames: u64 = 0;
    pub err_frames: u64 = 0;
    pub bytes_consumed: u64 = 0;
    pub partial_waits: u64 = 0;

    pub static fn init(): WireParseMetrics { return WireParseMetrics{}; }

    pub fn setInfoFrames(*_, val: u64): *WireParseMetrics {
        _.info_frames = val;
        return _;
    }

    pub fn getInfoFrames(): u64 {
        return _.info_frames;
    }

    pub fn setMsgFrames(*_, val: u64): *WireParseMetrics {
        _.msg_frames = val;
        return _;
    }

    pub fn getMsgFrames(): u64 {
        return _.msg_frames;
    }

    pub fn setHmsgFrames(*_, val: u64): *WireParseMetrics {
        _.hmsg_frames = val;
        return _;
    }

    pub fn getHmsgFrames(): u64 {
        return _.hmsg_frames;
    }

    pub fn setPingFrames(*_, val: u64): *WireParseMetrics {
        _.ping_frames = val;
        return _;
    }

    pub fn getPingFrames(): u64 {
        return _.ping_frames;
    }

    pub fn setPongFrames(*_, val: u64): *WireParseMetrics {
        _.pong_frames = val;
        return _;
    }

    pub fn getPongFrames(): u64 {
        return _.pong_frames;
    }

    pub fn setOkFrames(*_, val: u64): *WireParseMetrics {
        _.ok_frames = val;
        return _;
    }

    pub fn getOkFrames(): u64 {
        return _.ok_frames;
    }

    pub fn setErrFrames(*_, val: u64): *WireParseMetrics {
        _.err_frames = val;
        return _;
    }

    pub fn getErrFrames(): u64 {
        return _.err_frames;
    }

    pub fn setBytesConsumed(*_, val: u64): *WireParseMetrics {
        _.bytes_consumed = val;
        return _;
    }

    pub fn getBytesConsumed(): u64 {
        return _.bytes_consumed;
    }

    pub fn setPartialWaits(*_, val: u64): *WireParseMetrics {
        _.partial_waits = val;
        return _;
    }

    pub fn getPartialWaits(): u64 {
        return _.partial_waits;
    }

    pub fn reset(*_) {
        _.info_frames = 0;
        _.msg_frames = 0;
        _.hmsg_frames = 0;
        _.ping_frames = 0;
        _.pong_frames = 0;
        _.ok_frames = 0;
        _.err_frames = 0;
        _.bytes_consumed = 0;
        _.partial_waits = 0;
    }

    pub fn eql(other: WireParseMetrics): bool {
        if (_.info_frames != other.info_frames) { return false; }
        if (_.msg_frames != other.msg_frames) { return false; }
        if (_.hmsg_frames != other.hmsg_frames) { return false; }
        if (_.ping_frames != other.ping_frames) { return false; }
        if (_.pong_frames != other.pong_frames) { return false; }
        if (_.ok_frames != other.ok_frames) { return false; }
        if (_.err_frames != other.err_frames) { return false; }
        if (_.bytes_consumed != other.bytes_consumed) { return false; }
        if (_.partial_waits != other.partial_waits) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"info_frames\":")?;
        pushJsonU64(alloc, &out, _.info_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"msg_frames\":")?;
        pushJsonU64(alloc, &out, _.msg_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hmsg_frames\":")?;
        pushJsonU64(alloc, &out, _.hmsg_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ping_frames\":")?;
        pushJsonU64(alloc, &out, _.ping_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pong_frames\":")?;
        pushJsonU64(alloc, &out, _.pong_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ok_frames\":")?;
        pushJsonU64(alloc, &out, _.ok_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"err_frames\":")?;
        pushJsonU64(alloc, &out, _.err_frames as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes_consumed\":")?;
        pushJsonU64(alloc, &out, _.bytes_consumed as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"partial_waits\":")?;
        pushJsonU64(alloc, &out, _.partial_waits as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WireEncodeMetrics {
    pub connect_ops: u64 = 0;
    pub pub_ops: u64 = 0;
    pub hpub_ops: u64 = 0;
    pub sub_ops: u64 = 0;
    pub unsub_ops: u64 = 0;
    pub ping_ops: u64 = 0;
    pub pong_ops: u64 = 0;
    pub bytes_written: u64 = 0;
    pub flushes: u64 = 0;

    pub static fn init(): WireEncodeMetrics { return WireEncodeMetrics{}; }

    pub fn setConnectOps(*_, val: u64): *WireEncodeMetrics {
        _.connect_ops = val;
        return _;
    }

    pub fn getConnectOps(): u64 {
        return _.connect_ops;
    }

    pub fn setPubOps(*_, val: u64): *WireEncodeMetrics {
        _.pub_ops = val;
        return _;
    }

    pub fn getPubOps(): u64 {
        return _.pub_ops;
    }

    pub fn setHpubOps(*_, val: u64): *WireEncodeMetrics {
        _.hpub_ops = val;
        return _;
    }

    pub fn getHpubOps(): u64 {
        return _.hpub_ops;
    }

    pub fn setSubOps(*_, val: u64): *WireEncodeMetrics {
        _.sub_ops = val;
        return _;
    }

    pub fn getSubOps(): u64 {
        return _.sub_ops;
    }

    pub fn setUnsubOps(*_, val: u64): *WireEncodeMetrics {
        _.unsub_ops = val;
        return _;
    }

    pub fn getUnsubOps(): u64 {
        return _.unsub_ops;
    }

    pub fn setPingOps(*_, val: u64): *WireEncodeMetrics {
        _.ping_ops = val;
        return _;
    }

    pub fn getPingOps(): u64 {
        return _.ping_ops;
    }

    pub fn setPongOps(*_, val: u64): *WireEncodeMetrics {
        _.pong_ops = val;
        return _;
    }

    pub fn getPongOps(): u64 {
        return _.pong_ops;
    }

    pub fn setBytesWritten(*_, val: u64): *WireEncodeMetrics {
        _.bytes_written = val;
        return _;
    }

    pub fn getBytesWritten(): u64 {
        return _.bytes_written;
    }

    pub fn setFlushes(*_, val: u64): *WireEncodeMetrics {
        _.flushes = val;
        return _;
    }

    pub fn getFlushes(): u64 {
        return _.flushes;
    }

    pub fn reset(*_) {
        _.connect_ops = 0;
        _.pub_ops = 0;
        _.hpub_ops = 0;
        _.sub_ops = 0;
        _.unsub_ops = 0;
        _.ping_ops = 0;
        _.pong_ops = 0;
        _.bytes_written = 0;
        _.flushes = 0;
    }

    pub fn eql(other: WireEncodeMetrics): bool {
        if (_.connect_ops != other.connect_ops) { return false; }
        if (_.pub_ops != other.pub_ops) { return false; }
        if (_.hpub_ops != other.hpub_ops) { return false; }
        if (_.sub_ops != other.sub_ops) { return false; }
        if (_.unsub_ops != other.unsub_ops) { return false; }
        if (_.ping_ops != other.ping_ops) { return false; }
        if (_.pong_ops != other.pong_ops) { return false; }
        if (_.bytes_written != other.bytes_written) { return false; }
        if (_.flushes != other.flushes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"connect_ops\":")?;
        pushJsonU64(alloc, &out, _.connect_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pub_ops\":")?;
        pushJsonU64(alloc, &out, _.pub_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hpub_ops\":")?;
        pushJsonU64(alloc, &out, _.hpub_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sub_ops\":")?;
        pushJsonU64(alloc, &out, _.sub_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"unsub_ops\":")?;
        pushJsonU64(alloc, &out, _.unsub_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ping_ops\":")?;
        pushJsonU64(alloc, &out, _.ping_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pong_ops\":")?;
        pushJsonU64(alloc, &out, _.pong_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bytes_written\":")?;
        pushJsonU64(alloc, &out, _.bytes_written as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flushes\":")?;
        pushJsonU64(alloc, &out, _.flushes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ServerInfoDto {
    pub server_id: string = "";
    pub server_name: string = "";
    pub version: string = "2.10.0";
    pub proto: i32 = 1;
    pub go_version: string = "";
    pub host: string = "0.0.0.0";
    pub port: u16 = 4222;
    pub headers: bool = true;
    pub max_payload: usize = 1048576;
    pub client_id: u64 = 0;
    pub client_ip: string = "";
    pub cluster: string = "";
    pub jetstream: bool = true;
    pub tls_required: bool = false;
    pub tls_available: bool = false;
    pub tls_verify: bool = false;
    pub auth_required: bool = false;
    pub ldm: bool = false;
    pub nonce: string = "";
    pub domain: string = "";

    pub static fn init(): ServerInfoDto { return ServerInfoDto{}; }

    pub fn setServerId(*_, val: string): *ServerInfoDto {
        _.server_id = val;
        return _;
    }

    pub fn getServerId(): string {
        return _.server_id;
    }

    pub fn setServerName(*_, val: string): *ServerInfoDto {
        _.server_name = val;
        return _;
    }

    pub fn getServerName(): string {
        return _.server_name;
    }

    pub fn setVersion(*_, val: string): *ServerInfoDto {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn setProto(*_, val: i32): *ServerInfoDto {
        _.proto = val;
        return _;
    }

    pub fn getProto(): i32 {
        return _.proto;
    }

    pub fn setGoVersion(*_, val: string): *ServerInfoDto {
        _.go_version = val;
        return _;
    }

    pub fn getGoVersion(): string {
        return _.go_version;
    }

    pub fn setHost(*_, val: string): *ServerInfoDto {
        _.host = val;
        return _;
    }

    pub fn getHost(): string {
        return _.host;
    }

    pub fn setPort(*_, val: u16): *ServerInfoDto {
        _.port = val;
        return _;
    }

    pub fn getPort(): u16 {
        return _.port;
    }

    pub fn setHeaders(*_, val: bool): *ServerInfoDto {
        _.headers = val;
        return _;
    }

    pub fn getHeaders(): bool {
        return _.headers;
    }

    pub fn setMaxPayload(*_, val: usize): *ServerInfoDto {
        _.max_payload = val;
        return _;
    }

    pub fn getMaxPayload(): usize {
        return _.max_payload;
    }

    pub fn setClientId(*_, val: u64): *ServerInfoDto {
        _.client_id = val;
        return _;
    }

    pub fn getClientId(): u64 {
        return _.client_id;
    }

    pub fn setClientIp(*_, val: string): *ServerInfoDto {
        _.client_ip = val;
        return _;
    }

    pub fn getClientIp(): string {
        return _.client_ip;
    }

    pub fn setCluster(*_, val: string): *ServerInfoDto {
        _.cluster = val;
        return _;
    }

    pub fn getCluster(): string {
        return _.cluster;
    }

    pub fn setJetstream(*_, val: bool): *ServerInfoDto {
        _.jetstream = val;
        return _;
    }

    pub fn getJetstream(): bool {
        return _.jetstream;
    }

    pub fn setTlsRequired(*_, val: bool): *ServerInfoDto {
        _.tls_required = val;
        return _;
    }

    pub fn getTlsRequired(): bool {
        return _.tls_required;
    }

    pub fn setTlsAvailable(*_, val: bool): *ServerInfoDto {
        _.tls_available = val;
        return _;
    }

    pub fn getTlsAvailable(): bool {
        return _.tls_available;
    }

    pub fn setTlsVerify(*_, val: bool): *ServerInfoDto {
        _.tls_verify = val;
        return _;
    }

    pub fn getTlsVerify(): bool {
        return _.tls_verify;
    }

    pub fn setAuthRequired(*_, val: bool): *ServerInfoDto {
        _.auth_required = val;
        return _;
    }

    pub fn getAuthRequired(): bool {
        return _.auth_required;
    }

    pub fn setLdm(*_, val: bool): *ServerInfoDto {
        _.ldm = val;
        return _;
    }

    pub fn getLdm(): bool {
        return _.ldm;
    }

    pub fn setNonce(*_, val: string): *ServerInfoDto {
        _.nonce = val;
        return _;
    }

    pub fn getNonce(): string {
        return _.nonce;
    }

    pub fn setDomain(*_, val: string): *ServerInfoDto {
        _.domain = val;
        return _;
    }

    pub fn getDomain(): string {
        return _.domain;
    }

    pub fn reset(*_) {
        _.server_id = "";
        _.server_name = "";
        _.version = "2.10.0";
        _.proto = 1;
        _.go_version = "";
        _.host = "0.0.0.0";
        _.port = 4222;
        _.headers = true;
        _.max_payload = 1048576;
        _.client_id = 0;
        _.client_ip = "";
        _.cluster = "";
        _.jetstream = true;
        _.tls_required = false;
        _.tls_available = false;
        _.tls_verify = false;
        _.auth_required = false;
        _.ldm = false;
        _.nonce = "";
        _.domain = "";
    }

    pub fn eql(other: ServerInfoDto): bool {
        if (!std.mem.eql(u8, _.server_id, other.server_id)) { return false; }
        if (!std.mem.eql(u8, _.server_name, other.server_name)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (_.proto != other.proto) { return false; }
        if (!std.mem.eql(u8, _.go_version, other.go_version)) { return false; }
        if (!std.mem.eql(u8, _.host, other.host)) { return false; }
        if (_.port != other.port) { return false; }
        if (_.headers != other.headers) { return false; }
        if (_.max_payload != other.max_payload) { return false; }
        if (_.client_id != other.client_id) { return false; }
        if (!std.mem.eql(u8, _.client_ip, other.client_ip)) { return false; }
        if (!std.mem.eql(u8, _.cluster, other.cluster)) { return false; }
        if (_.jetstream != other.jetstream) { return false; }
        if (_.tls_required != other.tls_required) { return false; }
        if (_.tls_available != other.tls_available) { return false; }
        if (_.tls_verify != other.tls_verify) { return false; }
        if (_.auth_required != other.auth_required) { return false; }
        if (_.ldm != other.ldm) { return false; }
        if (!std.mem.eql(u8, _.nonce, other.nonce)) { return false; }
        if (!std.mem.eql(u8, _.domain, other.domain)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"server_id\":")?;
        pushJsonStr(alloc, &out, _.server_id)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"server_name\":")?;
        pushJsonStr(alloc, &out, _.server_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushJsonStr(alloc, &out, _.version)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"proto\":")?;
        pushJsonI64(alloc, &out, _.proto as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"go_version\":")?;
        pushJsonStr(alloc, &out, _.go_version)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"host\":")?;
        pushJsonStr(alloc, &out, _.host)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"port\":")?;
        pushJsonU64(alloc, &out, _.port as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"headers\":")?;
        out.appendSlice(alloc, if (_.headers) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_payload\":")?;
        pushJsonU64(alloc, &out, _.max_payload as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_id\":")?;
        pushJsonU64(alloc, &out, _.client_id as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"client_ip\":")?;
        pushJsonStr(alloc, &out, _.client_ip)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cluster\":")?;
        pushJsonStr(alloc, &out, _.cluster)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"jetstream\":")?;
        out.appendSlice(alloc, if (_.jetstream) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tls_required\":")?;
        out.appendSlice(alloc, if (_.tls_required) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tls_available\":")?;
        out.appendSlice(alloc, if (_.tls_available) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tls_verify\":")?;
        out.appendSlice(alloc, if (_.tls_verify) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"auth_required\":")?;
        out.appendSlice(alloc, if (_.auth_required) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"ldm\":")?;
        out.appendSlice(alloc, if (_.ldm) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"nonce\":")?;
        pushJsonStr(alloc, &out, _.nonce)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"domain\":")?;
        pushJsonStr(alloc, &out, _.domain)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct WriteQueueConfig {
    pub capacity_bytes: usize = 1048576;
    pub flush_threshold_bytes: usize = 32768;
    pub max_batch_ops: usize = 256;
    pub coalesce_writes: bool = true;
    pub tcp_nodelay: bool = true;
    pub keepalive_secs: u64 = 30;

    pub static fn init(): WriteQueueConfig { return WriteQueueConfig{}; }

    pub fn setCapacityBytes(*_, val: usize): *WriteQueueConfig {
        _.capacity_bytes = val;
        return _;
    }

    pub fn getCapacityBytes(): usize {
        return _.capacity_bytes;
    }

    pub fn setFlushThresholdBytes(*_, val: usize): *WriteQueueConfig {
        _.flush_threshold_bytes = val;
        return _;
    }

    pub fn getFlushThresholdBytes(): usize {
        return _.flush_threshold_bytes;
    }

    pub fn setMaxBatchOps(*_, val: usize): *WriteQueueConfig {
        _.max_batch_ops = val;
        return _;
    }

    pub fn getMaxBatchOps(): usize {
        return _.max_batch_ops;
    }

    pub fn setCoalesceWrites(*_, val: bool): *WriteQueueConfig {
        _.coalesce_writes = val;
        return _;
    }

    pub fn getCoalesceWrites(): bool {
        return _.coalesce_writes;
    }

    pub fn setTcpNodelay(*_, val: bool): *WriteQueueConfig {
        _.tcp_nodelay = val;
        return _;
    }

    pub fn getTcpNodelay(): bool {
        return _.tcp_nodelay;
    }

    pub fn setKeepaliveSecs(*_, val: u64): *WriteQueueConfig {
        _.keepalive_secs = val;
        return _;
    }

    pub fn getKeepaliveSecs(): u64 {
        return _.keepalive_secs;
    }

    pub fn reset(*_) {
        _.capacity_bytes = 1048576;
        _.flush_threshold_bytes = 32768;
        _.max_batch_ops = 256;
        _.coalesce_writes = true;
        _.tcp_nodelay = true;
        _.keepalive_secs = 30;
    }

    pub fn eql(other: WriteQueueConfig): bool {
        if (_.capacity_bytes != other.capacity_bytes) { return false; }
        if (_.flush_threshold_bytes != other.flush_threshold_bytes) { return false; }
        if (_.max_batch_ops != other.max_batch_ops) { return false; }
        if (_.coalesce_writes != other.coalesce_writes) { return false; }
        if (_.tcp_nodelay != other.tcp_nodelay) { return false; }
        if (_.keepalive_secs != other.keepalive_secs) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"capacity_bytes\":")?;
        pushJsonU64(alloc, &out, _.capacity_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"flush_threshold_bytes\":")?;
        pushJsonU64(alloc, &out, _.flush_threshold_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_batch_ops\":")?;
        pushJsonU64(alloc, &out, _.max_batch_ops as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"coalesce_writes\":")?;
        out.appendSlice(alloc, if (_.coalesce_writes) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tcp_nodelay\":")?;
        out.appendSlice(alloc, if (_.tcp_nodelay) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"keepalive_secs\":")?;
        pushJsonU64(alloc, &out, _.keepalive_secs as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ProtocolErrorRecord {
    pub raw_message: string = "";
    pub is_auth_violation: bool = false;
    pub is_permissions_violation: bool = false;
    pub is_stale_connection: bool = false;
    pub is_max_payload: bool = false;
    pub is_invalid_subject: bool = false;
    pub is_slow_consumer: bool = false;
    pub fatal: bool = false;

    pub static fn init(): ProtocolErrorRecord { return ProtocolErrorRecord{}; }

    pub fn setRawMessage(*_, val: string): *ProtocolErrorRecord {
        _.raw_message = val;
        return _;
    }

    pub fn getRawMessage(): string {
        return _.raw_message;
    }

    pub fn setIsAuthViolation(*_, val: bool): *ProtocolErrorRecord {
        _.is_auth_violation = val;
        return _;
    }

    pub fn getIsAuthViolation(): bool {
        return _.is_auth_violation;
    }

    pub fn setIsPermissionsViolation(*_, val: bool): *ProtocolErrorRecord {
        _.is_permissions_violation = val;
        return _;
    }

    pub fn getIsPermissionsViolation(): bool {
        return _.is_permissions_violation;
    }

    pub fn setIsStaleConnection(*_, val: bool): *ProtocolErrorRecord {
        _.is_stale_connection = val;
        return _;
    }

    pub fn getIsStaleConnection(): bool {
        return _.is_stale_connection;
    }

    pub fn setIsMaxPayload(*_, val: bool): *ProtocolErrorRecord {
        _.is_max_payload = val;
        return _;
    }

    pub fn getIsMaxPayload(): bool {
        return _.is_max_payload;
    }

    pub fn setIsInvalidSubject(*_, val: bool): *ProtocolErrorRecord {
        _.is_invalid_subject = val;
        return _;
    }

    pub fn getIsInvalidSubject(): bool {
        return _.is_invalid_subject;
    }

    pub fn setIsSlowConsumer(*_, val: bool): *ProtocolErrorRecord {
        _.is_slow_consumer = val;
        return _;
    }

    pub fn getIsSlowConsumer(): bool {
        return _.is_slow_consumer;
    }

    pub fn setFatal(*_, val: bool): *ProtocolErrorRecord {
        _.fatal = val;
        return _;
    }

    pub fn getFatal(): bool {
        return _.fatal;
    }

    pub fn reset(*_) {
        _.raw_message = "";
        _.is_auth_violation = false;
        _.is_permissions_violation = false;
        _.is_stale_connection = false;
        _.is_max_payload = false;
        _.is_invalid_subject = false;
        _.is_slow_consumer = false;
        _.fatal = false;
    }

    pub fn eql(other: ProtocolErrorRecord): bool {
        if (!std.mem.eql(u8, _.raw_message, other.raw_message)) { return false; }
        if (_.is_auth_violation != other.is_auth_violation) { return false; }
        if (_.is_permissions_violation != other.is_permissions_violation) { return false; }
        if (_.is_stale_connection != other.is_stale_connection) { return false; }
        if (_.is_max_payload != other.is_max_payload) { return false; }
        if (_.is_invalid_subject != other.is_invalid_subject) { return false; }
        if (_.is_slow_consumer != other.is_slow_consumer) { return false; }
        if (_.fatal != other.fatal) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"raw_message\":")?;
        pushJsonStr(alloc, &out, _.raw_message)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_auth_violation\":")?;
        out.appendSlice(alloc, if (_.is_auth_violation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_permissions_violation\":")?;
        out.appendSlice(alloc, if (_.is_permissions_violation) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_stale_connection\":")?;
        out.appendSlice(alloc, if (_.is_stale_connection) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_max_payload\":")?;
        out.appendSlice(alloc, if (_.is_max_payload) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_invalid_subject\":")?;
        out.appendSlice(alloc, if (_.is_invalid_subject) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_slow_consumer\":")?;
        out.appendSlice(alloc, if (_.is_slow_consumer) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fatal\":")?;
        out.appendSlice(alloc, if (_.fatal) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PingPongTracker {
    pub max_outstanding_pings: usize = 2;
    pub outstanding_pings: usize = 0;
    pub interval_ms: u64 = 60000;
    pub last_ping_sent_ms: u64 = 0;
    pub last_pong_recv_ms: u64 = 0;
    pub min_rtt_us: u64 = 0;
    pub max_rtt_us: u64 = 0;
    pub avg_rtt_us: u64 = 0;

    pub static fn init(): PingPongTracker { return PingPongTracker{}; }

    pub fn setMaxOutstandingPings(*_, val: usize): *PingPongTracker {
        _.max_outstanding_pings = val;
        return _;
    }

    pub fn getMaxOutstandingPings(): usize {
        return _.max_outstanding_pings;
    }

    pub fn setOutstandingPings(*_, val: usize): *PingPongTracker {
        _.outstanding_pings = val;
        return _;
    }

    pub fn getOutstandingPings(): usize {
        return _.outstanding_pings;
    }

    pub fn setIntervalMs(*_, val: u64): *PingPongTracker {
        _.interval_ms = val;
        return _;
    }

    pub fn getIntervalMs(): u64 {
        return _.interval_ms;
    }

    pub fn setLastPingSentMs(*_, val: u64): *PingPongTracker {
        _.last_ping_sent_ms = val;
        return _;
    }

    pub fn getLastPingSentMs(): u64 {
        return _.last_ping_sent_ms;
    }

    pub fn setLastPongRecvMs(*_, val: u64): *PingPongTracker {
        _.last_pong_recv_ms = val;
        return _;
    }

    pub fn getLastPongRecvMs(): u64 {
        return _.last_pong_recv_ms;
    }

    pub fn setMinRttUs(*_, val: u64): *PingPongTracker {
        _.min_rtt_us = val;
        return _;
    }

    pub fn getMinRttUs(): u64 {
        return _.min_rtt_us;
    }

    pub fn setMaxRttUs(*_, val: u64): *PingPongTracker {
        _.max_rtt_us = val;
        return _;
    }

    pub fn getMaxRttUs(): u64 {
        return _.max_rtt_us;
    }

    pub fn setAvgRttUs(*_, val: u64): *PingPongTracker {
        _.avg_rtt_us = val;
        return _;
    }

    pub fn getAvgRttUs(): u64 {
        return _.avg_rtt_us;
    }

    pub fn reset(*_) {
        _.max_outstanding_pings = 2;
        _.outstanding_pings = 0;
        _.interval_ms = 60000;
        _.last_ping_sent_ms = 0;
        _.last_pong_recv_ms = 0;
        _.min_rtt_us = 0;
        _.max_rtt_us = 0;
        _.avg_rtt_us = 0;
    }

    pub fn eql(other: PingPongTracker): bool {
        if (_.max_outstanding_pings != other.max_outstanding_pings) { return false; }
        if (_.outstanding_pings != other.outstanding_pings) { return false; }
        if (_.interval_ms != other.interval_ms) { return false; }
        if (_.last_ping_sent_ms != other.last_ping_sent_ms) { return false; }
        if (_.last_pong_recv_ms != other.last_pong_recv_ms) { return false; }
        if (_.min_rtt_us != other.min_rtt_us) { return false; }
        if (_.max_rtt_us != other.max_rtt_us) { return false; }
        if (_.avg_rtt_us != other.avg_rtt_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"max_outstanding_pings\":")?;
        pushJsonU64(alloc, &out, _.max_outstanding_pings as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"outstanding_pings\":")?;
        pushJsonU64(alloc, &out, _.outstanding_pings as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"interval_ms\":")?;
        pushJsonU64(alloc, &out, _.interval_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_ping_sent_ms\":")?;
        pushJsonU64(alloc, &out, _.last_ping_sent_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"last_pong_recv_ms\":")?;
        pushJsonU64(alloc, &out, _.last_pong_recv_ms as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"min_rtt_us\":")?;
        pushJsonU64(alloc, &out, _.min_rtt_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_rtt_us\":")?;
        pushJsonU64(alloc, &out, _.max_rtt_us as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"avg_rtt_us\":")?;
        pushJsonU64(alloc, &out, _.avg_rtt_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubInterestRecord {
    pub sid: u64 = 0;
    pub subject: string = "";
    pub queue_group: string = "";
    pub max_msgs: u64 = 0;
    pub received_msgs: u64 = 0;
    pub received_bytes: u64 = 0;
    pub dropped_msgs: u64 = 0;
    pub is_wildcard: bool = false;
    pub active: bool = true;

    pub static fn init(): SubInterestRecord { return SubInterestRecord{}; }

    pub fn setSid(*_, val: u64): *SubInterestRecord {
        _.sid = val;
        return _;
    }

    pub fn getSid(): u64 {
        return _.sid;
    }

    pub fn setSubject(*_, val: string): *SubInterestRecord {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setQueueGroup(*_, val: string): *SubInterestRecord {
        _.queue_group = val;
        return _;
    }

    pub fn getQueueGroup(): string {
        return _.queue_group;
    }

    pub fn setMaxMsgs(*_, val: u64): *SubInterestRecord {
        _.max_msgs = val;
        return _;
    }

    pub fn getMaxMsgs(): u64 {
        return _.max_msgs;
    }

    pub fn setReceivedMsgs(*_, val: u64): *SubInterestRecord {
        _.received_msgs = val;
        return _;
    }

    pub fn getReceivedMsgs(): u64 {
        return _.received_msgs;
    }

    pub fn setReceivedBytes(*_, val: u64): *SubInterestRecord {
        _.received_bytes = val;
        return _;
    }

    pub fn getReceivedBytes(): u64 {
        return _.received_bytes;
    }

    pub fn setDroppedMsgs(*_, val: u64): *SubInterestRecord {
        _.dropped_msgs = val;
        return _;
    }

    pub fn getDroppedMsgs(): u64 {
        return _.dropped_msgs;
    }

    pub fn setIsWildcard(*_, val: bool): *SubInterestRecord {
        _.is_wildcard = val;
        return _;
    }

    pub fn getIsWildcard(): bool {
        return _.is_wildcard;
    }

    pub fn setActive(*_, val: bool): *SubInterestRecord {
        _.active = val;
        return _;
    }

    pub fn getActive(): bool {
        return _.active;
    }

    pub fn reset(*_) {
        _.sid = 0;
        _.subject = "";
        _.queue_group = "";
        _.max_msgs = 0;
        _.received_msgs = 0;
        _.received_bytes = 0;
        _.dropped_msgs = 0;
        _.is_wildcard = false;
        _.active = true;
    }

    pub fn eql(other: SubInterestRecord): bool {
        if (_.sid != other.sid) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.queue_group, other.queue_group)) { return false; }
        if (_.max_msgs != other.max_msgs) { return false; }
        if (_.received_msgs != other.received_msgs) { return false; }
        if (_.received_bytes != other.received_bytes) { return false; }
        if (_.dropped_msgs != other.dropped_msgs) { return false; }
        if (_.is_wildcard != other.is_wildcard) { return false; }
        if (_.active != other.active) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"sid\":")?;
        pushJsonU64(alloc, &out, _.sid as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"queue_group\":")?;
        pushJsonStr(alloc, &out, _.queue_group)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_msgs\":")?;
        pushJsonU64(alloc, &out, _.max_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"received_msgs\":")?;
        pushJsonU64(alloc, &out, _.received_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"received_bytes\":")?;
        pushJsonU64(alloc, &out, _.received_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"dropped_msgs\":")?;
        pushJsonU64(alloc, &out, _.dropped_msgs as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_wildcard\":")?;
        out.appendSlice(alloc, if (_.is_wildcard) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"active\":")?;
        out.appendSlice(alloc, if (_.active) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AuthHandshakeState {
    pub has_nonce: bool = false;
    pub has_jwt: bool = false;
    pub has_nkey: bool = false;
    pub has_token: bool = false;
    pub has_user_pass: bool = false;
    pub sig_len: usize = 0;
    pub completed: bool = false;

    pub static fn init(): AuthHandshakeState { return AuthHandshakeState{}; }

    pub fn setHasNonce(*_, val: bool): *AuthHandshakeState {
        _.has_nonce = val;
        return _;
    }

    pub fn getHasNonce(): bool {
        return _.has_nonce;
    }

    pub fn setHasJwt(*_, val: bool): *AuthHandshakeState {
        _.has_jwt = val;
        return _;
    }

    pub fn getHasJwt(): bool {
        return _.has_jwt;
    }

    pub fn setHasNkey(*_, val: bool): *AuthHandshakeState {
        _.has_nkey = val;
        return _;
    }

    pub fn getHasNkey(): bool {
        return _.has_nkey;
    }

    pub fn setHasToken(*_, val: bool): *AuthHandshakeState {
        _.has_token = val;
        return _;
    }

    pub fn getHasToken(): bool {
        return _.has_token;
    }

    pub fn setHasUserPass(*_, val: bool): *AuthHandshakeState {
        _.has_user_pass = val;
        return _;
    }

    pub fn getHasUserPass(): bool {
        return _.has_user_pass;
    }

    pub fn setSigLen(*_, val: usize): *AuthHandshakeState {
        _.sig_len = val;
        return _;
    }

    pub fn getSigLen(): usize {
        return _.sig_len;
    }

    pub fn setCompleted(*_, val: bool): *AuthHandshakeState {
        _.completed = val;
        return _;
    }

    pub fn getCompleted(): bool {
        return _.completed;
    }

    pub fn reset(*_) {
        _.has_nonce = false;
        _.has_jwt = false;
        _.has_nkey = false;
        _.has_token = false;
        _.has_user_pass = false;
        _.sig_len = 0;
        _.completed = false;
    }

    pub fn eql(other: AuthHandshakeState): bool {
        if (_.has_nonce != other.has_nonce) { return false; }
        if (_.has_jwt != other.has_jwt) { return false; }
        if (_.has_nkey != other.has_nkey) { return false; }
        if (_.has_token != other.has_token) { return false; }
        if (_.has_user_pass != other.has_user_pass) { return false; }
        if (_.sig_len != other.sig_len) { return false; }
        if (_.completed != other.completed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"has_nonce\":")?;
        out.appendSlice(alloc, if (_.has_nonce) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_jwt\":")?;
        out.appendSlice(alloc, if (_.has_jwt) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_nkey\":")?;
        out.appendSlice(alloc, if (_.has_nkey) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_token\":")?;
        out.appendSlice(alloc, if (_.has_token) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_user_pass\":")?;
        out.appendSlice(alloc, if (_.has_user_pass) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sig_len\":")?;
        pushJsonU64(alloc, &out, _.sig_len as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"completed\":")?;
        out.appendSlice(alloc, if (_.completed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct ConnectionEventDto {
    pub event_kind: string = "connected";
    pub server_url: string = "";
    pub attempt: usize = 0;
    pub error_msg: string = "";
    pub timestamp_ms: u64 = 0;

    pub static fn init(): ConnectionEventDto { return ConnectionEventDto{}; }

    pub fn setEventKind(*_, val: string): *ConnectionEventDto {
        _.event_kind = val;
        return _;
    }

    pub fn getEventKind(): string {
        return _.event_kind;
    }

    pub fn setServerUrl(*_, val: string): *ConnectionEventDto {
        _.server_url = val;
        return _;
    }

    pub fn getServerUrl(): string {
        return _.server_url;
    }

    pub fn setAttempt(*_, val: usize): *ConnectionEventDto {
        _.attempt = val;
        return _;
    }

    pub fn getAttempt(): usize {
        return _.attempt;
    }

    pub fn setErrorMsg(*_, val: string): *ConnectionEventDto {
        _.error_msg = val;
        return _;
    }

    pub fn getErrorMsg(): string {
        return _.error_msg;
    }

    pub fn setTimestampMs(*_, val: u64): *ConnectionEventDto {
        _.timestamp_ms = val;
        return _;
    }

    pub fn getTimestampMs(): u64 {
        return _.timestamp_ms;
    }

    pub fn reset(*_) {
        _.event_kind = "connected";
        _.server_url = "";
        _.attempt = 0;
        _.error_msg = "";
        _.timestamp_ms = 0;
    }

    pub fn eql(other: ConnectionEventDto): bool {
        if (!std.mem.eql(u8, _.event_kind, other.event_kind)) { return false; }
        if (!std.mem.eql(u8, _.server_url, other.server_url)) { return false; }
        if (_.attempt != other.attempt) { return false; }
        if (!std.mem.eql(u8, _.error_msg, other.error_msg)) { return false; }
        if (_.timestamp_ms != other.timestamp_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"event_kind\":")?;
        pushJsonStr(alloc, &out, _.event_kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"server_url\":")?;
        pushJsonStr(alloc, &out, _.server_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"attempt\":")?;
        pushJsonU64(alloc, &out, _.attempt as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"error_msg\":")?;
        pushJsonStr(alloc, &out, _.error_msg)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"timestamp_ms\":")?;
        pushJsonU64(alloc, &out, _.timestamp_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

// Encode a masked RFC 6455 binary WebSocket frame carrying a NATS wire payload
pub fn encodeWsBinaryFrame(alloc: std.mem.Allocator, payload: []const u8, mask: [4]u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.append(alloc, 0x82)?; // FIN=1, opcode=Binary(2)
    if (payload.len < 126) {
        out.append(alloc, 0x80 | (payload.len as u8))?;
    } else if (payload.len <= 65535) {
        out.append(alloc, 0x80 | 126)?;
        out.append(alloc, ((payload.len >> 8) & 0xff) as u8)?;
        out.append(alloc, (payload.len & 0xff) as u8)?;
    } else {
        out.append(alloc, 0x80 | 127)?;
        let len_be: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &len_be, payload.len as u64, .big);
        out.appendSlice(alloc, &len_be)?;
    }
    out.appendSlice(alloc, &mask)?;
    let i: usize = 0;
    while (i < payload.len) {
        out.append(alloc, payload[i] ^ mask[i & 3])?;
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn decodeWsFramePayload(alloc: std.mem.Allocator, frame: []const u8): ![]u8 {
    if (frame.len < 2) { return NatsErr.BufferTooShort; }
    const masked = (frame[1] & 0x80) != 0;
    let plen: usize = (frame[1] & 0x7f) as usize;
    let pos: usize = 2;
    if (plen == 126) {
        if (frame.len < 4) { return NatsErr.BufferTooShort; }
        plen = std.mem.readInt(u16, frame[2..4], .big) as usize;
        pos = 4;
    } else if (plen == 127) {
        if (frame.len < 10) { return NatsErr.BufferTooShort; }
        plen = std.mem.readInt(u64, frame[2..10], .big) as usize;
        pos = 10;
    }
    let mask: [4]u8 = [0; 4];
    if (masked) {
        if (pos + 4 > frame.len) { return NatsErr.BufferTooShort; }
        @memcpy(&mask, frame[pos..(pos + 4)]);
        pos += 4;
    }
    if (pos + plen > frame.len) { return NatsErr.BufferTooShort; }
    let out = alloc.alloc(u8, plen)?;
    let i: usize = 0;
    while (i < plen) {
        out[i] = if (masked) (frame[pos + i] ^ mask[i & 3]) else frame[pos + i];
        i += 1;
    }
    return out;
}
