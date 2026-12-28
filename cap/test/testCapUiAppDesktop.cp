// Comprehensive verification suite for `@cap/ui/{app,editor,desktop}` (Phase 3 Track 3-3):
// Exercises multi-window `AppRunner` + `Shell` sinks (`every`/`at`/`fd`/`channelWake`/`hotkey`/`frame`)
// + `Session` + BUI1 `Handoff` / `CrossWindowHandoff`, multiline `SharedDocument` + `LineIndex` +
// `EditorViewport` + `HighlightTrack` (UTF-8, selection, indent/comment/word-jump, coalescing undo/redo),
// and `Desktop` (`SystemPrefsObserver`, `ClipboardData`, `MemoryDesktopHost`, `MemoryPressureMonitor`,
// `MemoryCredStore`). Runs under `std.heap.DebugAllocator` enforcing ZERO memory leaks.

import std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import { HostEvent, Id, NO_KEY, ThemeKind, absF32, key } from "../../packages/@cap/ui/src/gpu/abi.cp";
import { Size } from "../../packages/@cap/ui/src/style.cp";
import { BackingScale, WindowLevel } from "../../packages/@cap/ui/src/host/fakeShell.cp";
import { MotionPref } from "../../packages/@cap/ui/src/motion/track.cp";
import { CaretUnit, Edge, Mods, Selection } from "../../packages/@cap/ui/src/text/editCore.cp";
import {
    EV_BLUR, EV_FOCUS, EV_HOTKEY, EV_QUIT, EV_RESIZE, EV_TICK,
    FakeHost, WindowInfo,
} from "../../packages/@cap/ui/src/window/index.cp";
import {
    AppPoint, AppRunner, AppSpec, CHANNEL_WAKE_EVENT_KIND, ClosePolicy, Cmds,
    CrossWindowHandoff, FD_WAKE_EVENT_KIND, FloatingPanelKind, FontSet, FrameRate,
    HandoffBuf, HandoffError, HandoffReader, HandoffWriter, MAIN, Main, MorphSnapshot,
    OverlayHudKind, QUIT_APP, QuitPolicy, RunnerLoop, Session, Shell, StandardWindowKind, StyleKey,
    StyleTarget, Toolbar, Wakeup, WindowKind, WindowSpec,
} from "../../packages/@cap/ui/src/app/index.cp";
import {
    CaretMoveDir, DocEdit, Document, EditCoalesceKind, EditorIndentConfig, EditorViewport,
    HighlightKind, HighlightSpan, HighlightTrack, HistoryLimit, SharedDocument,
    boundary, mapOffsetBiased, mapOffsetTracked, remapSelection, remapSpan,
} from "../../packages/@cap/ui/src/editor/index.cp";
import {
    ClipboardData, ClipboardKind, CredStore, CredentialError, CredentialErrorKind,
    DesktopError, DesktopErrorKind, MAX_NOTIFICATION_CLICKS, MemoryBudgetConfig,
    MemoryCredStore, MemoryDesktopHost, MemoryLevel, MemoryPressureMonitor, MemorySample,
    Notification, OpenFileOptions, SaveFileOptions, SystemAppearance, SystemPrefs,
    SystemPrefsDiff, SystemPrefsObserver, decodeNulPaths, decodeSingleUtf8,
    encodeNulPaths, isAbsoluteRevealPath, validateOpenUrl, validateRevealPath,
} from "../../packages/@cap/ui/src/desktop/index.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        @panic("testCapUiAppDesktop assertion failed");
    }
}

fn approx(a: f32, b: f32, eps: f32): bool {
    return absF32(a - b) <= eps;
}

// ============================================================================
// Test Harness Types & Callbacks for Multi-Window `AppRunner`
// ============================================================================

enum TestWin: u8 {
    MainWin = 0,
    Inspector = 1,
    Hud = 2,
}

enum TestMsgKind: u8 {
    Ping = 0,
    Chain = 1,
    EveryTick = 2,
    AtDone = 3,
    FdReady = 4,
    ChannelPing = 5,
    HotkeyFired = 6,
    WinChanged = 7,
    CloseReq = 8,
    QuitReq = 9,
    LaterDone = 10,
}

struct TestMsg {
    kind: TestMsgKind = TestMsgKind.Ping,
    arg: u32 = 0,
}

struct AppTestState {
    show_main: bool = true,
    show_inspector: bool = true,
    show_hud: bool = true,
    main_title: []const u8 = "Main",
    main_light: bool = false,
    inspector_h: f32 = 420.0,
    attach_on_close: bool = false,
    attach_on_quit: bool = false,
    attach_every: bool = true,
    attach_at: bool = true,
    attach_fd: bool = true,
    attach_channel: bool = true,
    attach_hotkey: bool = true,
    request_frame: bool = false,
    draw_main: u32 = 0,
    draw_inspector: u32 = 0,
    draw_hud: u32 = 0,
    every_hits: u32 = 0,
    at_hits: u32 = 0,
    fd_hits: u32 = 0,
    channel_hits: u32 = 0,
    hotkey_hits: u32 = 0,
    change_hits: u32 = 0,
    close_hits: u32 = 0,
    quit_hits: u32 = 0,
    ping_hits: u32 = 0,
    chain_hits: u32 = 0,
    later_hits: u32 = 0,
    last_w: f32 = 0.0,
    last_focused: bool = false,
    close_policy: ClosePolicy = ClosePolicy.Close,
}

fn makeWinChangedMsg(info: WindowInfo): TestMsg {
    return TestMsg{ kind: TestMsgKind.WinChanged, arg: (info.w as u32) | (if (info.focused) 0x8000_0000 else 0) };
}

fn appShell(state: *AppTestState, sh: *Shell<TestWin, TestMsg>) {
    if (state.show_main) {
        let std_k = StandardWindowKind{
            initial_size: Size{ w: 900.0, h: 640.0 },
            min: Size{ w: 400.0, h: 300.0 },
            toolbar: Toolbar.unified(220.0),
            close: state.close_policy,
            visible: true,
        };
        let sp = WindowSpec{
            kind: WindowKind{ .Standard = std_k },
            theme: if (state.main_light) ThemeKind.Light else ThemeKind.Dark,
            motion: MotionPref.Full,
            capacity: 256,
        };
        sh.windowWith(TestWin.MainWin, state.main_title, sp) catch {};
        sh.onChange(makeWinChangedMsg);
        if (state.attach_on_close) {
            sh.onClose(TestMsg{ kind: TestMsgKind.CloseReq, arg: 1 }) catch {};
        }
    }
    if (state.show_inspector) {
        let fp = FloatingPanelKind{
            size: Size{ w: 320.0, h: state.inspector_h },
            origin: AppPoint.init(40.0, 80.0),
            close: ClosePolicy.Hide,
            visible: true,
        };
        sh.windowWith(TestWin.Inspector, "Inspector", WindowSpec{ kind: WindowKind{ .FloatingPanel = fp } }) catch {};
    }
    if (state.show_hud) {
        let hud = OverlayHudKind{
            size: Size{ w: 260.0, h: 64.0 },
            origin: AppPoint.init(100.0, 20.0),
            level: WindowLevel.Status,
            close: ClosePolicy.Hide,
            visible: true,
        };
        sh.windowWith(TestWin.Hud, "HUD", WindowSpec{ kind: WindowKind{ .OverlayHud = hud } }) catch {};
    }
    if (state.attach_on_quit) sh.onQuit(TestMsg{ kind: TestMsgKind.QuitReq }) catch {};
    if (state.attach_every) sh.every("heartbeat", 50_000_000, TestMsg{ kind: TestMsgKind.EveryTick }) catch {};
    if (state.attach_at) sh.at("oneshot", 120_000_000, TestMsg{ kind: TestMsgKind.AtDone }) catch {};
    if (state.attach_fd) sh.fd(7, TestMsg{ kind: TestMsgKind.FdReady, arg: 7 }) catch {};
    if (state.attach_channel) sh.channelWake(42, TestMsg{ kind: TestMsgKind.ChannelPing, arg: 42 }) catch {};
    if (state.attach_hotkey) {
        sh.hotkey(9, 49, Mods{ cmd: true, shift: true }, TestMsg{ kind: TestMsgKind.HotkeyFired, arg: 9 }) catch {};
    }
    if (state.request_frame) {
        sh.frame();
        sh.setFrameRate(FrameRate.High);
    }
}

fn appDraw(wid: TestWin, state: *AppTestState, sess: *Session<TestMsg>) {
    * = sess;
    switch (wid) {
        .MainWin => state.draw_main += 1,
        .Inspector => state.draw_inspector += 1,
        .Hud => state.draw_hud += 1,
    }
}

fn appUpdate(state: *AppTestState, msg: TestMsg, cmds: *Cmds<TestMsg>) {
    switch (msg.kind) {
        .Ping => {
            state.ping_hits += 1;
            if (msg.arg == 1) {
                cmds.send(TestMsg{ kind: TestMsgKind.Chain, arg: 2 }) catch {};
                cmds.after(30_000_000, TestMsg{ kind: TestMsgKind.LaterDone, arg: 3 }) catch {};
            }
        },
        .Chain => state.chain_hits += 1,
        .EveryTick => state.every_hits += 1,
        .AtDone => state.at_hits += 1,
        .FdReady => state.fd_hits += 1,
        .ChannelPing => state.channel_hits += 1,
        .HotkeyFired => state.hotkey_hits += 1,
        .WinChanged => {
            state.change_hits += 1;
            state.last_w = (msg.arg & 0xFFFF) as f32;
            state.last_focused = (msg.arg & 0x8000_0000) != 0;
        },
        .CloseReq => state.close_hits += 1,
        .QuitReq => state.quit_hits += 1,
        .LaterDone => state.later_hits += 1,
    }
}

// ============================================================================
// Suite 1: Multi-Window AppRunner, Sinks, Session & BUI1 Handoff
// ============================================================================

fn testAppRunnerAndSinks(alloc: std.mem.Allocator) {
    // Wakeup & FrameRate algebra
    assertTrue(Wakeup.join(Wakeup.Idle, Wakeup.at(100)).eql(Wakeup.at(100)), "wakeup join idle+at");
    assertTrue(Wakeup.join(Wakeup.at(200), Wakeup.at(100)).eql(Wakeup.at(100)), "wakeup join min at");
    assertTrue(Wakeup.join(Wakeup.at(100), Wakeup.Now).isNow(), "wakeup join now wins");
    assertTrue(Wakeup.at(1_000_001).waitMs(0, 60_000) == 2, "wakeup waitMs rounds up");
    assertTrue(Wakeup.at(500).waitMs(1000, 60_000) == 0, "wakeup past deadline == 0");
    assertTrue(FrameRate.join(FrameRate.Normal, FrameRate.fixed(120.0)).eql(FrameRate.fixed(120.0)), "framerate fixed>60 beats normal");
    assertTrue(FrameRate.join(FrameRate.Normal, FrameRate.fixed(45.0)).eql(FrameRate.Normal), "framerate normal beats fixed<=60");
    assertTrue(FrameRate.join(FrameRate.High, FrameRate.fixed(240.0)).eql(FrameRate.High), "framerate high beats all");

    // Multi-window AppRunner lifecycle over FakeHost
    let host = FakeHost.init(alloc);
    defer host.deinit();
    let runner = AppRunner<TestWin, TestMsg>.openHeadless(alloc, BackingScale.Retina2x);
    defer {
        runner.close(*host);
        runner.deinit();
    }
    let st = AppTestState{};

    // FontSet setup before opening windows
    let fset = FontSet.init(alloc);
    fset.add(1, "JetBrains Mono", 0) catch @panic("font add");
    fset.add(1, "Inter", 0) catch @panic("font replace");
    assertTrue(fset.len() == 1, "fontset dedupes same (face, weight)");
    runner.setFonts(*host, move fset);

    // Turn 1: open all 3 windows (MainWin, Inspector, HUD), initial draw & change notification
    runner.setClockNs(10_000_000);
    const keep1 = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 1");
    assertTrue(keep1, "turn 1 continues");
    assertTrue(runner.openCount() == 3, "3 windows open");
    assertTrue(runner.isOpen(TestWin.MainWin) && runner.isOpen(TestWin.Inspector) && runner.isOpen(TestWin.Hud), "all 3 ids open");
    assertTrue(st.draw_main >= 1 && st.draw_inspector >= 1 && st.draw_hud >= 1, "all 3 windows drew");
    assertTrue(st.change_hits >= 1, "initial onChange delivered");

    // Direct synchronous sendToWindow + Cmds.send chain + Cmds.after scheduling
    const sent = runner.sendToWindow(TestWin.MainWin, TestMsg{ kind: TestMsgKind.Ping, arg: 1 }, *st, appUpdate) catch @panic("sendToWindow");
    assertTrue(sent, "sendToWindow succeeded");
    assertTrue(st.ping_hits == 1 && st.chain_hits == 1, "FIFO Cmds.send chain drained");

    // Reactive property diff + focus switch + channel wake + FD wake + hotkey + timers
    st.main_title = "Main (Edited)";
    st.main_light = true;
    st.inspector_h = 520.0;
    const main_h = runner.windowHandle(TestWin.MainWin);
    const insp_h = runner.windowHandle(TestWin.Inspector);
    assertTrue(main_h != 0 && insp_h != 0, "valid host handles");
    assertTrue(host.enqueueHostEvent(main_h, HostEvent{ kind: FD_WAKE_EVENT_KIND, mods: 0, a: 7, b: 0, t_ns: 65_000_000 }), "fd wake queued");
    assertTrue(host.enqueueHostEvent(main_h, HostEvent{ kind: EV_HOTKEY, mods: 0, a: 9, b: 0, t_ns: 66_000_000 }), "hotkey queued");
    assertTrue(host.enqueueHostEvent(main_h, HostEvent{ kind: EV_RESIZE, mods: 0, a: 1024, b: 700, t_ns: 67_000_000 }), "resize queued");
    assertTrue(host.enqueueHostEvent(insp_h, HostEvent{ kind: EV_FOCUS, mods: 0, a: 0, b: 0, t_ns: 68_000_000 }), "focus inspector queued");
    runner.postChannelWake(42, 999) catch @panic("postChannelWake");

    // Advance clock to fire `every` (50ms -> due at 60ms) + `Cmds.after` (30ms -> due at 40ms)
    runner.setClockNs(70_000_000);
    const keep2 = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 2");
    assertTrue(keep2, "turn 2 continues");
    assertTrue(st.every_hits == 1, "every timer fired once");
    assertTrue(st.fd_hits == 1, "fd wake delivered");
    assertTrue(st.channel_hits == 1, "channel wake delivered");
    assertTrue(st.hotkey_hits == 1, "hotkey routed");
    assertTrue(st.later_hits == 1, "Cmds.after fired on due tick");
    assertTrue(st.at_hits == 0, "at timer not yet due at 70ms");
    if (fw := runner.focusedWindowId()) {
        assertTrue(fw == TestWin.Inspector, "focus moved to Inspector");
    } else {
        assertTrue(false, "expected focused window");
    }

    // Advance clock past `at` deadline (120ms) and verify one-shot fires once
    runner.setClockNs(130_000_000);
    const keep3 = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 3");
    assertTrue(keep3, "turn 3 continues");
    assertTrue(st.at_hits == 1, "at timer fired at 130ms");
    assertTrue(st.every_hits >= 2, "every timer advanced and fired again");

    // Backward EV_TICK must be rejected by Session
    const back_tick = HostEvent{ kind: EV_TICK, mods: 0, a: 0, b: 0, t_ns: 1_000 };
    assertTrue(!runner.live.buf[0].session.acceptsTick(back_tick), "session rejects backward EV_TICK");

    // ClosePolicy.Close via EV_QUIT suppresses reopen while still declared, then omission clears suppression
    st.show_inspector = false;
    st.show_hud = false;
    runner.setQuitPolicy(QuitPolicy.Explicit);
    const keep4 = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 4");
    assertTrue(keep4 && runner.openCount() == 1, "only MainWin remains open");
    assertTrue(host.enqueueHostEvent(main_h, HostEvent{ kind: EV_QUIT, mods: 0, a: 0, b: 0, t_ns: 140_000_000 }), "close MainWin");
    const keep5 = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 5");
    assertTrue(keep5 && runner.openCount() == 0, "MainWin closed under Explicit policy without exiting");
    // Still declared in shell -> suppressed from auto-reopen
    const keep6 = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 6");
    assertTrue(keep6 && runner.openCount() == 0, "user-closed window stays suppressed while declared");
    // Omit for 1 turn -> clears suppression; re-declare next turn -> reopens cleanly!
    st.show_main = false;
    * = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 7");
    st.show_main = true;
    * = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 8");
    assertTrue(runner.isOpen(TestWin.MainWin), "MainWin reopened after omission turn");

    // onClose interception & QUIT_APP bypassing onClose
    st.attach_on_close = true;
    st.attach_on_quit = true;
    const reopened_h = runner.windowHandle(TestWin.MainWin);
    * = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 9");
    assertTrue(host.enqueueHostEvent(reopened_h, HostEvent{ kind: EV_QUIT, mods: 0, a: 0, b: 0, t_ns: 150_000_000 }), "intercept close");
    * = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 10");
    assertTrue(st.close_hits == 1 && runner.isOpen(TestWin.MainWin), "onClose intercepted single-window close");

    // App-level QUIT_APP bypasses onClose and delivers onQuit
    assertTrue(host.enqueueHostEvent(reopened_h, HostEvent{ kind: EV_QUIT, mods: QUIT_APP, a: 0, b: 0, t_ns: 160_000_000 }), "QUIT_APP");
    * = RunnerLoop<TestWin, TestMsg>.nextTurn(*runner, *host, *st, appShell, appDraw, appUpdate) catch @panic("turn 11");
    assertTrue(st.quit_hits == 1, "QUIT_APP delivered onQuit bypassing onClose");

    // Abort recovery test
    RunnerLoop<TestWin, TestMsg>.abortTurn(*runner) catch @panic("abortTurn");
    assertTrue(RunnerLoop<TestWin, TestMsg>.computeWaitMs(&runner) <= 60_000, "computeWaitMs valid after abort");
}

fn expectHandoffVersionErr(alloc: std.mem.Allocator, move buf: HandoffBuf): bool {
    let r = HandoffReader.open(alloc, move buf, 5, 10) catch |e| return e == HandoffError.Version;
    r.deinit();
    return false;
}

fn testHandoffProtocol(alloc: std.mem.Allocator) {
    // BUI1 Writer + Reader round-trip
    let w = HandoffWriter.init(alloc, 2) catch @panic("HandoffWriter.init");
    defer w.deinit();
    assertTrue(!(w.putU64(0, 123) catch false), "tag 0 rejected");
    assertTrue(w.putU64(1, 0xDEAD_BEEF_CAFE_BABE) catch false, "put u64");
    assertTrue(!(w.putU64(1, 999) catch false), "duplicate tag rejected");
    assertTrue(w.putF32(2, 3.5) catch false, "put f32");
    assertTrue(w.putBool(3, true) catch false, "put bool");
    assertTrue(w.putText(4, "hello 世界 🚀") catch false, "put utf8 text");
    const raw_bin: [4]u8 = [0xDE, 0xAD, 0x00, 0xFF];
    assertTrue(w.putBytes(5, raw_bin[0..4]) catch false, "put bytes");
    let sealed = w.finish();
    let cloned = sealed.clone(alloc) catch @panic("clone buf");
    let bad_ver_buf = cloned.clone(alloc) catch @panic("clone2");

    let r = HandoffReader.open(alloc, move sealed, 1, 3) catch @panic("HandoffReader.open");
    defer r.deinit();
    assertTrue(r.schemaVer() == 2 && r.fieldCount() == 5, "header & field count");
    assertTrue((r.getU64(1, 0) catch 0) == 0xDEAD_BEEF_CAFE_BABE, "read u64");
    assertTrue(approx(r.getF32(2, 0.0) catch 0.0, 3.5, 0.0001), "read f32");
    assertTrue((r.getBool(3, false) catch false) == true, "read bool");
    assertTrue(std.mem.eql(u8, r.getText(4, "") catch "", "hello 世界 🚀"), "read text");
    assertTrue(std.mem.eql(u8, r.getBytes(5, "") catch "", raw_bin[0..4]), "read bytes");
    assertTrue((r.getU64(99, 777) catch 0) == 777, "missing tag uses fallback");

    // Type mismatch rejected explicitly
    let mismatch_err = false;
    * = r.getU64(4, 0) catch { mismatch_err = true; };
    assertTrue(mismatch_err, "type mismatch error detected");

    // Version out-of-range rejected
    assertTrue(expectHandoffVersionErr(alloc, move bad_ver_buf), "version range enforced");

    // CrossWindowHandoff staging, expiry, claim, and MorphSnapshot resume
    let hcoord = CrossWindowHandoff.init(alloc);
    defer hcoord.deinit();
    const sk = StyleKey{ window: 2, id: 77, owner_gen: 3 };
    const snap = MorphSnapshot{
        key: sk,
        sampled_ns: 1000,
        bounds: [10.0, 20.0, 300.0, 200.0],
        bounds_velocity: [1.5, -2.0, 0.0, 0.0],
        style: StyleTarget{ radius: 8.0, border_w: 1.0, fill_rgba: [0.1, 0.2, 0.3, 1.0], alpha: 0.9 },
        style_velocity: StyleTarget.zero(),
    };
    const tid1 = hcoord.stage(1, 2, 2, move cloned, snap, 1000, 5000) catch @panic("stage 1");
    assertTrue(tid1 == 1 && hcoord.pendingCount() == 1, "staged handoff ticket");
    if (resumed := hcoord.resumeMorph(sk)) {
        assertTrue(approx(resumed.bounds[2], 300.0, 0.001), "morph snapshot resumed");
    } else {
        assertTrue(false, "expected morph snapshot");
    }
    if (claimed := hcoord.claimForWindow(2, 2000)) {
        let mut_claimed = move claimed;
        defer mut_claimed.deinit();
        assertTrue(mut_claimed.source_window == 1 && mut_claimed.target_window == 2, "claimed ticket matches window");
    } else {
        assertTrue(false, "expected claimed ticket");
    }
    assertTrue(hcoord.completedCount() == 1 && hcoord.pendingCount() == 0, "claim completed cleanly");
}

// ============================================================================
// Suite 2: Multiline SharedDocument, LineIndex, Editor, Viewport & Highlights
// ============================================================================

fn sampleKeywordHighlighter(text: []const u8, out: *ManagedVec<HighlightSpan>) {
    let pos: usize = 0;
    while (pos < text.len) {
        if (rel := std.mem.indexOf(u8, text[pos..], "fn")) {
            const at = pos + rel;
            out.push(HighlightSpan{
                span: { start: at, end: at + 2 },
                kind: HighlightKind.Keyword,
                priority: 1,
            }) catch return;
            pos = at + 2;
        } else {
            break;
        }
    }
}

fn testMultilineEditor(alloc: std.mem.Allocator) {
    let sdoc = (SharedDocument.init(alloc, key("doc-main"), "alpha\n  beta 世界\ngamma", HistoryLimit.init(32, 65536), 8) catch @panic("sdoc init")) ?? @panic("sdoc null");
    defer sdoc.deinit();

    assertTrue(!sdoc.isDirty(), "initial doc not dirty");
    assertTrue(sdoc.lineCount() == 3, "3 initial lines");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "alpha"), "line 0");
    assertTrue(std.mem.eql(u8, sdoc.lineText(1), "  beta 世界"), "line 1 UTF-8");
    assertTrue(std.mem.eql(u8, sdoc.lineText(2), "gamma"), "line 2");

    // UTF-8 Line/Col <-> Byte Offset + UTF-16 column check
    const off_han = sdoc.lineColToOffset(1, 7); // "  beta " = 7 ASCII graphemes, then '世'
    const lc_han = sdoc.offsetToLineCol(off_han);
    assertTrue(lc_han.line == 1 && lc_han.col_graphemes == 7 && lc_han.col_bytes == 7, "line/col before CJK");
    const off_after_cjk = sdoc.lineColToOffset(1, 9); // after "世界"
    const lc_after = sdoc.offsetToLineCol(off_after_cjk);
    assertTrue(lc_after.col_graphemes == 9 && lc_after.col_bytes == 13, "CJK 3-byte grapheme mapping");
    assertTrue(sdoc.utf16ColAt(off_after_cjk) == 9, "UTF-16 col for BMP CJK");

    // Mount two panes on two different windows
    const p1 = (sdoc.mount(key("pane-1"), 1) catch @panic("mount p1")) ?? @panic("p1 null");
    const p2 = (sdoc.mount(key("pane-2"), 2) catch @panic("mount p2")) ?? @panic("p2 null");
    assertTrue(sdoc.paneLive(p1) && sdoc.paneLive(p2), "both panes live");

    // Position pane 2 on line 2 ("gamma") and pane 1 at end of line 0 ("alpha")
    const gamma_off = sdoc.lineSpan(2).start;
    assertTrue(sdoc.position(p2, sdoc.rev(), Selection{ anchor: gamma_off, caret: gamma_off + 5 }, 40.0), "position p2");
    assertTrue(sdoc.position(p1, sdoc.rev(), Selection{ anchor: 5, caret: 5 }, 0.0), "position p1");

    // Coalescing typing in pane 1 auto-remaps pane 2 selection!
    * = sdoc.insertText(p1, "!", 1_000_000) catch @panic("type 1");
    * = sdoc.insertText(p1, "?", 2_000_000) catch @panic("type 2");
    assertTrue(sdoc.isDirty() && sdoc.undoLen() == 1, "consecutive typing coalesced into 1 undo entry");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "alpha!?"), "typed text inserted");
    if (sess2 := sdoc.session(p2)) {
        assertTrue(sess2.selection.start() == gamma_off + 2 && sess2.rev == sdoc.rev(), "pane 2 remapped across pane 1 edit");
    } else {
        assertTrue(false, "pane 2 missing");
    }

    // Undo coalesced typing in one step, then redo
    * = sdoc.undo(p1) catch @panic("undo");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "alpha"), "undo restored original line 0");
    assertTrue(sdoc.redoLen() == 1, "redo entry recorded");
    * = sdoc.redo(p1) catch @panic("redo");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "alpha!?"), "redo reapplied typing");

    // Auto-indent newline from line 1 ("  beta 世界")
    const line1_end = sdoc.lineSpan(1).end;
    assertTrue(sdoc.position(p1, sdoc.rev(), Selection{ anchor: line1_end, caret: line1_end }, 0.0), "pos end of line 1");
    * = sdoc.insertNewlineAutoIndent(p1, 5_000_000_000) catch @panic("auto-indent");
    assertTrue(sdoc.lineCount() == 4, "line count incremented to 4");
    assertTrue(std.mem.eql(u8, sdoc.lineText(2), "  "), "auto-indent preserved 2 spaces");

    // Multi-line indent, outdent, and line comment toggle
    const cfg = EditorIndentConfig{ tab_width: 2, use_spaces: true, comment_prefix: "// " };
    assertTrue(sdoc.selectAll(p1), "select all");
    * = sdoc.indentLines(p1, cfg) catch @panic("indentLines");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "  alpha!?"), "line 0 indented");
    * = sdoc.outdentLines(p1, cfg) catch @panic("outdentLines");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "alpha!?"), "line 0 outdented");
    * = sdoc.toggleLineComment(p1, "// ") catch @panic("comment on");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "// alpha!?"), "comment added");
    * = sdoc.toggleLineComment(p1, "// ") catch @panic("comment off");
    assertTrue(std.mem.eql(u8, sdoc.lineText(0), "alpha!?"), "comment toggled off");

    // Word jump, vertical navigation, duplicateLines, findNext & replaceAll
    assertTrue(sdoc.position(p1, sdoc.rev(), Selection{ anchor: 0, caret: 0 }, 0.0), "caret at 0");
    assertTrue(sdoc.moveCaret(p1, CaretMoveDir.Right, CaretUnit.Word, false, 10), "word right");
    assertTrue(sdoc.moveCaret(p1, CaretMoveDir.Down, CaretUnit.Grapheme, false, 10), "move down");
    * = sdoc.duplicateLines(p1) catch @panic("duplicateLines");
    assertTrue(sdoc.lineCount() == 5, "line duplicated");
    if (m := sdoc.findNext("GAMMA", 0, false)) {
        assertTrue(m.end > m.start, "case-insensitive findNext matched");
    } else {
        assertTrue(false, "expected findNext match");
    }
    const replaced = sdoc.replaceAll(p1, "gamma", "fn main", true) catch @panic("replaceAll");
    assertTrue(replaced == 1, "replaceAll count == 1");

    // HighlightTrack hook + delta remapping + Viewport scrolling & hit test
    sdoc.highlightsMut().runHook(sdoc.text(), sdoc.rev(), sampleKeywordHighlighter);
    assertTrue(sdoc.highlightsRef().len() == 1, "syntax hook found 'fn'");
    let vp = EditorViewport.init(400.0, 60.0, 20.0, 8.0);
    vp.ensureLineVisible(4, sdoc.lineCount());
    assertTrue(vp.scroll_y > 0.0, "viewport scrolled to reveal line 4");
    const vis = vp.visibleLines(sdoc.lineCount());
    assertTrue(vis.count() > 0 && vis.end_line <= sdoc.lineCount(), "visible line window bounded");
    const hit_off = vp.hitTestOffset(sdoc.documentRef(), 16.0, 10.0);
    assertTrue(hit_off <= sdoc.len(), "viewport hitTestOffset within document");
    const cr = vp.caretRect(sdoc.documentRef(), hit_off);
    assertTrue(cr.h == 20.0, "caretRect height matches line_height");

    // IME preedit + commit + detach pane to window 3 + unmount & slot reuse + markSaved
    assertTrue(sdoc.beginPreedit(p1, "にほん", 0, 3) catch false, "beginPreedit");
    * = sdoc.commitPreedit(p1, "日本") catch @panic("commitPreedit");
    assertTrue(sdoc.detachPaneToWindow(p2, 3), "detachPaneToWindow moved p2 to window 3");
    assertTrue(!sdoc.detachPaneToWindow(p2, 3), "same-window detach rejected");
    const slots_before = sdoc.paneSlotCount();
    assertTrue(sdoc.unmount(p2) && !sdoc.paneLive(p2), "unmount retired p2");
    const p3 = (sdoc.mount(key("pane-3"), 4) catch @panic("remount")) ?? @panic("p3 null");
    assertTrue(sdoc.paneLive(p3) && sdoc.paneSlotCount() == slots_before, "retired pane slot recycled");
    sdoc.markSaved();
    assertTrue(!sdoc.isDirty(), "markSaved cleared dirty flag");
}

// ============================================================================
// Suite 3: Desktop Integration, SystemPrefsObserver, MemoryPressure & CredStore
// ============================================================================

let g_prefs_notified: u32 = 0;
fn onSystemPrefsChanged(tag: u64, prefs: SystemPrefs, diff: SystemPrefsDiff) {
    if (tag == 777 && diff.anyChanged()) {
        g_prefs_notified += 1;
        * = prefs;
    }
}

let g_trim_order: [4]u64 = [0, 0, 0, 0];
let g_trim_count: usize = 0;
fn onTrimCache(tag: u64, level: MemoryLevel): u64 {
    if (g_trim_count < 4) {
        g_trim_order[g_trim_count] = tag;
        g_trim_count += 1;
    }
    return if (level == MemoryLevel.Critical) 4096 else 1024;
}

fn testDesktopIntegration(alloc: std.mem.Allocator) {
    // SystemPrefsObserver (theme, dark-mode, reduced-motion, push & pull)
    g_prefs_notified = 0;
    let obs = SystemPrefsObserver.init(alloc, SystemPrefs.darkDefault());
    defer obs.deinit();
    const sub_id = obs.subscribe(777, onSystemPrefsChanged) catch @panic("subscribe");
    const d1 = obs.setDarkMode(false, 100) catch @panic("setDarkMode");
    assertTrue(d1.theme_changed && !obs.isDarkMode() && obs.theme() == ThemeKind.Light, "switched to light mode");
    const d2 = obs.setReducedMotion(true, 200) catch @panic("setReducedMotion");
    assertTrue(d2.motion_changed && obs.reducedMotion() && obs.motionPref() == MotionPref.Reduced, "reduced motion enabled");
    assertTrue(g_prefs_notified == 2 && obs.pendingCount() == 2, "push + pull events recorded");
    assertTrue(obs.pollEvent() != null && obs.pollEvent() != null && obs.pollEvent() == null, "FIFO pull drained");
    assertTrue(obs.unsubscribe(sub_id), "unsubscribed listener");

    // Strict URL & reveal-path validators
    validateOpenUrl("https://example.com/path?q=1") catch @panic("valid https");
    validateOpenUrl("http://user@127.0.0.1:8080/test") catch @panic("valid http with userinfo");
    validateOpenUrl("mailto:team@example.com?subject=hi") catch @panic("valid mailto");
    let bad_url = false;
    validateOpenUrl("javascript:alert(1)") catch { bad_url = true; };
    assertTrue(bad_url, "javascript: scheme rejected");
    bad_url = false;
    validateOpenUrl("mailto:?") catch { bad_url = true; };
    assertTrue(bad_url, "empty mailto:? rejected");
    bad_url = false;
    validateOpenUrl("https://bad\\host") catch { bad_url = true; };
    assertTrue(bad_url, "backslash in URL rejected");

    validateRevealPath("/tmp/file.txt") catch @panic("valid posix reveal path");
    validateRevealPath("C:\\Users\\demo\\a.txt") catch @panic("valid windows reveal path");
    assertTrue(!isAbsoluteRevealPath("relative/path.txt"), "relative path rejected");
    assertTrue(!isAbsoluteRevealPath("\\\\server\\share"), "UNC path rejected");

    // NUL-path codec roundtrip
    const p_arr: [2][]const u8 = ["/a/one.txt", "/b/two.txt"];
    let enc = encodeNulPaths(alloc, p_arr[0..2]) catch @panic("encodeNulPaths");
    defer enc.deinit();
    let dec_list = decodeNulPaths(alloc, enc.asSlice()) catch @panic("decodeNulPaths");
    defer dec_list.deinit();
    assertTrue(dec_list.len() == 2 && std.mem.eql(u8, dec_list.at(1), "/b/two.txt"), "NUL path roundtrip");
    let single = decodeSingleUtf8(alloc, "notif-1") catch @panic("decodeSingleUtf8");
    defer single.deinit();
    assertTrue(std.mem.eql(u8, single.asSlice(), "notif-1"), "single utf8 decode");

    // MemoryDesktopHost (dialogs, badge, URL, reveal, notifications, clipboard, error injection)
    let desk = MemoryDesktopHost.init(alloc);
    defer desk.deinit();
    desk.pushOpenReply(p_arr[0..2]) catch @panic("pushOpenReply");
    let open_opts = OpenFileOptions.init(alloc);
    defer open_opts.deinit();
    open_opts.setTitle("Pick Files") catch @panic("setTitle");
    open_opts.addExtension("cp") catch @panic("addExtension");
    if (picked := desk.openFiles(&open_opts) catch @panic("openFiles")) {
        let mut_p = move picked;
        defer mut_p.deinit();
        assertTrue(mut_p.len() == 2, "openFiles returned 2 paths");
    } else {
        assertTrue(false, "expected openFiles reply");
    }

    desk.pushSaveReply("/tmp/saved.cp") catch @panic("pushSaveReply");
    let save_opts = SaveFileOptions.init(alloc);
    defer save_opts.deinit();
    save_opts.setDefaultName("saved.cp") catch @panic("setDefaultName");
    if (saved := desk.saveFile(&save_opts) catch @panic("saveFile")) {
        let mut_s = move saved;
        defer mut_s.deinit();
        assertTrue(std.mem.eql(u8, mut_s.asSlice(), "/tmp/saved.cp"), "saveFile returned path");
    } else {
        assertTrue(false, "expected saveFile reply");
    }

    desk.setDockBadge("3") catch @panic("setDockBadge");
    assertTrue(std.mem.eql(u8, desk.currentBadge() ?? "", "3"), "badge set");
    desk.setDockBadge("") catch @panic("clear badge");
    assertTrue(desk.currentBadge() == null && desk.badgeHistoryLen() == 2, "empty badge clears");

    desk.openUrl("https://capdux.dev") catch @panic("openUrl");
    desk.revealFile("/tmp/saved.cp") catch @panic("revealFile");
    assertTrue(desk.openedUrlCount() == 1 && desk.revealedFileCount() == 1, "url & reveal recorded");

    let note = Notification.init(alloc, "Build Done", "Zero leaks") catch @panic("Notification.init");
    defer note.deinit();
    note.setIdentifier("build-1") catch @panic("setIdentifier");
    desk.notify(&note) catch @panic("notify");
    assertTrue(desk.notificationCount() == 1, "notification recorded");
    desk.dismissNotification("build-1") catch @panic("dismissNotification");
    assertTrue(desk.notificationCount() == 0 && desk.dismissedNotificationCount() == 1, "notification dismissed");

    // Notification click queue ring-buffer cap
    let ci: usize = 0;
    while (ci < MAX_NOTIFICATION_CLICKS + 2) : (ci += 1) {
        desk.pushNotificationClick("clk") catch @panic("pushClick");
    }
    if (first_click := desk.pollNotificationClick() catch @panic("pollClick")) {
        let mut_fc = move first_click;
        defer mut_fc.deinit();
        assertTrue(std.mem.eql(u8, mut_fc.asSlice(), "clk"), "polled click");
    }

    // Clipboard mutual exclusion (Text -> Files -> PNG)
    desk.clipboardWriteText("hello clip") catch @panic("clip text");
    let rt = desk.clipboardReadText() catch @panic("read clip text");
    defer rt.deinit();
    assertTrue(std.mem.eql(u8, rt.asSlice(), "hello clip"), "clipboard text read");
    desk.clipboardWriteFiles(p_arr[0..2]) catch @panic("clip files");
    let rf = desk.clipboardReadFiles() catch @panic("read clip files");
    defer rf.deinit();
    assertTrue(rf.len() == 2, "clipboard files read");
    const png_stub: [4]u8 = [0x89, 'P', 'N', 'G'];
    desk.clipboardWritePng(png_stub[0..4]) catch @panic("clip png");
    let rf_after = desk.clipboardReadFiles() catch @panic("read clip files after png");
    defer rf_after.deinit();
    assertTrue(rf_after.len() == 0, "PNG write cleared files slot");
    if (rp := desk.clipboardReadPng() catch @panic("read clip png")) {
        let mut_rp = move rp;
        defer mut_rp.deinit();
        assertTrue(mut_rp.len == 4, "PNG bytes preserved");
    }

    // One-shot error injection
    desk.setNextError(DesktopErrorKind.Unsupported);
    let inj_hit = false;
    desk.openUrl("https://capdux.dev") catch |e| { inj_hit = (e == DesktopError.Unsupported); };
    assertTrue(inj_hit, "one-shot error injection worked");

    // MemoryPressureMonitor (Normal -> Warning -> Critical + hysteresis + priority trim callbacks)
    g_trim_count = 0;
    let mem_cfg = MemoryBudgetConfig{
        warning_bytes: 1000,
        critical_bytes: 2000,
        hysteresis_bytes: 200,
        trim_cooldown_ns: 500,
    };
    let mon = MemoryPressureMonitor.init(alloc, mem_cfg);
    defer mon.deinit();
    * = mon.registerTrim(10, 50, MemoryLevel.Warning, onTrimCache) catch @panic("reg trim low");
    * = mon.registerTrim(20, 200, MemoryLevel.Warning, onTrimCache) catch @panic("reg trim high");
    * = mon.registerTrim(30, 150, MemoryLevel.Critical, onTrimCache) catch @panic("reg trim crit");

    const rep_warn = mon.recordSample(MemorySample{ resident_bytes: 1200, cache_bytes: 300, timestamp_ns: 1000 });
    assertTrue(rep_warn.level == MemoryLevel.Warning && rep_warn.callbacks_invoked == 2 && rep_warn.bytes_freed == 2048, "warning invoked 2 hooks");
    assertTrue(g_trim_order[0] == 20 && g_trim_order[1] == 10, "higher priority trim ran first");

    // Hysteresis holds Warning at 850 (> 1000 - 200 = 800)
    const rep_hold = mon.recordSample(MemorySample{ resident_bytes: 850, cache_bytes: 100, timestamp_ns: 1100 });
    assertTrue(rep_hold.level == MemoryLevel.Warning && !rep_hold.level_changed, "hysteresis prevented oscillation");

    // Escalate to Critical -> invokes all 3 callbacks
    g_trim_count = 0;
    const rep_crit = mon.recordSample(MemorySample{ resident_bytes: 2500, cache_bytes: 500, timestamp_ns: 1200 });
    assertTrue(rep_crit.level == MemoryLevel.Critical && rep_crit.callbacks_invoked == 3 && rep_crit.bytes_freed == 12288, "critical invoked all 3 hooks");
    assertTrue(g_trim_order[0] == 20 && g_trim_order[1] == 30 && g_trim_order[2] == 10, "critical priority order verified");

    // Recover below warning exit threshold (<= 799) -> Normal
    const rep_norm = mon.recordSample(MemorySample{ resident_bytes: 500, cache_bytes: 50, timestamp_ns: 2000 });
    assertTrue(rep_norm.level == MemoryLevel.Normal, "recovered to Normal");

    // Secure CredStore (MemoryCredStore) with zeroization & validation
    let creds = CredStore.init(alloc);
    defer creds.deinit();
    creds.set("cap.ui.test", "alice", "s3cr3t-token") catch @panic("cred set");
    assertTrue(creds.count() == 1 && creds.contains("cap.ui.test", "alice"), "cred stored");
    let got_sec = creds.get("cap.ui.test", "alice") catch @panic("cred get");
    assertTrue(std.mem.eql(u8, got_sec.asSlice(), "s3cr3t-token"), "cred retrieved");
    got_sec.deinit();

    // Overwrite zeroizes old secret
    creds.set("cap.ui.test", "alice", "rotated-token") catch @panic("cred overwrite");
    assertTrue(creds.zeroizedCount() == 1, "overwrite zeroized previous secret");
    creds.delete("cap.ui.test", "alice") catch @panic("cred delete");
    assertTrue(creds.count() == 0 && creds.zeroizedCount() == 2, "delete zeroized secret");

    // Invalid key/secret rejected before injected errors
    creds.setNextError(CredentialErrorKind.AccessDenied);
    let inv_key = false;
    creds.set("", "alice", "abc") catch |e| { inv_key = (e == CredentialError.InvalidKey); };
    assertTrue(inv_key, "empty service key rejected before injected error");
    let denied = false;
    creds.set("svc", "alice", "abc") catch |e| { denied = (e == CredentialError.AccessDenied); };
    assertTrue(denied, "injected AccessDenied fired on valid call");
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak_check = gpa.deinit();
        assertTrue(leak_check == .ok, "DebugAllocator detected memory leak!");
    }
    const alloc = gpa.allocator();

    testAppRunnerAndSinks(alloc);
    testHandoffProtocol(alloc);
    testMultilineEditor(alloc);
    testDesktopIntegration(alloc);

    std.debug.print("PASS testCapUiAppDesktop: AppRunner+Sinks+Session+Handoff+SharedDocument+Editor+Desktop (0 leaks)\n", .{});
}
