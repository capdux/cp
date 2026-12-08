// packages/chromium-bidi/src/cdp_error_catalog.cp
// Chromium `net::ERR_*` network error taxonomy & CDP error reason mapping (`NetworkProcessor.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// High-level category for Chromium `net::ERR_*` failures.
pub enum NetErrorCategory {
    Dns = 0,
    Connection = 1,
    TlsCertificate = 2,
    Timeout = 3,
    Aborted = 4,
    Blocked = 5,
    Protocol = 6,
    Other = 7,
}

/// Metadata for a Chromium `net::ERR_*` failure string.
pub struct NetErrorInfo {
    pub code: string = "";
    pub category: NetErrorCategory = NetErrorCategory.Other;
    pub isCertificateError: bool = false;
    pub isTransient: bool = false;
    pub cdpErrorReason: string = "Failed";
}

/// Classify a Chromium `net::ERR_*` error text (`Network.loadingFailed.errorText`).
pub fn classifyChromiumNetError(errText: string): NetErrorInfo {
    if (eqIgnoreCase(errText, "net::ERR_NAME_NOT_RESOLVED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Dns, isTransient: true, cdpErrorReason: "NameNotResolved" };
    }
    if (eqIgnoreCase(errText, "net::ERR_CONNECTION_REFUSED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Connection, isTransient: true, cdpErrorReason: "ConnectionRefused" };
    }
    if (eqIgnoreCase(errText, "net::ERR_CONNECTION_RESET")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Connection, isTransient: true, cdpErrorReason: "ConnectionReset" };
    }
    if (eqIgnoreCase(errText, "net::ERR_CONNECTION_CLOSED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Connection, isTransient: true, cdpErrorReason: "ConnectionClosed" };
    }
    if (eqIgnoreCase(errText, "net::ERR_CONNECTION_ABORTED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Connection, isTransient: true, cdpErrorReason: "ConnectionAborted" };
    }
    if (eqIgnoreCase(errText, "net::ERR_CONNECTION_FAILED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Connection, isTransient: true, cdpErrorReason: "ConnectionFailed" };
    }
    if (eqIgnoreCase(errText, "net::ERR_TIMED_OUT") || eqIgnoreCase(errText, "net::ERR_CONNECTION_TIMED_OUT")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Timeout, isTransient: true, cdpErrorReason: "TimedOut" };
    }
    if (eqIgnoreCase(errText, "net::ERR_ABORTED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Aborted, isTransient: false, cdpErrorReason: "Aborted" };
    }
    if (eqIgnoreCase(errText, "net::ERR_BLOCKED_BY_CLIENT")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Blocked, isTransient: false, cdpErrorReason: "BlockedByClient" };
    }
    if (eqIgnoreCase(errText, "net::ERR_BLOCKED_BY_RESPONSE")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Blocked, isTransient: false, cdpErrorReason: "BlockedByResponse" };
    }
    if (eqIgnoreCase(errText, "net::ERR_INTERNET_DISCONNECTED")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Connection, isTransient: true, cdpErrorReason: "InternetDisconnected" };
    }
    if (std.mem.indexOf(u8, errText, "ERR_CERT_") != null || std.mem.indexOf(u8, errText, "ERR_SSL_") != null) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.TlsCertificate, isCertificateError: true, isTransient: false, cdpErrorReason: "Failed" };
    }
    if (eqIgnoreCase(errText, "net::ERR_TOO_MANY_REDIRECTS")) {
        return NetErrorInfo{ code: errText, category: NetErrorCategory.Protocol, isTransient: false, cdpErrorReason: "Failed" };
    }
    return NetErrorInfo{ code: errText, category: NetErrorCategory.Other, cdpErrorReason: "Failed" };
}

/// Map BiDi `network.failRequest` default CDP `Fetch.failRequest` errorReason (`"Failed"`).
pub fn defaultFailRequestCdpReason(): string {
    return "Failed";
}
