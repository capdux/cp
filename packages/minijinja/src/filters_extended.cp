// Extended Jinja2/MiniJinja filters: `wordwrap`, `wordcount`, `xmlattr`, `pluralize`,
// `escape_js`, `escape_csv`, `lstrip`, `rstrip`, `pad_left`, `pad_right`, `flatten`,
// `take`, `skip`, `enumerate`, `keys`, `values`, `merge_maps`, `pick`, `omit`,
// `clamp`, `floor`, `ceil`, `sqrt`, `hex`, `bin`, `oct`, `slugify`, `split_once`, `rsplit`.
// Ported from `minijinja@3.1.0/src/filters.rs` & `minijinja-contrib` filter suite.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { isSpace, isAlpha, isAlnum, isDigit, toLowerByte, toUpperByte } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import { writeHtmlEscaped, indexOfSlice, lastIndexOfSlice, startsWith, endsWith } from "./utils.cp";
import { Value, ValueKind, SeqData, MapData } from "./value/value_core.cp";
import { coerceToStringAlloc } from "./value/value_ops.cp";
import { SplitArgs } from "./value/value_argtypes.cp";

/// Wraps text so lines are at most `width` bytes wide (`wordwrap(width=79, break_long_words=true, wrapstring="\n")`).
pub fn filterWordwrap(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const width = sa.getUsizeArg(0, "width") ?? 79;
    const break_long = sa.getBoolArg(1, "break_long_words") ?? true;
    const wrap_str = sa.getStrArg(2, "wrapstring") ?? "\n";
    if (width == 0) return Result(Value){ .Err = MjError.invalidOperation("wordwrap width must be > 0") };

    const src = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(src); } }

    let out = OwnedBytes.init(alloc);
    let line_len: usize = 0;
    let pos: usize = 0;
    while (pos < src.len) {
        if (src[pos] == '\n') {
            out.appendSlice(wrap_str) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            line_len = 0;
            pos += 1;
            continue;
        }
        if (isSpace(src[pos])) {
            pos += 1;
            continue;
        }
        const word_start = pos;
        while (pos < src.len && !isSpace(src[pos])) : (pos += 1) {}
        const word = src[word_start..pos];

        if (line_len == 0) {
            if (word.len > width && break_long) {
                let wpos: usize = 0;
                while (wpos < word.len) {
                    const take_n = if (wpos + width <= word.len) width else word.len - wpos;
                    if (wpos > 0) {
                        out.appendSlice(wrap_str) catch {
                            out.deinit();
                            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                    }
                    out.appendSlice(word[wpos .. wpos + take_n]) catch {
                        out.deinit();
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    line_len = take_n;
                    wpos += take_n;
                }
            } else {
                out.appendSlice(word) catch {
                    out.deinit();
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                line_len = word.len;
            }
        } else if (line_len + 1 + word.len <= width) {
            out.appendByte(' ') catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            out.appendSlice(word) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            line_len += 1 + word.len;
        } else {
            out.appendSlice(wrap_str) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            out.appendSlice(word) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            line_len = word.len;
        }
    }
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Counts whitespace-delimited words in a string (`wordcount`).
pub fn filterWordcount(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("wordcount takes no arguments") };
    const src = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(src); } }
    let count: usize = 0;
    let in_word = false;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (isSpace(src[i])) {
            in_word = false;
        } else if (!in_word) {
            in_word = true;
            count += 1;
        }
    }
    return Result(Value){ .Ok = Value.fromUsize(count) };
}

/// Renders a map as space-separated HTML/XML attributes (`xmlattr(autospace=true)`).
/// Skips `none` and `undefined` values; escapes keys and values; marks output `safe`.
pub fn filterXmlattr(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const autospace = sa.getBoolArg(0, "autospace") ?? true;
    const entries = val.asMapEntries() ?? return Result(Value){ .Err = MjError.invalidOperation("xmlattr requires a map") };

    let out: std.ArrayListUnmanaged(u8) = .empty;
    let written: usize = 0;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const v = entries[i].val;
        if (v.isNone() || v.isUndefined()) continue;
        if (written > 0 || autospace) {
            out.append(alloc, ' ') catch {
                out.deinit(alloc);
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const ks = coerceToStringAlloc(alloc, entries[i].key) catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer { unsafe { alloc.free(ks); } }
        writeHtmlEscaped(alloc, *out, ks) catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        out.appendSlice(alloc, "=\"") catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const vs = coerceToStringAlloc(alloc, v) catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer { unsafe { alloc.free(vs); } }
        writeHtmlEscaped(alloc, *out, vs) catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        out.append(alloc, '"') catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        written += 1;
    }
    const owned = out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromSafeStrTake(owned) };
}

/// Returns singular or plural suffix based on numeric count (`pluralize(singular="", plural="s")`).
pub fn filterPluralize(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const singular = sa.getStrArg(0, "singular") ?? "";
    const plural = sa.getStrArg(1, "plural") ?? "s";
    const count = val.asI64() ?? (if (n := val.len()) (n as i64) else 0);
    const chosen = if (count == 1 || count == -1) singular else plural;
    const dup = unsafe { alloc.dupe(u8, chosen) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromStrTake(dup) };
}

/// Strips leading whitespace or specified characters (`lstrip(chars=none)`).
pub fn filterLstrip(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const chars_opt = sa.getStrArg(0, "chars");
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    let start: usize = 0;
    if (chars := chars_opt) {
        while (start < s.len && charInSlice(s[start], chars)) : (start += 1) {}
    } else {
        while (start < s.len && isSpace(s[start])) : (start += 1) {}
    }
    const dup = unsafe { alloc.dupe(u8, s[start..]) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromStrTake(dup) };
}

/// Strips trailing whitespace or specified characters (`rstrip(chars=none)`).
pub fn filterRstrip(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const chars_opt = sa.getStrArg(0, "chars");
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    let end: usize = s.len;
    if (chars := chars_opt) {
        while (end > 0 && charInSlice(s[end - 1], chars)) : (end -= 1) {}
    } else {
        while (end > 0 && isSpace(s[end - 1])) : (end -= 1) {}
    }
    const dup = unsafe { alloc.dupe(u8, s[0..end]) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromStrTake(dup) };
}

fn charInSlice(b: u8, set: []const u8): bool {
    let i: usize = 0;
    while (i < set.len) : (i += 1) {
        if (set[i] == b) return true;
    }
    return false;
}

/// Pads a string on the left to `width` bytes (`pad_left(width, fill=" ")`).
pub fn filterPadLeft(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const width = sa.getUsizeArg(0, "width") ?? return Result(Value){ .Err = MjError.missingArgument("pad_left requires width") };
    const fill_s = sa.getStrArg(1, "fill") ?? " ";
    const fill_ch: u8 = if (fill_s.len > 0) fill_s[0] else ' ';

    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    if (s.len >= width) {
        const dup = unsafe { alloc.dupe(u8, s) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = Value.fromStrTake(dup) };
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    let i: usize = 0;
    while (i < width - s.len) : (i += 1) {
        out.append(alloc, fill_ch) catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    out.appendSlice(alloc, s) catch {
        out.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const owned = out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Pads a string on the right to `width` bytes (`pad_right(width, fill=" ")`).
pub fn filterPadRight(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const width = sa.getUsizeArg(0, "width") ?? return Result(Value){ .Err = MjError.missingArgument("pad_right requires width") };
    const fill_s = sa.getStrArg(1, "fill") ?? " ";
    const fill_ch: u8 = if (fill_s.len > 0) fill_s[0] else ' ';

    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    if (s.len >= width) {
        const dup = unsafe { alloc.dupe(u8, s) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = Value.fromStrTake(dup) };
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    out.appendSlice(alloc, s) catch {
        out.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    let i: usize = 0;
    while (i < width - s.len) : (i += 1) {
        out.append(alloc, fill_ch) catch {
            out.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    const owned = out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Escapes a string for embedding inside a JavaScript string literal (`escape_js`).
pub fn filterEscapeJs(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("escape_js takes no arguments") };
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    const hex = "0123456789abcdef";
    let out: std.ArrayListUnmanaged(u8) = .empty;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        switch (b) {
            '\\' => out.appendSlice(alloc, "\\\\") catch return oomVal(alloc, *out),
            '\'' => out.appendSlice(alloc, "\\'") catch return oomVal(alloc, *out),
            '"' => out.appendSlice(alloc, "\\\"") catch return oomVal(alloc, *out),
            '\n' => out.appendSlice(alloc, "\\n") catch return oomVal(alloc, *out),
            '\r' => out.appendSlice(alloc, "\\r") catch return oomVal(alloc, *out),
            '\t' => out.appendSlice(alloc, "\\t") catch return oomVal(alloc, *out),
            '<' => out.appendSlice(alloc, "\\u003c") catch return oomVal(alloc, *out),
            '>' => out.appendSlice(alloc, "\\u003e") catch return oomVal(alloc, *out),
            '&' => out.appendSlice(alloc, "\\u0026") catch return oomVal(alloc, *out),
            else => {
                if (b < 0x20) {
                    const esc: [6]u8 = ['\\', 'u', '0', '0', hex[(b >> 4) & 0x0F], hex[b & 0x0F]];
                    out.appendSlice(alloc, esc[0..6]) catch return oomVal(alloc, *out);
                } else {
                    out.append(alloc, b) catch return oomVal(alloc, *out);
                }
            },
        }
    }
    const owned = out.toOwnedSlice(alloc) catch return oomVal(alloc, *out);
    return Result(Value){ .Ok = Value.fromSafeStrTake(owned) };
}

/// Escapes a value as an RFC 4180 CSV field (`escape_csv`).
pub fn filterEscapeCsv(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("escape_csv takes no arguments") };
    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }
    let needs_quote = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == ',' || s[i] == '"' || s[i] == '\n' || s[i] == '\r') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) {
        const dup = unsafe { alloc.dupe(u8, s) } catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = Value.fromStrTake(dup) };
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    out.append(alloc, '"') catch return oomVal(alloc, *out);
    let j: usize = 0;
    while (j < s.len) : (j += 1) {
        if (s[j] == '"') {
            out.appendSlice(alloc, "\"\"") catch return oomVal(alloc, *out);
        } else {
            out.append(alloc, s[j]) catch return oomVal(alloc, *out);
        }
    }
    out.append(alloc, '"') catch return oomVal(alloc, *out);
    const owned = out.toOwnedSlice(alloc) catch return oomVal(alloc, *out);
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Generates a URL-safe ASCII slug from a string (`slugify(sep="-")`).
pub fn filterSlugify(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const sep_s = sa.getStrArg(0, "sep") ?? "-";
    const sep: u8 = if (sep_s.len > 0) sep_s[0] else '-';

    const s = coerceToStringAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    defer { unsafe { alloc.free(s); } }

    let out = OwnedBytes.init(alloc);
    let last_sep = true;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (isAlnum(b)) {
            out.appendByte(toLowerByte(b)) catch return oomVal(alloc, *out);
            last_sep = false;
        } else if (!last_sep) {
            out.appendByte(sep) catch return oomVal(alloc, *out);
            last_sep = true;
        }
    }
    while (out.items.len > 0 && out.items[out.items.len - 1] == sep) {
        * = out.pop();
    }
    const owned = out.toOwnedSlice() catch return oomVal(alloc, *out);
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Flattens nested sequences by one level (`flatten`).
pub fn filterFlatten(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("flatten takes no arguments") };
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("flatten requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (sub := src[i].asSeqSlice()) {
            let j: usize = 0;
            while (j < sub.len) : (j += 1) {
                const c = sub[j].clone(alloc) catch return oomSeq(alloc, seq);
                unsafe {
                    seq.push(alloc, c) catch return oomSeq(alloc, seq);
                }
            }
        } else {
            const c = src[i].clone(alloc) catch return oomSeq(alloc, seq);
            unsafe {
                seq.push(alloc, c) catch return oomSeq(alloc, seq);
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Takes the first `n` elements of a sequence (`take(n)`).
pub fn filterTake(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len != 1) return Result(Value){ .Err = MjError.missingArgument("take requires 1 argument") };
    const n = args[0].asUsize() ?? return Result(Value){ .Err = MjError.invalidOperation("take count must be non-negative integer") };
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("take requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    const limit = if (n < src.len) n else src.len;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const c = src[i].clone(alloc) catch return oomSeq(alloc, seq);
        unsafe {
            seq.push(alloc, c) catch return oomSeq(alloc, seq);
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Skips the first `n` elements of a sequence (`skip(n)`).
pub fn filterSkip(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len != 1) return Result(Value){ .Err = MjError.missingArgument("skip requires 1 argument") };
    const n = args[0].asUsize() ?? return Result(Value){ .Err = MjError.invalidOperation("skip count must be non-negative integer") };
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("skip requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i = if (n < src.len) n else src.len;
    while (i < src.len) : (i += 1) {
        const c = src[i].clone(alloc) catch return oomSeq(alloc, seq);
        unsafe {
            seq.push(alloc, c) catch return oomSeq(alloc, seq);
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Enumerates a sequence into `[index, item]` pairs (`enumerate(start=0)`).
pub fn filterEnumerate(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const start_idx = sa.getI64Arg(0, "start") ?? 0;
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("enumerate requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const pair = SeqData.create(alloc) catch return oomSeq(alloc, seq);
        const c = src[i].clone(alloc) catch {
            unsafe {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
            }
            return oomSeq(alloc, seq);
        };
        unsafe {
            pair.push(alloc, Value.fromI64(start_idx + (i as i64))) catch {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
                return oomSeq(alloc, seq);
            };
            pair.push(alloc, c) catch {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
                return oomSeq(alloc, seq);
            };
            seq.push(alloc, Value.fromSeqPtr(pair)) catch return oomSeq(alloc, seq);
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Picks only specified keys from a map (`pick(["a", "b"])`).
pub fn filterPick(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len != 1) return Result(Value){ .Err = MjError.missingArgument("pick requires a list of keys") };
    const keep_keys = args[0].asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("pick argument must be a sequence") };
    const entries = val.asMapEntries() ?? return Result(Value){ .Err = MjError.invalidOperation("pick requires a map") };
    const map = MapData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        let wanted = false;
        let k: usize = 0;
        while (k < keep_keys.len) : (k += 1) {
            if (entries[i].key.basicEql(keep_keys[k])) {
                wanted = true;
                break;
            }
        }
        if (wanted) {
            let ck = entries[i].key.clone(alloc) catch return oomMap(alloc, map);
            const cv = entries[i].val.clone(alloc) catch {
                ck.deinit(alloc);
                return oomMap(alloc, map);
            };
            unsafe {
                map.set(alloc, ck, cv) catch return oomMap(alloc, map);
            }
        }
    }
    return Result(Value){ .Ok = Value.fromMapPtr(map) };
}

/// Omits specified keys from a map (`omit(["secret"])`).
pub fn filterOmit(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len != 1) return Result(Value){ .Err = MjError.missingArgument("omit requires a list of keys") };
    const drop_keys = args[0].asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("omit argument must be a sequence") };
    const entries = val.asMapEntries() ?? return Result(Value){ .Err = MjError.invalidOperation("omit requires a map") };
    const map = MapData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        let dropped = false;
        let k: usize = 0;
        while (k < drop_keys.len) : (k += 1) {
            if (entries[i].key.basicEql(drop_keys[k])) {
                dropped = true;
                break;
            }
        }
        if (!dropped) {
            let ck = entries[i].key.clone(alloc) catch return oomMap(alloc, map);
            const cv = entries[i].val.clone(alloc) catch {
                ck.deinit(alloc);
                return oomMap(alloc, map);
            };
            unsafe {
                map.set(alloc, ck, cv) catch return oomMap(alloc, map);
            }
        }
    }
    return Result(Value){ .Ok = Value.fromMapPtr(map) };
}

/// Clamps a numeric value to `[min_v, max_v]` (`clamp(min_v, max_v)`).
pub fn filterClamp(val: Value, args: []const Value): Result(Value) {
    if (args.len != 2) return Result(Value){ .Err = MjError.missingArgument("clamp requires min and max arguments") };
    const x = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("clamp requires a number") };
    const lo = args[0].asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("clamp min must be a number") };
    const hi = args[1].asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("clamp max must be a number") };
    if (lo > hi) return Result(Value){ .Err = MjError.invalidOperation("clamp min cannot exceed max") };
    const clamped = if (x < lo) lo else if (x > hi) hi else x;
    if (val.isInteger() && args[0].isInteger() && args[1].isInteger()) {
        return Result(Value){ .Ok = Value.fromI64(@intFromFloat(clamped)) };
    }
    return Result(Value){ .Ok = Value.fromF64(clamped) };
}

/// Formats an integer in hexadecimal (`hex`), binary (`bin`), or octal (`oct`).
pub fn filterRadixFormat(alloc: std.mem.Allocator, val: Value, radix: u8): Result(Value) {
    const n = val.asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("radix filter requires an integer") };
    const neg = n < 0;
    const mag: u64 = if (neg) ((-n) as u64) else (n as u64);
    const s = switch (radix) {
        16 => std.fmt.allocPrint(alloc, "{s}0x{x}", .{ if (neg) "-" else "", mag }) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") },
        8 => std.fmt.allocPrint(alloc, "{s}0o{o}", .{ if (neg) "-" else "", mag }) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") },
        2 => std.fmt.allocPrint(alloc, "{s}0b{b}", .{ if (neg) "-" else "", mag }) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") },
        else => return Result(Value){ .Err = MjError.invalidOperation("unsupported radix") },
    };
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

fn oomVal(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8)): Result(Value) {
    buf.deinit(alloc);
    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
}

fn oomSeq(alloc: std.mem.Allocator, seq: *SeqData!): Result(Value) {
    unsafe {
        SeqData.deinit(seq, alloc);
        unsafe { alloc.destroy(seq); }
    }
    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
}

fn oomMap(alloc: std.mem.Allocator, map: *MapData!): Result(Value) {
    unsafe {
        MapData.deinit(map, alloc);
        unsafe { alloc.destroy(map); }
    }
    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
}
