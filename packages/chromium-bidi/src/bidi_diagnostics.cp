// packages/chromium-bidi/src/bidi_diagnostics.cp
// Live WebDriver BiDi Mapper inventory snapshot & diagnostic report generator.

const std = @import("std");
import { BidiMapper } from "./bidi_mapper_facade.cp";

/// Point-in-time health & resource inventory snapshot of a `BidiMapper` instance.
pub struct BidiMapperSnapshot {
    pub sessionId: string = "";
    pub sessionActive: bool = false;
    pub activeTargets: usize = 0;
    pub activeContexts: usize = 0;
    pub activeUserContexts: usize = 0;
    pub activeSubscriptions: usize = 0;
    pub activeWindows: usize = 0;
    pub storedCookies: usize = 0;
    pub commandsProcessed: u64 = 0;
    pub aclDeniedCount: u64 = 0;
    pub transcriptRecords: usize = 0;

    /// Format compact diagnostic JSON summary.
    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"sessionId\":\"{s}\",\"active\":{s},\"targets\":{d},\"contexts\":{d},\"userContexts\":{d},\"subscriptions\":{d},\"windows\":{d},\"cookies\":{d},\"commands\":{d},\"aclDenied\":{d}}}",
            .{
                _.sessionId,
                if (_.sessionActive) "true" else "false",
                _.activeTargets,
                _.activeContexts,
                _.activeUserContexts,
                _.activeSubscriptions,
                _.activeWindows,
                _.storedCookies,
                _.commandsProcessed,
                _.aclDeniedCount,
            },
        );
    }
}

/// Capture a `BidiMapperSnapshot` from a running `BidiMapper`.
pub fn captureMapperSnapshot(mapper: *BidiMapper): BidiMapperSnapshot {
    return BidiMapperSnapshot{
        sessionId: mapper.server.session.sessionId,
        sessionActive: mapper.server.session.active,
        activeTargets: mapper.server.cdpTargets.activeTargetCount(),
        activeContexts: mapper.server.contexts.activeCount(),
        activeUserContexts: mapper.server.userContexts.activeCount(),
        activeSubscriptions: mapper.server.events.subscriptions.activeCount(),
        activeWindows: mapper.windows.windowCount(),
        storedCookies: mapper.server.cookies.count(),
        commandsProcessed: mapper.server.commandsProcessed,
        aclDeniedCount: mapper.server.acl.deniedCount,
        transcriptRecords: mapper.transcript.records.items.len,
    };
}
