// Built-in collection, sequence, and map filters for MiniJinja:
// `length`/`count`, `reverse`, `sort`, `unique`, `first`, `last`, `join`, `list`,
// `items`, `dictsort`, `attr`, `batch`, `slice`, `groupby`, `min`, `max`, `sum`,
// `chain`, `zip`, `map`, `select`, `reject`, `selectattr`, `rejectattr`.
// Ported from `minijinja@3.1.0/src/filters.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "./error.cp";
import { cmpIgnoreCase, cmpBytes, UndefinedBehavior } from "./utils.cp";
import { Value, ValueKind, SeqData, MapData, MapEntry } from "./value/value_core.cp";
import { cmpValues, opAdd, opGetAttr, coerceToStringAlloc } from "./value/value_ops.cp";
import { SplitArgs } from "./value/value_argtypes.cp";

/// Returns the length of a string (UTF-8 chars), sequence, map, or bytes (`length` / `count`).
pub fn filterLength(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("length takes no arguments") };
    if (val.isUndefined() || val.isNone()) return Result(Value){ .Ok = Value.fromI64(0) };
    if (n := val.len()) {
        return Result(Value){ .Ok = Value.fromUsize(n) };
    }
    return Result(Value){ .Err = MjError.invalidOperation("cannot get length of value") };
}

/// Reverses a sequence or string (`{{ [1, 2, 3] | reverse }}` -> `[3, 2, 1]`).
pub fn filterReverse(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("reverse takes no arguments") };
    if (val.kind_val == ValueKind.String) {
        let out = OwnedBytes.init(alloc);
        let i = val.str_val.len;
        while (i > 0) {
            i -= 1;
            out.appendByte(val.str_val[i]) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const owned = out.toOwnedSlice() catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(Value){ .Ok = if (val.isSafe()) Value.fromSafeStrTake(owned) else Value.fromStrTake(owned) };
    }
    if (items := val.asSeqSlice()) {
        const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        let i = items.len;
        while (i > 0) {
            i -= 1;
            const c = items[i].clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, c) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
    }
    return Result(Value){ .Err = MjError.invalidOperation("cannot reverse value") };
}

/// Returns the first element of a sequence or first char of a string, or `Undefined` if empty.
pub fn filterFirst(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("first takes no arguments") };
    if (items := val.asSeqSlice()) {
        if (items.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
        const c = items[0].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = c };
    }
    if (s := val.asStr()) {
        if (s.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
        const c = Value.fromStrOwned(alloc, s[0..1]) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = c };
    }
    return Result(Value){ .Ok = Value.undefinedVal() };
}

/// Returns the last element of a sequence or last char of a string, or `Undefined` if empty.
pub fn filterLast(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("last takes no arguments") };
    if (items := val.asSeqSlice()) {
        if (items.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
        const c = items[items.len - 1].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = c };
    }
    if (s := val.asStr()) {
        if (s.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
        const c = Value.fromStrOwned(alloc, s[s.len - 1 ..]) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = c };
    }
    return Result(Value){ .Ok = Value.undefinedVal() };
}

/// Joins a sequence into a string with optional separator (`join(sep="", attribute=none)`).
pub fn filterJoin(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(2)) return Result(Value){ .Err = err };

    const sep = sa.getStrArg(0, "d") ?? sa.getStrArg(0, "sep") ?? "";
    const attr_opt = sa.getStrArg(1, "attribute");

    const items = val.asSeqSlice() ?? return Result(Value){ .Ok = Value.fromStr("") };
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0 && sep.len > 0) {
            out.appendSlice(sep) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        if (attr_path := attr_opt) {
            let av = lookupAttrPath(alloc, items[i], attr_path);
            defer av.deinit(alloc);
            const s = coerceToStringAlloc(alloc, av) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            defer { unsafe { alloc.free(s); } }
            out.appendSlice(s) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        } else {
            const s = coerceToStringAlloc(alloc, items[i]) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            defer { unsafe { alloc.free(s); } }
            out.appendSlice(s) catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Converts a value (sequence, map keys, or string chars) into a `ValueKind.Seq` (`list`).
pub fn filterList(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("list takes no arguments") };
    if (val.kind_val == ValueKind.Seq) {
        const cloned = val.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = cloned };
    }
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    if (entries := val.asMapEntries()) {
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            const ck = entries[i].key.clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, ck) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
    }
    if (s := val.asStr()) {
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const ch = Value.fromStrOwned(alloc, s[i .. i + 1]) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, ch) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Returns `[key, value]` pairs for a map (`items`).
pub fn filterItems(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("items takes no arguments") };
    const entries = val.asMapEntries() ?? return Result(Value){ .Err = MjError.invalidOperation("items filter requires a map") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const pair = SeqData.create(alloc) catch {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const ck = entries[i].key.clone(alloc) catch {
            unsafe {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const cv = entries[i].val.clone(alloc) catch {
            let k_tmp = ck;
            k_tmp.deinit(alloc);
            unsafe {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        unsafe {
            pair.push(alloc, ck) catch {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            pair.push(alloc, cv) catch {
                pair.deinit(alloc);
                unsafe { alloc.destroy(pair); }
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            seq.push(alloc, Value.fromSeqPtr(pair)) catch {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Sorts a sequence (`sort(reverse=false, case_sensitive=false, attribute=none)`).
pub fn filterSort(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);

    const reverse = sa.getBoolArg(0, "reverse") ?? false;
    const case_sensitive = sa.getBoolArg(1, "case_sensitive") ?? false;
    const attr_opt = sa.getStrArg(2, "attribute");

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("sort filter requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i].clone(alloc) catch {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        unsafe {
            seq.push(alloc, c) catch {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }

    // Insertion sort (stable, preserves equal element order)
    unsafe {
        let arr = seq.items.items;
        let idx: usize = 1;
        while (idx < arr.len) : (idx += 1) {
            const cur = arr[idx];
            let j = idx;
            while (j > 0) {
                const ord = compareForSort(alloc, arr[j - 1], cur, case_sensitive, attr_opt);
                const should_swap = if (reverse) ord < 0 else ord > 0;
                if (!should_swap) break;
                arr[j] = arr[j - 1];
                j -= 1;
            }
            arr[j] = cur;
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

fn compareForSort(
    alloc: std.mem.Allocator,
    a: Value,
    b: Value,
    case_sensitive: bool,
    attr_opt: ([]const u8)?,
): i8 {
    if (attr_path := attr_opt) {
        let ka = lookupAttrPath(alloc, a, attr_path);
        defer ka.deinit(alloc);
        let kb = lookupAttrPath(alloc, b, attr_path);
        defer kb.deinit(alloc);
        return compareTwoValues(ka, kb, case_sensitive);
    }
    return compareTwoValues(a, b, case_sensitive);
}

fn compareTwoValues(a: Value, b: Value, case_sensitive: bool): i8 {
    if (!case_sensitive && a.kind_val == ValueKind.String && b.kind_val == ValueKind.String) {
        return cmpIgnoreCase(a.str_val, b.str_val);
    }
    return cmpValues(a, b) ?? 0;
}

/// Sorts a map into `[key, value]` pairs (`dictsort(case_sensitive=false, by="key", reverse=false)`).
pub fn filterDictsort(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);

    const case_sensitive = sa.getBoolArg(0, "case_sensitive") ?? false;
    const by_str = sa.getStrArg(1, "by") ?? "key";
    const reverse = sa.getBoolArg(2, "reverse") ?? false;
    const by_value = bytesEq(by_str, "value");

    const items_res = filterItems(alloc, val, &.{});
    if (items_res.isErr()) return items_res;
    const items_val = items_res.unwrap();

    if (items_val.seq_ptr != null) {
        unsafe {
            let arr = items_val.seq_ptr.?.items.items;
            let idx: usize = 1;
            while (idx < arr.len) : (idx += 1) {
                const cur = arr[idx];
                let j = idx;
                while (j > 0) {
                    const prev_pair = arr[j - 1].asSeqSlice().?;
                    const cur_pair = cur.asSeqSlice().?;
                    const key_idx: usize = if (by_value) 1 else 0;
                    const ord = compareTwoValues(prev_pair[key_idx], cur_pair[key_idx], case_sensitive);
                    const should_swap = if (reverse) ord < 0 else ord > 0;
                    if (!should_swap) break;
                    arr[j] = arr[j - 1];
                    j -= 1;
                }
                arr[j] = cur;
            }
        }
    }
    return Result(Value){ .Ok = items_val };
}

/// Deduplicates a sequence preserving first-seen order (`unique(case_sensitive=false, attribute=none)`).
pub fn filterUnique(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);

    const case_sensitive = sa.getBoolArg(0, "case_sensitive") ?? false;
    const attr_opt = sa.getStrArg(1, "attribute");

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("unique filter requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };

    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let dup = false;
        unsafe {
            const existing = seq.items.items;
            let j: usize = 0;
            while (j < existing.len) : (j += 1) {
                if (compareForSort(alloc, existing[j], src[i], case_sensitive, attr_opt) == 0) {
                    dup = true;
                    break;
                }
            }
        }
        if (!dup) {
            const c = src[i].clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, c) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Looks up a single attribute or dotted attribute path on `val` (`attr(name)`).
pub fn filterAttr(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len != 1) return Result(Value){ .Err = MjError.missingArgument("attr filter requires 1 argument") };
    const attr_name = args[0].asStr() ?? return Result(Value){ .Err = MjError.invalidOperation("attr name must be a string") };
    return Result(Value){ .Ok = lookupAttrPath(alloc, val, attr_name) };
}

/// Resolves a dotted attribute path (e.g. `"user.address.city"`) on `val`, returning an owned `Value`.
pub fn lookupAttrPath(alloc: std.mem.Allocator, val: Value, path: []const u8): Value {
    let cur = val.clone(alloc) catch return Value.undefinedVal();
    let pos: usize = 0;
    while (pos < path.len) {
        let dot = pos;
        while (dot < path.len && path[dot] != '.') : (dot += 1) {}
        const seg = path[pos..dot];
        const next_res = opGetAttr(alloc, cur, seg, UndefinedBehavior.Lenient);
        cur.deinit(alloc);
        if (next_res.isErr()) return Value.undefinedVal();
        cur = next_res.unwrap();
        if (dot >= path.len) break;
        pos = dot + 1;
    }
    return cur;
}

/// Groups items into fixed-size batches (`batch(linecount, fill_with=none)`).
pub fn filterBatch(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectPosRange(1, 2)) return Result(Value){ .Err = err };

    const batch_size = sa.positional[0].asUsize() ?? return Result(Value){ .Err = MjError.invalidOperation("batch size must be a positive integer") };
    if (batch_size == 0) return Result(Value){ .Err = MjError.invalidOperation("batch size must be > 0") };
    const fill_opt = sa.getValueArg(1, "fill_with");

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("batch filter requires a sequence") };
    const outer = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };

    let i: usize = 0;
    while (i < src.len) {
        const chunk = SeqData.create(alloc) catch {
            unsafe {
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let k: usize = 0;
        while (k < batch_size) : (k += 1) {
            if (i < src.len) {
                const c = src[i].clone(alloc) catch {
                    unsafe {
                        chunk.deinit(alloc);
                        unsafe { alloc.destroy(chunk); }
                        outer.deinit(alloc);
                        unsafe { alloc.destroy(outer); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    chunk.push(alloc, c) catch {
                        chunk.deinit(alloc);
                        unsafe { alloc.destroy(chunk); }
                        outer.deinit(alloc);
                        unsafe { alloc.destroy(outer); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
                i += 1;
            } else if (fill := fill_opt) {
                const c = fill.clone(alloc) catch {
                    unsafe {
                        chunk.deinit(alloc);
                        unsafe { alloc.destroy(chunk); }
                        outer.deinit(alloc);
                        unsafe { alloc.destroy(outer); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    chunk.push(alloc, c) catch {
                        chunk.deinit(alloc);
                        unsafe { alloc.destroy(chunk); }
                        outer.deinit(alloc);
                        unsafe { alloc.destroy(outer); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
        unsafe {
            outer.push(alloc, Value.fromSeqPtr(chunk)) catch {
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(outer) };
}

/// Slices a sequence into `slices` columns (`slice(slices, fill_with=none)`).
pub fn filterSlice(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectPosRange(1, 2)) return Result(Value){ .Err = err };

    const num_slices = sa.positional[0].asUsize() ?? return Result(Value){ .Err = MjError.invalidOperation("slice count must be a positive integer") };
    if (num_slices == 0) return Result(Value){ .Err = MjError.invalidOperation("slice count must be > 0") };
    const fill_opt = sa.getValueArg(1, "fill_with");

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("slice filter requires a sequence") };
    const outer = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };

    const items_per_slice = src.len / num_slices;
    const extra = src.len % num_slices;
    let offset: usize = 0;
    let s_idx: usize = 0;
    while (s_idx < num_slices) : (s_idx += 1) {
        const extra_one: usize = if (s_idx < extra) 1 else 0;
        const count = items_per_slice + extra_one;
        const chunk = SeqData.create(alloc) catch {
            unsafe {
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let k: usize = 0;
        while (k < count) : (k += 1) {
            const c = src[offset + k].clone(alloc) catch {
                unsafe {
                    chunk.deinit(alloc);
                    unsafe { alloc.destroy(chunk); }
                    outer.deinit(alloc);
                    unsafe { alloc.destroy(outer); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                chunk.push(alloc, c) catch {
                    chunk.deinit(alloc);
                    unsafe { alloc.destroy(chunk); }
                    outer.deinit(alloc);
                    unsafe { alloc.destroy(outer); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        offset += count;
        if (s_idx >= extra && extra > 0) {
            if (fill := fill_opt) {
                const c = fill.clone(alloc) catch {
                    unsafe {
                        chunk.deinit(alloc);
                        unsafe { alloc.destroy(chunk); }
                        outer.deinit(alloc);
                        unsafe { alloc.destroy(outer); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    chunk.push(alloc, c) catch {
                        chunk.deinit(alloc);
                        unsafe { alloc.destroy(chunk); }
                        outer.deinit(alloc);
                        unsafe { alloc.destroy(outer); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
        unsafe {
            outer.push(alloc, Value.fromSeqPtr(chunk)) catch {
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(outer) };
}

/// Returns the minimum element in a sequence (`min`).
pub fn filterMin(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("min takes no arguments") };
    const src = val.asSeqSlice() ?? return Result(Value){ .Ok = Value.undefinedVal() };
    if (src.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
    let best: usize = 0;
    let i: usize = 1;
    while (i < src.len) : (i += 1) {
        if (c := cmpValues(src[i], src[best])) {
            if (c < 0) best = i;
        }
    }
    const res = src[best].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = res };
}

/// Returns the maximum element in a sequence (`max`).
pub fn filterMax(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("max takes no arguments") };
    const src = val.asSeqSlice() ?? return Result(Value){ .Ok = Value.undefinedVal() };
    if (src.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
    let best: usize = 0;
    let i: usize = 1;
    while (i < src.len) : (i += 1) {
        if (c := cmpValues(src[i], src[best])) {
            if (c > 0) best = i;
        }
    }
    const res = src[best].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = res };
}

/// Sums numeric values in a sequence (`sum(attribute=none, start=0)`).
pub fn filterSum(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);

    const attr_opt = sa.getStrArg(0, "attribute");
    let acc = Value.fromI64(0);
    if (st := sa.getValueArg(1, "start")) {
        acc = st.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    }
    const src = val.asSeqSlice() ?? return Result(Value){ .Ok = acc };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let elem = if (attr := attr_opt) lookupAttrPath(alloc, src[i], attr) else src[i].clone(alloc) catch {
            acc.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer elem.deinit(alloc);
        const add_res = opAdd(alloc, acc, elem);
        acc.deinit(alloc);
        if (add_res.isErr()) return add_res;
        acc = add_res.unwrap();
    }
    return Result(Value){ .Ok = acc };
}

/// Chains multiple sequences together (`{{ [1, 2] | chain([3, 4]) }}` -> `[1, 2, 3, 4]`).
pub fn filterChain(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    if (first := val.asSeqSlice()) {
        let i: usize = 0;
        while (i < first.len) : (i += 1) {
            const c = first[i].clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, c) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    let a: usize = 0;
    while (a < args.len) : (a += 1) {
        if (more := args[a].asSeqSlice()) {
            let i: usize = 0;
            while (i < more.len) : (i += 1) {
                const c = more[i].clone(alloc) catch {
                    unsafe {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    seq.push(alloc, c) catch {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Zips two or more sequences element-wise into tuples (`{{ [1, 2] | zip(['a', 'b']) }}`).
pub fn filterZip(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    const first = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("zip requires sequences") };
    let min_len = first.len;
    let a: usize = 0;
    while (a < args.len) : (a += 1) {
        const s = args[a].asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("zip arguments must be sequences") };
        if (s.len < min_len) min_len = s.len;
    }

    const outer = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let idx: usize = 0;
    while (idx < min_len) : (idx += 1) {
        const tuple = SeqData.create(alloc) catch {
            unsafe {
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const c0 = first[idx].clone(alloc) catch {
            unsafe {
                tuple.deinit(alloc);
                unsafe { alloc.destroy(tuple); }
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        unsafe {
            tuple.push(alloc, c0) catch {
                tuple.deinit(alloc);
                unsafe { alloc.destroy(tuple); }
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        let k: usize = 0;
        while (k < args.len) : (k += 1) {
            const s = args[k].asSeqSlice().?;
            const ck = s[idx].clone(alloc) catch {
                unsafe {
                    tuple.deinit(alloc);
                    unsafe { alloc.destroy(tuple); }
                    outer.deinit(alloc);
                    unsafe { alloc.destroy(outer); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                tuple.push(alloc, ck) catch {
                    tuple.deinit(alloc);
                    unsafe { alloc.destroy(tuple); }
                    outer.deinit(alloc);
                    unsafe { alloc.destroy(outer); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        unsafe {
            outer.push(alloc, Value.fromSeqPtr(tuple)) catch {
                outer.deinit(alloc);
                unsafe { alloc.destroy(outer); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(outer) };
}

/// Groups a sequence of maps/objects by an attribute (`groupby(attribute, case_sensitive=false)`).
/// Returns a sequence of `{"grouper": key, "list": [...]}` maps.
pub fn filterGroupby(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const attr_name = sa.getStrArg(0, "attribute") ?? return Result(Value){ .Err = MjError.missingArgument("groupby requires attribute argument") };
    const case_sensitive = sa.getBoolArg(1, "case_sensitive") ?? false;

    // Sort first by attribute, matching Jinja2/MiniJinja behavior
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("groupby requires a sequence") };
    const groups = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };

    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let key_val = lookupAttrPath(alloc, src[i], attr_name);
        // Find existing group with matching grouper
        let found_idx: usize? = null;
        unsafe {
            let g: usize = 0;
            while (g < groups.items.items.len) : (g += 1) {
                const gm = groups.items.items[g];
                if (gm.map_ptr != null) {
                    if (gv := gm.map_ptr.?.getStr("grouper")) {
                        if (compareTwoValues(gv, key_val, case_sensitive) == 0) {
                            found_idx = g;
                            break;
                        }
                    }
                }
            }
        }
        if (gidx := found_idx) {
            key_val.deinit(alloc);
            const c = src[i].clone(alloc) catch {
                unsafe {
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                const gm = groups.items.items[gidx];
                if (lst := gm.map_ptr.?.getStr("list")) {
                    if (lst.seq_ptr != null) {
                        lst.seq_ptr.?.push(alloc, c) catch {
                            groups.deinit(alloc);
                            unsafe { alloc.destroy(groups); }
                            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                    }
                }
            }
        } else {
            const gmap = MapData.create(alloc) catch {
                key_val.deinit(alloc);
                unsafe {
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            const glist = SeqData.create(alloc) catch {
                key_val.deinit(alloc);
                unsafe {
                    gmap.deinit(alloc);
                    unsafe { alloc.destroy(gmap); }
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            const c = src[i].clone(alloc) catch {
                key_val.deinit(alloc);
                unsafe {
                    glist.deinit(alloc);
                    unsafe { alloc.destroy(glist); }
                    gmap.deinit(alloc);
                    unsafe { alloc.destroy(gmap); }
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                glist.push(alloc, c) catch {
                    key_val.deinit(alloc);
                    glist.deinit(alloc);
                    unsafe { alloc.destroy(glist); }
                    gmap.deinit(alloc);
                    unsafe { alloc.destroy(gmap); }
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                gmap.setStr(alloc, "grouper", key_val) catch {
                    glist.deinit(alloc);
                    unsafe { alloc.destroy(glist); }
                    gmap.deinit(alloc);
                    unsafe { alloc.destroy(gmap); }
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                gmap.setStr(alloc, "list", Value.fromSeqPtr(glist)) catch {
                    gmap.deinit(alloc);
                    unsafe { alloc.destroy(gmap); }
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                groups.push(alloc, Value.fromMapPtr(gmap)) catch {
                    groups.deinit(alloc);
                    unsafe { alloc.destroy(groups); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(groups) };
}

/// Extracts an attribute from every item in a sequence (`map(attribute="name", default=...)`).
pub fn filterMapAttr(alloc: std.mem.Allocator, val: Value, attr_name: []const u8, default_opt: Value?): Result(Value) {
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("map filter requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let av = lookupAttrPath(alloc, src[i], attr_name);
        if (av.isUndefined()) {
            if (def := default_opt) {
                av.deinit(alloc);
                av = def.clone(alloc) catch {
                    unsafe {
                        seq.deinit(alloc);
                        unsafe { alloc.destroy(seq); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        unsafe {
            seq.push(alloc, av) catch {
                av.deinit(alloc);
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Filters a sequence keeping (or rejecting) truthy elements (`select` / `reject` with no test name).
pub fn filterSelectTruthy(alloc: std.mem.Allocator, val: Value, invert: bool): Result(Value) {
    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("select/reject requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const keep = if (invert) !src[i].isTrue() else src[i].isTrue();
        if (keep) {
            const c = src[i].clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, c) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}
