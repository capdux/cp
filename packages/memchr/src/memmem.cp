// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Public `memmem` substring search API: `find`, `rfind`, `find_iter`, `rfind_iter`,
// `FindIter`, `FindRevIter`, `Finder`, `FinderRev`, `FinderBuilder`, and `Prefilter`,
// mirrored from `src/memmem/mod.rs`.

import { CowBytes } from "./cow.cp";
import {
    BINARY_FREQUENCY_RANK,
    DEFAULT_FREQUENCY_RANK,
} from "./memmem_rarebytes.cp";
import {
    RabinKarpFinder,
    RabinKarpFinderRev,
} from "./memmem_rabinkarp.cp";
import {
    PrefilterConfig,
    PrefilterState,
    prefilter_config_default,
} from "./memmem_packedpair.cp";
import {
    Searcher,
    SearcherRev,
} from "./memmem_searcher.cp";

const FEATURE_ALLOC: bool = true;

/// Alias for `PrefilterConfig` matching Rust `memchr::memmem::Prefilter`.
pub type Prefilter = PrefilterConfig;

// ============================================================================
// Top-Level `memmem` Free Functions (`find`, `rfind`, `find_iter`, `rfind_iter`)
// ============================================================================

/// Returns the index of the first occurrence of `needle` in `haystack`, or `null`.
///
/// Uses Rabin-Karp for short haystacks (`< 64` bytes) for minimal latency and
/// delegates to a full `Finder` (AVX2/SSE2 packed-pair or Two-Way) for longer
/// haystacks. Guaranteed `O(needle.len + haystack.len)` time and `O(1)` space.
///
/// Mirrors Rust `memchr::memmem::find`.
pub fn find(haystack: []const u8, needle: []const u8): usize? {
    if (haystack.len < 64) {
        return RabinKarpFinder.new(needle).find(haystack, needle);
    }
    return Finder.new(needle).find(haystack);
}

/// Returns the index of the last occurrence of `needle` in `haystack`, or `null`.
///
/// Uses reverse Rabin-Karp for short haystacks (`< 64` bytes) and `FinderRev`
/// (reverse Two-Way / `memrchr`) for longer haystacks.
///
/// Mirrors Rust `memchr::memmem::rfind`.
pub fn rfind(haystack: []const u8, needle: []const u8): usize? {
    if (haystack.len < 64) {
        return RabinKarpFinderRev.new(needle).rfind(haystack, needle);
    }
    return FinderRev.new(needle).rfind(haystack);
}

/// Returns an iterator over all non-overlapping occurrences of `needle` in `haystack`.
///
/// Mirrors Rust `memchr::memmem::find_iter`.
pub fn find_iter(haystack: []const u8, needle: []const u8): FindIter {
    return FindIter.new(haystack, Finder.new(needle));
}

/// Returns a reverse iterator over all non-overlapping occurrences of `needle` in `haystack`.
///
/// Mirrors Rust `memchr::memmem::rfind_iter`.
pub fn rfind_iter(haystack: []const u8, needle: []const u8): FindRevIter {
    return FindRevIter.new(haystack, FinderRev.new(needle));
}

// ============================================================================
// `FindIter` & `FindRevIter` (Non-Overlapping Substring Iterators)
// ============================================================================

/// An iterator over non-overlapping substring matches in forward order.
///
/// Matches are reported by the byte offset at which they begin.
///
/// Mirrors Rust `memchr::memmem::FindIter`.
@[Clone, Debug]
pub struct FindIter {
    /// Haystack being searched.
    haystack: []const u8,
    /// Dynamic prefilter effectiveness state shared across iterations.
    prestate: PrefilterState,
    /// Underlying compiled forward finder.
    finder: Finder,
    /// Current byte offset into `haystack`.
    pos: usize,

    /// Creates a new `FindIter` over `haystack` using `finder`.
    pub static fn new(haystack: []const u8, finder: Finder): FindIter {
        return FindIter {
            haystack: haystack,
            prestate: PrefilterState.new(),
            finder: finder,
            pos: 0,
        };
    }

    /// Advances the iterator and returns the next non-overlapping match offset, or `null`.
    pub fn next(*_): usize? {
        if (_.pos > _.haystack.len) {
            return null;
        }
        const needle = _.finder.needle();
        const slice = _.haystack[_.pos.._.haystack.len];
        if (idx := _.finder.searcher.find(*_.prestate, slice, needle)) {
            const found = _.pos + idx;
            let step = needle.len;
            if (step < 1) {
                step = 1;
            }
            _.pos = found + step;
            return found;
        }
        _.pos = _.haystack.len + 1;
        return null;
    }

    /// Consumes the iterator and counts all remaining non-overlapping matches.
    pub fn count(*_): usize {
        let total: usize = 0;
        while (true) {
            if (_ := _.next()) {
                total += 1;
            } else {
                break;
            }
        }
        return total;
    }

    /// Returns the upper bound on remaining non-overlapping matches.
    pub fn size_hint_upper(): usize {
        if (_.pos > _.haystack.len) {
            return 0;
        }
        const rem = _.haystack.len - _.pos;
        const nlen = _.finder.needle().len;
        if (nlen == 0) {
            return rem + 1;
        }
        return rem / nlen;
    }

    /// Converts this iterator into its owned variant by copying the needle into `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn into_owned(alloc: std.mem.Allocator): FindIter! {
        const owned_finder = _.finder.into_owned(alloc)?;
        return FindIter {
            haystack: _.haystack,
            prestate: _.prestate,
            finder: owned_finder,
            pos: _.pos,
        };
    }

    /// Collects remaining match offsets into `out`, returning the number written.
    pub fn collect_into(*_, out: []usize): usize {
        let written: usize = 0;
        while (written < out.len) {
            if (idx := _.next()) {
                out[written] = idx;
                written += 1;
            } else {
                break;
            }
        }
        return written;
    }
}

/// An iterator over non-overlapping substring matches in reverse order.
///
/// Mirrors Rust `memchr::memmem::FindRevIter`.
@[Clone, Debug]
pub struct FindRevIter {
    /// Haystack being searched.
    haystack: []const u8,
    /// Underlying compiled reverse finder.
    finder: FinderRev,
    /// Current exclusive end position (`null` once exhausted past 0).
    pos: usize?,

    /// Creates a new `FindRevIter` over `haystack` using `finder`.
    pub static fn new(haystack: []const u8, finder: FinderRev): FindRevIter {
        return FindRevIter {
            haystack: haystack,
            finder: finder,
            pos: haystack.len,
        };
    }

    /// Advances the reverse iterator and returns the next match offset, or `null`.
    pub fn next(*_): usize? {
        if (end_pos := _.pos) {
            if (hit := _.finder.rfind(_.haystack[0..end_pos])) {
                if (end_pos == hit) {
                    if (end_pos == 0) {
                        _.pos = null;
                    } else {
                        _.pos = end_pos - 1;
                    }
                } else {
                    _.pos = hit;
                }
                return hit;
            }
            _.pos = null;
            return null;
        }
        return null;
    }

    /// Consumes the iterator and counts all remaining non-overlapping reverse matches.
    pub fn count(*_): usize {
        let total: usize = 0;
        while (true) {
            if (_ := _.next()) {
                total += 1;
            } else {
                break;
            }
        }
        return total;
    }

    /// Converts this reverse iterator into its owned variant using `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn into_owned(alloc: std.mem.Allocator): FindRevIter! {
        const owned_finder = _.finder.into_owned(alloc)?;
        return FindRevIter {
            haystack: _.haystack,
            finder: owned_finder,
            pos: _.pos,
        };
    }
}

// ============================================================================
// `Finder` & `FinderRev` (Reusable Compiled Substring Searchers)
// ============================================================================

/// A reusable forward substring searcher fixed to a particular needle.
///
/// Precomputes the optimal search strategy (empty, single-byte `memchr`,
/// AVX2/SSE2 packed-pair, or prefiltered Two-Way) once so that repeated
/// searches across many haystacks incur zero construction overhead.
///
/// Mirrors Rust `memchr::memmem::Finder`.
@[Clone, Debug]
pub struct Finder {
    /// Borrowed or heap-owned needle bytes.
    needle_bytes: CowBytes,
    /// Compiled meta forward searcher.
    pub searcher: Searcher,

    /// Creates a new forward `Finder` for `pat` using default settings.
    pub static fn new(pat: []const u8): Finder {
        return FinderBuilder.new().build_forward(pat);
    }

    /// Returns the index of the first occurrence of this needle in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        let prestate = PrefilterState.new();
        return _.searcher.find(*prestate, haystack, _.needle_bytes.as_slice());
    }

    /// Returns an iterator over all non-overlapping occurrences of this needle in `haystack`.
    pub fn find_iter(haystack: []const u8): FindIter {
        return FindIter.new(haystack, _.as_ref());
    }

    /// Converts this finder into an owned variant whose needle is copied into `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn into_owned(alloc: std.mem.Allocator): Finder! {
        const owned_needle = _.needle_bytes.into_owned(alloc)?;
        return Finder {
            needle_bytes: owned_needle,
            searcher: _.searcher,
        };
    }

    /// Releases any heap-owned needle buffer allocated via `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.needle_bytes.deinit(alloc);
    }

    /// Returns a borrowed view of this `Finder` without copying or allocating.
    pub fn as_ref(): Finder {
        return Finder {
            needle_bytes: _.needle_bytes.as_borrowed(),
            searcher: _.searcher,
        };
    }

    /// Returns the needle bytes that this finder searches for.
    pub fn needle(): []const u8 {
        return _.needle_bytes.as_slice();
    }
}

/// A reusable reverse substring searcher fixed to a particular needle.
///
/// Mirrors Rust `memchr::memmem::FinderRev`.
@[Clone, Debug]
pub struct FinderRev {
    /// Borrowed or heap-owned needle bytes.
    needle_bytes: CowBytes,
    /// Compiled meta reverse searcher.
    pub searcher: SearcherRev,

    /// Creates a new reverse `FinderRev` for `pat`.
    pub static fn new(pat: []const u8): FinderRev {
        return FinderBuilder.new().build_reverse(pat);
    }

    /// Returns the index of the last occurrence of this needle in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.searcher.rfind(haystack, _.needle_bytes.as_slice());
    }

    /// Returns a reverse iterator over all non-overlapping occurrences of this needle.
    pub fn rfind_iter(haystack: []const u8): FindRevIter {
        return FindRevIter.new(haystack, _.as_ref());
    }

    /// Converts this reverse finder into an owned variant using `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn into_owned(alloc: std.mem.Allocator): FinderRev! {
        const owned_needle = _.needle_bytes.into_owned(alloc)?;
        return FinderRev {
            needle_bytes: owned_needle,
            searcher: _.searcher,
        };
    }

    /// Releases any heap-owned needle buffer allocated via `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.needle_bytes.deinit(alloc);
    }

    /// Returns a borrowed view of this `FinderRev`.
    pub fn as_ref(): FinderRev {
        return FinderRev {
            needle_bytes: _.needle_bytes.as_borrowed(),
            searcher: _.searcher,
        };
    }

    /// Returns the needle bytes that this reverse finder searches for.
    pub fn needle(): []const u8 {
        return _.needle_bytes.as_slice();
    }
}

// ============================================================================
// `FinderBuilder` (Configurable Substring Searcher Builder)
// ============================================================================

/// A builder for constructing configurable forward or reverse `memmem` finders.
///
/// Allows disabling heuristic prefilters (`Prefilter.None`) or supplying custom
/// byte frequency rank tables (e.g., `BINARY_FREQUENCY_RANK`).
///
/// Mirrors Rust `memchr::memmem::FinderBuilder`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct FinderBuilder {
    /// Prefilter configuration (`PrefilterConfig.Auto` by default).
    prefilter_cfg: PrefilterConfig,

    /// Creates a new `FinderBuilder` with default settings (`PrefilterConfig.Auto`).
    pub static fn new(): FinderBuilder {
        return FinderBuilder {
            prefilter_cfg: prefilter_config_default(),
        };
    }

    /// Configures the prefilter setting for subsequent finder builds.
    pub fn prefilter(*_, cfg: PrefilterConfig): FinderBuilder {
        _.prefilter_cfg = cfg;
        return FinderBuilder { prefilter_cfg: _.prefilter_cfg };
    }

    /// Builds a forward `Finder` using default byte frequency ranks.
    pub fn build_forward(needle: []const u8): Finder {
        return _.build_forward_with_rank_table(DEFAULT_FREQUENCY_RANK, needle);
    }

    /// Builds an owned forward `Finder` by cloning `needle` into `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn build_forward_owned(alloc: std.mem.Allocator, needle: []const u8): Finder! {
        return _.build_forward_with_rank_table_owned(alloc, DEFAULT_FREQUENCY_RANK, needle);
    }

    /// Builds a forward `Finder` using a custom 256-entry frequency rank table.
    ///
    /// Mirrors Rust `FinderBuilder::build_forward_with_ranker`.
    pub fn build_forward_with_rank_table(rank_table: [256]u8, needle: []const u8): Finder {
        return Finder {
            needle_bytes: CowBytes.new(needle),
            searcher: Searcher.with_rank_table(_.prefilter_cfg, rank_table, needle),
        };
    }

    /// Builds an owned forward `Finder` using a custom 256-entry frequency rank table.
    @cfg(FEATURE_ALLOC)
    pub fn build_forward_with_rank_table_owned(
        alloc: std.mem.Allocator,
        rank_table: [256]u8,
        needle: []const u8,
    ): Finder! {
        const cow = CowBytes.from_slice_owned(alloc, needle)?;
        const searcher = Searcher.with_rank_table(_.prefilter_cfg, rank_table, cow.as_slice());
        return Finder {
            needle_bytes: cow,
            searcher: searcher,
        };
    }

    /// Builds a forward `Finder` tuned for scanning binary executables.
    pub fn build_forward_binary(needle: []const u8): Finder {
        return _.build_forward_with_rank_table(BINARY_FREQUENCY_RANK, needle);
    }

    /// Builds a reverse `FinderRev` for `needle`.
    pub fn build_reverse(needle: []const u8): FinderRev {
        return FinderRev {
            needle_bytes: CowBytes.new(needle),
            searcher: SearcherRev.new(needle),
        };
    }

    /// Builds an owned reverse `FinderRev` by cloning `needle` into `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn build_reverse_owned(alloc: std.mem.Allocator, needle: []const u8): FinderRev! {
        const cow = CowBytes.from_slice_owned(alloc, needle)?;
        const searcher = SearcherRev.new(cow.as_slice());
        return FinderRev {
            needle_bytes: cow,
            searcher: searcher,
        };
    }
}
