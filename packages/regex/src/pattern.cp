// Source: crates.io/regex (https://github.com/rust-lang/regex)
// `core::str::pattern` integration (`RegexSearcher`, `SearchStep`, `Searcher`,
// `Pattern`). 1:1 port of `src/pattern.rs` (`#[cfg(feature = "pattern")]`).

import { Span } from "./engine.cp";
import { Regex, Matches } from "./regex_str.cp";

const FEATURE_PATTERN: bool = true;

/// Discriminant for [`SearchStep`] matching `core::str::pattern::SearchStep`.
@cfg(FEATURE_PATTERN)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SearchStepKind {
    /// Expresses that a match of the pattern has been found at `haystack[start..end]`.
    Match,
    /// Expresses that `haystack[start..end]` has been rejected as a match of the pattern.
    Reject,
    /// Expresses that every byte of the haystack has been visited, ending the iteration.
    Done,
}

/// Step result yielded by [`RegexSearcher.next`].
///
/// Mirrors `core::str::pattern::SearchStep`.
@cfg(FEATURE_PATTERN)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SearchStep {
    /// Variant tag (`Match`, `Reject`, or `Done`).
    pub kind: SearchStepKind,
    /// Inclusive starting byte offset (for `Match` / `Reject`).
    pub start: usize,
    /// Exclusive ending byte offset (for `Match` / `Reject`).
    pub end: usize,

    /// Constructs a `SearchStep::Match(start, end)`.
    pub static fn matched(start: usize, end: usize): SearchStep {
        return SearchStep { kind: SearchStepKind.Match, start: start, end: end };
    }

    /// Constructs a `SearchStep::Reject(start, end)`.
    pub static fn rejected(start: usize, end: usize): SearchStep {
        return SearchStep { kind: SearchStepKind.Reject, start: start, end: end };
    }

    /// Constructs a `SearchStep::Done`.
    pub static fn done(): SearchStep {
        return SearchStep { kind: SearchStepKind.Done, start: 0, end: 0 };
    }
}

/// String searcher contract mirroring `core::str::pattern::Searcher`.
@cfg(FEATURE_PATTERN)
pub trait Searcher {
    /// Getter for the underlying string to be searched in.
    fn haystack(): string;
    /// Performs the next search step starting from the front.
    fn next(*_): SearchStep;
}

/// String pattern contract mirroring `core::str::pattern::Pattern`.
@cfg(FEATURE_PATTERN)
pub trait Pattern {
    /// Constructs the associated searcher for `haystack`.
    fn intoSearcher(*_, haystack: string): RegexSearcher;
}

/// A `Searcher` implementation backed by [`Regex`] and [`Matches`].
///
/// Mirrors Rust `regex::pattern::RegexSearcher<'r, 't>`.
@cfg(FEATURE_PATTERN)
@[Debug]
pub struct RegexSearcher {
    /// The haystack string being searched.
    pub text: string,
    /// Underlying non-overlapping match iterator.
    pub it: Matches,
    /// End byte offset of the last emitted `Match` or `Reject` step.
    pub last_step_end: usize,
    /// Pending match span buffered when a preceding `Reject` step had to be yielded first.
    pub next_match: Span?,

    /// Creates a new `RegexSearcher` for `re` over `hay`.
    pub static fn new(re: *Regex, hay: string): RegexSearcher {
        return RegexSearcher {
            text: hay,
            it: re.findIter(hay),
            last_step_end: 0,
            next_match: null,
        };
    }

    /// Returns the haystack string being searched.
    pub fn haystack(): string {
        return _.text;
    }

    /// Advances the searcher by one [`SearchStep`].
    pub fn next(*_): SearchStep {
        if (sp := _.next_match) {
            _.next_match = null;
            _.last_step_end = sp.end;
            return SearchStep.matched(sp.start, sp.end);
        }
        if (m := _.it.next()) {
            let s: usize = m.start();
            let e: usize = m.end();
            if (s == _.last_step_end) {
                _.last_step_end = e;
                return SearchStep.matched(s, e);
            } else {
                _.next_match = Span.new(s, e);
                let last: usize = _.last_step_end;
                _.last_step_end = s;
                return SearchStep.rejected(last, s);
            }
        }
        if (_.last_step_end < _.text.len) {
            let last: usize = _.last_step_end;
            _.last_step_end = _.text.len;
            return SearchStep.rejected(last, _.text.len);
        }
        return SearchStep.done();
    }
}

@cfg(FEATURE_PATTERN)
impl Searcher for RegexSearcher {
    fn haystack(): string {
        return _.text;
    }

    fn next(*_): SearchStep {
        return _.next();
    }
}

@cfg(FEATURE_PATTERN)
impl Pattern for Regex {
    fn intoSearcher(*_, haystack: string): RegexSearcher {
        return RegexSearcher.new(_, haystack);
    }
}
