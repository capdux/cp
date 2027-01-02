// packages/chromium-bidi/src/cdp_mock_browser.cp
// Deterministic in-memory Chromium CDP Browser Simulator for end-to-end BiDi <-> CDP testing.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { CdpCommandMessage, CdpIncomingMessage, CdpConnection } from "./cdp_connection.cp";
import { parseJsonRpcStringField } from "./bidi_tab_transport.cp";

/// Simulated Chromium tab inside `MockCdpBrowser`.
pub struct MockBrowserTab {
    pub targetId: string = "";
    pub sessionId: string = "";
    pub url: string = "about:blank";
    pub title: string = "New Tab";
    pub closed: bool = false;
}

/// Deterministic Chromium CDP server simulator processing `CdpConnection.sentCommands`.
pub struct MockCdpBrowser {
    pub tabs: ManagedVec<MockBrowserTab>;
    pub nextTargetNum: u64;
    pub commandsHandled: u64;

    pub static fn init(): MockCdpBrowser {
        return MockCdpBrowser{
            tabs: ManagedVec<MockBrowserTab>.init(std.heap.page_allocator),
            nextTargetNum: 1,
            commandsHandled: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.tabs.deinit();
    }

    /// Process a single CDP command and deliver its synthetic response onto `conn`.
    pub fn handleCdpCommand(*_, alloc: std.mem.Allocator, conn: *CdpConnection, cmd: CdpCommandMessage): void! {
        _.commandsHandled += 1;

        if (std.mem.eql(u8, cmd.method, "Page.navigate")) {
            const url = parseJsonRpcStringField(cmd.paramsJson, "url") ?? "about:blank";
            let i: usize = 0;
            while (i < _.tabs.items.len) {
                if (std.mem.eql(u8, _.tabs.items[i].sessionId, cmd.sessionId)) {
                    _.tabs.items[i].url = url;
                    break;
                }
                i += 1;
            }
            * = try conn.onMessage(alloc, CdpIncomingMessage{
                isEvent: false,
                id: cmd.id,
                sessionId: cmd.sessionId,
                resultJson: "{\"frameId\":\"frame-1\",\"loaderId\":\"loader-1\"}",
            });
            return;
        }

        if (std.mem.eql(u8, cmd.method, "Target.createTarget")) {
            const url = parseJsonRpcStringField(cmd.paramsJson, "url") ?? "about:blank";
            _.nextTargetNum += 1;
            if (_.tabs.capacity() == 0) _.tabs.alloc = alloc;
            try _.tabs.push(MockBrowserTab{
                targetId: "target-new",
                sessionId: "session-new",
                url: url,
            });
            * = try conn.onMessage(alloc, CdpIncomingMessage{
                isEvent: false,
                id: cmd.id,
                resultJson: "{\"targetId\":\"target-new\"}",
            });
            return;
        }

        if (std.mem.eql(u8, cmd.method, "Page.captureScreenshot")) {
            * = try conn.onMessage(alloc, CdpIncomingMessage{
                isEvent: false,
                id: cmd.id,
                sessionId: cmd.sessionId,
                resultJson: "{\"data\":\"iVBORw0KGgo=\"}",
            });
            return;
        }

        if (std.mem.eql(u8, cmd.method, "Page.printToPDF")) {
            * = try conn.onMessage(alloc, CdpIncomingMessage{
                isEvent: false,
                id: cmd.id,
                sessionId: cmd.sessionId,
                resultJson: "{\"data\":\"JVBERi0xLjQ=\"}",
            });
            return;
        }

        if (std.mem.eql(u8, cmd.method, "Runtime.evaluate")) {
            * = try conn.onMessage(alloc, CdpIncomingMessage{
                isEvent: false,
                id: cmd.id,
                sessionId: cmd.sessionId,
                resultJson: "{\"result\":{\"type\":\"number\",\"value\":42}}",
            });
            return;
        }

        // Default OK response for enable/override/storage/fetch commands
        * = try conn.onMessage(alloc, CdpIncomingMessage{
            isEvent: false,
            id: cmd.id,
            sessionId: cmd.sessionId,
            resultJson: "{}",
        });
    }

    /// Process all pending commands currently queued in `conn.sentCommands`.
    pub fn processAllSent(*_, alloc: std.mem.Allocator, conn: *CdpConnection): usize! {
        let count: usize = 0;
        let i: usize = 0;
        while (i < conn.sentCommands.items.len) {
            const cmd = conn.sentCommands.items[i];
            if (pend := conn.getPendingResult(cmd.id)) {
                if (!pend.completed) {
                    try _.handleCdpCommand(alloc, conn, cmd);
                    count += 1;
                }
            }
            i += 1;
        }
        return count;
    }
}
