// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Perl Space (Unicode 16.0.0, 1:1 port of `unicode_tables/perl_space.rs`).
const FEATURE_UNICODE_PERL: bool = true;

import { UcdRange } from "./types.cp";

@cfg(FEATURE_UNICODE_PERL)
pub const PERL_SPC_WHITE_SPACE: [10]UcdRange = [
    UcdRange { start: 0x0009, end: 0x000D },
    UcdRange { start: 0x0020, end: 0x0020 },
    UcdRange { start: 0x0085, end: 0x0085 },
    UcdRange { start: 0x00A0, end: 0x00A0 },
    UcdRange { start: 0x1680, end: 0x1680 },
    UcdRange { start: 0x2000, end: 0x200A },
    UcdRange { start: 0x2028, end: 0x2029 },
    UcdRange { start: 0x202F, end: 0x202F },
    UcdRange { start: 0x205F, end: 0x205F },
    UcdRange { start: 0x3000, end: 0x3000 },
];

/// Looks up a `Unicode Perl Space` range table by canonical Unicode value name.
@cfg(FEATURE_UNICODE_PERL)
pub fn lookupPerlSpace(name: string): ([]const UcdRange)? {
    if (name == "White_Space") { return PERL_SPC_WHITE_SPACE[0..PERL_SPC_WHITE_SPACE.len]; }
    return null;
}
