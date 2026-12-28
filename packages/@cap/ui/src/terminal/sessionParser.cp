// Origin: Ported from _ref/blood/pkg/ui/terminal/session.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Complete VT500/xterm Paul Williams state-machine parser, incremental UTF-8 decoder,
// CSI/SGR/DEC-private/OSC/DCS dispatchers (including ?1049 alt screen, ?2004 bracketed paste,
// ?2026 sync output, ?25 cursor, OSC-8 hyperlinks, OSC-52 base64 clipboard, OSC-133 prompt marks,
// Kitty keyboard stack), and VT snapshot serializer for workspace detach/reattach.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { decodeStandardSlice } from "cap:base64";
import { encodeUtf8 } from "cap:unicode";
import {
    ATTR_BLINK, ATTR_BOLD, ATTR_DIM, ATTR_HIDDEN, ATTR_ITALIC, ATTR_OVERLINE, ATTR_REVERSE,
    ATTR_STRIKE, ATTR_UNDERCURL, ATTR_UNDERLINE, COLOR_TAG_ANSI, COLOR_TAG_PALETTE, COLOR_TAG_RGB,
    PackedColor,
} from "../tokens/index.cp";
import { CursorShape, Rgb, parseOscColorSpec } from "./theme.cp";
import { KittyFlags, ModifyOtherKeys } from "./input.cp";
import { PromptMarkKind, decodeOscCwdInto, parseOsc133Payload } from "./shellHooks.cp";
import {
    ActiveScreen, LineSize, UnderlineStyle, VtEvent, VtEventKind, VtTerminal,
} from "./sessionState.cp";

// ============================================================================
// Parser State Machine & Parameter Buffers
// ============================================================================

pub const MAX_CSI_PARAMS: usize = 16;
pub const MAX_OSC_BYTES: usize = 16_384;
pub const MAX_DCS_BYTES: usize = 16_384;

pub enum ParserState: u8 {
    Ground = 0,
    Escape = 1,
    EscapeIntermediate = 2,
    CsiEntry = 3,
    CsiParam = 4,
    CsiIntermediate = 5,
    CsiIgnore = 6,
    DcsEntry = 7,
    DcsParam = 8,
    DcsIntermediate = 9,
    DcsPassthrough = 10,
    DcsIgnore = 11,
    OscString = 12,
    SosPmApcString = 13,
}

/// CSI parameter collector supporting semicolon params and colon subparameters (e.g. `4:3`, `38:2::R:G:B`).
pub struct CsiParams {
    vals: [16]u32 = [0; 16],
    has_val: [16]bool = [false; 16],
    sub_count: [16]u8 = [0; 16],
    sub_vals: [64]u32 = [0; 64], // 16 * 4 subparams
    count: usize = 0,
    in_sub: bool = false,

    fn reset(*_) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            _.vals[i] = 0;
            _.has_val[i] = false;
            _.sub_count[i] = 0;
        }
        let j: usize = 0;
        while (j < 64) : (j += 1) {
            _.sub_vals[j] = 0;
        }
        _.count = 0;
        _.in_sub = false;
    }

    fn pushDigit(*_, d: u8) {
        if (_.count == 0) _.count = 1;
        const idx = _.count - 1;
        if (idx >= MAX_CSI_PARAMS) return;
        if (!_.in_sub) {
            _.has_val[idx] = true;
            const cur = _.vals[idx];
            _.vals[idx] = if (cur > 65535) 65535 else (cur * 10 + (d as u32));
        } else {
            const sc = _.sub_count[idx];
            if (sc > 0 && sc <= 4) {
                const slot = idx * 4 + ((sc - 1) as usize);
                const cur = _.sub_vals[slot];
                _.sub_vals[slot] = if (cur > 65535) 65535 else (cur * 10 + (d as u32));
            }
        }
    }

    fn nextParam(*_) {
        if (_.count == 0) _.count = 1;
        if (_.count < MAX_CSI_PARAMS) _.count += 1;
        _.in_sub = false;
    }

    fn nextSubparam(*_) {
        if (_.count == 0) _.count = 1;
        const idx = _.count - 1;
        if (idx >= MAX_CSI_PARAMS) return;
        _.in_sub = true;
        if (_.sub_count[idx] < 4) {
            _.sub_count[idx] += 1;
        }
    }

    fn getOr(idx: usize, default_val: u32): u32 {
        if (idx >= _.count || !_.has_val[idx]) return default_val;
        return _.vals[idx];
    }

    fn getNonZero(idx: usize, default_val: u32): u32 {
        const v = _.getOr(idx, default_val);
        return if (v == 0) default_val else v;
    }

    fn sub(idx: usize, sub_idx: usize): u32 {
        if (idx >= MAX_CSI_PARAMS || sub_idx >= (_.sub_count[idx] as usize)) return 0;
        return _.sub_vals[idx * 4 + sub_idx];
    }
}

/// Incremental VT500/xterm parser state (holds UTF-8 partial sequence + CSI/OSC/DCS accumulators).
pub struct VtParser {
    state: ParserState = ParserState.Ground,
    params: CsiParams = CsiParams{},
    private_prefix: u8 = 0,
    intermediate: u8 = 0,
    osc_buf: OwnedBytes,
    dcs_buf: OwnedBytes,
    osc_esc_pending: bool = false,
    dcs_esc_pending: bool = false,
    utf8_buf: [4]u8 = [0; 4],
    utf8_len: u8 = 0,
    utf8_need: u8 = 0,
    last_printed_cp: u32 = 0,

    static fn init(alloc: std.mem.Allocator): VtParser {
        return VtParser{
            osc_buf: OwnedBytes.init(alloc),
            dcs_buf: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.osc_buf.~init();
        _.dcs_buf.~init();
    }

    fn reset(*_) {
        _.state = ParserState.Ground;
        _.params.reset();
        _.private_prefix = 0;
        _.intermediate = 0;
        _.osc_buf.clearRetainingCapacity();
        _.dcs_buf.clearRetainingCapacity();
        _.osc_esc_pending = false;
        _.dcs_esc_pending = false;
        _.utf8_len = 0;
        _.utf8_need = 0;
    }

    fn isGround(): bool {
        return _.state == ParserState.Ground && _.utf8_need == 0;
    }
}

// ============================================================================
// Sync-Output Lookahead Scanner (DEC ?2026h Detection)
// ============================================================================

/// Fast pre-scan detecting whether `data` may enable DEC 2026 synchronized output (`CSI ? 2026 h`).
pub fn mayEnableSyncOutput(parser: VtParser, data: []const u8): bool {
    if (parser.state != ParserState.Ground) return true;
    const pat = "\x1b[?2026h";
    if (data.len < pat.len) return false;
    let i: usize = 0;
    while (i + pat.len <= data.len) : (i += 1) {
        if (data[i] == 0x1B && std.mem.eql(u8, data[i..i + pat.len], pat)) return true;
    }
    return false;
}

// ============================================================================
// Main Streaming Parser Entry (`feedVtBytes`)
// ============================================================================

/// Feeds arbitrary streaming terminal bytes into `term` via `parser` at monotonic timestamp `now_ns`.
pub fn feedVtBytes(term: *VtTerminal, parser: *VtParser, data: []const u8, now_ns: u64): void ! RaiiColError {
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        const b = data[i];

        // Handle active OSC string accumulation (terminated by BEL 0x07 or ST ESC \).
        if (parser.state == ParserState.OscString) {
            if (parser.osc_esc_pending) {
                parser.osc_esc_pending = false;
                if (b == 92) { // '\'
                    dispatchOsc(term, parser.osc_buf.asSlice(), true, now_ns)?;
                    parser.osc_buf.clearRetainingCapacity();
                    parser.state = ParserState.Ground;
                    continue;
                }
                // Aborted ESC inside OSC starts a new Escape sequence.
                parser.osc_buf.clearRetainingCapacity();
                parser.state = ParserState.Escape;
                handleEscapeByte(term, parser, b)?;
                continue;
            }
            if (b == 0x07) {
                dispatchOsc(term, parser.osc_buf.asSlice(), false, now_ns)?;
                parser.osc_buf.clearRetainingCapacity();
                parser.state = ParserState.Ground;
                continue;
            }
            if (b == 0x1B) {
                parser.osc_esc_pending = true;
                continue;
            }
            if (b == 0x18 || b == 0x1A) {
                parser.osc_buf.clearRetainingCapacity();
                parser.state = ParserState.Ground;
                continue;
            }
            if (parser.osc_buf.length() < MAX_OSC_BYTES) {
                parser.osc_buf.appendByte(b)?;
            }
            continue;
        }

        // Handle DCS passthrough (terminated by ST ESC \).
        if (parser.state == ParserState.DcsPassthrough) {
            if (parser.dcs_esc_pending) {
                parser.dcs_esc_pending = false;
                if (b == 92) {
                    dispatchDcs(term, parser.dcs_buf.asSlice())?;
                    parser.dcs_buf.clearRetainingCapacity();
                    parser.state = ParserState.Ground;
                    continue;
                }
                parser.dcs_buf.clearRetainingCapacity();
                parser.state = ParserState.Escape;
                handleEscapeByte(term, parser, b)?;
                continue;
            }
            if (b == 0x1B) { parser.dcs_esc_pending = true; continue; }
            if (b == 0x18 || b == 0x1A) {
                parser.dcs_buf.clearRetainingCapacity();
                parser.state = ParserState.Ground;
                continue;
            }
            if (parser.dcs_buf.length() < MAX_DCS_BYTES) {
                parser.dcs_buf.appendByte(b)?;
            }
            continue;
        }

        // Handle SOS/PM/APC string ignore until ST.
        if (parser.state == ParserState.SosPmApcString) {
            if (parser.dcs_esc_pending) {
                parser.dcs_esc_pending = false;
                if (b == 92) { parser.state = ParserState.Ground; continue; }
            }
            if (b == 0x1B) parser.dcs_esc_pending = true;
            if (b == 0x18 || b == 0x1A) parser.state = ParserState.Ground;
            continue;
        }

        // Anywhere C0 cancel / ESC transitions.
        if (b == 0x18 || b == 0x1A) {
            parser.utf8_len = 0;
            parser.utf8_need = 0;
            parser.state = ParserState.Ground;
            continue;
        }
        if (b == 0x1B) {
            parser.utf8_len = 0;
            parser.utf8_need = 0;
            parser.params.reset();
            parser.private_prefix = 0;
            parser.intermediate = 0;
            parser.state = ParserState.Escape;
            continue;
        }

        switch (parser.state) {
            .Ground => {
                if (parser.utf8_need > 0) {
                    if ((b & 0xC0) == 0x80) {
                        parser.utf8_buf[parser.utf8_len as usize] = b;
                        parser.utf8_len += 1;
                        if (parser.utf8_len == parser.utf8_need) {
                            const cp = std.unicode.utf8Decode(parser.utf8_buf[0..parser.utf8_len as usize]) catch 0xFFFD;
                            parser.utf8_len = 0;
                            parser.utf8_need = 0;
                            printCodepoint(term, parser, cp)?;
                        }
                        continue;
                    }
                    // Invalid continuation: emit replacement and reprocess current byte.
                    parser.utf8_len = 0;
                    parser.utf8_need = 0;
                    printCodepoint(term, parser, 0xFFFD)?;
                }

                if (b < 0x20 || b == 0x7F) {
                    executeC0(term, b)?;
                } else if (b < 0x80) {
                    printCodepoint(term, parser, b as u32)?;
                } else if ((b & 0xE0) == 0xC0) {
                    parser.utf8_buf[0] = b; parser.utf8_len = 1; parser.utf8_need = 2;
                } else if ((b & 0xF0) == 0xE0) {
                    parser.utf8_buf[0] = b; parser.utf8_len = 1; parser.utf8_need = 3;
                } else if ((b & 0xF8) == 0xF0) {
                    parser.utf8_buf[0] = b; parser.utf8_len = 1; parser.utf8_need = 4;
                } else {
                    printCodepoint(term, parser, 0xFFFD)?;
                }
            },
            .Escape => { handleEscapeByte(term, parser, b)?; },
            .EscapeIntermediate => {
                if (b >= 0x20 && b <= 0x2F) {
                    parser.intermediate = b;
                } else if (b >= 0x30 && b <= 0x7E) {
                    dispatchEscIntermediate(term, parser.intermediate, b);
                    parser.state = ParserState.Ground;
                } else if (b < 0x20) {
                    executeC0(term, b)?;
                } else {
                    parser.state = ParserState.Ground;
                }
            },
            .CsiEntry => {
                if (b < 0x20) { executeC0(term, b)?; continue; }
                if (b >= 0x3C && b <= 0x3F) {
                    parser.private_prefix = b;
                    parser.state = ParserState.CsiParam;
                } else if (b >= 0x30 && b <= 0x39) {
                    parser.params.pushDigit(b - 48);
                    parser.state = ParserState.CsiParam;
                } else if (b == 59) {
                    parser.params.nextParam();
                    parser.state = ParserState.CsiParam;
                } else if (b == 58) {
                    parser.params.nextSubparam();
                    parser.state = ParserState.CsiParam;
                } else if (b >= 0x20 && b <= 0x2F) {
                    parser.intermediate = b;
                    parser.state = ParserState.CsiIntermediate;
                } else if (b >= 0x40 && b <= 0x7E) {
                    dispatchCsi(term, parser, b)?;
                    parser.state = ParserState.Ground;
                } else {
                    parser.state = ParserState.Ground;
                }
            },
            .CsiParam => {
                if (b < 0x20) { executeC0(term, b)?; continue; }
                if (b >= 0x30 && b <= 0x39) {
                    parser.params.pushDigit(b - 48);
                } else if (b == 59) {
                    parser.params.nextParam();
                } else if (b == 58) {
                    parser.params.nextSubparam();
                } else if (b >= 0x20 && b <= 0x2F) {
                    parser.intermediate = b;
                    parser.state = ParserState.CsiIntermediate;
                } else if (b >= 0x40 && b <= 0x7E) {
                    dispatchCsi(term, parser, b)?;
                    parser.state = ParserState.Ground;
                } else if (b >= 0x3C && b <= 0x3F) {
                    parser.state = ParserState.CsiIgnore;
                } else {
                    parser.state = ParserState.Ground;
                }
            },
            .CsiIntermediate => {
                if (b < 0x20) { executeC0(term, b)?; continue; }
                if (b >= 0x20 && b <= 0x2F) {
                    parser.intermediate = b;
                } else if (b >= 0x40 && b <= 0x7E) {
                    dispatchCsi(term, parser, b)?;
                    parser.state = ParserState.Ground;
                } else {
                    parser.state = ParserState.CsiIgnore;
                }
            },
            .CsiIgnore => {
                if (b >= 0x40 && b <= 0x7E) parser.state = ParserState.Ground;
            },
            .DcsEntry, .DcsParam, .DcsIntermediate, .DcsIgnore => {
                if (b >= 0x40 && b <= 0x7E) {
                    parser.dcs_buf.clearRetainingCapacity();
                    parser.dcs_buf.appendByte(b)?;
                    parser.state = ParserState.DcsPassthrough;
                }
            },
            else => { parser.state = ParserState.Ground; },
        }
    }
}

fn printCodepoint(term: *VtTerminal, parser: *VtParser, cp: u32): void ! RaiiColError {
    const autowrap = term.modes.autowrap;
    const insert_m = term.modes.insert_mode;
    const rec_sb = !term.isAltScreen();
    let sc = term.activeScreenMut();
    sc.writeCodepoint(cp, autowrap, insert_m, rec_sb, *term.graphemes)?;
    parser.last_printed_cp = cp;
    term.dirty = true;
    term.generation += 1;
}

fn executeC0(term: *VtTerminal, b: u8): void ! RaiiColError {
    if (b == 0x07) { // BEL
        term.events.push(VtEvent.bell(term.alloc))?;
        return;
    }
    if (b == 0x08) { // BS
        let sc = term.activeScreenMut();
        sc.pending_wrap = false;
        if (sc.cursor_col > 0) sc.cursor_col -= 1;
        term.dirty = true;
        return;
    }
    if (b == 0x09) { // HT
        let sc = term.activeScreenMut();
        sc.pending_wrap = false;
        let next = sc.cursor_col + 1;
        const stops = sc.tab_stops.asSlice();
        while (next < sc.cols && next < stops.len && !stops[next]) : (next += 1) {}
        sc.cursor_col = if (next < sc.cols) next else (sc.cols - 1);
        term.dirty = true;
        return;
    }
    if (b == 0x0A || b == 0x0B || b == 0x0C) { // LF / VT / FF
        const rec_sb = !term.isAltScreen();
        let sc = term.activeScreenMut();
        sc.lineFeed(rec_sb)?;
        if (term.modes.newline_mode) sc.cursor_col = 0;
        term.dirty = true;
        term.generation += 1;
        return;
    }
    if (b == 0x0D) { // CR
        let sc = term.activeScreenMut();
        sc.pending_wrap = false;
        sc.cursor_col = 0;
        term.dirty = true;
        return;
    }
}

fn handleEscapeByte(term: *VtTerminal, parser: *VtParser, b: u8): void ! RaiiColError {
    if (b == 91) { // '[' -> CSI
        parser.params.reset();
        parser.private_prefix = 0;
        parser.intermediate = 0;
        parser.state = ParserState.CsiEntry;
        return;
    }
    if (b == 93) { // ']' -> OSC
        parser.osc_buf.clearRetainingCapacity();
        parser.osc_esc_pending = false;
        parser.state = ParserState.OscString;
        return;
    }
    if (b == 80) { // 'P' -> DCS
        parser.dcs_buf.clearRetainingCapacity();
        parser.dcs_esc_pending = false;
        parser.state = ParserState.DcsEntry;
        return;
    }
    if (b == 88 || b == 94 || b == 95) { // SOS / PM / APC
        parser.dcs_esc_pending = false;
        parser.state = ParserState.SosPmApcString;
        return;
    }
    if (b >= 0x20 && b <= 0x2F) {
        parser.intermediate = b;
        parser.state = ParserState.EscapeIntermediate;
        return;
    }
    // Single-byte ESC commands.
    if (b == 55) { // ESC 7 DECSC
        term.saveCursor();
    } else if (b == 56) { // ESC 8 DECRC
        term.restoreCursor();
    } else if (b == 68) { // ESC D IND
        const rec_sb = !term.isAltScreen();
        term.activeScreenMut().lineFeed(rec_sb)?;
    } else if (b == 69) { // ESC E NEL
        const rec_sb = !term.isAltScreen();
        let sc = term.activeScreenMut();
        sc.cursor_col = 0;
        sc.lineFeed(rec_sb)?;
    } else if (b == 72) { // ESC H HTS
        let sc = term.activeScreenMut();
        if (sc.cursor_col < sc.tab_stops.length()) {
            sc.tab_stops.asMutSlice()[sc.cursor_col] = true;
        }
    } else if (b == 77) { // ESC M RI
        term.activeScreenMut().reverseIndex();
    } else if (b == 61) { // ESC = DECKPAM
        term.modes.app_keypad = true;
    } else if (b == 62) { // ESC > DECKPNM
        term.modes.app_keypad = false;
    } else if (b == 99) { // ESC c RIS
        term.hardReset()?;
    }
    term.dirty = true;
    term.generation += 1;
    parser.state = ParserState.Ground;
}

fn dispatchEscIntermediate(term: *VtTerminal, inter: u8, final_b: u8) {
    if (inter == 35) { // '#' DECDHL / DECDWL / DECALN
        let sc = term.activeScreenMut();
        if (final_b == 51) sc.screen_meta.asMutSlice()[sc.cursor_row].line_size = LineSize.DoubleHeightTop
        else if (final_b == 52) sc.screen_meta.asMutSlice()[sc.cursor_row].line_size = LineSize.DoubleHeightBottom
        else if (final_b == 53) sc.screen_meta.asMutSlice()[sc.cursor_row].line_size = LineSize.Single
        else if (final_b == 54) sc.screen_meta.asMutSlice()[sc.cursor_row].line_size = LineSize.DoubleWidth
        else if (final_b == 56) {
            // DECALN: fill screen with 'E'.
            let r: usize = 0;
            while (r < sc.rows) : (r += 1) {
                let row_sl = sc.screenRowMut(r);
                let c: usize = 0;
                while (c < row_sl.len) : (c += 1) {
                    row_sl[c].codepoint = 69;
                }
                sc.screen_meta.asMutSlice()[r].dirty = true;
            }
        }
        term.dirty = true;
        term.generation += 1;
    }
}

// ============================================================================
// CSI Dispatcher (Cursor, Erase, Edit, SGR, DEC Private Modes, Kitty, DSR/DA)
// ============================================================================

fn dispatchCsi(term: *VtTerminal, parser: *VtParser, fin: u8): void ! RaiiColError {
    const p = parser.params;
    const pref = parser.private_prefix;
    const inter = parser.intermediate;

    // Kitty Keyboard Protocol (`CSI > flags u`, `CSI < n u`, `CSI = flags ; mode u`, `CSI ? u`).
    if (fin == 117 && (pref == 62 || pref == 60 || pref == 61 || pref == 63)) {
        if (pref == 62) {
            const flags = KittyFlags.fromBits((p.getOr(0, 0) & 0x1F) as u8);
            term.activeScreenMut().pushKittyFlags(flags);
        } else if (pref == 60) {
            term.activeScreenMut().popKittyFlags(p.getNonZero(0, 1) as usize);
        } else if (pref == 61) {
            const flags = KittyFlags.fromBits((p.getOr(0, 0) & 0x1F) as u8);
            term.activeScreenMut().setKittyFlags(flags, p.getNonZero(1, 1));
        } else if (pref == 63) {
            let reply = OwnedBytes.init(term.alloc);
            reply.appendFmt("\x1b[?{d}u", .{term.kittyFlags().bits()})?;
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, reply.asSlice())?)?;
        }
        return;
    }

    // DEC Private Modes (`CSI ? ... h / l`).
    if (pref == 63 && (fin == 104 || fin == 108)) {
        const enable = fin == 104;
        const cnt = if (p.count == 0) 1 else p.count;
        let idx: usize = 0;
        while (idx < cnt) : (idx += 1) {
            applyDecPrivateMode(term, p.getOr(idx, 0), enable)?;
        }
        return;
    }

    // Xterm `modifyOtherKeys` (`CSI > 4 ; Ps m`).
    if (pref == 62 && fin == 109) {
        if (p.getOr(0, 0) == 4) {
            const lvl = p.getOr(1, 0);
            if (lvl == 1) term.modes.modify_other_keys = ModifyOtherKeys.Other
            else if (lvl >= 2) term.modes.modify_other_keys = ModifyOtherKeys.All
            else term.modes.modify_other_keys = ModifyOtherKeys.Off;
        }
        return;
    }

    // DA2 (`CSI > c`).
    if (pref == 62 && fin == 99) {
        term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, "\x1b[>65;1;1c")?)?;
        return;
    }

    // DECSCUSR (`CSI Ps SP q`) & DECSTR (`CSI ! p`).
    if (inter == 32 && fin == 113) {
        const ps = p.getOr(0, 0);
        let sc = term.activeScreenMut();
        sc.cursor_shape = CursorShape.fromDecscusr(ps);
        sc.cursor_blink = CursorShape.blinkFromDecscusr(ps);
        term.dirty = true;
        return;
    }
    if (inter == 33 && fin == 112) {
        term.softReset();
        return;
    }

    if (pref != 0) return;

    if (fin == 109) { // SGR
        applySgr(term, p);
        term.dirty = true;
        term.generation += 1;
        return;
    }
    if (fin == 104 || fin == 108) { // SM / RM (ANSI modes)
        const enable = fin == 104;
        const cnt = if (p.count == 0) 1 else p.count;
        let k: usize = 0;
        while (k < cnt) : (k += 1) {
            const m = p.getOr(k, 0);
            if (m == 4) term.modes.insert_mode = enable
            else if (m == 8) term.modes.bidi_implicit = enable
            else if (m == 20) term.modes.newline_mode = enable;
        }
        term.dirty = true;
        term.generation += 1;
        return;
    }
    if (fin == 115) { term.saveCursor(); return; }
    if (fin == 117) { term.restoreCursor(); term.dirty = true; term.generation += 1; return; }
    if (fin == 98) { // REP
        if (parser.last_printed_cp >= 32) {
            const n: usize = p.getNonZero(0, 1) as usize;
            const capped = if (n > 4096) 4096 else n;
            let k: usize = 0;
            while (k < capped) : (k += 1) {
                printCodepoint(term, parser, parser.last_printed_cp)?;
            }
        }
        return;
    }
    if (fin == 110) { // DSR
        const q = p.getOr(0, 0);
        if (q == 5) {
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, "\x1b[0n")?)?;
        } else if (q == 6) {
            const cur_r = term.activeScreen().cursor_row;
            const cur_c = term.activeScreen().cursor_col;
            let reply = OwnedBytes.init(term.alloc);
            reply.appendFmt("\x1b[{d};{d}R", .{ cur_r + 1, cur_c + 1 })?;
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, reply.asSlice())?)?;
        }
        return;
    }
    if (fin == 99) { // DA1
        if (p.getOr(0, 0) == 0) {
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, "\x1b[?65;1;4;6;9;15;18;22;52c")?)?;
        }
        return;
    }
    if (fin == 116) { // XTWINOPS
        const op = p.getOr(0, 0);
        if (op == 18) {
            const sz = term.size();
            let reply = OwnedBytes.init(term.alloc);
            reply.appendFmt("\x1b[8;{d};{d}t", .{ sz.rows, sz.cols })?;
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, reply.asSlice())?)?;
        } else if (op == 22) {
            term.history.pushTitle()?;
        } else if (op == 23) {
            const changed = term.history.popTitle()?;
            if (changed) {
                term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.TitleChanged, term.history.title())?)?;
            }
        }
        return;
    }

    const origin_mode = term.modes.origin_mode;
    const rec_sb = !term.isAltScreen();
    {
        let sc = term.activeScreenMut();
        if (fin == 65) { // CUU
            const n: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            const min_r = if (sc.cursor_row >= sc.scroll_top) sc.scroll_top else 0;
            sc.cursor_row = if (sc.cursor_row > min_r + n) (sc.cursor_row - n) else min_r;
        } else if (fin == 66 || fin == 101) { // CUD / VPR
            const n: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            const max_r = if (sc.cursor_row <= sc.scroll_bottom) sc.scroll_bottom else (sc.rows - 1);
            sc.cursor_row = if (sc.cursor_row + n < max_r) (sc.cursor_row + n) else max_r;
        } else if (fin == 67 || fin == 97) { // CUF / HPR
            const n: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            sc.cursor_col = if (sc.cursor_col + n < sc.cols) (sc.cursor_col + n) else (sc.cols - 1);
        } else if (fin == 68) { // CUB
            const n: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            sc.cursor_col = if (sc.cursor_col > n) (sc.cursor_col - n) else 0;
        } else if (fin == 69) { // CNL
            const n: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            sc.cursor_col = 0;
            sc.cursor_row = if (sc.cursor_row + n < sc.rows) (sc.cursor_row + n) else (sc.rows - 1);
        } else if (fin == 70) { // CPL
            const n: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            sc.cursor_col = 0;
            sc.cursor_row = if (sc.cursor_row > n) (sc.cursor_row - n) else 0;
        } else if (fin == 71 || fin == 96) { // CHA / HPA
            const col1: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            sc.cursor_col = if (col1 - 1 < sc.cols) (col1 - 1) else (sc.cols - 1);
        } else if (fin == 72 || fin == 102) { // CUP / HVP
            const r1: usize = p.getNonZero(0, 1) as usize;
            const c1: usize = p.getNonZero(1, 1) as usize;
            sc.pending_wrap = false;
            const base_r = if (origin_mode) sc.scroll_top else 0;
            const lim_r = if (origin_mode) sc.scroll_bottom else (sc.rows - 1);
            const tgt_r = base_r + (r1 - 1);
            sc.cursor_row = if (tgt_r <= lim_r) tgt_r else lim_r;
            sc.cursor_col = if (c1 - 1 < sc.cols) (c1 - 1) else (sc.cols - 1);
        } else if (fin == 100) { // VPA
            const r1: usize = p.getNonZero(0, 1) as usize;
            sc.pending_wrap = false;
            sc.cursor_row = if (r1 - 1 < sc.rows) (r1 - 1) else (sc.rows - 1);
        } else if (fin == 74) { // ED
            sc.eraseInDisplay(p.getOr(0, 0));
        } else if (fin == 75) { // EL
            sc.eraseInLine(p.getOr(0, 0));
        } else if (fin == 88) { // ECH
            sc.eraseChars(p.getNonZero(0, 1) as usize);
        } else if (fin == 64) { // ICH
            sc.insertChars(p.getNonZero(0, 1) as usize);
        } else if (fin == 80) { // DCH
            sc.deleteChars(p.getNonZero(0, 1) as usize);
        } else if (fin == 76) { // IL
            if (sc.cursor_row >= sc.scroll_top && sc.cursor_row <= sc.scroll_bottom) {
                sc.scrollDownRegion(sc.cursor_row, sc.scroll_bottom, p.getNonZero(0, 1) as usize);
            }
        } else if (fin == 77) { // DL
            if (sc.cursor_row >= sc.scroll_top && sc.cursor_row <= sc.scroll_bottom) {
                sc.scrollUpRegion(sc.cursor_row, sc.scroll_bottom, p.getNonZero(0, 1) as usize, false)?;
            }
        } else if (fin == 83) { // SU
            sc.scrollUpRegion(sc.scroll_top, sc.scroll_bottom, p.getNonZero(0, 1) as usize, rec_sb)?;
        } else if (fin == 84) { // SD
            sc.scrollDownRegion(sc.scroll_top, sc.scroll_bottom, p.getNonZero(0, 1) as usize);
        } else if (fin == 114) { // DECSTBM
            const top1: usize = p.getNonZero(0, 1) as usize;
            const bot1: usize = p.getNonZero(1, sc.rows as u32) as usize;
            const t = if (top1 - 1 < sc.rows) (top1 - 1) else (sc.rows - 1);
            const b = if (bot1 - 1 < sc.rows) (bot1 - 1) else (sc.rows - 1);
            if (t < b) {
                sc.scroll_top = t;
                sc.scroll_bottom = b;
                sc.cursor_row = if (origin_mode) t else 0;
                sc.cursor_col = 0;
                sc.pending_wrap = false;
            }
        } else if (fin == 103) { // TBC
            const mode = p.getOr(0, 0);
            if (mode == 0 && sc.cursor_col < sc.tab_stops.length()) {
                sc.tab_stops.asMutSlice()[sc.cursor_col] = false;
            } else if (mode == 3) {
                let ci: usize = 0;
                while (ci < sc.tab_stops.length()) : (ci += 1) { sc.tab_stops.asMutSlice()[ci] = false; }
            }
        }
    }
    term.dirty = true;
    term.generation += 1;
}

fn applyDecPrivateMode(term: *VtTerminal, mode: u32, enable: bool): void ! RaiiColError {
    if (mode == 1) { term.modes.app_cursor = enable; }
    else if (mode == 5) { term.modes.reverse_video = enable; term.dirty = true; }
    else if (mode == 6) {
        term.modes.origin_mode = enable;
        let sc = term.activeScreenMut();
        sc.cursor_row = if (enable) sc.scroll_top else 0;
        sc.cursor_col = 0;
        sc.pending_wrap = false;
    } else if (mode == 7) { term.modes.autowrap = enable; }
    else if (mode == 9 || mode == 1000 || mode == 1002 || mode == 1003) {
        term.modes.setMouseTrackingBit(mode, enable);
    } else if (mode == 1005 || mode == 1006 || mode == 1015 || mode == 1016) {
        term.modes.setMouseEncodingBit(mode, enable);
    } else if (mode == 25) { term.modes.cursor_visible = enable; term.dirty = true; }
    else if (mode == 47 || mode == 1047) {
        if (enable) term.enterAltScreen(false, mode == 1047) else term.leaveAltScreen(false);
    } else if (mode == 1048) {
        if (enable) term.saveCursor() else term.restoreCursor();
    } else if (mode == 1049) {
        if (enable) term.enterAltScreen(true, true) else term.leaveAltScreen(true);
    } else if (mode == 1004) { term.modes.focus_events = enable; }
    else if (mode == 1007) { term.modes.alt_scroll = enable; }
    else if (mode == 2004) { term.modes.bracketed_paste = enable; }
    else if (mode == 2026) { term.modes.sync_output = enable; }
    else if (mode == 2027) { term.modes.grapheme_cluster = enable; }
    else if (mode == 2031) { term.modes.color_scheme_reports = enable; }
    else if (mode == 2048) { term.modes.in_band_resize = enable; }
    else if (mode == 9001) { term.modes.win32_input = enable; }
    else if (mode == 80) { term.modes.sixel_display = enable; }
    term.generation += 1;
}

fn applySgr(term: *VtTerminal, p: CsiParams) {
    let sc = term.activeScreenMut();
    if (p.count == 0) {
        sc.resetPen();
        return;
    }
    let i: usize = 0;
    while (i < p.count) {
        const v = p.getOr(i, 0);
        if (v == 0) { sc.resetPen(); }
        else if (v == 1) { sc.pen_attrs |= ATTR_BOLD; }
        else if (v == 2) { sc.pen_attrs |= ATTR_DIM; }
        else if (v == 3) { sc.pen_attrs |= ATTR_ITALIC; }
        else if (v == 4) {
            const sub = if (p.sub_count[i] > 0) p.sub(i, 0) else 1;
            if (sub == 0) {
                sc.pen_attrs &= ~(ATTR_UNDERLINE | ATTR_UNDERCURL);
                sc.pen_ul_style = UnderlineStyle.None;
            } else if (sub == 3) {
                sc.pen_attrs |= ATTR_UNDERCURL;
                sc.pen_attrs &= ~ATTR_UNDERLINE;
                sc.pen_ul_style = UnderlineStyle.Curly;
            } else {
                sc.pen_attrs |= ATTR_UNDERLINE;
                sc.pen_attrs &= ~ATTR_UNDERCURL;
                sc.pen_ul_style = if (sub == 2) UnderlineStyle.Double
                    else if (sub == 4) UnderlineStyle.Dotted
                    else if (sub == 5) UnderlineStyle.Dashed
                    else UnderlineStyle.Single;
            }
        } else if (v == 5 || v == 6) { sc.pen_attrs |= ATTR_BLINK; }
        else if (v == 7) { sc.pen_attrs |= ATTR_REVERSE; }
        else if (v == 8) { sc.pen_attrs |= ATTR_HIDDEN; }
        else if (v == 9) { sc.pen_attrs |= ATTR_STRIKE; }
        else if (v == 21) { sc.pen_attrs |= ATTR_UNDERLINE; sc.pen_ul_style = UnderlineStyle.Double; }
        else if (v == 22) { sc.pen_attrs &= ~(ATTR_BOLD | ATTR_DIM); }
        else if (v == 23) { sc.pen_attrs &= ~ATTR_ITALIC; }
        else if (v == 24) { sc.pen_attrs &= ~(ATTR_UNDERLINE | ATTR_UNDERCURL); sc.pen_ul_style = UnderlineStyle.None; }
        else if (v == 25) { sc.pen_attrs &= ~ATTR_BLINK; }
        else if (v == 27) { sc.pen_attrs &= ~ATTR_REVERSE; }
        else if (v == 28) { sc.pen_attrs &= ~ATTR_HIDDEN; }
        else if (v == 29) { sc.pen_attrs &= ~ATTR_STRIKE; }
        else if (v == 53) { sc.pen_attrs |= ATTR_OVERLINE; }
        else if (v == 55) { sc.pen_attrs &= ~ATTR_OVERLINE; }
        else if (v >= 30 && v <= 37) { sc.pen_fg = PackedColor.ansi((v - 30) as u8); }
        else if (v == 39) { sc.pen_fg = PackedColor.defaultColor(); }
        else if (v >= 40 && v <= 47) { sc.pen_bg = PackedColor.ansi((v - 40) as u8); }
        else if (v == 49) { sc.pen_bg = PackedColor.defaultColor(); }
        else if (v >= 90 && v <= 97) { sc.pen_fg = PackedColor.ansi((v - 90 + 8) as u8); }
        else if (v >= 100 && v <= 107) { sc.pen_bg = PackedColor.ansi((v - 100 + 8) as u8); }
        else if (v == 59) { sc.pen_ul = PackedColor.defaultColor(); }
        else if (v == 38 || v == 48 || v == 58) {
            let color_val: PackedColor? = null;
            if (p.sub_count[i] >= 2) {
                const mode = p.sub(i, 0);
                if (mode == 5) {
                    color_val = PackedColor.indexed((p.sub(i, 1) & 0xFF) as u8);
                } else if (mode == 2 && p.sub_count[i] >= 4) {
                    const r = (p.sub(i, 1) & 0xFF) as u8;
                    const g = (p.sub(i, 2) & 0xFF) as u8;
                    const b = (p.sub(i, 3) & 0xFF) as u8;
                    color_val = PackedColor.rgb(r, g, b);
                }
            } else if (i + 2 < p.count && p.getOr(i + 1, 0) == 5) {
                color_val = PackedColor.indexed((p.getOr(i + 2, 0) & 0xFF) as u8);
                i += 2;
            } else if (i + 4 < p.count && p.getOr(i + 1, 0) == 2) {
                const r = (p.getOr(i + 2, 0) & 0xFF) as u8;
                const g = (p.getOr(i + 3, 0) & 0xFF) as u8;
                const b = (p.getOr(i + 4, 0) & 0xFF) as u8;
                color_val = PackedColor.rgb(r, g, b);
                i += 4;
            }
            if (cv := color_val) {
                if (v == 38) sc.pen_fg = cv
                else if (v == 48) sc.pen_bg = cv
                else sc.pen_ul = cv;
            }
        }
        i += 1;
    }
}

// ============================================================================
// OSC & DCS Dispatchers
// ============================================================================

fn formatOscColorReply(alloc: std.mem.Allocator, cmd: u32, c: Rgb, use_st: bool): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    const r16: u16 = ((c.r as u16) << 8) | (c.r as u16);
    const g16: u16 = ((c.g as u16) << 8) | (c.g as u16);
    const b16: u16 = ((c.b as u16) << 8) | (c.b as u16);
    if (use_st) {
        out.appendFmt("\x1b]{d};rgb:{x:0>4}/{x:0>4}/{x:0>4}\x1b\\", .{ cmd, r16, g16, b16 })?;
    } else {
        out.appendFmt("\x1b]{d};rgb:{x:0>4}/{x:0>4}/{x:0>4}\x07", .{ cmd, r16, g16, b16 })?;
    }
    ok = true;
    return out;
}

fn dispatchOsc(term: *VtTerminal, raw: []const u8, use_st: bool, now_ns: u64): void ! RaiiColError {
    if (raw.len == 0) return;
    let semi: usize = 0;
    while (semi < raw.len && raw[semi] != 59) : (semi += 1) {}
    let cmd: u32 = 0;
    let di: usize = 0;
    while (di < semi) : (di += 1) {
        if (raw[di] < 48 || raw[di] > 57) return;
        cmd = cmd * 10 + ((raw[di] - 48) as u32);
        if (cmd > 99_999) return;
    }
    const body = if (semi < raw.len) raw[semi + 1..] else &.{};

    if (cmd == 0 || cmd == 1 || cmd == 2) {
        const changed = term.history.setTitle(body, cmd == 0 || cmd == 2, cmd == 0 || cmd == 1)?;
        if (changed) {
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.TitleChanged, term.history.title())?)?;
        }
        return;
    }
    if (cmd == 7) {
        let decoded = OwnedBytes.init(term.alloc);
        const valid = decodeOscCwdInto(body, *decoded)?;
        if (valid) {
            const changed = term.history.setCwd(decoded.asSlice())?;
            if (changed) {
                term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.CwdChanged, term.history.cwd())?)?;
            }
        }
        return;
    }
    if (cmd == 9 && body.len >= 2 && body[0] == 57 && body[1] == 59) {
        let decoded = OwnedBytes.init(term.alloc);
        const valid = decodeOscCwdInto(body[2..], *decoded)?;
        if (valid) {
            const changed = term.history.setCwd(decoded.asSlice())?;
            if (changed) {
                term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.CwdChanged, term.history.cwd())?)?;
            }
        }
        return;
    }
    if (cmd == 8) {
        let s2: usize = 0;
        while (s2 < body.len && body[s2] != 59) : (s2 += 1) {}
        if (s2 >= body.len) return;
        const params = body[0..s2];
        const uri = body[s2 + 1..];
        const link_id = term.hyperlinks.intern(params, uri)?;
        term.activeScreenMut().pen_hyperlink_id = link_id;
        return;
    }
    if (cmd == 133) {
        if (ev := parseOsc133Payload(body)) {
            const sc = term.activeScreen();
            const abs_r = sc.absCursorRow();
            const col: u64 = sc.cursor_col as u64;
            term.history.recordMark(ev, abs_r, col, now_ns)?;
            let meta_mut = term.activeScreenMut().screen_meta.asMutSlice();
            if (sc.cursor_row < meta_mut.len) {
                meta_mut[sc.cursor_row].prompt_mark = ev.kind;
            }
            term.events.push(VtEvent{
                kind: VtEventKind.PromptMark,
                payload: OwnedBytes.init(term.alloc),
                prompt_ev: ev,
            })?;
        }
        return;
    }
    if (cmd == 10 || cmd == 11 || cmd == 12 || cmd == 17 || cmd == 19) {
        if (std.mem.eql(u8, body, "?")) {
            const rgb = if (cmd == 10) term.palette.fg()
                else if (cmd == 11) term.palette.bg()
                else if (cmd == 12) term.palette.cursor()
                else if (cmd == 17) (term.palette.sel_bg_override ?? term.palette.bg())
                else (term.palette.sel_fg_override ?? term.palette.fg());
            let reply = formatOscColorReply(term.alloc, cmd, rgb, use_st)?;
            term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ReplyBytes, reply.asSlice())?)?;
        } else if (rgb := parseOscColorSpec(body)) {
            if (cmd == 10) term.palette.fg_override = rgb
            else if (cmd == 11) term.palette.bg_override = rgb
            else if (cmd == 12) term.palette.cursor_override = rgb
            else if (cmd == 17) {
                term.palette.sel_bg_override = rgb;
                term.events.push(VtEvent{ kind: VtEventKind.SelectionBgChanged, payload: OwnedBytes.init(term.alloc), color: rgb })?;
            } else if (cmd == 19) {
                term.palette.sel_fg_override = rgb;
                term.events.push(VtEvent{ kind: VtEventKind.SelectionFgChanged, payload: OwnedBytes.init(term.alloc), color: rgb })?;
            }
            term.dirty = true;
            term.generation += 1;
        }
        return;
    }
    if (cmd == 104) { term.palette.resetAllColors(); term.dirty = true; return; }
    if (cmd == 110) { term.palette.fg_override = null; term.dirty = true; return; }
    if (cmd == 111) { term.palette.bg_override = null; term.dirty = true; return; }
    if (cmd == 112) { term.palette.cursor_override = null; term.dirty = true; return; }
    if (cmd == 117) {
        term.palette.sel_bg_override = null;
        term.events.push(VtEvent{ kind: VtEventKind.SelectionBgChanged, payload: OwnedBytes.init(term.alloc), color: null })?;
        return;
    }
    if (cmd == 119) {
        term.palette.sel_fg_override = null;
        term.events.push(VtEvent{ kind: VtEventKind.SelectionFgChanged, payload: OwnedBytes.init(term.alloc), color: null })?;
        return;
    }
    if (cmd == 4) {
        let s2: usize = 0;
        while (s2 < body.len && body[s2] != 59) : (s2 += 1) {}
        if (s2 == 0 || s2 >= body.len) return;
        let idx_val: u32 = 0;
        let k: usize = 0;
        while (k < s2) : (k += 1) {
            if (body[k] < 48 || body[k] > 57) return;
            idx_val = idx_val * 10 + ((body[k] - 48) as u32);
            if (idx_val > 255) return;
        }
        const spec = body[s2 + 1..];
        if (rgb := parseOscColorSpec(spec)) {
            term.palette.setColor(idx_val as u8, rgb);
            term.dirty = true;
            term.generation += 1;
        }
        return;
    }
    if (cmd == 52) {
        let s2: usize = 0;
        while (s2 < body.len && body[s2] != 59) : (s2 += 1) {}
        if (s2 >= body.len) return;
        const sel = body[0..s2];
        const b64 = body[s2 + 1..];
        if (sel.len == 0 || std.mem.eql(u8, sel, "c")) {
            if (b64.len == 0) {
                term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ClipboardCopy, &.{})?)?;
                return;
            }
            if (!std.mem.eql(u8, b64, "?") && b64.len <= MAX_OSC_BYTES) {
                let decoded = OwnedBytes.init(term.alloc);
                decoded.reserve((b64.len * 3) / 4 + 4)?;
                const dst = decoded.buf[0..decoded.buf.len];
                const dec_n = decodeStandardSlice(b64, dst) catch return;
                if (std.unicode.utf8ValidateSlice(dst[0..dec_n])) {
                    term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.ClipboardCopy, dst[0..dec_n])?)?;
                }
            }
        }
        return;
    }
    if (cmd == 1337) {
        if (std.mem.startsWith(u8, body, "CurrentDir=")) {
            let decoded = OwnedBytes.init(term.alloc);
            const valid = decodeOscCwdInto(body[11..], *decoded)?;
            if (valid) {
                const changed = term.history.setCwd(decoded.asSlice())?;
                if (changed) {
                    term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.CwdChanged, term.history.cwd())?)?;
                }
            }
            return;
        }
        term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.OscExt, raw)?)?;
    }
}

fn dispatchDcs(term: *VtTerminal, raw: []const u8): void ! RaiiColError {
    if (raw.len == 0) return;
    if (raw[0] == 112) { // tmux control mode `DCS 1000 p`
        term.events.push(VtEvent.withPayload(term.alloc, VtEventKind.TmuxControl, raw[1..])?)?;
    }
}

// ============================================================================
// VT Snapshot Serializer (For Workspace Detach / Reattach)
// ============================================================================

/// Encodes non-default terminal modes + Kitty keyboard flags + OSC 17/19 overrides into a VT stream.
pub fn encodeModeRestoreVt(alloc: std.mem.Allocator, term: VtTerminal): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    const m = term.modes;
    if (m.app_cursor) out.appendSlice("\x1b[?1h")?;
    if (m.app_keypad) out.appendSlice("\x1b=")?;
    if (m.insert_mode) out.appendSlice("\x1b[4h")?;
    if (!m.bidi_implicit) out.appendSlice("\x1b[8l")?;
    if (m.sixel_display) out.appendSlice("\x1b[?80h")?;
    if (m.newline_mode) out.appendSlice("\x1b[20h")?;
    if (m.focus_events) out.appendSlice("\x1b[?1004h")?;
    if (m.bracketed_paste) out.appendSlice("\x1b[?2004h")?;
    if (!m.alt_scroll) out.appendSlice("\x1b[?1007l")?;
    if (!m.grapheme_cluster) out.appendSlice("\x1b[?2027l")?;
    if (m.color_scheme_reports) out.appendSlice("\x1b[?2031h")?;
    if (m.in_band_resize) out.appendSlice("\x1b[?2048h")?;
    if (m.win32_input) out.appendSlice("\x1b[?9001h")?;
    if (m.reverse_video) out.appendSlice("\x1b[?5h")?;
    if (m.hasMouseTrackingBit(9)) out.appendSlice("\x1b[?9h")?;
    if (m.hasMouseTrackingBit(1000)) out.appendSlice("\x1b[?1000h")?;
    if (m.hasMouseTrackingBit(1002)) out.appendSlice("\x1b[?1002h")?;
    if (m.hasMouseTrackingBit(1003)) out.appendSlice("\x1b[?1003h")?;
    if (m.hasMouseEncodingBit(1005)) out.appendSlice("\x1b[?1005h")?;
    if (m.hasMouseEncodingBit(1006)) out.appendSlice("\x1b[?1006h")?;
    if (m.hasMouseEncodingBit(1015)) out.appendSlice("\x1b[?1015h")?;
    if (m.hasMouseEncodingBit(1016)) out.appendSlice("\x1b[?1016h")?;
    if (m.modify_other_keys == ModifyOtherKeys.Other) out.appendSlice("\x1b[>4;1m")?
    else if (m.modify_other_keys == ModifyOtherKeys.All) out.appendSlice("\x1b[>4;2m")?;
    const kf = term.kittyFlags().bits();
    if (kf != 0) out.appendFmt("\x1b[={d};1u", .{kf})?;
    if (bg := term.palette.sel_bg_override) {
        out.appendFmt("\x1b]17;#{x:0>2}{x:0>2}{x:0>2}\x1b\\", .{ bg.r, bg.g, bg.b })?;
    }
    if (fg := term.palette.sel_fg_override) {
        out.appendFmt("\x1b]19;#{x:0>2}{x:0>2}{x:0>2}\x1b\\", .{ fg.r, fg.g, fg.b })?;
    }
    ok = true;
    return out;
}

/// Formats up to `max_rows` trailing rows of `term.primary` as a replayable VT/ANSI stream.
pub fn formatTerminalVt(alloc: std.mem.Allocator, term: VtTerminal, max_rows: usize): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    const sc = term.primary;
    const total = sc.totalRows();
    const start_row = if (total > max_rows) (total - max_rows) else 0;
    let prev_attrs: u16 = 0;
    let prev_fg = PackedColor.defaultColor();
    let prev_bg = PackedColor.defaultColor();

    let r = start_row;
    while (r < total) : (r += 1) {
        if (r > start_row) {
            const prev_m = sc.rowMetaAt(r - 1) ?? { break; };
            if (!prev_m.wrapped) out.appendSlice("\r\n")?;
        }
        const cells = sc.rowCellsAt(r);
        let used = cells.len;
        const cur_m = sc.rowMetaAt(r) ?? { break; };
        if (!cur_m.wrapped) {
            while (used > 0 && cells[used - 1].isBlank()) : (used -= 1) {}
        }
        let c: usize = 0;
        while (c < used) : (c += 1) {
            const cell = cells[c];
            if (cell.isWideCont()) continue;
            if (cell.attrs != prev_attrs || !cell.fg.eql(prev_fg) || !cell.bg.eql(prev_bg)) {
                out.appendSlice("\x1b[0")?;
                if ((cell.attrs & ATTR_BOLD) != 0) out.appendSlice(";1")?;
                if ((cell.attrs & ATTR_DIM) != 0) out.appendSlice(";2")?;
                if ((cell.attrs & ATTR_ITALIC) != 0) out.appendSlice(";3")?;
                if ((cell.attrs & ATTR_UNDERLINE) != 0) out.appendSlice(";4")?;
                if ((cell.attrs & ATTR_REVERSE) != 0) out.appendSlice(";7")?;
                if ((cell.attrs & ATTR_STRIKE) != 0) out.appendSlice(";9")?;
                appendPackedColorSgr(cell.fg, true, *out)?;
                appendPackedColorSgr(cell.bg, false, *out)?;
                out.appendByte(109)?;
                prev_attrs = cell.attrs;
                prev_fg = cell.fg;
                prev_bg = cell.bg;
            }
            if (cell.grapheme_id != 0) {
                out.appendSlice(term.graphemes.sliceOf(cell.grapheme_id))?;
            } else {
                let u8_buf: [4]u8 = [0; 4];
                const n = encodeUtf8(cell.codepoint, u8_buf[0..4]) catch 0;
                out.appendSlice(u8_buf[0..n])?;
            }
        }
    }
    if (prev_attrs != 0 || !prev_fg.isDefault() || !prev_bg.isDefault()) {
        out.appendSlice("\x1b[0m")?;
    }
    ok = true;
    return out;
}

fn appendPackedColorSgr(c: PackedColor, is_fg: bool, out: *OwnedBytes): void ! RaiiColError {
    const tag = c.tag();
    if (tag == COLOR_TAG_ANSI) {
        const idx = (c.raw & 0x0F) as u32;
        if (is_fg) {
            if (idx < 8) out.appendFmt(";{d}", .{30 + idx})? else out.appendFmt(";{d}", .{90 + idx - 8})?;
        } else {
            if (idx < 8) out.appendFmt(";{d}", .{40 + idx})? else out.appendFmt(";{d}", .{100 + idx - 8})?;
        }
    } else if (tag == COLOR_TAG_PALETTE) {
        const code: u32 = if (is_fg) 38 else 48;
        out.appendFmt(";{d};5;{d}", .{ code, c.raw & 0xFF })?;
    } else if (tag == COLOR_TAG_RGB) {
        const code: u32 = if (is_fg) 38 else 48;
        const r = (c.raw >> 16) & 0xFF;
        const g = (c.raw >> 8) & 0xFF;
        const b = c.raw & 0xFF;
        out.appendFmt(";{d};2;{d};{d};{d}", .{ code, r, g, b })?;
    }
}
