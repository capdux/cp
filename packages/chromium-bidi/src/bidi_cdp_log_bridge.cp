// packages/chromium-bidi/src/bidi_cdp_log_bridge.cp
// CDP `Log.entryAdded` & `Runtime.consoleAPICalled` -> BiDi `log.entryAdded` translation bridge.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiLogLevel, BidiLogEntry, consoleMethodToLogLevel } from "./log_emulation.cp";
import { formatLogEntryAddedJson } from "./bidi_event_serializers.cp";

/// CDP `Log.LogEntry.source` categories.
pub enum CdpLogSource {
    Xml = 0,
    Javascript = 1,
    Network = 2,
    Storage = 3,
    Appcache = 4,
    Rendering = 5,
    Security = 6,
    Deprecation = 7,
    Worker = 8,
    Violation = 9,
    Intervention = 10,
    Recommendation = 11,
    Other = 12,
}

/// Map CDP `Log.LogEntry.level` (`verbose`/`info`/`warning`/`error`) to BiDi `BidiLogLevel`.
pub fn cdpLogLevelToBidi(raw: string): BidiLogLevel {
    if (eqIgnoreCase(raw, "verbose")) return BidiLogLevel.Debug;
    if (eqIgnoreCase(raw, "warning") || eqIgnoreCase(raw, "warn")) return BidiLogLevel.Warn;
    if (eqIgnoreCase(raw, "error")) return BidiLogLevel.Error;
    return BidiLogLevel.Info;
}

/// Parse CDP `Log.LogEntry.source` string.
pub fn parseCdpLogSource(raw: string): CdpLogSource {
    if (eqIgnoreCase(raw, "xml")) return CdpLogSource.Xml;
    if (eqIgnoreCase(raw, "javascript")) return CdpLogSource.Javascript;
    if (eqIgnoreCase(raw, "network")) return CdpLogSource.Network;
    if (eqIgnoreCase(raw, "storage")) return CdpLogSource.Storage;
    if (eqIgnoreCase(raw, "security")) return CdpLogSource.Security;
    if (eqIgnoreCase(raw, "deprecation")) return CdpLogSource.Deprecation;
    if (eqIgnoreCase(raw, "worker")) return CdpLogSource.Worker;
    if (eqIgnoreCase(raw, "violation")) return CdpLogSource.Violation;
    return CdpLogSource.Other;
}

/// Incoming CDP `Log.entryAdded` payload.
pub struct CdpLogEntryPayload {
    pub source: string = "other";
    pub level: string = "info";
    pub text: string = "";
    pub timestampMs: u64 = 0;
    pub url: string = "";
    pub lineNumber: u32 = 0;
    pub networkRequestId: string = "";
}

/// Bridge converting CDP `Log.entryAdded` entries into BiDi `BidiLogEntry` & serialized JSON events.
pub struct CdpLogBridge {
    pub totalForwarded: u64;
    pub errorCount: u64;
    pub warnCount: u64;

    pub static fn init(): CdpLogBridge {
        return CdpLogBridge{
            totalForwarded: 0,
            errorCount: 0,
            warnCount: 0,
        };
    }

    pub fn translateCdpLogEntry(
        *_,
        alloc: std.mem.Allocator,
        cdpEntry: CdpLogEntryPayload,
        realmId: string,
        contextId: string,
    ): []u8! {
        const lvl = cdpLogLevelToBidi(cdpEntry.level);
        _.totalForwarded += 1;
        if (lvl == BidiLogLevel.Error) _.errorCount += 1;
        if (lvl == BidiLogLevel.Warn) _.warnCount += 1;
        const entryType: string = if (eqIgnoreCase(cdpEntry.source, "javascript")) "javascript" else "generic";
        return formatLogEntryAddedJson(
            alloc,
            entryType,
            lvl,
            "",
            cdpEntry.text,
            realmId,
            contextId,
            cdpEntry.timestampMs,
        );
    }

    pub fn translateConsoleCall(
        *_,
        alloc: std.mem.Allocator,
        method: string,
        text: string,
        realmId: string,
        contextId: string,
        timestampMs: u64,
    ): []u8! {
        const lvl = consoleMethodToLogLevel(method);
        _.totalForwarded += 1;
        if (lvl == BidiLogLevel.Error) _.errorCount += 1;
        if (lvl == BidiLogLevel.Warn) _.warnCount += 1;
        return formatLogEntryAddedJson(alloc, "console", lvl, method, text, realmId, contextId, timestampMs);
    }
}

/// Format a CDP `Log.LogEntry` summary for console debugging.
pub fn formatCdpLogDebugLine(alloc: std.mem.Allocator, e: CdpLogEntryPayload): []u8! {
    return std.fmt.allocPrint(alloc, "[{s}/{s}] {s}", .{ e.source, e.level, e.text });
}

/// Check if a `BidiLogLevel` meets or exceeds a minimum filter threshold.
pub fn logLevelAtLeast(actual: BidiLogLevel, minLevel: BidiLogLevel): bool {
    return @intFromEnum(actual) >= @intFromEnum(minLevel);
}

/// Filter a slice of `BidiLogEntry` by minimum severity level.
pub fn filterLogEntriesByLevel(
    alloc: std.mem.Allocator,
    entries: []const BidiLogEntry,
    minLevel: BidiLogLevel,
): ManagedVec<BidiLogEntry>! {
    let out = ManagedVec<BidiLogEntry>.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < entries.len) {
        if (logLevelAtLeast(entries[i].level, minLevel)) {
            try out.push(entries[i]);
        }
        i += 1;
    }
    return out;
}
