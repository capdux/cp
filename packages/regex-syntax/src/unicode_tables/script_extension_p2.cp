// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Script_Extensions — part 2/2 (Unicode 16.0.0, 1:1 port of `unicode_tables/script_extension.rs`).
const FEATURE_UNICODE_SCRIPT: bool = true;

import { UcdRange } from "./types.cp";

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_NKO: [6]UcdRange = [
    UcdRange { start: 0x060C, end: 0x060C },
    UcdRange { start: 0x061B, end: 0x061B },
    UcdRange { start: 0x061F, end: 0x061F },
    UcdRange { start: 0x07C0, end: 0x07FA },
    UcdRange { start: 0x07FD, end: 0x07FF },
    UcdRange { start: 0xFD3E, end: 0xFD3F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_NUSHU: [2]UcdRange = [
    UcdRange { start: 0x016FE1, end: 0x016FE1 },
    UcdRange { start: 0x01B170, end: 0x01B2FB },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_NYIAKENG_PUACHUE_HMONG: [4]UcdRange = [
    UcdRange { start: 0x01E100, end: 0x01E12C },
    UcdRange { start: 0x01E130, end: 0x01E13D },
    UcdRange { start: 0x01E140, end: 0x01E149 },
    UcdRange { start: 0x01E14E, end: 0x01E14F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OGHAM: [1]UcdRange = [
    UcdRange { start: 0x1680, end: 0x169C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OL_CHIKI: [1]UcdRange = [
    UcdRange { start: 0x1C50, end: 0x1C7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OL_ONAL: [3]UcdRange = [
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0x01E5D0, end: 0x01E5FA },
    UcdRange { start: 0x01E5FF, end: 0x01E5FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_HUNGARIAN: [7]UcdRange = [
    UcdRange { start: 0x205A, end: 0x205A },
    UcdRange { start: 0x205D, end: 0x205D },
    UcdRange { start: 0x2E31, end: 0x2E31 },
    UcdRange { start: 0x2E41, end: 0x2E41 },
    UcdRange { start: 0x010C80, end: 0x010CB2 },
    UcdRange { start: 0x010CC0, end: 0x010CF2 },
    UcdRange { start: 0x010CFA, end: 0x010CFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_ITALIC: [2]UcdRange = [
    UcdRange { start: 0x010300, end: 0x010323 },
    UcdRange { start: 0x01032D, end: 0x01032F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_NORTH_ARABIAN: [1]UcdRange = [
    UcdRange { start: 0x010A80, end: 0x010A9F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_PERMIC: [6]UcdRange = [
    UcdRange { start: 0x00B7, end: 0x00B7 },
    UcdRange { start: 0x0300, end: 0x0300 },
    UcdRange { start: 0x0306, end: 0x0308 },
    UcdRange { start: 0x0313, end: 0x0313 },
    UcdRange { start: 0x0483, end: 0x0483 },
    UcdRange { start: 0x010350, end: 0x01037A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_PERSIAN: [2]UcdRange = [
    UcdRange { start: 0x0103A0, end: 0x0103C3 },
    UcdRange { start: 0x0103C8, end: 0x0103D5 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_SOGDIAN: [1]UcdRange = [
    UcdRange { start: 0x010F00, end: 0x010F27 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_SOUTH_ARABIAN: [1]UcdRange = [
    UcdRange { start: 0x010A60, end: 0x010A7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_TURKIC: [3]UcdRange = [
    UcdRange { start: 0x205A, end: 0x205A },
    UcdRange { start: 0x2E30, end: 0x2E30 },
    UcdRange { start: 0x010C00, end: 0x010C48 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OLD_UYGHUR: [3]UcdRange = [
    UcdRange { start: 0x0640, end: 0x0640 },
    UcdRange { start: 0x010AF2, end: 0x010AF2 },
    UcdRange { start: 0x010F70, end: 0x010F89 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_ORIYA: [18]UcdRange = [
    UcdRange { start: 0x0951, end: 0x0952 },
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0x0B01, end: 0x0B03 },
    UcdRange { start: 0x0B05, end: 0x0B0C },
    UcdRange { start: 0x0B0F, end: 0x0B10 },
    UcdRange { start: 0x0B13, end: 0x0B28 },
    UcdRange { start: 0x0B2A, end: 0x0B30 },
    UcdRange { start: 0x0B32, end: 0x0B33 },
    UcdRange { start: 0x0B35, end: 0x0B39 },
    UcdRange { start: 0x0B3C, end: 0x0B44 },
    UcdRange { start: 0x0B47, end: 0x0B48 },
    UcdRange { start: 0x0B4B, end: 0x0B4D },
    UcdRange { start: 0x0B55, end: 0x0B57 },
    UcdRange { start: 0x0B5C, end: 0x0B5D },
    UcdRange { start: 0x0B5F, end: 0x0B63 },
    UcdRange { start: 0x0B66, end: 0x0B77 },
    UcdRange { start: 0x1CDA, end: 0x1CDA },
    UcdRange { start: 0x1CF2, end: 0x1CF2 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OSAGE: [6]UcdRange = [
    UcdRange { start: 0x0301, end: 0x0301 },
    UcdRange { start: 0x0304, end: 0x0304 },
    UcdRange { start: 0x030B, end: 0x030B },
    UcdRange { start: 0x0358, end: 0x0358 },
    UcdRange { start: 0x0104B0, end: 0x0104D3 },
    UcdRange { start: 0x0104D8, end: 0x0104FB },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_OSMANYA: [2]UcdRange = [
    UcdRange { start: 0x010480, end: 0x01049D },
    UcdRange { start: 0x0104A0, end: 0x0104A9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_PAHAWH_HMONG: [5]UcdRange = [
    UcdRange { start: 0x016B00, end: 0x016B45 },
    UcdRange { start: 0x016B50, end: 0x016B59 },
    UcdRange { start: 0x016B5B, end: 0x016B61 },
    UcdRange { start: 0x016B63, end: 0x016B77 },
    UcdRange { start: 0x016B7D, end: 0x016B8F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_PALMYRENE: [1]UcdRange = [
    UcdRange { start: 0x010860, end: 0x01087F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_PAU_CIN_HAU: [1]UcdRange = [
    UcdRange { start: 0x011AC0, end: 0x011AF8 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_PHAGS_PA: [5]UcdRange = [
    UcdRange { start: 0x1802, end: 0x1803 },
    UcdRange { start: 0x1805, end: 0x1805 },
    UcdRange { start: 0x202F, end: 0x202F },
    UcdRange { start: 0x3002, end: 0x3002 },
    UcdRange { start: 0xA840, end: 0xA877 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_PHOENICIAN: [2]UcdRange = [
    UcdRange { start: 0x010900, end: 0x01091B },
    UcdRange { start: 0x01091F, end: 0x01091F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_PSALTER_PAHLAVI: [4]UcdRange = [
    UcdRange { start: 0x0640, end: 0x0640 },
    UcdRange { start: 0x010B80, end: 0x010B91 },
    UcdRange { start: 0x010B99, end: 0x010B9C },
    UcdRange { start: 0x010BA9, end: 0x010BAF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_REJANG: [2]UcdRange = [
    UcdRange { start: 0xA930, end: 0xA953 },
    UcdRange { start: 0xA95F, end: 0xA95F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_RUNIC: [1]UcdRange = [
    UcdRange { start: 0x16A0, end: 0x16F8 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SAMARITAN: [3]UcdRange = [
    UcdRange { start: 0x0800, end: 0x082D },
    UcdRange { start: 0x0830, end: 0x083E },
    UcdRange { start: 0x2E31, end: 0x2E31 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SAURASHTRA: [2]UcdRange = [
    UcdRange { start: 0xA880, end: 0xA8C5 },
    UcdRange { start: 0xA8CE, end: 0xA8D9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SHARADA: [8]UcdRange = [
    UcdRange { start: 0x0951, end: 0x0951 },
    UcdRange { start: 0x1CD7, end: 0x1CD7 },
    UcdRange { start: 0x1CD9, end: 0x1CD9 },
    UcdRange { start: 0x1CDC, end: 0x1CDD },
    UcdRange { start: 0x1CE0, end: 0x1CE0 },
    UcdRange { start: 0xA830, end: 0xA835 },
    UcdRange { start: 0xA838, end: 0xA838 },
    UcdRange { start: 0x011180, end: 0x0111DF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SHAVIAN: [2]UcdRange = [
    UcdRange { start: 0x00B7, end: 0x00B7 },
    UcdRange { start: 0x010450, end: 0x01047F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SIDDHAM: [2]UcdRange = [
    UcdRange { start: 0x011580, end: 0x0115B5 },
    UcdRange { start: 0x0115B8, end: 0x0115DD },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SIGNWRITING: [3]UcdRange = [
    UcdRange { start: 0x01D800, end: 0x01DA8B },
    UcdRange { start: 0x01DA9B, end: 0x01DA9F },
    UcdRange { start: 0x01DAA1, end: 0x01DAAF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SINHALA: [15]UcdRange = [
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0x0D81, end: 0x0D83 },
    UcdRange { start: 0x0D85, end: 0x0D96 },
    UcdRange { start: 0x0D9A, end: 0x0DB1 },
    UcdRange { start: 0x0DB3, end: 0x0DBB },
    UcdRange { start: 0x0DBD, end: 0x0DBD },
    UcdRange { start: 0x0DC0, end: 0x0DC6 },
    UcdRange { start: 0x0DCA, end: 0x0DCA },
    UcdRange { start: 0x0DCF, end: 0x0DD4 },
    UcdRange { start: 0x0DD6, end: 0x0DD6 },
    UcdRange { start: 0x0DD8, end: 0x0DDF },
    UcdRange { start: 0x0DE6, end: 0x0DEF },
    UcdRange { start: 0x0DF2, end: 0x0DF4 },
    UcdRange { start: 0x1CF2, end: 0x1CF2 },
    UcdRange { start: 0x0111E1, end: 0x0111F4 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SOGDIAN: [2]UcdRange = [
    UcdRange { start: 0x0640, end: 0x0640 },
    UcdRange { start: 0x010F30, end: 0x010F59 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SORA_SOMPENG: [2]UcdRange = [
    UcdRange { start: 0x0110D0, end: 0x0110E8 },
    UcdRange { start: 0x0110F0, end: 0x0110F9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SOYOMBO: [1]UcdRange = [
    UcdRange { start: 0x011A50, end: 0x011AA2 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SUNDANESE: [2]UcdRange = [
    UcdRange { start: 0x1B80, end: 0x1BBF },
    UcdRange { start: 0x1CC0, end: 0x1CC7 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SUNUWAR: [8]UcdRange = [
    UcdRange { start: 0x0300, end: 0x0301 },
    UcdRange { start: 0x0303, end: 0x0303 },
    UcdRange { start: 0x030D, end: 0x030D },
    UcdRange { start: 0x0310, end: 0x0310 },
    UcdRange { start: 0x032D, end: 0x032D },
    UcdRange { start: 0x0331, end: 0x0331 },
    UcdRange { start: 0x011BC0, end: 0x011BE1 },
    UcdRange { start: 0x011BF0, end: 0x011BF9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SYLOTI_NAGRI: [3]UcdRange = [
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0x09E6, end: 0x09EF },
    UcdRange { start: 0xA800, end: 0xA82C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_SYRIAC: [19]UcdRange = [
    UcdRange { start: 0x0303, end: 0x0304 },
    UcdRange { start: 0x0307, end: 0x0308 },
    UcdRange { start: 0x030A, end: 0x030A },
    UcdRange { start: 0x0320, end: 0x0320 },
    UcdRange { start: 0x0323, end: 0x0325 },
    UcdRange { start: 0x032D, end: 0x032E },
    UcdRange { start: 0x0330, end: 0x0330 },
    UcdRange { start: 0x060C, end: 0x060C },
    UcdRange { start: 0x061B, end: 0x061C },
    UcdRange { start: 0x061F, end: 0x061F },
    UcdRange { start: 0x0640, end: 0x0640 },
    UcdRange { start: 0x064B, end: 0x0655 },
    UcdRange { start: 0x0670, end: 0x0670 },
    UcdRange { start: 0x0700, end: 0x070D },
    UcdRange { start: 0x070F, end: 0x074A },
    UcdRange { start: 0x074D, end: 0x074F },
    UcdRange { start: 0x0860, end: 0x086A },
    UcdRange { start: 0x1DF8, end: 0x1DF8 },
    UcdRange { start: 0x1DFA, end: 0x1DFA },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAGALOG: [3]UcdRange = [
    UcdRange { start: 0x1700, end: 0x1715 },
    UcdRange { start: 0x171F, end: 0x171F },
    UcdRange { start: 0x1735, end: 0x1736 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAGBANWA: [4]UcdRange = [
    UcdRange { start: 0x1735, end: 0x1736 },
    UcdRange { start: 0x1760, end: 0x176C },
    UcdRange { start: 0x176E, end: 0x1770 },
    UcdRange { start: 0x1772, end: 0x1773 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAI_LE: [6]UcdRange = [
    UcdRange { start: 0x0300, end: 0x0301 },
    UcdRange { start: 0x0307, end: 0x0308 },
    UcdRange { start: 0x030C, end: 0x030C },
    UcdRange { start: 0x1040, end: 0x1049 },
    UcdRange { start: 0x1950, end: 0x196D },
    UcdRange { start: 0x1970, end: 0x1974 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAI_THAM: [5]UcdRange = [
    UcdRange { start: 0x1A20, end: 0x1A5E },
    UcdRange { start: 0x1A60, end: 0x1A7C },
    UcdRange { start: 0x1A7F, end: 0x1A89 },
    UcdRange { start: 0x1A90, end: 0x1A99 },
    UcdRange { start: 0x1AA0, end: 0x1AAD },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAI_VIET: [2]UcdRange = [
    UcdRange { start: 0xAA80, end: 0xAAC2 },
    UcdRange { start: 0xAADB, end: 0xAADF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAKRI: [4]UcdRange = [
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0xA830, end: 0xA839 },
    UcdRange { start: 0x011680, end: 0x0116B9 },
    UcdRange { start: 0x0116C0, end: 0x0116C9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TAMIL: [25]UcdRange = [
    UcdRange { start: 0x0951, end: 0x0952 },
    UcdRange { start: 0x0964, end: 0x0965 },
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
    UcdRange { start: 0x1CDA, end: 0x1CDA },
    UcdRange { start: 0xA8F3, end: 0xA8F3 },
    UcdRange { start: 0x011301, end: 0x011301 },
    UcdRange { start: 0x011303, end: 0x011303 },
    UcdRange { start: 0x01133B, end: 0x01133C },
    UcdRange { start: 0x011FC0, end: 0x011FF1 },
    UcdRange { start: 0x011FFF, end: 0x011FFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TANGSA: [2]UcdRange = [
    UcdRange { start: 0x016A70, end: 0x016ABE },
    UcdRange { start: 0x016AC0, end: 0x016AC9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TANGUT: [6]UcdRange = [
    UcdRange { start: 0x2FF0, end: 0x2FFF },
    UcdRange { start: 0x31EF, end: 0x31EF },
    UcdRange { start: 0x016FE0, end: 0x016FE0 },
    UcdRange { start: 0x017000, end: 0x0187F7 },
    UcdRange { start: 0x018800, end: 0x018AFF },
    UcdRange { start: 0x018D00, end: 0x018D08 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TELUGU: [17]UcdRange = [
    UcdRange { start: 0x0951, end: 0x0952 },
    UcdRange { start: 0x0964, end: 0x0965 },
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
    UcdRange { start: 0x1CDA, end: 0x1CDA },
    UcdRange { start: 0x1CF2, end: 0x1CF2 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_THAANA: [7]UcdRange = [
    UcdRange { start: 0x060C, end: 0x060C },
    UcdRange { start: 0x061B, end: 0x061C },
    UcdRange { start: 0x061F, end: 0x061F },
    UcdRange { start: 0x0660, end: 0x0669 },
    UcdRange { start: 0x0780, end: 0x07B1 },
    UcdRange { start: 0xFDF2, end: 0xFDF2 },
    UcdRange { start: 0xFDFD, end: 0xFDFD },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_THAI: [6]UcdRange = [
    UcdRange { start: 0x02BC, end: 0x02BC },
    UcdRange { start: 0x02D7, end: 0x02D7 },
    UcdRange { start: 0x0303, end: 0x0303 },
    UcdRange { start: 0x0331, end: 0x0331 },
    UcdRange { start: 0x0E01, end: 0x0E3A },
    UcdRange { start: 0x0E40, end: 0x0E5B },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TIBETAN: [8]UcdRange = [
    UcdRange { start: 0x0F00, end: 0x0F47 },
    UcdRange { start: 0x0F49, end: 0x0F6C },
    UcdRange { start: 0x0F71, end: 0x0F97 },
    UcdRange { start: 0x0F99, end: 0x0FBC },
    UcdRange { start: 0x0FBE, end: 0x0FCC },
    UcdRange { start: 0x0FCE, end: 0x0FD4 },
    UcdRange { start: 0x0FD9, end: 0x0FDA },
    UcdRange { start: 0x3008, end: 0x300B },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TIFINAGH: [7]UcdRange = [
    UcdRange { start: 0x0302, end: 0x0302 },
    UcdRange { start: 0x0304, end: 0x0304 },
    UcdRange { start: 0x0307, end: 0x0307 },
    UcdRange { start: 0x0309, end: 0x0309 },
    UcdRange { start: 0x2D30, end: 0x2D67 },
    UcdRange { start: 0x2D6F, end: 0x2D70 },
    UcdRange { start: 0x2D7F, end: 0x2D7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TIRHUTA: [6]UcdRange = [
    UcdRange { start: 0x0951, end: 0x0952 },
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0x1CF2, end: 0x1CF2 },
    UcdRange { start: 0xA830, end: 0xA839 },
    UcdRange { start: 0x011480, end: 0x0114C7 },
    UcdRange { start: 0x0114D0, end: 0x0114D9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TODHRI: [7]UcdRange = [
    UcdRange { start: 0x0301, end: 0x0301 },
    UcdRange { start: 0x0304, end: 0x0304 },
    UcdRange { start: 0x0307, end: 0x0307 },
    UcdRange { start: 0x0311, end: 0x0311 },
    UcdRange { start: 0x0313, end: 0x0313 },
    UcdRange { start: 0x035E, end: 0x035E },
    UcdRange { start: 0x0105C0, end: 0x0105F3 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TOTO: [2]UcdRange = [
    UcdRange { start: 0x02BC, end: 0x02BC },
    UcdRange { start: 0x01E290, end: 0x01E2AE },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_TULU_TIGALARI: [16]UcdRange = [
    UcdRange { start: 0x0CE6, end: 0x0CEF },
    UcdRange { start: 0x1CF2, end: 0x1CF2 },
    UcdRange { start: 0x1CF4, end: 0x1CF4 },
    UcdRange { start: 0xA830, end: 0xA835 },
    UcdRange { start: 0xA8F1, end: 0xA8F1 },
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
pub const SCX_UGARITIC: [2]UcdRange = [
    UcdRange { start: 0x010380, end: 0x01039D },
    UcdRange { start: 0x01039F, end: 0x01039F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_VAI: [1]UcdRange = [
    UcdRange { start: 0xA500, end: 0xA62B },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_VITHKUQI: [8]UcdRange = [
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
pub const SCX_WANCHO: [2]UcdRange = [
    UcdRange { start: 0x01E2C0, end: 0x01E2F9 },
    UcdRange { start: 0x01E2FF, end: 0x01E2FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_WARANG_CITI: [2]UcdRange = [
    UcdRange { start: 0x0118A0, end: 0x0118F2 },
    UcdRange { start: 0x0118FF, end: 0x0118FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_YEZIDI: [7]UcdRange = [
    UcdRange { start: 0x060C, end: 0x060C },
    UcdRange { start: 0x061B, end: 0x061B },
    UcdRange { start: 0x061F, end: 0x061F },
    UcdRange { start: 0x0660, end: 0x0669 },
    UcdRange { start: 0x010E80, end: 0x010EA9 },
    UcdRange { start: 0x010EAB, end: 0x010EAD },
    UcdRange { start: 0x010EB0, end: 0x010EB1 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_YI: [7]UcdRange = [
    UcdRange { start: 0x3001, end: 0x3002 },
    UcdRange { start: 0x3008, end: 0x3011 },
    UcdRange { start: 0x3014, end: 0x301B },
    UcdRange { start: 0x30FB, end: 0x30FB },
    UcdRange { start: 0xA000, end: 0xA48C },
    UcdRange { start: 0xA490, end: 0xA4C6 },
    UcdRange { start: 0xFF61, end: 0xFF65 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SCX_ZANABAZAR_SQUARE: [1]UcdRange = [
    UcdRange { start: 0x011A00, end: 0x011A47 },
];

