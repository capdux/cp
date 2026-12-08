// packages/nodemailer/src/errors.cp
// Nodemailer error codes, structured NodemailerError, and RFC 5321 SMTP
// reply code classification helpers.

const std = @import("std");

pub const ErrorCode = enum(u8) {
    ECONNECTION = 0,
    EAUTH = 1,
    EENVELOPE = 2,
    ETIMEDOUT = 3,
    EMESSAGE = 4,
    EPROTOCOL = 5,
    ESTREAM = 6,
    EDKIM = 7,
    EOAUTH = 8,
    ESOCKET = 9,
    EDNS = 10,
    ETLS = 11,
    EPARSE = 12,
    EMIME = 13,
    EPROXY = 14,
    EFETCH = 15,
    ESENDMAIL = 16,
    ESES = 17,

    pub fn codeName(): []const u8 {
        return switch (_) {
            .ECONNECTION => "ECONNECTION",
            .EAUTH => "EAUTH",
            .EENVELOPE => "EENVELOPE",
            .ETIMEDOUT => "ETIMEDOUT",
            .EMESSAGE => "EMESSAGE",
            .EPROTOCOL => "EPROTOCOL",
            .ESTREAM => "ESTREAM",
            .EDKIM => "EDKIM",
            .EOAUTH => "EOAUTH",
            .ESOCKET => "ESOCKET",
            .EDNS => "EDNS",
            .ETLS => "ETLS",
            .EPARSE => "EPARSE",
            .EMIME => "EMIME",
            .EPROXY => "EPROXY",
            .EFETCH => "EFETCH",
            .ESENDMAIL => "ESENDMAIL",
            .ESES => "ESES",
        };
    }

    pub fn defaultMessage(): []const u8 {
        return switch (_) {
            .ECONNECTION => "Connection failed",
            .EAUTH => "Authentication failed",
            .EENVELOPE => "Invalid envelope",
            .ETIMEDOUT => "Connection timed out",
            .EMESSAGE => "Message rejected",
            .EPROTOCOL => "SMTP protocol error",
            .ESTREAM => "Stream error",
            .EDKIM => "DKIM signing failed",
            .EOAUTH => "XOAUTH2 token error",
            .ESOCKET => "Socket error",
            .EDNS => "DNS lookup failed",
            .ETLS => "TLS handshake failed",
            .EPARSE => "Parse error",
            .EMIME => "MIME encoding error",
            .EPROXY => "HTTP proxy connection failed",
            .EFETCH => "HTTP fetch failed",
            .ESENDMAIL => "Sendmail execution failed",
            .ESES => "AWS SES send failed",
        };
    }

    pub fn isRetryable(): bool {
        return switch (_) {
            .ECONNECTION, .ETIMEDOUT, .ESOCKET, .EDNS, .EPROXY => true,
            else => false,
        };
    }
};

pub const SmtpReplyClass = enum(u8) {
    positive_preliminary = 1,
    positive_completion = 2,
    positive_intermediate = 3,
    transient_negative = 4,
    permanent_negative = 5,
    unknown = 0,
};

pub fn classifySmtpReplyCode(code: u16): SmtpReplyClass {
    if (code >= 100 and code < 200) return .positive_preliminary;
    if (code >= 200 and code < 300) return .positive_completion;
    if (code >= 300 and code < 400) return .positive_intermediate;
    if (code >= 400 and code < 500) return .transient_negative;
    if (code >= 500 and code < 600) return .permanent_negative;
    return .unknown;
}

pub fn isSmtpSuccess(code: u16): bool {
    return code >= 200 and code < 400;
}

pub fn isSmtpTransientFailure(code: u16): bool {
    return code >= 400 and code < 500;
}

pub fn isSmtpPermanentFailure(code: u16): bool {
    return code >= 500 and code < 600;
}

pub fn smtpCodeDescription(code: u16): []const u8 {
    return switch (code) {
        211 => "System status, or system help reply",
        214 => "Help message",
        220 => "Service ready",
        221 => "Service closing transmission channel",
        235 => "Authentication succeeded",
        250 => "Requested mail action okay, completed",
        251 => "User not local; will forward",
        252 => "Cannot VRFY user, but will accept message",
        334 => "Server challenge",
        354 => "Start mail input; end with <CRLF>.<CRLF>",
        421 => "Service not available, closing transmission channel",
        450 => "Requested mail action not taken: mailbox unavailable",
        451 => "Requested action aborted: local error in processing",
        452 => "Requested action not taken: insufficient system storage",
        454 => "Temporary authentication failure",
        455 => "Server unable to accommodate parameters",
        500 => "Syntax error, command unrecognized",
        501 => "Syntax error in parameters or arguments",
        502 => "Command not implemented",
        503 => "Bad sequence of commands",
        504 => "Command parameter not implemented",
        530 => "Authentication required",
        534 => "Authentication mechanism is too weak",
        535 => "Authentication credentials invalid",
        538 => "Encryption required for requested authentication mechanism",
        550 => "Requested action not taken: mailbox unavailable",
        551 => "User not local; please try forward path",
        552 => "Requested mail action aborted: exceeded storage allocation",
        553 => "Requested action not taken: mailbox name not allowed",
        554 => "Transaction failed",
        555 => "MAIL FROM/RCPT TO parameters not recognized",
        else => "Unknown SMTP reply code",
    };
}

pub struct NodemailerError {
    alloc: std.mem.Allocator,
    code: ErrorCode,
    message: []u8,
    response: ([]u8)? = null,
    responseCode: u16? = null,
    command: ([]u8)? = null,
    rejected: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator, code: ErrorCode, message: []const u8): !NodemailerError {
        const msg = if (message.len > 0) message else code.defaultMessage();
        return .{
            alloc: alloc,
            code: code,
            message: try alloc.dupe(u8, msg),
            response: null,
            responseCode: null,
            command: null,
            rejected: .empty,
        };
    }

    pub static fn withSmtpResponse(
        alloc: std.mem.Allocator,
        code: ErrorCode,
        message: []const u8,
        command: []const u8,
        response_code: u16,
        response: []const u8,
    ): !NodemailerError {
        let err = try NodemailerError.init(alloc, code, message);
        errdefer err.deinit();
        err.command = try alloc.dupe(u8, command);
        err.responseCode = response_code;
        err.response = try alloc.dupe(u8, response);
        return err;
    }

    pub fn deinit(*_) {
        _.alloc.free(_.message);
        if (r := _.response) _.alloc.free(r);
        if (c := _.command) _.alloc.free(c);
        for (rej of _.rejected.items) _.alloc.free(rej);
        _.rejected.deinit(_.alloc);
    }

    pub fn addRejected(*_, addr: []const u8): !void {
        try _.rejected.append(_.alloc, try _.alloc.dupe(u8, addr));
    }

    pub fn isTemporary(): bool {
        if (rc := _.responseCode) {
            return isSmtpTransientFailure(rc);
        }
        return _.code.isRetryable();
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.code.codeName());
        try out.appendSlice(alloc, ": ");
        try out.appendSlice(alloc, _.message);
        if (cmd := _.command) {
            try out.appendSlice(alloc, " [cmd=");
            try out.appendSlice(alloc, cmd);
            try out.append(alloc, ']');
        }
        if (rc := _.responseCode) {
            let buf: [24]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, " (SMTP {d})", .{rc}) catch "";
            try out.appendSlice(alloc, s);
        }
        return try out.toOwnedSlice(alloc);
    }
}
