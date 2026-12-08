// packages/chromium-bidi/src/session_capabilities.cp
// W3C WebDriver `session.new` capabilities matching (`alwaysMatch` + `firstMatch`) and negotiation.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

/// Browser capability request constraint (`session.CapabilityRequest`).
pub struct CapabilityRequest {
    pub browserName: string = "";
    pub browserVersion: string = "";
    pub platformName: string = "";
    pub acceptInsecureCerts: bool? = null;
    pub webSocketUrl: bool? = null;
}

/// Runtime host browser capabilities advertised by Chromium-BiDi.
pub struct HostBrowserCapabilities {
    pub browserName: string = "chrome";
    pub browserVersion: string = "161.0.8208.0";
    pub platformName: string = "linux";
    pub userAgent: string = "Mozilla/5.0 Chromium/161.0.8208.0";
    pub setWindowRect: bool = true;
}

/// Negotiated session capabilities returned in `session.new` response.
pub struct NegotiatedCapabilities {
    pub matched: bool = false;
    pub browserName: string = "chrome";
    pub browserVersion: string = "161.0.8208.0";
    pub platformName: string = "linux";
    pub acceptInsecureCerts: bool = false;
    pub userAgent: string = "";
    pub failReason: string = "";
}

/// Check if a single merged `CapabilityRequest` matches `host`.
pub fn matchesCapabilityRequest(req: CapabilityRequest, host: HostBrowserCapabilities): bool {
    if (req.browserName.len > 0 && !eqIgnoreCase(req.browserName, host.browserName) && !eqIgnoreCase(req.browserName, "chromium")) {
        return false;
    }
    if (req.platformName.len > 0 && !eqIgnoreCase(req.platformName, host.platformName)) {
        return false;
    }
    if (req.browserVersion.len > 0 && !std.mem.startsWith(u8, host.browserVersion, req.browserVersion)) {
        return false;
    }
    return true;
}

/// Negotiate `alwaysMatch` + ordered `firstMatch` candidates against `host` per W3C WebDriver spec.
pub fn negotiateSessionCapabilities(
    alwaysMatch: CapabilityRequest,
    firstMatchList: []const CapabilityRequest,
    host: HostBrowserCapabilities,
): NegotiatedCapabilities {
    if (!matchesCapabilityRequest(alwaysMatch, host)) {
        return NegotiatedCapabilities{
            matched: false,
            failReason: "alwaysMatch capabilities did not match host browser",
        };
    }

    if (firstMatchList.len == 0) {
        return NegotiatedCapabilities{
            matched: true,
            browserName: host.browserName,
            browserVersion: host.browserVersion,
            platformName: host.platformName,
            acceptInsecureCerts: alwaysMatch.acceptInsecureCerts ?? false,
            userAgent: host.userAgent,
        };
    }

    let i: usize = 0;
    while (i < firstMatchList.len) {
        const fm = firstMatchList[i];
        // Merge alwaysMatch + firstMatch[i]
        const merged = CapabilityRequest{
            browserName: if (alwaysMatch.browserName.len > 0) alwaysMatch.browserName else fm.browserName,
            browserVersion: if (alwaysMatch.browserVersion.len > 0) alwaysMatch.browserVersion else fm.browserVersion,
            platformName: if (alwaysMatch.platformName.len > 0) alwaysMatch.platformName else fm.platformName,
            acceptInsecureCerts: alwaysMatch.acceptInsecureCerts ?? fm.acceptInsecureCerts,
            webSocketUrl: alwaysMatch.webSocketUrl ?? fm.webSocketUrl,
        };
        if (matchesCapabilityRequest(merged, host)) {
            return NegotiatedCapabilities{
                matched: true,
                browserName: host.browserName,
                browserVersion: host.browserVersion,
                platformName: host.platformName,
                acceptInsecureCerts: merged.acceptInsecureCerts ?? false,
                userAgent: host.userAgent,
            };
        }
        i += 1;
    }

    return NegotiatedCapabilities{
        matched: false,
        failReason: "No firstMatch capability set matched host browser",
    };
}
