// Origin: Ported from _ref/blood/pkg/ui/terminal/{theme,input,links,shell_hooks,transport,workspace,session}_tests.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// End-to-end runtime & zero-leak (`std.heap.DebugAllocator`) verification for Phase 3 Track 3-4 Part A:
//   theme.cp, shellHooks.cp, links.cp, input.cp, transport.cp,
//   sessionState.cp, sessionParser.cp, sessionSelection.cp, sessionCore.cp, workspaces.cp.

import std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import { HostEvent } from "../../packages/@cap/ui/src/gpu/abi.cp";
import {
    ATTR_BOLD, ATTR_ITALIC, ATTR_UNDERCURL, PackedColor, WidthMethod,
} from "../../packages/@cap/ui/src/tokens/index.cp";
import {
    EV_DOWN, EV_KEY, EV_KEY_UP, EV_RESIZE, EV_SCROLL, EV_TEXT, HOST_KEY_ENTER, HOST_KEY_UP,
    WHEEL_PRECISE,
} from "../../packages/@cap/ui/src/window/coreEvents.cp";
import {
    CursorShape, Rgb, TermPalette, TermTheme, ThemeKind, ThemePreset, defaultPaletteRgb,
    ensureMinContrast, materializePalette256, parseOscColorSpec, srgbContrastRatio, srgbDim,
    srgbDimToward,
} from "../../packages/@cap/ui/src/terminal/theme.cp";
import {
    CommandBlockHistory, PromptMarkKind, PromptStatus, ShellKind, decodeOscCwdInto,
    parseOsc133Payload, shellIntegrationScript,
} from "../../packages/@cap/ui/src/terminal/shellHooks.cp";
import {
    DetectedLinkList, HyperlinkTable, LinkKind, LinkTarget, LogicalLineMap, detectLinkAt,
    detectLinks, formatLinkPreview, isSafeUriScheme, sanitizePreviewUrl, stripFileUriCwd,
} from "../../packages/@cap/ui/src/terminal/links.cp";
import {
    CellMetrics, ClickKind, ClickTracker, GridSize, HostPlatform, InputContext, InputTracker,
    KITTY_DISAMBIGUATE, KITTY_REPORT_EVENTS, KITTY_REPORT_TEXT, KeyAction, KeyEncodeConfig,
    KeyEvent, KeyKind, KeyMods, KittyFlags, ModifyOtherKeys, MouseButton, MouseEncoding,
    MouseEvent, MouseEventKind, MouseTrackingMode, OptionAsAlt, PaneInput, PaneInputTag,
    PixelSize, TermKey, encodeBracketedPaste, encodeColorSchemeReport, encodeFocusEvent,
    encodeInBandResize, encodeKeyEvent, encodeMouseEvent, translateHostEvent,
} from "../../packages/@cap/ui/src/terminal/input.cp";
import {
    CaphostdRelayTransport, LoopbackTransport, PollReadKind, RelayFrameKind, TxQueue, WsFrameKind,
    WsFraming, WsIncomingKind, buildDemoSample, decodeWsMessageFramed, encodePtyResizeJson,
    encodeRelayFrame, ptyUpdateUrlFromWs, validateAuthHeader, wsFramingForUrl,
} from "../../packages/@cap/ui/src/terminal/transport.cp";
import {
    ActiveScreen, UnderlineStyle,
} from "../../packages/@cap/ui/src/terminal/sessionState.cp";
import {
    AbsPoint, SearchMatch, Selection, SelectionKind, extractSelectionText, searchScrollback,
} from "../../packages/@cap/ui/src/terminal/sessionSelection.cp";
import {
    OverlayKind, PaneActionKind, PaneActionList, PaneState, SYNC_HOLD_MAX_NS,
} from "../../packages/@cap/ui/src/terminal/sessionCore.cp";
import {
    PaneRect, SplitAxis, SplitDirection, SplitTree, TabActionList, WorkspaceConfig,
    WorkspaceManager,
} from "../../packages/@cap/ui/src/terminal/workspaces.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic(msg);
    }
}

fn assertEqlStr(actual: []const u8, expected: []const u8, msg: string) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR FAILED ({s}): actual='{s}' expected='{s}'\n", .{ msg, actual, expected });
        @panic(msg);
    }
}

fn testTheme(alloc: std.mem.Allocator)! {
    const dark = TermTheme.dark();
    const light = TermTheme.light();
    assertTrue(!dark.eql(light), "dark and light themes differ");
    assertTrue(TermTheme.fromPreset(ThemePreset.Nord).fg.eql(Rgb.fromHex(0xD8DEE9)), "Nord fg");
    assertTrue(TermTheme.fromPreset(ThemePreset.TokyoNight).bg.eql(Rgb.fromHex(0x1A1B26)), "TokyoNight bg");

    // 256-color xterm cube & grayscale ramp
    assertTrue(defaultPaletteRgb(16).eql(Rgb.init(0, 0, 0)), "cube index 16 black");
    assertTrue(defaultPaletteRgb(196).eql(Rgb.init(255, 0, 0)), "cube index 196 red");
    assertTrue(defaultPaletteRgb(231).eql(Rgb.init(255, 255, 255)), "cube index 231 white");
    assertTrue(defaultPaletteRgb(232).eql(Rgb.init(8, 8, 8)), "gray 232");
    assertTrue(defaultPaletteRgb(255).eql(Rgb.init(238, 238, 238)), "gray 255");

    // Palette overrides + PackedColor resolution
    let pal = TermPalette.fromTheme(dark);
    assertTrue(pal.resolveFg(PackedColor.defaultColor()).eql(dark.fg), "default fg");
    assertTrue(pal.resolveFg(PackedColor.ansi(1)).eql(dark.ansi[1]), "ansi 1");
    assertTrue(pal.resolveFg(PackedColor.rgb(12, 34, 56)).eql(Rgb.init(12, 34, 56)), "truecolor");
    pal.setColor(1, Rgb.init(250, 10, 20));
    assertTrue(pal.resolveFg(PackedColor.ansi(1)).eql(Rgb.init(250, 10, 20)), "override ansi 1");
    pal.resetColor(1);
    assertTrue(pal.resolveFg(PackedColor.ansi(1)).eql(dark.ansi[1]), "reset ansi 1");

    // Dimming & WCAG contrast
    const dimmed = srgbDim(Rgb.init(200, 100, 50));
    assertTrue(dimmed.r < 200 && dimmed.g < 100, "srgbDim darkens");
    const toward = srgbDimToward(Rgb.white(), Rgb.black());
    assertTrue(toward.r > 140 && toward.r < 170, "srgbDimToward 62%");
    const ratio = srgbContrastRatio(Rgb.white(), Rgb.black());
    assertTrue(ratio > 20.5 && ratio <= 21.1, "WCAG black/white 21:1");
    const nudged = ensureMinContrast(Rgb.init(30, 32, 38), dark.bg, 4.5);
    assertTrue(srgbContrastRatio(nudged, dark.bg) >= 4.5, "ensureMinContrast achieves 4.5:1");

    // OSC color spec parser
    assertTrue(parseOscColorSpec("#f0a").?.eql(Rgb.init(255, 0, 170)), "#RGB");
    assertTrue(parseOscColorSpec("#123456").?.eql(Rgb.init(0x12, 0x34, 0x56)), "#RRGGBB");
    assertTrue(parseOscColorSpec("rgb:ab/cd/ef").?.eql(Rgb.init(0xab, 0xcd, 0xef)), "rgb:RR/GG/BB");
    assertTrue(CursorShape.fromDecscusr(5) == CursorShape.Bar, "DECSCUSR 5 -> Bar");

    let lut = ManagedVec<Rgb>.init(alloc);
    materializePalette256(pal, *lut)?;
    assertTrue(lut.length() == 256, "materializePalette256 len 256");
}

fn testShellHooks(alloc: std.mem.Allocator)! {
    assertTrue(shellIntegrationScript(ShellKind.Zsh).len > 200, "zsh script");
    assertTrue(shellIntegrationScript(ShellKind.Bash).len > 400, "bash script");
    assertTrue(shellIntegrationScript(ShellKind.Fish).len > 200, "fish script");
    assertTrue(shellIntegrationScript(ShellKind.PowerShell).len > 400, "pwsh script");
    assertTrue(shellIntegrationScript(ShellKind.Cmd).len > 100, "cmd script");
    assertTrue(ShellKind.fromProgramPath("/usr/bin/zsh").? == ShellKind.Zsh, "detect zsh");
    assertTrue(ShellKind.fromProgramPath("C:\\Windows\\System32\\cmd.exe").? == ShellKind.Cmd, "detect cmd");

    const ev_a = parseOsc133Payload("A;cl=line").?;
    assertTrue(ev_a.kind == PromptMarkKind.PromptStart && ev_a.cl_fresh_line, "OSC 133 A");
    const ev_d = parseOsc133Payload("D;127").?;
    assertTrue(ev_d.kind == PromptMarkKind.CommandEnd && ev_d.exit_code.? == 127, "OSC 133 D;127");

    let hist = CommandBlockHistory.init(alloc);
    let cwd_buf = OwnedBytes.init(alloc);
    assertTrue(decodeOscCwdInto("file://localhost/home/dev/my%20proj", *cwd_buf)?, "decode OSC 7");
    assertEqlStr(cwd_buf.asSlice(), "/home/dev/my proj", "decoded CWD");
    assertTrue(hist.setCwd(cwd_buf.asSlice())?, "setCwd");
    assertTrue(hist.setTitle("CapCode", true, true)?, "setTitle");
    hist.pushTitle()?;
    assertTrue(hist.setTitle("vim", true, false)?, "setTitle 2");
    assertTrue(hist.popTitle()?, "popTitle");
    assertEqlStr(hist.title(), "CapCode", "restored title");

    hist.recordMark(ev_a, 10, 0, 1000)?;
    hist.recordMark(parseOsc133Payload("B").?, 10, 4, 1100)?;
    hist.recordMark(parseOsc133Payload("C").?, 10, 12, 1200)?;
    hist.recordMark(ev_d, 15, 0, 2200)?;
    hist.recordMark(parseOsc133Payload("A").?, 16, 0, 2300)?;
    assertTrue(hist.count() == 2, "2 prompt blocks");
    assertTrue(hist.lastExitCode().? == 127, "last exit code 127");
    assertTrue(hist.blockAtRow(12).?.status == PromptStatus.Failed, "block 0 failed");
    assertTrue(hist.jumpPrevPrompt(16).? == 10, "jumpPrevPrompt");
    assertTrue(hist.jumpNextPrompt(10).? == 16, "jumpNextPrompt");
}

fn testLinks(alloc: std.mem.Allocator)! {
    assertTrue(isSafeUriScheme("https://opencode.ai"), "https safe");
    assertTrue(isSafeUriScheme("mailto:dev@cap.dev"), "mailto safe");
    assertTrue(!isSafeUriScheme("javascript:alert(1)"), "javascript rejected");
    assertTrue(!isSafeUriScheme("http://bad\x07url"), "control byte rejected");

    let cwd_plain = stripFileUriCwd(alloc, "file://host/tmp/hello%20world")?;
    assertEqlStr(cwd_plain.asSlice(), "/tmp/hello world", "stripFileUriCwd");

    // Userinfo redaction & bidi spoofing defense
    let redacted = sanitizePreviewUrl(alloc, "https://alice:secret@example.com/path")?;
    assertEqlStr(redacted.asSlice(), "https://***@example.com/path", "userinfo redacted");
    let spoof = sanitizePreviewUrl(alloc, "https:\xE2\x80\xAE//user:pass@evil.org/x")?;
    assertTrue(std.mem.indexOf(u8, spoof.asSlice(), "pass") == null, "bidi spoofed userinfo redacted");

    let tgt = LinkTarget.url(alloc, "https://github.com/anomalyco/blood/blob/main/pkg/ui/terminal/session.blood")?;
    let prev = formatLinkPreview(alloc, tgt, 36, WidthMethod.Unicode)?;
    assertTrue(std.mem.startsWith(u8, prev.asSlice(), "https://github.com"), "preview preserves origin");

    // URL + file:line:col + file(line,col) + Python traceback detection
    let links = DetectedLinkList.init(alloc);
    const sample = "See https://opencode.ai/docs_(v1). Also src/main.cp:42:7 and app.ts(18, 3) and File \"lib/a.py\", line 99";
    detectLinks(alloc, sample, "/repo", *links)?;
    assertTrue(links.length() == 4, "detected 4 links");
    const sl = links.asSlice();
    assertTrue(sl[0].target.isUrl(), "link 0 url");
    assertEqlStr(sl[0].target.uriOrPath(), "https://opencode.ai/docs_(v1)", "balanced parens url");
    assertTrue(sl[1].target.isFile() && sl[1].target.line.? == 42 && sl[1].target.col.? == 7, "file:line:col");
    assertEqlStr(sl[1].target.uriOrPath(), "/repo/src/main.cp", "resolved relative file");
    assertTrue(sl[2].target.isFile() && sl[2].target.line.? == 18 && sl[2].target.col.? == 3, "file(line,col)");
    assertTrue(sl[3].target.isFile() && sl[3].target.line.? == 99, "python traceback");

    let hit = detectLinkAt(alloc, sample, "/repo", 45)?;
    assertTrue(hit != null, "detectLinkAt hit");

    // OSC-8 HyperlinkTable
    let htab = HyperlinkTable.init(alloc);
    const id1 = htab.intern("id=grp1", "https://cap.dev")?;
    const id2 = htab.intern("id=grp1", "https://cap.dev")?;
    assertTrue(id1 > 0 && id1 == id2, "OSC-8 dedup");
    assertEqlStr(htab.uriFor(id1).?, "https://cap.dev", "OSC-8 uri lookup");
    assertTrue(htab.sameLink(id1, id2), "OSC-8 sameLink");
}

fn testInput(alloc: std.mem.Allocator)! {
    const m = CellMetrics.defaultMono();
    const grid = m.gridFor(800.0, 400.0);
    assertTrue(grid.cols > 80 && grid.rows > 15, "gridFor reasonable dimensions");
    const cell = m.hitCell(m.pad_x + m.cell_w * 5.2, m.pad_y + m.cell_h * 3.1, grid);
    assertTrue(cell.col == 5 && cell.row == 3, "hitCell exact");

    let ct = ClickTracker.init();
    assertTrue(ct.record(MouseButton.Left, 20.0, 20.0, 100) == ClickKind.Single, "single click");
    assertTrue(ct.record(MouseButton.Left, 21.0, 21.0, 200_000_000) == ClickKind.Double, "double click");
    assertTrue(ct.record(MouseButton.Left, 21.0, 21.0, 350_000_000) == ClickKind.Triple, "triple click");

    // HostEvent translation: shortcut + key/text pairing + precise scroll
    let tracker = InputTracker.init();
    const ctx_mac = InputContext{ overlay_open: false, has_selection: true, platform: HostPlatform.MacOs };
    let ev_cmd_f = translateHostEvent(alloc, HostEvent{ kind: EV_KEY, mods: 1, a: 102, b: 0, t_ns: 1 }, m, grid, 0.0, 0.0, ctx_mac, &.{}, *tracker)?;
    assertTrue(ev_cmd_f != null && ev_cmd_f.?.tag == PaneInputTag.OpenFind, "Cmd+F -> OpenFind");

    let ev_scr = translateHostEvent(alloc, HostEvent{ kind: EV_SCROLL, mods: WHEEL_PRECISE, a: 0, b: 576, t_ns: 2 }, m, grid, 20.0, 20.0, ctx_mac, &.{}, *tracker)?;
    assertTrue(ev_scr != null && ev_scr.?.tag == PaneInputTag.Scroll && ev_scr.?.delta_lines == 2, "precise scroll 2 lines");

    // Kitty Keyboard Protocol (CSI u)
    let out = OwnedBytes.init(alloc);
    const kitty_cfg = KeyEncodeConfig{
        kitty_flags: KittyFlags.fromBits(KITTY_DISAMBIGUATE | KITTY_REPORT_EVENTS | KITTY_REPORT_TEXT),
    };
    encodeKeyEvent(KeyEvent.init(TermKey.charKey(99), KeyMods{ ctrl: true }, KeyAction.Press, "c"), kitty_cfg, *out)?;
    assertEqlStr(out.asSlice(), "\x1b[99;5;99u", "Kitty CSI u Ctrl+c");

    out.clearRetainingCapacity();
    encodeKeyEvent(KeyEvent.init(TermKey.charKey(99), KeyMods{ ctrl: true }, KeyAction.Release, &.{}), kitty_cfg, *out)?;
    assertEqlStr(out.asSlice(), "\x1b[99;5:3u", "Kitty CSI u release");

    // Application cursor keys (DECCKM) vs Normal
    out.clearRetainingCapacity();
    encodeKeyEvent(KeyEvent.init(TermKey.named(KeyKind.Up), KeyMods.none(), KeyAction.Press, &.{}), KeyEncodeConfig{ app_cursor: true }, *out)?;
    assertEqlStr(out.asSlice(), "\x1bOA", "DECCKM Up -> SS3 A");

    // SGR 1006 mouse encoding
    out.clearRetainingCapacity();
    assertTrue(encodeMouseEvent(MouseEvent{
        kind: MouseEventKind.Press, button: MouseButton.Left, col: 9, row: 4, mods: KeyMods{ shift: true },
    }, MouseTrackingMode.Normal, MouseEncoding.Sgr, *out)?, "SGR mouse press");
    assertEqlStr(out.asSlice(), "\x1b[<4;10;5M", "SGR 1006 press bytes");

    out.clearRetainingCapacity();
    assertTrue(encodeMouseEvent(MouseEvent{
        kind: MouseEventKind.Release, button: MouseButton.Left, col: 9, row: 4,
    }, MouseTrackingMode.Normal, MouseEncoding.Sgr, *out)?, "SGR mouse release");
    assertEqlStr(out.asSlice(), "\x1b[<0;10;5m", "SGR 1006 release bytes");

    // Bracketed paste neutralizing embedded \x1b[201~
    out.clearRetainingCapacity();
    encodeBracketedPaste("hi\x1b[201~evil", true, *out)?;
    assertEqlStr(out.asSlice(), "\x1b[200~hievil\x1b[201~", "bracketed paste strips nested end");

    // Focus, color scheme, in-band resize
    out.clearRetainingCapacity();
    encodeFocusEvent(true, *out)?;
    encodeColorSchemeReport(true, *out)?;
    encodeInBandResize(GridSize.init(24, 80), PixelSize.init(640, 432), *out)?;
    assertEqlStr(out.asSlice(), "\x1b[I\x1b[?997;1n\x1b[48;24;80;432;640t", "focus+scheme+CSI48");
}

fn testTransport(alloc: std.mem.Allocator)! {
    // TxQueue bounded compaction
    let q = TxQueue.withCap(alloc, 16);
    assertTrue(q.enqueue("0123456789")?, "enqueue 10");
    assertTrue(!q.enqueue("abcdefg")?, "overflow rejected");
    q.consume(6);
    assertTrue(q.enqueue("abcdef")?, "compact + enqueue 6");
    assertEqlStr(q.pendingView(), "6789abcdef", "compacted FIFO view");

    // URL mapping & auth validation
    assertTrue(wsFramingForUrl("wss://h/api/experimental/persistent-pty/p1/connect?cursor=5") == WsFraming.PersistentPty, "persistent framing");
    let upd = ptyUpdateUrlFromWs(alloc, "wss://example.com:8443/api/pty/p1/connect?cursor=12&token=x&dir=foo")?;
    assertTrue(upd != null, "pty update url parsed");
    assertEqlStr(upd.?.asSlice(), "https://example.com:8443/api/pty/p1?dir=foo", "stripped connect params");
    let rjson = encodePtyResizeJson(alloc, GridSize.init(30, 120))?;
    assertEqlStr(rjson.asSlice(), "{\"size\":{\"rows\":30,\"cols\":120}}", "resize JSON");

    validateAuthHeader("Bearer tok123") catch @panic("valid auth failed");
    let bad_ok = true;
    validateAuthHeader("Bearer bad\r\nX") catch { bad_ok = false; };
    assertTrue(!bad_ok, "CRLF auth header rejected");

    // WebSocket message framing decode
    let legacy_meta = decodeWsMessageFramed(alloc, WsFraming.LegacyPty, WsFrameKind.Binary, "\x00{\"cursor\":42}")?;
    assertTrue(legacy_meta.kind == WsIncomingKind.Cursor && legacy_meta.cursor == 42, "legacy cursor 42");
    let persist_meta = decodeWsMessageFramed(alloc, WsFraming.PersistentPty, WsFrameKind.Text, "{\"type\":\"replay_complete\",\"endOffset\":99}")?;
    assertTrue(persist_meta.kind == WsIncomingKind.Cursor && persist_meta.cursor == 99, "persistent endOffset 99");

    // LoopbackTransport backpressure + echo + resize + EOF
    let lb = LoopbackTransport.init(alloc, GridSize.init(24, 80));
    lb.setEcho(true);
    lb.setMaxFlushBytes(4);
    const wrote = lb.send("hello world") catch @panic("lb send");
    assertTrue(wrote == 4 && lb.hasPendingTx(), "backpressure partial flush");
    while (lb.hasPendingTx()) { * = lb.flushTx() catch @panic("lb flush"); }
    let read_buf = OwnedBytes.init(alloc);
    const pr = lb.pollRead(*read_buf) catch @panic("lb pollRead");
    assertTrue(pr.kind == PollReadKind.Ready && pr.bytes == 11, "loopback echoed 11 bytes");
    assertEqlStr(read_buf.asSlice(), "hello world", "echo content");
    lb.resize(GridSize.init(40, 100), PixelSize.init(800, 720)) catch @panic("lb resize");
    assertTrue(lb.resizeCount() == 1, "resize logged");
    lb.setEof();
    const pr_eof = lb.pollRead(*read_buf) catch @panic("lb eof");
    assertTrue(pr_eof.kind == PollReadKind.Eof, "loopback EOF");

    // CaphostdRelayTransport streaming binary framing
    let relay = CaphostdRelayTransport.init(alloc, "sess-1", WsFraming.PersistentPty)?;
    * = relay.sendInput("ls\n") catch @panic("relay sendInput");
    relay.sendResize(GridSize.init(30, 100)) catch @panic("relay sendResize");
    let wire_out = OwnedBytes.init(alloc);
    const wn = relay.drainWireTx(4096, *wire_out)?;
    assertTrue(wn > 20, "relay framed wire_tx");

    let wire_in = OwnedBytes.init(alloc);
    encodeRelayFrame(RelayFrameKind.Stdout, 1, "from-caphostd", *wire_in) catch @panic("enc stdout");
    encodeRelayFrame(RelayFrameKind.Cursor, 0, "{\"cursor\":777}", *wire_in) catch @panic("enc cursor");
    encodeRelayFrame(RelayFrameKind.Heartbeat, 0, &.{}, *wire_in) catch @panic("enc hb");
    // Feed split into 2 arbitrary chunks to verify streaming reassembly
    const half = wire_in.length() / 2;
    const f1 = relay.feedWireBytes(wire_in.asSlice()[0..half]) catch @panic("feed 1");
    const f2 = relay.feedWireBytes(wire_in.asSlice()[half..]) catch @panic("feed 2");
    assertTrue(f1 + f2 == 3, "decoded 3 relay frames");
    assertTrue(relay.lastCursor().? == 777 && relay.heartbeats_seen == 1, "relay cursor & heartbeat");
    let relay_out = OwnedBytes.init(alloc);
    const rpr = relay.pollRead(*relay_out) catch @panic("relay poll");
    assertTrue(rpr.kind == PollReadKind.Ready, "relay stdout ready");
    assertEqlStr(relay_out.asSlice(), "from-caphostd", "relay stdout bytes");

    let demo = buildDemoSample(alloc)?;
    assertTrue(demo.length() > 1000, "demo sample populated");
}

fn testSessionCoreA(alloc: std.mem.Allocator)! {
    let pane = PaneState.withScrollback(alloc, 6, 12, ThemeKind.Dark, 200, HostPlatform.Other)?;
    let acts = PaneActionList.init(alloc);

    // 1. ANSI/SGR + Title + CWD + OSC-133 + OSC-52 + DSR + Wide CJK + Combining mark
    const stream = "\x1b]2;TermTitle\x07\x1b]7;file://host/work\x07\x1b]133;A\x07"
        ++ "\x1b[1;3;4:3;38;2;255;128;64mHello\x1b[0m 中文 e\xCC\x81\r\n"
        ++ "\x1b]133;D;0\x07\x1b]52;c;Y2xpcA==\x07\x1b[6n";
    pane.feed(stream, 1_000, *acts)?;
    assertEqlStr(pane.publishedTitle(), "TermTitle", "OSC 2 title");
    assertEqlStr(pane.publishedCwd(), "/work", "OSC 7 cwd");

    // Verify SGR attrs, truecolor, CJK 2-cell width, combining grapheme, OSC 52 & DSR reply
    const row0 = pane.snap.rowCells(0);
    assertTrue(row0[0].codepoint == 72 && (row0[0].attrs & ATTR_BOLD) != 0 && (row0[0].attrs & ATTR_ITALIC) != 0 && (row0[0].attrs & ATTR_UNDERCURL) != 0, "SGR bold+italic+undercurl");
    assertTrue(row0[0].underline_style == UnderlineStyle.Curly, "curly underline");
    assertTrue(row0[0].fg.eql(PackedColor.rgb(255, 128, 64)), "SGR truecolor fg");
    // "Hello " -> cols 0..5, '中' at col 6 (width 2), cont at 7, '文' at 8 (width 2), cont at 9, ' ' at 10, 'e'+combining at 11
    assertTrue(row0[6].codepoint == 0x4E2D && row0[6].width == 2 && row0[7].isWideCont(), "CJK wide char 2 cells");
    assertTrue(row0[11].codepoint == 101 && row0[11].grapheme_id != 0, "combining mark in GraphemePool");

    let saw_clip = false;
    let saw_dsr = false;
    const asl = acts.asSlice();
    let ai: usize = 0;
    while (ai < asl.len) : (ai += 1) {
        if (asl[ai].kind == PaneActionKind.CopyText && std.mem.eql(u8, asl[ai].payload(), "clip")) saw_clip = true;
        if (asl[ai].kind == PaneActionKind.SendBytes && std.mem.eql(u8, asl[ai].payload(), "\x1b[2;1R")) saw_dsr = true;
    }
    assertTrue(saw_clip, "OSC 52 base64 clipboard decoded");
    assertTrue(saw_dsr, "DSR 6n cursor report reply");

    // 2. Alternate screen (?1049h / ?1049l) preserves primary buffer
    acts.clear();
    pane.feed("\x1b[?1049hALT_VIEW", 2_000, *acts)?;
    assertTrue(pane.term.isAltScreen(), "entered alt screen");
    assertTrue(pane.snap.rowCells(0)[0].codepoint == 65, "alt screen shows A");
    pane.feed("\x1b[?1049l", 3_000, *acts)?;
    assertTrue(!pane.term.isAltScreen(), "left alt screen");
    assertTrue(pane.snap.rowCells(0)[0].codepoint == 72, "primary screen restored H");

    // 3. DEC 2026 synchronized output hold + 1s safety release
    pane.feed("\x1b[?2026hHELD_TEXT", 10_000, *acts)?;
    assertTrue(pane.hasPendingSnapshot(), "DEC 2026 holds snapshot");
    pane.tick(10_000 + SYNC_HOLD_MAX_NS + 1, *acts)?;
    assertTrue(!pane.hasPendingSnapshot(), "DEC 2026 1s safety timeout releases hold");
}

fn testSessionCoreB(alloc: std.mem.Allocator)! {
    let acts = PaneActionList.init(alloc);
    // 4. Scrollback + Soft-wrap reflow on resize
    let p2 = PaneState.withScrollback(alloc, 4, 10, ThemeKind.Dark, 100, HostPlatform.Other)?;
    p2.feed("ABCDEFGHIJKLMNOP\r\nLINE2\r\nLINE3\r\nLINE4\r\nLINE5", 5_000, *acts)?;
    assertTrue(p2.scrollbackStats().total_rows >= 2, "scrollback accumulated");
    // Resize wider (cols 10 -> 20): wrapped "ABCDEFGHIJKLMNOP" reflows back onto 1 row!
    p2.term.resize(GridSize.init(4, 20))?;
    p2.refreshSnapshot()?;
    let all_sel = Selection.init(AbsPoint.init(0, 0), AbsPoint.init(0, 19), SelectionKind.Line);
    let reflowed = extractSelectionText(alloc, *p2.term, all_sel)?;
    assertEqlStr(reflowed.asSlice(), "ABCDEFGHIJKLMNOP", "soft-wrap reflowed to 1 line");

    // 5. Selection (Char / Block), HTML copy & scrollback search
    p2.selection = Selection.init(AbsPoint.init(0, 2), AbsPoint.init(0, 5), SelectionKind.Char);
    let sel_t = p2.selectedText(alloc)?;
    assertTrue(sel_t != null, "selectedText present");
    assertEqlStr(sel_t.?.asSlice(), "CDEF", "selectedText CDEF");
    let sel_h = p2.selectedHtml(alloc)?;
    assertTrue(sel_h != null, "selectedHtml present");
    assertTrue(std.mem.startsWith(u8, sel_h.?.asSlice(), "<pre "), "HTML starts with <pre");
    assertTrue(std.mem.indexOf(u8, sel_h.?.asSlice(), "CDEF") != null, "HTML contains CDEF");

    p2.setFindQuery("line")?;
    assertTrue(p2.find_bar.matches.length() == 4, "case-insensitive find 4 LINE matches");
    p2.toggleFindCase()?;
    assertTrue(p2.find_bar.matches.length() == 0, "case-sensitive find 0 lowercase matches");

    // 6. SafePaste confirmation workflow
    acts.clear();
    let paste_in = PaneInput.paste(alloc, "cmd1\ncmd2")?;
    p2.handleInput(paste_in, 20_000, *acts)?;
    assertTrue(p2.overlay_kind == OverlayKind.SafePaste, "multiline paste opens SafePaste");
    assertTrue(acts.isEmpty(), "SafePaste holds bytes until confirmed");
    p2.confirmPaste(*acts)?;
    assertTrue(p2.overlay_kind == OverlayKind.None && acts.length() == 1, "confirmPaste emits SendBytes");
}

fn testSessionCoreC(alloc: std.mem.Allocator)! {
    let acts = PaneActionList.init(alloc);
    // 7. OSC-8 hyperlink hover + Ctrl+Click OpenLink & OSC-133 JumpPrompt
    let p3 = PaneState.withScrollback(alloc, 4, 40, ThemeKind.Dark, 50, HostPlatform.Other)?;
    p3.feed("\x1b]133;A\x07$ first\r\n\x1b]8;id=l1;https://opencode.ai\x1b\\OpenCode\x1b]8;;\x1b\\\r\n\x1b]133;D;0\x07\x1b]133;A\x07$ second\r\nout1\r\nout2\r\nout3\r\nout4", 30_000, *acts)?;
    assertTrue(p3.term.history.count() == 2, "2 OSC-133 prompts recorded");
    p3.handleInput(PaneInput.jumpPrompt(alloc, -1), 31_000, *acts)?;
    // Verify OSC-8 link open via Ctrl+Click on visible row containing OpenCode
    p3.scrollToAbsRow(1)?;
    acts.clear();
    let click_in = PaneInput{
        tag: PaneInputTag.PointerDown,
        button: MouseButton.Left,
        col: 2,
        row: 0,
        mods: KeyMods{ ctrl: true },
        text: OwnedBytes.init(alloc),
    };
    p3.handleInput(click_in, 32_000, *acts)?;
    assertTrue(acts.length() == 1 && acts.asSlice()[0].kind == PaneActionKind.OpenLink, "Ctrl+Click opens OSC-8 link");
    assertEqlStr(acts.asSlice()[0].payload(), "https://opencode.ai", "OSC-8 OpenLink URI");
}

fn testWorkspaces(alloc: std.mem.Allocator)! {
    // 1. Multi-pane binary SplitTree + layout + geometric focusDirection + zoom + closePane
    let tree = SplitTree.init(alloc, 1)?;
    assertTrue(tree.split(1, 2, SplitAxis.Horizontal, 0.5)?, "split 1 -> 1|2");
    assertTrue(tree.split(2, 3, SplitAxis.Vertical, 0.5)?, "split 2 -> 2/3");
    assertTrue(tree.paneCount() == 3, "3 panes");
    assertTrue(tree.focusedPane() == 3, "new pane focused");

    let rects = ManagedVec<PaneRect>.init(alloc);
    tree.layout(0.0, 0.0, 1000.0, 600.0, 4.0, *rects)?;
    assertTrue(rects.length() == 3, "3 visible rects");

    const up_id = tree.focusDirection(alloc, SplitDirection.Up, 0.0, 0.0, 1000.0, 600.0, 4.0)?;
    assertTrue(up_id.? == 2, "focusDirection Up from 3 -> 2");
    const left_id = tree.focusDirection(alloc, SplitDirection.Left, 0.0, 0.0, 1000.0, 600.0, 4.0)?;
    assertTrue(left_id.? == 1, "focusDirection Left from 2 -> 1");

    // Zoom pane 1 -> single full-size rect
    assertTrue(tree.toggleZoom() && tree.isZoomed() && tree.zoomedPane().? == 1, "zoom pane 1");
    tree.layout(0.0, 0.0, 1000.0, 600.0, 4.0, *rects)?;
    assertTrue(rects.length() == 1 && rects.asSlice()[0].pane_id == 1 && rects.asSlice()[0].w == 1000.0, "zoomed full rect");
    assertTrue(!tree.toggleZoom() && !tree.isZoomed(), "unzoom");

    assertTrue(tree.closePane(2) && tree.paneCount() == 2, "close pane 2");
    assertTrue(tree.closePane(3) && tree.paneCount() == 1, "close pane 3");
    assertTrue(!tree.closePane(1), "cannot close last pane");

    // 2. WorkspaceManager LRU detach & transparent reattach
    let wm = WorkspaceManager.withConfig(alloc, WorkspaceConfig{
        max_warm_background: 1,
        detach_after_ns: 1000,
        max_persist_rows: 500,
        persist_debounce_ns: 500,
    });
    let p_a = PaneState.init(alloc, 10, 40, ThemeKind.Dark)?;
    let p_b = PaneState.init(alloc, 10, 40, ThemeKind.Dark)?;
    let p_c = PaneState.init(alloc, 10, 40, ThemeKind.Light)?;
    let scratch = PaneActionList.init(alloc);
    p_a.feed("\x1b]2;TabA\x07\x1b[?2004hHELLO_TAB_A", 10, *scratch)?;
    assertTrue(wm.open("tab-a", move p_a, 100)?, "open tab-a");
    assertTrue(wm.open("tab-b", move p_b, 200)?, "open tab-b");
    assertTrue(wm.open("tab-c", move p_c, 300)?, "open tab-c");
    assertTrue(wm.focus("tab-b", 350)?, "focus tab-b (leaves tab-a at 350)");
    assertTrue(wm.focus("tab-c", 400)?, "focus tab-c (leaves tab-b at 400)");
    wm.setCursor("tab-a", 1234);
    wm.markDirtyForPersist("tab-a", 400);

    // Tick after detach_after_ns: tab-a is oldest background beyond max_warm_background=1 -> detached!
    let tab_acts = TabActionList.init(alloc);
    const rep = wm.tick(2000, *tab_acts)?;
    assertTrue(rep.detached_count == 1, "1 LRU background tab detached");
    assertTrue(!wm.isLive("tab-a") && wm.isLive("tab-b") && wm.isLive("tab-c"), "tab-a detached, b & c live");
    assertTrue(rep.persist_ready_count == 1, "tab-a persist ready");

    // Re-focus tab-a -> transparently reattaches restoring VT text, title, and ?2004 mode!
    assertTrue(wm.focus("tab-a", 3000)?, "focus reattaches tab-a");
    assertTrue(wm.isLive("tab-a"), "tab-a live again");
    const restored = wm.paneAtMut("tab-a").?;
    assertEqlStr(restored.publishedTitle(), "TabA", "reattached title preserved");
    assertTrue(restored.term.modes.bracketed_paste, "reattached ?2004 mode preserved");
    let rsel = Selection.init(AbsPoint.init(0, 0), AbsPoint.init(0, 10), SelectionKind.Char);
    let rtxt = extractSelectionText(alloc, *restored.term, rsel)?;
    assertEqlStr(rtxt.asSlice(), "HELLO_TAB_A", "reattached VT content preserved");
    assertTrue(wm.cursor("tab-a").? == 1234, "cursor preserved");
    assertTrue(wm.close("tab-b") && wm.tabCount() == 2, "close tab-b");
}

pub fn main()! {
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testTheme(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testTheme");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testShellHooks(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testShellHooks");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testLinks(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testLinks");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testInput(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testInput");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testTransport(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testTransport");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testSessionCoreA(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testSessionCoreA");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testSessionCoreB(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testSessionCoreB");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testSessionCoreC(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testSessionCoreC");
    }
    {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        testWorkspaces(gpa.allocator())?;
        assertTrue(gpa.deinit() == .ok, "leak in testWorkspaces");
    }
    std.debug.print("ALL_TERMINAL_CORE_TESTS_PASSED (0 leaks)\n", .{});
}
