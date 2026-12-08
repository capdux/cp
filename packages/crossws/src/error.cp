const std = @import("std");
import { CloseCode, CloseCodeValidator } from "cap:ws";

pub const MAX_CLOSE_REASON_BYTES: usize = 123;

pub enum WSErrorCode: u16 {
    NormalClosure = 1000,
    GoingAway = 1001,
    ProtocolError = 1002,
    UnsupportedData = 1003,
    NoStatusReceived = 1005,
    AbnormalClosure = 1006,
    InvalidPayload = 1007,
    PolicyViolation = 1008,
    MessageTooBig = 1009,
    MandatoryExtension = 1010,
    InternalError = 1011,
    ServiceRestart = 1012,
    TryAgainLater = 1013,
    BadGateway = 1014,
    TlsHandshake = 1015,
}

pub struct WSError {
    message: string = "",
    code: u16 = 1011,
    cause: string = "",
    recoverable: bool = false,
}

pub fn createWSError(message: string, code: u16, cause: string): WSError {
    return WSError {
        message: message,
        code: code,
        cause: cause,
        recoverable: code == 1000 || code == 1001 || code == 1012 || code == 1013,
    };
}

pub fn isReservedCloseCode(code: u16): bool {
    return code == 1004 || code == 1005 || code == 1006 || code == 1015;
}

pub fn isValidCloseCode(code: u16): bool {
    if (CloseCodeValidator.isValidWireCloseCode(code)) return true;
    return false;
}

pub fn remapIncomingCloseCode(code: u16): u16 {
    if (code == 1005 || code == 1006 || code == 1015) return 1000;
    if (code < 1000 || code > 4999) return 1000;
    if (code == 1004 || (code >= 1016 && code < 3000)) return 1000;
    return code;
}

pub fn normalizeOutgoingCloseCode(code: u16?): u16 {
    if (c := code) {
        if (c == 1000) return 1000;
        if (c >= 3000 && c <= 4999) return c;
        if (c >= 1001 && c <= 1014 && !isReservedCloseCode(c)) return c;
        return 1000;
    }
    return 1000;
}

pub fn truncateCloseReason(reason: string): string {
    if (reason.len <= MAX_CLOSE_REASON_BYTES) return reason;
    // Avoid splitting multi-byte UTF-8 continuation bytes (0x80..0xBF)
    let cut = MAX_CLOSE_REASON_BYTES;
    while (cut > 0 && (reason[cut] & 0xC0) == 0x80) {
        cut -= 1;
    }
    return reason[0..cut];
}

pub fn closeCodeName(code: u16): string {
    if (code == 1000) return "Normal Closure";
    if (code == 1001) return "Going Away";
    if (code == 1002) return "Protocol Error";
    if (code == 1003) return "Unsupported Data";
    if (code == 1005) return "No Status Received";
    if (code == 1006) return "Abnormal Closure";
    if (code == 1007) return "Invalid Frame Payload Data";
    if (code == 1008) return "Policy Violation";
    if (code == 1009) return "Message Too Big";
    if (code == 1010) return "Mandatory Extension";
    if (code == 1011) return "Internal Error";
    if (code == 1012) return "Service Restart";
    if (code == 1013) return "Try Again Later";
    if (code == 1014) return "Bad Gateway";
    if (code == 1015) return "TLS Handshake";
    if (code >= 3000 && code <= 3999) return "Library Close Code";
    if (code >= 4000 && code <= 4999) return "Application Close Code";
    return "Unknown Close Code";
}

pub fn defaultCloseCode(): u16 {
    const c: u16 = @intFromEnum(CloseCode.NormalClosure);
    return c;
}
