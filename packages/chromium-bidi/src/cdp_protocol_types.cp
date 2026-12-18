// packages/chromium-bidi/src/cdp_protocol_types.cp
// Complete typed Chrome DevTools Protocol (CDP) event & response structures used by chromium-bidi
// across Target, Page, Runtime, Network, Fetch, Storage, Input, and Log domains.

const std = @import("std");
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// CDP `Target.attachedToTarget` event payload.
pub struct CdpTargetAttachedEvent {
    pub sessionId: string = "";
    pub targetId: string = "";
    pub targetType: string = "page";
    pub url: string = "about:blank";
    pub browserContextId: string = "default";
    pub waitingForDebugger: bool = false;
}

/// CDP `Target.detachedFromTarget` event payload.
pub struct CdpTargetDetachedEvent {
    pub sessionId: string = "";
    pub targetId: string = "";
}

/// CDP `Page.frameAttached` event payload.
pub struct CdpFrameAttachedEvent {
    pub frameId: string = "";
    pub parentFrameId: string = "";
}

/// CDP `Page.frameDetached` event payload.
pub struct CdpFrameDetachedEvent {
    pub frameId: string = "";
    pub reason: string = "remove"; // "remove" | "swap"

    pub fn isSwap(): bool {
        return std.mem.eql(u8, _.reason, "swap");
    }
}

/// CDP `Page.frameNavigated` event payload.
pub struct CdpFrameNavigatedEvent {
    pub frameId: string = "";
    pub parentId: string = "";
    pub loaderId: string = "";
    pub url: string = "about:blank";
    pub securityOrigin: string = "null";
    pub navigationType: string = "Navigation"; // "Navigation" | "BackForwardCacheRestore"
}

/// CDP `Page.lifecycleEvent` event payload.
pub struct CdpLifecycleEvent {
    pub frameId: string = "";
    pub loaderId: string = "";
    pub name: string = ""; // "DOMContentLoaded" | "load" | "init" | "networkIdle"
    pub timestampSec: f64 = 0.0;

    pub fn isDomContentLoaded(): bool {
        return std.mem.eql(u8, _.name, "DOMContentLoaded");
    }

    pub fn isLoad(): bool {
        return std.mem.eql(u8, _.name, "load");
    }

    pub fn timestampMs(): u64 {
        if (_.timestampSec <= 0.0) return 0;
        return u64(_.timestampSec * 1000.0);
    }
}

/// CDP `Page.javascriptDialogOpening` event payload.
pub struct CdpDialogOpeningEvent {
    pub url: string = "";
    pub message: string = "";
    pub dialogType: string = "alert"; // "alert" | "confirm" | "prompt" | "beforeunload"
    pub hasBrowserHandler: bool = false;
    pub defaultPrompt: string = "";
}

/// CDP `Page.javascriptDialogClosed` event payload.
pub struct CdpDialogClosedEvent {
    pub result: bool = false;
    pub userInput: string = "";
}

/// CDP `Browser.downloadWillBegin` event payload.
pub struct CdpDownloadWillBeginEvent {
    pub frameId: string = "";
    pub guid: string = "";
    pub url: string = "";
    pub suggestedFilename: string = "";
}

/// CDP `Browser.downloadProgress` event payload.
pub struct CdpDownloadProgressEvent {
    pub guid: string = "";
    pub totalBytes: f64 = 0.0;
    pub receivedBytes: f64 = 0.0;
    pub state: string = "inProgress"; // "inProgress" | "completed" | "canceled"
    pub filePath: string = "";

    pub fn isCompleted(): bool {
        return std.mem.eql(u8, _.state, "completed");
    }

    pub fn isCanceled(): bool {
        return std.mem.eql(u8, _.state, "canceled");
    }
}

/// CDP `Runtime.executionContextCreated` event payload.
pub struct CdpExecContextCreatedEvent {
    pub id: i64 = 0;
    pub origin: string = "null";
    pub name: string = "";
    pub uniqueId: string = "";
    pub frameId: string = "";
    pub isDefault: bool = true;
}

/// CDP `Runtime.executionContextDestroyed` event payload.
pub struct CdpExecContextDestroyedEvent {
    pub executionContextId: i64 = 0;
    pub executionContextUniqueId: string = "";
}

/// CDP `Runtime.consoleAPICalled` event payload.
pub struct CdpConsoleApiCalledEvent {
    pub consoleType: string = "log";
    pub executionContextId: i64 = 0;
    pub timestampMs: f64 = 0.0;
    pub formattedText: string = "";
}

/// CDP `Runtime.exceptionThrown` event payload.
pub struct CdpExceptionThrownEvent {
    pub timestampMs: f64 = 0.0;
    pub exceptionId: i64 = 0;
    pub text: string = "";
    pub lineNumber: u32 = 0;
    pub columnNumber: u32 = 0;
    pub executionContextId: i64 = 0;
}

/// CDP `Network.requestWillBeSent` event payload.
pub struct CdpRequestWillBeSentEvent {
    pub requestId: string = "";
    pub loaderId: string = "";
    pub documentUrl: string = "";
    pub url: string = "";
    pub method: string = "GET";
    pub frameId: string = "";
    pub resourceType: string = "Document";
    pub hasRedirectResponse: bool = false;
    pub redirectStatus: u16 = 0;
    pub timestampSec: f64 = 0.0;
    pub wallTimeSec: f64 = 0.0;
}

/// CDP `Network.responseReceived` event payload.
pub struct CdpResponseReceivedEvent {
    pub requestId: string = "";
    pub loaderId: string = "";
    pub frameId: string = "";
    pub url: string = "";
    pub status: u16 = 200;
    pub statusText: string = "OK";
    pub mimeType: string = "text/html";
    pub protocol: string = "h2";
    pub fromDiskCache: bool = false;
    pub fromServiceWorker: bool = false;
    pub encodedDataLength: f64 = 0.0;
}

/// CDP `Network.loadingFinished` event payload.
pub struct CdpLoadingFinishedEvent {
    pub requestId: string = "";
    pub timestampSec: f64 = 0.0;
    pub encodedDataLength: f64 = 0.0;
}

/// CDP `Network.loadingFailed` event payload.
pub struct CdpLoadingFailedEvent {
    pub requestId: string = "";
    pub timestampSec: f64 = 0.0;
    pub resourceType: string = "";
    pub errorText: string = "";
    pub canceled: bool = false;
    pub blockedReason: string = "";
}

/// CDP `Fetch.requestPaused` event payload.
pub struct CdpFetchRequestPausedEvent {
    pub fetchId: string = "";
    pub networkId: string = "";
    pub frameId: string = "";
    pub url: string = "";
    pub method: string = "GET";
    pub responseStatusCode: u16? = null;
    pub responseStatusText: string = "";

    pub fn isResponseStage(): bool {
        return _.responseStatusCode != null;
    }
}

/// CDP `Fetch.authRequired` event payload.
pub struct CdpFetchAuthRequiredEvent {
    pub fetchId: string = "";
    pub networkId: string = "";
    pub frameId: string = "";
    pub url: string = "";
    pub scheme: string = "Basic";
    pub realm: string = "";
    pub source: string = "Server"; // "Server" | "Proxy"
}

/// Serialize a CDP `Network.requestWillBeSent` summary as JSON for debug tracing.
pub fn formatCdpRequestSummaryJson(alloc: std.mem.Allocator, ev: CdpRequestWillBeSentEvent): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"requestId\":");
    try appendJsonQuoted(alloc, &out, ev.requestId);
    try out.appendSlice(alloc, ",\"method\":");
    try appendJsonQuoted(alloc, &out, ev.method);
    try out.appendSlice(alloc, ",\"url\":");
    try appendJsonQuoted(alloc, &out, ev.url);
    try out.appendSlice(alloc, ",\"resourceType\":");
    try appendJsonQuoted(alloc, &out, ev.resourceType);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Serialize a CDP `Target.attachedToTarget` summary as JSON for debug tracing.
pub fn formatCdpTargetAttachedJson(alloc: std.mem.Allocator, ev: CdpTargetAttachedEvent): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"sessionId\":");
    try appendJsonQuoted(alloc, &out, ev.sessionId);
    try out.appendSlice(alloc, ",\"targetId\":");
    try appendJsonQuoted(alloc, &out, ev.targetId);
    try out.appendSlice(alloc, ",\"type\":");
    try appendJsonQuoted(alloc, &out, ev.targetType);
    try out.appendSlice(alloc, ",\"url\":");
    try appendJsonQuoted(alloc, &out, ev.url);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}
