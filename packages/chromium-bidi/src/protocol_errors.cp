// packages/chromium-bidi/src/protocol_errors.cp
// Pure-CP port of `chromium-bidi@161.0.8208-0` `src/protocol/ErrorResponse.js` and `chromium-bidi.js`:
// All W3C WebDriver BiDi error codes, BidiException, Command/Success/Error/Event envelopes.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// Canonical W3C WebDriver BiDi error codes (`protocol/ErrorResponse.js`).
pub enum ErrorCode {
    InvalidArgument = 0,
    InvalidSelector = 1,
    InvalidSessionId = 2,
    InvalidWebExtension = 3,
    MoveTargetOutOfBounds = 4,
    NoSuchAlert = 5,
    NoSuchElement = 6,
    NoSuchFrame = 7,
    NoSuchHandle = 8,
    NoSuchHistoryEntry = 9,
    NoSuchIntercept = 10,
    NoSuchNetworkCollector = 11,
    NoSuchNetworkData = 12,
    NoSuchNode = 13,
    NoSuchRequest = 14,
    NoSuchScript = 15,
    NoSuchStoragePartition = 16,
    NoSuchUserContext = 17,
    NoSuchWebExtension = 18,
    SessionNotCreated = 19,
    UnableToCaptureScreen = 20,
    UnableToCloseBrowser = 21,
    UnableToSetCookie = 22,
    UnableToSetFileInput = 23,
    UnavailableNetworkData = 24,
    UnderspecifiedStoragePartition = 25,
    UnknownCommand = 26,
    UnknownError = 27,
    UnsupportedOperation = 28,
}

/// Convert `ErrorCode` enum to canonical W3C WebDriver BiDi string.
pub fn errorCodeStr(code: ErrorCode): string {
    return switch (code) {
        ErrorCode.InvalidArgument => "invalid argument",
        ErrorCode.InvalidSelector => "invalid selector",
        ErrorCode.InvalidSessionId => "invalid session id",
        ErrorCode.InvalidWebExtension => "invalid web extension",
        ErrorCode.MoveTargetOutOfBounds => "move target out of bounds",
        ErrorCode.NoSuchAlert => "no such alert",
        ErrorCode.NoSuchElement => "no such element",
        ErrorCode.NoSuchFrame => "no such frame",
        ErrorCode.NoSuchHandle => "no such handle",
        ErrorCode.NoSuchHistoryEntry => "no such history entry",
        ErrorCode.NoSuchIntercept => "no such intercept",
        ErrorCode.NoSuchNetworkCollector => "no such network collector",
        ErrorCode.NoSuchNetworkData => "no such network data",
        ErrorCode.NoSuchNode => "no such node",
        ErrorCode.NoSuchRequest => "no such request",
        ErrorCode.NoSuchScript => "no such script",
        ErrorCode.NoSuchStoragePartition => "no such storage partition",
        ErrorCode.NoSuchUserContext => "no such user context",
        ErrorCode.NoSuchWebExtension => "no such web extension",
        ErrorCode.SessionNotCreated => "session not created",
        ErrorCode.UnableToCaptureScreen => "unable to capture screen",
        ErrorCode.UnableToCloseBrowser => "unable to close browser",
        ErrorCode.UnableToSetCookie => "unable to set cookie",
        ErrorCode.UnableToSetFileInput => "unable to set file input",
        ErrorCode.UnavailableNetworkData => "unavailable network data",
        ErrorCode.UnderspecifiedStoragePartition => "underspecified storage partition",
        ErrorCode.UnknownCommand => "unknown command",
        ErrorCode.UnknownError => "unknown error",
        ErrorCode.UnsupportedOperation => "unsupported operation",
    };
}

/// Parse canonical W3C WebDriver BiDi error string to `ErrorCode`.
pub fn parseErrorCode(raw: string): ErrorCode {
    if (eqIgnoreCase(raw, "invalid argument")) return ErrorCode.InvalidArgument;
    if (eqIgnoreCase(raw, "invalid selector")) return ErrorCode.InvalidSelector;
    if (eqIgnoreCase(raw, "invalid session id")) return ErrorCode.InvalidSessionId;
    if (eqIgnoreCase(raw, "invalid web extension")) return ErrorCode.InvalidWebExtension;
    if (eqIgnoreCase(raw, "move target out of bounds")) return ErrorCode.MoveTargetOutOfBounds;
    if (eqIgnoreCase(raw, "no such alert")) return ErrorCode.NoSuchAlert;
    if (eqIgnoreCase(raw, "no such element")) return ErrorCode.NoSuchElement;
    if (eqIgnoreCase(raw, "no such frame")) return ErrorCode.NoSuchFrame;
    if (eqIgnoreCase(raw, "no such handle")) return ErrorCode.NoSuchHandle;
    if (eqIgnoreCase(raw, "no such history entry")) return ErrorCode.NoSuchHistoryEntry;
    if (eqIgnoreCase(raw, "no such intercept")) return ErrorCode.NoSuchIntercept;
    if (eqIgnoreCase(raw, "no such network collector")) return ErrorCode.NoSuchNetworkCollector;
    if (eqIgnoreCase(raw, "no such network data")) return ErrorCode.NoSuchNetworkData;
    if (eqIgnoreCase(raw, "no such node")) return ErrorCode.NoSuchNode;
    if (eqIgnoreCase(raw, "no such request")) return ErrorCode.NoSuchRequest;
    if (eqIgnoreCase(raw, "no such script")) return ErrorCode.NoSuchScript;
    if (eqIgnoreCase(raw, "no such storage partition")) return ErrorCode.NoSuchStoragePartition;
    if (eqIgnoreCase(raw, "no such user context")) return ErrorCode.NoSuchUserContext;
    if (eqIgnoreCase(raw, "no such web extension")) return ErrorCode.NoSuchWebExtension;
    if (eqIgnoreCase(raw, "session not created")) return ErrorCode.SessionNotCreated;
    if (eqIgnoreCase(raw, "unable to capture screen")) return ErrorCode.UnableToCaptureScreen;
    if (eqIgnoreCase(raw, "unable to close browser")) return ErrorCode.UnableToCloseBrowser;
    if (eqIgnoreCase(raw, "unable to set cookie")) return ErrorCode.UnableToSetCookie;
    if (eqIgnoreCase(raw, "unable to set file input")) return ErrorCode.UnableToSetFileInput;
    if (eqIgnoreCase(raw, "unavailable network data")) return ErrorCode.UnavailableNetworkData;
    if (eqIgnoreCase(raw, "underspecified storage partition")) return ErrorCode.UnderspecifiedStoragePartition;
    if (eqIgnoreCase(raw, "unknown command")) return ErrorCode.UnknownCommand;
    if (eqIgnoreCase(raw, "unsupported operation")) return ErrorCode.UnsupportedOperation;
    return ErrorCode.UnknownError;
}

/// WebDriver BiDi structured exception (`Exception` hierarchy in `ErrorResponse.js`).
pub struct BidiException {
    pub errorCode: ErrorCode = ErrorCode.UnknownError;
    pub message: string = "";
    pub stacktrace: string = "";

    pub static fn invalidArgument(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.InvalidArgument, message: msg };
    }

    pub static fn noSuchFrame(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.NoSuchFrame, message: msg };
    }

    pub static fn noSuchNode(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.NoSuchNode, message: msg };
    }

    pub static fn noSuchScript(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.NoSuchScript, message: msg };
    }

    pub static fn noSuchIntercept(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.NoSuchIntercept, message: msg };
    }

    pub static fn noSuchRequest(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.NoSuchRequest, message: msg };
    }

    pub static fn noSuchUserContext(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.NoSuchUserContext, message: msg };
    }

    pub static fn unknownCommand(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.UnknownCommand, message: msg };
    }

    pub static fn unsupportedOperation(msg: string): BidiException {
        return BidiException{ errorCode: ErrorCode.UnsupportedOperation, message: msg };
    }

    /// Format as W3C WebDriver BiDi JSON error response message.
    pub fn toErrorResponseJson(alloc: std.mem.Allocator, commandId: u64): []u8! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"id\":{d},\"type\":\"error\",\"error\":\"{s}\",\"message\":\"{s}\"}}",
            .{ commandId, errorCodeStr(_.errorCode), _.message },
        );
    }
}

/// WebDriver BiDi message envelope type (`success` | `error` | `event` | `command`).
pub enum BidiMessageType {
    Command = 0,
    Success = 1,
    Error = 2,
    Event = 3,
}

/// Incoming WebDriver BiDi command envelope.
pub struct BidiCommand {
    pub id: u64 = 0;
    pub method: string = "";
    pub paramsJson: string = "{}";
    pub channel: string = "";
}

/// Outgoing WebDriver BiDi response or event envelope.
pub struct BidiOutgoingMessage {
    pub msgType: BidiMessageType = BidiMessageType.Success;
    pub id: u64 = 0;
    pub method: string = ""; // populated for Event
    pub payloadJson: string = "{}";
    pub errorCode: ErrorCode = ErrorCode.UnknownError;
    pub errorMessage: string = "";
    pub channel: string = "";

    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        return switch (_.msgType) {
            BidiMessageType.Success => std.fmt.allocPrint(
                alloc,
                "{{\"id\":{d},\"type\":\"success\",\"result\":{s}}}",
                .{ _.id, _.payloadJson },
            ),
            BidiMessageType.Error => std.fmt.allocPrint(
                alloc,
                "{{\"id\":{d},\"type\":\"error\",\"error\":\"{s}\",\"message\":\"{s}\"}}",
                .{ _.id, errorCodeStr(_.errorCode), _.errorMessage },
            ),
            BidiMessageType.Event => std.fmt.allocPrint(
                alloc,
                "{{\"type\":\"event\",\"method\":\"{s}\",\"params\":{s}}}",
                .{ _.method, _.payloadJson },
            ),
            BidiMessageType.Command => std.fmt.allocPrint(
                alloc,
                "{{\"id\":{d},\"method\":\"{s}\",\"params\":{s}}}",
                .{ _.id, _.method, _.payloadJson },
            ),
        };
    }
}

/// Extract domain prefix from a BiDi method or event name (`"browsingContext.navigate"` -> `"browsingContext"`).
pub fn extractBidiDomain(methodOrEvent: string): string {
    if (dot := std.mem.indexOfScalar(u8, methodOrEvent, '.')) {
        return methodOrEvent[0..dot];
    }
    return methodOrEvent;
}

/// Extract action suffix from a BiDi method or event name (`"browsingContext.navigate"` -> `"navigate"`).
pub fn extractBidiAction(methodOrEvent: string): string {
    if (dot := std.mem.indexOfScalar(u8, methodOrEvent, '.')) {
        return methodOrEvent[dot + 1 ..];
    }
    return "";
}
