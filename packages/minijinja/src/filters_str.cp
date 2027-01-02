// Built-in string & text filters for MiniJinja:
// `lower`, `upper`, `title`, `capitalize`, `trim`, `replace`, `split`, `lines`,
// `indent`, `urlencode`, `escape`/`e`, `safe`, `string`, `format`, `truncate`,
// `wordwrap`, `center`, `striptags`, `filesizeformat`.
// Ported from `minijinja@3.1.0/src/filters.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { isSpace, isAlpha, isAlnum, toLowerByte, toUpperByte } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import {
    AutoEscape,
    AutoEscapeKind,
    escapeHtmlAlloc,
    urlEncodeAlloc,
    indexOfSlice,
    writeHtmlEscaped,
} from "./utils.cp";
import { Value, ValueKind, SeqData } from "./value/value_core.cp";
import { coerceToStringAlloc } from "./value/value_ops.cp";
import { SplitArgs } from "./value/value_argtypes.cp";
import { formatPrintfAlloc } from "./formatting.cp";

/// Converts a value to lowercase (`{{ "HELLO" | lower }}` -> `"hello"`).
pub fn filterLower(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("lower takes no arguments") };
    let s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i] = toLowerByte(s[i]);
    }
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

/// Converts a value to uppercase (`{{ "hello" | upper }}` -> `"HELLO"`).
pub fn filterUpper(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("upper takes no arguments") };
    let s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i] = toUpperByte(s[i]);
    }
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

/// Converts a string to titlecase (`{{ "hello world" | title }}` -> `"Hello World"`).
pub fn filterTitle(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("title takes no arguments") };
    let s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let capitalize_next = true;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (isSpace(b) || b == '-' || b == '_' || b == '/' || b == '.') {
            capitalize_next = true;
        } else if (isAlpha(b)) {
            s[i] = if (capitalize_next) toUpperByte(b) else toLowerByte(b);
            capitalize_next = false;
        } else {
            capitalize_next = false;
        }
    }
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

/// Capitalizes the first character and lowercases the rest (`{{ "hELLO" | capitalize }}` -> `"Hello"`).
pub fn filterCapitalize(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("capitalize takes no arguments") };
    let s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    if (s.len > 0) {
        s[0] = toUpperByte(s[0]);
        let i: usize = 1;
        while (i < s.len) : (i += 1) {
            s[i] = toLowerByte(s[i]);
        }
    }
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

/// Strips leading and trailing whitespace or specified characters (`{{ " hi " | trim }}`).
pub fn filterTrim(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(1)) return Result(Value){ .Err = err };

    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }

    const chars_opt = sa.getStrArg(0, "chars");
    let start: usize = 0;
    let end: usize = s.len;

    if (chars := chars_opt) {
        while (start < end && byteInSet(s[start], chars)) : (start += 1) {}
        while (end > start && byteInSet(s[end - 1], chars)) : (end -= 1) {}
    } else {
        while (start < end && isSpace(s[start])) : (start += 1) {}
        while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    }
    const trimmed = unsafe { alloc.dupe(u8, s[start..end]) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromStrTake(trimmed) };
}

fn byteInSet(b: u8, set: []const u8): bool {
    let i: usize = 0;
    while (i < set.len) : (i += 1) {
        if (set[i] == b) return true;
    }
    return false;
}

/// Replaces occurrences of `old` with `new`, optionally capped by `count` (`replace(old, new, count?)`).
pub fn filterReplace(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectPosRange(2, 3)) return Result(Value){ .Err = err };

    const from_str = sa.positional[0].asStr() ?? return Result(Value){ .Err = MjError.invalidOperation("replace: 'old' must be a string") };
    const to_str = sa.positional[1].asStr() ?? return Result(Value){ .Err = MjError.invalidOperation("replace: 'new' must be a string") };
    const max_count: usize? = sa.getUsizeArg(2, "count");

    const src = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(src); } }

    let out = OwnedBytes.init(alloc);
    if (from_str.len == 0) {
        // Insert `to_str` between every byte (and at start/end) up to max_count
        let replaced: usize = 0;
        let i: usize = 0;
        while (i <= src.len) : (i += 1) {
            if (max_count == null || replaced < max_count.?) {
                out.appendSlice(to_str) catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                replaced += 1;
            }
            if (i < src.len) {
                out.appendByte(src[i]) catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    } else {
        let pos: usize = 0;
        let replaced: usize = 0;
        while (pos <= src.len) {
            if (max_count != null && replaced >= max_count.?) {
                out.appendSlice(src[pos..]) catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                break;
            }
            const found_opt = indexOfSlice(src[pos..], from_str);
            if (found_opt == null) {
                out.appendSlice(src[pos..]) catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                break;
            }
            const rel = found_opt.?;
            out.appendSlice(src[pos .. pos + rel]) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            out.appendSlice(to_str) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            pos += rel + from_str.len;
            replaced += 1;
        }
    }

    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = if (val.isSafe()) Value.fromSafeStrTake(owned) else Value.fromStrTake(owned) };
}

/// Splits a string by delimiter (or whitespace if none given) with optional `maxsplit`.
pub fn filterSplit(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(2)) return Result(Value){ .Err = err };

    const src = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(src); } }

    const sep_opt = sa.getStrArg(0, "sep");
    const maxsplit_opt = sa.getUsizeArg(1, "maxsplit");

    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    if (sep := sep_opt) {
        if (sep.len == 0) {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = MjError.invalidOperation("split separator cannot be empty") };
        }
        let pos: usize = 0;
        let splits: usize = 0;
        while (true) {
            if (maxsplit_opt != null && splits >= maxsplit_opt.?) {
                const v = Value.fromStrOwned(alloc, src[pos..]) catch {
                    unsafe {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    seq.push(alloc, v) catch {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
                break;
            }
            const found = indexOfSlice(src[pos..], sep);
            if (found == null) {
                const v = Value.fromStrOwned(alloc, src[pos..]) catch {
                    unsafe {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    seq.push(alloc, v) catch {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
                break;
            }
            const rel = found.?;
            const v = Value.fromStrOwned(alloc, src[pos .. pos + rel]) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, v) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
            pos += rel + sep.len;
            splits += 1;
        }
    } else {
        // Split on runs of ASCII whitespace
        let pos: usize = 0;
        let splits: usize = 0;
        while (pos < src.len) {
            while (pos < src.len && isSpace(src[pos])) : (pos += 1) {}
            if (pos >= src.len) break;
            if (maxsplit_opt != null && splits >= maxsplit_opt.?) {
                let end = src.len;
                while (end > pos && isSpace(src[end - 1])) : (end -= 1) {}
                const v = Value.fromStrOwned(alloc, src[pos..end]) catch {
                    unsafe {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    seq.push(alloc, v) catch {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
                break;
            }
            const start = pos;
            while (pos < src.len && !isSpace(src[pos])) : (pos += 1) {}
            const v = Value.fromStrOwned(alloc, src[start..pos]) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, v) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
            splits += 1;
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Splits a string into a list of lines (`\n` and `\r\n`).
pub fn filterLines(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("lines takes no arguments") };
    const src = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(src); } }

    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let pos: usize = 0;
    while (pos < src.len) {
        let end = pos;
        while (end < src.len && src[end] != '\n') : (end += 1) {}
        let content_end = end;
        if (content_end > pos && src[content_end - 1] == '\r') content_end -= 1;
        const line_v = Value.fromStrOwned(alloc, src[pos..content_end]) catch {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        unsafe {
            seq.push(alloc, line_v) catch {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        if (end >= src.len) break;
        pos = end + 1;
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Indents lines of a string (`indent(width=4, first=false, blank=false)`).
pub fn filterIndent(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(3)) return Result(Value){ .Err = err };

    let prefix_owned: ([]u8)? = null;
    defer if (p := prefix_owned) unsafe { alloc.free(p); }

    let prefix: []const u8 = "    ";
    if (w_val := sa.getValueArg(0, "width")) {
        if (ps := w_val.asStr()) {
            prefix = ps;
        } else if (wn := w_val.asUsize()) {
            const buf = unsafe { alloc.alloc(u8, wn) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            @memset(buf, ' ');
            prefix_owned = buf;
            prefix = buf;
        }
    }
    const indent_first = sa.getBoolArg(1, "first") ?? false;
    const indent_blank = sa.getBoolArg(2, "blank") ?? false;

    const src = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(src); } }

    let out = OwnedBytes.init(alloc);
    let line_num: usize = 0;
    let pos: usize = 0;
    while (pos <= src.len) {
        if (pos == src.len && line_num > 0) break;
        let end = pos;
        while (end < src.len && src[end] != '\n') : (end += 1) {}
        const line = src[pos..end];
        const is_blank = line.len == 0 || (line.len == 1 && line[0] == '\r');
        const should_indent = (line_num > 0 || indent_first) && (!is_blank || indent_blank);
        if (should_indent) {
            out.appendSlice(prefix) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        out.appendSlice(line) catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        if (end < src.len) {
            out.appendByte('\n') catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            pos = end + 1;
            line_num += 1;
        } else {
            break;
        }
    }

    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// URL percent-encodes a string or map of query parameters (`{{ "a b" | urlencode }}`).
pub fn filterUrlencode(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("urlencode takes no arguments") };
    if (entries := val.asMapEntries()) {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            if (i > 0) out.appendByte('&') catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            const ks = coerceToStringAlloc(alloc, entries[i].key) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            defer { unsafe { alloc.free(ks); } }
            const kenc = urlEncodeAlloc(alloc, ks) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            defer { unsafe { alloc.free(kenc); } }
            const vs = coerceToStringAlloc(alloc, entries[i].val) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            defer { unsafe { alloc.free(vs); } }
            const venc = urlEncodeAlloc(alloc, vs) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            defer { unsafe { alloc.free(venc); } }
            out.appendSlice(kenc) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            out.appendByte('=') catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            out.appendSlice(venc) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const owned = out.toOwnedSlice() catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(Value){ .Ok = Value.fromStrTake(owned) };
    }
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    const enc = urlEncodeAlloc(alloc, s) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromStrTake(enc) };
}

/// HTML-escapes a value and marks the result as `safe` (already safe strings are returned unchanged).
pub fn filterEscape(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("escape takes no arguments") };
    if (val.isSafe()) {
        const cloned = val.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = cloned };
    }
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    const esc = escapeHtmlAlloc(alloc, s) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromSafeStrTake(esc) };
}

/// Marks a value as safe (exempt from auto-escaping).
pub fn filterSafe(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("safe takes no arguments") };
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromSafeStrTake(s) };
}

/// Converts any value to its string representation.
pub fn filterString(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("string takes no arguments") };
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = if (val.isSafe()) Value.fromSafeStrTake(s) else Value.fromStrTake(s) };
}

/// Applies Python `%`-style formatting (`{{ "Hi %s!" | format("CP") }}`).
pub fn filterFormat(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    const fmt_s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(fmt_s); } }
    const res = formatPrintfAlloc(alloc, fmt_s, args);
    if (res.isErr()) return Result(Value){ .Err = res.unwrapErr() };
    return Result(Value){ .Ok = Value.fromStrTake(res.unwrap()) };
}

/// Truncates a string to `length` characters (`truncate(length=255, killwords=false, end="...")`).
pub fn filterTruncate(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(3)) return Result(Value){ .Err = err };

    const max_len = sa.getUsizeArg(0, "length") ?? 255;
    const killwords = sa.getBoolArg(1, "killwords") ?? false;
    const end_str = sa.getStrArg(2, "end") ?? "...";

    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }

    if (s.len <= max_len) {
        const dup = unsafe { alloc.dupe(u8, s) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = Value.fromStrTake(dup) };
    }
    const target = if (max_len > end_str.len) max_len - end_str.len else 0;
    let cut = target;
    if (!killwords && cut > 0) {
        while (cut > 0 && !isSpace(s[cut])) : (cut -= 1) {}
        if (cut == 0) cut = target;
    }
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s[0..cut]) catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    out.appendSlice(end_str) catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Centers a string in a field of `width` characters (`center(width=80)`).
pub fn filterCenter(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(1)) return Result(Value){ .Err = err };
    const width = sa.getUsizeArg(0, "width") ?? 80;

    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    if (s.len >= width) {
        const dup = unsafe { alloc.dupe(u8, s) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = Value.fromStrTake(dup) };
    }
    const total_pad = width - s.len;
    const left_pad = total_pad / 2;
    const right_pad = total_pad - left_pad;
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < left_pad) : (i += 1) {
        out.appendByte(' ') catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    out.appendSlice(s) catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    let j: usize = 0;
    while (j < right_pad) : (j += 1) {
        out.appendByte(' ') catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Strips HTML/XML tags and collapses whitespace (`striptags`).
pub fn filterStriptags(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("striptags takes no arguments") };
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }

    let out = OwnedBytes.init(alloc);
    let in_tag = false;
    let last_ws = true;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '<') {
            in_tag = true;
            continue;
        }
        if (b == '>') {
            in_tag = false;
            continue;
        }
        if (in_tag) continue;
        if (isSpace(b)) {
            if (!last_ws) {
                out.appendByte(' ') catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                last_ws = true;
            }
        } else {
            out.appendByte(b) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            last_ws = false;
        }
    }
    while (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
        out.truncate(out.items.len - 1);
    }
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}
