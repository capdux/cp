// NATS & JetStream Error types, HTTP-style StatusCode, and JetStream API ErrorCode catalog
// Ported from crates.io/async-nats@0.53.0 src/{error,status,jetstream/errors,service/error}.rs
const std = @import("std");

pub err NatsErr {
    InvalidSubject,
    InvalidHeader,
    InvalidProtocol,
    InvalidServerAddr,
    InvalidCredentials,
    InvalidNKey,
    ConnectionClosed,
    Disconnected,
    Timeout,
    NoResponders,
    MaxPayloadExceeded,
    SubscriptionClosed,
    StreamNotFound,
    StreamAlreadyExists,
    ConsumerNotFound,
    ConsumerAlreadyExists,
    MessageNotFound,
    WrongLastSequence,
    WrongLastMsgId,
    DuplicateMessage,
    BucketNotFound,
    KeyNotFound,
    KeyAlreadyExists,
    KeyWrongLastRevision,
    ObjectNotFound,
    DigestMismatch,
    BucketSealed,
    ServiceNotFound,
    EndpointNotFound,
    InvalidJson,
    BufferTooShort,
    OutOfMemory,
}

// NATS Status Codes (RFC-like status headers in HMSG)
pub struct StatusCode {
    pub code: u16;

    pub const IDLE_HEARTBEAT: StatusCode = StatusCode{ code: 100 };
    pub const OK: StatusCode = StatusCode{ code: 200 };
    pub const BAD_REQUEST: StatusCode = StatusCode{ code: 400 };
    pub const NOT_FOUND: StatusCode = StatusCode{ code: 404 };
    pub const TIMEOUT: StatusCode = StatusCode{ code: 408 };
    pub const CONFLICT: StatusCode = StatusCode{ code: 409 };
    pub const NO_RESPONDERS: StatusCode = StatusCode{ code: 503 };

    pub static fn fromU16(c: u16): StatusCode {
        return StatusCode{ code: c };
    }

    pub fn asU16(): u16 { return _.code; }
    pub fn isInformational(): bool { return _.code >= 100 && _.code < 200; }
    pub fn isSuccess(): bool { return _.code >= 200 && _.code < 300; }
    pub fn isClientError(): bool { return _.code >= 400 && _.code < 500; }
    pub fn isServerError(): bool { return _.code >= 500 && _.code < 600; }
    pub fn eql(other: StatusCode): bool { return _.code == other.code; }

    pub fn canonicalReason(): string {
        return switch (_.code) {
            100 => "Idle Heartbeat",
            200 => "OK",
            400 => "Bad Request",
            404 => "No Messages",
            408 => "Request Timeout",
            409 => "Conflict",
            503 => "No Responders",
            else => "Unknown",
        };
    }
}

// Official NATS JetStream API Error Codes (10001..10170)
pub struct JsErrorCode {
    pub code: u32;
    pub http_status: u16;
    pub description: string;
}

pub const JS_ERR_ACCOUNT_NOT_FOUND: u32 = 10002;
pub const JS_ERR_BAD_REQUEST: u32 = 10003;
pub const JS_ERR_CONSUMER_NOT_FOUND: u32 = 10014;
pub const JS_ERR_STREAM_NOT_FOUND: u32 = 10059;
pub const JS_ERR_STREAM_NAME_EXIST: u32 = 10058;
pub const JS_ERR_MESSAGE_NOT_FOUND: u32 = 10037;
pub const JS_ERR_WRONG_LAST_SEQUENCE: u32 = 10071;
pub const JS_ERR_WRONG_LAST_MSG_ID: u32 = 10070;
pub const JS_ERR_MAX_CONSUMERS: u32 = 10026;
pub const JS_ERR_MAX_STREAMS: u32 = 10028;
pub const JS_ERR_STREAM_SEALED: u32 = 10108;
pub const JS_ERR_NOT_ENABLED: u32 = 10076;
pub const JS_ERR_CONSUMER_ALREADY_EXISTS: u32 = 10148;

pub struct JetStreamError {
    pub http_code: u16 = 500;
    pub err_code: u32 = 0;
    pub description: string = "";

    pub static fn init(http_code: u16, err_code: u32, desc: string): JetStreamError {
        return JetStreamError{
            http_code: http_code,
            err_code: err_code,
            description: desc,
        };
    }

    pub fn isNotFound(): bool {
        return _.http_code == 404 || _.err_code == JS_ERR_STREAM_NOT_FOUND || _.err_code == JS_ERR_CONSUMER_NOT_FOUND || _.err_code == JS_ERR_MESSAGE_NOT_FOUND;
    }
}

pub struct ServiceError {
    pub code: u16 = 500;
    pub status: string = "Internal Error";

    pub static fn init(code: u16, status: string): ServiceError {
        return ServiceError{ code: code, status: status };
    }
}
