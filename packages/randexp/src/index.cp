// Source: npm/randexp@0.7.0 (https://github.com/fent/randexp.js, MIT) | Upstream LOC: 235 -> CP LOC: 264 (112.3%)
const std = @import("std");
import { randomInt } from "cap:crypto";
import { toLowerByte, toUpperByte, isDigit, hexVal } from "cap:ascii";

pub type RandIntFn = *const fn (i64, i64) i64;

pub struct CharRange {
    bits: [256]bool,
    pub static fn empty(): CharRange { return CharRange{ bits: std.mem.zeroes([256]bool) }; }
    pub static fn init(lo: u8, hi: u8): CharRange { let r = CharRange.empty(); r.add(lo, hi); return r; }
    pub fn add(*_, lo: u8, hi: u8) {
        let a: usize = @intCast(lo);
        while (a <= @as(usize, @intCast(hi))) { _.bits[a] = true; a += 1; }
    }
    pub fn remove(*_, ch: u8) { _.bits[@as(usize, @intCast(ch))] = false; }
    pub fn count(): usize { let n: usize = 0; for (i of 0..256) if (_.bits[i]) n += 1; return n; }
    pub fn nth(target: usize): u8 {
        let idx: usize = 0;
        for (i of 0..256) if (_.bits[i]) { if (idx == target) return @intCast(i); idx += 1; }
        return 0;
    }
}

fn flipCase(ch: u8): u8 {
    if (ch >= 'a' && ch <= 'z') return toUpperByte(ch);
    if (ch >= 'A' && ch <= 'Z') return toLowerByte(ch);
    return ch;
}

fn addShorthand(set: *CharRange, esc: u8): bool {
    let base = CharRange.empty();
    const lower = toLowerByte(esc);
    if (lower == 'd') { base.add('0', '9'); }
    else if (lower == 'w') { base.add('0', '9'); base.add('A', 'Z'); base.add('a', 'z'); base.add('_', '_'); }
    else if (lower == 's') { base.add(' ', ' '); base.add('\t', '\t'); base.add('\n', '\n'); base.add('\r', '\r'); }
    else return false;
    const neg = esc != lower;
    for (i of 0..256) if (if (neg) !base.bits[i] else base.bits[i]) set.bits[i] = true;
    return true;
}

fn decodeEscape(pat: string, idx: *usize): u8 {
    if (idx.* >= pat.len) return '\\';
    const ch = pat[idx.*];
    idx.* += 1;
    if (ch == 'n') return '\n';
    if (ch == 'r') return '\r';
    if (ch == 't') return '\t';
    if (ch == 'x' && idx.* + 1 < pat.len) {
        if (h1 := hexVal(pat[idx.*])) if (h2 := hexVal(pat[idx.* + 1])) { idx.* += 2; return (h1 << 4) | h2; }
    }
    return ch;
}

struct GroupStore { starts: [10]usize, lens: [10]usize, has: [10]bool, count: usize }

pub struct RandExp {
    pattern: string,
    ignoreCase: bool,
    multiline: bool,
    max: usize,
    defaultRange: CharRange,
    customRandInt: RandIntFn?,

    pub static fn init(pattern: string, flags: string): RandExp {
        let ic = false;
        let ml = false;
        for (i of 0..flags.len) { if (flags[i] == 'i') ic = true; if (flags[i] == 'm') ml = true; }
        return RandExp{
            pattern: pattern, ignoreCase: ic, multiline: ml, max: 100,
            defaultRange: CharRange.init(32, 126), customRandInt: null,
        };
    }

    pub fn randInt(a: i64, b: i64): i64 {
        if (a >= b) return a;
        if (cb := _.customRandInt) return cb(a, b);
        return randomInt(a, b + 1);
    }

    fn emitSet(alloc: std.mem.Allocator, set: CharRange, reps: usize, out: *std.ArrayList(u8)): !void {
        let filtered = CharRange.empty();
        for (i of 0..256) if (set.bits[i] && _.defaultRange.bits[i]) filtered.bits[i] = true;
        const total = filtered.count();
        if (total == 0) return;
        for (r of 0..reps) {
            const choice: usize = @intCast(_.randInt(0, @as(i64, @intCast(total - 1))));
            try out.append(alloc, filtered.nth(choice));
            * = r;
        }
    }

    fn parseQuantifier(pat: string, pos: *usize): usize {
        if (pos.* >= pat.len) return 1;
        const ch = pat[pos.*];
        let min_q: usize = 1; let max_q: usize = 1; let has_q = false;
        if (ch == '?') { min_q = 0; max_q = 1; pos.* += 1; has_q = true; }
        else if (ch == '*') { min_q = 0; max_q = _.max; pos.* += 1; has_q = true; }
        else if (ch == '+') { min_q = 1; max_q = 1 + _.max; pos.* += 1; has_q = true; }
        else if (ch == '{') {
            let p = pos.* + 1; let n1: usize = 0; let has_d = false;
            while (p < pat.len && isDigit(pat[p])) { n1 = n1 * 10 + @as(usize, @intCast(pat[p] - '0')); p += 1; has_d = true; }
            if (has_d && p < pat.len && pat[p] == '}') { min_q = n1; max_q = n1; pos.* = p + 1; has_q = true; }
            else if (has_d && p < pat.len && pat[p] == ',') {
                p += 1; let n2: usize = 0; let has_d2 = false;
                while (p < pat.len && isDigit(pat[p])) { n2 = n2 * 10 + @as(usize, @intCast(pat[p] - '0')); p += 1; has_d2 = true; }
                if (p < pat.len && pat[p] == '}') { min_q = n1; max_q = if (has_d2) n2 else n1 + _.max; pos.* = p + 1; has_q = true; }
            }
        }
        if (has_q && pos.* < pat.len && pat[pos.*] == '?') pos.* += 1;
        if (!has_q) return 1;
        return @intCast(_.randInt(@as(i64, @intCast(min_q)), @as(i64, @intCast(max_q))));
    }

    fn genAlternation(alloc: std.mem.Allocator, pat: string, out: *std.ArrayList(u8), groups: *GroupStore): !void {
        let alts = std.mem.zeroes([32]usize); let ends = std.mem.zeroes([32]usize);
        let n_alts: usize = 0; let start: usize = 0; let depth: usize = 0; let in_cls = false; let i: usize = 0;
        while (i < pat.len) {
            const c = pat[i];
            if (c == '\\') { i += 2; continue; }
            if (c == '[') { in_cls = true; i += 1; continue; }
            if (c == ']' && in_cls) { in_cls = false; i += 1; continue; }
            if (!in_cls) {
                if (c == '(') depth += 1; else if (c == ')' && depth > 0) depth -= 1;
                else if (c == '|' && depth == 0 && n_alts < 31) { alts[n_alts] = start; ends[n_alts] = i; n_alts += 1; start = i + 1; }
            }
            i += 1;
        }
        alts[n_alts] = start; ends[n_alts] = pat.len; n_alts += 1;
        const pick: usize = @intCast(_.randInt(0, @as(i64, @intCast(n_alts - 1))));
        try _.genSeq(alloc, pat[alts[pick]..ends[pick]], out, groups);
    }

    fn genSeq(alloc: std.mem.Allocator, pat: string, out: *std.ArrayList(u8), groups: *GroupStore): !void {
        let i: usize = 0;
        while (i < pat.len) {
            const c = pat[i];
            if (c == '^' || c == '$') { i += 1; continue; }
            if (c == '(') {
                let depth: usize = 1;
                let j = i + 1;
                let in_cls = false;
                while (j < pat.len && depth > 0) {
                    if (pat[j] == '\\') { j += 2; continue; }
                    if (pat[j] == '[') in_cls = true; else if (pat[j] == ']') in_cls = false;
                    else if (!in_cls && pat[j] == '(') depth += 1; else if (!in_cls && pat[j] == ')') depth -= 1;
                    j += 1;
                }
                const inner_end = if (depth == 0) j - 1 else j;
                let inner_start = i + 1;
                let remember = true;
                let ignore_group = false;
                if (inner_start + 1 < inner_end && pat[inner_start] == '?') {
                    const kind = pat[inner_start + 1];
                    if (kind == ':') { remember = false; inner_start += 2; }
                    else if (kind == '=' || kind == '!') { ignore_group = true; remember = false; }
                }
                let qpos = j;
                const reps = _.parseQuantifier(pat, &qpos);
                i = qpos;
                if (ignore_group) continue;
                let gidx: usize = 0;
                if (remember && groups.count < 10) { gidx = groups.count; groups.count += 1; }
                for (r of 0..reps) {
                    const st = out.items.len;
                    try _.genAlternation(alloc, pat[inner_start..inner_end], out, groups);
                    if (remember && gidx < 10) { groups.starts[gidx] = st; groups.lens[gidx] = out.items.len - st; groups.has[gidx] = true; }
                    * = r;
                }
                continue;
            }
            if (c == '[') {
                let j = i + 1;
                let neg = false;
                if (j < pat.len && pat[j] == '^') { neg = true; j += 1; }
                let set = CharRange.empty();
                while (j < pat.len && pat[j] != ']') {
                    let ch: u8 = pat[j];
                    if (ch == '\\' && j + 1 < pat.len) {
                        j += 1;
                        if (addShorthand(&set, pat[j])) { j += 1; continue; }
                        ch = decodeEscape(pat, &j);
                    } else { j += 1; }
                    if (j + 1 < pat.len && pat[j] == '-' && pat[j + 1] != ']') {
                        j += 1;
                        let hi: u8 = pat[j];
                        if (hi == '\\' && j + 1 < pat.len) { j += 1; hi = decodeEscape(pat, &j); } else { j += 1; }
                        if (ch <= hi) set.add(ch, hi);
                    } else { set.add(ch, ch); }
                }
                if (j < pat.len && pat[j] == ']') j += 1;
                if (_.ignoreCase) {
                    let extra = set;
                    for (k of 0..256) if (set.bits[k]) extra.bits[@as(usize, @intCast(flipCase(@intCast(k))))] = true;
                    set = extra;
                }
                if (neg) for (k of 0..256) set.bits[k] = !set.bits[k];
                let qpos = j;
                const reps = _.parseQuantifier(pat, &qpos);
                i = qpos;
                try _.emitSet(alloc, set, reps, out);
                continue;
            }
            if (c == '.') {
                let set = _.defaultRange;
                set.remove('\n');
                let qpos = i + 1;
                const reps = _.parseQuantifier(pat, &qpos);
                i = qpos;
                try _.emitSet(alloc, set, reps, out);
                continue;
            }
            if (c == '\\' && i + 1 < pat.len) {
                const nxt = pat[i + 1];
                if (nxt == 'b' || nxt == 'B') { i += 2; continue; }
                if (nxt >= '1' && nxt <= '9') {
                    const gnum: usize = @intCast(nxt - '1');
                    let qpos = i + 2;
                    const reps = _.parseQuantifier(pat, &qpos);
                    i = qpos;
                    if (groups.has[gnum]) {
                        for (r of 0..reps) {
                            for (k of 0..groups.lens[gnum]) try out.append(alloc, out.items[groups.starts[gnum] + k]);
                            * = r;
                        }
                    }
                    continue;
                }
                let set = CharRange.empty();
                if (addShorthand(&set, nxt)) {
                    let qpos = i + 2;
                    const reps = _.parseQuantifier(pat, &qpos);
                    i = qpos;
                    try _.emitSet(alloc, set, reps, out);
                    continue;
                }
                let ep = i + 1;
                const lit = decodeEscape(pat, &ep);
                const reps = _.parseQuantifier(pat, &ep);
                i = ep;
                for (r of 0..reps) { try out.append(alloc, if (_.ignoreCase && _.randInt(0, 1) == 0) flipCase(lit) else lit); * = r; }
                continue;
            }
            let qpos = i + 1;
            const reps = _.parseQuantifier(pat, &qpos);
            i = qpos;
            for (r of 0..reps) { try out.append(alloc, if (_.ignoreCase && _.randInt(0, 1) == 0) flipCase(c) else c); * = r; }
        }
    }

    pub fn gen(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        let groups = std.mem.zeroes(GroupStore);
        try _.genAlternation(alloc, _.pattern, &out, &groups);
        return out.toOwnedSlice(alloc);
    }
}

pub fn randexp(alloc: std.mem.Allocator, pattern: string, flags: string): ![]u8 {
    const re = RandExp.init(pattern, flags);
    return re.gen(alloc);
}
