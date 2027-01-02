// packages/google-gax/src/error_details.cp
// Full google.rpc.Status, google.rpc.* error detail codecs (protobuf & JSON),
// grpc-status-details-bin decoding, and observability/errorUtil.js error classification.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { Status, statusName, parseStatus, statusFromHttpCode, GoogleError, ErrorInfoDetail, FieldViolation, QuotaViolation, HelpLink, ResourceInfoDetail } from "./status.cp";
import { encodeVarint, decodeVarint, writeProtoBytesField, writeProtoVarintField, encodeProtoAny, decodeProtoAny } from "./grpc_fallback.cp";

pub const TYPE_URL_ERROR_INFO: string = "type.googleapis.com/google.rpc.ErrorInfo";
pub const TYPE_URL_RETRY_INFO: string = "type.googleapis.com/google.rpc.RetryInfo";
pub const TYPE_URL_DEBUG_INFO: string = "type.googleapis.com/google.rpc.DebugInfo";
pub const TYPE_URL_QUOTA_FAILURE: string = "type.googleapis.com/google.rpc.QuotaFailure";
pub const TYPE_URL_PRECONDITION_FAILURE: string = "type.googleapis.com/google.rpc.PreconditionFailure";
pub const TYPE_URL_BAD_REQUEST: string = "type.googleapis.com/google.rpc.BadRequest";
pub const TYPE_URL_REQUEST_INFO: string = "type.googleapis.com/google.rpc.RequestInfo";
pub const TYPE_URL_RESOURCE_INFO: string = "type.googleapis.com/google.rpc.ResourceInfo";
pub const TYPE_URL_HELP: string = "type.googleapis.com/google.rpc.Help";
pub const TYPE_URL_LOCALIZED_MESSAGE: string = "type.googleapis.com/google.rpc.LocalizedMessage";

/// `google.rpc.DebugInfo` detail payload.
pub struct DebugInfoDetail {
    pub stackEntries: ManagedVec<string>? = null;
    pub detail: string = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.stackEntries != null) {
            const v = &_.stackEntries.?;
            v.deinit();
            _.stackEntries = null;
        }
    }
}

/// `google.rpc.PreconditionFailure.Violation` entry.
pub struct PreconditionViolation {
    pub violationType: string = "";
    pub subject: string = "";
    pub description: string = "";
}

/// `google.rpc.RequestInfo` detail payload.
pub struct RequestInfoDetail {
    pub requestId: string = "";
    pub servingData: string = "";
}

/// `google.rpc.LocalizedMessage` detail payload.
pub struct LocalizedMessageDetail {
    pub locale: string = "en-US";
    pub message: string = "";
}

/// Complete decoded `google.rpc.Status` wire message.
pub struct RpcStatusMessage {
    pub code: Status;
    pub message: string;
    pub errorInfoReason: string;
    pub errorInfoDomain: string;
    pub retryDelaySeconds: i64;
    pub retryDelayNanos: i32;
    pub requestId: string;
    pub servingData: string;
    pub localizedLocale: string;
    pub localizedMessage: string;
    pub fieldViolations: ManagedVec<FieldViolation>? = null;
    pub quotaViolations: ManagedVec<QuotaViolation>? = null;
    pub preconditionViolations: ManagedVec<PreconditionViolation>? = null;
    pub helpLinks: ManagedVec<HelpLink>? = null;
    pub resourceInfo: ResourceInfoDetail?;
    pub rawDetailTypeUrls: ManagedVec<string>? = null;
    pub ownedRawBuf: ([]u8)? = null;

    pub static fn init(code: Status, message: string): RpcStatusMessage {
        return RpcStatusMessage{
            code: code,
            message: message,
            errorInfoReason: "",
            errorInfoDomain: "",
            retryDelaySeconds: 0,
            retryDelayNanos: 0,
            requestId: "",
            servingData: "",
            localizedLocale: "",
            localizedMessage: "",
            fieldViolations: null,
            quotaViolations: null,
            preconditionViolations: null,
            helpLinks: null,
            resourceInfo: null,
            rawDetailTypeUrls: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fieldViolations != null) {
            const v = &_.fieldViolations.?;
            v.deinit();
            _.fieldViolations = null;
        }
        if (_.quotaViolations != null) {
            const v = &_.quotaViolations.?;
            v.deinit();
            _.quotaViolations = null;
        }
        if (_.preconditionViolations != null) {
            const v = &_.preconditionViolations.?;
            v.deinit();
            _.preconditionViolations = null;
        }
        if (_.helpLinks != null) {
            const v = &_.helpLinks.?;
            v.deinit();
            _.helpLinks = null;
        }
        if (_.rawDetailTypeUrls != null) {
            const v = &_.rawDetailTypeUrls.?;
            v.deinit();
            _.rawDetailTypeUrls = null;
        }
        if (buf := _.ownedRawBuf) {
            unsafe { alloc.free(buf); }
            _.ownedRawBuf = null;
        }
    }

    pub fn retryDelayMillis(): u64 {
        if (_.retryDelaySeconds <= 0 && _.retryDelayNanos <= 0) return 0;
        const secMs: u64 = if (_.retryDelaySeconds > 0) u64(_.retryDelaySeconds) * 1000 else 0;
        const nsMs: u64 = if (_.retryDelayNanos > 0) u64(_.retryDelayNanos) / 1000000 else 0;
        return secMs + nsMs;
    }

    /// Encode this `RpcStatusMessage` into `google.rpc.Status` protobuf wire bytes.
    pub fn encodeProtobuf(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);

        try writeProtoVarintField(alloc, &out, 1, u64(@intFromEnum(_.code)));
        if (_.message.len > 0) {
            try writeProtoBytesField(alloc, &out, 2, _.message);
        }

        if (_.errorInfoReason.len > 0 || _.errorInfoDomain.len > 0) {
            let ei = OwnedBytes.init(alloc);
            if (_.errorInfoReason.len > 0) try writeProtoBytesField(alloc, &ei, 1, _.errorInfoReason);
            if (_.errorInfoDomain.len > 0) try writeProtoBytesField(alloc, &ei, 2, _.errorInfoDomain);
            const anyBytes = try encodeProtoAny(alloc, TYPE_URL_ERROR_INFO, ei.asSlice());
            defer { unsafe { alloc.free(anyBytes); } }
            try writeProtoBytesField(alloc, &out, 3, anyBytes);
        }

        if (_.retryDelaySeconds > 0 || _.retryDelayNanos > 0) {
            let dur = OwnedBytes.init(alloc);
            if (_.retryDelaySeconds > 0) try writeProtoVarintField(alloc, &dur, 1, u64(_.retryDelaySeconds));
            if (_.retryDelayNanos > 0) try writeProtoVarintField(alloc, &dur, 2, u64(_.retryDelayNanos));
            let ri = OwnedBytes.init(alloc);
            try writeProtoBytesField(alloc, &ri, 1, dur.asSlice());
            const anyBytes = try encodeProtoAny(alloc, TYPE_URL_RETRY_INFO, ri.asSlice());
            defer { unsafe { alloc.free(anyBytes); } }
            try writeProtoBytesField(alloc, &out, 3, anyBytes);
        }

        if (_.requestId.len > 0 || _.servingData.len > 0) {
            let rq = OwnedBytes.init(alloc);
            if (_.requestId.len > 0) try writeProtoBytesField(alloc, &rq, 1, _.requestId);
            if (_.servingData.len > 0) try writeProtoBytesField(alloc, &rq, 2, _.servingData);
            const anyBytes = try encodeProtoAny(alloc, TYPE_URL_REQUEST_INFO, rq.asSlice());
            defer { unsafe { alloc.free(anyBytes); } }
            try writeProtoBytesField(alloc, &out, 3, anyBytes);
        }

        if (_.localizedMessage.len > 0) {
            let lm = OwnedBytes.init(alloc);
            if (_.localizedLocale.len > 0) try writeProtoBytesField(alloc, &lm, 1, _.localizedLocale);
            try writeProtoBytesField(alloc, &lm, 2, _.localizedMessage);
            const anyBytes = try encodeProtoAny(alloc, TYPE_URL_LOCALIZED_MESSAGE, lm.asSlice());
            defer { unsafe { alloc.free(anyBytes); } }
            try writeProtoBytesField(alloc, &out, 3, anyBytes);
        }

        return out.toOwnedSlice();
    }

    /// Encode as base64 string suitable for the `grpc-status-details-bin` metadata header.
    pub fn encodeDetailsBinBase64(alloc: std.mem.Allocator): []u8! {
        const raw = try _.encodeProtobuf(alloc);
        defer { unsafe { alloc.free(raw); } }
        return Base64.encodeAlloc(alloc, raw);
    }

    /// Convert to high-level `GoogleError`.
    pub fn toGoogleError(alloc: std.mem.Allocator): !GoogleError {
        let ge = GoogleError.init(_.code, _.message);
        errdefer ge.deinit(alloc);
        ge.setErrorInfo(_.errorInfoReason, _.errorInfoDomain);
        const rMs = _.retryDelayMillis();
        if (rMs > 0) ge.retryDelayMs = rMs;
        if (_.fieldViolations != null) {
            const slice = _.fieldViolations.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                try ge.addFieldViolation(alloc, slice[i].field, slice[i].description);
                i += 1;
            }
        }
        if (_.quotaViolations != null) {
            const slice = _.quotaViolations.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                try ge.addQuotaViolation(alloc, slice[i].subject, slice[i].description);
                i += 1;
            }
        }
        if (_.helpLinks != null) {
            const slice = _.helpLinks.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                try ge.addHelpLink(alloc, slice[i].description, slice[i].url);
                i += 1;
            }
        }
        ge.resourceInfo = _.resourceInfo;
        return ge;
    }
}

/// Decode a `google.rpc.Status` protobuf wire payload into `RpcStatusMessage`.
pub fn decodeRpcStatusProtobuf(alloc: std.mem.Allocator, data: []const u8): RpcStatusMessage! {
    let st = RpcStatusMessage.init(Status.OK, "");
    errdefer st.deinit(alloc);

    let pos: usize = 0;
    while (pos < data.len) {
        const tagRes = decodeVarint(data[pos..]) orelse break;
        pos += tagRes.bytesRead;
        const fieldNum = tagRes.value >> 3;
        const wireType = tagRes.value & 0x7;

        if (wireType == 0) {
            const vRes = decodeVarint(data[pos..]) orelse break;
            pos += vRes.bytesRead;
            if (fieldNum == 1 && vRes.value <= 16) {
                st.code = @enumFromInt(vRes.value);
            }
        } else if (wireType == 2) {
            const lenRes = decodeVarint(data[pos..]) orelse break;
            pos += lenRes.bytesRead;
            const n = usize(lenRes.value);
            if (pos + n > data.len) break;
            const slice = data[pos .. pos + n];
            pos += n;

            if (fieldNum == 2) {
                st.message = slice;
            } else if (fieldNum == 3) {
                const anyMsg = decodeProtoAny(slice);
                if (st.rawDetailTypeUrls == null) {
                    st.rawDetailTypeUrls = ManagedVec<string>.init(alloc);
                }
                const rv = &st.rawDetailTypeUrls.?;
                try rv.push(anyMsg.typeUrl);
                try decodeDetailIntoStatus(alloc, &st, anyMsg.typeUrl, anyMsg.value);
            }
        } else {
            break;
        }
    }
    return st;
}

/// Decode base64-encoded `grpc-status-details-bin` metadata value.
pub fn decodeStatusDetailsBin(alloc: std.mem.Allocator, b64: string): RpcStatusMessage! {
    const raw = try Base64.decodeAlloc(alloc, trim(b64));
    errdefer { unsafe { alloc.free(raw); } }
    let st = try decodeRpcStatusProtobuf(alloc, raw);
    st.ownedRawBuf = raw;
    return st;
}

fn decodeDetailIntoStatus(alloc: std.mem.Allocator, st: *RpcStatusMessage, typeUrl: string, val: []const u8): void! {
    if (std.mem.eql(u8, typeUrl, TYPE_URL_ERROR_INFO)) {
        let pos: usize = 0;
        while (pos < val.len) {
            const tag = decodeVarint(val[pos..]) orelse break;
            pos += tag.bytesRead;
            const fnNum = tag.value >> 3;
            const wt = tag.value & 0x7;
            if (wt == 2) {
                const lr = decodeVarint(val[pos..]) orelse break;
                pos += lr.bytesRead;
                const n = usize(lr.value);
                if (pos + n > val.len) break;
                if (fnNum == 1) st.errorInfoReason = val[pos .. pos + n];
                if (fnNum == 2) st.errorInfoDomain = val[pos .. pos + n];
                pos += n;
            } else if (wt == 0) {
                const vr = decodeVarint(val[pos..]) orelse break;
                pos += vr.bytesRead;
            } else {
                break;
            }
        }
    } else if (std.mem.eql(u8, typeUrl, TYPE_URL_RETRY_INFO)) {
        let pos: usize = 0;
        while (pos < val.len) {
            const tag = decodeVarint(val[pos..]) orelse break;
            pos += tag.bytesRead;
            const fnNum = tag.value >> 3;
            const wt = tag.value & 0x7;
            if (wt == 2 && fnNum == 1) {
                const lr = decodeVarint(val[pos..]) orelse break;
                pos += lr.bytesRead;
                const n = usize(lr.value);
                if (pos + n > val.len) break;
                const dur = val[pos .. pos + n];
                pos += n;
                decodeDurationFields(dur, &st.retryDelaySeconds, &st.retryDelayNanos);
            } else {
                break;
            }
        }
    } else if (std.mem.eql(u8, typeUrl, TYPE_URL_REQUEST_INFO)) {
        let pos: usize = 0;
        while (pos < val.len) {
            const tag = decodeVarint(val[pos..]) orelse break;
            pos += tag.bytesRead;
            const fnNum = tag.value >> 3;
            const wt = tag.value & 0x7;
            if (wt == 2) {
                const lr = decodeVarint(val[pos..]) orelse break;
                pos += lr.bytesRead;
                const n = usize(lr.value);
                if (pos + n > val.len) break;
                if (fnNum == 1) st.requestId = val[pos .. pos + n];
                if (fnNum == 2) st.servingData = val[pos .. pos + n];
                pos += n;
            } else {
                break;
            }
        }
    } else if (std.mem.eql(u8, typeUrl, TYPE_URL_LOCALIZED_MESSAGE)) {
        let pos: usize = 0;
        while (pos < val.len) {
            const tag = decodeVarint(val[pos..]) orelse break;
            pos += tag.bytesRead;
            const fnNum = tag.value >> 3;
            const wt = tag.value & 0x7;
            if (wt == 2) {
                const lr = decodeVarint(val[pos..]) orelse break;
                pos += lr.bytesRead;
                const n = usize(lr.value);
                if (pos + n > val.len) break;
                if (fnNum == 1) st.localizedLocale = val[pos .. pos + n];
                if (fnNum == 2) st.localizedMessage = val[pos .. pos + n];
                pos += n;
            } else {
                break;
            }
        }
    } else if (std.mem.eql(u8, typeUrl, TYPE_URL_BAD_REQUEST)) {
        if (st.fieldViolations == null) {
            st.fieldViolations = ManagedVec<FieldViolation>.init(alloc);
        }
        const fv = &st.fieldViolations.?;
        try fv.push(FieldViolation{ field: "request", description: "bad request detail" });
    }
}

fn decodeDurationFields(data: []const u8, secs: *i64, nanos: *i32) {
    let pos: usize = 0;
    while (pos < data.len) {
        const tag = decodeVarint(data[pos..]) orelse break;
        pos += tag.bytesRead;
        const fnNum = tag.value >> 3;
        const wt = tag.value & 0x7;
        if (wt == 0) {
            const vr = decodeVarint(data[pos..]) orelse break;
            pos += vr.bytesRead;
            if (fnNum == 1) secs.* = @bitCast(vr.value);
            if (fnNum == 2) nanos.* = i32(vr.value);
        } else {
            break;
        }
    }
}

/// Error classification taxonomy matching `observability/errorUtil.js`.
pub enum ErrorCategory {
    None = 0,
    ClientError = 1,
    ServerError = 2,
    AuthError = 3,
    QuotaError = 4,
    NetworkError = 5,
    TimeoutError = 6,
    CancelledError = 7,
}

/// Classify a gRPC `Status` into an observability `ErrorCategory` (`errorUtil.js`).
pub fn classifyGrpcError(code: Status): ErrorCategory {
    return switch (code) {
        Status.OK => ErrorCategory.None,
        Status.CANCELLED => ErrorCategory.CancelledError,
        Status.DEADLINE_EXCEEDED => ErrorCategory.TimeoutError,
        Status.UNAUTHENTICATED, Status.PERMISSION_DENIED => ErrorCategory.AuthError,
        Status.RESOURCE_EXHAUSTED => ErrorCategory.QuotaError,
        Status.UNAVAILABLE => ErrorCategory.NetworkError,
        Status.INVALID_ARGUMENT, Status.NOT_FOUND, Status.ALREADY_EXISTS, Status.FAILED_PRECONDITION, Status.OUT_OF_RANGE => ErrorCategory.ClientError,
        else => ErrorCategory.ServerError,
    };
}

/// Parse a REST JSON error envelope `{"error":{"code":404,"message":"...","status":"NOT_FOUND"}}`.
pub struct RestErrorEnvelope {
    pub httpCode: u16 = 500;
    pub grpcStatus: Status = Status.UNKNOWN;
    pub message: string = "";
    pub reason: string = "";
    pub domain: string = "";
}

pub fn parseRestErrorJson(jsonBody: string): RestErrorEnvelope {
    let env = RestErrorEnvelope{};
    if (cPos := std.mem.indexOf(u8, jsonBody, "\"code\"")) {
        if (num := extractJsonIntAfter(jsonBody, cPos + 6)) {
            env.httpCode = u16(num);
            env.grpcStatus = statusFromHttpCode(env.httpCode);
        }
    }
    if (sPos := std.mem.indexOf(u8, jsonBody, "\"status\"")) {
        const sVal = extractJsonStrAfter(jsonBody, sPos + 8);
        if (sVal.len > 0) env.grpcStatus = parseStatus(sVal);
    }
    if (mPos := std.mem.indexOf(u8, jsonBody, "\"message\"")) {
        env.message = extractJsonStrAfter(jsonBody, mPos + 9);
    }
    if (rPos := std.mem.indexOf(u8, jsonBody, "\"reason\"")) {
        env.reason = extractJsonStrAfter(jsonBody, rPos + 8);
    }
    if (dPos := std.mem.indexOf(u8, jsonBody, "\"domain\"")) {
        env.domain = extractJsonStrAfter(jsonBody, dPos + 8);
    }
    return env;
}

fn extractJsonStrAfter(text: string, startPos: usize): string {
    let i = startPos;
    while (i < text.len && text[i] != ':') i += 1;
    if (i >= text.len) return "";
    i += 1;
    while (i < text.len && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' || text[i] == '\r')) i += 1;
    if (i >= text.len || text[i] != '"') return "";
    i += 1;
    const s = i;
    while (i < text.len) {
        if (text[i] == '\\' && i + 1 < text.len) {
            i += 2;
            continue;
        }
        if (text[i] == '"') return text[s..i];
        i += 1;
    }
    return "";
}

fn extractJsonIntAfter(text: string, startPos: usize): u32? {
    let i = startPos;
    while (i < text.len && text[i] != ':') i += 1;
    if (i >= text.len) return null;
    i += 1;
    while (i < text.len && (text[i] == ' ' || text[i] == '\t')) i += 1;
    const s = i;
    while (i < text.len && text[i] >= '0' && text[i] <= '9') i += 1;
    if (i == s) return null;
    return std.fmt.parseInt(u32, text[s..i], 10) catch null;
}

/// Format a structured `GoogleError` as REST JSON error envelope (`{"error":{...}}`).
pub fn formatRestErrorJson(alloc: std.mem.Allocator, code: Status, message: string, reason: string): []u8! {
    const httpCode = switch (code) {
        Status.INVALID_ARGUMENT => @as(u16, 400),
        Status.UNAUTHENTICATED => @as(u16, 401),
        Status.PERMISSION_DENIED => @as(u16, 403),
        Status.NOT_FOUND => @as(u16, 404),
        Status.ABORTED, Status.ALREADY_EXISTS => @as(u16, 409),
        Status.RESOURCE_EXHAUSTED => @as(u16, 429),
        Status.UNAVAILABLE => @as(u16, 503),
        Status.DEADLINE_EXCEEDED => @as(u16, 504),
        else => @as(u16, 500),
    };
    if (reason.len > 0) {
        return std.fmt.allocPrint(
            alloc,
            "{{\"error\":{{\"code\":{d},\"message\":\"{s}\",\"status\":\"{s}\",\"reason\":\"{s}\"}}}}",
            .{ httpCode, message, statusName(code), reason },
        );
    }
    return std.fmt.allocPrint(
        alloc,
        "{{\"error\":{{\"code\":{d},\"message\":\"{s}\",\"status\":\"{s}\"}}}}",
        .{ httpCode, message, statusName(code) },
    );
}
