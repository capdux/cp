// Git revspec parser (`spec::parse::parse`).
// Ported 1:1 from `gix-revision/src/spec/parse/function.rs`.

const std = @import("std");
import { isHexDigit, isDigit, eqIgnoreCase } from "cap:ascii";
import { PREFIX_MIN_HEX_LEN } from "../../gix-hash/src/index.cp";
import { ObjectKind } from "../../gix-object/src/index.cp";
import { SpecKind, RevisionError, RevisionErrorKind } from "./spec.cp";
import {
    GitTime,
    HexPrefix,
    Delegate,
    DescribeAnchor,
    PrefixHint,
    PrefixHintOwned,
    ReflogLookup,
    Traversal,
    PeelTo,
    SiblingBranch,
} from "./delegate.cp";

fn parseGitTime(input: []const u8): GitTime? {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    if (trimmed.len == 0) return null;
    if (trimmed[0] == '@') {
        const secs = std.fmt.parseInt(i64, trimmed[1..trimmed.len], 10) catch return null;
        return GitTime.new(secs, 0);
    }
    if (secs := std.fmt.parseInt(i64, trimmed, 10) catch null) if (secs >= 100_000_000) return GitTime.new(secs, 0);
    // ISO-8601 date prefix: YYYY-MM-DD
    if (trimmed.len >= 10 && trimmed[4] == '-' && trimmed[7] == '-') {
        const y = std.fmt.parseInt(i64, trimmed[0..4], 10) catch return null;
        const m = std.fmt.parseInt(i64, trimmed[5..7], 10) catch return null;
        const d = std.fmt.parseInt(i64, trimmed[8..10], 10) catch return null;
        if (m < 1 || m > 12 || d < 1 || d > 31) return null;
        const adj_y = if (m <= 2) y - 1 else y;
        const era = @divFloor(adj_y, 400);
        const yoe = adj_y - era * 400;
        const adj_m = if (m > 2) m - 3 else m + 9;
        const doy = @divFloor(153 * adj_m + 2, 5) + d - 1;
        const doe = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
        const days = era * 146097 + doe - 719468;
        return GitTime.new(days * 86400, 0);
    }
    if (eqIgnoreCase(trimmed, "now")) return GitTime.new(0, 0);
    if (eqIgnoreCase(trimmed, "yesterday")) return GitTime.new(-86400, 0);
    return null;
}

/// Internal interceptor wrapping a `Delegate` to remember the most recent ref or prefix
/// (needed for `rev^-n` range expansion) and track whether `done()` was already called.
struct InterceptRev {
    pub inner: *Delegate,
    pub alloc: std.mem.Allocator,
    pub last_ref: ([]u8)? = null,
    pub last_prefix: HexPrefix? = null,
    pub last_prefix_hint: PrefixHintOwned? = null,
    pub has_last_prefix: bool = false,
    pub is_done: bool = false,

    pub static fn init(alloc: std.mem.Allocator, delegate: *Delegate): InterceptRev {
        return InterceptRev {
            inner: delegate,
            alloc: alloc,
            last_ref: null,
            last_prefix: null,
            last_prefix_hint: null,
            has_last_prefix: false,
            is_done: false,
        };
    }

    pub fn deinit(*_) {
        if (r := _.last_ref) {
            unsafe { _.alloc.free(r); }
            _.last_ref = null;
        }
        if (_.last_prefix_hint != null) {
            _.last_prefix_hint.?.deinit(_.alloc);
            _.last_prefix_hint = null;
        }
    }

    pub fn done(*_): RevisionError {
        _.is_done = true;
        return _.inner.done();
    }

    pub fn findRef(*_, name: []const u8): RevisionError {
        if (old := _.last_ref) {
            unsafe { _.alloc.free(old); }
            _.last_ref = null;
        }
        _.last_ref = unsafe { _.alloc.dupe(u8, name) } catch return RevisionError.outOfMemory();
        return _.inner.findRef(name);
    }

    pub fn disambiguatePrefix(*_, prefix: HexPrefix, hint: PrefixHint?): RevisionError {
        if (_.last_prefix_hint != null) {
            _.last_prefix_hint.?.deinit(_.alloc);
            _.last_prefix_hint = null;
        }
        _.last_prefix = prefix;
        _.has_last_prefix = true;
        if (h := hint) _.last_prefix_hint = PrefixHintOwned.fromHint(_.alloc, h) catch return RevisionError.outOfMemory();
        return _.inner.disambiguatePrefix(prefix, hint);
    }

    pub fn reflog(*_, query: ReflogLookup): RevisionError { return _.inner.reflog(query); }
    pub fn nthCheckedOutBranch(*_, branch_no: usize): RevisionError { return _.inner.nthCheckedOutBranch(branch_no); }
    pub fn siblingBranch(*_, kind_val: SiblingBranch): RevisionError { return _.inner.siblingBranch(kind_val); }
    pub fn setKind(*_, kind_val: SpecKind): RevisionError { return _.inner.setKind(kind_val); }
    pub fn traverse(*_, traversal: Traversal): RevisionError { return _.inner.traverse(traversal); }
    pub fn peelUntil(*_, target: PeelTo): RevisionError { return _.inner.peelUntil(target); }
    pub fn find(*_, regex: []const u8, negated: bool): RevisionError { return _.inner.find(regex, negated); }
    pub fn indexLookup(*_, path: []const u8, stage: u8): RevisionError { return _.inner.indexLookup(path, stage); }
}

/// Result of parsing a parenthesized `{...}` block with backslash escape handling.
struct ParensResult {
    pub inner: []const u8,
    pub owned_buf: ([]u8)?,
    pub rest: []const u8,
    pub consumed: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (b := _.owned_buf) {
            unsafe { alloc.free(b); }
            _.owned_buf = null;
        }
    }
}

struct ParensOutcome {
    pub has_value: bool = false,
    pub value: ParensResult = ParensResult { inner: "", owned_buf: null, rest: "", consumed: 0 },
    pub err: RevisionError = RevisionError.ok(),
}

struct RevisionOutcome {
    pub rest: []const u8 = "",
    pub err: RevisionError = RevisionError.ok(),
}

struct RangeMatch {
    pub rest: []const u8,
    pub kind: SpecKind,
}

struct DescribePrefixMatch {
    pub prefix: []const u8,
    pub hint: PrefixHint,
}

struct RegexPrefixResult {
    pub regex: []const u8 = "",
    pub negated: bool = false,
    pub err: RevisionError = RevisionError.ok(),
}

struct ParsedUsize {
    pub found: bool = false,
    pub value: usize = 0,
    pub consumed: usize = 0,
    pub err: RevisionError = RevisionError.ok(),
}

struct ParsedIsize {
    pub found: bool = false,
    pub value: isize = 0,
    pub negative: bool = false,
    pub consumed: usize = 0,
    pub err: RevisionError = RevisionError.ok(),
}

struct ParsedExactIsize {
    pub found: bool = false,
    pub value: isize = 0,
    pub err: RevisionError = RevisionError.ok(),
}

/// Parse a git revspec and invoke `delegate` for each parsed token.
/// Returns `RevisionError.ok()` if all of `input` was consumed and `delegate` succeeded.
pub fn parse(alloc: std.mem.Allocator, raw_input: []const u8, delegate: *Delegate): RevisionError {
    let input = raw_input;
    let intercept = InterceptRev.init(alloc, delegate);
    defer intercept.deinit();
    let prev_kind: SpecKind? = null;
    if (input.len > 0 && input[0] == '^') {
        input = input[1..input.len];
        const kind_val = SpecKind.ExcludeReachable;
        const kerr = intercept.setKind(kind_val);
        if (kerr.isErr()) return kerr;
        prev_kind = kind_val;
    }
    const first_res = parseRevision(alloc, input, &intercept);
    if (first_res.err.isErr()) return first_res.err;
    let found_revision = first_res.rest.len != input.len;
    input = first_res.rest;
    if (intercept.is_done) {
        if (input.len == 0) return RevisionError.ok();
        return RevisionError.withKind(RevisionErrorKind.UnconsumedInput, "unconsumed input", input);
    }
    if (rm := tryRange(input)) {
        if (prev_kind != null) return RevisionError.withKind(RevisionErrorKind.DuplicateSpecKind, "cannot set spec kind more than once", input);
        if (!found_revision) {
            const herr = intercept.findRef("HEAD");
            if (herr.isErr()) return RevisionError.validation("delegate did not find the HEAD reference");
        }
        const kerr = intercept.setKind(rm.kind);
        if (kerr.isErr()) return kerr;
        const second_res = parseRevision(alloc, rm.rest, &intercept);
        if (second_res.err.isErr()) return second_res.err;
        found_revision = second_res.rest.len != rm.rest.len;
        input = second_res.rest;
        if (!found_revision) {
            const herr = intercept.findRef("HEAD");
            if (herr.isErr()) return RevisionError.validation("delegate did not find the HEAD reference");
        }
    }
    if (input.len == 0) {
        const derr = intercept.done();
        if (derr.isErr()) return RevisionError.validation("No revision was produced after all input was consumed");
        return RevisionError.ok();
    }
    return RevisionError.withKind(RevisionErrorKind.UnconsumedInput, "unconsumed input", input);
}

fn isSeparator(b: u8): bool {
    return b == '~' || b == '^' || b == ':' || b == '.';
}

fn allHexDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (b of s) {
        if (!isHexDigit(b)) return false;
    }
    return true;
}

fn trySetPrefix(intercept: *InterceptRev, hex_name: []const u8, hint: PrefixHint?): bool {
    const pref = HexPrefix.fromHex(hex_name) orelse return false;
    const derr = intercept.disambiguatePrefix(pref, hint);
    return derr.isOk();
}

/// Extract a long `git describe` prefix such as `v1.2.3-4-gabcdef` or `tag-0-g1234abcd`.
pub fn longDescribePrefix(name: []const u8): DescribePrefixMatch? {
    // Scan segments from right to left separated by '-'.
    let end = name.len;
    let candidate: ([]const u8)? = null;
    let after_cand_end: usize = 0;
    while (true) {
        let start = end;
        while (start > 0 && name[start - 1] != '-') {
            start -= 1;
        }
        const seg = name[start..end];
        if (seg.len >= 2 && seg[0] == 'g' && allHexDigits(seg[1..seg.len])) {
            candidate = seg[1..seg.len];
            after_cand_end = start;
            break;
        }
        if (start == 0) break;
        end = start - 1;
    }
    const cand = candidate orelse return null;
    // There must be at least one non-empty token before `-g<hex>`.
    if (after_cand_end == 0) return null;

    // Slice before the '-' preceding `g<hex>`.
    const before_g = name[0..(after_cand_end - 1)];
    let has_non_empty = false;
    let p: usize = 0;
    while (p < before_g.len) {
        let q = p;
        while (q < before_g.len && before_g[q] != '-') {
            q += 1;
        }
        if (q > p) {
            has_non_empty = true;
            break;
        }
        p = q + 1;
    }
    if (!has_non_empty) return null;

    // Check if the token immediately before `-g<hex>` is a decimal generation number
    // and there is a ref name before that.
    let gen_start = before_g.len;
    while (gen_start > 0 && before_g[gen_start - 1] != '-') {
        gen_start -= 1;
    }
    const gen_seg = before_g[gen_start..before_g.len];
    let hint = PrefixHint.mustBeCommit();
    if (gen_seg.len > 0 && gen_start > 0) {
        if (gen_num := parseUsizeStrict(gen_seg)) {
            const ref_end = gen_start - 1;
            hint = PrefixHint {
                DescribeAnchor: DescribeAnchor { ref_name: name[0..ref_end], generation: gen_num },
            };
        }
    }
    return DescribePrefixMatch { prefix: cand, hint: hint };
}

/// Extract a short `git describe` prefix such as `abcdef0-dirty` (exactly two `-`-separated parts).
pub fn shortDescribePrefix(name: []const u8): ([]const u8)? {
    let first_dash: usize? = null;
    let dash_count: usize = 0;
    for (i of 0..name.len) {
        if (name[i] == '-') {
            if (first_dash == null) first_dash = @intCast(i);
            dash_count += 1;
        }
    }
    if (dash_count != 1) return null;
    const pos = first_dash orelse return null;
    const prefix = name[0..pos];
    if (allHexDigits(prefix)) return prefix;
    return null;
}

/// Parse `{...}` with nested brace balancing and backslash unescaping (`\{`, `\}`, `\\`).
fn parens(alloc: std.mem.Allocator, input: []const u8): ParensOutcome {
    if (input.len == 0 || input[0] != '{') return ParensOutcome { has_value: false };
    let open_braces: usize = 0;
    let ignore_next = false;
    let skip_list: std.ArrayList(usize) = .empty;
    defer skip_list.deinit(alloc);
    let idx: usize = 0;
    while (idx < input.len) {
        const b = input[idx];
        if (b == '{') {
            if (ignore_next) ignore_next = false; else open_braces += 1;
        } else if (b == '}') {
            if (ignore_next) ignore_next = false; else open_braces -= 1;
        } else if (b == '\\') {
            skip_list.append(alloc, idx) catch return ParensOutcome { err: RevisionError.outOfMemory() };
            if (ignore_next) {
                * = skip_list.pop();
                ignore_next = false;
            } else ignore_next = true;
        } else {
            if (ignore_next) * = skip_list.pop();
            ignore_next = false;
        }
        if (open_braces == 0) {
            if (skip_list.items.len == 0) {
                return ParensOutcome {
                    has_value: true,
                    value: ParensResult { inner: input[1..idx], owned_buf: null, rest: input[(idx + 1)..input.len], consumed: idx + 1 },
                };
            }
            let buf: std.ArrayList(u8) = .empty;
            let start_pos: usize = 1;
            for (next_skip of skip_list.items) {
                buf.appendSlice(alloc, input[start_pos..next_skip]) catch {
                    buf.deinit(alloc);
                    return ParensOutcome { err: RevisionError.outOfMemory() };
                };
                start_pos = next_skip + 1;
            }
            if (start_pos <= idx) {
                buf.appendSlice(alloc, input[start_pos..idx]) catch {
                    buf.deinit(alloc);
                    return ParensOutcome { err: RevisionError.outOfMemory() };
                };
            }
            const owned = buf.toOwnedSlice(alloc) catch {
                buf.deinit(alloc);
                return ParensOutcome { err: RevisionError.outOfMemory() };
            };
            return ParensOutcome {
                has_value: true,
                value: ParensResult { inner: owned, owned_buf: owned, rest: input[(idx + 1)..input.len], consumed: idx + 1 },
            };
        }
        idx += 1;
    }
    return ParensOutcome { err: RevisionError.withKind(RevisionErrorKind.UnclosedBrace, "unclosed brace pair", input) };
}

fn parseUsizeStrict(s: []const u8): usize? {
    if (s.len == 0) return null;
    for (b of s) {
        if (!isDigit(b)) return null;
    }
    return std.fmt.parseInt(usize, s, 10) catch null;
}

fn tryParseExactIsize(input: []const u8): ParsedExactIsize {
    if (input.len == 0) return ParsedExactIsize { found: false };
    let idx: usize = 0;
    let negative = false;
    if (input[0] == '-') {
        negative = true;
        idx = 1;
    } else if (input[0] == '+') idx = 1;
    if (idx >= input.len) return ParsedExactIsize { found: false };
    let i: usize = idx;
    while (i < input.len) {
        if (!isDigit(input[i])) return ParsedExactIsize { found: false };
        i += 1;
    }
    const val = std.fmt.parseInt(isize, input, 10) catch return ParsedExactIsize { found: false };
    if (val == 0 && negative) {
        return ParsedExactIsize {
            err: RevisionError.withKind(RevisionErrorKind.NegativeZero, "negative zero is invalid - remove the minus sign", input),
        };
    }
    return ParsedExactIsize { found: true, value: val };
}

fn tryParseUsizePrefix(input: []const u8): ParsedUsize {
    if (input.len == 0) return ParsedUsize { found: false };
    if (input[0] == '-' || input[0] == '+') {
        return ParsedUsize {
            err: RevisionError.withKind(RevisionErrorKind.InvalidNumber, "negative or explicitly positive numbers are invalid here", input),
        };
    }
    let num_digits: usize = 0;
    while (num_digits < input.len && isDigit(input[num_digits])) {
        num_digits += 1;
    }
    if (num_digits == 0) return ParsedUsize { found: false };
    const slice = input[0..num_digits];
    const val = std.fmt.parseInt(usize, slice, 10) catch return ParsedUsize { err: RevisionError.withKind(RevisionErrorKind.InvalidNumber, "could not parse number", slice) };
    return ParsedUsize { found: true, value: val, consumed: num_digits };
}

fn tryParseIsizePrefix(input: []const u8): ParsedIsize {
    if (input.len == 0) return ParsedIsize { found: false };
    if (input[0] == '+') {
        return ParsedIsize {
            err: RevisionError.withKind(RevisionErrorKind.InvalidNumber, "explicitly positive numbers are invalid here", input),
        };
    }
    const negative = input[0] == '-';
    let num_digits: usize = 0;
    while (num_digits < input.len && (isDigit(input[num_digits]) || input[num_digits] == '-')) {
        num_digits += 1;
    }
    if (num_digits == 0) return ParsedIsize { found: false };
    if (num_digits == 1 && negative) {
        return ParsedIsize { found: true, value: -1, negative: true, consumed: 1 };
    }
    const slice = input[0..num_digits];
    const exact = tryParseExactIsize(slice);
    if (exact.err.isErr()) return ParsedIsize { err: exact.err };
    if (!exact.found) return ParsedIsize { err: RevisionError.withKind(RevisionErrorKind.InvalidNumber, "could not parse number", slice) };
    return ParsedIsize { found: true, value: exact.value, negative: negative, consumed: num_digits };
}

fn parseRegexPrefix(regex: []const u8): RegexPrefixResult {
    if (regex.len > 0 && regex[0] == '!') {
        const rest = regex[1..regex.len];
        if (rest.len > 0 && rest[0] == '!') return RegexPrefixResult { regex: rest, negated: false };
        if (rest.len > 0 && rest[0] == '-') return RegexPrefixResult { regex: rest[1..rest.len], negated: true };
        return RegexPrefixResult { err: RevisionError.validationWithInput("need one character after /!, typically -", rest) };
    }
    return RegexPrefixResult { regex: regex, negated: false };
}

fn tryRange(input: []const u8): RangeMatch? {
    if (input.len >= 3 && input[0] == '.' && input[1] == '.' && input[2] == '.') {
        return RangeMatch { rest: input[3..input.len], kind: SpecKind.ReachableToMergeBase };
    }
    if (input.len >= 2 && input[0] == '.' && input[1] == '.') {
        return RangeMatch { rest: input[2..input.len], kind: SpecKind.RangeBetween };
    }
    return null;
}

fn parseRevision(alloc: std.mem.Allocator, raw_input: []const u8, intercept: *InterceptRev): RevisionOutcome {
    let input = raw_input;

    // Handle leading `:` syntax (`:/regex`, `:0:path`..`:3:path`, `:path`).
    if (input.len > 0 && input[0] == ':') {
        if (input.len == 1) return RevisionOutcome { err: RevisionError.validation("':' must be followed by either slash and regex or path to lookup in HEAD tree") };
        if (input[1] == '/') {
            if (input.len == 2) return RevisionOutcome { err: RevisionError.validation("':/' must be followed by a regular expression") };
            const rp = parseRegexPrefix(input[2..input.len]);
            if (rp.err.isErr()) return RevisionOutcome { err: rp.err };
            if (rp.regex.len == 0) return RevisionOutcome { err: RevisionError.withKind(RevisionErrorKind.UnconsumedInput, "unconsumed input", input) };
            const ferr = intercept.find(rp.regex, rp.negated);
            if (ferr.isErr()) return RevisionOutcome { err: ferr };
            return RevisionOutcome { rest: "" };
        }
        if (input.len >= 3 && input[2] == ':' && input[1] >= '0' && input[1] <= '3') {
            const stage: u8 = input[1] - '0';
            const ierr = intercept.indexLookup(input[3..input.len], stage);
            if (ierr.isErr()) return RevisionOutcome { err: ierr };
            return RevisionOutcome { rest: "" };
        }
        const ierr = intercept.indexLookup(input[1..input.len], 0);
        if (ierr.isErr()) return RevisionOutcome { err: ierr };
        return RevisionOutcome { rest: "" };
    }

    // Locate the first separator (`~`, `^`, `:`, `..`, or `@` when standalone / followed by `{` or separator).
    let sep_pos: usize? = null;
    let consecutive_hex: usize = 0;
    let all_hex_so_far = true;
    {
        let ofs: usize = 0;
        let cursor = input;
        while (cursor.len > 0) {
            let found_pos: usize? = null;
            for (pos of 0..cursor.len) {
                const b = cursor[pos];
                if (b == '@') {
                    if (cursor.len == 1) {
                        found_pos = @intCast(pos);
                        break;
                    }
                    const next_b: u8? = if (pos + 1 < cursor.len) cursor[pos + 1] else null;
                    const next2_b: u8? = if (pos + 2 < cursor.len) cursor[pos + 2] else null;
                    if (pos != 0 && next_b == '.' && next2_b == '.') continue;
                    if (next_b == '{' || (next_b != null && isSeparator(next_b.?))) {
                        found_pos = @intCast(pos);
                        break;
                    }
                } else if (isSeparator(b)) {
                    found_pos = @intCast(pos);
                    break;
                } else {
                    if (all_hex_so_far) {
                        if (isHexDigit(b)) consecutive_hex += 1; else all_hex_so_far = false;
                    }
                }
            }
            if (pos := found_pos) {
                const b = cursor[pos];
                if (b != '.' || (pos + 1 < cursor.len && cursor[pos + 1] == '.')) {
                    sep_pos = ofs + pos;
                    break;
                }
                ofs += pos + 1;
                cursor = cursor[(pos + 1)..cursor.len];
            } else break;
        }
    }
    const name_end = sep_pos orelse input.len;
    const name = input[0..name_end];
    let sep: u8? = if (p := sep_pos) input[p] else null;
    let has_ref_or_implied_name = name.len == 0;
    const next_after_sep: u8? = if (p := sep_pos) (if (p + 1 < input.len) input[p + 1] else null) else null;
    if (name.len == 0 && sep == '@' && next_after_sep != '{') {
        const herr = intercept.findRef("HEAD");
        if (herr.isErr()) return RevisionOutcome { err: RevisionError.validation("delegate did not find the HEAD reference") };
        const next_pos = sep_pos.? + 1;
        sep_pos = next_pos;
        if (next_pos >= input.len) return RevisionOutcome { rest: "" };
        sep = input[next_pos];
    } else {
        let resolved = false;
        if (all_hex_so_far && consecutive_hex >= PREFIX_MIN_HEX_LEN && sep != '@') {
            if (trySetPrefix(intercept, name, null)) resolved = true;
        }
        if (!resolved && sep != '@') {
            if (ld := longDescribePrefix(name)) {
                if (trySetPrefix(intercept, ld.prefix, ld.hint)) resolved = true;
            } else if (sd := shortDescribePrefix(name)) {
                if (trySetPrefix(intercept, sd, null)) resolved = true;
            }
        }
        if (!resolved) {
            if (name.len == 0) resolved = true; else {
                const rerr = intercept.findRef(name);
                if (rerr.isOk()) {
                    has_ref_or_implied_name = true;
                    resolved = true;
                }
            }
        }
        if (!resolved) return RevisionOutcome { err: RevisionError.validationWithInput("couldn't parse revision", input) };
    }

    // Handle `@{...}` selectors if separator is `@`.
    if (sep == '@') {
        let past_sep = if (p := sep_pos) input[(p + 1)..input.len] else input[input.len..input.len];
        let first_selector = true;
        while (true) {
            let po = parens(alloc, past_sep);
            if (po.err.isErr()) return RevisionOutcome { err: po.err };
            if (!po.has_value) {
                const err_slice = if (p := sep_pos) input[p..input.len] else input[input.len..input.len];
                return RevisionOutcome { err: RevisionError.validationWithInput("@ character must be standalone or followed by {<content>}", err_slice) };
            }
            defer po.value.deinit(alloc);
            const nav = po.value.inner;
            const rest = po.value.rest;
            const parsed_num = tryParseExactIsize(nav);
            if (parsed_num.err.isErr()) return RevisionOutcome { err: parsed_num.err };
            if (parsed_num.found) {
                const n = parsed_num.value;
                if (n < 0) {
                    if (name.len == 0 && first_selector) {
                        const abs_n: usize = @intCast(-n);
                        const berr = intercept.nthCheckedOutBranch(abs_n);
                        if (berr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.nth_checked_out_branch didn't find a branch", nav) };
                    } else {
                        return RevisionOutcome { err: RevisionError.validationWithInput("reference name must be followed by positive numbers in @{n}", nav) };
                    }
                } else if (has_ref_or_implied_name) {
                    let lookup = ReflogLookup { Entry: @intCast(n) };
                    if (n >= 100_000_000) {
                        const dt = parseGitTime(nav) orelse {
                            return RevisionOutcome { err: RevisionError.validationWithInput("could not parse time for reflog lookup", nav) };
                        };
                        lookup = ReflogLookup { Date: dt };
                    }
                    const rl_err = intercept.reflog(lookup);
                    if (rl_err.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.reflog failed", nav) };
                } else {
                    return RevisionOutcome { err: RevisionError.validationWithInput("reflog entries require a ref name", name) };
                }
            } else if (first_selector && SiblingBranch.parse(nav) != null) {
                const sib = SiblingBranch.parse(nav).?;
                if (!has_ref_or_implied_name) {
                    return RevisionOutcome {
                        err: RevisionError.validationWithInput("sibling branches like 'upstream' or 'push' require a branch name with remote configuration", name),
                    };
                }
                const serr = intercept.siblingBranch(sib);
                if (serr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.sibling_branch failed", nav) };
                if (rest.len >= 2 && rest[0] == '@' && rest[1] == '{') {
                    past_sep = rest[1..rest.len];
                    first_selector = false;
                    continue;
                }
            } else if (has_ref_or_implied_name) {
                const dt = parseGitTime(nav) orelse {
                    return RevisionOutcome { err: RevisionError.validationWithInput("could not parse time for reflog lookup", nav) };
                };
                const rl_err = intercept.reflog(ReflogLookup { Date: dt });
                if (rl_err.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.reflog failed", nav) };
            } else {
                return RevisionOutcome { err: RevisionError.validationWithInput("reflog entries require a ref name", name) };
            }
            input = rest;
            break;
        }
    } else {
        if (sep_pos == 0 && sep == '~') return RevisionOutcome { err: RevisionError.validation("tilde needs to follow an anchor, like @~") };
        const start = sep_pos orelse input.len;
        input = input[start..input.len];
    }
    return navigate(alloc, input, intercept);
}

fn navigate(alloc: std.mem.Allocator, input: []const u8, intercept: *InterceptRev): RevisionOutcome {
    let cursor: usize = 0;
    while (cursor < input.len) {
        const b = input[cursor];
        cursor += 1;
        if (b == '~') {
            const past_sep = input[cursor..input.len];
            const pu = tryParseUsizePrefix(past_sep);
            if (pu.err.isErr()) return RevisionOutcome { err: pu.err };
            const number: usize = if (pu.found) pu.value else 1;
            const consumed: usize = if (pu.found) pu.consumed else 0;
            const terr = intercept.traverse(Traversal { NthAncestor: number });
            if (terr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.traverse failed", input) };
            cursor += consumed;
        } else if (b == '^') {
            const past_sep = input[cursor..input.len];
            const pi = tryParseIsizePrefix(past_sep);
            if (pi.err.isErr()) return RevisionOutcome { err: pi.err };
            if (pi.found) {
                if (pi.negative) {
                    const pos_n: usize = @intCast(-pi.value);
                    const terr = intercept.traverse(Traversal { NthParent: pos_n });
                    if (terr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.traverse failed", past_sep) };
                    const kerr = intercept.setKind(SpecKind.RangeBetween);
                    if (kerr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.kind failed", past_sep) };
                    if (intercept.has_last_prefix) {
                        const pref = intercept.last_prefix.?;
                        const hint_ref: PrefixHint? = if (h := intercept.last_prefix_hint) h.toRef() else null;
                        intercept.has_last_prefix = false;
                        const perr = intercept.inner.disambiguatePrefix(pref, hint_ref);
                        if (perr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.disambiguate_prefix failed", past_sep) };
                    } else if (rname := intercept.last_ref) {
                        const rerr = intercept.inner.findRef(rname);
                        if (rerr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.find_ref failed", past_sep) };
                    } else {
                        return RevisionOutcome { err: RevisionError.withKind(RevisionErrorKind.UnconsumedInput, "unconsumed input", past_sep) };
                    }
                    cursor += pi.consumed;
                    const rest = input[cursor..input.len];
                    const derr = intercept.done();
                    if (derr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("navigation succeeded, but no revision was produced as intermediate step", rest) };
                    return RevisionOutcome { rest: rest };
                } else if (pi.value == 0) {
                    const perr = intercept.peelUntil(PeelTo { ObjectKind: ObjectKind.Commit });
                    if (perr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("unknown navigation", past_sep) };
                } else {
                    const pos_n: usize = @intCast(pi.value);
                    const terr = intercept.traverse(Traversal { NthParent: pos_n });
                    if (terr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("unknown navigation", past_sep) };
                }
                cursor += pi.consumed;
            } else if (past_sep.len > 0 && past_sep[0] == '{') {
                let po = parens(alloc, past_sep);
                if (po.err.isErr()) return RevisionOutcome { err: po.err };
                defer po.value.deinit(alloc);
                cursor += po.value.consumed;
                const kind_str = po.value.inner;
                if (kind_str.len > 0 && kind_str[0] == '/') {
                    const rp = parseRegexPrefix(kind_str[1..kind_str.len]);
                    if (rp.err.isErr()) return RevisionOutcome { err: rp.err };
                    const ferr = intercept.find(rp.regex, rp.negated);
                    if (ferr.isErr()) return RevisionOutcome { err: ferr };
                    continue;
                }
                let target: PeelTo = PeelTo.recursiveTagObject();
                if (std.mem.eql(u8, kind_str, "commit")) {
                    target = PeelTo { ObjectKind: ObjectKind.Commit };
                } else if (std.mem.eql(u8, kind_str, "tag")) {
                    target = PeelTo { ObjectKind: ObjectKind.Tag };
                } else if (std.mem.eql(u8, kind_str, "tree")) {
                    target = PeelTo { ObjectKind: ObjectKind.Tree };
                } else if (std.mem.eql(u8, kind_str, "blob")) {
                    target = PeelTo { ObjectKind: ObjectKind.Blob };
                } else if (std.mem.eql(u8, kind_str, "object")) target = PeelTo.validObject(); else if (kind_str.len == 0) target = PeelTo.recursiveTagObject(); else {
                    return RevisionOutcome {
                        err: RevisionError.withKind(RevisionErrorKind.UnknownPeelTarget, "cannot peel to unknown target", kind_str),
                    };
                }
                const perr = intercept.peelUntil(target);
                if (perr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.peel_until failed", past_sep) };
            } else if (past_sep.len > 0 && past_sep[0] == '!') {
                const rest = input[(cursor + 1)..input.len];
                const kerr = intercept.setKind(SpecKind.ExcludeReachableFromParents);
                if (kerr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.kind failed", rest) };
                const derr = intercept.done();
                if (derr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("navigation succeeded, but no revision was produced as intermediate step", rest) };
                return RevisionOutcome { rest: rest };
            } else if (past_sep.len > 0 && past_sep[0] == '@') {
                const rest = input[(cursor + 1)..input.len];
                const kerr = intercept.setKind(SpecKind.IncludeReachableFromParents);
                if (kerr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.kind failed", rest) };
                const derr = intercept.done();
                if (derr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("navigation succeeded, but no revision was produced as intermediate step", rest) };
                return RevisionOutcome { rest: rest };
            } else {
                const terr = intercept.traverse(Traversal { NthParent: 1 });
                if (terr.isErr()) return RevisionOutcome { err: RevisionError.validationWithInput("delegate.parent failed", past_sep) };
            }
        } else if (b == ':') {
            const perr = intercept.peelUntil(PeelTo { Path: input[cursor..input.len] });
            if (perr.isErr()) return RevisionOutcome { err: RevisionError.validation("delegate.peel_until failed") };
            return RevisionOutcome { rest: "" };
        } else {
            return RevisionOutcome { rest: input[(cursor - 1)..input.len] };
        }
    }
    return RevisionOutcome { rest: "" };
}
