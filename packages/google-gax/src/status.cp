// packages/google-gax/src/status.cp
// Pure-CP port of `google-gax@6.18.0` `status.js`, `googleError.js`, and `warnings.js`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";

/// Canonical gRPC status codes (`src/status.js`).
pub enum Status {
    OK = 0,
    CANCELLED = 1,
    UNKNOWN = 2,
    INVALID_ARGUMENT = 3,
    DEADLINE_EXCEEDED = 4,
    NOT_FOUND = 5,
    ALREADY_EXISTS = 6,
    PERMISSION_DENIED = 7,
    RESOURCE_EXHAUSTED = 8,
    FAILED_PRECONDITION = 9,
    ABORTED = 10,
    OUT_OF_RANGE = 11,
    UNIMPLEMENTED = 12,
    INTERNAL = 13,
    UNAVAILABLE = 14,
    DATA_LOSS = 15,
    UNAUTHENTICATED = 16,
}

/// Return canonical gRPC status name string.
pub fn statusName(s: Status): string {
    return switch (s) {
        Status.OK => "OK",
        Status.CANCELLED => "CANCELLED",
        Status.UNKNOWN => "UNKNOWN",
        Status.INVALID_ARGUMENT => "INVALID_ARGUMENT",
        Status.DEADLINE_EXCEEDED => "DEADLINE_EXCEEDED",
        Status.NOT_FOUND => "NOT_FOUND",
        Status.ALREADY_EXISTS => "ALREADY_EXISTS",
        Status.PERMISSION_DENIED => "PERMISSION_DENIED",
        Status.RESOURCE_EXHAUSTED => "RESOURCE_EXHAUSTED",
        Status.FAILED_PRECONDITION => "FAILED_PRECONDITION",
        Status.ABORTED => "ABORTED",
        Status.OUT_OF_RANGE => "OUT_OF_RANGE",
        Status.UNIMPLEMENTED => "UNIMPLEMENTED",
        Status.INTERNAL => "INTERNAL",
        Status.UNAVAILABLE => "UNAVAILABLE",
        Status.DATA_LOSS => "DATA_LOSS",
        Status.UNAUTHENTICATED => "UNAUTHENTICATED",
    };
}

/// Parse gRPC status code from string name or integer code.
pub fn parseStatus(name: string): Status {
    if (eqIgnoreCase(name, "OK") || std.mem.eql(u8, name, "0")) return Status.OK;
    if (eqIgnoreCase(name, "CANCELLED") || std.mem.eql(u8, name, "1")) return Status.CANCELLED;
    if (eqIgnoreCase(name, "UNKNOWN") || std.mem.eql(u8, name, "2")) return Status.UNKNOWN;
    if (eqIgnoreCase(name, "INVALID_ARGUMENT") || std.mem.eql(u8, name, "3")) return Status.INVALID_ARGUMENT;
    if (eqIgnoreCase(name, "DEADLINE_EXCEEDED") || std.mem.eql(u8, name, "4")) return Status.DEADLINE_EXCEEDED;
    if (eqIgnoreCase(name, "NOT_FOUND") || std.mem.eql(u8, name, "5")) return Status.NOT_FOUND;
    if (eqIgnoreCase(name, "ALREADY_EXISTS") || std.mem.eql(u8, name, "6")) return Status.ALREADY_EXISTS;
    if (eqIgnoreCase(name, "PERMISSION_DENIED") || std.mem.eql(u8, name, "7")) return Status.PERMISSION_DENIED;
    if (eqIgnoreCase(name, "RESOURCE_EXHAUSTED") || std.mem.eql(u8, name, "8")) return Status.RESOURCE_EXHAUSTED;
    if (eqIgnoreCase(name, "FAILED_PRECONDITION") || std.mem.eql(u8, name, "9")) return Status.FAILED_PRECONDITION;
    if (eqIgnoreCase(name, "ABORTED") || std.mem.eql(u8, name, "10")) return Status.ABORTED;
    if (eqIgnoreCase(name, "OUT_OF_RANGE") || std.mem.eql(u8, name, "11")) return Status.OUT_OF_RANGE;
    if (eqIgnoreCase(name, "UNIMPLEMENTED") || std.mem.eql(u8, name, "12")) return Status.UNIMPLEMENTED;
    if (eqIgnoreCase(name, "INTERNAL") || std.mem.eql(u8, name, "13")) return Status.INTERNAL;
    if (eqIgnoreCase(name, "UNAVAILABLE") || std.mem.eql(u8, name, "14")) return Status.UNAVAILABLE;
    if (eqIgnoreCase(name, "DATA_LOSS") || std.mem.eql(u8, name, "15")) return Status.DATA_LOSS;
    if (eqIgnoreCase(name, "UNAUTHENTICATED") || std.mem.eql(u8, name, "16")) return Status.UNAUTHENTICATED;
    return Status.UNKNOWN;
}

/// Convert HTTP status code to canonical gRPC `Status` (`rpcStatusFromHttpStatusCode`).
pub fn statusFromHttpCode(httpCode: u16): Status {
    if (httpCode >= 200 && httpCode < 300) return Status.OK;
    return switch (httpCode) {
        400 => Status.INVALID_ARGUMENT,
        401 => Status.UNAUTHENTICATED,
        403 => Status.PERMISSION_DENIED,
        404 => Status.NOT_FOUND,
        409 => Status.ABORTED,
        412 => Status.FAILED_PRECONDITION,
        429 => Status.RESOURCE_EXHAUSTED,
        499 => Status.CANCELLED,
        500 => Status.INTERNAL,
        501 => Status.UNIMPLEMENTED,
        503 => Status.UNAVAILABLE,
        504 => Status.DEADLINE_EXCEEDED,
        else => if (httpCode >= 400 && httpCode < 500) Status.FAILED_PRECONDITION else Status.UNKNOWN,
    };
}

/// Convert canonical gRPC `Status` to standard HTTP status code.
pub fn httpCodeFromStatus(s: Status): u16 {
    return switch (s) {
        Status.OK => 200,
        Status.CANCELLED => 499,
        Status.UNKNOWN => 500,
        Status.INVALID_ARGUMENT => 400,
        Status.DEADLINE_EXCEEDED => 504,
        Status.NOT_FOUND => 404,
        Status.ALREADY_EXISTS => 409,
        Status.PERMISSION_DENIED => 403,
        Status.RESOURCE_EXHAUSTED => 429,
        Status.FAILED_PRECONDITION => 400,
        Status.ABORTED => 409,
        Status.OUT_OF_RANGE => 400,
        Status.UNIMPLEMENTED => 501,
        Status.INTERNAL => 500,
        Status.UNAVAILABLE => 503,
        Status.DATA_LOSS => 500,
        Status.UNAUTHENTICATED => 401,
    };
}

/// Check if a status code is generally retryable by default.
pub fn isDefaultRetryable(s: Status): bool {
    return s == Status.UNAVAILABLE || s == Status.DEADLINE_EXCEEDED || s == Status.RESOURCE_EXHAUSTED || s == Status.ABORTED;
}

/// Standard `google.rpc.ErrorInfo` detail (`src/googleError.js`).
pub struct ErrorInfoDetail {
    pub reason: string = "";
    pub domain: string = "";
    pub metadataKeys: ManagedVec<string>? = null;
    pub metadataVals: ManagedVec<string>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.metadataKeys != null) {
            const v = &_.metadataKeys.?;
            v.deinit();
            _.metadataKeys = null;
        }
        if (_.metadataVals != null) {
            const v = &_.metadataVals.?;
            v.deinit();
            _.metadataVals = null;
        }
    }

    pub fn addMeta(*_, alloc: std.mem.Allocator, k: string, v: string): void! {
        if (_.metadataKeys == null) {
            _.metadataKeys = ManagedVec<string>.init(alloc);
        }
        if (_.metadataVals == null) {
            _.metadataVals = ManagedVec<string>.init(alloc);
        }
        const kv = &_.metadataKeys.?;
        const vv = &_.metadataVals.?;
        try kv.push(k);
        try vv.push(v);
    }

    pub fn getMeta(k: string): string? {
        if (_.metadataKeys == null || _.metadataVals == null) return null;
        const kv = &_.metadataKeys.?;
        const vv = &_.metadataVals.?;
        const kslice = kv.asSlice();
        const vslice = vv.asSlice();
        let i: usize = 0;
        while (i < kslice.len) {
            if (std.mem.eql(u8, kslice[i], k)) return vslice[i];
            i += 1;
        }
        return null;
    }
}

/// `google.rpc.RetryInfo` detail.
pub struct RetryInfoDetail {
    pub retryDelayMs: u64 = 0;
}

/// `google.rpc.BadRequest.FieldViolation` detail.
pub struct FieldViolation {
    pub field: string = "";
    pub description: string = "";
}

/// `google.rpc.QuotaFailure.Violation` detail.
pub struct QuotaViolation {
    pub subject: string = "";
    pub description: string = "";
}

/// `google.rpc.Help.Link` detail.
pub struct HelpLink {
    pub description: string = "";
    pub url: string = "";
}

/// `google.rpc.ResourceInfo` detail.
pub struct ResourceInfoDetail {
    pub resourceType: string = "";
    pub resourceName: string = "";
    pub owner: string = "";
    pub description: string = "";
}

/// Rich `GoogleError` carrying gRPC status code, message, note, and `google.rpc.*` error details.
pub struct GoogleError {
    pub code: Status;
    pub message: string;
    pub note: string;
    pub reason: string;
    pub domain: string;
    pub retryDelayMs: u64?;
    pub fieldViolations: ManagedVec<FieldViolation>? = null;
    pub quotaViolations: ManagedVec<QuotaViolation>? = null;
    pub helpLinks: ManagedVec<HelpLink>? = null;
    pub resourceInfo: ResourceInfoDetail?;

    pub static fn init(code: Status, message: string): GoogleError {
        return GoogleError{
            code: code,
            message: message,
            note: "",
            reason: "",
            domain: "",
            retryDelayMs: null,
            fieldViolations: null,
            quotaViolations: null,
            helpLinks: null,
            resourceInfo: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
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
        if (_.helpLinks != null) {
            const v = &_.helpLinks.?;
            v.deinit();
            _.helpLinks = null;
        }
    }

    pub fn setErrorInfo(*_, reason: string, domain: string) {
        _.reason = reason;
        _.domain = domain;
    }

    pub fn addFieldViolation(*_, alloc: std.mem.Allocator, field: string, desc: string): void! {
        if (_.fieldViolations == null) {
            _.fieldViolations = ManagedVec<FieldViolation>.init(alloc);
        }
        const v = &_.fieldViolations.?;
        try v.push(FieldViolation{ field: field, description: desc });
    }

    pub fn addQuotaViolation(*_, alloc: std.mem.Allocator, subject: string, desc: string): void! {
        if (_.quotaViolations == null) {
            _.quotaViolations = ManagedVec<QuotaViolation>.init(alloc);
        }
        const v = &_.quotaViolations.?;
        try v.push(QuotaViolation{ subject: subject, description: desc });
    }

    pub fn addHelpLink(*_, alloc: std.mem.Allocator, desc: string, url: string): void! {
        if (_.helpLinks == null) {
            _.helpLinks = ManagedVec<HelpLink>.init(alloc);
        }
        const v = &_.helpLinks.?;
        try v.push(HelpLink{ description: desc, url: url });
    }

    /// Format a full diagnostic string matching `GoogleError.prototype.toString`.
    pub fn format(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        const header = try std.fmt.allocPrint(alloc, "GoogleError[{d} {s}]: {s}", .{ @intFromEnum(_.code), statusName(_.code), _.message });
        defer { unsafe { alloc.free(header); } }
        try out.appendSlice(header);
        if (_.reason.len > 0) {
            try out.appendSlice(" (reason=");
            try out.appendSlice(_.reason);
            if (_.domain.len > 0) {
                try out.appendSlice(", domain=");
                try out.appendSlice(_.domain);
            }
            try out.appendByte(')');
        }
        if (_.note.len > 0) {
            try out.appendSlice(" - ");
            try out.appendSlice(_.note);
        }
        return out.toOwnedSlice();
    }
}

/// Deduplicating runtime warning registry (`src/warnings.js` `warn(code, message)`).
pub struct WarningRegistry {
    pub emittedCodes: ManagedVec<string>? = null;
    pub messages: ManagedVec<string>? = null;

    pub static fn init(): WarningRegistry {
        return WarningRegistry{
            emittedCodes: null,
            messages: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.emittedCodes != null) {
            const v = &_.emittedCodes.?;
            v.deinit();
            _.emittedCodes = null;
        }
        if (_.messages != null) {
            const v = &_.messages.?;
            v.deinit();
            _.messages = null;
        }
    }

    /// Emit warning once per unique `code`; returns `true` if newly emitted.
    pub fn warnOnce(*_, alloc: std.mem.Allocator, code: string, message: string): bool! {
        if (_.emittedCodes != null) {
            const v = &_.emittedCodes.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i], code)) return false;
                i += 1;
            }
        }
        if (_.emittedCodes == null) {
            _.emittedCodes = ManagedVec<string>.init(alloc);
        }
        if (_.messages == null) {
            _.messages = ManagedVec<string>.init(alloc);
        }
        const cv = &_.emittedCodes.?;
        const mv = &_.messages.?;
        try cv.push(code);
        try mv.push(message);
        return true;
    }

    pub fn count(): usize {
        if (_.emittedCodes == null) return 0;
        const v = &_.emittedCodes.?;
        return v.length();
    }
}
