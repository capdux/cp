// packages/chromium-bidi/src/browser_window_manager.cp
// Pure-CP port of `BrowserProcessor.js` client window geometry, focus, and state transition manager.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiException } from "./protocol_errors.cp";
import { ClientWindowInfo, ClientWindowState } from "./browser_context.cp";

/// Manages browser client windows (`browser.getClientWindows` / `browser.setClientWindowState`).
pub struct ClientWindowManager {
    pub windows: ManagedVec<ClientWindowInfo>;
    pub nextWindowNum: u64;

    pub static fn init(): ClientWindowManager {
        return ClientWindowManager{
            windows: ManagedVec<ClientWindowInfo>.init(std.heap.page_allocator),
            nextWindowNum: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.windows.deinit();
    }

    pub fn registerWindow(*_, alloc: std.mem.Allocator, win: ClientWindowInfo): void! {
        if (win.active) {
            let i: usize = 0;
            while (i < _.windows.items.len) {
                _.windows.items[i].active = false;
                i += 1;
            }
        }
        if (_.windows.capacity() == 0) _.windows.alloc = alloc;
        try _.windows.push(win);
        _.nextWindowNum += 1;
    }

    fn findIndex(winId: string): usize? {
        let i: usize = 0;
        while (i < _.windows.items.len) {
            if (std.mem.eql(u8, _.windows.items[i].clientWindow, winId)) return i;
            i += 1;
        }
        return null;
    }

    pub fn getWindow(winId: string): ClientWindowInfo? {
        if (idx := _.findIndex(winId)) return _.windows.items[idx];
        return null;
    }

    pub fn activateWindow(*_, winId: string): bool {
        const idx = _.findIndex(winId) orelse return false;
        let i: usize = 0;
        while (i < _.windows.items.len) {
            _.windows.items[i].active = (i == idx);
            i += 1;
        }
        return true;
    }

    /// Update window state (`normal`/`maximized`/`minimized`/`fullscreen`) and optional bounds.
    pub fn setWindowState(
        *_,
        winId: string,
        state: ClientWindowState,
        xOpt: i32?,
        yOpt: i32?,
        wOpt: u32?,
        hOpt: u32?,
    ): BidiException? {
        const idx = _.findIndex(winId) orelse return BidiException.invalidArgument("Client window not found");
        _.windows.items[idx].state = state;
        if (state == ClientWindowState.Normal) {
            if (x := xOpt) _.windows.items[idx].x = x;
            if (y := yOpt) _.windows.items[idx].y = y;
            if (w := wOpt) _.windows.items[idx].width = w;
            if (h := hOpt) _.windows.items[idx].height = h;
        }
        return null;
    }

    pub fn removeWindow(*_, winId: string): bool {
        const idx = _.findIndex(winId) orelse return false;
        * = _.windows.orderedRemove(idx);
        return true;
    }

    pub fn windowCount(): usize {
        return _.windows.items.len;
    }
}
