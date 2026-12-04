// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Script — part 2/2 (Unicode 16.0.0, 1:1 port of `unicode_tables/script.rs`).
const FEATURE_UNICODE_SCRIPT: bool = true;

import { UcdRange } from "./types.cp";

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SUNDANESE: [2]UcdRange = [
    UcdRange { start: 0x1B80, end: 0x1BBF },
    UcdRange { start: 0x1CC0, end: 0x1CC7 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SUNUWAR: [2]UcdRange = [
    UcdRange { start: 0x011BC0, end: 0x011BE1 },
    UcdRange { start: 0x011BF0, end: 0x011BF9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SYLOTI_NAGRI: [1]UcdRange = [
    UcdRange { start: 0xA800, end: 0xA82C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SYRIAC: [4]UcdRange = [
    UcdRange { start: 0x0700, end: 0x070D },
    UcdRange { start: 0x070F, end: 0x074A },
    UcdRange { start: 0x074D, end: 0x074F },
    UcdRange { start: 0x0860, end: 0x086A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAGALOG: [2]UcdRange = [
    UcdRange { start: 0x1700, end: 0x1715 },
    UcdRange { start: 0x171F, end: 0x171F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAGBANWA: [3]UcdRange = [
    UcdRange { start: 0x1760, end: 0x176C },
    UcdRange { start: 0x176E, end: 0x1770 },
    UcdRange { start: 0x1772, end: 0x1773 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAI_LE: [2]UcdRange = [
    UcdRange { start: 0x1950, end: 0x196D },
    UcdRange { start: 0x1970, end: 0x1974 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAI_THAM: [5]UcdRange = [
    UcdRange { start: 0x1A20, end: 0x1A5E },
    UcdRange { start: 0x1A60, end: 0x1A7C },
    UcdRange { start: 0x1A7F, end: 0x1A89 },
    UcdRange { start: 0x1A90, end: 0x1A99 },
    UcdRange { start: 0x1AA0, end: 0x1AAD },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAI_VIET: [2]UcdRange = [
    UcdRange { start: 0xAA80, end: 0xAAC2 },
    UcdRange { start: 0xAADB, end: 0xAADF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAKRI: [2]UcdRange = [
    UcdRange { start: 0x011680, end: 0x0116B9 },
    UcdRange { start: 0x0116C0, end: 0x0116C9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TAMIL: [18]UcdRange = [
    UcdRange { start: 0x0B82, end: 0x0B83 },
    UcdRange { start: 0x0B85, end: 0x0B8A },
    UcdRange { start: 0x0B8E, end: 0x0B90 },
    UcdRange { start: 0x0B92, end: 0x0B95 },
    UcdRange { start: 0x0B99, end: 0x0B9A },
    UcdRange { start: 0x0B9C, end: 0x0B9C },
    UcdRange { start: 0x0B9E, end: 0x0B9F },
    UcdRange { start: 0x0BA3, end: 0x0BA4 },
    UcdRange { start: 0x0BA8, end: 0x0BAA },
    UcdRange { start: 0x0BAE, end: 0x0BB9 },
    UcdRange { start: 0x0BBE, end: 0x0BC2 },
    UcdRange { start: 0x0BC6, end: 0x0BC8 },
    UcdRange { start: 0x0BCA, end: 0x0BCD },
    UcdRange { start: 0x0BD0, end: 0x0BD0 },
    UcdRange { start: 0x0BD7, end: 0x0BD7 },
    UcdRange { start: 0x0BE6, end: 0x0BFA },
    UcdRange { start: 0x011FC0, end: 0x011FF1 },
    UcdRange { start: 0x011FFF, end: 0x011FFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TANGSA: [2]UcdRange = [
    UcdRange { start: 0x016A70, end: 0x016ABE },
    UcdRange { start: 0x016AC0, end: 0x016AC9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TANGUT: [4]UcdRange = [
    UcdRange { start: 0x016FE0, end: 0x016FE0 },
    UcdRange { start: 0x017000, end: 0x0187F7 },
    UcdRange { start: 0x018800, end: 0x018AFF },
    UcdRange { start: 0x018D00, end: 0x018D08 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TELUGU: [13]UcdRange = [
    UcdRange { start: 0x0C00, end: 0x0C0C },
    UcdRange { start: 0x0C0E, end: 0x0C10 },
    UcdRange { start: 0x0C12, end: 0x0C28 },
    UcdRange { start: 0x0C2A, end: 0x0C39 },
    UcdRange { start: 0x0C3C, end: 0x0C44 },
    UcdRange { start: 0x0C46, end: 0x0C48 },
    UcdRange { start: 0x0C4A, end: 0x0C4D },
    UcdRange { start: 0x0C55, end: 0x0C56 },
    UcdRange { start: 0x0C58, end: 0x0C5A },
    UcdRange { start: 0x0C5D, end: 0x0C5D },
    UcdRange { start: 0x0C60, end: 0x0C63 },
    UcdRange { start: 0x0C66, end: 0x0C6F },
    UcdRange { start: 0x0C77, end: 0x0C7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_THAANA: [1]UcdRange = [
    UcdRange { start: 0x0780, end: 0x07B1 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_THAI: [2]UcdRange = [
    UcdRange { start: 0x0E01, end: 0x0E3A },
    UcdRange { start: 0x0E40, end: 0x0E5B },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TIBETAN: [7]UcdRange = [
    UcdRange { start: 0x0F00, end: 0x0F47 },
    UcdRange { start: 0x0F49, end: 0x0F6C },
    UcdRange { start: 0x0F71, end: 0x0F97 },
    UcdRange { start: 0x0F99, end: 0x0FBC },
    UcdRange { start: 0x0FBE, end: 0x0FCC },
    UcdRange { start: 0x0FCE, end: 0x0FD4 },
    UcdRange { start: 0x0FD9, end: 0x0FDA },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TIFINAGH: [3]UcdRange = [
    UcdRange { start: 0x2D30, end: 0x2D67 },
    UcdRange { start: 0x2D6F, end: 0x2D70 },
    UcdRange { start: 0x2D7F, end: 0x2D7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TIRHUTA: [2]UcdRange = [
    UcdRange { start: 0x011480, end: 0x0114C7 },
    UcdRange { start: 0x0114D0, end: 0x0114D9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TODHRI: [1]UcdRange = [
    UcdRange { start: 0x0105C0, end: 0x0105F3 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TOTO: [1]UcdRange = [
    UcdRange { start: 0x01E290, end: 0x01E2AE },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_TULU_TIGALARI: [11]UcdRange = [
    UcdRange { start: 0x011380, end: 0x011389 },
    UcdRange { start: 0x01138B, end: 0x01138B },
    UcdRange { start: 0x01138E, end: 0x01138E },
    UcdRange { start: 0x011390, end: 0x0113B5 },
    UcdRange { start: 0x0113B7, end: 0x0113C0 },
    UcdRange { start: 0x0113C2, end: 0x0113C2 },
    UcdRange { start: 0x0113C5, end: 0x0113C5 },
    UcdRange { start: 0x0113C7, end: 0x0113CA },
    UcdRange { start: 0x0113CC, end: 0x0113D5 },
    UcdRange { start: 0x0113D7, end: 0x0113D8 },
    UcdRange { start: 0x0113E1, end: 0x0113E2 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_UGARITIC: [2]UcdRange = [
    UcdRange { start: 0x010380, end: 0x01039D },
    UcdRange { start: 0x01039F, end: 0x01039F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_VAI: [1]UcdRange = [
    UcdRange { start: 0xA500, end: 0xA62B },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_VITHKUQI: [8]UcdRange = [
    UcdRange { start: 0x010570, end: 0x01057A },
    UcdRange { start: 0x01057C, end: 0x01058A },
    UcdRange { start: 0x01058C, end: 0x010592 },
    UcdRange { start: 0x010594, end: 0x010595 },
    UcdRange { start: 0x010597, end: 0x0105A1 },
    UcdRange { start: 0x0105A3, end: 0x0105B1 },
    UcdRange { start: 0x0105B3, end: 0x0105B9 },
    UcdRange { start: 0x0105BB, end: 0x0105BC },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_WANCHO: [2]UcdRange = [
    UcdRange { start: 0x01E2C0, end: 0x01E2F9 },
    UcdRange { start: 0x01E2FF, end: 0x01E2FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_WARANG_CITI: [2]UcdRange = [
    UcdRange { start: 0x0118A0, end: 0x0118F2 },
    UcdRange { start: 0x0118FF, end: 0x0118FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_YEZIDI: [3]UcdRange = [
    UcdRange { start: 0x010E80, end: 0x010EA9 },
    UcdRange { start: 0x010EAB, end: 0x010EAD },
    UcdRange { start: 0x010EB0, end: 0x010EB1 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_YI: [2]UcdRange = [
    UcdRange { start: 0xA000, end: 0xA48C },
    UcdRange { start: 0xA490, end: 0xA4C6 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ZANABAZAR_SQUARE: [1]UcdRange = [
    UcdRange { start: 0x011A00, end: 0x011A47 },
];

