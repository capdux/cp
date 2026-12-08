// packages/regress/src/vm.cp — Bytecode compiler, iterative backtracking VM, and high-level Regex API (mirrors regress::emit, classicalbacktrack, api)
const std = @import("std");
import {
    Interval,
    intervalsContain,
} from "./codepointset.cp";
import {
    Flags,
    Range,
    Match,
    CompileError,
    CompileErrorKind,
    NamedGroupEntry,
    MAX_CAPTURES,
} from "./types.cp";
import {
    decodeUtf8At,
    decodeUtf8Prev,
    foldCodePoint,
    charsEqualICase,
    isLineTerminator,
    isWordChar,
    isAsciiDigitCp,
    isWhitespaceCp,
} from "./unicode.cp";
import {
    lookupUnicodeProperty,
} from "./unicodetables.cp";
import {
    IrId,
    IrKind,
    IrNode,
    IrArena,
    BuiltinClassKind,
    AnchorKind,
    LookaroundKind,
} from "./ir.cp";
import {
    parseRegex,
} from "./parse.cp";

/// Maximum backtrack steps before aborting pathological expressions.
pub const MAX_BACKTRACK_STEPS: usize = 500000;

/// Maximum zero-width loop guard slots per compiled pattern.
pub const MAX_LOOP_SLOTS: usize = 32;

/// Bytecode instruction opcode (mirrors `regress::insn::Insn`).
pub enum Opcode {
    Match,
    Char,
    Any,
    Bracket,
    UnicodeProp,
    BuiltinClass,
    Jump,
    Split,
    BeginCapture,
    EndCapture,
    BackRef,
    Anchor,
    WordBoundary,
    Lookaround,
    MarkLoopPos,
    CheckLoopProgress,
}

/// Single compiled bytecode instruction.
pub struct Insn {
    pub op: Opcode,
    pub cp: u32,
    pub icase: bool,
    pub invert: bool,
    pub target1: usize,
    pub target2: usize,
    pub groupIdx: usize,
    pub bracketId: usize,
    pub slot: usize,
    pub builtinClass: BuiltinClassKind,
    pub anchorKind: AnchorKind,
    pub lookaroundKind: LookaroundKind,
    pub propName: []const u8,

    pub static fn init(op: Opcode): Insn {
        return Insn {
            op: op,
            cp: 0,
            icase: false,
            invert: false,
            target1: 0,
            target2: 0,
            groupIdx: 0,
            bracketId: 0,
            slot: 0,
            builtinClass: .Digit,
            anchorKind: .StartOfLine,
            lookaroundKind: .PosAhead,
            propName: "",
        };
    }
}

/// Compiled regular expression (mirrors `regress::Regex`).
pub struct Regex {
    pub ir: IrArena,
    pub insns: std.ArrayListUnmanaged(Insn),
    pub startChar: u32?,
    pub loopSlots: usize,
    pub allocator: std.mem.Allocator,

    /// Compile a pattern with default flags (`""`).
    pub static fn new(pattern: []const u8, allocator: std.mem.Allocator): RegexCompileResult {
        return Regex.withFlags(pattern, Flags.defaultFlags(), allocator);
    }

    /// Compile a pattern with JS flags string (e.g. `"ims"`, `"u"`).
    pub static fn withFlagsStr(pattern: []const u8, flagsStr: []const u8, allocator: std.mem.Allocator): RegexCompileResult {
        const flags = Flags.fromStr(flagsStr) orelse {
            return RegexCompileResult.fail(CompileError.init(.InvalidFlags, "invalid regex flags", 0));
        };
        return Regex.withFlags(pattern, flags, allocator);
    }

    /// Compile a pattern with explicit `Flags`.
    pub static fn withFlags(pattern: []const u8, flags: Flags, allocator: std.mem.Allocator): RegexCompileResult {
        const parsed = parseRegex(pattern, flags, allocator);
        if (e := parsed.err) return RegexCompileResult.fail(e);
        let ir = parsed.arena orelse {
            return RegexCompileResult.fail(CompileError.init(.OutOfMemory, "failed to allocate IR", 0));
        };

        let insns = std.ArrayListUnmanaged(Insn).empty;
        let emitter = BytecodeEmitter {
            ir: &ir,
            insns: &insns,
            allocator: allocator,
            loopSlots: 0,
        };

        if (!emitter.emitNode(ir.root)) {
            insns.deinit(allocator);
            ir.deinit();
            return RegexCompileResult.fail(CompileError.init(.OutOfMemory, "failed to emit bytecode", 0));
        }
        insns.append(allocator, Insn.init(.Match)) catch {
            insns.deinit(allocator);
            ir.deinit();
            return RegexCompileResult.fail(CompileError.init(.OutOfMemory, "failed to emit Match", 0));
        };

        const sc = ir.requiredStartChar();
        return RegexCompileResult.ok(Regex {
            ir: ir,
            insns: insns,
            startChar: sc,
            loopSlots: emitter.loopSlots,
            allocator: allocator,
        });
    }

    pub fn deinit(*_) {
        _.insns.deinit(_.allocator);
        _.ir.deinit();
    }

    /// Return the number of capturing groups (excluding group 0).
    pub fn groupCount(): usize {
        return _.ir.groupCount;
    }

    /// Return the named capture group table.
    pub fn namedGroups(): []const NamedGroupEntry {
        return _.ir.namedGroups.items;
    }

    /// Returns true if the regex matches anywhere in `text`.
    pub fn isMatch(text: []const u8): bool {
        return _.find(text) != null;
    }

    /// Find the first match in `text`.
    pub fn find(text: []const u8): Match? {
        return _.findFrom(text, 0);
    }

    /// Find the first match in `text` starting at or after byte offset `startPos`.
    pub fn findFrom(text: []const u8, startPos: usize): Match? {
        if (startPos > text.len) return null;
        let pos = startPos;
        while (true) {
            // Fast start-char skip optimization
            if (reqCp := _.startChar) {
                if (reqCp < 0x80) {
                    const reqByte: u8 = @intCast(reqCp);
                    while (pos < text.len and text[pos] != reqByte) {
                        pos += 1;
                    }
                    if (pos >= text.len) return null;
                }
            }

            if (m := _.execAt(text, pos, 0)) {
                return m;
            }
            if (pos >= text.len) break;
            const decChar = decodeUtf8At(text, pos) orelse break;
            pos += decChar.len;
        }
        return null;
    }

    /// Find all non-overlapping matches in `text`, appending them to `out`.
    pub fn findAll(text: []const u8, out: *std.ArrayListUnmanaged(Match), allocator: std.mem.Allocator): usize {
        let pos: usize = 0;
        let count: usize = 0;
        while (pos <= text.len) {
            const m = _.findFrom(text, pos) orelse break;
            out.append(allocator, m) catch break;
            count += 1;
            if (m.end() > m.start()) {
                pos = m.end();
            } else {
                if (pos >= text.len) break;
                const decChar = decodeUtf8At(text, pos) orelse break;
                pos += decChar.len;
            }
        }
        return count;
    }

    /// Replace the first match in `text` with `replacement`, writing into `out`.
    pub fn replace(
        text: []const u8,
        replacement: []const u8,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): bool {
        const m = _.find(text) orelse {
            out.appendSlice(allocator, text) catch return false;
            return true;
        };
        out.appendSlice(allocator, text[0..m.start()]) catch return false;
        out.appendSlice(allocator, replacement) catch return false;
        out.appendSlice(allocator, text[m.end()..]) catch return false;
        return true;
    }

    /// Replace all non-overlapping matches in `text` with `replacement`, writing into `out`.
    pub fn replaceAll(
        text: []const u8,
        replacement: []const u8,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): bool {
        let lastEnd: usize = 0;
        let searchPos: usize = 0;
        while (searchPos <= text.len) {
            const m = _.findFrom(text, searchPos) orelse break;
            out.appendSlice(allocator, text[lastEnd..m.start()]) catch return false;
            out.appendSlice(allocator, replacement) catch return false;
            lastEnd = m.end();
            if (m.end() > m.start()) {
                searchPos = m.end();
            } else {
                if (searchPos >= text.len) break;
                const decChar = decodeUtf8At(text, searchPos) orelse break;
                searchPos += decChar.len;
            }
        }
        out.appendSlice(allocator, text[lastEnd..]) catch return false;
        return true;
    }

    /// Split `text` by matches of this regex, appending resulting slices into `out`.
    pub fn split(
        text: []const u8,
        out: *std.ArrayListUnmanaged([]const u8),
        allocator: std.mem.Allocator,
    ): usize {
        let lastEnd: usize = 0;
        let searchPos: usize = 0;
        while (searchPos <= text.len) {
            const m = _.findFrom(text, searchPos) orelse break;
            out.append(allocator, text[lastEnd..m.start()]) catch break;
            lastEnd = m.end();
            if (m.end() > m.start()) {
                searchPos = m.end();
            } else {
                if (searchPos >= text.len) break;
                const decChar = decodeUtf8At(text, searchPos) orelse break;
                searchPos += decChar.len;
            }
        }
        out.append(allocator, text[lastEnd..]) catch {};
        return out.items.len;
    }

    /// Execute compiled bytecode starting at `startPc` and byte offset `startPos` in `text`.
    fn execAt(text: []const u8, startPos: usize, startPc: usize): Match? {
        let stack = std.ArrayListUnmanaged(VmState).empty;
        defer stack.deinit(_.allocator);

        let cur = VmState.init(startPc, startPos);
        let steps: usize = 0;

        while (steps < MAX_BACKTRACK_STEPS) {
            steps += 1;
            const insn = _.insns.items[cur.pc];
            let failed = false;

            switch (insn.op) {
                .Match => {
                    let m = Match.init(Range.init(startPos, cur.pos), _.ir.groupCount);
                    let g: usize = 1;
                    while (g <= _.ir.groupCount and g < MAX_CAPTURES) {
                        if (cur.capStart[g] != UNSET_POS and cur.capEnd[g] != UNSET_POS) {
                            m.captures[g] = Range.init(cur.capStart[g], cur.capEnd[g]);
                        }
                        g += 1;
                    }
                    return m;
                },
                .Char => {
                    if (decChar := decodeUtf8At(text, cur.pos)) {
                        const matched = if (insn.icase) charsEqualICase(decChar.cp, insn.cp, _.ir.flags.isUnicode()) else (decChar.cp == insn.cp);
                        if (matched) {
                            cur.pos += decChar.len;
                            cur.pc += 1;
                        } else {
                            failed = true;
                        }
                    } else {
                        failed = true;
                    }
                },
                .Any => {
                    if (decChar := decodeUtf8At(text, cur.pos)) {
                        if (_.ir.flags.dotAll or !isLineTerminator(decChar.cp)) {
                            cur.pos += decChar.len;
                            cur.pc += 1;
                        } else {
                            failed = true;
                        }
                    } else {
                        failed = true;
                    }
                },
                .Bracket => {
                    if (decChar := decodeUtf8At(text, cur.pos)) {
                        const br = _.ir.bracketOf(insn.bracketId);
                        const ivs = _.ir.bracketIntervalsOf(br);
                        let hit = intervalsContain(ivs, decChar.cp);
                        if (!hit and br.icase) {
                            const folded = foldCodePoint(decChar.cp, br.unicode);
                            hit = intervalsContain(ivs, folded);
                            if (!hit) {
                                // Also check ASCII case counterpart
                                if (decChar.cp >= 'A' and decChar.cp <= 'Z') {
                                    hit = intervalsContain(ivs, decChar.cp + 32);
                                } else if (decChar.cp >= 'a' and decChar.cp <= 'z') {
                                    hit = intervalsContain(ivs, decChar.cp - 32);
                                }
                            }
                        }
                        if (br.invert) hit = !hit;
                        if (hit) {
                            cur.pos += decChar.len;
                            cur.pc += 1;
                        } else {
                            failed = true;
                        }
                    } else {
                        failed = true;
                    }
                },
                .UnicodeProp => {
                    if (decChar := decodeUtf8At(text, cur.pos)) {
                        const ranges = lookupUnicodeProperty(insn.propName) orelse {
                            failed = true;
                            continue;
                        };
                        let hit = intervalsContain(ranges, decChar.cp);
                        if (insn.invert) hit = !hit;
                        if (hit) {
                            cur.pos += decChar.len;
                            cur.pc += 1;
                        } else {
                            failed = true;
                        }
                    } else {
                        failed = true;
                    }
                },
                .BuiltinClass => {
                    if (decChar := decodeUtf8At(text, cur.pos)) {
                        const cp = decChar.cp;
                        const hit = switch (insn.builtinClass) {
                            .Digit => isAsciiDigitCp(cp),
                            .NotDigit => !isAsciiDigitCp(cp),
                            .Word => isWordChar(cp, _.ir.flags.icase, _.ir.flags.isUnicode()),
                            .NotWord => !isWordChar(cp, _.ir.flags.icase, _.ir.flags.isUnicode()),
                            .Space => isWhitespaceCp(cp),
                            .NotSpace => !isWhitespaceCp(cp),
                        };
                        if (hit) {
                            cur.pos += decChar.len;
                            cur.pc += 1;
                        } else {
                            failed = true;
                        }
                    } else {
                        failed = true;
                    }
                },
                .Jump => {
                    cur.pc = insn.target1;
                },
                .Split => {
                    let altState = cur;
                    altState.pc = insn.target2;
                    stack.append(_.allocator, altState) catch return null;
                    cur.pc = insn.target1;
                },
                .BeginCapture => {
                    if (insn.groupIdx < MAX_CAPTURES) {
                        cur.capStart[insn.groupIdx] = cur.pos;
                        cur.capEnd[insn.groupIdx] = UNSET_POS;
                    }
                    cur.pc += 1;
                },
                .EndCapture => {
                    if (insn.groupIdx < MAX_CAPTURES) {
                        cur.capEnd[insn.groupIdx] = cur.pos;
                    }
                    cur.pc += 1;
                },
                .BackRef => {
                    if (insn.groupIdx < MAX_CAPTURES and cur.capStart[insn.groupIdx] != UNSET_POS and cur.capEnd[insn.groupIdx] != UNSET_POS) {
                        const refStart = cur.capStart[insn.groupIdx];
                        const refEnd = cur.capEnd[insn.groupIdx];
                        const refSlice = text[refStart..refEnd];
                        if (_.ir.flags.icase) {
                            let rPos: usize = 0;
                            let tPos = cur.pos;
                            let ok = true;
                            while (rPos < refSlice.len) {
                                const rc = decodeUtf8At(refSlice, rPos) orelse { ok = false; break; };
                                const tc = decodeUtf8At(text, tPos) orelse { ok = false; break; };
                                if (!charsEqualICase(rc.cp, tc.cp, _.ir.flags.isUnicode())) {
                                    ok = false;
                                    break;
                                }
                                rPos += rc.len;
                                tPos += tc.len;
                            }
                            if (ok) {
                                cur.pos = tPos;
                                cur.pc += 1;
                            } else {
                                failed = true;
                            }
                        } else {
                            if (cur.pos + refSlice.len <= text.len and std.mem.eql(u8, text[cur.pos..cur.pos + refSlice.len], refSlice)) {
                                cur.pos += refSlice.len;
                                cur.pc += 1;
                            } else {
                                failed = true;
                            }
                        }
                    } else {
                        // In ECMAScript, an unmatched capture group backreference matches empty string
                        cur.pc += 1;
                    }
                },
                .Anchor => {
                    let ok = false;
                    if (insn.anchorKind == .StartOfLine) {
                        if (cur.pos == 0) {
                            ok = true;
                        } else if (_.ir.flags.multiline) {
                            if (prev := decodeUtf8Prev(text, cur.pos)) {
                                ok = isLineTerminator(prev.cp);
                            }
                        }
                    } else {
                        if (cur.pos == text.len) {
                            ok = true;
                        } else if (_.ir.flags.multiline) {
                            if (next := decodeUtf8At(text, cur.pos)) {
                                ok = isLineTerminator(next.cp);
                            }
                        }
                    }
                    if (ok) {
                        cur.pc += 1;
                    } else {
                        failed = true;
                    }
                },
                .WordBoundary => {
                    const prevWord = if (prev := decodeUtf8Prev(text, cur.pos))
                        isWordChar(prev.cp, _.ir.flags.icase, _.ir.flags.isUnicode())
                    else
                        false;
                    const nextWord = if (next := decodeUtf8At(text, cur.pos))
                        isWordChar(next.cp, _.ir.flags.icase, _.ir.flags.isUnicode())
                    else
                        false;
                    const isBoundary = prevWord != nextWord;
                    const ok = if (insn.invert) !isBoundary else isBoundary;
                    if (ok) {
                        cur.pc += 1;
                    } else {
                        failed = true;
                    }
                },
                .Lookaround => {
                    let subMatched = false;
                    if (insn.lookaroundKind.isBehind()) {
                        // Try matching the lookbehind sub-program ending at `cur.pos`
                        let probe = cur.pos;
                        while (true) {
                            if (subM := _.execAt(text[0..cur.pos], probe, insn.target1)) {
                                if (subM.end() == cur.pos) {
                                    subMatched = true;
                                    // Propagate captures from positive lookbehind
                                    if (insn.lookaroundKind.isPositive()) {
                                        let g: usize = 1;
                                        while (g <= _.ir.groupCount and g < MAX_CAPTURES) {
                                            if (r := subM.captures[g]) {
                                                cur.capStart[g] = r.start;
                                                cur.capEnd[g] = r.end;
                                            }
                                            g += 1;
                                        }
                                    }
                                    break;
                                }
                            }
                            if (probe == 0) break;
                            const prev = decodeUtf8Prev(text, probe) orelse break;
                            probe -= prev.len;
                        }
                    } else {
                        if (subM := _.execAt(text, cur.pos, insn.target1)) {
                            subMatched = true;
                            if (insn.lookaroundKind.isPositive()) {
                                let g: usize = 1;
                                while (g <= _.ir.groupCount and g < MAX_CAPTURES) {
                                    if (r := subM.captures[g]) {
                                        cur.capStart[g] = r.start;
                                        cur.capEnd[g] = r.end;
                                    }
                                    g += 1;
                                }
                            }
                        }
                    }

                    const ok = if (insn.lookaroundKind.isPositive()) subMatched else !subMatched;
                    if (ok) {
                        cur.pc += 1;
                    } else {
                        failed = true;
                    }
                },
                .MarkLoopPos => {
                    if (insn.slot < MAX_LOOP_SLOTS) {
                        cur.loopPos[insn.slot] = cur.pos;
                    }
                    cur.pc += 1;
                },
                .CheckLoopProgress => {
                    if (insn.slot < MAX_LOOP_SLOTS and cur.loopPos[insn.slot] == cur.pos) {
                        failed = true;
                    } else {
                        cur.pc += 1;
                    }
                },
            }

            if (failed) {
                if (stack.items.len == 0) return null;
                cur = stack.items[stack.items.len - 1];
                stack.items.len -= 1;
            }
        }
        return null;
    }
}

const UNSET_POS: usize = std.math.maxInt(usize);

struct VmState {
    pc: usize,
    pos: usize,
    capStart: [MAX_CAPTURES]usize,
    capEnd: [MAX_CAPTURES]usize,
    loopPos: [MAX_LOOP_SLOTS]usize,

    pub static fn init(pc: usize, pos: usize): VmState {
        let s = VmState {
            pc: pc,
            pos: pos,
            capStart: std.mem.zeroes([MAX_CAPTURES]usize),
            capEnd: std.mem.zeroes([MAX_CAPTURES]usize),
            loopPos: std.mem.zeroes([MAX_LOOP_SLOTS]usize),
        };
        let i: usize = 0;
        while (i < MAX_CAPTURES) {
            s.capStart[i] = UNSET_POS;
            s.capEnd[i] = UNSET_POS;
            i += 1;
        }
        let j: usize = 0;
        while (j < MAX_LOOP_SLOTS) {
            s.loopPos[j] = UNSET_POS;
            j += 1;
        }
        return s;
    }
}

/// Result of compiling a `Regex`.
pub struct RegexCompileResult {
    pub regex: Regex?,
    pub err: CompileError?,

    pub static fn ok(r: Regex): RegexCompileResult {
        return RegexCompileResult { regex: r, err: null };
    }

    pub static fn fail(e: CompileError): RegexCompileResult {
        return RegexCompileResult { regex: null, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

struct BytecodeEmitter {
    ir: *const IrArena,
    insns: *std.ArrayListUnmanaged(Insn),
    allocator: std.mem.Allocator,
    loopSlots: usize,

    fn emit(*_, insn: Insn): usize? {
        const idx = _.insns.items.len;
        _.insns.append(_.allocator, insn) catch return null;
        return idx;
    }

    fn emitNode(*_, id: IrId): bool {
        const n = _.ir.get(id);
        switch (n.kind) {
            .Empty => return true,
            .Char => {
                let ins = Insn.init(.Char);
                ins.cp = n.cp;
                ins.icase = n.icase;
                return _.emit(ins) != null;
            },
            .Any => {
                return _.emit(Insn.init(.Any)) != null;
            },
            .Bracket => {
                let ins = Insn.init(.Bracket);
                ins.bracketId = n.bracketId;
                return _.emit(ins) != null;
            },
            .UnicodeProp => {
                let ins = Insn.init(.UnicodeProp);
                ins.propName = n.propName;
                ins.invert = n.invert;
                return _.emit(ins) != null;
            },
            .BuiltinClass => {
                let ins = Insn.init(.BuiltinClass);
                ins.builtinClass = n.builtinClass;
                return _.emit(ins) != null;
            },
            .Anchor => {
                let ins = Insn.init(.Anchor);
                ins.anchorKind = n.anchorKind;
                return _.emit(ins) != null;
            },
            .WordBoundary => {
                let ins = Insn.init(.WordBoundary);
                ins.invert = n.invert;
                return _.emit(ins) != null;
            },
            .BackRef => {
                let ins = Insn.init(.BackRef);
                ins.groupIdx = n.groupIndex;
                return _.emit(ins) != null;
            },
            .Cat => {
                const ch = _.ir.childrenOf(id);
                let i: usize = 0;
                while (i < ch.len) {
                    if (!_.emitNode(ch[i])) return false;
                    i += 1;
                }
                return true;
            },
            .Capture => {
                let beginIns = Insn.init(.BeginCapture);
                beginIns.groupIdx = n.groupIndex;
                if (_.emit(beginIns) == null) return false;
                if (c := n.child) {
                    if (!_.emitNode(c)) return false;
                }
                let endIns = Insn.init(.EndCapture);
                endIns.groupIdx = n.groupIndex;
                return _.emit(endIns) != null;
            },
            .Alt => {
                const ch = _.ir.childrenOf(id);
                if (ch.len == 0) return true;
                let endJumps = std.ArrayListUnmanaged(usize).empty;
                defer endJumps.deinit(_.allocator);

                let i: usize = 0;
                while (i < ch.len) {
                    if (i + 1 < ch.len) {
                        const splitIdx = _.emit(Insn.init(.Split)) orelse return false;
                        _.insns.items[splitIdx].target1 = _.insns.items.len;
                        if (!_.emitNode(ch[i])) return false;
                        const jmpIdx = _.emit(Insn.init(.Jump)) orelse return false;
                        endJumps.append(_.allocator, jmpIdx) catch return false;
                        _.insns.items[splitIdx].target2 = _.insns.items.len;
                    } else {
                        if (!_.emitNode(ch[i])) return false;
                    }
                    i += 1;
                }

                const afterAlt = _.insns.items.len;
                let j: usize = 0;
                while (j < endJumps.items.len) {
                    _.insns.items[endJumps.items[j]].target1 = afterAlt;
                    j += 1;
                }
                return true;
            },
            .Loop => {
                const body = n.child orelse return true;
                // Emit `minCount` mandatory copies
                let m: usize = 0;
                while (m < n.minCount) {
                    if (!_.emitNode(body)) return false;
                    m += 1;
                }
                if (maxC := n.maxCount) {
                    // Emit `maxC - minCount` optional copies
                    const optCount = maxC - n.minCount;
                    let k: usize = 0;
                    while (k < optCount) {
                        const splitIdx = _.emit(Insn.init(.Split)) orelse return false;
                        const bodyStart = _.insns.items.len;
                        if (!_.emitNode(body)) return false;
                        const afterBody = _.insns.items.len;
                        if (n.greedy) {
                            _.insns.items[splitIdx].target1 = bodyStart;
                            _.insns.items[splitIdx].target2 = afterBody;
                        } else {
                            _.insns.items[splitIdx].target1 = afterBody;
                            _.insns.items[splitIdx].target2 = bodyStart;
                        }
                        k += 1;
                    }
                } else {
                    // Unbounded loop with zero-width progress check
                    const slot = _.loopSlots;
                    _.loopSlots += 1;
                    const splitIdx = _.emit(Insn.init(.Split)) orelse return false;
                    const bodyStart = _.insns.items.len;
                    let markIns = Insn.init(.MarkLoopPos);
                    markIns.slot = slot;
                    if (_.emit(markIns) == null) return false;
                    if (!_.emitNode(body)) return false;
                    let chkIns = Insn.init(.CheckLoopProgress);
                    chkIns.slot = slot;
                    if (_.emit(chkIns) == null) return false;
                    let backJmp = Insn.init(.Jump);
                    backJmp.target1 = splitIdx;
                    if (_.emit(backJmp) == null) return false;
                    const afterLoop = _.insns.items.len;
                    if (n.greedy) {
                        _.insns.items[splitIdx].target1 = bodyStart;
                        _.insns.items[splitIdx].target2 = afterLoop;
                    } else {
                        _.insns.items[splitIdx].target1 = afterLoop;
                        _.insns.items[splitIdx].target2 = bodyStart;
                    }
                }
                return true;
            },
            .Lookaround => {
                // Emit Lookaround instruction, jump over its sub-program, emit sub-program + Match
                const laIdx = _.emit(Insn.init(.Lookaround)) orelse return false;
                const skipIdx = _.emit(Insn.init(.Jump)) orelse return false;
                const subStart = _.insns.items.len;
                if (c := n.child) {
                    if (!_.emitNode(c)) return false;
                }
                if (_.emit(Insn.init(.Match)) == null) return false;
                const afterSub = _.insns.items.len;
                _.insns.items[laIdx].lookaroundKind = n.lookaroundKind;
                _.insns.items[laIdx].target1 = subStart;
                _.insns.items[skipIdx].target1 = afterSub;
                return true;
            },
        }
    }
}
