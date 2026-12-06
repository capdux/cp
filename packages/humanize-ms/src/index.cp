// Source: npm/humanize-ms@2.0.0 (https://github.com/node-modules/humanize-ms, MIT) | Upstream LOC: 16 -> CP LOC: 56 (350.0%)

import {
    parseMs,
    MS_SECOND,
    MS_MINUTE,
    MS_HOUR,
    MS_DAY,
    MS_WEEK,
    MS_YEAR,
} from "../../ms/src/index.cp";

/// Re-exported duration unit constants in milliseconds.
pub const SECOND: i64 = MS_SECOND;
pub const MINUTE: i64 = MS_MINUTE;
pub const HOUR: i64 = MS_HOUR;
pub const DAY: i64 = MS_DAY;
pub const WEEK: i64 = MS_WEEK;
pub const YEAR: i64 = MS_YEAR;

/// Input accepted by `msValue`, mirroring TypeScript `number | string` in upstream `humanize-ms`.
pub union(enum) HumanizeInput {
    number: i64,
    text: []const u8,
}

/// Transform a human-readable duration string (e.g. `"1s"`, `"2m"`, `"500ms"`,
/// `"1.5h"`, `"2d"`, `"1000"`) into milliseconds.
///
/// Returns `null` when the string cannot be parsed (mirroring `undefined` in upstream JS).
pub fn ms(t: []const u8) -> i64? {
    const parsed = parseMs(t);
    if (!parsed.ok) {
        return null;
    }
    return parsed.ms;
}

/// Idiomatic alias for `ms(t)`: converts a human-readable duration string into milliseconds.
pub fn humanizeMs(t: []const u8) -> i64? {
    return ms(t);
}

/// Pass-through overload for numeric millisecond inputs (mirrors `typeof t === 'number'`).
pub fn msNumber(t: i64) -> i64 {
    return t;
}

/// Transform either a numeric millisecond value or a human-readable duration string
/// into milliseconds (1:1 mirror of upstream `ms(t: number | string)`).
pub fn msValue(t: HumanizeInput) -> i64? {
    return switch (t) {
        .number => |n| n,
        .text => |s| ms(s),
    };
}
