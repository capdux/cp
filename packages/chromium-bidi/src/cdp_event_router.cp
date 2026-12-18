// packages/chromium-bidi/src/cdp_event_router.cp
// CDP-to-BiDi event classification and domain routing (`CdpTarget.js` + `BrowsingContextImpl.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// Classified CDP event categories handled by `chromium-bidi`.
pub enum CdpEventCategory {
    TargetLifecycle = 0,
    PageNavigation = 1,
    PageDialog = 2,
    PageDownload = 3,
    RuntimeRealm = 4,
    RuntimeConsole = 5,
    NetworkLifecycle = 6,
    FetchIntercept = 7,
    LogEntry = 8,
    BluetoothEmulation = 9,
    Unknown = 10,
}

/// Classify a CDP event method name into its BiDi mapper handler category.
pub fn classifyCdpEvent(cdpMethod: string): CdpEventCategory {
    if (std.mem.startsWith(u8, cdpMethod, "Target.")) return CdpEventCategory.TargetLifecycle;
    if (std.mem.eql(u8, cdpMethod, "Page.javascriptDialogOpening") || std.mem.eql(u8, cdpMethod, "Page.javascriptDialogClosed")) {
        return CdpEventCategory.PageDialog;
    }
    if (std.mem.eql(u8, cdpMethod, "Browser.downloadWillBegin") || std.mem.eql(u8, cdpMethod, "Browser.downloadProgress") ||
        std.mem.eql(u8, cdpMethod, "Page.downloadWillBegin") || std.mem.eql(u8, cdpMethod, "Page.downloadProgress")) {
        return CdpEventCategory.PageDownload;
    }
    if (std.mem.startsWith(u8, cdpMethod, "Page.")) return CdpEventCategory.PageNavigation;
    if (std.mem.eql(u8, cdpMethod, "Runtime.consoleAPICalled") || std.mem.eql(u8, cdpMethod, "Runtime.exceptionThrown")) {
        return CdpEventCategory.RuntimeConsole;
    }
    if (std.mem.startsWith(u8, cdpMethod, "Runtime.")) return CdpEventCategory.RuntimeRealm;
    if (std.mem.startsWith(u8, cdpMethod, "Network.")) return CdpEventCategory.NetworkLifecycle;
    if (std.mem.startsWith(u8, cdpMethod, "Fetch.")) return CdpEventCategory.FetchIntercept;
    if (std.mem.startsWith(u8, cdpMethod, "Log.")) return CdpEventCategory.LogEntry;
    if (std.mem.startsWith(u8, cdpMethod, "BluetoothEmulation.")) return CdpEventCategory.BluetoothEmulation;
    return CdpEventCategory.Unknown;
}

/// Map a CDP event method name to the primary W3C WebDriver BiDi event name it triggers (if 1:1).
pub fn mapCdpEventToBidiEvent(cdpMethod: string): string? {
    if (std.mem.eql(u8, cdpMethod, "Page.frameRequestedNavigation")) return "browsingContext.navigationStarted";
    if (std.mem.eql(u8, cdpMethod, "Page.frameNavigated")) return "browsingContext.navigationCommitted";
    if (std.mem.eql(u8, cdpMethod, "Page.navigatedWithinDocument")) return "browsingContext.fragmentNavigated";
    if (std.mem.eql(u8, cdpMethod, "Page.javascriptDialogOpening")) return "browsingContext.userPromptOpened";
    if (std.mem.eql(u8, cdpMethod, "Page.javascriptDialogClosed")) return "browsingContext.userPromptClosed";
    if (std.mem.eql(u8, cdpMethod, "Browser.downloadWillBegin")) return "browsingContext.downloadWillBegin";
    if (std.mem.eql(u8, cdpMethod, "Browser.downloadProgress")) return "browsingContext.downloadEnd";
    if (std.mem.eql(u8, cdpMethod, "Runtime.executionContextCreated")) return "script.realmCreated";
    if (std.mem.eql(u8, cdpMethod, "Runtime.executionContextDestroyed")) return "script.realmDestroyed";
    if (std.mem.eql(u8, cdpMethod, "Runtime.bindingCalled")) return "script.message";
    if (std.mem.eql(u8, cdpMethod, "Runtime.consoleAPICalled")) return "log.entryAdded";
    if (std.mem.eql(u8, cdpMethod, "Runtime.exceptionThrown")) return "log.entryAdded";
    if (std.mem.eql(u8, cdpMethod, "Log.entryAdded")) return "log.entryAdded";
    if (std.mem.eql(u8, cdpMethod, "Network.requestWillBeSent")) return "network.beforeRequestSent";
    if (std.mem.eql(u8, cdpMethod, "Network.responseReceived")) return "network.responseStarted";
    if (std.mem.eql(u8, cdpMethod, "Network.loadingFinished")) return "network.responseCompleted";
    if (std.mem.eql(u8, cdpMethod, "Network.loadingFailed")) return "network.fetchError";
    if (std.mem.eql(u8, cdpMethod, "Fetch.authRequired")) return "network.authRequired";
    if (std.mem.eql(u8, cdpMethod, "Page.fileChooserOpened")) return "input.fileDialogOpened";
    return null;
}

/// Statistics tracker for CDP-to-BiDi event routing.
pub struct CdpEventMetrics {
    pub totalEvents: u64;
    pub translatedEvents: u64;
    pub ignoredEvents: u64;
    pub categoryCounts: [11]u64;

    pub static fn init(): CdpEventMetrics {
        return CdpEventMetrics{
            totalEvents: 0,
            translatedEvents: 0,
            ignoredEvents: 0,
            categoryCounts: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        };
    }

    pub fn record(*_, cdpMethod: string) {
        _.totalEvents += 1;
        const cat = classifyCdpEvent(cdpMethod);
        _.categoryCounts[usize(@intFromEnum(cat))] += 1;
        if (mapCdpEventToBidiEvent(cdpMethod) != null) {
            _.translatedEvents += 1;
        } else {
            _.ignoredEvents += 1;
        }
    }
}
