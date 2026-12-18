// packages/onig/src/regex.cp — High-level Regex, Captures, FindMatches, FindCaptures, Splits, and Replacer
// Ported 1:1 from crates.io/onig@6.5.3 (src/lib.rs, src/find.rs, src/names.rs, src/replace.rs, src/pattern.rs)

import { CpVec } from "cap:col";
import {
    RegexOptions,
    SearchOptions,
    SEARCH_OPTION_NONE,
    SEARCH_OPTION_WHOLE_STRING,
    OnigError,
} from "./flags.cp";
import { Syntax } from "./syntax.cp";
import { Region, RegionPos } from "./region.cp";
import { MatchParam } from "./match_param.cp";
import {
    CompiledProgram,
    CaptureNameEntry,
    compilePattern,
    vmMatchAt,
    isDigit,
} from "./engine.cp";

/// Captured sub-matches for a single regex match (mirrors `onig::Captures`).
pub struct Captures {
    pub text: string;
    pub region: Region;
    pub offset: usize;

    pub static fn fromRegion(text: string, region: Region, offset: usize): Captures {
        return Captures {
            text: text,
            region: region,
            offset: offset,
        };
    }

    pub fn deinit(*_) {
        _.region.deinit();
    }

    /// Returns the byte `(start, end)` span of capture group `index`, or `null` if unmatched.
    pub fn pos(index: usize): RegionPos? {
        const p = _.region.pos(index) ?? return null;
        return RegionPos.create(p.start + _.offset, p.end + _.offset);
    }

    /// Returns the matched substring for capture group `index`, or `null` if unmatched (`Captures::at`).
    pub fn at(index: usize): string? {
        const p = _.pos(index) ?? return null;
        if (p.end > _.text.len || p.start > p.end) {
            return null;
        }
        return _.text[p.start..p.end];
    }

    /// Returns the total number of capture slots (including group 0).
    pub fn len(): usize {
        return _.region.len();
    }

    /// Returns true if no capture groups exist.
    pub fn isEmpty(): bool {
        return _.region.isEmpty();
    }

    /// Returns an iterator over capture group substrings (`Captures::iter`).
    pub fn iter(): SubCaptures {
        return SubCaptures {
            text: _.text,
            region: _.region.clone(),
            offset: _.offset,
            index: 0,
        };
    }

    /// Returns an iterator over capture group positions (`Captures::iter_pos`).
    pub fn iterPos(): SubCapturesPos {
        return SubCapturesPos {
            region: _.region.clone(),
            offset: _.offset,
            index: 0,
        };
    }

    /// Expands a replacement template string containing `$0`..`$9`, `${N}`, and `$$`
    /// using this `Captures` match (mirrors `onig::Captures::expand` / `Replacer`).
    pub fn expand(template: string): CpVec<u8> {
        let out = CpVec<u8>.withCapacity(template.len);
        let i: usize = 0;
        while (i < template.len) {
            if (template[i] == 36 && i + 1 < template.len) { // '$'
                const next = template[i + 1];
                if (next == 36) { // '$$' -> literal '$'
                    out.push(36);
                    i += 2;
                    continue;
                }
                if (isDigit(next)) {
                    const gidx = (next - 48) as usize;
                    if (s := _.at(gidx)) {
                        let k: usize = 0;
                        while (k < s.len) {
                            out.push(s[k]);
                            k += 1;
                        }
                    }
                    i += 2;
                    continue;
                }
                if (next == 123) { // '${...}'
                    let close = i + 2;
                    while (close < template.len && template[close] != 125) {
                        close += 1;
                    }
                    if (close < template.len) {
                        const inner = template[i + 2..close];
                        // Numeric group index inside `${N}`
                        let gidx: usize = 0;
                        let all_digits = inner.len > 0;
                        let di: usize = 0;
                        while (di < inner.len) {
                            if (isDigit(inner[di])) {
                                gidx = gidx * 10 + ((inner[di] - 48) as usize);
                            } else {
                                all_digits = false;
                                break;
                            }
                            di += 1;
                        }
                        if (all_digits) {
                            if (s := _.at(gidx)) {
                                let k: usize = 0;
                                while (k < s.len) {
                                    out.push(s[k]);
                                    k += 1;
                                }
                            }
                        }
                        i = close + 1;
                        continue;
                    }
                }
            }
            out.push(template[i]);
            i += 1;
        }
        return out;
    }
}

/// Iterator over capture substrings of a `Captures` match (`onig::SubCaptures`).
pub struct SubCaptures {
    pub text: string;
    pub region: Region;
    pub offset: usize;
    pub index: usize;

    pub fn deinit(*_) {
        _.region.deinit();
    }

    pub fn next(*_): string? {
        while (_.index < _.region.len()) {
            const idx = _.index;
            _.index += 1;
            if (p := _.region.pos(idx)) {
                const s = p.start + _.offset;
                const e = p.end + _.offset;
                if (e <= _.text.len && s <= e) {
                    return _.text[s..e];
                }
            }
        }
        return null;
    }
}

/// Iterator over capture positions of a `Captures` match (`onig::SubCapturesPos`).
pub struct SubCapturesPos {
    pub region: Region;
    pub offset: usize;
    pub index: usize;

    pub fn deinit(*_) {
        _.region.deinit();
    }

    pub fn next(*_): RegionPos? {
        while (_.index < _.region.len()) {
            const idx = _.index;
            _.index += 1;
            if (p := _.region.pos(idx)) {
                return RegionPos.create(p.start + _.offset, p.end + _.offset);
            }
        }
        return null;
    }
}

/// Compiled Oniguruma regular expression (mirrors `onig::Regex`).
pub struct Regex {
    pub program: CompiledProgram;
    pub valid: bool;
    pub compile_error: OnigError?;

    /// Compiles a regex pattern using default options and `Syntax.oniguruma()` (`Regex::new`).
    pub static fn new(pat: string): Regex {
        return Regex.withOptions(pat, RegexOptions.empty(), Syntax.defaultSyntax());
    }

    /// Compiles a regex pattern with explicit `RegexOptions` and `Syntax` (`Regex::with_options`).
    pub static fn withOptions(pat: string, options: RegexOptions, syntax: Syntax): Regex {
        const res = compilePattern(pat, options, syntax);
        return Regex {
            program: res.program,
            valid: res.ok,
            compile_error: res.err,
        };
    }

    pub fn deinit(*_) {
        _.program.deinit();
    }

    pub fn isValid(): bool {
        return _.valid;
    }

    pub fn pattern(): string {
        return _.program.pattern;
    }

    /// Returns the number of capture groups (excluding group 0, mirrors `Regex::captures_len`).
    pub fn capturesLen(): usize {
        if (_.program.capture_count <= 1) {
            return 0;
        }
        return _.program.capture_count - 1;
    }

    /// Returns the number of named capture groups (`Regex::capture_names_len`).
    pub fn captureNamesLen(): usize {
        return _.program.named_groups.len;
    }

    /// Looks up the capture group index for a named capture group `(?<name>...)`.
    pub fn captureNameIndex(name: string): usize? {
        return _.program.lookupNamedGroup(name);
    }

    /// Returns all named capture group entries.
    pub fn captureNames(): []const CaptureNameEntry {
        return _.program.named_groups.asSlice();
    }

    /// Attempts to match the regex starting at `at` within `text[0..text.len]`,
    /// populating `region` on success (mirrors `Regex::match_with_options`).
    pub fn matchWithOptions(
        text: string,
        at: usize,
        options: SearchOptions,
        region: *Region,
    ): usize? {
        if (!_.valid || at > text.len) {
            return null;
        }
        const param = MatchParam.defaultParam();
        if (vmMatchAt(_.program, text, at, text.len, options, param, region)) {
            if (p := region.pos(0)) {
                return p.end - p.start;
            }
            return 0;
        }
        return null;
    }

    /// Searches for the first match in `text` between `from` and `to`,
    /// populating `region` on success (mirrors `Regex::search_with_options`).
    pub fn searchWithOptions(
        text: string,
        from_pos: usize,
        to_pos: usize,
        options: SearchOptions,
        region: *Region,
    ): usize? {
        if (!_.valid) {
            return null;
        }
        const end_limit = if (to_pos > text.len) { text.len } else { to_pos };
        if (from_pos > end_limit) {
            return null;
        }
        const param = MatchParam.defaultParam();
        let pos = from_pos;
        while (pos <= end_limit) {
            if (vmMatchAt(_.program, text, pos, end_limit, options, param, region)) {
                if (_.program.options.isFindNotEmpty()) {
                    if (p := region.pos(0)) {
                        if (p.start == p.end) {
                            pos += 1;
                            continue;
                        }
                    }
                }
                return pos;
            }
            pos += 1;
        }
        return null;
    }

    /// Checks whether the regex matches the entire `text` (mirrors `Regex::is_match` with whole-string semantics
    /// as documented in `onig/src/lib.rs`: `match_with_options(str, 0, SEARCH_OPTION_WHOLE_STRING)`).
    pub fn isMatchWhole(text: string): bool {
        let reg = Region.new();
        defer reg.deinit();
        return _.matchWithOptions(text, 0, SearchOptions.fromBits(SEARCH_OPTION_WHOLE_STRING), *reg) != null;
    }

    /// Checks whether the regex finds any match anywhere in `text`.
    pub fn isMatch(text: string): bool {
        return _.find(text) != null;
    }

    /// Finds the byte `(start, end)` span of the first match in `text` (`Regex::find`).
    pub fn find(text: string): RegionPos? {
        let reg = Region.new();
        defer reg.deinit();
        if (_.searchWithOptions(text, 0, text.len, SearchOptions.empty(), *reg) != null) {
            return reg.pos(0);
        }
        return null;
    }

    /// Finds the first match in `text` and returns its full `Captures` (`Regex::captures`).
    pub fn captures(text: string): Captures? {
        let reg = Region.new();
        if (_.searchWithOptions(text, 0, text.len, SearchOptions.empty(), *reg) != null) {
            return Captures.fromRegion(text, reg, 0);
        }
        reg.deinit();
        return null;
    }

    /// Extracts a named capture group substring from `caps` using this regex's name table.
    pub fn captureByName(caps: Captures, name: string): string? {
        const idx = _.captureNameIndex(name) ?? return null;
        return caps.at(idx);
    }

    /// Finds all non-overlapping matches in `text` and returns their `RegionPos` spans (`find_iter`).
    pub fn findAll(text: string): CpVec<RegionPos> {
        let out = CpVec<RegionPos>.new();
        if (!_.valid) {
            return out;
        }
        let reg = Region.new();
        defer reg.deinit();
        let cursor: usize = 0;
        while (cursor <= text.len) {
            if (_.searchWithOptions(text, cursor, text.len, SearchOptions.empty(), *reg) != null) {
                if (p := reg.pos(0)) {
                    out.push(p);
                    if (p.end > cursor) {
                        cursor = p.end;
                    } else {
                        cursor = p.end + 1;
                    }
                } else {
                    break;
                }
            } else {
                break;
            }
        }
        return out;
    }

    /// Splits `text` by all matches of this regex (`Regex::split`).
    pub fn split(text: string): CpVec<string> {
        return _.splitN(text, 0);
    }

    /// Splits `text` into at most `limit` pieces (`limit == 0` means unlimited, mirrors `Regex::splitn`).
    pub fn splitN(text: string, limit: usize): CpVec<string> {
        let parts = CpVec<string>.new();
        if (!_.valid) {
            parts.push(text);
            return parts;
        }
        let matches = _.findAll(text);
        defer matches.deinit();

        let last_end: usize = 0;
        let i: usize = 0;
        while (i < matches.len) {
            if (limit > 0 && parts.len + 1 >= limit) {
                break;
            }
            if (m := matches.get(i)) {
                parts.push(text[last_end..m.start]);
                last_end = m.end;
            }
            i += 1;
        }
        parts.push(text[last_end..text.len]);
        return parts;
    }

    /// Replaces the first match in `text` with `replacement` (supporting `$0`..`$9`, `${N}`, `$$`).
    /// Mirrors `Regex::replace`.
    pub fn replace(text: string, replacement: string): CpVec<u8> {
        return _.replaceN(text, 1, replacement);
    }

    /// Replaces all non-overlapping matches in `text` with `replacement` (`Regex::replace_all`).
    pub fn replaceAll(text: string, replacement: string): CpVec<u8> {
        return _.replaceN(text, 0, replacement);
    }

    /// Replaces up to `limit` matches (`0` = unlimited) in `text` with `replacement` (`Regex::replacen`).
    pub fn replaceN(text: string, limit: usize, replacement: string): CpVec<u8> {
        let out = CpVec<u8>.withCapacity(text.len);
        if (!_.valid) {
            let k: usize = 0;
            while (k < text.len) {
                out.push(text[k]);
                k += 1;
            }
            return out;
        }

        let last_end: usize = 0;
        let cursor: usize = 0;
        let replaced: usize = 0;
        let reg = Region.new();
        defer reg.deinit();

        while (cursor <= text.len) {
            if (limit > 0 && replaced >= limit) {
                break;
            }
            if (_.searchWithOptions(text, cursor, text.len, SearchOptions.empty(), *reg) != null) {
                if (p := reg.pos(0)) {
                    // Copy unmatched prefix
                    let k = last_end;
                    while (k < p.start) {
                        out.push(text[k]);
                        k += 1;
                    }
                    // Expand replacement template using current captures
                    let caps = Captures.fromRegion(text, reg.clone(), 0);
                    let exp = caps.expand(replacement);
                    let ei: usize = 0;
                    while (ei < exp.len) {
                        if (b := exp.get(ei)) {
                            out.push(b);
                        }
                        ei += 1;
                    }
                    exp.deinit();
                    caps.deinit();

                    last_end = p.end;
                    replaced += 1;
                    if (p.end > cursor) {
                        cursor = p.end;
                    } else {
                        cursor = p.end + 1;
                    }
                } else {
                    break;
                }
            } else {
                break;
            }
        }

        // Append trailing unmatched suffix
        let tail = last_end;
        while (tail < text.len) {
            out.push(text[tail]);
            tail += 1;
        }
        return out;
    }
}

/// Iterator over all non-overlapping match positions (`onig::FindMatches`).
pub struct FindMatches {
    pub matches: CpVec<RegionPos>;
    pub index: usize;

    pub static fn collect(re: Regex, text: string): FindMatches {
        return FindMatches {
            matches: re.findAll(text),
            index: 0,
        };
    }

    pub fn deinit(*_) {
        _.matches.deinit();
    }

    pub fn next(*_): RegionPos? {
        if (_.index >= _.matches.len) {
            return null;
        }
        const item = _.matches.get(_.index);
        _.index += 1;
        return item;
    }

    pub fn remaining(): usize {
        if (_.index >= _.matches.len) return 0;
        return _.matches.len - _.index;
    }
}

/// Literal/template replacement specification (mirrors `onig::Replacer` trait).
pub struct Replacer {
    pub template: string;
    pub literal_only: bool;

    pub static fn fromTemplate(template: string): Replacer {
        return Replacer { template: template, literal_only: false };
    }

    pub static fn literal(text: string): Replacer {
        return Replacer { template: text, literal_only: true };
    }

    pub fn apply(caps: Captures): CpVec<u8> {
        if (_.literal_only) {
            let out = CpVec<u8>.withCapacity(_.template.len);
            let i: usize = 0;
            while (i < _.template.len) {
                out.push(_.template[i]);
                i += 1;
            }
            return out;
        }
        return caps.expand(_.template);
    }
}
