// W3C WebDriver Classic Standard Error Codes, HTTP Status Mapping & Wire Response Codecs.
// Aligned with W3C WebDriver §6.6 Errors and moli-protocol-webdriver-classic (types.rs, responses.rs, commands/errors.rs).

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicErrorCode {
    ElementClickIntercepted,
    ElementNotInteractable,
    InsecureCertificate,
    InvalidArgument,
    InvalidCookieDomain,
    InvalidElementState,
    InvalidSelector,
    InvalidSessionId,
    JavascriptError,
    MoveTargetOutOfBounds,
    NoSuchAlert,
    NoSuchCookie,
    NoSuchElement,
    NoSuchFrame,
    NoSuchShadowRoot,
    NoSuchWindow,
    ScriptTimeout,
    SessionNotCreated,
    StaleElementReference,
    DetachedShadowRoot,
    Timeout,
    UnableToSetCookie,
    UnableToCaptureScreen,
    UnexpectedAlertOpen,
    UnknownCommand,
    UnknownError,
    UnknownMethod,
    UnsupportedOperation,
}

pub enum DevToolsErrorKind {
    InvalidArgument,
    UnableToSetFileInput,
    InvalidSelector,
    NoSuchTarget,
    NoSuchSession,
    NoSuchAlert,
    NoSuchHandle,
    NoSuchNode,
    Unsupported,
    NoSuchHistoryEntry,
    NoSuchNetworkCollector,
    NoSuchNetworkData,
    NoSuchRequest,
    NoSuchScript,
    NavigationChangingDocument,
    UnableToCaptureScreen,
    Internal,
    Timeout,
}

pub fn strEq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn strStartsWith(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (s[i] != prefix[i]) return false;
    }
    return true;
}

/// Convert a W3C WebDriver Classic error code to its canonical JSON error string.
pub fn classicErrorAsStr(code: ClassicErrorCode): string {
    return switch (code) {
        .ElementClickIntercepted => "element click intercepted",
        .ElementNotInteractable => "element not interactable",
        .InsecureCertificate => "insecure certificate",
        .InvalidArgument => "invalid argument",
        .InvalidCookieDomain => "invalid cookie domain",
        .InvalidElementState => "invalid element state",
        .InvalidSelector => "invalid selector",
        .InvalidSessionId => "invalid session id",
        .JavascriptError => "javascript error",
        .MoveTargetOutOfBounds => "move target out of bounds",
        .NoSuchAlert => "no such alert",
        .NoSuchCookie => "no such cookie",
        .NoSuchElement => "no such element",
        .NoSuchFrame => "no such frame",
        .NoSuchShadowRoot => "no such shadow root",
        .NoSuchWindow => "no such window",
        .ScriptTimeout => "script timeout",
        .SessionNotCreated => "session not created",
        .StaleElementReference => "stale element reference",
        .DetachedShadowRoot => "detached shadow root",
        .Timeout => "timeout",
        .UnableToSetCookie => "unable to set cookie",
        .UnableToCaptureScreen => "unable to capture screen",
        .UnexpectedAlertOpen => "unexpected alert open",
        .UnknownCommand => "unknown command",
        .UnknownError => "unknown error",
        .UnknownMethod => "unknown method",
        .UnsupportedOperation => "unsupported operation",
    };
}

/// Map a W3C WebDriver Classic error code to its standard HTTP status code (W3C WebDriver §6.6).
pub fn classicErrorHttpStatus(code: ClassicErrorCode): u16 {
    return switch (code) {
        .ElementClickIntercepted => 400,
        .ElementNotInteractable => 400,
        .InsecureCertificate => 400,
        .InvalidArgument => 400,
        .InvalidCookieDomain => 400,
        .InvalidElementState => 400,
        .InvalidSelector => 400,
        .InvalidSessionId => 404,
        .JavascriptError => 500,
        .MoveTargetOutOfBounds => 500,
        .NoSuchAlert => 404,
        .NoSuchCookie => 404,
        .NoSuchElement => 404,
        .NoSuchFrame => 404,
        .NoSuchShadowRoot => 404,
        .NoSuchWindow => 404,
        .ScriptTimeout => 500,
        .SessionNotCreated => 500,
        .StaleElementReference => 404,
        .DetachedShadowRoot => 404,
        .Timeout => 500,
        .UnableToSetCookie => 500,
        .UnableToCaptureScreen => 500,
        .UnexpectedAlertOpen => 500,
        .UnknownCommand => 404,
        .UnknownError => 500,
        .UnknownMethod => 405,
        .UnsupportedOperation => 500,
    };
}

/// Parse a canonical W3C WebDriver Classic error string back into a ClassicErrorCode.
pub fn classicErrorFromStr(name: string): ClassicErrorCode? {
    if (strEq(name, "element click intercepted")) return ClassicErrorCode.ElementClickIntercepted;
    if (strEq(name, "element not interactable")) return ClassicErrorCode.ElementNotInteractable;
    if (strEq(name, "insecure certificate")) return ClassicErrorCode.InsecureCertificate;
    if (strEq(name, "invalid argument")) return ClassicErrorCode.InvalidArgument;
    if (strEq(name, "invalid cookie domain")) return ClassicErrorCode.InvalidCookieDomain;
    if (strEq(name, "invalid element state")) return ClassicErrorCode.InvalidElementState;
    if (strEq(name, "invalid selector")) return ClassicErrorCode.InvalidSelector;
    if (strEq(name, "invalid session id")) return ClassicErrorCode.InvalidSessionId;
    if (strEq(name, "javascript error")) return ClassicErrorCode.JavascriptError;
    if (strEq(name, "move target out of bounds")) return ClassicErrorCode.MoveTargetOutOfBounds;
    if (strEq(name, "no such alert")) return ClassicErrorCode.NoSuchAlert;
    if (strEq(name, "no such cookie")) return ClassicErrorCode.NoSuchCookie;
    if (strEq(name, "no such element")) return ClassicErrorCode.NoSuchElement;
    if (strEq(name, "no such frame")) return ClassicErrorCode.NoSuchFrame;
    if (strEq(name, "no such shadow root")) return ClassicErrorCode.NoSuchShadowRoot;
    if (strEq(name, "no such window")) return ClassicErrorCode.NoSuchWindow;
    if (strEq(name, "script timeout")) return ClassicErrorCode.ScriptTimeout;
    if (strEq(name, "session not created")) return ClassicErrorCode.SessionNotCreated;
    if (strEq(name, "stale element reference")) return ClassicErrorCode.StaleElementReference;
    if (strEq(name, "detached shadow root")) return ClassicErrorCode.DetachedShadowRoot;
    if (strEq(name, "timeout")) return ClassicErrorCode.Timeout;
    if (strEq(name, "unable to set cookie")) return ClassicErrorCode.UnableToSetCookie;
    if (strEq(name, "unable to capture screen")) return ClassicErrorCode.UnableToCaptureScreen;
    if (strEq(name, "unexpected alert open")) return ClassicErrorCode.UnexpectedAlertOpen;
    if (strEq(name, "unknown command")) return ClassicErrorCode.UnknownCommand;
    if (strEq(name, "unknown error")) return ClassicErrorCode.UnknownError;
    if (strEq(name, "unknown method")) return ClassicErrorCode.UnknownMethod;
    if (strEq(name, "unsupported operation")) return ClassicErrorCode.UnsupportedOperation;
    return null;
}

/// Map an automation/DevTools error kind to its W3C WebDriver Classic error code.
pub fn classicErrorFromDevToolsKind(kind: DevToolsErrorKind): ClassicErrorCode {
    return switch (kind) {
        .InvalidArgument => ClassicErrorCode.InvalidArgument,
        .UnableToSetFileInput => ClassicErrorCode.InvalidArgument,
        .InvalidSelector => ClassicErrorCode.InvalidSelector,
        .NoSuchTarget => ClassicErrorCode.NoSuchWindow,
        .NoSuchSession => ClassicErrorCode.InvalidSessionId,
        .NoSuchAlert => ClassicErrorCode.NoSuchAlert,
        .NoSuchHandle => ClassicErrorCode.StaleElementReference,
        .NoSuchNode => ClassicErrorCode.StaleElementReference,
        .Unsupported => ClassicErrorCode.UnsupportedOperation,
        .Timeout => ClassicErrorCode.Timeout,
        .NoSuchHistoryEntry => ClassicErrorCode.UnknownError,
        .NoSuchNetworkCollector => ClassicErrorCode.UnknownError,
        .NoSuchNetworkData => ClassicErrorCode.UnknownError,
        .NoSuchRequest => ClassicErrorCode.UnknownError,
        .NoSuchScript => ClassicErrorCode.UnknownError,
        .NavigationChangingDocument => ClassicErrorCode.UnknownError,
        .UnableToCaptureScreen => ClassicErrorCode.UnknownError,
        .Internal => ClassicErrorCode.UnknownError,
    };
}

/// Structured W3C WebDriver Classic protocol error.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicError {
    pub code: ClassicErrorCode,
    pub message: string,
    pub stacktrace: string = "",
    pub has_data: bool = false,
    pub data_json: string = "",

    pub static fn init(code: ClassicErrorCode, message: string): ClassicError {
        return ClassicError{
            code: code,
            message: message,
            stacktrace: "",
            has_data: false,
            data_json: "",
        };
    }

    pub static fn withData(code: ClassicErrorCode, message: string, data_json: string): ClassicError {
        return ClassicError{
            code: code,
            message: message,
            stacktrace: "",
            has_data: true,
            data_json: data_json,
        };
    }

    pub fn errorName(): string {
        return classicErrorAsStr(_.code);
    }

    pub fn httpStatus(): u16 {
        return classicErrorHttpStatus(_.code);
    }
}

/// Fixed-capacity buffer for zero-allocation JSON response formatting.
pub const MAX_WIRE_JSON_LEN: usize = 2048;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WireJsonBuf {
    pub data: [MAX_WIRE_JSON_LEN]u8,
    pub len: usize,

    pub static fn init(): WireJsonBuf {
        return WireJsonBuf{
            data: [0; MAX_WIRE_JSON_LEN],
            len: 0,
        };
    }

    pub fn slice(): string {
        return _.data[0.._.len];
    }

    pub fn pushByte(*_, b: u8) {
        if (_.len < MAX_WIRE_JSON_LEN) {
            _.data[_.len] = b;
            _.len += 1;
        }
    }

    pub fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            _.pushByte(s[i]);
        }
    }

    pub fn pushJsonEscaped(*_, s: string) {
        _.pushByte('"');
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const c = s[i];
            if (c == '"') {
                _.pushStr("\\\"");
            } else if (c == '\\') {
                _.pushStr("\\\\");
            } else if (c == '\n') {
                _.pushStr("\\n");
            } else if (c == '\r') {
                _.pushStr("\\r");
            } else if (c == '\t') {
                _.pushStr("\\t");
            } else {
                _.pushByte(c);
            }
        }
        _.pushByte('"');
    }

    pub fn pushU64(*_, val: u64) {
        if (val == 0) {
            _.pushByte('0');
            return;
        }
        let tmp: [24]u8 = [0; 24];
        let n: usize = 0;
        let v = val;
        while (v > 0) {
            tmp[n] = ((v % 10) as u8) + '0';
            v = v / 10;
            n += 1;
        }
        while (n > 0) {
            n -= 1;
            _.pushByte(tmp[n]);
        }
    }

    pub fn pushI32(*_, val: i32) {
        if (val < 0) {
            _.pushByte('-');
            const abs_v: u64 = (-(val as i64)) as u64;
            _.pushU64(abs_v);
        } else {
            _.pushU64(val as u64);
        }
    }
}

/// Format a W3C WebDriver Classic error response envelope:
/// `{"value":{"error":"...","message":"...","stacktrace":"..."[,"data":...]}}`
pub fn formatErrorResponse(err: ClassicError): WireJsonBuf {
    let buf = WireJsonBuf.init();
    buf.pushStr("{\"value\":{\"error\":");
    buf.pushJsonEscaped(classicErrorAsStr(err.code));
    buf.pushStr(",\"message\":");
    buf.pushJsonEscaped(err.message);
    buf.pushStr(",\"stacktrace\":");
    buf.pushJsonEscaped(err.stacktrace);
    if (err.has_data) {
        buf.pushStr(",\"data\":");
        buf.pushStr(err.data_json);
    }
    buf.pushStr("}}");
    return buf;
}

/// Format a W3C `/status` response envelope.
pub fn formatStatusResponse(ready: bool, message: string): WireJsonBuf {
    let buf = WireJsonBuf.init();
    buf.pushStr("{\"value\":{\"ready\":");
    if (ready) {
        buf.pushStr("true");
    } else {
        buf.pushStr("false");
    }
    buf.pushStr(",\"message\":");
    buf.pushJsonEscaped(message);
    buf.pushStr("}}");
    return buf;
}

/// Format a W3C `DELETE /session/{id}` response envelope: `{"value":null}`.
pub fn formatDeleteSessionResponse(): WireJsonBuf {
    let buf = WireJsonBuf.init();
    buf.pushStr("{\"value\":null}");
    return buf;
}

/// Format a W3C `POST /session` response envelope.
pub fn formatNewSessionResponse(session_id: string, capabilities_json: string): WireJsonBuf {
    let buf = WireJsonBuf.init();
    buf.pushStr("{\"value\":{\"sessionId\":");
    buf.pushJsonEscaped(session_id);
    buf.pushStr(",\"capabilities\":");
    buf.pushStr(capabilities_json);
    buf.pushStr("}}");
    return buf;
}
