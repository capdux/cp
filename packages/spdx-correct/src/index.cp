// Source: npm/spdx-correct@4.0.0 (jslicense/spdx-correct.js, Apache-2.0) | Upstream LOC: 386 -> CP LOC: 411 (106.5%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isValidSpdxExpression } from "../../spdx-expression-parse/src/index.cp";
import { strEq, isSpace, isDigit, isAlpha } from "cap:ascii";

pub const SpdxCorrectError = error { InvalidArgument, OutOfMemory };

pub struct CorrectOptions {
    pub upgrade: bool = true,
}

pub struct ReplacementPair {
    pub pattern: []const u8,
    pub replacement: []const u8,
}

pub const TRANSPOSITIONS: [34]ReplacementPair = [
    ReplacementPair { pattern: "GNU LESSER GENERAL PUBLIC LICENSE", replacement: "LGPL" },
    ReplacementPair { pattern: "GNU Lesser General Public License", replacement: "LGPL" },
    ReplacementPair { pattern: "GNU LESSER GENERAL PUBLIC LICENSE", replacement: "LGPL-2.1" },
    ReplacementPair { pattern: "GNU Lesser General Public License", replacement: "LGPL-2.1" },
    ReplacementPair { pattern: "LESSER GENERAL PUBLIC LICENSE", replacement: "LGPL" },
    ReplacementPair { pattern: "Lesser General Public License", replacement: "LGPL" },
    ReplacementPair { pattern: "LESSER GENERAL PUBLIC LICENSE", replacement: "LGPL-2.1" },
    ReplacementPair { pattern: "Lesser General Public License", replacement: "LGPL-2.1" },
    ReplacementPair { pattern: "Universal Permissive License", replacement: "UPL" },
    ReplacementPair { pattern: "GNU GENERAL PUBLIC LICENSE", replacement: "GPL" },
    ReplacementPair { pattern: "GNU General Public License", replacement: "GPL" },
    ReplacementPair { pattern: "Mozilla Public License", replacement: "MPL" },
    ReplacementPair { pattern: "GNU Public License", replacement: "GPL" },
    ReplacementPair { pattern: "Gnu public license", replacement: "GPL" },
    ReplacementPair { pattern: " International", replacement: "" },
    ReplacementPair { pattern: " or later", replacement: "+" },
    ReplacementPair { pattern: "GNU LGPL", replacement: "LGPL" },
    ReplacementPair { pattern: "-License", replacement: "" },
    ReplacementPair { pattern: "GNU GLP", replacement: "GPL" },
    ReplacementPair { pattern: "GNU GPL", replacement: "GPL" },
    ReplacementPair { pattern: "GNU/GPL", replacement: "GPL" },
    ReplacementPair { pattern: "Claude", replacement: "Clause" },
    ReplacementPair { pattern: "WTFGPL", replacement: "WTFPL" },
    ReplacementPair { pattern: "APGL", replacement: "AGPL" },
    ReplacementPair { pattern: "APL", replacement: "Apache" },
    ReplacementPair { pattern: "GLP", replacement: "GPL" },
    ReplacementPair { pattern: "GNU", replacement: "GPL" },
    ReplacementPair { pattern: "Gpl", replacement: "GPL" },
    ReplacementPair { pattern: "GUN", replacement: "GPL" },
    ReplacementPair { pattern: "ISD", replacement: "ISC" },
    ReplacementPair { pattern: "IST", replacement: "ISC" },
    ReplacementPair { pattern: "MTI", replacement: "MIT" },
    ReplacementPair { pattern: "WTH", replacement: "WTF" },
    ReplacementPair { pattern: "+", replacement: "" },
];

pub const LAST_RESORTS: [35]ReplacementPair = [
    ReplacementPair { pattern: "MIT +NO-FALSE-ATTRIBS", replacement: "MITNFA" },
    ReplacementPair { pattern: "2 CLAUSE", replacement: "BSD-2-Clause" },
    ReplacementPair { pattern: "2-CLAUSE", replacement: "BSD-2-Clause" },
    ReplacementPair { pattern: "3 CLAUSE", replacement: "BSD-3-Clause" },
    ReplacementPair { pattern: "3-CLAUSE", replacement: "BSD-3-Clause" },
    ReplacementPair { pattern: "ARTISTIC", replacement: "Artistic-2.0" },
    ReplacementPair { pattern: "ECLIPSE", replacement: "EPL-1.0" },
    ReplacementPair { pattern: "AFFERO", replacement: "AGPL-3.0-or-later" },
    ReplacementPair { pattern: "APACHE", replacement: "Apache-2.0" },
    ReplacementPair { pattern: "BOOST", replacement: "BSL-1.0" },
    ReplacementPair { pattern: "GPL-1", replacement: "GPL-1.0-only" },
    ReplacementPair { pattern: "GPL-2", replacement: "GPL-2.0-only" },
    ReplacementPair { pattern: "GPLV1", replacement: "GPL-1.0-only" },
    ReplacementPair { pattern: "GPLV2", replacement: "GPL-2.0-only" },
    ReplacementPair { pattern: "AGPL", replacement: "AGPL-3.0-or-later" },
    ReplacementPair { pattern: "BEER", replacement: "Beerware" },
    ReplacementPair { pattern: "CDDL", replacement: "CDDL-1.1" },
    ReplacementPair { pattern: "FUCK", replacement: "WTFPL" },
    ReplacementPair { pattern: "LGPL", replacement: "LGPL-3.0-or-later" },
    ReplacementPair { pattern: "UNLI", replacement: "Unlicense" },
    ReplacementPair { pattern: "ZLIB", replacement: "Zlib" },
    ReplacementPair { pattern: "MS-PL", replacement: "MS-PL" },
    ReplacementPair { pattern: "MS-RL", replacement: "MS-RL" },
    ReplacementPair { pattern: "NCSA", replacement: "NCSA" },
    ReplacementPair { pattern: "0BSD", replacement: "0BSD" },
    ReplacementPair { pattern: "BSD", replacement: "BSD-2-Clause" },
    ReplacementPair { pattern: "BSL", replacement: "BSL-1.0" },
    ReplacementPair { pattern: "CC0", replacement: "CC0-1.0" },
    ReplacementPair { pattern: "GNU", replacement: "GPL-3.0-or-later" },
    ReplacementPair { pattern: "GPL", replacement: "GPL-3.0-or-later" },
    ReplacementPair { pattern: "MIT", replacement: "MIT" },
    ReplacementPair { pattern: "MPL", replacement: "MPL-2.0" },
    ReplacementPair { pattern: "OFL", replacement: "OFL-1.1" },
    ReplacementPair { pattern: "UPL", replacement: "UPL-1.0" },
    ReplacementPair { pattern: "WTF", replacement: "WTFPL" },
];

pub fn valid(s: []const u8): bool {
    return s.len > 0 && isValidSpdxExpression(s);
}

fn trimSlice(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) start += 1;
    let end: usize = s.len;
    while (end > start && isSpace(s[end - 1])) end -= 1;
    return s[start..end];
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (std.ascii.toUpper(a[i]) != std.ascii.toUpper(b[i])) return false;
    }
    return true;
}

fn replaceFirst(alloc: std.mem.Allocator, s: []const u8, needle: []const u8, repl: []const u8): []u8! {
    if (needle.len == 0) return unsafe { alloc.dupe(u8, s) };
    if (pos := std.mem.indexOf(u8, s, needle)) {
        let out = try unsafe { alloc.alloc(u8, s.len - needle.len + repl.len) };
        @memcpy(out[0..pos], s[0..pos]);
        @memcpy(out[pos..(pos + repl.len)], repl);
        @memcpy(out[(pos + repl.len)..], s[(pos + needle.len)..]);
        return out;
    }
    return unsafe { alloc.dupe(u8, s) };
}

fn replaceWhitespaceRuns(alloc: std.mem.Allocator, s: []const u8, repl: []const u8): []u8! {
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (isSpace(s[i])) {
            while (i < s.len && isSpace(s[i])) i += 1;
            try buf.appendSlice(repl);
        } else {
            try buf.appendByte(s[i]);
            i += 1;
        }
    }
    return buf.toOwnedSlice();
}

fn replaceVersionPrefix(alloc: std.mem.Allocator, s: []const u8, append_dot0: bool): []u8! {
    const prefixes: [6][]const u8 = ["Version", "version", "V.", "v.", "V", "v"];
    for (i of 0..s.len) {
        let j = i;
        if (j < s.len && s[j] == ',') j += 1;
        while (j < s.len && isSpace(s[j])) j += 1;
        for (p of 0..prefixes.len) {
            const pref = prefixes[p];
            if (j + pref.len <= s.len && std.mem.eql(u8, s[j..(j + pref.len)], pref)) {
                let k = j + pref.len;
                while (k < s.len && isSpace(s[k])) k += 1;
                if (k < s.len && isDigit(s[k])) {
                    const tail = if (append_dot0) ".0" else "";
                    return std.fmt.allocPrint(alloc, "{s}-{c}{s}{s}", .{ s[0..i], s[k], tail, s[(k + 1)..] });
                }
            }
        }
    }
    return unsafe { alloc.dupe(u8, s) };
}

fn replaceCommaSpaceDigit(alloc: std.mem.Allocator, s: []const u8, append_dot0: bool): []u8! {
    for (i of 0..s.len) {
        let j = i;
        if (j < s.len && s[j] == ',') j += 1;
        while (j < s.len && isSpace(s[j])) j += 1;
        if (j < s.len && isDigit(s[j])) {
            const tail = if (append_dot0) ".0" else "";
            return std.fmt.allocPrint(alloc, "{s}-{c}{s}{s}", .{ s[0..i], s[j], tail, s[(j + 1)..] });
        }
    }
    return unsafe { alloc.dupe(u8, s) };
}

fn replaceBsdVariant(alloc: std.mem.Allocator, s: []const u8, keywords: []const []const u8, repl: []const u8, include_kw: bool): []u8! {
    for (i of 0..s.len) {
        if (i > 0 && (isAlpha(s[i - 1]) || isDigit(s[i - 1]) || s[i - 1] == '_')) continue;
        for (ki of 0..keywords.len) {
            const kw = keywords[ki];
            if (i + kw.len > s.len || !eqlIgnoreCase(s[i..(i + kw.len)], kw)) continue;
            let j = i + kw.len;
            if (j < s.len && (s[j] == '-' || s[j] == ' ')) j += 1;
            if (j + 3 > s.len || !eqlIgnoreCase(s[j..(j + 3)], "BSD")) continue;
            j += 3;
            if (j + 8 <= s.len && (s[j] == '-' || s[j] == ' ') && eqlIgnoreCase(s[(j + 1)..(j + 8)], "License")) j += 8;
            if (include_kw) {
                return std.fmt.allocPrint(alloc, "{s}{s}{s}BSD{s}", .{ s[0..i], repl, s[i..(i + kw.len)], s[j..] });
            }
            return std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ s[0..i], repl, s[j..] });
        }
    }
    return unsafe { alloc.dupe(u8, s) };
}

fn transformAttribution(alloc: std.mem.Allocator, s: []const u8, wrap_cc: bool): []u8! {
    let cur = try replaceFirst(alloc, s, "Attribution", "BY");
    let next = try replaceFirst(alloc, cur, "NonCommercial", "NC");
    unsafe { alloc.free(cur); }
    cur = next;
    next = try replaceFirst(alloc, cur, "NoDerivatives", "ND");
    unsafe { alloc.free(cur); }
    cur = next;
    let buf = OwnedBytes.init(alloc);
    let replaced_sp = false;
    for (i of 0..cur.len) {
        if (!replaced_sp && cur[i] == ' ' && i + 1 < cur.len && isDigit(cur[i + 1])) {
            try buf.appendByte('-');
            replaced_sp = true;
        } else {
            try buf.appendByte(cur[i]);
        }
    }
    unsafe { alloc.free(cur); }
    cur = try buf.toOwnedSlice();
    next = try replaceFirst(alloc, cur, " International", "");
    unsafe { alloc.free(cur); }
    cur = next;
    next = try replaceFirst(alloc, cur, "International", "");
    unsafe { alloc.free(cur); }
    if (!wrap_cc) return next;
    defer { unsafe { alloc.free(next); } }
    return std.fmt.allocPrint(alloc, "CC-{s}-4.0", .{next});
}

fn applyTransform(alloc: std.mem.Allocator, idx: usize, arg: []const u8): []u8! {
    if (idx == 0) {
        let out = try unsafe { alloc.dupe(u8, arg) };
        for (i of 0..out.len) out[i] = std.ascii.toUpper(out[i]);
        return out;
    } else if (idx == 1) {
        return unsafe { alloc.dupe(u8, trimSlice(arg)) };
    } else if (idx == 2) {
        let buf = OwnedBytes.init(alloc);
        for (i of 0..arg.len) {
            if (arg[i] != '.') try buf.appendByte(arg[i]);
        }
        return buf.toOwnedSlice();
    } else if (idx == 3) {
        return replaceWhitespaceRuns(alloc, arg, "");
    } else if (idx == 4) {
        return replaceWhitespaceRuns(alloc, arg, "-");
    } else if (idx == 5) {
        return replaceFirst(alloc, arg, "v", "-");
    } else if (idx == 6) {
        return replaceCommaSpaceDigit(alloc, arg, false);
    } else if (idx == 7) {
        return replaceCommaSpaceDigit(alloc, arg, true);
    } else if (idx == 8) {
        return replaceVersionPrefix(alloc, arg, false);
    } else if (idx == 9) {
        return replaceVersionPrefix(alloc, arg, true);
    } else if (idx == 10) {
        let out = try unsafe { alloc.dupe(u8, arg) };
        if (out.len > 0) out[0] = std.ascii.toUpper(out[0]);
        return out;
    } else if (idx == 11) {
        return replaceFirst(alloc, arg, "/", "-");
    } else if (idx == 12) {
        const tmp = try replaceVersionPrefix(alloc, arg, false);
        defer { unsafe { alloc.free(tmp); } }
        if (tmp.len > 0 && isDigit(tmp[tmp.len - 1])) return std.fmt.allocPrint(alloc, "{s}.0", .{tmp});
        return unsafe { alloc.dupe(u8, tmp) };
    } else if (idx == 13) {
        if (std.mem.indexOf(u8, arg, "3.0") != null) return std.fmt.allocPrint(alloc, "{s}-or-later", .{arg});
        return std.fmt.allocPrint(alloc, "{s}-only", .{arg});
    } else if (idx == 14) {
        return std.fmt.allocPrint(alloc, "{s}only", .{arg});
    } else if (idx == 15) {
        if (arg.len > 0 && isDigit(arg[arg.len - 1])) {
            return std.fmt.allocPrint(alloc, "{s}-{c}.0", .{ arg[0..(arg.len - 1)], arg[arg.len - 1] });
        }
        return unsafe { alloc.dupe(u8, arg) };
    } else if (idx == 16) {
        if (arg.len > 0 && isDigit(arg[arg.len - 1])) {
            let cut = arg.len - 1;
            if (cut > 0 && (arg[cut - 1] == '-' || arg[cut - 1] == ' ')) cut -= 1;
            return std.fmt.allocPrint(alloc, "{s}-{c}-Clause", .{ arg[0..cut], arg[arg.len - 1] });
        }
        return unsafe { alloc.dupe(u8, arg) };
    } else if (idx == 17) {
        for (i of 0..arg.len) {
            if ((arg[i] == '-' || arg[i] == ' ') && i + 8 < arg.len &&
                std.mem.eql(u8, arg[(i + 1)..(i + 7)], "clause") &&
                (arg[i + 7] == '-' || arg[i + 7] == ' ') && isDigit(arg[i + 8]))
            {
                return std.fmt.allocPrint(alloc, "{s}-{c}-Clause{s}", .{ arg[0..i], arg[i + 8], arg[(i + 9)..] });
            }
        }
        return unsafe { alloc.dupe(u8, arg) };
    } else if (idx == 18) {
        const kws: [3][]const u8 = ["Modified", "New", "Revised"];
        return replaceBsdVariant(alloc, arg, kws[0..], "BSD-3-Clause", false);
    } else if (idx == 19) {
        const kws: [1][]const u8 = ["Simplified"];
        return replaceBsdVariant(alloc, arg, kws[0..], "BSD-2-Clause", false);
    } else if (idx == 20) {
        const kws: [2][]const u8 = ["Free", "Net"];
        return replaceBsdVariant(alloc, arg, kws[0..], "BSD-2-Clause-", true);
    } else if (idx == 21) {
        const kws: [1][]const u8 = ["Clear"];
        return replaceBsdVariant(alloc, arg, kws[0..], "BSD-3-Clause-Clear", false);
    } else if (idx == 22) {
        const kws: [2][]const u8 = ["Old", "Original"];
        return replaceBsdVariant(alloc, arg, kws[0..], "BSD-4-Clause", false);
    } else if (idx == 23) {
        return std.fmt.allocPrint(alloc, "CC-{s}", .{arg});
    } else if (idx == 24) {
        return std.fmt.allocPrint(alloc, "CC-{s}-4.0", .{arg});
    } else if (idx == 25) {
        return transformAttribution(alloc, arg, false);
    } else {
        return transformAttribution(alloc, arg, true);
    }
}

fn validTransformation(alloc: std.mem.Allocator, identifier: []const u8): (([]u8)?)! {
    for (i of 0..27) {
        const raw = try applyTransform(alloc, @as(usize, @intCast(i)), identifier);
        defer { unsafe { alloc.free(raw); } }
        const trimmed = trimSlice(raw);
        if (!strEq(trimmed, identifier) && valid(trimmed)) {
            return try unsafe { alloc.dupe(u8, trimmed) };
        }
    }
    return null;
}

fn validLastResort(alloc: std.mem.Allocator, identifier: []const u8): (([]u8)?)! {
    let upper = try unsafe { alloc.dupe(u8, identifier) };
    defer { unsafe { alloc.free(upper); } }
    for (i of 0..upper.len) upper[i] = std.ascii.toUpper(upper[i]);
    for (i of 0..LAST_RESORTS.len) {
        if (std.mem.indexOf(u8, upper, LAST_RESORTS[i].pattern) != null) {
            return try unsafe { alloc.dupe(u8, LAST_RESORTS[i].replacement) };
        }
    }
    return null;
}

fn anyCorrectionTransform(alloc: std.mem.Allocator, identifier: []const u8): (([]u8)?)! {
    for (i of 0..TRANSPOSITIONS.len) {
        const tr = TRANSPOSITIONS[i];
        if (std.mem.indexOf(u8, identifier, tr.pattern) != null) {
            const corrected = try replaceFirst(alloc, identifier, tr.pattern, tr.replacement);
            if (valid(corrected)) return corrected;
            defer { unsafe { alloc.free(corrected); } }
            if (res := try validTransformation(alloc, corrected)) return res;
        }
    }
    return null;
}

fn anyCorrectionLastResort(alloc: std.mem.Allocator, identifier: []const u8): (([]u8)?)! {
    for (i of 0..TRANSPOSITIONS.len) {
        const tr = TRANSPOSITIONS[i];
        if (std.mem.indexOf(u8, identifier, tr.pattern) != null) {
            const corrected = try replaceFirst(alloc, identifier, tr.pattern, tr.replacement);
            defer { unsafe { alloc.free(corrected); } }
            if (res := try validLastResort(alloc, corrected)) return res;
        }
    }
    return null;
}

pub fn upgradeGPLs(alloc: std.mem.Allocator, value: []const u8): []u8! {
    const only_list: [7][]const u8 = [
        "GPL-1.0", "LGPL-1.0", "AGPL-1.0", "GPL-2.0", "LGPL-2.0", "AGPL-2.0", "LGPL-2.1",
    ];
    for (i of 0..only_list.len) {
        if (strEq(value, only_list[i])) return std.fmt.allocPrint(alloc, "{s}-only", .{value});
    }
    const plus_list: [8][]const u8 = [
        "GPL-1.0+", "GPL-2.0+", "GPL-3.0+", "LGPL-2.0+", "LGPL-2.1+", "LGPL-3.0+", "AGPL-1.0+", "AGPL-3.0+",
    ];
    for (i of 0..plus_list.len) {
        if (strEq(value, plus_list[i])) return std.fmt.allocPrint(alloc, "{s}-or-later", .{value[0..(value.len - 1)]});
    }
    const later_list: [3][]const u8 = ["GPL-3.0", "LGPL-3.0", "AGPL-3.0"];
    for (i of 0..later_list.len) {
        if (strEq(value, later_list[i])) return std.fmt.allocPrint(alloc, "{s}-or-later", .{value});
    }
    return unsafe { alloc.dupe(u8, value) };
}

fn postprocess(alloc: std.mem.Allocator, owned_val: []u8, upgrade: bool): []u8! {
    if (!upgrade) return owned_val;
    defer { unsafe { alloc.free(owned_val); } }
    return upgradeGPLs(alloc, owned_val);
}

pub fn spdxCorrect(alloc: std.mem.Allocator, identifier_in: []const u8, options: CorrectOptions): (([]u8)?)! {
    const identifier = trimSlice(identifier_in);
    if (identifier.len == 0) return SpdxCorrectError.InvalidArgument;
    if (valid(identifier)) {
        return try postprocess(alloc, try unsafe { alloc.dupe(u8, identifier) }, options.upgrade);
    }
    if (identifier[identifier.len - 1] == '+') {
        const no_plus = trimSlice(identifier[0..(identifier.len - 1)]);
        if (valid(no_plus)) return try postprocess(alloc, try unsafe { alloc.dupe(u8, no_plus) }, options.upgrade);
    }
    if (res := try validTransformation(alloc, identifier)) return try postprocess(alloc, res, options.upgrade);
    if (res := try anyCorrectionTransform(alloc, identifier)) return try postprocess(alloc, res, options.upgrade);
    if (res := try validLastResort(alloc, identifier)) return try postprocess(alloc, res, options.upgrade);
    if (res := try anyCorrectionLastResort(alloc, identifier)) return try postprocess(alloc, res, options.upgrade);
    return null;
}

pub fn correct(alloc: std.mem.Allocator, identifier_in: []const u8): (([]u8)?)! {
    return spdxCorrect(alloc, identifier_in, CorrectOptions {});
}
