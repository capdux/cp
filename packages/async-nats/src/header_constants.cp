// Standard NATS, JetStream, Micro Service, W3C Trace, and HTTP Header Name Registry
// Ported from crates.io/async-nats@0.53.0 src/header.rs
const std = @import("std");

pub const HEADER_ACCEPT: string = "Accept";
pub const HEADER_ACCEPT_CHARSET: string = "Accept-Charset";
pub const HEADER_ACCEPT_ENCODING: string = "Accept-Encoding";
pub const HEADER_ACCEPT_LANGUAGE: string = "Accept-Language";
pub const HEADER_AUTHORIZATION: string = "Authorization";
pub const HEADER_BAGGAGE: string = "baggage";
pub const HEADER_CACHE_CONTROL: string = "Cache-Control";
pub const HEADER_CONTENT_DISPOSITION: string = "Content-Disposition";
pub const HEADER_CONTENT_ENCODING: string = "Content-Encoding";
pub const HEADER_CONTENT_LANGUAGE: string = "Content-Language";
pub const HEADER_CONTENT_LENGTH: string = "Content-Length";
pub const HEADER_CONTENT_LOCATION: string = "Content-Location";
pub const HEADER_CONTENT_TYPE: string = "Content-Type";
pub const HEADER_DATE: string = "Date";
pub const HEADER_ETAG: string = "ETag";
pub const HEADER_EXPIRES: string = "Expires";
pub const HEADER_HOST: string = "Host";
pub const HEADER_IF_MATCH: string = "If-Match";
pub const HEADER_IF_MODIFIED_SINCE: string = "If-Modified-Since";
pub const HEADER_IF_NONE_MATCH: string = "If-None-Match";
pub const HEADER_KV_OPERATION: string = "KV-Operation";
pub const HEADER_LAST_MODIFIED: string = "Last-Modified";
pub const HEADER_LOCATION: string = "Location";
pub const HEADER_NATS_BATCH_COMMIT: string = "Nats-Batch-Commit";
pub const HEADER_NATS_BATCH_COMMIT_EOB: string = "eob";
pub const HEADER_NATS_BATCH_COMMIT_FINAL: string = "1";
pub const HEADER_NATS_BATCH_ID: string = "Nats-Batch-Id";
pub const HEADER_NATS_BATCH_SEQ: string = "Nats-Batch-Seq";
pub const HEADER_NATS_EXPECTED_LAST_MSG_ID: string = "Nats-Expected-Last-Msg-Id";
pub const HEADER_NATS_EXPECTED_LAST_SEQUENCE: string = "Nats-Expected-Last-Sequence";
pub const HEADER_NATS_EXPECTED_LAST_SUBJECT_SEQUENCE: string = "Nats-Expected-Last-Subject-Sequence";
pub const HEADER_NATS_EXPECTED_STREAM: string = "Nats-Expected-Stream";
pub const HEADER_NATS_INCR: string = "Nats-Incr";
pub const HEADER_NATS_LAST_SEQUENCE: string = "Nats-Last-Sequence";
pub const HEADER_NATS_MARKER_REASON: string = "Nats-Marker-Reason";
pub const HEADER_NATS_MSG_ID: string = "Nats-Msg-Id";
pub const HEADER_NATS_MSG_TTL: string = "Nats-TTL";
pub const HEADER_NATS_ROLLUP: string = "Nats-Rollup";
pub const HEADER_NATS_SCHEDULE_DAILY: string = "@daily";
pub const HEADER_NATS_SCHEDULE_HOURLY: string = "@hourly";
pub const HEADER_NATS_SCHEDULE_MONTHLY: string = "@monthly";
pub const HEADER_NATS_SCHEDULE_ROLLUP_SUB: string = "sub";
pub const HEADER_NATS_SCHEDULE_WEEKLY: string = "@weekly";
pub const HEADER_NATS_SCHEDULE_YEARLY: string = "@yearly";
pub const HEADER_NATS_SEQUENCE: string = "Nats-Sequence";
pub const HEADER_NATS_SERVICE_ERROR: string = "Nats-Service-Error";
pub const HEADER_NATS_SERVICE_ERROR_CODE: string = "Nats-Service-Error-Code";
pub const HEADER_NATS_STREAM: string = "Nats-Stream";
pub const HEADER_NATS_SUBJECT: string = "Nats-Subject";
pub const HEADER_NATS_TIME_STAMP: string = "Nats-Time-Stamp";
pub const HEADER_ORIGIN: string = "Origin";
pub const HEADER_PRAGMA: string = "Pragma";
pub const HEADER_RANGE: string = "Range";
pub const HEADER_REFERER: string = "Referer";
pub const HEADER_RETRY_AFTER: string = "Retry-After";
pub const HEADER_SERVER: string = "Server";
pub const HEADER_TRACEPARENT: string = "traceparent";
pub const HEADER_TRACESTATE: string = "tracestate";
pub const HEADER_TRANSFER_ENCODING: string = "Transfer-Encoding";
pub const HEADER_UPGRADE: string = "Upgrade";
pub const HEADER_USER_AGENT: string = "User-Agent";
pub const HEADER_VARY: string = "Vary";
pub const HEADER_VIA: string = "Via";
pub const HEADER_WARNING: string = "Warning";
pub const HEADER_X_CORRELATION_ID: string = "X-Correlation-Id";
pub const HEADER_X_REQUEST_ID: string = "X-Request-Id";

pub fn isStandardNatsHeader(name: string): bool {
    return std.mem.startsWith(u8, name, "Nats-") || std.mem.startsWith(u8, name, "KV-");
}

pub fn isValidHeaderName(name: string): bool {
    if (name.len == 0) { return false; }
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c <= 0x20 || c >= 0x7f || c == ':') { return false; }
        i += 1;
    }
    return true;
}

pub fn isValidHeaderValue(val: string): bool {
    let i: usize = 0;
    while (i < val.len) {
        const c = val[i];
        if (c == '\r' || c == '\n' || c == 0) { return false; }
        i += 1;
    }
    return true;
}
