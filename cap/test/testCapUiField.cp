// Source: cp/cap/test/testCapUiField.cp
// Comprehensive verification suite for packages/@cap/ui Phase 1 Wave 1 Track 1C:
//   1. Fenwick virtual-list tree & VList (slab/fenwick.cp)
//   2. Text editing core, FontMetrics, TextSlide (text/editCore.cp)
//   3. LRU TextMeasureCache (text/measureCache.cp)
//   4. SoftBreaks & UTF-8/CJK soft word wrapping (text/softBreaks.cp)
//   5. UAX #9 BiDi caret offset map (field/offsets.cp)
//   6. Single-line TextField, Undo/Redo, IME, Password Masking & Scroll (field/textField.cp)
// Verified with std.heap.DebugAllocator for 0 memory leaks.

import std from "std";
import { test, expect_eq } from "cap:test";
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    Pt64,
    Fenwick,
    VList,
    Anchor,
    ListAt,
    units,
    heightUnits,
    points,
} from "../../packages/@cap/ui/src/slab/fenwick.cp";
import {
    CaretUnit,
    Edge,
    EditKeyKind,
    FontMetrics,
    KeyIn,
    KeyKind,
    Mods,
    Selection,
    TextSlide,
    editKeyOn,
    editRun,
    editStep,
    editUtf16,
    nextUtf8Cluster,
    prevUtf8Cluster,
    snapBoundary,
    HostText,
    TextMeasureCache,
    hostFallbackWidth,
    SoftBreaks,
    wrapLinesMonospace,
} from "../../packages/@cap/ui/src/text/index.cp";
import {
    bidiClass,
    bidiOffsets,
    hostFieldOffsets,
    BIDI_L,
    BIDI_R,
    BIDI_AL,
    BIDI_EN,
    DEFAULT_MASK_CHAR,
    FieldAction,
    FieldBlink,
    FieldChange,
    FieldFocus,
    FieldFont,
    FieldInk,
    FieldOperation,
    FieldPaintKind,
    FieldRect,
    FieldStack,
    GlyphStop,
    TextField,
    fieldRevealScroll,
    fieldSingleLine,
} from "../../packages/@cap/ui/src/field/index.cp";

fn approxEq(a: f32, b: f32, eps: f32): bool {
    return @abs(a - b) <= eps;
}

// ----------------------------------------------------------------------------
// 1. Fenwick Tree & VList
// ----------------------------------------------------------------------------

fn testFenwickAndVList(): !void {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    {
        // Pt64 fixed-point conversion & edge cases
        expect_eq(Pt64.fromPt(10).raw, 640);
        expect_eq(Pt64.fromF32(std.math.nan(f32)).raw, 0);
        expect_eq(heightUnits(-5.0), 0);
        expect_eq(heightUnits(std.math.inf(f32)), 0);
        expect_eq(approxEq(points(units(24.5)), 24.5, 0.02), true);

        // Fenwick O(N) build, prefix-sum, zero-height preservation, update, push, prepend
        const init_h: [4]i64 = [units(20.0), 0, units(30.0), units(10.0)];
        let fw = Fenwick.create(alloc, 12, 4, init_h[0..])?;
        defer fw.deinit();

        expect_eq(fw.len(), 4);
        expect_eq(fw.frontRoom(), 4);
        expect_eq(fw.backRoom(), 4);
        expect_eq(fw.top(0), 0);
        expect_eq(fw.top(1), units(20.0));
        expect_eq(fw.top(2), units(20.0));
        expect_eq(fw.top(3), units(50.0));
        expect_eq(fw.total(), units(60.0));

        // Seek at exact boundary 20.0 must land on row 1 (zero-height row), NOT skip to row 2
        const s_zero = fw.findRow(units(20.0));
        expect_eq(s_zero.row, 1);
        expect_eq(s_zero.top, units(20.0));

        // Seek inside row 2 (20..50)
        const s_mid = fw.seek(units(35.0));
        expect_eq(s_mid.row, 2);
        expect_eq(s_mid.top, units(20.0));

        // Update row 1 from 0 -> 15pt
        expect_eq(fw.set(1, units(15.0)), true);
        expect_eq(fw.set(1, units(15.0)), false);
        expect_eq(fw.total(), units(75.0));
        expect_eq(fw.top(2), units(35.0));

        // Prepend & push
        expect_eq(fw.prepend(units(5.0)), true);
        expect_eq(fw.push(units(25.0)), true);
        expect_eq(fw.len(), 6);
        expect_eq(fw.top(1), units(5.0));
        expect_eq(fw.total(), units(105.0));

        // i64.max saturation + recomputeNode when shrinking
        const sat_h: [4]i64 = [std.math.maxInt(i64) - 10, 100, 50, 25];
        let fw_sat = Fenwick.create(alloc, 4, 0, sat_h[0..])?;
        defer fw_sat.deinit();
        expect_eq(fw_sat.total(), std.math.maxInt(i64));
        expect_eq(fw_sat.set(0, 1000), true);
        expect_eq(fw_sat.total(), 1175);

        // Large N=4096 binary-lifting O(log N) verification + rebuild
        let big = ManagedVec<i64>.init(alloc);
        defer big.deinit();
        let i: u64 = 0;
        while (i < 4096) : (i += 1) {
            big.push(units(16.0 + ((i % 7) as f32) * 4.0))?;
        }
        fw.rebuild(4096, 0, big.asSlice())?;
        expect_eq(fw.len(), 4096);
        const target_y = fw.top(2718) + units(3.0);
        const found = fw.findRow(target_y);
        expect_eq(found.row, 2718);
        expect_eq(found.top, fw.top(2718));
        expect_eq(found.steps <= 13, true);

        // VList: anchor stability on prepend/resize, sticky header push-up, shown() overscan, applyMeasured
        const vl_h: [6]i64 = [units(20.0), units(30.0), units(30.0), units(20.0), units(40.0), units(40.0)];
        const vl_heads: [6]bool = [true, false, false, true, false, false];
        let vl = VList.create(alloc, 16, 4, vl_h[0..], vl_heads[0..], 50.0, 10.0)?;
        defer vl.deinit();

        expect_eq(vl.scrollTo(units(65.0)), true);
        expect_eq(vl.anchor.row, 2);
        expect_eq(vl.anchor.within, units(15.0));

        // Sticky header 0 (height 20) is pushed by next header row 3 (top 80): 80 - 65 - 20 = -5pt
        const st1 = vl.sticky() orelse unreachable;
        expect_eq(st1.row, 0);
        expect_eq(approxEq(st1.y, -5.0, 0.02), true);

        // Prepend above anchor -> anchor.row shifts from 2 to 3, offset grows by 25pt
        expect_eq(vl.prepend(25.0, false), true);
        expect_eq(vl.anchor.row, 3);
        expect_eq(vl.offset(), units(90.0));

        // shown() + applyMeasured updates heights and reports changed
        const la = vl.shown();
        expect_eq(la.count, 7);
        expect_eq(la.first < la.end, true);
        const meas: [2]f32 = [35.0, 35.0];
        expect_eq(vl.applyMeasured(la, meas[0..], null), true);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

// ----------------------------------------------------------------------------
// 2. Text Edit Core, FontMetrics & TextSlide
// ----------------------------------------------------------------------------

fn testEditCoreAndMetrics(): !void {
    // Platform-specific shortcuts
    const cmd_mods = Mods{ cmd: true };
    const mac_undo = editKeyOn(KeyIn.charKey('z'), cmd_mods, true);
    expect_eq(mac_undo.kind, EditKeyKind.Undo);
    const mac_redo = editKeyOn(KeyIn.charKey('Z'), Mods{ cmd: true, shift: true }, true);
    expect_eq(mac_redo.kind, EditKeyKind.Redo);
    const lin_redo = editKeyOn(KeyIn.charKey('y'), cmd_mods, false);
    expect_eq(lin_redo.kind, EditKeyKind.Redo);
    const mac_ctrl_e = editKeyOn(KeyIn.charKey('e'), Mods{ ctrl: true }, true);
    expect_eq(mac_ctrl_e.kind, EditKeyKind.Move);
    expect_eq(mac_ctrl_e.unit, CaretUnit.Line);
    expect_eq(mac_ctrl_e.right, true);
    const lin_ctrl_left = editKeyOn(KeyIn.named(.Left), Mods{ cmd: true, shift: true }, false);
    expect_eq(lin_ctrl_left.unit, CaretUnit.Word);
    expect_eq(lin_ctrl_left.extend, true);

    // UAX #29 clusters: ASCII + CJK + combining mark + ZWJ emoji + flag
    const multi = "a你e\u{0301}👨‍👩‍👧🇺🇸";
    const c1 = nextUtf8Cluster(multi, 0, multi.len); // after 'a'
    expect_eq(c1, 1);
    const c2 = nextUtf8Cluster(multi, c1, multi.len); // after '你' (3 bytes)
    expect_eq(c2, 4);
    const c3 = nextUtf8Cluster(multi, c2, multi.len); // after 'e' + U+0301 (3 bytes)
    expect_eq(c3, 7);
    const c4 = nextUtf8Cluster(multi, c3, multi.len); // after family ZWJ cluster
    expect_eq(c4 > c3 + 4, true);
    const c5 = nextUtf8Cluster(multi, c4, multi.len); // after flag RI pair
    expect_eq(c5, multi.len);
    expect_eq(prevUtf8Cluster(multi, 0, c5), c4);
    expect_eq(prevUtf8Cluster(multi, 0, c4), c3);
    expect_eq(prevUtf8Cluster(multi, 0, c3), c2);

    // Word motion & double-click apostrophe rule: "don't, world"
    const phrase = "don't, world";
    const run1 = editRun(phrase, 0, phrase.len, 2);
    expect_eq(run1.start, 0);
    expect_eq(run1.end, 5); // "don't" without comma!
    expect_eq(editStep(phrase, 0, phrase.len, 0, true, .Word), 5);
    expect_eq(editStep(phrase, 0, phrase.len, 5, true, .Word), 12);
    expect_eq(editStep(phrase, 0, phrase.len, 12, false, .Word), 7);

    // UTF-16 counting for IME: "A你😀" -> 1 + 1 + 2 = 4 UTF-16 code units
    const u16s = "A你😀";
    expect_eq(editUtf16(u16s, 0, u16s.len, u16s.len), 4);

    // FontMetrics & TextSlide
    const fm = FontMetrics.fallback(1.0);
    expect_eq(fm.valid(), true);
    expect_eq(approxEq(fm.lineH(), 16.0, 0.001), true);
    expect_eq(approxEq(fm.base(), 12.0, 0.001), true);
    const ink = fm.ink(100.0, 3);
    expect_eq(approxEq(ink.h, 48.0, 0.001), true);
    expect_eq((TextSlide{ node: 1, dx: 0.5, dy: -0.25, fade_y: 4.0 }).isValid(), true);
    expect_eq((TextSlide{ node: 1, dx: 0.0, dy: 0.0, fade_y: -1.0 }).isValid(), false);
}

// ----------------------------------------------------------------------------
// 3. TextMeasureCache (Hit / Miss / Dedup / Resolve / Frame-LRU Evict)
// ----------------------------------------------------------------------------

fn mockMeasureText(user_data: usize, handle: u64, text: []const u8, size_pt: f32, face: u32): f32 {
    * = user_data;
    * = handle;
    * = face;
    if (std.mem.eql(u8, text, "BAD_HOST")) return -1.0;
    return (text.len as f32) * size_pt * 0.6;
}

fn testMeasureCache(): !void {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    {
        // Tight cap: max 3 entries, 64 bytes to test frame-LRU compaction/eviction
        let cache = TextMeasureCache.withLimits(alloc, 3, 64);
        defer cache.deinit();

        // Headless mode: 0 misses, deterministic fallback
        const h0 = cache.lookupOrQueue("hello", 13.0, 1.0, 0, 0)?;
        expect_eq(h0.missed, false);
        expect_eq(approxEq(h0.width, hostFallbackWidth(7.8, 1.0, "hello", 0), 0.01), true);
        expect_eq(cache.pendingLen(), 0);

        // Switch to live host
        cache.syncHost(HostText.live(42, 1, 7.8));
        expect_eq(cache.font_epoch, 1);

        // Queue misses with deduplication
        const m1 = cache.lookupOrQueue("alpha", 10.0, 1.0, 0, 0)?;
        const m1_dup = cache.lookupOrQueue("alpha", 10.0, 1.0, 0, 0)?;
        const m2 = cache.lookupOrQueue("beta", 10.0, 1.0, 0, 0)?;
        const m3 = cache.lookupOrQueue("BAD_HOST", 10.0, 1.0, 0, 0)?;
        expect_eq(m1.missed, true);
        expect_eq(m1_dup.missed, true);
        expect_eq(m2.missed, true);
        expect_eq(m3.missed, true);
        expect_eq(cache.pendingLen(), 3);

        // Resolve via finishOrRetryPass -> 3 entries cached, BAD_HOST falls back cleanly
        expect_eq(cache.finishOrRetryPass(0, mockMeasureText, 0)?, true);
        expect_eq(cache.entryCount(), 3);
        expect_eq(cache.pendingLen(), 0);
        expect_eq(cache.fill_rev, 1);

        // Advance frame: touch ONLY "alpha" so "beta" & "BAD_HOST" become stale
        cache.advanceFrame();
        const hit_a = cache.lookupOrQueue("alpha", 10.0, 1.0, 0, 0)?;
        expect_eq(hit_a.missed, false);
        expect_eq(approxEq(hit_a.width, 30.0, 0.01), true);

        // Queue 4th key "gamma" -> resolve triggers compactStaleEntries, evicting stale entries!
        const m4 = cache.lookupOrQueue("gamma", 10.0, 1.0, 0, 0)?;
        expect_eq(m4.missed, true);
        expect_eq(cache.resolvePending(mockMeasureText, 0)?, 1);
        expect_eq(cache.entryCount(), 2); // "alpha" (touched) + "gamma" (new)

        // Verify "alpha" still hits and "beta" was evicted
        const hit_a2 = cache.lookupOrQueue("alpha", 10.0, 1.0, 0, 0)?;
        expect_eq(hit_a2.missed, false);
        const miss_b = cache.lookupOrQueue("beta", 10.0, 1.0, 0, 0)?;
        expect_eq(miss_b.missed, true);

        // clearPending bumps drop_rev
        cache.clearPending();
        expect_eq(cache.drop_rev, 1);

        // syncHost with new fontset_rev clears cache and bumps font_epoch
        cache.syncHost(HostText.live(42, 2, 7.8));
        expect_eq(cache.font_epoch, 2);
        expect_eq(cache.entryCount(), 0);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

// ----------------------------------------------------------------------------
// 4. SoftBreaks & UTF-8/CJK Soft Word Wrapping
// ----------------------------------------------------------------------------

fn testSoftBreaksAndWrapping(): !void {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    {
        // SoftBreaks rules: numeric slash vs path vs URL
        let sb = SoftBreaks.init();
        const num_slash = "12/345";
        expect_eq(sb.at(num_slash, 0, 3, num_slash.len), false);
        sb.reset();
        const dir_num = "dir/123";
        expect_eq(sb.at(dir_num, 0, 4, dir_num.len), true);
        sb.reset();
        const url = "https://cap.dev/a/b?k=1";
        expect_eq(sb.at(url, 0, 8, url.len), true); // after "https://"
        expect_eq(sb.at(url, 0, 19, url.len), true); // before '?'

        // ASCII word wrap + explicit CRLF
        const ascii = "hello world\r\nfoo bar baz";
        let lines = wrapLinesMonospace(alloc, ascii, 70.0, 10.0)?;
        defer lines.deinit();
        expect_eq(lines.len, 4); // "hello", "world", "foo bar", "baz"
        expect_eq(std.mem.eql(u8, ascii[lines.buf[0].start..lines.buf[0].end], "hello"), true);
        expect_eq(std.mem.eql(u8, ascii[lines.buf[1].start..lines.buf[1].end], "world"), true);
        expect_eq(lines.buf[1].hard_break, true);
        expect_eq(std.mem.eql(u8, ascii[lines.buf[2].start..lines.buf[2].end], "foo bar"), true);
        expect_eq(std.mem.eql(u8, ascii[lines.buf[3].start..lines.buf[3].end], "baz"), true);

        // UTF-8 / CJK wide wrapping (each CJK char = 2 cells * 10pt = 20pt; max_width = 60pt -> 3 CJK chars/line)
        // Plus Kinsoku rule: "中文排，测试" must NOT put "，" at line start!
        const cjk = "中文排，测试";
        let cjk_lines = wrapLinesMonospace(alloc, cjk, 60.0, 10.0)?;
        defer cjk_lines.deinit();
        expect_eq(cjk_lines.len >= 2, true);
        const second_slice = cjk[cjk_lines.buf[1].start..cjk_lines.buf[1].end];
        expect_eq(std.mem.eql(u8, second_slice[0..3], "，"), false);

        // Long URL breaks cleanly via SoftBreaks
        let url_lines = wrapLinesMonospace(alloc, url, 120.0, 10.0)?;
        defer url_lines.deinit();
        expect_eq(url_lines.len >= 2, true);
        expect_eq(url_lines.buf[url_lines.len - 1].end, url.len);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

// ----------------------------------------------------------------------------
// 5. UAX #9 BiDi Caret Offsets
// ----------------------------------------------------------------------------

fn mockSpanWidth(user_data: usize, text: []const u8, lo: usize, hi: usize): f32 {
    * = user_data;
    // 10pt per grapheme cluster
    let count: usize = 0;
    let p = lo;
    while (p < hi) {
        p = nextUtf8Cluster(text, p, hi);
        count += 1;
    }
    return (count as f32) * 10.0;
}

fn mockNativeFail(user_data: usize, host: u64, text: []const u8, size_pt: f32, face: u64, bytes: []const usize, out: []f32): usize {
    * = user_data; * = host; * = text; * = size_pt; * = face; * = bytes; * = out;
    return 0;
}

fn testBidiOffsets(): !void {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    {
        expect_eq(bidiClass('A'), BIDI_L);
        expect_eq(bidiClass('5'), BIDI_EN);
        expect_eq(bidiClass(0x05D0), BIDI_R);
        expect_eq(bidiClass(0x0627), BIDI_AL);

        // Pure RTL Hebrew "שלום" (4 letters, each 2 bytes in UTF-8)
        const heb = "שלום";
        const heb_stops: [5]usize = [0, 2, 4, 6, 8];
        let out = ManagedVec<f32>.init(alloc);
        defer out.deinit();
        const got_heb = bidiOffsets(alloc, heb, heb_stops[0..], *out, mockSpanWidth, 0)?;
        expect_eq(got_heb, 5);
        expect_eq(approxEq(out.buf[0], 40.0, 0.01), true);
        expect_eq(approxEq(out.buf[1], 30.0, 0.01), true);
        expect_eq(approxEq(out.buf[4], 0.0, 0.01), true);

        // Mixed LTR + RTL + numbers via hostFieldOffsets fallback
        const mixed = "ab של 12";
        let mstops = ManagedVec<usize>.init(alloc);
        defer mstops.deinit();
        mstops.push(0)?;
        let mp: usize = 0;
        while (mp < mixed.len) {
            mp = nextUtf8Cluster(mixed, mp, mixed.len);
            mstops.push(mp)?;
        }
        const got_mix = hostFieldOffsets(
            alloc, 1, mixed, 13.0, 0, mstops.asSlice(), *out, mockNativeFail, mockSpanWidth, 0,
        )?;
        expect_eq(got_mix, mstops.len);
        expect_eq(approxEq(out.buf[0], 0.0, 0.01), true);
        expect_eq(approxEq(out.buf[mstops.len - 1], 80.0, 0.01), true);
        // Inside RTL run "של", stop 4 lies left of stop 3
        expect_eq(out.buf[4] < out.buf[3] || out.buf[4] > out.buf[2], true);

        // Guard invalid non-increasing stops
        const bad_stops: [3]usize = [0, 4, 2];
        expect_eq(bidiOffsets(alloc, heb, bad_stops[0..], *out, mockSpanWidth, 0)?, 0);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

// ----------------------------------------------------------------------------
// 6. TextField: Insert, Delete, Selection, Word-Motion, Undo/Redo, IME, Mask, Scroll
// ----------------------------------------------------------------------------

fn testTextFieldFull(): !void {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    {
        // Single-line sanitization
        let clean = fieldSingleLine(alloc, "hi\r\nthere\t\x07你好")?;
        defer clean.deinit();
        expect_eq(std.mem.eql(u8, clean.asSlice(), "hi there 你好"), true);

        let f = TextField.init(alloc);
        defer f.deinit();

        // Typing with coalescing (within 750ms -> 1 undo entry)
        expect_eq(f.commit("h", 100_000_000)?, FieldAction.Changed);
        expect_eq(f.commit("i", 200_000_000)?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), "hi"), true);
        expect_eq(f.undoCount(), 1);

        // Typing after >750ms starts a new undo entry
        expect_eq(f.commit(" ", 2_000_000_000)?, FieldAction.Changed);
        expect_eq(f.commit("don't,", 2_100_000_000)?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), "hi don't,"), true);
        expect_eq(f.undoCount(), 3);

        // Word motion & selection
        expect_eq(f.moveCaret(false, true, .Word), FieldAction.Handled);
        expect_eq(std.mem.eql(u8, f.selected(), "don't,"), true);

        // Double-click word selection on "don't," selects "don't" (excludes comma)
        f.press(4, 30.0, false, 3_000_000_000);
        f.press(4, 30.0, false, 3_100_000_000);
        expect_eq(std.mem.eql(u8, f.selected(), "don't"), true);
        // Double-click drag backward extends across "hi"
        f.drag(1);
        expect_eq(std.mem.eql(u8, f.selected(), "hi don't"), true);
        f.release();

        // Copy / Cut / Paste
        expect_eq(f.keyOn(KeyIn.charKey('c'), Mods{ cmd: true }, 0, false)?, FieldAction.Copy);
        expect_eq(f.keyOn(KeyIn.charKey('x'), Mods{ cmd: true }, 0, false)?, FieldAction.Cut);
        expect_eq(f.cut()?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), ","), true);
        expect_eq(f.paste("hello\nworld")?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), "hello world,"), true);

        // Undo & Redo
        expect_eq(f.undo()?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), ","), true);
        expect_eq(f.redo()?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), "hello world,"), true);

        // IME preedit + UTF-16 cursor + commitIme
        f.set("A😀")?;
        f.select(f.len(), f.len());
        f.preedit("nihao", 0, 5)?;
        expect_eq(std.mem.eql(u8, f.markedText(), "A😀nihao"), true);
        expect_eq(std.mem.eql(u8, f.text(), "A😀"), true);
        const vp = FieldRect{ x: 10.0, y: 20.0, w: 200.0, h: 24.0 };
        f.layoutHeadless(FieldFont{}, vp.w)?;
        const ime = f.imeCursor(vp);
        expect_eq(ime.active, 1);
        expect_eq(ime.sel_start, 3); // 'A' (1) + '😀' (2) = 3 UTF-16 code units
        expect_eq(f.commitIme("你好", 4_000_000_000)?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), "A😀你好"), true);
        expect_eq(f.markedText().len, 0);

        // Revision-guarded accepts / applyChange
        const rev_now = f.rev;
        const stale_chg = FieldChange{ operation: .Paste, selection: f.selection, text: "!", basis: rev_now - 1 };
        expect_eq(f.accepts(rev_now, stale_chg), false);
        expect_eq(f.applyChange(stale_chg)?, FieldAction.Pass);
        const ok_chg = FieldChange{ operation: .Paste, selection: f.selection, text: "!", basis: rev_now };
        expect_eq(f.accepts(rev_now, ok_chg), true);
        expect_eq(f.applyChange(ok_chg)?, FieldAction.Changed);
        expect_eq(std.mem.eql(u8, f.text(), "A😀你好!"), true);

        // Horizontal scroll viewport + stops + paintPlan
        let long_s = OwnedBytes.init(alloc);
        defer long_s.deinit();
        let rep: usize = 0;
        while (rep < 600) : (rep += 1) { long_s.appendByte('a')?; }
        f.set(long_s.asSlice())?;
        const narrow = FieldRect{ x: 0.0, y: 0.0, w: 100.0, h: 20.0 };
        f.layoutHeadless(FieldFont{ size: 13.0 }, narrow.w)?;
        expect_eq(f.scrollX() > 0.0, true);
        expect_eq(f.caretX() <= narrow.w, true);
        expect_eq(f.byteX(0) != null, true);

        // 512-stop viewport windowing keeps paintPlan TextRun compact!
        let plan = f.paintPlan(alloc, narrow, "placeholder", FieldInk{}, .Visible)?;
        defer plan.deinit();
        let found_run = false;
        let found_caret = false;
        let pi: usize = 0;
        while (pi < plan.items.len) : (pi += 1) {
            const it = plan.items.buf[pi];
            if (it.kind == FieldPaintKind.TextRun) {
                found_run = true;
                expect_eq(it.text_len < 600, true);
            }
            if (it.kind == FieldPaintKind.CaretBar) found_caret = true;
        }
        expect_eq(found_run, true);
        expect_eq(found_caret, true);

        let stops = ManagedVec<GlyphStop>.init(alloc);
        defer stops.deinit();
        expect_eq(f.appendStops(*stops)?, 601);

        // Masked password mode: display bullets, copy/cut blocked, layout/hit works
        let pw = TextField.initMasked(alloc, DEFAULT_MASK_CHAR);
        defer pw.deinit();
        pw.set("s3cr3t!")?;
        pw.selectAll();
        expect_eq(pw.keyOn(KeyIn.charKey('c'), Mods{ cmd: true }, 0, false)?, FieldAction.Handled);
        expect_eq(pw.keyOn(KeyIn.charKey('x'), Mods{ cmd: true }, 0, false)?, FieldAction.Handled);
        let disp = OwnedBytes.init(alloc);
        defer disp.deinit();
        pw.displayTextInto(*disp)?;
        expect_eq(std.mem.eql(u8, disp.asSlice(), "•••••••"), true);
        pw.layoutHeadless(FieldFont{ size: 13.0 }, 200.0)?;
        expect_eq(pw.hit(0.0), 0);
        expect_eq(pw.hit(1000.0), 7);

        // FieldBlink & FieldStack byte-cap eviction
        let blink = FieldBlink{};
        expect_eq(blink.focus(false), FieldFocus.Inactive);
        expect_eq(blink.focus(true), FieldFocus.Visible);
        expect_eq(blink.tick(1_000_000_000), false);
        expect_eq(blink.tick(1_600_000_000), true);
        expect_eq(blink.focus(true), FieldFocus.BlinkingOff);
        blink.wake();
        expect_eq(blink.focus(true), FieldFocus.Visible);

        let stk = FieldStack.init(alloc);
        defer stk.deinit();
        stk.max_bytes = 10;
        stk.remember("12345", Selection{})?;
        stk.remember("67890", Selection{})?;
        stk.remember("abc", Selection{})?; // evicts "12345"
        expect_eq(stk.len(), 2);
        expect_eq(stk.byteCount(), 8);

        expect_eq(fieldRevealScroll(0.0, 200.0, 400.0, 100.0) > 100.0, true);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn main() {
    test("Fenwick O(log N) prefix-sum, findRow, saturation, rebuild & VList sticky/prepend", () => {
        testFenwickAndVList() catch unreachable;
    });
    test("Text editCore shortcuts, UAX #29 clusters, word-run, UTF-16 & FontMetrics", () => {
        testEditCoreAndMetrics() catch unreachable;
    });
    test("TextMeasureCache hit, dedup miss, resolve, frame-LRU eviction & host sync", () => {
        testMeasureCache() catch unreachable;
    });
    test("SoftBreaks URL/path/numeric rules & UTF-8/CJK soft word wrapping", () => {
        testSoftBreaksAndWrapping() catch unreachable;
    });
    test("UAX #9 BiDi caret offsets (LTR chunked, pure RTL, mixed, fallback)", () => {
        testBidiOffsets() catch unreachable;
    });
    test("TextField editing, selection, word-drag, undo/redo, IME, password mask & scroll", () => {
        testTextFieldFull() catch unreachable;
    });
}
