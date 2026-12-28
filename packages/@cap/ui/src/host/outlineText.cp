// Origin: Ported from _ref/blood/pkg/ui/host/text.blood and _ref/blood/pkg/ui/host/layout.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Deterministic headless `OutlineText`, fractional-advance `TestText`, proportional `HostText`
// measurement & UAX #29 wrap cursor, stack `SpanCache`, single-line run expansion/ellipsization
// (`expandFrameRunsWith`), and cross-frame `HostMemo` / `HostProbe` cache.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    ClipRect, MAX_LAYOUT_F32, NO_CLIP, RUN_BANDED, RUN_CLIP_INDEX, RUN_TRIM_CAP, TextRun,
    isFiniteF32, maxF32, minF32, nonnegF32, textRunIsWrapped, utf8IsLead,
} from "../gpu/abi.cp";
import { RUN_LOCALE_MAGIC } from "../gpu/encodePrimitives.cp";
import { localeMarkerRun } from "../gpu/encode.cp";
import { Font, GlyphMetrics, lineInset, trackedAdvance, trackedSpanWidth } from "../style.cp";
import {
    FONT_METRICS_LEN, FontMetrics, nextUtf8Cluster, prevUtf8Cluster, snapUtf8Cluster,
} from "../text/editCore.cp";
import {
    HostText, MAX_MEASURE_SINGLE_STR, hostFallbackWidth,
} from "../text/measureCache.cp";
import { SoftBreaks } from "../text/softBreaks.cp";

// --- Deterministic Headless `OutlineText`, `Breaker` & Fractional `TestText` ---

/// Deterministic text metrics: at 13 pt body size every UTF-8 scalar is `advance` wide,
/// a line is `line` tall with baseline `ascent` below top and cap height `cap`.
pub struct OutlineText {
    advance: f32 = 7.0,
    line: f32 = 16.0,
    ascent: f32 = 12.0,
    cap: f32 = 9.0,

    static fn defaultMetrics(): OutlineText { return OutlineText{}; }

    fn eqlBits(other: OutlineText): bool {
        const a0: u32 = @bitCast(_.advance);
        const b0: u32 = @bitCast(other.advance);
        const a1: u32 = @bitCast(_.line);
        const b1: u32 = @bitCast(other.line);
        const a2: u32 = @bitCast(_.ascent);
        const b2: u32 = @bitCast(other.ascent);
        const a3: u32 = @bitCast(_.cap);
        const b3: u32 = @bitCast(other.cap);
        return a0 == b0 && a1 == b1 && a2 == b2 && a3 == b3;
    }

    fn measureLine(font: Font, bytes: []const u8, at: u32, len: u32): GlyphMetrics {
        const span = clampByteSpan(bytes.len, at, len);
        let scalars: u64 = 0;
        let i = span.lo;
        while (i < span.hi) : (i += 1) {
            if (utf8IsLead(bytes[i])) scalars += 1;
        }
        const sc = font.effectiveScale();
        const adv = trackedAdvance(_.advance * sc, font.letter_spacing);
        const w = trackedSpanWidth(adv, scalars);
        return font.setLines(GlyphMetrics{
            w: w,
            h: _.line * sc,
            base: _.ascent * sc,
            cap: _.cap * sc,
        }, 1);
    }

    fn measureWrap(font: Font, bytes: []const u8, at: u32, len: u32, width: f32): GlyphMetrics {
        const sc = font.effectiveScale();
        const adv = trackedAdvance(_.advance * sc, font.letter_spacing);
        const ratio: f32 = if (adv > 0.0) (width / adv) else 0.0;
        const fit: u64 = if (!(ratio >= 1.0)) 1 else if (ratio >= 1073741824.0) 1073741824 else (ratio as u64);
        let b = Breaker{ fit: fit };
        let breaks = SoftBreaks.init();
        let word: u64 = 0;
        let spaces: u64 = 0;
        const span = clampByteSpan(bytes.len, at, len);
        let i = span.lo;
        while (i < span.hi) : (i += 1) {
            const c = bytes[i];
            if (c == ' ') {
                takeWord(*b, *spaces, word);
                word = 0;
                spaces += 1;
            } else if (c == '\n') {
                takeWord(*b, *spaces, word);
                word = 0;
                takeSpaces(*b, spaces, 0);
                spaces = 0;
                if (b.cur > b.widest) b.widest = b.cur;
                b.lines += 1;
                b.cur = 0;
            } else if (utf8IsLead(c)) {
                if (breaks.at(bytes, span.lo, i, span.hi)) {
                    takeWord(*b, *spaces, word);
                    word = 0;
                }
                word += 1;
            }
        }
        takeWord(*b, *spaces, word);
        takeSpaces(*b, spaces, 0);
        const widest = if (b.cur > b.widest) b.cur else b.widest;
        return font.setLines(GlyphMetrics{
            w: trackedSpanWidth(adv, widest),
            h: _.line * sc * (b.lines as f32),
            base: _.ascent * sc,
            cap: _.cap * sc,
        }, b.lines);
    }

    fn measureEmpty(font: Font): GlyphMetrics {
        const sc = font.effectiveScale();
        return font.setLines(GlyphMetrics{
            w: 0.0,
            h: _.line * sc,
            base: _.ascent * sc,
            cap: _.cap * sc,
        }, 1);
    }
}

/// Greedy scalar-counted word breaker backing `OutlineText.measureWrap`.
pub struct Breaker {
    fit: u64 = 1,
    cur: u64 = 0,
    lines: u64 = 1,
    widest: u64 = 0,
}

struct ClampedSpan {
    lo: usize = 0,
    hi: usize = 0,
}

fn clampByteSpan(n: usize, at: u32, len: u32): ClampedSpan {
    const raw_lo: usize = at as usize;
    const lo = if (raw_lo <= n) raw_lo else n;
    const rem = n - lo;
    const take: usize = if ((len as usize) <= rem) (len as usize) else rem;
    return ClampedSpan{ lo: lo, hi: lo + take };
}

fn takeSpaces(b: *Breaker, spaces: u64, tail: u64) {
    if (spaces == 0) return;
    if (b.cur + spaces + tail <= b.fit) {
        b.cur += spaces;
        return;
    }
    let rem = spaces;
    while (rem > 0) {
        const room = if (b.fit > b.cur) (b.fit - b.cur) else 0;
        const fit_sp = if (room >= rem) rem else room;
        if (fit_sp > 0) {
            b.cur += fit_sp - 1;
            rem -= fit_sp;
        } else {
            rem -= 1;
        }
        if (b.cur > b.widest) b.widest = b.cur;
        b.lines += 1;
        b.cur = 0;
        if (rem == 0 || rem + tail <= b.fit) break;
    }
    b.cur = rem;
}

fn takeWord(b: *Breaker, spaces: *u64, n: u64) {
    if (n == 0) return;
    takeSpaces(b, spaces.*, n);
    spaces.* = 0;
    if (b.cur + n > b.fit && b.cur > 0) {
        if (b.cur > b.widest) b.widest = b.cur;
        b.lines += 1;
        b.cur = 0;
    }
    if (b.cur > 0) {
        b.cur += n;
        return;
    }
    const more = (n - 1) / b.fit;
    b.lines += more;
    b.cur = n - more * b.fit;
    if (more > 0 && b.fit > b.widest) b.widest = b.fit;
}

/// Default fractional scalar advance (pt at 13 pt body) for sub-pixel layout tests.
pub const FRACTIONAL_ADVANCE_PT: f32 = 7.375;

/// Default fractional line height (pt at 13 pt body) for sub-pixel layout tests.
pub const FRACTIONAL_LINE_H_PT: f32 = 16.25;

fn testTextPosOr(v: f32, fallback: f32): f32 {
    return if (isFiniteF32(v) && v > 0.0) minF32(v, MAX_LAYOUT_F32) else fallback;
}

/// Deterministic fractional-advance text system backed by `OutlineText` (port of `inspect/test.blood`).
pub struct TestText {
    outline: OutlineText = OutlineText{ advance: 7.375, line: 16.25, ascent: 12.1875, cap: 9.140625 },

    static fn fractional(advance: f32, line_h: f32): TestText {
        const adv = testTextPosOr(advance, FRACTIONAL_ADVANCE_PT);
        const lh = testTextPosOr(line_h, FRACTIONAL_LINE_H_PT);
        return TestText{
            outline: OutlineText{ advance: adv, line: lh, ascent: lh * 0.75, cap: lh * 0.5625 },
        };
    }

    static fn defaultFractional(): TestText {
        return TestText.fractional(FRACTIONAL_ADVANCE_PT, FRACTIONAL_LINE_H_PT);
    }

    fn asOutline(): OutlineText { return _.outline; }
    fn measureLine(font: Font, bytes: []const u8, at: u32, len: u32): GlyphMetrics { return _.outline.measureLine(font, bytes, at, len); }
    fn measureWrap(font: Font, bytes: []const u8, at: u32, len: u32, width: f32): GlyphMetrics { return _.outline.measureWrap(font, bytes, at, len, width); }
    fn measureEmpty(font: Font): GlyphMetrics { return _.outline.measureEmpty(font); }
}

// --- Proportional `HostText` Probe, Stack `SpanCache` & UAX #29 `WrapCursor` ---

pub type ProbeMeasureFn = fn (user_data: usize, handle: u64, text: []const u8, size_pt: f32, face: u32): f32;
pub type ProbeMetricsFn = fn (user_data: usize, handle: u64, size_pt: f32, face: u8): FontMetrics?;

fn defaultProbeMeasure(user_data: usize, handle: u64, text: []const u8, size_pt: f32, face: u32): f32 {
    * = user_data; * = handle; * = text; * = size_pt; * = face;
    return 0.0;
}

fn defaultProbeMetrics(user_data: usize, handle: u64, size_pt: f32, face: u8): FontMetrics? {
    * = user_data; * = handle; * = size_pt; * = face;
    return null;
}

/// Callback probe replacing Blood's `HostTextProbe` effect service.
pub struct HostTextProbe {
    measure_fn: ProbeMeasureFn = defaultProbeMeasure,
    metrics_fn: ProbeMetricsFn = defaultProbeMetrics,
    user_data: usize = 0,
    path_breaks: bool = false,

    static fn headless(): HostTextProbe { return HostTextProbe{}; }
}

pub struct TxaMetrics {
    m: FontMetrics = FontMetrics{},
    host: bool = false,
}

/// Decodes one `WindowHost.font_metrics` 4-slot reply or returns `null` if unusable.
pub fn txaHostReply(got: usize, slots: []const f32): FontMetrics? {
    if (got == FONT_METRICS_LEN && slots.len >= FONT_METRICS_LEN) {
        const m = FontMetrics{
            ascent: slots[0],
            descent: slots[1],
            leading: slots[2],
            cap_height: slots[3],
        };
        if (m.valid()) return m;
    }
    return null;
}

/// Returns `FontMetrics` from a host reply or `FontMetrics.fallback(sc)`.
pub fn txaMetricsFromHost(got: usize, slots: []const f32, sc: f32): FontMetrics {
    if (m := txaHostReply(got, slots)) return m;
    return FontMetrics.fallback(sc);
}

fn txaFetchMetricsProbe(probe: HostTextProbe, handle: u64, size_pt: f32, face: u8): FontMetrics? {
    if (handle == 0 || !(isFiniteF32(size_pt) && size_pt > 0.0)) return null;
    if (m := probe.metrics_fn(probe.user_data, handle, size_pt, face)) {
        if (m.valid()) return m;
    }
    return null;
}

fn txaResolvePtProbe(probe: HostTextProbe, t: HostText, size_pt: f32, sc: f32, face: u8): TxaMetrics {
    if (m := txaFetchMetricsProbe(probe, t.handle, size_pt, face)) {
        return TxaMetrics{ m: m, host: true };
    }
    return TxaMetrics{ m: FontMetrics.fallback(sc), host: false };
}

fn txaFallbackLineH(sc: f32): f32 { return 16.0 * sc; }
fn txaLineH(resolved: TxaMetrics, sc: f32): f32 { return if (resolved.host) resolved.m.lineH() else txaFallbackLineH(sc); }

fn txaFallbackInk(sc: f32, w: f32, lines: u64): GlyphMetrics {
    const n: u64 = if (lines == 0) 1 else lines;
    const lh = txaFallbackLineH(sc);
    const h: f32 = if (n == 1) lh else (lh * (n as f32));
    return GlyphMetrics{ w: w, h: h, base: 12.0 * sc, cap: 9.0 * sc };
}

fn txaInk(resolved: TxaMetrics, sc: f32, w: f32, lines: u64): GlyphMetrics {
    if (resolved.host) {
        const gm = resolved.m.ink(w, lines);
        return GlyphMetrics{ w: gm.w, h: gm.h, base: gm.base, cap: gm.cap };
    }
    return txaFallbackInk(sc, w, lines);
}

// --- Direct-Mapped 16-Slot Stack `SpanCache` ---

const SPAN_CACHE_MASK: usize = 15;
const SPAN_CACHE_MAX_LEN: usize = 48;
const MAX_TEXT_PROBE_BYTES: usize = MAX_MEASURE_SINGLE_STR;
const MIN_CHUNK_EST_BYTES: f32 = 32.0;
const MAX_CHUNK_EST_BYTES: f32 = 2048.0;
const MAX_RUN_KEY_BYTES: usize = 65536;

struct SpanCache {
    lo: [16]usize = [0; 16],
    len: [16]usize = [0; 16],
    width: [16]f32 = [0.0; 16],
}

fn hostSpanHash(bytes: []const u8, lo: usize, hi: usize): usize {
    let h: u64 = 0xCBF2_9CE4_8422_2325;
    let i = lo;
    while (i < hi) : (i += 1) {
        h = (h ^ (bytes[i] as u64)) *% 0x0000_0100_0000_01B3;
    }
    return h as usize;
}

fn hostBytesEq(bytes: []const u8, a: usize, b: usize, len: usize): bool {
    if (a == b) return true;
    return std.mem.eql(u8, bytes[a .. a + len], bytes[b .. b + len]);
}

struct MeasureCtx {
    t: HostText = HostText{},
    probe: HostTextProbe = HostTextProbe{},
    size_pt: f32 = 13.0,
    sc: f32 = 1.0,
    face: u32 = 0,
}

struct CheckedWidth {
    width: f32 = 0.0,
    cacheable: bool = true,
}

fn hostSingleClusterFallback(mc: MeasureCtx): f32 {
    return nonnegF32(mc.t.fallback_adv) * mc.sc;
}

fn snapScalarDown(bytes: []const u8, base: usize, at: usize): usize {
    let p = at;
    while (p > base && !utf8IsLead(bytes[p])) { p -= 1; }
    return p;
}

fn snapProbeEnd(bytes: []const u8, pos: usize, limit: usize): usize {
    if (limit <= pos) return pos;
    if (limit - pos <= MAX_TEXT_PROBE_BYTES) return limit;
    const first = nextUtf8Cluster(bytes, pos, limit);
    const snapped = snapUtf8Cluster(bytes, pos, limit, pos + MAX_TEXT_PROBE_BYTES);
    return if (snapped >= first) snapped else first;
}

fn hostMeasureSpanChecked(mc: MeasureCtx, bytes: []const u8, lo_in: usize, hi_in: usize): CheckedWidth {
    const n = bytes.len;
    const lo = if (lo_in <= n) lo_in else n;
    const hi = if (hi_in <= n) (if (hi_in >= lo) hi_in else lo) else n;
    if (hi <= lo || !(mc.sc > 0.0)) return CheckedWidth{ width: 0.0, cacheable: true };
    if (mc.t.handle != 0 && mc.size_pt > 0.0) {
        const measured = mc.probe.measure_fn(mc.probe.user_data, mc.t.handle, bytes[lo..hi], mc.size_pt, mc.face);
        if (isFiniteF32(measured) && measured > 0.0) return CheckedWidth{ width: measured, cacheable: true };
        return CheckedWidth{ width: hostFallbackWidth(mc.t.fallback_adv, mc.sc, bytes[lo..hi], mc.face), cacheable: false };
    }
    return CheckedWidth{ width: hostFallbackWidth(mc.t.fallback_adv, mc.sc, bytes[lo..hi], mc.face), cacheable: true };
}

fn hostMeasureCached(mc: MeasureCtx, bytes: []const u8, lo: usize, hi: usize, cache: *SpanCache): f32 {
    if (hi <= lo || !(mc.sc > 0.0)) return 0.0;
    const span_len = hi - lo;
    if (span_len > SPAN_CACHE_MAX_LEN || hi > bytes.len) {
        return hostMeasureSpanChecked(mc, bytes, lo, hi).width;
    }
    const slot = hostSpanHash(bytes, lo, hi) & SPAN_CACHE_MASK;
    if (cache.len[slot] == span_len && hostBytesEq(bytes, cache.lo[slot], lo, span_len)) {
        return cache.width[slot];
    }
    const res = hostMeasureSpanChecked(mc, bytes, lo, hi);
    if (res.cacheable) {
        cache.lo[slot] = lo;
        cache.len[slot] = span_len;
        cache.width[slot] = res.width;
    }
    return res.width;
}

fn measureClusterBounded(mc: MeasureCtx, bytes: []const u8, pos: usize, end: usize, cache: *SpanCache): f32 {
    if (end <= pos || !(mc.sc > 0.0)) return 0.0;
    if (end - pos <= MAX_TEXT_PROBE_BYTES) return hostMeasureCached(mc, bytes, pos, end, cache);
    if (mc.t.handle != 0 && mc.size_pt > 0.0) {
        const prefix_end = snapScalarDown(bytes, pos, pos + MAX_TEXT_PROBE_BYTES);
        if (prefix_end > pos) {
            const measured = mc.probe.measure_fn(mc.probe.user_data, mc.t.handle, bytes[pos..prefix_end], mc.size_pt, mc.face);
            if (isFiniteF32(measured) && measured > 0.0) return measured;
        }
    }
    return hostSingleClusterFallback(mc);
}

fn hostMeasureLong(mc: MeasureCtx, bytes: []const u8, lo: usize, hi: usize, cache: *SpanCache): f32 {
    let total: f32 = 0.0;
    let pos = lo;
    while (pos < hi) {
        const end = snapProbeEnd(bytes, pos, hi);
        if (end <= pos) break;
        total += measureClusterBounded(mc, bytes, pos, end, cache);
        pos = end;
    }
    return total;
}

fn measureWordForWrap(mc: MeasureCtx, bytes: []const u8, w0: usize, w1: usize, lim: f32, cache: *SpanCache): f32 {
    if (w1 <= w0) return 0.0;
    if (w1 - w0 <= MAX_TEXT_PROBE_BYTES) return hostMeasureCached(mc, bytes, w0, w1, cache);
    if (lim > 0.0) {
        const probe_hi = snapProbeEnd(bytes, w0, w1);
        const pw = measureClusterBounded(mc, bytes, w0, probe_hi, cache);
        if (pw > lim) return pw;
        return pw + hostMeasureLong(mc, bytes, probe_hi, w1, cache);
    }
    return hostMeasureLong(mc, bytes, w0, w1, cache);
}

struct PrefixFit {
    end: usize = 0,
    width: f32 = 0.0,
    hit_cap: bool = false,
}

fn fitClusterPrefixBounded(mc: MeasureCtx, bytes: []const u8, pos: usize, limit: usize, max_w: f32, cache: *SpanCache): PrefixFit {
    const first = nextUtf8Cluster(bytes, pos, limit);
    const win_hi = snapProbeEnd(bytes, pos, limit);
    if (first >= win_hi) {
        const w = measureClusterBounded(mc, bytes, pos, first, cache);
        return PrefixFit{ end: first, width: w, hit_cap: first < limit && !(w > max_w) };
    }
    const raw_est = max_w / maxF32(1.0, mc.size_pt * 0.35);
    let step: usize = if (!isFiniteF32(raw_est) || raw_est >= MAX_CHUNK_EST_BYTES) (MAX_CHUNK_EST_BYTES as usize)
        else if (raw_est <= MIN_CHUNK_EST_BYTES) (MIN_CHUNK_EST_BYTES as usize)
        else (raw_est as usize);
    let lo_fit = pos;
    let lo_w: f32 = 0.0;
    let hi_over = win_hi;
    let hi_w: f32 = 0.0;
    while (true) {
        const cand_raw = if (win_hi - pos <= step) win_hi else (pos + step);
        let cand = if (cand_raw == win_hi) win_hi else snapUtf8Cluster(bytes, pos, limit, cand_raw);
        if (cand <= lo_fit) cand = nextUtf8Cluster(bytes, lo_fit, win_hi);
        const cw = hostMeasureCached(mc, bytes, pos, cand, cache);
        if (!(cw > max_w)) {
            lo_fit = cand;
            lo_w = cw;
            if (cand >= win_hi) return PrefixFit{ end: win_hi, width: lo_w, hit_cap: win_hi < limit };
            step = if (step >= MAX_TEXT_PROBE_BYTES / 2) MAX_TEXT_PROBE_BYTES else (step * 2);
        } else {
            hi_over = cand;
            hi_w = cw;
            break;
        }
    }
    while (lo_fit < hi_over) {
        const mid_raw = lo_fit + (hi_over - lo_fit) / 2;
        let mid = snapUtf8Cluster(bytes, pos, limit, mid_raw);
        if (mid <= lo_fit) mid = nextUtf8Cluster(bytes, lo_fit, hi_over);
        if (mid >= hi_over) break;
        const mw = hostMeasureCached(mc, bytes, pos, mid, cache);
        if (!(mw > max_w)) {
            lo_fit = mid;
            lo_w = mw;
        } else {
            hi_over = mid;
            hi_w = mw;
        }
    }
    return if (lo_fit > pos) PrefixFit{ end: lo_fit, width: lo_w, hit_cap: false }
        else PrefixFit{ end: hi_over, width: hi_w, hit_cap: false };
}

struct WordLineFit {
    end: usize = 0,
    width: f32 = 0.0,
}

fn fitWordLineBounded(mc: MeasureCtx, bytes: []const u8, pos: usize, limit: usize, lim: f32, cache: *SpanCache): WordLineFit {
    let acc_w: f32 = 0.0;
    let cur = pos;
    while (cur < limit) {
        const rem = lim - acc_w;
        if (!(rem > 0.0)) break;
        const pf = fitClusterPrefixBounded(mc, bytes, cur, limit, rem, cache);
        if (cur > pos && acc_w + pf.width > lim) break;
        acc_w += pf.width;
        cur = pf.end;
        if (!pf.hit_cap) break;
    }
    return WordLineFit{ end: cur, width: acc_w };
}

// --- Zero-Allocation Pull `WrapCursor` ---

pub struct WrapLineSpan {
    lo: usize = 0,
    hi: usize = 0,
    width: f32 = 0.0,
}

struct WrapCursor {
    breaks: SoftBreaks = SoftBreaks.init(),
    lo: usize = 0,
    hi: usize = 0,
    pos: usize = 0,
    line_lo: usize = 0,
    line_hi: usize = 0,
    cur_w: f32 = 0.0,
    spaces: usize = 0,
    word_lo: usize = 0,
    word_hi: usize = 0,
    word_w: f32 = 0.0,
    space_w: f32 = 0.0,
    lim: f32 = 0.0,
    has_word: bool = false,
    breaking_word: bool = false,
    flushing_tail: bool = false,
    at_newline: bool = false,
    done: bool = false,
}

@inline fn isAsciiSpaceCluster(bytes: []const u8, pos: usize, next: usize): bool {
    return next == pos + 1 && bytes[pos] == ' ';
}

@inline fn isNewlineCluster(bytes: []const u8, pos: usize, next: usize): bool {
    if (next == pos + 1) return bytes[pos] == '\n' || bytes[pos] == '\r';
    return next == pos + 2 && bytes[pos] == '\r' && bytes[pos + 1] == '\n';
}

fn wrapCursorNew(mc: MeasureCtx, bytes: []const u8, lo: usize, hi: usize, lim: f32, cache: *SpanCache): WrapCursor {
    let sp_ix = hi;
    let i = lo;
    while (i < hi) {
        const next = nextUtf8Cluster(bytes, i, hi);
        if (isAsciiSpaceCluster(bytes, i, next)) { sp_ix = i; break; }
        i = next;
    }
    const space_w = if (sp_ix < hi) hostMeasureCached(mc, bytes, sp_ix, sp_ix + 1, cache) else hostSingleClusterFallback(mc);
    return WrapCursor{
        lo: lo, hi: hi, pos: lo, line_lo: lo, line_hi: lo, cur_w: 0.0, spaces: 0,
        word_lo: lo, word_hi: lo, word_w: 0.0, space_w: space_w, lim: lim,
    };
}

fn stepBreakOneSpace(c: *WrapCursor, tail_w: f32): WrapLineSpan? {
    const gap = c.space_w * (c.spaces as f32);
    if (!(c.cur_w + gap + tail_w > c.lim)) {
        c.cur_w += gap;
        c.line_hi += c.spaces;
        c.spaces = 0;
        return null;
    }
    if (!(c.lim > 0.0)) {
        const next_lo = c.line_hi + c.spaces;
        c.spaces = 0;
        if (c.cur_w > 0.0) {
            const line = WrapLineSpan{ lo: c.line_lo, hi: c.line_hi, width: c.cur_w };
            c.line_lo = next_lo;
            c.line_hi = next_lo;
            c.cur_w = 0.0;
            return line;
        }
        c.line_lo = next_lo;
        c.line_hi = next_lo;
        return null;
    }
    let fit_sp = c.spaces;
    if (c.space_w > 0.0) {
        const room = nonnegF32(c.lim - c.cur_w);
        if (room < gap) {
            const q: usize = (room / c.space_w) as usize;
            fit_sp = if (q < c.spaces) q else c.spaces;
        }
    }
    if (fit_sp > 0) {
        c.cur_w += c.space_w * ((fit_sp - 1) as f32);
        c.line_hi += fit_sp - 1;
        c.spaces -= fit_sp;
    } else {
        c.spaces -= 1;
    }
    const line = WrapLineSpan{ lo: c.line_lo, hi: c.line_hi, width: c.cur_w };
    c.line_lo = c.line_hi + 1;
    c.line_hi = c.line_lo;
    c.cur_w = 0.0;
    return line;
}

fn wrapCursorNext(c: *WrapCursor, mc: MeasureCtx, bytes: []const u8, cache: *SpanCache): WrapLineSpan? {
    while (true) {
        if (c.done) return null;
        if (c.flushing_tail) {
            if (c.spaces > 0) {
                if (line := stepBreakOneSpace(c, 0.0)) return line;
            }
            const line = WrapLineSpan{ lo: c.line_lo, hi: c.line_hi, width: c.cur_w };
            c.flushing_tail = false;
            if (c.at_newline) {
                c.at_newline = false;
                c.line_lo = c.pos;
                c.line_hi = c.pos;
                c.cur_w = 0.0;
            } else {
                c.done = true;
            }
            return line;
        }
        if (c.has_word) {
            if (!c.breaking_word) {
                if (c.spaces > 0) {
                    if (line := stepBreakOneSpace(c, c.word_w)) return line;
                }
                if (c.cur_w > 0.0) {
                    if (c.lim > 0.0 && c.cur_w + c.word_w > c.lim) {
                        const line = WrapLineSpan{ lo: c.line_lo, hi: c.line_hi, width: c.cur_w };
                        c.line_lo = c.word_lo;
                        c.line_hi = c.word_lo;
                        c.cur_w = 0.0;
                        return line;
                    }
                    c.cur_w += c.word_w;
                    c.line_hi = c.word_hi;
                    c.has_word = false;
                    continue;
                }
                if (!(c.lim > 0.0) || c.word_w <= c.lim) {
                    c.cur_w = c.word_w;
                    c.line_hi = c.word_hi;
                    c.has_word = false;
                    continue;
                }
                c.breaking_word = true;
            }
            const seg = fitWordLineBounded(mc, bytes, c.word_lo, c.word_hi, c.lim, cache);
            if (seg.end >= c.word_hi) {
                c.line_hi = c.word_hi;
                c.cur_w = seg.width;
                c.has_word = false;
                c.breaking_word = false;
                continue;
            }
            const line = WrapLineSpan{ lo: c.line_lo, hi: seg.end, width: seg.width };
            c.word_lo = seg.end;
            c.line_lo = seg.end;
            c.line_hi = seg.end;
            c.cur_w = 0.0;
            return line;
        }
        if (c.pos >= c.hi) {
            c.flushing_tail = true;
            c.at_newline = false;
            continue;
        }
        const next = nextUtf8Cluster(bytes, c.pos, c.hi);
        if (isAsciiSpaceCluster(bytes, c.pos, next)) {
            c.spaces += 1;
            c.pos = next;
            while (c.pos < c.hi) {
                const nx = nextUtf8Cluster(bytes, c.pos, c.hi);
                if (!isAsciiSpaceCluster(bytes, c.pos, nx)) break;
                c.spaces += 1;
                c.pos = nx;
            }
            continue;
        }
        if (isNewlineCluster(bytes, c.pos, next)) {
            c.pos = next;
            c.flushing_tail = true;
            c.at_newline = true;
            continue;
        }
        const w0 = c.pos;
        c.pos = next;
        while (c.pos < c.hi) {
            if (mc.probe.path_breaks && c.breaks.at(bytes, c.lo, c.pos, c.hi)) break;
            const nx = nextUtf8Cluster(bytes, c.pos, c.hi);
            if (isAsciiSpaceCluster(bytes, c.pos, nx) || isNewlineCluster(bytes, c.pos, nx)) break;
            c.pos = nx;
        }
        c.word_lo = w0;
        c.word_hi = c.pos;
        c.word_w = measureWordForWrap(mc, bytes, w0, c.pos, c.lim, cache);
        c.has_word = true;
        c.breaking_word = false;
    }
}

/// Measures `bytes[at..at+len]` on one line via `HostText` + `HostTextProbe`.
pub fn hostTextLine(t: HostText, probe: HostTextProbe, font: Font, bytes: []const u8, at: u32, len: u32): GlyphMetrics {
    const mc = MeasureCtx{ t: t, probe: probe, size_pt: font.effectivePt(), sc: font.effectiveScale(), face: font.measureKey() };
    const resolved = txaResolvePtProbe(probe, t, mc.size_pt, mc.sc, font.face);
    const span = clampByteSpan(bytes.len, at, len);
    const w = hostMeasureSpanChecked(mc, bytes, span.lo, span.hi).width;
    return font.setLines(txaInk(resolved, mc.sc, w, 1), 1);
}

/// Measures `bytes[at..at+len]` wrapped to `width` via `HostText` + `HostTextProbe`.
pub fn hostTextWrapWith(t: HostText, probe: HostTextProbe, font: Font, bytes: []const u8, at: u32, len: u32, width: f32): GlyphMetrics {
    const mc = MeasureCtx{ t: t, probe: probe, size_pt: font.effectivePt(), sc: font.effectiveScale(), face: font.measureKey() };
    const resolved = txaResolvePtProbe(probe, t, mc.size_pt, mc.sc, font.face);
    const span = clampByteSpan(bytes.len, at, len);
    let cache = SpanCache{};
    let cur = wrapCursorNew(mc, bytes, span.lo, span.hi, nonnegF32(width), *cache);
    let widest: f32 = 0.0;
    let lines: u64 = 0;
    while (line := wrapCursorNext(*cur, mc, bytes, *cache)) {
        if (line.width > widest) widest = line.width;
        lines += 1;
    }
    return font.setLines(txaInk(resolved, mc.sc, widest, lines), lines);
}

/// Empty-line vertical metrics for `font` via `HostText` + `HostTextProbe`.
pub fn hostTextEmpty(t: HostText, probe: HostTextProbe, font: Font): GlyphMetrics {
    const resolved = txaResolvePtProbe(probe, t, font.effectivePt(), font.effectiveScale(), font.face);
    return font.setLines(txaInk(resolved, font.effectiveScale(), 0.0, 1), 1);
}

// --- Single-Line `TextRun` Expansion, Chunking & Ellipsization ---

struct ScaleXy {
    kx: f32 = 1.0,
    ky: f32 = 1.0,
}

fn presentationScaleXy(tr: TextRun): ScaleXy {
    const flags: u8 = RUN_CLIP_INDEX | RUN_BANDED;
    if ((tr.align_bits & flags) != flags) return ScaleXy{};
    const kx: f32 = if (tr.clip[2] > 0.0 && isFiniteF32(tr.clip[2])) tr.clip[2] else 1.0;
    const ky: f32 = if (tr.clip[3] > 0.0 && isFiniteF32(tr.clip[3])) tr.clip[3] else kx;
    return ScaleXy{ kx: kx, ky: ky };
}

fn scaleChunks(out: *ManagedVec<TextRun>, start: usize, kx: f32, ky: f32, rx0: f32, ry0: f32) {
    if (kx == 1.0 && ky == 1.0) return;
    let s = out.asMutSlice();
    let ix = start;
    while (ix < s.len) : (ix += 1) {
        const r = s[ix].rect;
        if (kx == ky && s[ix].loose == 0.0) {
            const dx = r[0] - rx0;
            const dy = r[1] - ry0;
            const sh = s[ix].shift;
            s[ix].rect = [rx0 * kx + dx, ry0 * ky + dy, r[2] * kx, r[3] * ky];
            s[ix].shift = [sh[0] + dx * (kx - 1.0), sh[1] + dy * (ky - 1.0)];
        } else {
            s[ix].rect = [r[0] * kx, r[1] * ky, r[2] * kx, r[3] * ky];
        }
    }
}

struct RunClipBounds {
    valid: bool = false,
    has_clip: bool = false,
    x0: f32 = 0.0,
    y0: f32 = 0.0,
    x1: f32 = 0.0,
    y1: f32 = 0.0,
}

struct EmitRunCtx {
    mc: MeasureCtx,
    tr: TextRun,
    rx0: f32,
    rw0: f32,
    zoom: f32,
    zoom_y: f32,
    clip: RunClipBounds,
    max_run_dp: f32,
    max_runs: usize,
}

@inline fn isDrawableScreenSize(width: f32, height: f32): bool {
    return isFiniteF32(width) && isFiniteF32(height) && width > 1.0 && height > 1.0;
}

@inline fn hasDrawableScreenRect(tr: TextRun): bool {
    return isFiniteF32(tr.rect[0]) && isFiniteF32(tr.rect[1]) && isDrawableScreenSize(tr.rect[2], tr.rect[3]);
}

@inline fn spanHitsClip(start: f32, len: f32, clip_lo: f32, clip_hi: f32): bool {
    return start < clip_hi && start + len > clip_lo;
}

@inline fn rectHitsClip(clip: RunClipBounds, sr: [4]f32): bool {
    return clip.valid && (!clip.has_clip || (spanHitsClip(sr[0], sr[2], clip.x0, clip.x1) && spanHitsClip(sr[1], sr[3], clip.y0, clip.y1)));
}

@inline fn chunkPastClipLeft(screen_x: f32, adv: f32, pad: f32, zoom: f32, clip_x0: f32): bool {
    return (screen_x as f64) + ((adv as f64) + (pad as f64)) * (zoom as f64) > (clip_x0 as f64);
}

@inline fn finite4(a: f32, b: f32, c: f32, d: f32): bool {
    return isFiniteF32(a) && isFiniteF32(b) && isFiniteF32(c) && isFiniteF32(d);
}

fn resolveRunClipBounds(tr: TextRun, clips: []const ClipRect, sx: f32, sy: f32): RunClipBounds {
    const invalid = RunClipBounds{ valid: false };
    const unclipped = RunClipBounds{ valid: true, has_clip: false };
    let pr = tr.clip;
    if ((tr.align_bits & RUN_CLIP_INDEX) != 0) {
        const ref_ix: u32 = @bitCast(tr.clip[0]);
        if ((tr.align_bits & RUN_BANDED) != 0 && ref_ix == NO_CLIP) return unclipped;
        const idx: usize = ref_ix as usize;
        if (idx >= clips.len) return invalid;
        pr = clips[idx].rect;
    }
    if (pr[0] == 0.0 && pr[1] == 0.0 && pr[2] == 0.0 && pr[3] == 0.0) return unclipped;
    if (!finite4(pr[0], pr[1], pr[2], pr[3]) || !(pr[2] > 0.0 && pr[3] > 0.0)) return invalid;
    const x0 = pr[0] - sx;
    const y0 = pr[1] - sy;
    const x1 = pr[0] + pr[2] - sx;
    const y1 = pr[1] + pr[3] - sy;
    if (!finite4(x0, y0, x1, y1)) return invalid;
    return RunClipBounds{ valid: true, has_clip: true, x0: x0, y0: y0, x1: x1, y1: y1 };
}

@inline fn posFiniteF32(v: f32): f32 { return if (isFiniteF32(v) && v > 0.0) v else 0.0; }

@inline fn alignedLineX(rx0: f32, rw0: f32, total_w: f32, align_code: u8): f32 {
    const emitted_w = if (isFiniteF32(total_w)) total_w else rw0;
    const room = nonnegF32(rw0 - emitted_w);
    return rx0 + (if (align_code == 1) (room * 0.5) else room);
}

fn emitLeftAlignedChunks(
    ec: EmitRunCtx, bytes: []const u8, l_lo: usize, l_hi: usize,
    start_x: f32, run_right: f32, line_y: f32, line_h: f32, left_align: u8,
    cache: *SpanCache, out: *ManagedVec<TextRun>,
): void ! RaiiColError {
    const screen_h = line_h * ec.zoom_y;
    let offset: f32 = 0.0;
    let pos = l_lo;
    while (pos < l_hi && out.len < ec.max_runs) {
        const chunk_x = start_x + offset;
        const rem_w = run_right - chunk_x;
        const screen_x = chunk_x * ec.zoom;
        const screen_w = rem_w * ec.zoom;
        if (!(chunk_x < run_right) || !(screen_w > 1.0) || (ec.clip.has_clip && !(screen_x < ec.clip.x1))) break;
        const pf = fitClusterPrefixBounded(ec.mc, bytes, pos, l_hi, ec.max_run_dp, cache);
        if (pf.end <= pos) break;
        const step_adv = posFiniteF32(pf.width);
        const chunk_len = pf.end - pos;
        const vis_x = !ec.clip.has_clip
            || (spanHitsClip(screen_x, screen_w, ec.clip.x0, ec.clip.x1)
                && chunkPastClipLeft(screen_x, step_adv, ec.mc.size_pt, ec.zoom, ec.clip.x0));
        if (chunk_len <= MAX_RUN_KEY_BYTES && rem_w > 1.0 && isDrawableScreenSize(screen_w, screen_h) && vis_x) {
            out.push(TextRun{
                rect: [chunk_x, line_y, rem_w, line_h],
                clip: ec.tr.clip,
                byte_off: pos as u32,
                byte_len: chunk_len as u32,
                size_milli: ec.tr.size_milli,
                face: ec.tr.face,
                align_bits: left_align,
                rgba: ec.tr.rgba,
                shift: ec.tr.shift,
                loose: ec.tr.loose,
                fade_y: ec.tr.fade_y,
            })?;
        }
        offset += step_adv;
        pos = pf.end;
    }
}

fn emitLineChunks(
    ec: EmitRunCtx, bytes: []const u8, l_lo: usize, l_hi: usize,
    line_y: f32, line_h: f32, cache: *SpanCache, out: *ManagedVec<TextRun>,
): void ! RaiiColError {
    if (l_hi <= l_lo || !(ec.rw0 > 1.0) || !(line_h > 1.0) || out.len >= ec.max_runs) return;
    const al: u8 = ec.tr.align_bits & 3;
    const left_align: u8 = ec.tr.align_bits & 0xFC;
    const run_right = ec.rx0 + ec.rw0;
    if (!isFiniteF32(run_right)) return;
    const sr = ec.tr.rect;
    const screen_h = line_h * ec.zoom_y;
    if (!isDrawableScreenSize(sr[2], screen_h)) return;
    if (ec.clip.has_clip && !spanHitsClip(sr[0], sr[2], ec.clip.x0, ec.clip.x1)) return;
    if (al != 1 && al != 2) {
        emitLeftAlignedChunks(ec, bytes, l_lo, l_hi, ec.rx0, run_right, line_y, line_h, left_align, cache, out)?;
        return;
    }
    if (ec.clip.has_clip && sr[0] < ec.clip.x0) {
        let total_w: f32 = 0.0;
        let pos = l_lo;
        while (pos < l_hi && total_w < ec.rw0) {
            const pf = fitClusterPrefixBounded(ec.mc, bytes, pos, l_hi, ec.max_run_dp, cache);
            if (pf.end <= pos) break;
            total_w += posFiniteF32(pf.width);
            pos = pf.end;
        }
        const x0 = alignedLineX(ec.rx0, ec.rw0, total_w, al);
        emitLeftAlignedChunks(ec, bytes, l_lo, l_hi, x0, run_right, line_y, line_h, left_align, cache, out)?;
        return;
    }
    const start_ix = out.len;
    let total_w: f32 = 0.0;
    let pos = l_lo;
    while (pos < l_hi && out.len < ec.max_runs && total_w < ec.rw0) {
        const pf = fitClusterPrefixBounded(ec.mc, bytes, pos, l_hi, ec.max_run_dp, cache);
        if (pf.end <= pos) break;
        const step_adv = posFiniteF32(pf.width);
        const chunk_len = pf.end - pos;
        const before_clip_right = !ec.clip.has_clip || (ec.rx0 + total_w) * ec.zoom < ec.clip.x1;
        if (chunk_len <= MAX_RUN_KEY_BYTES && before_clip_right) {
            out.push(TextRun{
                rect: [total_w, line_y, step_adv, line_h],
                clip: ec.tr.clip,
                byte_off: pos as u32,
                byte_len: chunk_len as u32,
                size_milli: ec.tr.size_milli,
                face: ec.tr.face,
                align_bits: left_align,
                rgba: ec.tr.rgba,
                shift: ec.tr.shift,
                loose: ec.tr.loose,
                fade_y: ec.tr.fade_y,
            })?;
        }
        total_w += step_adv;
        pos = pf.end;
    }
    if (out.len == start_ix) return;
    const x0 = alignedLineX(ec.rx0, ec.rw0, total_w, al);
    let write_ix = start_ix;
    let s = out.asMutSlice();
    let k = start_ix;
    while (k < s.len) : (k += 1) {
        let item = s[k];
        const ir = item.rect;
        const cx = x0 + ir[0];
        const rem_w = run_right - cx;
        const screen_x = cx * ec.zoom;
        const screen_w = rem_w * ec.zoom;
        const vis_x = !ec.clip.has_clip
            || (spanHitsClip(screen_x, screen_w, ec.clip.x0, ec.clip.x1)
                && chunkPastClipLeft(screen_x, ir[2], ec.mc.size_pt, ec.zoom, ec.clip.x0));
        if (cx < run_right && rem_w > 1.0 && isDrawableScreenSize(screen_w, screen_h) && vis_x) {
            item.rect = [cx, line_y, rem_w, line_h];
            s[write_ix] = item;
            write_ix += 1;
        }
    }
    out.len = write_ix;
}

fn emitWrappedLine(
    ec: EmitRunCtx, bytes: []const u8, l_lo: usize, l_hi: usize,
    raw_w: f32, space_w: f32, line_y: f32, line_h: f32,
    cache: *SpanCache, out: *ManagedVec<TextRun>,
): void ! RaiiColError {
    let trim_hi = l_hi;
    while (trim_hi > l_lo && bytes[trim_hi - 1] == ' ') {
        const prev = prevUtf8Cluster(bytes, l_lo, trim_hi);
        if (!isAsciiSpaceCluster(bytes, prev, trim_hi)) break;
        trim_hi = prev;
    }
    if (trim_hi <= l_lo || out.len >= ec.max_runs) return;
    const line_w = if (trim_hi == l_hi) raw_w else nonnegF32(raw_w - ((l_hi - trim_hi) as f32) * space_w);
    const span_len = trim_hi - l_lo;
    if (span_len <= MAX_TEXT_PROBE_BYTES && !(line_w > ec.max_run_dp)) {
        const screen_w = ec.rw0 * ec.zoom;
        if (!(ec.rw0 > 1.0) || !(line_h > 1.0) || !isDrawableScreenSize(screen_w, line_h * ec.zoom_y)) return;
        if (ec.clip.has_clip && !spanHitsClip(ec.rx0 * ec.zoom, screen_w, ec.clip.x0, ec.clip.x1)) return;
        out.push(TextRun{
            rect: [ec.rx0, line_y, ec.rw0, line_h],
            clip: ec.tr.clip,
            byte_off: l_lo as u32,
            byte_len: span_len as u32,
            size_milli: ec.tr.size_milli,
            face: ec.tr.face,
            align_bits: ec.tr.align_bits,
            rgba: ec.tr.rgba,
            shift: ec.tr.shift,
            loose: ec.tr.loose,
            fade_y: ec.tr.fade_y,
        })?;
        return;
    }
    emitLineChunks(ec, bytes, l_lo, trim_hi, line_y, line_h, cache, out)?;
}

fn clearRunLinePitch(tr: TextRun): TextRun {
    const flags: u8 = RUN_CLIP_INDEX | RUN_BANDED;
    if ((tr.align_bits & flags) != flags) return tr;
    const raw_style: u32 = @bitCast(tr.clip[1]);
    const kept: u32 = raw_style & 0x0007_FFFF;
    return TextRun{
        rect: tr.rect, clip: [tr.clip[0], @bitCast(kept), tr.clip[2], tr.clip[3]],
        byte_off: tr.byte_off, byte_len: tr.byte_len, size_milli: tr.size_milli,
        face: tr.face, align_bits: tr.align_bits, rgba: tr.rgba,
        shift: tr.shift, loose: tr.loose, fade_y: tr.fade_y,
    };
}

pub fn isLocaleMarkerRun(tr: TextRun): bool {
    if (tr.size_milli != 0 || tr.rgba[3] != 0 || tr.align_bits != 0 || tr.face != 0 || tr.byte_len == 0) {
        return false;
    }
    const m0: u32 = @bitCast(tr.clip[0]);
    const m2: u32 = @bitCast(tr.clip[2]);
    const m3: u32 = @bitCast(tr.clip[3]);
    return m0 == RUN_LOCALE_MAGIC && m2 > 0 && m3 == 0;
}

struct LocaleMarkerSpan {
    text_off: usize = 0,
    text_len: usize = 0,
    loc_off: u32 = 0,
    loc_len: u32 = 0,
}

fn localeMarkerSpan(tr: TextRun, n_bytes: usize): LocaleMarkerSpan? {
    if (!isLocaleMarkerRun(tr)) return null;
    const loc_off: usize = tr.byte_off as usize;
    const loc_len: usize = tr.byte_len as usize;
    if (loc_off > n_bytes || loc_len > n_bytes - loc_off) return null;
    const t_off_u32: u32 = @bitCast(tr.clip[1]);
    const t_len_u32: u32 = @bitCast(tr.clip[2]);
    const text_off: usize = t_off_u32 as usize;
    const text_len: usize = t_len_u32 as usize;
    if (text_off > n_bytes || text_len > n_bytes - text_off) return null;
    return LocaleMarkerSpan{ text_off: text_off, text_len: text_len, loc_off: tr.byte_off, loc_len: tr.byte_len };
}

fn ensureExpandedPrefix(runs: []const TextRun, upto: usize, max_runs: usize, expanded: *bool, out: *ManagedVec<TextRun>): void ! RaiiColError {
    if (expanded.*) return;
    expanded.* = true;
    let j: usize = 0;
    while (j < upto && out.len < max_runs) : (j += 1) {
        if (hasDrawableScreenRect(runs[j]) || isLocaleMarkerRun(runs[j])) out.push(runs[j])?;
    }
}

/// Expands wrapped `TextRun`s and overwide single-line runs into contiguous single-line runs in `out`.
pub fn expandSingleLineRunsWith(
    t: HostText, probe: HostTextProbe, runs: []const TextRun, bytes: []const u8,
    clips: []const ClipRect, max_run_dp: f32, max_runs: usize,
    out: *ManagedVec<TextRun>, alloc: std.mem.Allocator,
): bool ! RaiiColError {
    let unused = OwnedBytes.init(alloc);
    return expandFrameRunsWith(t, probe, runs, bytes, clips, max_run_dp, max_runs, false, out, *unused);
}

/// Expands wrapped, overwide, untrimmed-pitch, and ellipsized `TextRun`s into `out` (and `frame_bytes`
/// when ellipsization appends UTF-8 `…` strings). Returns `false` when no run required expansion.
pub fn expandFrameRunsWith(
    t: HostText, probe: HostTextProbe, runs: []const TextRun, bytes: []const u8,
    clips: []const ClipRect, max_run_dp: f32, max_runs: usize, ellipsize: bool,
    out: *ManagedVec<TextRun>, frame_bytes: *OwnedBytes,
): bool ! RaiiColError {
    frame_bytes.clearRetainingCapacity();
    out.clearRetainingCapacity();
    if (!isFiniteF32(max_run_dp) || !(max_run_dp > 0.0) || runs.len == 0) return false;
    if (max_runs == 0) return true;
    let expanded = false;
    const n_bytes = bytes.len;
    let has_cached_lh = false;
    let cached_face: u8 = 0;
    let cached_size_milli: u16 = 0;
    let cached_line_h: f32 = 0.0;
    let baseline: f32 = 0.0;
    let i: usize = 0;
    while (i < runs.len) : (i += 1) {
        if (expanded && out.len >= max_runs) break;
        let tr = runs[i];
        const r_lo: usize = tr.byte_off as usize;
        const r_len: usize = tr.byte_len as usize;
        if (!hasDrawableScreenRect(tr)) {
            if (expanded && isLocaleMarkerRun(tr)) out.push(tr)?;
            continue;
        }
        const rc = tr.rect;
        const sc_xy = presentationScaleXy(tr);
        const zoom = sc_xy.kx;
        const zoom_y = sc_xy.ky;
        const rx0 = rc[0] / zoom;
        let ry0 = rc[1] / zoom_y;
        const rw0 = rc[2] / zoom;
        let rh0 = rc[3] / zoom_y;
        const drawable = tr.size_milli != 0 && r_len > 0 && r_lo <= n_bytes && r_len <= n_bytes - r_lo
            && r_lo + r_len <= 0xFFFF_FFFF && tr.rgba[3] != 0
            && finite4(rx0, ry0, rw0, rh0) && rw0 > 1.0 && rh0 > 1.0;
        if (!drawable) {
            if (expanded) out.push(tr)?;
            continue;
        }
        const size_pt: f32 = (tr.size_milli as f32) / 64.0;
        const flags: u8 = RUN_CLIP_INDEX | RUN_BANDED;
        const style_bits: u32 = if ((tr.align_bits & flags) == flags) @bitCast(tr.clip[1]) else 0;
        const pitch: f32 = (((style_bits >> 19) & 4095) as f32) / 16.0;
        const face: u32 = (tr.face as u32) | (style_bits & 0x7FF00);
        const mc = MeasureCtx{ t: t, probe: probe, size_pt: size_pt, sc: size_pt / 13.0, face: face };
        let sx: f32 = if (isFiniteF32(tr.shift[0])) tr.shift[0] else 0.0;
        let sy: f32 = if (isFiniteF32(tr.shift[1])) tr.shift[1] else 0.0;
        const r_hi = r_lo + r_len;
        let cache = SpanCache{};
        if (textRunIsWrapped(tr.align_bits, size_pt, rh0)) {
            ensureExpandedPrefix(runs, i, max_runs, *expanded, out)?;
            if (out.len >= max_runs) break;
            const clip = resolveRunClipBounds(tr, clips, sx, sy);
            if (!clip.valid) continue;
            if (clip.has_clip && !spanHitsClip(rc[0], rc[2], clip.x0, clip.x1)) continue;
            let line_h: f32 = 0.0;
            if (has_cached_lh && cached_face == tr.face && cached_size_milli == tr.size_milli) {
                line_h = cached_line_h;
            } else {
                const resolved = txaResolvePtProbe(probe, t, mc.size_pt, mc.sc, tr.face);
                line_h = txaLineH(resolved, mc.sc);
                baseline = txaInk(resolved, mc.sc, 0.0, 1).base;
                has_cached_lh = false;
                if (resolved.host || t.handle == 0) {
                    has_cached_lh = true;
                    cached_face = tr.face;
                    cached_size_milli = tr.size_milli;
                    cached_line_h = line_h;
                }
            }
            const screen_h = line_h * zoom_y;
            if (!(isFiniteF32(line_h) && line_h > 1.0) || !isDrawableScreenSize(rc[2], screen_h)) continue;
            const step = if (pitch > 0.0) pitch else line_h;
            const trimmed = (style_bits & 0x8000_0000) == 0;
            const inset = if (trimmed) 0.0 else lineInset(step, line_h, baseline);
            if (clip.has_clip && inset >= 0.0 && !(rc[1] < clip.y1)) continue;
            const start = out.len;
            const ec_tr = if (pitch > 0.0) clearRunLinePitch(tr) else tr;
            const ec = EmitRunCtx{
                mc: mc, tr: ec_tr, rx0: rx0, rw0: rw0, zoom: zoom, zoom_y: zoom_y,
                clip: clip, max_run_dp: max_run_dp, max_runs: max_runs,
            };
            let cur = wrapCursorNew(mc, bytes, r_lo, r_hi, nonnegF32(rw0), *cache);
            const space_w = cur.space_w;
            let line_idx: u64 = 0;
            const bottom = ry0 + rh0 + 0.5;
            while (line := wrapCursorNext(*cur, mc, bytes, *cache)) {
                const line_y = ry0 + inset + (line_idx as f32) * step;
                line_idx += 1;
                const end_y = if (trimmed) (line_y + line_h) else (ry0 + (line_idx as f32) * step);
                const screen_y = line_y * zoom_y;
                if (end_y > bottom || (clip.has_clip && !(screen_y < clip.y1))) break;
                if (clip.has_clip && !(screen_y + screen_h > clip.y0)) continue;
                emitWrappedLine(ec, bytes, line.lo, line.hi, line.width, space_w, line_y, line_h, *cache, out)?;
                if (out.len >= max_runs) break;
            }
            scaleChunks(out, start, zoom, zoom_y, rx0, ry0);
            continue;
        }
        // Single-line untrimmed leading adjustment
        if ((style_bits & 0x8000_0000) != 0 && pitch > 0.0) {
            const resolved = txaResolvePtProbe(probe, t, mc.size_pt, mc.sc, tr.face);
            const ink = txaInk(resolved, mc.sc, 0.0, 1);
            if ((tr.align_bits & RUN_TRIM_CAP) == 0 || !(ink.cap > 0.0)) {
                ensureExpandedPrefix(runs, i, max_runs, *expanded, out)?;
                if (out.len >= max_runs) break;
                const dy = (rh0 - pitch) * 0.5 + lineInset(pitch, ink.h, ink.base);
                rh0 = ink.h;
                if (zoom == zoom_y && zoom != 1.0 && tr.loose == 0.0) {
                    const rest_y = rc[1] + dy;
                    sy += dy * (zoom_y - 1.0);
                    ry0 = rest_y / zoom_y;
                    tr.rect = [rc[0], rest_y, rc[2], rh0 * zoom_y];
                    tr.shift = [sx, sy];
                } else {
                    ry0 += dy;
                    tr.rect = [rc[0], ry0 * zoom_y, rc[2], rh0 * zoom_y];
                }
                tr = clearRunLinePitch(tr);
                if (!hasDrawableScreenRect(tr)) continue;
            }
        }
        const long = r_len > MAX_TEXT_PROBE_BYTES;
        const width: f32 = if (long) 0.0 else hostMeasureCached(mc, bytes, r_lo, r_hi, *cache);
        if (ellipsize && rw0 > 20.0 && (long || width > rw0 + 1.0)) {
            const clip = resolveRunClipBounds(tr, clips, sx, sy);
            if (!rectHitsClip(clip, tr.rect)) {
                ensureExpandedPrefix(runs, i, max_runs, *expanded, out)?;
                if (out.len >= max_runs) break;
                continue;
            }
            const wf = if (long) fitWordLineBounded(mc, bytes, r_lo, r_hi, rw0, *cache) else WordLineFit{ end: r_hi, width: width };
            const dots: [3]u8 = [0xE2, 0x80, 0xA6];
            const dot_w = hostMeasureSpanChecked(mc, dots[0..3], 0, 3).width;
            if (dot_w <= rw0 && (wf.end < r_hi || wf.width > rw0 + 1.0)) {
                ensureExpandedPrefix(runs, i, max_runs, *expanded, out)?;
                if (out.len >= max_runs) break;
                const room = rw0 - dot_w;
                const cut_fit = fitWordLineBounded(mc, bytes, r_lo, r_hi, room, *cache);
                const stop = if (cut_fit.width > room) r_lo else cut_fit.end;
                const kept_w = if (cut_fit.width > room) 0.0 else cut_fit.width;
                const ell_len = (stop - r_lo) + 3;
                const fits_one = ell_len <= MAX_TEXT_PROBE_BYTES && kept_w + dot_w <= max_run_dp;
                if (!fits_one && clip.has_clip && !spanHitsClip(ry0 * zoom_y, rh0 * zoom_y, clip.y0, clip.y1)) continue;
                if (frame_bytes.len == 0) frame_bytes.appendSlice(bytes)?;
                const at = frame_bytes.len;
                if (at + ell_len > 0xFFFF_FFFF) continue;
                frame_bytes.appendSlice(bytes[r_lo..stop])?;
                frame_bytes.appendSlice(dots[0..3])?;
                const hi = frame_bytes.len;
                const before = out.len;
                if (fits_one) {
                    out.push(TextRun{
                        rect: tr.rect, clip: tr.clip, byte_off: at as u32, byte_len: ell_len as u32,
                        size_milli: tr.size_milli, face: tr.face, align_bits: tr.align_bits,
                        rgba: tr.rgba, shift: tr.shift, loose: tr.loose, fade_y: tr.fade_y,
                    })?;
                } else {
                    const start = out.len;
                    const ec = EmitRunCtx{
                        mc: mc, tr: tr, rx0: rx0, rw0: rw0, zoom: zoom, zoom_y: zoom_y,
                        clip: clip, max_run_dp: max_run_dp, max_runs: max_runs,
                    };
                    emitLineChunks(ec, frame_bytes.asSlice(), at, hi, ry0, rh0, *cache, out)?;
                    scaleChunks(out, start, zoom, zoom_y, rx0, ry0);
                }
                if (out.len > before && i > 0 && before > 0) {
                    if (lm := localeMarkerSpan(runs[i - 1], n_bytes)) {
                        if (lm.text_off == r_lo && lm.text_len == r_len) {
                            out.asMutSlice()[before - 1] = localeMarkerRun(at as u32, ell_len as u32, lm.loc_off, lm.loc_len);
                        }
                    }
                }
                continue;
            }
        }
        const needs_chunk = long || width > max_run_dp;
        if (!needs_chunk) {
            if (expanded) out.push(tr)?;
            continue;
        }
        ensureExpandedPrefix(runs, i, max_runs, *expanded, out)?;
        if (out.len >= max_runs) break;
        const clip = resolveRunClipBounds(tr, clips, sx, sy);
        if (!rectHitsClip(clip, tr.rect) || (clip.has_clip && !spanHitsClip(ry0 * zoom_y, rh0 * zoom_y, clip.y0, clip.y1))) continue;
        const start = out.len;
        const ec = EmitRunCtx{
            mc: mc, tr: tr, rx0: rx0, rw0: rw0, zoom: zoom, zoom_y: zoom_y,
            clip: clip, max_run_dp: max_run_dp, max_runs: max_runs,
        };
        emitLineChunks(ec, bytes, r_lo, r_hi, ry0, rh0, *cache, out)?;
        scaleChunks(out, start, zoom, zoom_y, rx0, ry0);
    }
    return expanded;
}

// --- Cross-Frame Measurement Memo (`HostMemo` / `HostProbe` from `host/layout.blood`) ---

pub const HOST_MEMO_MAX_BYTES: usize = 96;

pub enum LayoutSource {
    Host: HostText,
    Outline: OutlineText,

    fn eql(other: LayoutSource): bool {
        switch (_) {
            .Host ha => switch (other) {
                .Host hb => return ha.handle == hb.handle && ha.fontset_rev == hb.fontset_rev && ha.fallback_adv == hb.fallback_adv,
                else => return false,
            },
            .Outline oa => switch (other) {
                .Outline ob => return oa.eqlBits(ob),
                else => return false,
            },
        }
    }
}

pub struct HostProbe {
    font: Font = Font{},
    has_width: bool = false,
    width: f32 = 0.0,
    ink: GlyphMetrics = GlyphMetrics{},
    len: u32 = 0,
    bytes: [96]u8 = [0; 96],
}

fn optF32Match(has_a: bool, a: f32, b: f32?): bool {
    if (vb := b) return has_a && a == vb;
    return !has_a;
}

/// Cross-frame probe cache keyed by `(font, optional wrap width, exact UTF-8 bytes <= 96)`.
pub struct HostMemo {
    source: HostText? = null,
    outline: OutlineText? = null,
    entries: ManagedVec<HostProbe>,
    limit: usize = 1024,
    next: usize = 1024,
    active: bool = false,

    static fn init(alloc: std.mem.Allocator, cap: usize): HostMemo {
        const lim: usize = if (cap < 1024) cap else 1024;
        return HostMemo{
            entries: ManagedVec<HostProbe>.init(alloc),
            limit: lim,
            next: lim,
            active: false,
        };
    }

    fn combinedSource(): LayoutSource? {
        if (h := _.source) {
            return if (_.outline != null) null else LayoutSource{ .Host = h };
        }
        if (o := _.outline) return LayoutSource{ .Outline = o };
        return null;
    }

    fn activeSource(): LayoutSource? {
        if (!_.active) return null;
        return _.combinedSource();
    }

    fn beginHost(*_, text: HostText): void ! RaiiColError {
        let same = false;
        if (cur := _.combinedSource()) {
            same = cur.eql(LayoutSource{ .Host = text });
        }
        if (!same) {
            _.entries.clearRetainingCapacity();
            if (_.limit > _.entries.capacity()) _.entries.reserve(_.limit)?;
            _.source = text;
            _.outline = null;
        }
        _.active = true;
        _.next = 0;
    }

    fn beginOutline(*_, text: OutlineText) {
        let same = false;
        if (cur := _.combinedSource()) {
            same = cur.eql(LayoutSource{ .Outline = text });
        }
        if (!same) {
            _.entries.clearRetainingCapacity();
            _.source = null;
            _.outline = text;
        }
        _.active = true;
        _.next = _.limit;
    }

    fn endHost(*_) {
        _.active = false;
        _.next = _.limit;
    }

    fn find(slot: usize, bytes: []const u8, font: Font, width: f32?): GlyphMetrics? {
        const es = _.entries.asSlice();
        if (slot < es.len && (es[slot].len as usize) == bytes.len
            && es[slot].font.eql(font)
            && optF32Match(es[slot].has_width, es[slot].width, width)
            && std.mem.eql(u8, es[slot].bytes[0..bytes.len], bytes))
        {
            return es[slot].ink;
        }
        return null;
    }

    fn record(*_, slot: usize, bytes: []const u8, font: Font, width: f32?, ink: GlyphMetrics): void ! RaiiColError {
        if (bytes.len > HOST_MEMO_MAX_BYTES) return;
        let item = HostProbe{
            font: font,
            has_width: width != null,
            width: if (w := width) w else 0.0,
            ink: ink,
            len: bytes.len as u32,
        };
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) { item.bytes[i] = bytes[i]; }
        if (slot < _.entries.len) {
            _.entries.asMutSlice()[slot] = item;
        } else {
            _.entries.push(item)?;
        }
    }

    fn deinit(*_) { _.entries.deinit(); }
    ~init() { _.deinit(); }
}
