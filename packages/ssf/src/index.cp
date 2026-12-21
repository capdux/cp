// Source: npm/ssf@0.11.2 (https://github.com/SheetJS/ssf, Apache-2.0) | Upstream LOC: 966 -> CP LOC: 1142 (118.2%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Options, DateCode, parseDateCode, writeDate, isDate, isGeneral } from "./date.cp";
import { FracResult, frac, commaify, generalFmtInt, generalFmtNum, writeNum } from "./number.cp";

pub {
    Options, DateCode, parseDateCode, writeDate, isDate,
    FracResult, frac, commaify, generalFmtInt, generalFmtNum, writeNum
};

pub const VERSION: []const u8 = "0.11.2";

pub const Value = union(enum) {
    number: f64,
    text: []const u8,
    boolean: bool,
    empty: void,
}

pub struct FormatTable {
    entries: [392]([]const u8)?,

    pub static fn init(): FormatTable {
        let t = FormatTable{
            entries: [null; 392],
        };
        t.initDefaults();
        return t;
    }

    pub fn initDefaults(*_) {
        _.entries[0] = "General";
        _.entries[1] = "0";
        _.entries[2] = "0.00";
        _.entries[3] = "#,##0";
        _.entries[4] = "#,##0.00";
        _.entries[9] = "0%";
        _.entries[10] = "0.00%";
        _.entries[11] = "0.00E+00";
        _.entries[12] = "# ?/?";
        _.entries[13] = "# ??/??";
        _.entries[14] = "m/d/yy";
        _.entries[15] = "d-mmm-yy";
        _.entries[16] = "d-mmm";
        _.entries[17] = "mmm-yy";
        _.entries[18] = "h:mm AM/PM";
        _.entries[19] = "h:mm:ss AM/PM";
        _.entries[20] = "h:mm";
        _.entries[21] = "h:mm:ss";
        _.entries[22] = "m/d/yy h:mm";
        _.entries[37] = "#,##0 ;(#,##0)";
        _.entries[38] = "#,##0 ;[Red](#,##0)";
        _.entries[39] = "#,##0.00;(#,##0.00)";
        _.entries[40] = "#,##0.00;[Red](#,##0.00)";
        _.entries[45] = "mm:ss";
        _.entries[46] = "[h]:mm:ss";
        _.entries[47] = "mmss.0";
        _.entries[48] = "##0.0E+0";
        _.entries[49] = "@";
        _.entries[56] = "\"上午/下午 \"hh\"時\"mm\"分\"ss\"秒 \"";
    }

    pub fn load(*_, fmt: []const u8, idx: usize?): usize {
        if (i := idx) {
            if (i < _.entries.len) {
                _.entries[i] = fmt;
                return i;
            }
            return 391;
        }
        let firstEmpty: usize? = null;
        for (i of 0.._.entries.len) {
            if (existing := _.entries[i]) {
                if (std.mem.eql(u8, existing, fmt)) return i;
            } else if (firstEmpty == null) {
                firstEmpty = i;
            }
        }
        const slot = firstEmpty orelse 391;
        _.entries[slot] = fmt;
        return slot;
    }

    pub fn resolve(idx: usize): []const u8 {
        if (idx < _.entries.len) {
            if (s := _.entries[idx]) return s;
        }
        const mapped = defaultMap(idx);
        if (mapped < _.entries.len) {
            if (s := _.entries[mapped]) return s;
        }
        if (ds := defaultStr(idx)) return ds;
        return "General";
    }
}

fn defaultMap(idx: usize): usize {
    if (idx >= 5 && idx <= 8) return 32 + idx;
    if (idx >= 23 && idx <= 26) return 0;
    if ((idx >= 27 && idx <= 31) || (idx >= 50 && idx <= 58)) return 14;
    if (idx >= 59 && idx <= 62) return idx - 58;
    if (idx >= 67 && idx <= 68) return idx - 57;
    if (idx >= 72 && idx <= 75) return idx - 58;
    if (idx >= 76 && idx <= 78) return idx - 56;
    if (idx >= 79 && idx <= 81) return idx - 34;
    return 0;
}

fn defaultStr(idx: usize): ([]const u8)? {
    return switch (idx) {
        5, 63 => "\"$\"#,##0_);\\(\"$\"#,##0\\)",
        6, 64 => "\"$\"#,##0_);[Red]\\(\"$\"#,##0\\)",
        7, 65 => "\"$\"#,##0.00_);\\(\"$\"#,##0.00\\)",
        8, 66 => "\"$\"#,##0.00_);[Red]\\(\"$\"#,##0.00\\)",
        41 => "_(* #,##0_);_(* \\(#,##0\\);_(* \"-\"_);_(@_)",
        42 => "_(\"$\"* #,##0_);_(\"$\"* \\(#,##0\\);_(\"$\"* \"-\"_);_(@_)",
        43 => "_(* #,##0.00_);_(* \\(#,##0.00\\);_(* \"-\"??_);_(@_)",
        44 => "_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)",
        else => null,
    };
}

pub fn splitFmt(allocator: std.mem.Allocator, fmt: []const u8): ![][]const u8 {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    let inStr = false;
    let j: usize = 0;
    let i: usize = 0;
    while (i < fmt.len) {
        const c = fmt[i];
        if (c == '"') {
            inStr = !inStr;
        } else if (c == '_' || c == '*' || c == '\\') {
            i += 1;
        } else if (c == ';' && !inStr) {
            try out.append(allocator, fmt[j..i]);
            j = i + 1;
        }
        i += 1;
    }
    try out.append(allocator, fmt[j..]);
    if (inStr) return error.UnterminatedString;
    return try out.toOwnedSlice(allocator);
}

struct ChosenFmt {
    flen: usize,
    fmt: []const u8,
}

fn checkCondition(v: f64, section: []const u8): bool? {
    const lb = std.mem.indexOfScalar(u8, section, '[') orelse return null;
    const rb = std.mem.indexOfScalarPos(u8, section, lb + 1, ']') orelse return null;
    const inside = section[lb + 1..rb];
    if (inside.len < 2) return null;
    let opLen: usize = 0;
    let opCode: u8 = 0;
    if (std.mem.startsWith(u8, inside, ">=")) {
        opLen = 2;
        opCode = 1;
    } else if (std.mem.startsWith(u8, inside, "<=")) {
        opLen = 2;
        opCode = 2;
    } else if (std.mem.startsWith(u8, inside, "<>")) {
        opLen = 2;
        opCode = 3;
    } else if (inside[0] == '=') {
        opLen = 1;
        opCode = 4;
    } else if (inside[0] == '>') {
        opLen = 1;
        opCode = 5;
    } else if (inside[0] == '<') {
        opLen = 1;
        opCode = 6;
    } else {
        return null;
    }
    const thresh = std.fmt.parseFloat(f64, inside[opLen..]) catch return null;
    return switch (opCode) {
        1 => v >= thresh,
        2 => v <= thresh,
        3 => v != thresh,
        4 => v == thresh,
        5 => v > thresh,
        6 => v < thresh,
        else => null,
    };
}

fn chooseFmt(allocator: std.mem.Allocator, f: []const u8, v: Value): !ChosenFmt {
    const parts = try splitFmt(allocator, f);
    defer { unsafe { allocator.free(parts); } }
    if (parts.len > 4) return error.InvalidFormat;

    let l = parts.len;
    const lat = std.mem.indexOfScalar(u8, parts[parts.len - 1], '@') != null;
    if (l < 4 && lat) l -= 1;

    switch (v) {
        .number => |num| {
            let f0: []const u8 = parts[0];
            let f1: []const u8 = parts[0];
            let f2: []const u8 = parts[0];
            if (parts.len == 1) {
                if (lat) {
                    f0 = "General";
                    f1 = "General";
                    f2 = "General";
                }
            } else if (parts.len == 2) {
                if (!lat) {
                    f1 = parts[1];
                }
            } else if (parts.len == 3) {
                if (lat) {
                    f1 = parts[1];
                } else {
                    f1 = parts[1];
                    f2 = parts[2];
                }
            } else if (parts.len == 4) {
                f1 = parts[1];
                f2 = parts[2];
            }

            if (c1 := checkCondition(num, f0)) {
                if (c1) return ChosenFmt{ flen: l, fmt: f0 };
                if (c2 := checkCondition(num, f1)) {
                    if (c2) return ChosenFmt{ flen: l, fmt: f1 };
                    return ChosenFmt{ flen: l, fmt: f2 };
                }
                return ChosenFmt{ flen: l, fmt: f1 };
            }
            const ff = if (num > 0.0) f0 else if (num < 0.0) f1 else f2;
            return ChosenFmt{ flen: l, fmt: ff };
        },
        else => {
            const textFmt = if (parts.len == 4 || lat) parts[parts.len - 1] else "@";
            return ChosenFmt{ flen: 4, fmt: textFmt };
        },
    }
}

struct Token {
    kind: u8,
    text: []const u8,
}

fn evalFmt(allocator: std.mem.Allocator, fmt: []const u8, v: Value, opts: Options, flen: usize): ![]u8 {
    let tokens = ManagedVec<Token>.init(allocator);
    let ownedSlices = ManagedVec<[]u8>.init(allocator);
    defer {
        for (s of ownedSlices.items) unsafe { allocator.free(s); }
        ownedSlices.deinit();
    }

    let dt: DateCode? = null;
    let hr: u8 = 'H';
    let lst: u8 = 't';
    let hasAmPm = false;
    let ss0: usize = 0;

    // First pass: check if AM/PM or A/P exists (forces 12-hour clock)
    if (std.mem.indexOf(u8, fmt, "AM/PM") != null || std.mem.indexOf(u8, fmt, "am/pm") != null ||
        std.mem.indexOf(u8, fmt, "A/P") != null || std.mem.indexOf(u8, fmt, "a/p") != null) {
        hr = 'h';
        hasAmPm = true;
    }
    * = hasAmPm;

    let i: usize = 0;
    while (i < fmt.len) {
        const c = fmt[i];
        if (c == 'G' && isGeneral(fmt, i)) {
            try tokens.push(Token{ kind: 'G', text: "General" });
            i += 7;
        } else if (c == '"') {
            const start = i + 1;
            i += 1;
            while (i < fmt.len && fmt[i] != '"') i += 1;
            try tokens.push(Token{ kind: 't', text: fmt[start..i] });
            if (i < fmt.len) i += 1;
        } else if (c == '\\') {
            i += 1;
            if (i < fmt.len) {
                try tokens.push(Token{ kind: 't', text: fmt[i..i + 1] });
                i += 1;
            }
        } else if (c == '_') {
            try tokens.push(Token{ kind: 't', text: " " });
            i += 2;
        } else if (c == '*') {
            i += 2;
        } else if (c == '@') {
            try tokens.push(Token{ kind: 'T', text: "@" });
            i += 1;
        } else if (c == '[') {
            const start = i;
            i += 1;
            while (i < fmt.len && fmt[i] != ']') i += 1;
            if (i < fmt.len) i += 1;
            const brk = fmt[start..i];
            if (brk.len >= 3 && (brk[1] == '$' || brk[1] == 'h' || brk[1] == 'H' || brk[1] == 'm' || brk[1] == 'M' || brk[1] == 's' || brk[1] == 'S')) {
                if (brk[1] == '$') {
                    // Currency symbol [$€-407] -> €
                    const dash = std.mem.indexOfScalar(u8, brk, '-') orelse (brk.len - 1);
                    if (dash > 2) {
                        try tokens.push(Token{ kind: 't', text: brk[2..dash] });
                    }
                } else {
                    if (dt == null) {
                        switch (v) {
                            .number => |num| {
                                dt = parseDateCode(num, opts, false);
                                if (dt == null) return try unsafe { allocator.dupe(u8, "") };
                            },
                            else => return try unsafe { allocator.dupe(u8, "") },
                        }
                    }
                    try tokens.push(Token{ kind: 'Z', text: brk });
                }
            }
        } else if (c == 'A' || c == 'a') {
            if (i + 5 <= fmt.len && std.ascii.eqlIgnoreCase(fmt[i..i + 5], "AM/PM")) {
                if (dt == null) {
                    switch (v) {
                        .number => |num| dt = parseDateCode(num, opts, false),
                        else => {},
                    }
                }
                const isPm = if (d := dt) d.H >= 12 else false;
                try tokens.push(Token{ kind: 't', text: if (isPm) "PM" else "AM" });
                i += 5;
            } else if (i + 3 <= fmt.len && std.ascii.eqlIgnoreCase(fmt[i..i + 3], "A/P")) {
                if (dt == null) {
                    switch (v) {
                        .number => |num| dt = parseDateCode(num, opts, false),
                        else => {},
                    }
                }
                const isPm = if (d := dt) d.H >= 12 else false;
                try tokens.push(Token{ kind: 't', text: if (isPm) "P" else "A" });
                i += 3;
            } else {
                try tokens.push(Token{ kind: 't', text: fmt[i..i + 1] });
                i += 1;
            }
        } else if (c == 'y' || c == 'Y' || c == 'm' || c == 'M' || c == 'd' || c == 'D' ||
            c == 'h' || c == 'H' || c == 's' || c == 'S' || c == 'b' || c == 'B' || c == 'e' || c == 'E') {
            const lc = c | 32;
            switch (v) {
                .number => |num| {
                    if (num < 0.0) return try unsafe { allocator.dupe(u8, "") };
                    if (dt == null) {
                        dt = parseDateCode(num, opts, false);
                        if (dt == null) return try unsafe { allocator.dupe(u8, "") };
                    }
                },
                else => return try unsafe { allocator.dupe(u8, "") },
            }
            const start = i;
            i += 1;
            while (i < fmt.len && (fmt[i] | 32) == lc) i += 1;
            let tkKind = lc;
            if (lc == 'm' && (lst == 'h' || lst == 'H')) tkKind = 'M';
            if (lc == 'h') tkKind = hr;
            // Check for fractional seconds .0 / .00 / .000 following 's'
            try tokens.push(Token{ kind: tkKind, text: fmt[start..i] });
            lst = tkKind;
            if (lc == 's' && i < fmt.len && fmt[i] == '.') {
                const fStart = i;
                i += 1;
                while (i < fmt.len && fmt[i] == '0') i += 1;
                ss0 = i - fStart - 1;
                try tokens.push(Token{ kind: 's', text: fmt[fStart..i] });
            }
        } else if (c == '0' || c == '#' || c == '?' || (c == '.' && i + 1 < fmt.len && (fmt[i + 1] == '0' || fmt[i + 1] == '#' || fmt[i + 1] == '?'))) {
            const start = i;
            i += 1;
            while (i < fmt.len) {
                const ch = fmt[i];
                if (ch == '0' || ch == '#' || ch == '?' || ch == '.' || ch == ',' ||
                    ch == '%' || ch == '/' || ch == 'E' || ch == 'e') {
                    i += 1;
                } else if ((ch == '+' || ch == '-') && i > start && (fmt[i - 1] == 'E' || fmt[i - 1] == 'e')) {
                    i += 1;
                } else if (ch == ' ' && std.mem.indexOfScalar(u8, fmt[i..], '/') != null) {
                    i += 1;
                } else {
                    break;
                }
            }
            try tokens.push(Token{ kind: 'n', text: fmt[start..i] });
        } else {
            try tokens.push(Token{ kind: 't', text: fmt[i..i + 1] });
            i += 1;
        }
    }

    // Second pass: if 'm' immediately precedes 's', treat 'm' as minutes ('M')
    for (idx of 0..tokens.items.len) {
        if (tokens.items[idx].kind == 'm') {
            let j = idx + 1;
            while (j < tokens.items.len && tokens.items[j].kind == 't') j += 1;
            if (j < tokens.items.len && tokens.items[j].kind == 's') {
                tokens.items[idx].kind = 'M';
            }
        }
    }

    // Render tokens
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    for (tk of tokens.items) {
        if (tk.kind == 't') {
            try out.appendSlice(allocator, tk.text);
        } else if (tk.kind == 'T') {
            switch (v) {
                .text => |s| try out.appendSlice(allocator, s),
                .boolean => |b| try out.appendSlice(allocator, if (b) "TRUE" else "FALSE"),
                .number => |num| {
                    const s = try generalFmtNum(allocator, num);
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(allocator, s);
                },
                .empty => {},
            }
        } else if (tk.kind == 'G') {
            const s = try generalFmt(allocator, v);
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        } else if (tk.kind == 'n') {
            switch (v) {
                .number => |num| {
                    // When flen > 1 (explicit negative format), negative sign is supplied by the format section
                    const effVal = if (num < 0.0 && flen > 1) -num else num;
                    const s = try writeNum(allocator, tk.text, effVal);
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(allocator, s);
                },
                else => {},
            }
        } else {
            if (d := dt) {
                const s = try writeDate(allocator, tk.kind, tk.text, d, ss0);
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            }
        }
    }

    return try out.toOwnedSlice(allocator);
}

pub fn generalFmt(allocator: std.mem.Allocator, v: Value): ![]u8 {
    return switch (v) {
        .number => |n| try generalFmtNum(allocator, n),
        .text => |s| try unsafe { allocator.dupe(u8, s) },
        .boolean => |b| try unsafe { allocator.dupe(u8, if (b) "TRUE" else "FALSE") },
        .empty => try unsafe { allocator.dupe(u8, "") },
    };
}

pub fn format(allocator: std.mem.Allocator, fmt: []const u8, v: Value, opts: Options): ![]u8 {
    let sfmt = fmt;
    if (std.mem.eql(u8, fmt, "m/d/yy")) {
        if (dnf := opts.dateNF) sfmt = dnf;
    }
    if (isGeneral(sfmt, 0)) return try generalFmt(allocator, v);
    const chosen = try chooseFmt(allocator, sfmt, v);
    if (isGeneral(chosen.fmt, 0)) return try generalFmt(allocator, v);
    switch (v) {
        .empty => return try unsafe { allocator.dupe(u8, "") },
        .text => |s| { if (s.len == 0) return try unsafe { allocator.dupe(u8, "") }; },
        else => {},
    }
    return try evalFmt(allocator, chosen.fmt, v, opts, chosen.flen);
}

pub fn formatId(allocator: std.mem.Allocator, table: *const FormatTable, fmtId: usize, v: Value, opts: Options): ![]u8 {
    if (fmtId == 14) {
        if (dnf := opts.dateNF) return try format(allocator, dnf, v, opts);
    }
    const sfmt = table.resolve(fmtId);
    return try format(allocator, sfmt, v, opts);
}
