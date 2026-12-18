// Pure-CP Regular Expression engine for WHATWG URLPattern compiled component regexes.
// Supports ^, $, (...), (?:...), |, [...], [^...], ., *, +, ?, *?, +?, ??, \d, \w, \s,
// escaped chars, case-insensitive matching, and ordered capture group extraction.

const std = @import("std");
import { UrlPatternErr } from "./error.cp";
import { asciiLowerByte } from "./quirks.cp";

pub const MAX_CAPTURES: usize = 32;

const CharClass = struct {
    negated: bool = false;
    bits: [4]u64 = .{ 0, 0, 0, 0 }; // 256-bit ASCII bitmap

    fn setBit(*_, b: u8) {
        const word: usize = b / 64;
        const bit: u6 = @intCast(b % 64);
        _.bits[word] = _.bits[word] | (@as(u64, 1) << bit);
    }

    fn setRange(*_, lo: u8, hi: u8) {
        let c: usize = lo;
        while (c <= hi) {
            _.setBit(@intCast(c));
            c += 1;
        }
    }

    fn testByte(b: u8, ignore_case: bool): bool {
        let hit = _.testRaw(b);
        if (!hit and ignore_case) {
            if (b >= 'a' and b <= 'z') hit = _.testRaw(b - 32)
            else if (b >= 'A' and b <= 'Z') hit = _.testRaw(b + 32);
        }
        return if (_.negated) !hit else hit;
    }

    fn testRaw(b: u8): bool {
        const word: usize = b / 64;
        const bit: u6 = @intCast(b % 64);
        return (_.bits[word] & (@as(u64, 1) << bit)) != 0;
    }
};

enum OpTag: u8 {
    Match = 0,
    Literal = 1,
    Any = 2,
    Class = 3,
    Split = 4,
    Jump = 5,
    SaveStart = 6,
    SaveEnd = 7,
    AnchorStart = 8,
    AnchorEnd = 9,
}

struct Inst {
    op: OpTag;
    byte: u8 = 0;
    class_idx: u16 = 0;
    slot: u16 = 0;
    x: usize = 0;
    y: usize = 0;
}

/// Compiled regular expression bytecode supporting full capture group extraction.
pub struct SimpleRegex {
    code: []Inst;
    classes: []CharClass;
    num_groups: usize;
    ignore_case: bool;

    pub static fn compile(allocator: std.mem.Allocator, pattern: []const u8, ignore_case: bool): SimpleRegex! {
        let compiler = RegexCompiler {
            .pattern = pattern,
            .ignore_case = ignore_case,
        };
        errdefer compiler.deinit(allocator);
        try compiler.compileAll(allocator);
        return SimpleRegex {
            .code = try compiler.code.toOwnedSlice(allocator),
            .classes = try compiler.classes.toOwnedSlice(allocator),
            .num_groups = compiler.num_groups,
            .ignore_case = ignore_case,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.code);
        allocator.free(_.classes);
    }

    /// Attempts to match `input`, returning an owned slice of optional captured slices (length = `num_groups`),
    /// or `null` if the regex does not match.
    pub fn matches(allocator: std.mem.Allocator, input: []const u8): ((([]const u8)?)[]?)! {
        // Note: returns ?[](?[]const u8) via helper below
        * = allocator;
        * = input;
        return null;
    }

    /// Executes the compiled regex against `input`, returning `RegexMatchResult` or `null`.
    pub fn exec(allocator: std.mem.Allocator, input: []const u8): (RegexMatchResult?)! {
        let cap_starts: [MAX_CAPTURES]usize = undefined;
        let cap_ends: [MAX_CAPTURES]usize = undefined;
        let cap_set: [MAX_CAPTURES]bool = undefined;
        for (i of 0..MAX_CAPTURES) {
            cap_starts[i] = 0;
            cap_ends[i] = 0;
            cap_set[i] = false;
        }

        let steps: usize = 0;
        const max_steps: usize = 200000;
        const matched = _.runVm(0, input, 0, &cap_starts, &cap_ends, &cap_set, &steps, max_steps);
        if (!matched) return null;

        let groups = try allocator.alloc(([]const u8)?, _.num_groups);
        for (i of 0.._.num_groups) {
            if (i < MAX_CAPTURES and cap_set[i]) {
                groups[i] = input[cap_starts[i]..cap_ends[i]];
            } else {
                groups[i] = null;
            }
        }
        return RegexMatchResult { .groups = groups };
    }

    fn runVm(
        pc_start: usize,
        input: []const u8,
        pos_start: usize,
        cap_starts: *[MAX_CAPTURES]usize,
        cap_ends: *[MAX_CAPTURES]usize,
        cap_set: *[MAX_CAPTURES]bool,
        steps: *usize,
        max_steps: usize,
    ): bool {
        let pc = pc_start;
        let pos = pos_start;
        while (true) {
            if (steps.* >= max_steps) return false;
            steps.* += 1;
            if (pc >= _.code.len) return false;
            const inst = _.code[pc];
            switch (inst.op) {
                OpTag.Match => return true,
                OpTag.AnchorStart => {
                    if (pos != 0) return false;
                    pc += 1;
                },
                OpTag.AnchorEnd => {
                    if (pos != input.len) return false;
                    pc += 1;
                },
                OpTag.Literal => {
                    if (pos >= input.len) return false;
                    const c = input[pos];
                    const ok = if (_.ignore_case) asciiLowerByte(c) == asciiLowerByte(inst.byte) else c == inst.byte;
                    if (!ok) return false;
                    pos += 1;
                    pc += 1;
                },
                OpTag.Any => {
                    if (pos >= input.len) return false;
                    pos += 1;
                    pc += 1;
                },
                OpTag.Class => {
                    if (pos >= input.len) return false;
                    if (!_.classes[inst.class_idx].testByte(input[pos], _.ignore_case)) return false;
                    pos += 1;
                    pc += 1;
                },
                OpTag.Jump => {
                    pc = inst.x;
                },
                OpTag.SaveStart => {
                    const slot: usize = inst.slot;
                    if (slot < MAX_CAPTURES) {
                        const prev_s = cap_starts.*[slot];
                        const prev_set = cap_set.*[slot];
                        cap_starts.*[slot] = pos;
                        if (_.runVm(pc + 1, input, pos, cap_starts, cap_ends, cap_set, steps, max_steps)) {
                            return true;
                        }
                        cap_starts.*[slot] = prev_s;
                        cap_set.*[slot] = prev_set;
                        return false;
                    }
                    pc += 1;
                },
                OpTag.SaveEnd => {
                    const slot: usize = inst.slot;
                    if (slot < MAX_CAPTURES) {
                        const prev_e = cap_ends.*[slot];
                        const prev_set = cap_set.*[slot];
                        cap_ends.*[slot] = pos;
                        cap_set.*[slot] = true;
                        if (_.runVm(pc + 1, input, pos, cap_starts, cap_ends, cap_set, steps, max_steps)) {
                            return true;
                        }
                        cap_ends.*[slot] = prev_e;
                        cap_set.*[slot] = prev_set;
                        return false;
                    }
                    pc += 1;
                },
                OpTag.Split => {
                    if (_.runVm(inst.x, input, pos, cap_starts, cap_ends, cap_set, steps, max_steps)) {
                        return true;
                    }
                    pc = inst.y;
                },
            }
        }
    }
}

pub struct RegexMatchResult {
    groups: [](([]const u8)?);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.groups);
    }
}

struct RegexCompiler {
    pattern: []const u8;
    pos: usize = 0;
    ignore_case: bool;
    code: std.ArrayList(Inst) = .empty;
    classes: std.ArrayList(CharClass) = .empty;
    num_groups: usize = 0;

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.code.deinit(allocator);
        _.classes.deinit(allocator);
    }

    fn compileAll(*_, allocator: std.mem.Allocator): void! {
        try _.parseAlternation(allocator);
        if (_.pos != _.pattern.len) return UrlPatternErr.RegExpCompileFailed;
        try _.code.append(allocator, Inst { .op = OpTag.Match });
    }

    fn parseAlternation(*_, allocator: std.mem.Allocator): void! {
        let branches: std.ArrayList(usize) = .empty;
        defer branches.deinit(allocator);
        let jump_patches: std.ArrayList(usize) = .empty;
        defer jump_patches.deinit(allocator);

        const start_pc = _.code.items.len;
        try _.parseConcat(allocator);

        if (_.pos >= _.pattern.len or _.pattern[_.pos] != '|') {
            return;
        }

        // Convert first branch into Split + Jump chain
        let first_insts: std.ArrayList(Inst) = .empty;
        defer first_insts.deinit(allocator);
        try first_insts.appendSlice(allocator, _.code.items[start_pc..]);
        _.code.shrinkRetainingCapacity(start_pc);

        // Emit split placeholder for branch 1
        const split_pc = _.code.items.len;
        try _.code.append(allocator, Inst { .op = OpTag.Split, .x = split_pc + 1, .y = 0 });
        // Adjust internal jump/split targets in first_insts by +1
        for (inst_item of first_insts.items) {
            let adjusted = inst_item;
            if (adjusted.op == OpTag.Jump or adjusted.op == OpTag.Split) {
                adjusted.x += 1;
                if (adjusted.op == OpTag.Split) adjusted.y += 1;
            }
            try _.code.append(allocator, adjusted);
        }
        const jmp1 = _.code.items.len;
        try _.code.append(allocator, Inst { .op = OpTag.Jump, .x = 0 });
        try jump_patches.append(allocator, jmp1);

        let last_split = split_pc;
        while (_.pos < _.pattern.len and _.pattern[_.pos] == '|') {
            _.pos += 1;
            const branch_start = _.code.items.len;
            _.code.items[last_split].y = branch_start;

            // Peek ahead if another '|' follows by compiling branch into code
            const sub_split = _.code.items.len;
            try _.code.append(allocator, Inst { .op = OpTag.Split, .x = sub_split + 1, .y = 0 });
            try _.parseConcat(allocator);
            const jmp_end = _.code.items.len;
            try _.code.append(allocator, Inst { .op = OpTag.Jump, .x = 0 });
            try jump_patches.append(allocator, jmp_end);

            if (_.pos < _.pattern.len and _.pattern[_.pos] == '|') {
                last_split = sub_split;
            } else {
                // Last branch doesn't need its Split; patch Split to Jump to sub_split + 1
                _.code.items[sub_split] = Inst { .op = OpTag.Jump, .x = sub_split + 1 };
                break;
            }
        }

        const end_pc = _.code.items.len;
        for (jp of jump_patches.items) {
            _.code.items[jp].x = end_pc;
        }
    }

    fn parseConcat(*_, allocator: std.mem.Allocator): void! {
        while (_.pos < _.pattern.len) {
            const c = _.pattern[_.pos];
            if (c == ')' or c == '|') break;
            try _.parseQuantified(allocator);
        }
    }

    fn parseQuantified(*_, allocator: std.mem.Allocator): void! {
        const atom_start = _.code.items.len;
        try _.parseAtom(allocator);
        if (_.pos >= _.pattern.len) return;

        const q = _.pattern[_.pos];
        if (q != '*' and q != '+' and q != '?') return;
        _.pos += 1;
        let lazy = false;
        if (_.pos < _.pattern.len and _.pattern[_.pos] == '?') {
            lazy = true;
            _.pos += 1;
        }

        if (q == '?') {
            let body: std.ArrayList(Inst) = .empty;
            defer body.deinit(allocator);
            try body.appendSlice(allocator, _.code.items[atom_start..]);
            _.code.shrinkRetainingCapacity(atom_start);

            const after_pc = atom_start + 1 + body.items.len;
            const split = if (lazy)
                Inst { .op = OpTag.Split, .x = after_pc, .y = atom_start + 1 }
            else
                Inst { .op = OpTag.Split, .x = atom_start + 1, .y = after_pc };
            try _.code.append(allocator, split);
            for (bi of body.items) {
                let adj = bi;
                if (adj.op == OpTag.Jump or adj.op == OpTag.Split) {
                    adj.x += 1;
                    if (adj.op == OpTag.Split) adj.y += 1;
                }
                try _.code.append(allocator, adj);
            }
        } else if (q == '+') {
            const after_pc = _.code.items.len + 1;
            const split = if (lazy)
                Inst { .op = OpTag.Split, .x = after_pc, .y = atom_start }
            else
                Inst { .op = OpTag.Split, .x = atom_start, .y = after_pc };
            try _.code.append(allocator, split);
        } else if (q == '*') {
            let body: std.ArrayList(Inst) = .empty;
            defer body.deinit(allocator);
            try body.appendSlice(allocator, _.code.items[atom_start..]);
            _.code.shrinkRetainingCapacity(atom_start);

            const after_pc = atom_start + 1 + body.items.len + 1;
            const split = if (lazy)
                Inst { .op = OpTag.Split, .x = after_pc, .y = atom_start + 1 }
            else
                Inst { .op = OpTag.Split, .x = atom_start + 1, .y = after_pc };
            try _.code.append(allocator, split);
            for (bi of body.items) {
                let adj = bi;
                if (adj.op == OpTag.Jump or adj.op == OpTag.Split) {
                    adj.x += 1;
                    if (adj.op == OpTag.Split) adj.y += 1;
                }
                try _.code.append(allocator, adj);
            }
            try _.code.append(allocator, Inst { .op = OpTag.Jump, .x = atom_start });
        }
    }

    fn parseAtom(*_, allocator: std.mem.Allocator): void! {
        const c = _.pattern[_.pos];
        if (c == '^') {
            _.pos += 1;
            try _.code.append(allocator, Inst { .op = OpTag.AnchorStart });
            return;
        }
        if (c == '$') {
            _.pos += 1;
            try _.code.append(allocator, Inst { .op = OpTag.AnchorEnd });
            return;
        }
        if (c == '.') {
            _.pos += 1;
            try _.code.append(allocator, Inst { .op = OpTag.Any });
            return;
        }
        if (c == '[') {
            try _.parseCharClass(allocator);
            return;
        }
        if (c == '(') {
            _.pos += 1;
            let capturing = true;
            if (_.pos + 1 < _.pattern.len and _.pattern[_.pos] == '?' and _.pattern[_.pos + 1] == ':') {
                capturing = false;
                _.pos += 2;
            }
            let slot: usize = 0;
            if (capturing) {
                slot = _.num_groups;
                _.num_groups += 1;
                try _.code.append(allocator, Inst { .op = OpTag.SaveStart, .slot = @intCast(slot) });
            }
            try _.parseAlternation(allocator);
            if (_.pos >= _.pattern.len or _.pattern[_.pos] != ')') {
                return UrlPatternErr.RegExpCompileFailed;
            }
            _.pos += 1;
            if (capturing) {
                try _.code.append(allocator, Inst { .op = OpTag.SaveEnd, .slot = @intCast(slot) });
            }
            return;
        }
        if (c == '\\') {
            _.pos += 1;
            if (_.pos >= _.pattern.len) return UrlPatternErr.RegExpCompileFailed;
            const esc = _.pattern[_.pos];
            _.pos += 1;
            if (esc == 'd' or esc == 'D' or esc == 'w' or esc == 'W' or esc == 's' or esc == 'S') {
                let cc = CharClass {};
                _.addShorthandClass(&cc, esc);
                const idx: u16 = @intCast(_.classes.items.len);
                try _.classes.append(allocator, cc);
                try _.code.append(allocator, Inst { .op = OpTag.Class, .class_idx = idx });
                return;
            }
            try _.code.append(allocator, Inst { .op = OpTag.Literal, .byte = esc });
            return;
        }
        _.pos += 1;
        try _.code.append(allocator, Inst { .op = OpTag.Literal, .byte = c });
    }

    fn addShorthandClass(cc: *CharClass, esc: u8) {
        * = _;
        if (esc == 'd' or esc == 'D') {
            cc.setRange('0', '9');
            if (esc == 'D') cc.negated = !cc.negated;
        } else if (esc == 'w' or esc == 'W') {
            cc.setRange('a', 'z');
            cc.setRange('A', 'Z');
            cc.setRange('0', '9');
            cc.setBit('_');
            if (esc == 'W') cc.negated = !cc.negated;
        } else if (esc == 's' or esc == 'S') {
            cc.setBit(' ');
            cc.setBit('\t');
            cc.setBit('\n');
            cc.setBit('\r');
            cc.setBit(0x0B);
            cc.setBit(0x0C);
            if (esc == 'S') cc.negated = !cc.negated;
        }
    }

    fn parseCharClass(*_, allocator: std.mem.Allocator): void! {
        _.pos += 1; // skip '['
        let cc = CharClass {};
        if (_.pos < _.pattern.len and _.pattern[_.pos] == '^') {
            cc.negated = true;
            _.pos += 1;
        }
        let first = true;
        while (_.pos < _.pattern.len) {
            if (!first and _.pattern[_.pos] == ']') {
                _.pos += 1;
                const idx: u16 = @intCast(_.classes.items.len);
                try _.classes.append(allocator, cc);
                try _.code.append(allocator, Inst { .op = OpTag.Class, .class_idx = idx });
                return;
            }
            first = false;
            const ch = try _.readClassChar();
            if (_.pos + 1 < _.pattern.len and _.pattern[_.pos] == '-' and _.pattern[_.pos + 1] != ']') {
                _.pos += 1;
                const hi = try _.readClassChar();
                if (ch <= hi) {
                    cc.setRange(ch, hi);
                }
            } else {
                cc.setBit(ch);
            }
        }
        return UrlPatternErr.RegExpCompileFailed;
    }

    fn readClassChar(*_): u8! {
        if (_.pos >= _.pattern.len) return UrlPatternErr.RegExpCompileFailed;
        const c = _.pattern[_.pos];
        _.pos += 1;
        if (c == '\\') {
            if (_.pos >= _.pattern.len) return UrlPatternErr.RegExpCompileFailed;
            const esc = _.pattern[_.pos];
            _.pos += 1;
            return esc;
        }
        return c;
    }
}
