// packages/onig/src/pattern.cp — std::str::pattern::Searcher adapter, CaptureNamesIter, UserPropertyRegistry, and regex escaping
// Ported 1:1 from crates.io/onig@6.5.3 (src/pattern.rs, src/names.rs, src/utils.rs)

import { CpVec } from "cap:col";
import { Region, RegionPos } from "./region.cp";
import { Regex } from "./regex.cp";
import { CaptureNameEntry } from "./engine.cp";
import { SearchOptions, UserProperty, CodePointRange } from "./flags.cp";

/// Step kind produced by `RegexSearcher.next()` (mirrors `std::str::pattern::SearchStep`).
pub enum SearchStepKind {
    /// A matched slice `[start, end)`.
    Match,
    /// An unmatched (rejected) slice `[start, end)` between matches.
    Reject,
    /// The haystack has been completely consumed.
    Done,
}

/// Step item returned by `RegexSearcher.next()`.
pub struct SearchStep {
    pub kind: SearchStepKind;
    pub start: usize;
    pub end: usize;

    pub static fn matchSpan(start: usize, end: usize): SearchStep {
        return SearchStep { kind: SearchStepKind.Match, start: start, end: end };
    }

    pub static fn rejectSpan(start: usize, end: usize): SearchStep {
        return SearchStep { kind: SearchStepKind.Reject, start: start, end: end };
    }

    pub static fn done(): SearchStep {
        return SearchStep { kind: SearchStepKind.Done, start: 0, end: 0 };
    }

    pub fn isMatch(): bool {
        return _.kind == SearchStepKind.Match;
    }

    pub fn isReject(): bool {
        return _.kind == SearchStepKind.Reject;
    }

    pub fn isDone(): bool {
        return _.kind == SearchStepKind.Done;
    }
}

/// Incremental `std::str::pattern::Searcher` implementation over a `Regex` and haystack string
/// (mirrors `onig::pattern::RegexSearcher` in `src/pattern.rs`).
pub struct RegexSearcher {
    pub haystack: string;
    pub matches: CpVec<RegionPos>;
    pub match_idx: usize;
    pub cursor: usize;
    pub finished: bool;

    pub static fn new(re: Regex, haystack: string): RegexSearcher {
        return RegexSearcher {
            haystack: haystack,
            matches: re.findAll(haystack),
            match_idx: 0,
            cursor: 0,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.matches.deinit();
    }

    pub fn haystackStr(): string {
        return _.haystack;
    }

    /// Advances the searcher, alternating `Reject` and `Match` spans until `Done`.
    pub fn nextStep(*_): SearchStep {
        if (_.finished) {
            return SearchStep.done();
        }
        if (_.match_idx < _.matches.len) {
            if (m := _.matches.get(_.match_idx)) {
                if (_.cursor < m.start) {
                    const r_start = _.cursor;
                    _.cursor = m.start;
                    return SearchStep.rejectSpan(r_start, m.start);
                }
                _.match_idx += 1;
                _.cursor = m.end;
                return SearchStep.matchSpan(m.start, m.end);
            }
        }
        if (_.cursor < _.haystack.len) {
            const r_start = _.cursor;
            _.cursor = _.haystack.len;
            _.finished = true;
            return SearchStep.rejectSpan(r_start, _.haystack.len);
        }
        _.finished = true;
        return SearchStep.done();
    }

    /// Advances directly to the next `Match` span, skipping `Reject` spans (`next_match`).
    pub fn nextMatch(*_): RegionPos? {
        while (true) {
            const step = _.nextStep();
            if (step.isMatch()) {
                return RegionPos.create(step.start, step.end);
            }
            if (step.isDone()) {
                return null;
            }
        }
    }

    /// Advances directly to the next `Reject` span (`next_reject`).
    pub fn nextReject(*_): RegionPos? {
        while (true) {
            const step = _.nextStep();
            if (step.isReject()) {
                return RegionPos.create(step.start, step.end);
            }
            if (step.isDone()) {
                return null;
            }
        }
    }
}

/// Iterator over named capture groups of a `Regex` (mirrors `onig::CaptureNames` in `src/names.rs`).
pub struct CaptureNamesIter {
    pub entries: []const CaptureNameEntry;
    pub index: usize;

    pub static fn fromRegex(re: Regex): CaptureNamesIter {
        return CaptureNamesIter {
            entries: re.captureNames(),
            index: 0,
        };
    }

    pub fn next(*_): CaptureNameEntry? {
        if (_.index >= _.entries.len) {
            return null;
        }
        const entry = _.entries[_.index];
        _.index += 1;
        return entry;
    }

    pub fn remaining(): usize {
        if (_.index >= _.entries.len) return 0;
        return _.entries.len - _.index;
    }
}

/// Registry for user-defined Unicode character properties (mirrors `define_user_property` in `src/utils.rs`).
pub struct UserPropertyRegistry {
    pub props: CpVec<UserProperty>;

    pub static fn new(): UserPropertyRegistry {
        return UserPropertyRegistry { props: CpVec<UserProperty>.new() };
    }

    pub fn deinit(*_) {
        while (_.props.len > 0) {
            const last = _.props.len - 1;
            if (p := _.props.getMut(last)) {
                p.deinit();
            }
            * = _.props.pop();
        }
        _.props.deinit();
    }

    pub fn define(*_, name: string, ranges: []const CodePointRange): bool {
        if (name.len == 0) {
            return false;
        }
        _.props.push(UserProperty.create(name, ranges));
        return true;
    }

    pub fn containsCodePoint(prop_name: string, cp: u32): bool {
        let i: usize = 0;
        while (i < _.props.len) {
            if (p := _.props.get(i)) {
                if (p.name == prop_name) {
                    return p.contains(cp);
                }
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.props.len;
    }
}

/// Returns true if byte `b` is a regex metacharacter requiring backslash escaping.
pub fn isRegexMetaChar(b: u8): bool {
    if (b == 92 || b == 46 || b == 43 || b == 42 || b == 63) return true; // \ . + * ?
    if (b == 40 || b == 41 || b == 91 || b == 93 || b == 123 || b == 125) return true; // ( ) [ ] { }
    if (b == 94 || b == 36 || b == 124) return true; // ^ $ |
    return false;
}

/// Escapes all regex metacharacters in `literal` so it matches verbatim in Oniguruma syntax.
pub fn escapeRegexLiteral(literal: string): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(literal.len);
    let i: usize = 0;
    while (i < literal.len) {
        const b = literal[i];
        if (isRegexMetaChar(b)) {
            out.push(92); // '\\'
        }
        out.push(b);
        i += 1;
    }
    return out;
}

/// Multi-pattern regex set supporting matching a haystack against multiple compiled `Regex` patterns.
pub struct RegexSet {
    pub patterns: CpVec<Regex>;

    pub static fn new(): RegexSet {
        return RegexSet { patterns: CpVec<Regex>.new() };
    }

    pub fn deinit(*_) {
        while (_.patterns.len > 0) {
            const last = _.patterns.len - 1;
            if (r := _.patterns.getMut(last)) {
                r.deinit();
            }
            * = _.patterns.pop();
        }
        _.patterns.deinit();
    }

    pub fn addPattern(*_, pat: string): bool {
        let re = Regex.new(pat);
        const ok = re.isValid();
        _.patterns.push(re);
        return ok;
    }

    pub fn len(): usize {
        return _.patterns.len;
    }

    /// Returns true if any regex in the set matches `text`.
    pub fn isMatchAny(text: string): bool {
        let i: usize = 0;
        while (i < _.patterns.len) {
            if (re := _.patterns.get(i)) {
                if (re.isMatch(text)) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    /// Returns the indices of all patterns in the set that match `text`.
    pub fn matchingIndices(text: string): CpVec<usize> {
        let out = CpVec<usize>.new();
        let i: usize = 0;
        while (i < _.patterns.len) {
            if (re := _.patterns.get(i)) {
                if (re.isMatch(text)) {
                    out.push(i);
                }
            }
            i += 1;
        }
        return out;
    }
}

/// Counts total non-overlapping matches of `re` inside `text`.
pub fn countMatches(re: Regex, text: string): usize {
    let matches = re.findAll(text);
    const n = matches.len;
    matches.deinit();
    return n;
}

/// Returns the end byte offset of the earliest match in `text` (mirrors `shortest_match`).
pub fn shortestMatchEnd(re: Regex, text: string): usize? {
    if (p := re.find(text)) {
        return p.end;
    }
    return null;
}

/// Extracts capture group `group_idx` from the first match of `re` in `text`, or `null`.
pub fn findFirstCapture(re: Regex, text: string, group_idx: usize): string? {
    let reg = Region.new();
    defer reg.deinit();
    if (re.searchWithOptions(text, 0, text.len, SearchOptions.empty(), *reg) != null) {
        if (p := reg.pos(group_idx)) {
            if (p.end <= text.len && p.start <= p.end) {
                return text[p.start..p.end];
            }
        }
    }
    return null;
}
