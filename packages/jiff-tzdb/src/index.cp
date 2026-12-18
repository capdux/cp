// Source: crates.io/jiff-tzdb@1.0.0 (https://github.com/BurntSushi/jiff, Unlicense OR MIT) | Upstream LOC: 807 -> CP LOC: 789 (97.8%)
//
// A library that embeds raw binary TZif data from the IANA Time Zone Database.
// Ported 1:1 from `jiff-tzdb` (crates.io/jiff-tzdb@1.0.0).
//
// Primary API:
// - `VERSION`: The bundled IANA Time Zone Database version string (e.g., "2026f").
// - `get(name)`: Case-insensitive ASCII binary-search lookup returning canonical name & raw TZif bytes.
// - `available()`: Iterator over all bundled IANA time zone names.
// - `TimeZoneNameIter`: Cloneable iterator over bundled time zone names.
// - `cmpIgnoreAsciiCase(s1, s2)`: ASCII case-insensitive lexicographical comparison.

import {
    VERSION as TZ_VERSION,
    TZNAME_COUNT,
    TZNAME_TO_OFFSET,
    TzNameOffset,
} from "./tzname.cp";

export { TzNameOffset, TZNAME_COUNT, TZNAME_TO_OFFSET };

import { readFileSync } from "cap:fs";

/// Lazily loaded concatenated binary TZif database payload (rearguard slim format).
let tzif_data_cache: ([]const u8)? = null;

fn tzifData(): []const u8 {
    if (d := tzif_data_cache) return d;
    const loaded = readFileSync("packages/jiff-tzdb/src/concatenated-zoneinfo.dat");
    tzif_data_cache = loaded;
    return loaded;
}

/// The version of the IANA Time Zone Database that was bundled.
pub const VERSION: string = TZ_VERSION;

/// Ordering result for ASCII case-insensitive comparison.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Result entry returned by `get(name)`.
pub struct TimeZoneEntry {
    /// Canonical IANA time zone name (with canonical ASCII capitalization).
    pub name: string;
    /// Raw binary TZif payload slice (starts with magic bytes "TZif").
    pub data: []const u8;
}

/// Convert a single ASCII byte to lowercase.
fn toAsciiLower(b: u8): u8 {
    if (b >= 65 && b <= 90) {
        return b + 32;
    }
    return b;
}

/// Like std's `eq_ignore_ascii_case`, but returns a full `Ordering`.
pub fn cmpIgnoreAsciiCase(s1: string, s2: string): Ordering {
    const min_len: usize = if (s1.len < s2.len) { s1.len } else { s2.len };
    let i: usize = 0;
    while (i < min_len) {
        const b1 = toAsciiLower(s1[i]);
        const b2 = toAsciiLower(s2[i]);
        if (b1 < b2) {
            return Ordering.Less;
        }
        if (b1 > b2) {
            return Ordering.Greater;
        }
        i += 1;
    }
    if (s1.len < s2.len) {
        return Ordering.Less;
    }
    if (s1.len > s2.len) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Finds the index of a matching entry in `TZNAME_TO_OFFSET` via binary search.
///
/// If the given time zone doesn't exist, then `null` is returned.
pub fn findIndex(query_name: string): usize? {
    let lo: usize = 0;
    let hi: usize = TZNAME_COUNT;
    while (lo < hi) {
        const mid: usize = lo + (hi - lo) / 2;
        const entry = TZNAME_TO_OFFSET[mid];
        const ord = cmpIgnoreAsciiCase(entry.name, query_name);
        match (ord) {
            Ordering.Equal => {
                return mid;
            },
            Ordering.Less => {
                lo = mid + 1;
            },
            Ordering.Greater => {
                hi = mid;
            },
        }
    }
    return null;
}

/// Returns the binary TZif data for the time zone name given.
///
/// This also returns the canonical name for the time zone. Namely, since this
/// lookup is performed without regard to ASCII case, the given name may not be
/// the canonical capitalization of the time zone.
///
/// If no matching time zone data exists, then `null` is returned.
pub fn get(name: string): TimeZoneEntry? {
    const idx = findIndex(name) ?? return null;
    const entry = TZNAME_TO_OFFSET[idx];
    return TimeZoneEntry {
        name: entry.name,
        data: tzifData()[entry.start..entry.end],
    };
}

/// Returns true if the given time zone name exists in the bundled database
/// (matched ASCII case-insensitively).
pub fn contains(name: string): bool {
    return findIndex(name) != null;
}

/// Returns the total number of bundled IANA time zone names.
pub fn count(): usize {
    return TZNAME_COUNT;
}

/// Returns the raw concatenated TZif database blob.
pub fn rawDatabase(): []const u8 {
    return tzifData();
}

/// An iterator over all time zone names embedded into this package.
///
/// There are no API guarantees on the order of this iterator.
/// This iterator is created by the `available` function.
pub struct TimeZoneNameIter {
    pos: usize = 0;

    pub static fn init(): TimeZoneNameIter {
        return TimeZoneNameIter { pos: 0 };
    }

    /// Returns the next time zone name, or `null` when exhausted.
    pub fn next(*_): string? {
        if (_.pos >= TZNAME_COUNT) {
            return null;
        }
        const name = TZNAME_TO_OFFSET[_.pos].name;
        _.pos += 1;
        return name;
    }

    /// Returns the number of remaining time zone names in this iterator.
    pub fn remaining(): usize {
        if (_.pos >= TZNAME_COUNT) {
            return 0;
        }
        return TZNAME_COUNT - _.pos;
    }

    /// Consumes the iterator and returns the total remaining count.
    pub fn count(*_): usize {
        const rem = _.remaining();
        _.pos = TZNAME_COUNT;
        return rem;
    }

    /// Returns a cloned copy of this iterator at the same position.
    pub fn clone(): TimeZoneNameIter {
        return TimeZoneNameIter { pos: _.pos };
    }
}

/// Returns an iterator over all available time zone names bundled into this package.
pub fn available(): TimeZoneNameIter {
    return TimeZoneNameIter.init();
}
