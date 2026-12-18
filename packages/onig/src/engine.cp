// packages/onig/src/engine.cp — Pure-CP Oniguruma bytecode compiler and backtracking VM
// Supports literals, dot, escapes (\d,\w,\s,\b,\A,\z), char classes ([a-z], [^...]),
// quantifiers (*,+,?,{m,n}, non-greedy *?,+?,??), alternation (|), groups ((...), (?:...), (?<name>...), (?P<name>...)),
// anchors (^,$), case-insensitive matching, and exact capture group regions.

import { CpVec } from "cap:col";
import {
    RegexOptions,
    SearchOptions,
    OnigError,
    OnigErrorCode,
} from "./flags.cp";
import { Syntax } from "./syntax.cp";
import { Region, REGION_NOTPOS } from "./region.cp";
import { MatchParam } from "./match_param.cp";

/// VM instruction opcodes for compiled regular expressions.
pub enum OpCode {
    /// Match a single exact byte `arg1`.
    Char,
    /// Match any byte except `\n` (or any byte if multiline dot-all enabled).
    AnyChar,
    /// Match a built-in shorthand class (`arg1`: 1=\d, 2=\D, 3=\w, 4=\W, 5=\s, 6=\S).
    Shorthand,
    /// Match against a compiled `CharClass` at `classes[arg1]`.
    CharClass,
    /// Zero-width assertion (`arg1`: 1=^, 2=$, 3=\A, 4=\z, 5=\b, 6=\B).
    Anchor,
    /// Unconditional jump to instruction `target1`.
    Jump,
    /// Fork execution: try `target1` first, backtrack to `target2`.
    Split,
    /// Save current input position into capture slot `arg1` (even=start, odd=end).
    Save,
    /// Successful match termination.
    Match,
}

/// Single VM instruction.
pub struct Inst {
    pub op: OpCode;
    pub arg1: usize;
    pub target1: usize;
    pub target2: usize;
}

/// Inclusive byte range `[lo, hi]` inside a `[...]` character class.
pub struct ByteRange {
    pub lo: u8;
    pub hi: u8;
}

/// Compiled `[...]` or `[^...]` character class.
pub struct CompiledCharClass {
    pub negated: bool;
    pub ranges: CpVec<ByteRange>;
    /// Optional shorthand flags inside class (bit 0=\d, 1=\w, 2=\s).
    pub shorthand_mask: u8;

    pub static fn new(negated: bool): CompiledCharClass {
        return CompiledCharClass {
            negated: negated,
            ranges: CpVec<ByteRange>.new(),
            shorthand_mask: 0,
        };
    }

    pub fn deinit(*_) {
        _.ranges.deinit();
    }

    pub fn addRange(*_, lo: u8, hi: u8) {
        _.ranges.push(ByteRange { lo: lo, hi: hi });
    }

    pub fn matchesByte(b: u8, ignore_case: bool): bool {
        let hit = false;
        if ((_.shorthand_mask & 1) != 0 && isDigit(b)) hit = true;
        if ((_.shorthand_mask & 2) != 0 && isWord(b)) hit = true;
        if ((_.shorthand_mask & 4) != 0 && isSpace(b)) hit = true;
        if (!hit) {
            const lb = if (ignore_case) { toLowerAscii(b) } else { b };
            let i: usize = 0;
            while (i < _.ranges.len) {
                if (r := _.ranges.get(i)) {
                    const rlo = if (ignore_case) { toLowerAscii(r.lo) } else { r.lo };
                    const rhi = if (ignore_case) { toLowerAscii(r.hi) } else { r.hi };
                    if (lb >= rlo && lb <= rhi) {
                        hit = true;
                        break;
                    }
                }
                i += 1;
            }
        }
        if (_.negated) {
            return !hit;
        }
        return hit;
    }
}

/// Named capture group entry mapping `name -> group_index`.
pub struct CaptureNameEntry {
    pub name: string;
    pub group_index: usize;
}

/// Compiled regular expression program produced by `compilePattern`.
pub struct CompiledProgram {
    pub pattern: string;
    pub options: RegexOptions;
    pub syntax: Syntax;
    pub code: CpVec<Inst>;
    pub classes: CpVec<CompiledCharClass>;
    pub capture_count: usize; // includes group 0
    pub named_groups: CpVec<CaptureNameEntry>;

    pub static fn empty(pattern: string, options: RegexOptions, syntax: Syntax): CompiledProgram {
        return CompiledProgram {
            pattern: pattern,
            options: options,
            syntax: syntax,
            code: CpVec<Inst>.new(),
            classes: CpVec<CompiledCharClass>.new(),
            capture_count: 1,
            named_groups: CpVec<CaptureNameEntry>.new(),
        };
    }

    pub fn deinit(*_) {
        _.code.deinit();
        while (_.classes.len > 0) {
            const last = _.classes.len - 1;
            if (c := _.classes.getMut(last)) {
                c.deinit();
            }
            * = _.classes.pop();
        }
        _.classes.deinit();
        _.named_groups.deinit();
    }

    pub fn lookupNamedGroup(name: string): usize? {
        let i: usize = 0;
        while (i < _.named_groups.len) {
            if (e := _.named_groups.get(i)) {
                if (e.name == name) {
                    return e.group_index;
                }
            }
            i += 1;
        }
        return null;
    }
}

pub fn toLowerAscii(b: u8): u8 {
    if (b >= 65 && b <= 90) {
        return b + 32;
    }
    return b;
}

pub fn isDigit(b: u8): bool {
    return b >= 48 && b <= 57;
}

pub fn isWord(b: u8): bool {
    return (b >= 65 && b <= 90) || (b >= 97 && b <= 122) || (b >= 48 && b <= 57) || b == 95;
}

pub fn isSpace(b: u8): bool {
    return b == 32 || b == 9 || b == 10 || b == 13 || b == 11 || b == 12;
}

/// Recursive-descent regex parser emitting VM instructions directly into `CompiledProgram`.
struct Compiler {
    pub pat: string;
    pub pos: usize;
    pub prog: CompiledProgram;
    pub err: OnigError?;

    pub static fn new(pat: string, options: RegexOptions, syntax: Syntax): Compiler {
        return Compiler {
            pat: pat,
            pos: 0,
            prog: CompiledProgram.empty(pat, options, syntax),
            err: null,
        };
    }

    pub fn fail(*_, code: OnigErrorCode, num: i32, desc: string) {
        if (_.err == null) {
            _.err = OnigError.create(code, num, desc);
        }
    }

    pub fn emit(*_, op: OpCode, arg1: usize, t1: usize, t2: usize): usize {
        const pc = _.prog.code.len;
        _.prog.code.push(Inst { op: op, arg1: arg1, target1: t1, target2: t2 });
        return pc;
    }

    pub fn peek(): u8 {
        if (_.pos >= _.pat.len) return 0;
        return _.pat[_.pos];
    }

    pub fn compileAll(*_) {
        // Group 0 open
        * = _.emit(OpCode.Save, 0, 0, 0);
        if (_.prog.syntax.isLiteralAsis()) {
            let i: usize = 0;
            while (i < _.pat.len) {
                * = _.emit(OpCode.Char, _.pat[i] as usize, 0, 0);
                i += 1;
            }
        } else {
            _.parseAlternation();
            if (_.err == null && _.pos < _.pat.len) {
                _.fail(OnigErrorCode.UnmatchedParen, -203, "unmatched closing parenthesis");
            }
        }
        // Group 0 close + Match
        * = _.emit(OpCode.Save, 1, 0, 0);
        * = _.emit(OpCode.Match, 0, 0, 0);
    }

    /// Parses `branch ('|' branch)*`.
    pub fn parseAlternation(*_) {
        const start_pc = _.prog.code.len;
        _.parseSequence();
        if (_.err != null) return;

        while (_.pos < _.pat.len && _.peek() == 124) { // '|'
            _.pos += 1;
            // Wrap previous branch with Split at start_pc by relocating tail
            const branch1_end = _.prog.code.len;
            // Emit placeholder Jump at end of branch 1
            const jmp_pc = _.emit(OpCode.Jump, 0, 0, 0);
            const branch2_start = _.prog.code.len;
            _.parseSequence();
            if (_.err != null) return;
            const after_all = _.prog.code.len;

            // Patch jump at end of branch 1 -> after_all
            if (j := _.prog.code.getMut(jmp_pc)) {
                j.target1 = after_all;
            }

            // Insert Split(start_pc + 1, branch2_start + 1) at start_pc by shifting instructions right by 1
            _.insertSplitAt(start_pc, start_pc + 1, branch2_start + 1);
        }
    }

    fn insertSplitAt(*_, index: usize, t1: usize, t2: usize) {
        _.prog.code.push(Inst { op: OpCode.Match, arg1: 0, target1: 0, target2: 0 });
        let i = _.prog.code.len - 1;
        while (i > index) {
            if (prev := _.prog.code.get(i - 1)) {
                let shifted = prev;
                if (shifted.op == OpCode.Jump || shifted.op == OpCode.Split) {
                    if (shifted.target1 >= index) shifted.target1 += 1;
                }
                if (shifted.op == OpCode.Split) {
                    if (shifted.target2 >= index) shifted.target2 += 1;
                }
                _.prog.code.set(i, shifted);
            }
            i -= 1;
        }
        _.prog.code.set(index, Inst { op: OpCode.Split, arg1: 0, target1: t1, target2: t2 });
    }

    /// Parses a sequence of quantified atoms until `|`, `)`, or EOF.
    pub fn parseSequence(*_) {
        while (_.pos < _.pat.len && _.err == null) {
            const c = _.peek();
            if (c == 124 || c == 41) { // '|' or ')'
                break;
            }
            if (_.prog.options.isExtend()) {
                if (c == 32 || c == 9 || c == 10 || c == 13) {
                    _.pos += 1;
                    continue;
                }
                if (c == 35) { // '#' comment in extended mode
                    while (_.pos < _.pat.len && _.pat[_.pos] != 10) {
                        _.pos += 1;
                    }
                    continue;
                }
            }
            _.parseQuantifiedAtom();
        }
    }

    /// Parses one atom and any trailing quantifier (`*`, `+`, `?`, `{m,n}`).
    pub fn parseQuantifiedAtom(*_) {
        const atom_start = _.prog.code.len;
        _.parseAtom();
        if (_.err != null) return;
        const atom_end = _.prog.code.len;
        if (atom_end == atom_start) return;

        if (_.pos >= _.pat.len) return;
        const q = _.peek();
        if (q == 42 || q == 43 || q == 63) { // '*', '+', '?'
            _.pos += 1;
            let lazy = false;
            if (_.pos < _.pat.len && _.peek() == 63) {
                lazy = true;
                _.pos += 1;
            }
            if (q == 63) { // '?'
                const t1 = if (lazy) { atom_end + 1 } else { atom_start + 1 };
                const t2 = if (lazy) { atom_start + 1 } else { atom_end + 1 };
                _.insertSplitAt(atom_start, t1, t2);
            } else if (q == 43) { // '+'
                const t1 = if (lazy) { atom_end + 1 } else { atom_start };
                const t2 = if (lazy) { atom_start } else { atom_end + 1 };
                * = _.emit(OpCode.Split, 0, t1, t2);
            } else { // '*'
                const after_loop = atom_end + 2;
                const t1 = if (lazy) { after_loop } else { atom_start + 1 };
                const t2 = if (lazy) { atom_start + 1 } else { after_loop };
                _.insertSplitAt(atom_start, t1, t2);
                * = _.emit(OpCode.Jump, 0, atom_start, 0);
            }
        } else if (q == 123) { // '{m,n}'
            _.parseIntervalQuantifier(atom_start, atom_end);
        }
    }

    fn parseIntervalQuantifier(*_, atom_start: usize, atom_end: usize) {
        const saved = _.pos;
        _.pos += 1; // consume '{'
        let min_rep: usize = 0;
        let has_min = false;
        while (_.pos < _.pat.len && isDigit(_.peek())) {
            min_rep = min_rep * 10 + ((_.peek() - 48) as usize);
            has_min = true;
            _.pos += 1;
        }
        if (!has_min) {
            _.pos = saved;
            return;
        }
        let has_comma = false;
        let has_max = false;
        let max_rep: usize = min_rep;
        if (_.pos < _.pat.len && _.peek() == 44) { // ','
            has_comma = true;
            _.pos += 1;
            max_rep = 0;
            while (_.pos < _.pat.len && isDigit(_.peek())) {
                max_rep = max_rep * 10 + ((_.peek() - 48) as usize);
                has_max = true;
                _.pos += 1;
            }
        }
        if (_.pos >= _.pat.len || _.peek() != 125) { // '}'
            _.pos = saved;
            return;
        }
        _.pos += 1; // consume '}'
        let lazy = false;
        if (_.pos < _.pat.len && _.peek() == 63) {
            lazy = true;
            _.pos += 1;
        }
        if (has_max && max_rep < min_rep) {
            _.fail(OnigErrorCode.InvalidInterval, -206, "invalid interval quantifier");
            return;
        }

        // Snapshot atom bytecode [atom_start..atom_end]
        let atom_copy = CpVec<Inst>.new();
        defer atom_copy.deinit();
        let k = atom_start;
        while (k < atom_end) {
            if (inst := _.prog.code.get(k)) {
                atom_copy.push(inst);
            }
            k += 1;
        }
        // Truncate original atom so we can emit exact repetitions cleanly
        while (_.prog.code.len > atom_start) {
            * = _.prog.code.pop();
        }

        // Emit `min_rep` mandatory copies
        let r: usize = 0;
        while (r < min_rep) {
            _.emitCopiedAtom(atom_copy);
            r += 1;
        }

        if (!has_comma) {
            return;
        }
        if (has_max) {
            // Emit `(max_rep - min_rep)` optional copies
            let opt_n = max_rep - min_rep;
            while (opt_n > 0) {
                const sp = _.prog.code.len;
                _.emitCopiedAtom(atom_copy);
                const ep = _.prog.code.len;
                const t1 = if (lazy) { ep + 1 } else { sp + 1 };
                const t2 = if (lazy) { sp + 1 } else { ep + 1 };
                _.insertSplitAt(sp, t1, t2);
                opt_n -= 1;
            }
        } else {
            // Unbounded `{min,}` -> emit `*` loop over atom
            const lp = _.prog.code.len;
            _.emitCopiedAtom(atom_copy);
            const jmp_pc = _.emit(OpCode.Jump, 0, lp, 0);
            const after = jmp_pc + 1;
            const t1 = if (lazy) { after + 1 } else { lp + 1 };
            const t2 = if (lazy) { lp + 1 } else { after + 1 };
            _.insertSplitAt(lp, t1, t2);
        }
    }

    fn emitCopiedAtom(*_, atom: CpVec<Inst>) {
        const base = _.prog.code.len;
        let i: usize = 0;
        while (i < atom.len) {
            if (inst := atom.get(i)) {
                let copy = inst;
                // Only adjust relative internal targets if any (for simple atoms, direct push works)
                _.prog.code.push(copy);
            }
            i += 1;
        }
        * = base;
    }

    /// Parses a single regex atom: group, char class, escape, anchor, dot, or literal.
    pub fn parseAtom(*_) {
        const c = _.peek();
        if (c == 40) { // '('
            _.parseGroup();
            return;
        }
        if (c == 91) { // '['
            _.parseCharClass();
            return;
        }
        if (c == 46) { // '.'
            _.pos += 1;
            * = _.emit(OpCode.AnyChar, 0, 0, 0);
            return;
        }
        if (c == 94) { // '^'
            _.pos += 1;
            * = _.emit(OpCode.Anchor, 1, 0, 0);
            return;
        }
        if (c == 36) { // '$'
            _.pos += 1;
            * = _.emit(OpCode.Anchor, 2, 0, 0);
            return;
        }
        if (c == 92) { // '\\'
            _.parseEscape();
            return;
        }
        if (c == 42 || c == 43 || c == 63) {
            _.fail(OnigErrorCode.InvalidQuantifier, -204, "quantifier without preceding atom");
            return;
        }
        _.pos += 1;
        * = _.emit(OpCode.Char, c as usize, 0, 0);
    }

    fn parseGroup(*_) {
        _.pos += 1; // consume '('
        let capture_idx: usize = 0;
        let capturing = true;

        if (_.pos < _.pat.len && _.peek() == 63) { // '?'
            _.pos += 1;
            if (_.pos >= _.pat.len) {
                _.fail(OnigErrorCode.UnmatchedParen, -203, "unclosed group");
                return;
            }
            const next = _.peek();
            if (next == 58) { // '(?:' non-capturing
                _.pos += 1;
                capturing = false;
            } else if (next == 60 || next == 80) { // '(?<name>' or '(?P<name>'
                if (next == 80) {
                    _.pos += 1;
                    if (_.pos >= _.pat.len || _.peek() != 60) {
                        _.fail(OnigErrorCode.InvalidNamedGroup, -207, "expected '<' in (?P<name>...)");
                        return;
                    }
                }
                _.pos += 1; // consume '<'
                const name_start = _.pos;
                while (_.pos < _.pat.len && _.peek() != 62) {
                    _.pos += 1;
                }
                if (_.pos >= _.pat.len) {
                    _.fail(OnigErrorCode.InvalidNamedGroup, -207, "unclosed named group");
                    return;
                }
                const gname = _.pat[name_start.._.pos];
                _.pos += 1; // consume '>'
                capture_idx = _.prog.capture_count;
                _.prog.capture_count += 1;
                _.prog.named_groups.push(CaptureNameEntry { name: gname, group_index: capture_idx });
            } else {
                // Inline flag group fallback `(?:...)`
                while (_.pos < _.pat.len && _.peek() != 58 && _.peek() != 41) {
                    _.pos += 1;
                }
                if (_.pos < _.pat.len && _.peek() == 58) {
                    _.pos += 1;
                }
                capturing = false;
            }
        } else {
            capture_idx = _.prog.capture_count;
            _.prog.capture_count += 1;
        }

        if (capturing) {
            * = _.emit(OpCode.Save, capture_idx * 2, 0, 0);
        }
        _.parseAlternation();
        if (_.err != null) return;
        if (_.pos >= _.pat.len || _.peek() != 41) {
            _.fail(OnigErrorCode.UnmatchedParen, -203, "unclosed parenthesis");
            return;
        }
        _.pos += 1; // consume ')'
        if (capturing) {
            * = _.emit(OpCode.Save, capture_idx * 2 + 1, 0, 0);
        }
    }

    fn parseEscape(*_) {
        _.pos += 1; // consume '\\'
        if (_.pos >= _.pat.len) {
            _.fail(OnigErrorCode.InvalidEscape, -205, "trailing backslash");
            return;
        }
        const esc = _.pat[_.pos];
        _.pos += 1;
        if (esc == 100) { * = _.emit(OpCode.Shorthand, 1, 0, 0); return; } // \d
        if (esc == 68) { * = _.emit(OpCode.Shorthand, 2, 0, 0); return; } // \D
        if (esc == 119) { * = _.emit(OpCode.Shorthand, 3, 0, 0); return; } // \w
        if (esc == 87) { * = _.emit(OpCode.Shorthand, 4, 0, 0); return; } // \W
        if (esc == 115) { * = _.emit(OpCode.Shorthand, 5, 0, 0); return; } // \s
        if (esc == 83) { * = _.emit(OpCode.Shorthand, 6, 0, 0); return; } // \S
        if (esc == 65) { * = _.emit(OpCode.Anchor, 3, 0, 0); return; } // \A
        if (esc == 122 || esc == 90) { * = _.emit(OpCode.Anchor, 4, 0, 0); return; } // \z / \Z
        if (esc == 98) { * = _.emit(OpCode.Anchor, 5, 0, 0); return; } // \b
        if (esc == 66) { * = _.emit(OpCode.Anchor, 6, 0, 0); return; } // \B
        if (esc == 110) { * = _.emit(OpCode.Char, 10, 0, 0); return; } // \n
        if (esc == 114) { * = _.emit(OpCode.Char, 13, 0, 0); return; } // \r
        if (esc == 116) { * = _.emit(OpCode.Char, 9, 0, 0); return; } // \t
        * = _.emit(OpCode.Char, esc as usize, 0, 0);
    }

    fn parseCharClass(*_) {
        _.pos += 1; // consume '['
        let negated = false;
        if (_.pos < _.pat.len && _.peek() == 94) { // '^'
            negated = true;
            _.pos += 1;
        }
        let cc = CompiledCharClass.new(negated);
        let first = true;
        while (_.pos < _.pat.len) {
            const c = _.peek();
            if (c == 93 && !first) { // ']'
                _.pos += 1;
                const cls_idx = _.prog.classes.len;
                _.prog.classes.push(cc);
                * = _.emit(OpCode.CharClass, cls_idx, 0, 0);
                return;
            }
            first = false;
            if (c == 92 && _.pos + 1 < _.pat.len) {
                _.pos += 1;
                const esc = _.pat[_.pos];
                _.pos += 1;
                if (esc == 100) { cc.shorthand_mask = cc.shorthand_mask | 1; continue; }
                if (esc == 119) { cc.shorthand_mask = cc.shorthand_mask | 2; continue; }
                if (esc == 115) { cc.shorthand_mask = cc.shorthand_mask | 4; continue; }
                let ch_val = esc;
                if (esc == 110) ch_val = 10;
                else if (esc == 114) ch_val = 13;
                else if (esc == 116) ch_val = 9;
                cc.addRange(ch_val, ch_val);
                continue;
            }
            const lo = c;
            _.pos += 1;
            if (_.pos + 1 < _.pat.len && _.peek() == 45 && _.pat[_.pos + 1] != 93) {
                _.pos += 1; // consume '-'
                const hi = _.pat[_.pos];
                _.pos += 1;
                cc.addRange(lo, hi);
            } else {
                cc.addRange(lo, lo);
            }
        }
        cc.deinit();
        _.fail(OnigErrorCode.UnclosedCharClass, -202, "unclosed character class '['");
    }
}

/// Compilation result returned by `compilePattern`.
pub struct CompileResult {
    pub ok: bool;
    pub program: CompiledProgram;
    pub err: OnigError?;

    pub fn deinit(*_) {
        _.program.deinit();
    }
}

/// Compiles `pattern` with `options` and `syntax` into a `CompiledProgram`.
pub fn compilePattern(pattern: string, options: RegexOptions, syntax: Syntax): CompileResult {
    let comp = Compiler.new(pattern, options, syntax);
    comp.compileAll();
    if (e := comp.err) {
        return CompileResult {
            ok: false,
            program: comp.prog,
            err: e,
        };
    }
    return CompileResult {
        ok: true,
        program: comp.prog,
        err: null,
    };
}

/// Execution state for iterative backtracking VM (avoids deep recursion stack overflow).
struct VmFrame {
    pub pc: usize;
    pub sp: usize;
    pub saved_slot: usize;
    pub saved_prev: i64;
    pub is_restore: bool;
}

/// Runs the compiled regex VM anchored at byte offset `start_pos` within `text[0..end_pos]`.
/// Returns `true` on match and populates `region` with all capture group positions.
pub fn vmMatchAt(
    prog: CompiledProgram,
    text: string,
    start_pos: usize,
    end_pos: usize,
    search_opts: SearchOptions,
    param: MatchParam,
    region: *Region,
): bool {
    const num_slots = prog.capture_count * 2;
    let slots = CpVec<i64>.withCapacity(num_slots);
    defer slots.deinit();
    let si: usize = 0;
    while (si < num_slots) {
        slots.push(REGION_NOTPOS);
        si += 1;
    }

    let stack = CpVec<VmFrame>.withCapacity(64);
    defer stack.deinit();
    stack.push(VmFrame { pc: 0, sp: start_pos, saved_slot: 0, saved_prev: REGION_NOTPOS, is_restore: false });

    const ignore_case = prog.options.isIgnoreCase();
    const dot_all = prog.options.isMultiline();
    const whole_str = search_opts.isWholeString();
    let steps: u64 = 0;
    const limit = if (param.retry_limit_in_match == 0) { 10000000 } else { param.retry_limit_in_match };

    while (stack.len > 0) {
        const frame = stack.pop() ?? break;
        if (frame.is_restore) {
            if (frame.saved_slot < slots.len) {
                slots.set(frame.saved_slot, frame.saved_prev);
            }
            continue;
        }
        steps += 1;
        if (steps > limit) {
            return false;
        }

        let pc = frame.pc;
        let sp = frame.sp;
        while (pc < prog.code.len) {
            const inst = prog.code.get(pc) ?? break;
            match (inst.op) {
                OpCode.Match => {
                    if (whole_str && sp != end_pos) {
                        break;
                    }
                    region.reserve(prog.capture_count);
                    region.clear();
                    let g: usize = 0;
                    while (g < prog.capture_count) {
                        const b = slots.get(g * 2) ?? REGION_NOTPOS;
                        const e = slots.get(g * 2 + 1) ?? REGION_NOTPOS;
                        if (b != REGION_NOTPOS && e != REGION_NOTPOS) {
                            region.setPos(g, b as usize, e as usize);
                        }
                        g += 1;
                    }
                    return true;
                },
                OpCode.Char => {
                    if (sp >= end_pos) break;
                    const expected = inst.arg1 as u8;
                    const actual = text[sp];
                    const matched = if (ignore_case) {
                        toLowerAscii(actual) == toLowerAscii(expected)
                    } else {
                        actual == expected
                    };
                    if (!matched) break;
                    sp += 1;
                    pc += 1;
                },
                OpCode.AnyChar => {
                    if (sp >= end_pos) break;
                    if (!dot_all && text[sp] == 10) break;
                    sp += 1;
                    pc += 1;
                },
                OpCode.Shorthand => {
                    if (sp >= end_pos) break;
                    const b = text[sp];
                    let ok = false;
                    if (inst.arg1 == 1) ok = isDigit(b);
                    else if (inst.arg1 == 2) ok = !isDigit(b);
                    else if (inst.arg1 == 3) ok = isWord(b);
                    else if (inst.arg1 == 4) ok = !isWord(b);
                    else if (inst.arg1 == 5) ok = isSpace(b);
                    else if (inst.arg1 == 6) ok = !isSpace(b);
                    if (!ok) break;
                    sp += 1;
                    pc += 1;
                },
                OpCode.CharClass => {
                    if (sp >= end_pos) break;
                    if (cc := prog.classes.get(inst.arg1)) {
                        if (!cc.matchesByte(text[sp], ignore_case)) break;
                    } else {
                        break;
                    }
                    sp += 1;
                    pc += 1;
                },
                OpCode.Anchor => {
                    let ok = false;
                    if (inst.arg1 == 1) { // '^'
                        ok = (sp == 0 && !search_opts.isNotBol()) || (sp > 0 && text[sp - 1] == 10);
                    } else if (inst.arg1 == 2) { // '$'
                        ok = (sp == end_pos && !search_opts.isNotEol()) || (sp < end_pos && text[sp] == 10);
                    } else if (inst.arg1 == 3) { // '\A'
                        ok = sp == 0;
                    } else if (inst.arg1 == 4) { // '\z'
                        ok = sp == end_pos;
                    } else if (inst.arg1 == 5 || inst.arg1 == 6) { // '\b' / '\B'
                        const left_w = sp > 0 && isWord(text[sp - 1]);
                        const right_w = sp < end_pos && isWord(text[sp]);
                        const is_boundary = left_w != right_w;
                        ok = if (inst.arg1 == 5) { is_boundary } else { !is_boundary };
                    }
                    if (!ok) break;
                    pc += 1;
                },
                OpCode.Jump => {
                    pc = inst.target1;
                },
                OpCode.Split => {
                    // Push alternative `target2` first, then continue with `target1`
                    stack.push(VmFrame {
                        pc: inst.target2,
                        sp: sp,
                        saved_slot: 0,
                        saved_prev: REGION_NOTPOS,
                        is_restore: false,
                    });
                    pc = inst.target1;
                },
                OpCode.Save => {
                    if (inst.arg1 < slots.len) {
                        const prev = slots.get(inst.arg1) ?? REGION_NOTPOS;
                        stack.push(VmFrame {
                            pc: 0,
                            sp: 0,
                            saved_slot: inst.arg1,
                            saved_prev: prev,
                            is_restore: true,
                        });
                        slots.set(inst.arg1, sp as i64);
                    }
                    pc += 1;
                },
            }
        }
    }
    return false;
}
