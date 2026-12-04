// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Script — part 1/2 (Unicode 16.0.0, 1:1 port of `unicode_tables/script.rs`).
const FEATURE_UNICODE_SCRIPT: bool = true;

import { UcdRange } from "./types.cp";

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ADLAM: [3]UcdRange = [
    UcdRange { start: 0x01E900, end: 0x01E94B },
    UcdRange { start: 0x01E950, end: 0x01E959 },
    UcdRange { start: 0x01E95E, end: 0x01E95F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_AHOM: [3]UcdRange = [
    UcdRange { start: 0x011700, end: 0x01171A },
    UcdRange { start: 0x01171D, end: 0x01172B },
    UcdRange { start: 0x011730, end: 0x011746 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ANATOLIAN_HIEROGLYPHS: [1]UcdRange = [
    UcdRange { start: 0x014400, end: 0x014646 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ARABIC: [59]UcdRange = [
    UcdRange { start: 0x0600, end: 0x0604 },
    UcdRange { start: 0x0606, end: 0x060B },
    UcdRange { start: 0x060D, end: 0x061A },
    UcdRange { start: 0x061C, end: 0x061E },
    UcdRange { start: 0x0620, end: 0x063F },
    UcdRange { start: 0x0641, end: 0x064A },
    UcdRange { start: 0x0656, end: 0x066F },
    UcdRange { start: 0x0671, end: 0x06DC },
    UcdRange { start: 0x06DE, end: 0x06FF },
    UcdRange { start: 0x0750, end: 0x077F },
    UcdRange { start: 0x0870, end: 0x088E },
    UcdRange { start: 0x0890, end: 0x0891 },
    UcdRange { start: 0x0897, end: 0x08E1 },
    UcdRange { start: 0x08E3, end: 0x08FF },
    UcdRange { start: 0xFB50, end: 0xFBC2 },
    UcdRange { start: 0xFBD3, end: 0xFD3D },
    UcdRange { start: 0xFD40, end: 0xFD8F },
    UcdRange { start: 0xFD92, end: 0xFDC7 },
    UcdRange { start: 0xFDCF, end: 0xFDCF },
    UcdRange { start: 0xFDF0, end: 0xFDFF },
    UcdRange { start: 0xFE70, end: 0xFE74 },
    UcdRange { start: 0xFE76, end: 0xFEFC },
    UcdRange { start: 0x010E60, end: 0x010E7E },
    UcdRange { start: 0x010EC2, end: 0x010EC4 },
    UcdRange { start: 0x010EFC, end: 0x010EFF },
    UcdRange { start: 0x01EE00, end: 0x01EE03 },
    UcdRange { start: 0x01EE05, end: 0x01EE1F },
    UcdRange { start: 0x01EE21, end: 0x01EE22 },
    UcdRange { start: 0x01EE24, end: 0x01EE24 },
    UcdRange { start: 0x01EE27, end: 0x01EE27 },
    UcdRange { start: 0x01EE29, end: 0x01EE32 },
    UcdRange { start: 0x01EE34, end: 0x01EE37 },
    UcdRange { start: 0x01EE39, end: 0x01EE39 },
    UcdRange { start: 0x01EE3B, end: 0x01EE3B },
    UcdRange { start: 0x01EE42, end: 0x01EE42 },
    UcdRange { start: 0x01EE47, end: 0x01EE47 },
    UcdRange { start: 0x01EE49, end: 0x01EE49 },
    UcdRange { start: 0x01EE4B, end: 0x01EE4B },
    UcdRange { start: 0x01EE4D, end: 0x01EE4F },
    UcdRange { start: 0x01EE51, end: 0x01EE52 },
    UcdRange { start: 0x01EE54, end: 0x01EE54 },
    UcdRange { start: 0x01EE57, end: 0x01EE57 },
    UcdRange { start: 0x01EE59, end: 0x01EE59 },
    UcdRange { start: 0x01EE5B, end: 0x01EE5B },
    UcdRange { start: 0x01EE5D, end: 0x01EE5D },
    UcdRange { start: 0x01EE5F, end: 0x01EE5F },
    UcdRange { start: 0x01EE61, end: 0x01EE62 },
    UcdRange { start: 0x01EE64, end: 0x01EE64 },
    UcdRange { start: 0x01EE67, end: 0x01EE6A },
    UcdRange { start: 0x01EE6C, end: 0x01EE72 },
    UcdRange { start: 0x01EE74, end: 0x01EE77 },
    UcdRange { start: 0x01EE79, end: 0x01EE7C },
    UcdRange { start: 0x01EE7E, end: 0x01EE7E },
    UcdRange { start: 0x01EE80, end: 0x01EE89 },
    UcdRange { start: 0x01EE8B, end: 0x01EE9B },
    UcdRange { start: 0x01EEA1, end: 0x01EEA3 },
    UcdRange { start: 0x01EEA5, end: 0x01EEA9 },
    UcdRange { start: 0x01EEAB, end: 0x01EEBB },
    UcdRange { start: 0x01EEF0, end: 0x01EEF1 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ARMENIAN: [4]UcdRange = [
    UcdRange { start: 0x0531, end: 0x0556 },
    UcdRange { start: 0x0559, end: 0x058A },
    UcdRange { start: 0x058D, end: 0x058F },
    UcdRange { start: 0xFB13, end: 0xFB17 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_AVESTAN: [2]UcdRange = [
    UcdRange { start: 0x010B00, end: 0x010B35 },
    UcdRange { start: 0x010B39, end: 0x010B3F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BALINESE: [2]UcdRange = [
    UcdRange { start: 0x1B00, end: 0x1B4C },
    UcdRange { start: 0x1B4E, end: 0x1B7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BAMUM: [2]UcdRange = [
    UcdRange { start: 0xA6A0, end: 0xA6F7 },
    UcdRange { start: 0x016800, end: 0x016A38 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BASSA_VAH: [2]UcdRange = [
    UcdRange { start: 0x016AD0, end: 0x016AED },
    UcdRange { start: 0x016AF0, end: 0x016AF5 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BATAK: [2]UcdRange = [
    UcdRange { start: 0x1BC0, end: 0x1BF3 },
    UcdRange { start: 0x1BFC, end: 0x1BFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BENGALI: [14]UcdRange = [
    UcdRange { start: 0x0980, end: 0x0983 },
    UcdRange { start: 0x0985, end: 0x098C },
    UcdRange { start: 0x098F, end: 0x0990 },
    UcdRange { start: 0x0993, end: 0x09A8 },
    UcdRange { start: 0x09AA, end: 0x09B0 },
    UcdRange { start: 0x09B2, end: 0x09B2 },
    UcdRange { start: 0x09B6, end: 0x09B9 },
    UcdRange { start: 0x09BC, end: 0x09C4 },
    UcdRange { start: 0x09C7, end: 0x09C8 },
    UcdRange { start: 0x09CB, end: 0x09CE },
    UcdRange { start: 0x09D7, end: 0x09D7 },
    UcdRange { start: 0x09DC, end: 0x09DD },
    UcdRange { start: 0x09DF, end: 0x09E3 },
    UcdRange { start: 0x09E6, end: 0x09FE },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BHAIKSUKI: [4]UcdRange = [
    UcdRange { start: 0x011C00, end: 0x011C08 },
    UcdRange { start: 0x011C0A, end: 0x011C36 },
    UcdRange { start: 0x011C38, end: 0x011C45 },
    UcdRange { start: 0x011C50, end: 0x011C6C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BOPOMOFO: [3]UcdRange = [
    UcdRange { start: 0x02EA, end: 0x02EB },
    UcdRange { start: 0x3105, end: 0x312F },
    UcdRange { start: 0x31A0, end: 0x31BF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BRAHMI: [3]UcdRange = [
    UcdRange { start: 0x011000, end: 0x01104D },
    UcdRange { start: 0x011052, end: 0x011075 },
    UcdRange { start: 0x01107F, end: 0x01107F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BRAILLE: [1]UcdRange = [
    UcdRange { start: 0x2800, end: 0x28FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BUGINESE: [2]UcdRange = [
    UcdRange { start: 0x1A00, end: 0x1A1B },
    UcdRange { start: 0x1A1E, end: 0x1A1F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_BUHID: [1]UcdRange = [
    UcdRange { start: 0x1740, end: 0x1753 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CANADIAN_ABORIGINAL: [3]UcdRange = [
    UcdRange { start: 0x1400, end: 0x167F },
    UcdRange { start: 0x18B0, end: 0x18F5 },
    UcdRange { start: 0x011AB0, end: 0x011ABF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CARIAN: [1]UcdRange = [
    UcdRange { start: 0x0102A0, end: 0x0102D0 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CAUCASIAN_ALBANIAN: [2]UcdRange = [
    UcdRange { start: 0x010530, end: 0x010563 },
    UcdRange { start: 0x01056F, end: 0x01056F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CHAKMA: [2]UcdRange = [
    UcdRange { start: 0x011100, end: 0x011134 },
    UcdRange { start: 0x011136, end: 0x011147 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CHAM: [4]UcdRange = [
    UcdRange { start: 0xAA00, end: 0xAA36 },
    UcdRange { start: 0xAA40, end: 0xAA4D },
    UcdRange { start: 0xAA50, end: 0xAA59 },
    UcdRange { start: 0xAA5C, end: 0xAA5F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CHEROKEE: [3]UcdRange = [
    UcdRange { start: 0x13A0, end: 0x13F5 },
    UcdRange { start: 0x13F8, end: 0x13FD },
    UcdRange { start: 0xAB70, end: 0xABBF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CHORASMIAN: [1]UcdRange = [
    UcdRange { start: 0x010FB0, end: 0x010FCB },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_COMMON: [174]UcdRange = [
    UcdRange { start: 0x0000, end: 0x0040 },
    UcdRange { start: 0x005B, end: 0x0060 },
    UcdRange { start: 0x007B, end: 0x00A9 },
    UcdRange { start: 0x00AB, end: 0x00B9 },
    UcdRange { start: 0x00BB, end: 0x00BF },
    UcdRange { start: 0x00D7, end: 0x00D7 },
    UcdRange { start: 0x00F7, end: 0x00F7 },
    UcdRange { start: 0x02B9, end: 0x02DF },
    UcdRange { start: 0x02E5, end: 0x02E9 },
    UcdRange { start: 0x02EC, end: 0x02FF },
    UcdRange { start: 0x0374, end: 0x0374 },
    UcdRange { start: 0x037E, end: 0x037E },
    UcdRange { start: 0x0385, end: 0x0385 },
    UcdRange { start: 0x0387, end: 0x0387 },
    UcdRange { start: 0x0605, end: 0x0605 },
    UcdRange { start: 0x060C, end: 0x060C },
    UcdRange { start: 0x061B, end: 0x061B },
    UcdRange { start: 0x061F, end: 0x061F },
    UcdRange { start: 0x0640, end: 0x0640 },
    UcdRange { start: 0x06DD, end: 0x06DD },
    UcdRange { start: 0x08E2, end: 0x08E2 },
    UcdRange { start: 0x0964, end: 0x0965 },
    UcdRange { start: 0x0E3F, end: 0x0E3F },
    UcdRange { start: 0x0FD5, end: 0x0FD8 },
    UcdRange { start: 0x10FB, end: 0x10FB },
    UcdRange { start: 0x16EB, end: 0x16ED },
    UcdRange { start: 0x1735, end: 0x1736 },
    UcdRange { start: 0x1802, end: 0x1803 },
    UcdRange { start: 0x1805, end: 0x1805 },
    UcdRange { start: 0x1CD3, end: 0x1CD3 },
    UcdRange { start: 0x1CE1, end: 0x1CE1 },
    UcdRange { start: 0x1CE9, end: 0x1CEC },
    UcdRange { start: 0x1CEE, end: 0x1CF3 },
    UcdRange { start: 0x1CF5, end: 0x1CF7 },
    UcdRange { start: 0x1CFA, end: 0x1CFA },
    UcdRange { start: 0x2000, end: 0x200B },
    UcdRange { start: 0x200E, end: 0x2064 },
    UcdRange { start: 0x2066, end: 0x2070 },
    UcdRange { start: 0x2074, end: 0x207E },
    UcdRange { start: 0x2080, end: 0x208E },
    UcdRange { start: 0x20A0, end: 0x20C0 },
    UcdRange { start: 0x2100, end: 0x2125 },
    UcdRange { start: 0x2127, end: 0x2129 },
    UcdRange { start: 0x212C, end: 0x2131 },
    UcdRange { start: 0x2133, end: 0x214D },
    UcdRange { start: 0x214F, end: 0x215F },
    UcdRange { start: 0x2189, end: 0x218B },
    UcdRange { start: 0x2190, end: 0x2429 },
    UcdRange { start: 0x2440, end: 0x244A },
    UcdRange { start: 0x2460, end: 0x27FF },
    UcdRange { start: 0x2900, end: 0x2B73 },
    UcdRange { start: 0x2B76, end: 0x2B95 },
    UcdRange { start: 0x2B97, end: 0x2BFF },
    UcdRange { start: 0x2E00, end: 0x2E5D },
    UcdRange { start: 0x2FF0, end: 0x3004 },
    UcdRange { start: 0x3006, end: 0x3006 },
    UcdRange { start: 0x3008, end: 0x3020 },
    UcdRange { start: 0x3030, end: 0x3037 },
    UcdRange { start: 0x303C, end: 0x303F },
    UcdRange { start: 0x309B, end: 0x309C },
    UcdRange { start: 0x30A0, end: 0x30A0 },
    UcdRange { start: 0x30FB, end: 0x30FC },
    UcdRange { start: 0x3190, end: 0x319F },
    UcdRange { start: 0x31C0, end: 0x31E5 },
    UcdRange { start: 0x31EF, end: 0x31EF },
    UcdRange { start: 0x3220, end: 0x325F },
    UcdRange { start: 0x327F, end: 0x32CF },
    UcdRange { start: 0x32FF, end: 0x32FF },
    UcdRange { start: 0x3358, end: 0x33FF },
    UcdRange { start: 0x4DC0, end: 0x4DFF },
    UcdRange { start: 0xA700, end: 0xA721 },
    UcdRange { start: 0xA788, end: 0xA78A },
    UcdRange { start: 0xA830, end: 0xA839 },
    UcdRange { start: 0xA92E, end: 0xA92E },
    UcdRange { start: 0xA9CF, end: 0xA9CF },
    UcdRange { start: 0xAB5B, end: 0xAB5B },
    UcdRange { start: 0xAB6A, end: 0xAB6B },
    UcdRange { start: 0xFD3E, end: 0xFD3F },
    UcdRange { start: 0xFE10, end: 0xFE19 },
    UcdRange { start: 0xFE30, end: 0xFE52 },
    UcdRange { start: 0xFE54, end: 0xFE66 },
    UcdRange { start: 0xFE68, end: 0xFE6B },
    UcdRange { start: 0xFEFF, end: 0xFEFF },
    UcdRange { start: 0xFF01, end: 0xFF20 },
    UcdRange { start: 0xFF3B, end: 0xFF40 },
    UcdRange { start: 0xFF5B, end: 0xFF65 },
    UcdRange { start: 0xFF70, end: 0xFF70 },
    UcdRange { start: 0xFF9E, end: 0xFF9F },
    UcdRange { start: 0xFFE0, end: 0xFFE6 },
    UcdRange { start: 0xFFE8, end: 0xFFEE },
    UcdRange { start: 0xFFF9, end: 0xFFFD },
    UcdRange { start: 0x010100, end: 0x010102 },
    UcdRange { start: 0x010107, end: 0x010133 },
    UcdRange { start: 0x010137, end: 0x01013F },
    UcdRange { start: 0x010190, end: 0x01019C },
    UcdRange { start: 0x0101D0, end: 0x0101FC },
    UcdRange { start: 0x0102E1, end: 0x0102FB },
    UcdRange { start: 0x01BCA0, end: 0x01BCA3 },
    UcdRange { start: 0x01CC00, end: 0x01CCF9 },
    UcdRange { start: 0x01CD00, end: 0x01CEB3 },
    UcdRange { start: 0x01CF50, end: 0x01CFC3 },
    UcdRange { start: 0x01D000, end: 0x01D0F5 },
    UcdRange { start: 0x01D100, end: 0x01D126 },
    UcdRange { start: 0x01D129, end: 0x01D166 },
    UcdRange { start: 0x01D16A, end: 0x01D17A },
    UcdRange { start: 0x01D183, end: 0x01D184 },
    UcdRange { start: 0x01D18C, end: 0x01D1A9 },
    UcdRange { start: 0x01D1AE, end: 0x01D1EA },
    UcdRange { start: 0x01D2C0, end: 0x01D2D3 },
    UcdRange { start: 0x01D2E0, end: 0x01D2F3 },
    UcdRange { start: 0x01D300, end: 0x01D356 },
    UcdRange { start: 0x01D360, end: 0x01D378 },
    UcdRange { start: 0x01D400, end: 0x01D454 },
    UcdRange { start: 0x01D456, end: 0x01D49C },
    UcdRange { start: 0x01D49E, end: 0x01D49F },
    UcdRange { start: 0x01D4A2, end: 0x01D4A2 },
    UcdRange { start: 0x01D4A5, end: 0x01D4A6 },
    UcdRange { start: 0x01D4A9, end: 0x01D4AC },
    UcdRange { start: 0x01D4AE, end: 0x01D4B9 },
    UcdRange { start: 0x01D4BB, end: 0x01D4BB },
    UcdRange { start: 0x01D4BD, end: 0x01D4C3 },
    UcdRange { start: 0x01D4C5, end: 0x01D505 },
    UcdRange { start: 0x01D507, end: 0x01D50A },
    UcdRange { start: 0x01D50D, end: 0x01D514 },
    UcdRange { start: 0x01D516, end: 0x01D51C },
    UcdRange { start: 0x01D51E, end: 0x01D539 },
    UcdRange { start: 0x01D53B, end: 0x01D53E },
    UcdRange { start: 0x01D540, end: 0x01D544 },
    UcdRange { start: 0x01D546, end: 0x01D546 },
    UcdRange { start: 0x01D54A, end: 0x01D550 },
    UcdRange { start: 0x01D552, end: 0x01D6A5 },
    UcdRange { start: 0x01D6A8, end: 0x01D7CB },
    UcdRange { start: 0x01D7CE, end: 0x01D7FF },
    UcdRange { start: 0x01EC71, end: 0x01ECB4 },
    UcdRange { start: 0x01ED01, end: 0x01ED3D },
    UcdRange { start: 0x01F000, end: 0x01F02B },
    UcdRange { start: 0x01F030, end: 0x01F093 },
    UcdRange { start: 0x01F0A0, end: 0x01F0AE },
    UcdRange { start: 0x01F0B1, end: 0x01F0BF },
    UcdRange { start: 0x01F0C1, end: 0x01F0CF },
    UcdRange { start: 0x01F0D1, end: 0x01F0F5 },
    UcdRange { start: 0x01F100, end: 0x01F1AD },
    UcdRange { start: 0x01F1E6, end: 0x01F1FF },
    UcdRange { start: 0x01F201, end: 0x01F202 },
    UcdRange { start: 0x01F210, end: 0x01F23B },
    UcdRange { start: 0x01F240, end: 0x01F248 },
    UcdRange { start: 0x01F250, end: 0x01F251 },
    UcdRange { start: 0x01F260, end: 0x01F265 },
    UcdRange { start: 0x01F300, end: 0x01F6D7 },
    UcdRange { start: 0x01F6DC, end: 0x01F6EC },
    UcdRange { start: 0x01F6F0, end: 0x01F6FC },
    UcdRange { start: 0x01F700, end: 0x01F776 },
    UcdRange { start: 0x01F77B, end: 0x01F7D9 },
    UcdRange { start: 0x01F7E0, end: 0x01F7EB },
    UcdRange { start: 0x01F7F0, end: 0x01F7F0 },
    UcdRange { start: 0x01F800, end: 0x01F80B },
    UcdRange { start: 0x01F810, end: 0x01F847 },
    UcdRange { start: 0x01F850, end: 0x01F859 },
    UcdRange { start: 0x01F860, end: 0x01F887 },
    UcdRange { start: 0x01F890, end: 0x01F8AD },
    UcdRange { start: 0x01F8B0, end: 0x01F8BB },
    UcdRange { start: 0x01F8C0, end: 0x01F8C1 },
    UcdRange { start: 0x01F900, end: 0x01FA53 },
    UcdRange { start: 0x01FA60, end: 0x01FA6D },
    UcdRange { start: 0x01FA70, end: 0x01FA7C },
    UcdRange { start: 0x01FA80, end: 0x01FA89 },
    UcdRange { start: 0x01FA8F, end: 0x01FAC6 },
    UcdRange { start: 0x01FACE, end: 0x01FADC },
    UcdRange { start: 0x01FADF, end: 0x01FAE9 },
    UcdRange { start: 0x01FAF0, end: 0x01FAF8 },
    UcdRange { start: 0x01FB00, end: 0x01FB92 },
    UcdRange { start: 0x01FB94, end: 0x01FBF9 },
    UcdRange { start: 0x0E0001, end: 0x0E0001 },
    UcdRange { start: 0x0E0020, end: 0x0E007F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_COPTIC: [3]UcdRange = [
    UcdRange { start: 0x03E2, end: 0x03EF },
    UcdRange { start: 0x2C80, end: 0x2CF3 },
    UcdRange { start: 0x2CF9, end: 0x2CFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CUNEIFORM: [4]UcdRange = [
    UcdRange { start: 0x012000, end: 0x012399 },
    UcdRange { start: 0x012400, end: 0x01246E },
    UcdRange { start: 0x012470, end: 0x012474 },
    UcdRange { start: 0x012480, end: 0x012543 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CYPRIOT: [6]UcdRange = [
    UcdRange { start: 0x010800, end: 0x010805 },
    UcdRange { start: 0x010808, end: 0x010808 },
    UcdRange { start: 0x01080A, end: 0x010835 },
    UcdRange { start: 0x010837, end: 0x010838 },
    UcdRange { start: 0x01083C, end: 0x01083C },
    UcdRange { start: 0x01083F, end: 0x01083F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CYPRO_MINOAN: [1]UcdRange = [
    UcdRange { start: 0x012F90, end: 0x012FF2 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_CYRILLIC: [10]UcdRange = [
    UcdRange { start: 0x0400, end: 0x0484 },
    UcdRange { start: 0x0487, end: 0x052F },
    UcdRange { start: 0x1C80, end: 0x1C8A },
    UcdRange { start: 0x1D2B, end: 0x1D2B },
    UcdRange { start: 0x1D78, end: 0x1D78 },
    UcdRange { start: 0x2DE0, end: 0x2DFF },
    UcdRange { start: 0xA640, end: 0xA69F },
    UcdRange { start: 0xFE2E, end: 0xFE2F },
    UcdRange { start: 0x01E030, end: 0x01E06D },
    UcdRange { start: 0x01E08F, end: 0x01E08F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_DESERET: [1]UcdRange = [
    UcdRange { start: 0x010400, end: 0x01044F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_DEVANAGARI: [5]UcdRange = [
    UcdRange { start: 0x0900, end: 0x0950 },
    UcdRange { start: 0x0955, end: 0x0963 },
    UcdRange { start: 0x0966, end: 0x097F },
    UcdRange { start: 0xA8E0, end: 0xA8FF },
    UcdRange { start: 0x011B00, end: 0x011B09 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_DIVES_AKURU: [8]UcdRange = [
    UcdRange { start: 0x011900, end: 0x011906 },
    UcdRange { start: 0x011909, end: 0x011909 },
    UcdRange { start: 0x01190C, end: 0x011913 },
    UcdRange { start: 0x011915, end: 0x011916 },
    UcdRange { start: 0x011918, end: 0x011935 },
    UcdRange { start: 0x011937, end: 0x011938 },
    UcdRange { start: 0x01193B, end: 0x011946 },
    UcdRange { start: 0x011950, end: 0x011959 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_DOGRA: [1]UcdRange = [
    UcdRange { start: 0x011800, end: 0x01183B },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_DUPLOYAN: [5]UcdRange = [
    UcdRange { start: 0x01BC00, end: 0x01BC6A },
    UcdRange { start: 0x01BC70, end: 0x01BC7C },
    UcdRange { start: 0x01BC80, end: 0x01BC88 },
    UcdRange { start: 0x01BC90, end: 0x01BC99 },
    UcdRange { start: 0x01BC9C, end: 0x01BC9F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_EGYPTIAN_HIEROGLYPHS: [2]UcdRange = [
    UcdRange { start: 0x013000, end: 0x013455 },
    UcdRange { start: 0x013460, end: 0x0143FA },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ELBASAN: [1]UcdRange = [
    UcdRange { start: 0x010500, end: 0x010527 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ELYMAIC: [1]UcdRange = [
    UcdRange { start: 0x010FE0, end: 0x010FF6 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ETHIOPIC: [36]UcdRange = [
    UcdRange { start: 0x1200, end: 0x1248 },
    UcdRange { start: 0x124A, end: 0x124D },
    UcdRange { start: 0x1250, end: 0x1256 },
    UcdRange { start: 0x1258, end: 0x1258 },
    UcdRange { start: 0x125A, end: 0x125D },
    UcdRange { start: 0x1260, end: 0x1288 },
    UcdRange { start: 0x128A, end: 0x128D },
    UcdRange { start: 0x1290, end: 0x12B0 },
    UcdRange { start: 0x12B2, end: 0x12B5 },
    UcdRange { start: 0x12B8, end: 0x12BE },
    UcdRange { start: 0x12C0, end: 0x12C0 },
    UcdRange { start: 0x12C2, end: 0x12C5 },
    UcdRange { start: 0x12C8, end: 0x12D6 },
    UcdRange { start: 0x12D8, end: 0x1310 },
    UcdRange { start: 0x1312, end: 0x1315 },
    UcdRange { start: 0x1318, end: 0x135A },
    UcdRange { start: 0x135D, end: 0x137C },
    UcdRange { start: 0x1380, end: 0x1399 },
    UcdRange { start: 0x2D80, end: 0x2D96 },
    UcdRange { start: 0x2DA0, end: 0x2DA6 },
    UcdRange { start: 0x2DA8, end: 0x2DAE },
    UcdRange { start: 0x2DB0, end: 0x2DB6 },
    UcdRange { start: 0x2DB8, end: 0x2DBE },
    UcdRange { start: 0x2DC0, end: 0x2DC6 },
    UcdRange { start: 0x2DC8, end: 0x2DCE },
    UcdRange { start: 0x2DD0, end: 0x2DD6 },
    UcdRange { start: 0x2DD8, end: 0x2DDE },
    UcdRange { start: 0xAB01, end: 0xAB06 },
    UcdRange { start: 0xAB09, end: 0xAB0E },
    UcdRange { start: 0xAB11, end: 0xAB16 },
    UcdRange { start: 0xAB20, end: 0xAB26 },
    UcdRange { start: 0xAB28, end: 0xAB2E },
    UcdRange { start: 0x01E7E0, end: 0x01E7E6 },
    UcdRange { start: 0x01E7E8, end: 0x01E7EB },
    UcdRange { start: 0x01E7ED, end: 0x01E7EE },
    UcdRange { start: 0x01E7F0, end: 0x01E7FE },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GARAY: [3]UcdRange = [
    UcdRange { start: 0x010D40, end: 0x010D65 },
    UcdRange { start: 0x010D69, end: 0x010D85 },
    UcdRange { start: 0x010D8E, end: 0x010D8F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GEORGIAN: [10]UcdRange = [
    UcdRange { start: 0x10A0, end: 0x10C5 },
    UcdRange { start: 0x10C7, end: 0x10C7 },
    UcdRange { start: 0x10CD, end: 0x10CD },
    UcdRange { start: 0x10D0, end: 0x10FA },
    UcdRange { start: 0x10FC, end: 0x10FF },
    UcdRange { start: 0x1C90, end: 0x1CBA },
    UcdRange { start: 0x1CBD, end: 0x1CBF },
    UcdRange { start: 0x2D00, end: 0x2D25 },
    UcdRange { start: 0x2D27, end: 0x2D27 },
    UcdRange { start: 0x2D2D, end: 0x2D2D },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GLAGOLITIC: [6]UcdRange = [
    UcdRange { start: 0x2C00, end: 0x2C5F },
    UcdRange { start: 0x01E000, end: 0x01E006 },
    UcdRange { start: 0x01E008, end: 0x01E018 },
    UcdRange { start: 0x01E01B, end: 0x01E021 },
    UcdRange { start: 0x01E023, end: 0x01E024 },
    UcdRange { start: 0x01E026, end: 0x01E02A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GOTHIC: [1]UcdRange = [
    UcdRange { start: 0x010330, end: 0x01034A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GRANTHA: [15]UcdRange = [
    UcdRange { start: 0x011300, end: 0x011303 },
    UcdRange { start: 0x011305, end: 0x01130C },
    UcdRange { start: 0x01130F, end: 0x011310 },
    UcdRange { start: 0x011313, end: 0x011328 },
    UcdRange { start: 0x01132A, end: 0x011330 },
    UcdRange { start: 0x011332, end: 0x011333 },
    UcdRange { start: 0x011335, end: 0x011339 },
    UcdRange { start: 0x01133C, end: 0x011344 },
    UcdRange { start: 0x011347, end: 0x011348 },
    UcdRange { start: 0x01134B, end: 0x01134D },
    UcdRange { start: 0x011350, end: 0x011350 },
    UcdRange { start: 0x011357, end: 0x011357 },
    UcdRange { start: 0x01135D, end: 0x011363 },
    UcdRange { start: 0x011366, end: 0x01136C },
    UcdRange { start: 0x011370, end: 0x011374 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GREEK: [36]UcdRange = [
    UcdRange { start: 0x0370, end: 0x0373 },
    UcdRange { start: 0x0375, end: 0x0377 },
    UcdRange { start: 0x037A, end: 0x037D },
    UcdRange { start: 0x037F, end: 0x037F },
    UcdRange { start: 0x0384, end: 0x0384 },
    UcdRange { start: 0x0386, end: 0x0386 },
    UcdRange { start: 0x0388, end: 0x038A },
    UcdRange { start: 0x038C, end: 0x038C },
    UcdRange { start: 0x038E, end: 0x03A1 },
    UcdRange { start: 0x03A3, end: 0x03E1 },
    UcdRange { start: 0x03F0, end: 0x03FF },
    UcdRange { start: 0x1D26, end: 0x1D2A },
    UcdRange { start: 0x1D5D, end: 0x1D61 },
    UcdRange { start: 0x1D66, end: 0x1D6A },
    UcdRange { start: 0x1DBF, end: 0x1DBF },
    UcdRange { start: 0x1F00, end: 0x1F15 },
    UcdRange { start: 0x1F18, end: 0x1F1D },
    UcdRange { start: 0x1F20, end: 0x1F45 },
    UcdRange { start: 0x1F48, end: 0x1F4D },
    UcdRange { start: 0x1F50, end: 0x1F57 },
    UcdRange { start: 0x1F59, end: 0x1F59 },
    UcdRange { start: 0x1F5B, end: 0x1F5B },
    UcdRange { start: 0x1F5D, end: 0x1F5D },
    UcdRange { start: 0x1F5F, end: 0x1F7D },
    UcdRange { start: 0x1F80, end: 0x1FB4 },
    UcdRange { start: 0x1FB6, end: 0x1FC4 },
    UcdRange { start: 0x1FC6, end: 0x1FD3 },
    UcdRange { start: 0x1FD6, end: 0x1FDB },
    UcdRange { start: 0x1FDD, end: 0x1FEF },
    UcdRange { start: 0x1FF2, end: 0x1FF4 },
    UcdRange { start: 0x1FF6, end: 0x1FFE },
    UcdRange { start: 0x2126, end: 0x2126 },
    UcdRange { start: 0xAB65, end: 0xAB65 },
    UcdRange { start: 0x010140, end: 0x01018E },
    UcdRange { start: 0x0101A0, end: 0x0101A0 },
    UcdRange { start: 0x01D200, end: 0x01D245 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GUJARATI: [14]UcdRange = [
    UcdRange { start: 0x0A81, end: 0x0A83 },
    UcdRange { start: 0x0A85, end: 0x0A8D },
    UcdRange { start: 0x0A8F, end: 0x0A91 },
    UcdRange { start: 0x0A93, end: 0x0AA8 },
    UcdRange { start: 0x0AAA, end: 0x0AB0 },
    UcdRange { start: 0x0AB2, end: 0x0AB3 },
    UcdRange { start: 0x0AB5, end: 0x0AB9 },
    UcdRange { start: 0x0ABC, end: 0x0AC5 },
    UcdRange { start: 0x0AC7, end: 0x0AC9 },
    UcdRange { start: 0x0ACB, end: 0x0ACD },
    UcdRange { start: 0x0AD0, end: 0x0AD0 },
    UcdRange { start: 0x0AE0, end: 0x0AE3 },
    UcdRange { start: 0x0AE6, end: 0x0AF1 },
    UcdRange { start: 0x0AF9, end: 0x0AFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GUNJALA_GONDI: [6]UcdRange = [
    UcdRange { start: 0x011D60, end: 0x011D65 },
    UcdRange { start: 0x011D67, end: 0x011D68 },
    UcdRange { start: 0x011D6A, end: 0x011D8E },
    UcdRange { start: 0x011D90, end: 0x011D91 },
    UcdRange { start: 0x011D93, end: 0x011D98 },
    UcdRange { start: 0x011DA0, end: 0x011DA9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GURMUKHI: [16]UcdRange = [
    UcdRange { start: 0x0A01, end: 0x0A03 },
    UcdRange { start: 0x0A05, end: 0x0A0A },
    UcdRange { start: 0x0A0F, end: 0x0A10 },
    UcdRange { start: 0x0A13, end: 0x0A28 },
    UcdRange { start: 0x0A2A, end: 0x0A30 },
    UcdRange { start: 0x0A32, end: 0x0A33 },
    UcdRange { start: 0x0A35, end: 0x0A36 },
    UcdRange { start: 0x0A38, end: 0x0A39 },
    UcdRange { start: 0x0A3C, end: 0x0A3C },
    UcdRange { start: 0x0A3E, end: 0x0A42 },
    UcdRange { start: 0x0A47, end: 0x0A48 },
    UcdRange { start: 0x0A4B, end: 0x0A4D },
    UcdRange { start: 0x0A51, end: 0x0A51 },
    UcdRange { start: 0x0A59, end: 0x0A5C },
    UcdRange { start: 0x0A5E, end: 0x0A5E },
    UcdRange { start: 0x0A66, end: 0x0A76 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_GURUNG_KHEMA: [1]UcdRange = [
    UcdRange { start: 0x016100, end: 0x016139 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HAN: [22]UcdRange = [
    UcdRange { start: 0x2E80, end: 0x2E99 },
    UcdRange { start: 0x2E9B, end: 0x2EF3 },
    UcdRange { start: 0x2F00, end: 0x2FD5 },
    UcdRange { start: 0x3005, end: 0x3005 },
    UcdRange { start: 0x3007, end: 0x3007 },
    UcdRange { start: 0x3021, end: 0x3029 },
    UcdRange { start: 0x3038, end: 0x303B },
    UcdRange { start: 0x3400, end: 0x4DBF },
    UcdRange { start: 0x4E00, end: 0x9FFF },
    UcdRange { start: 0xF900, end: 0xFA6D },
    UcdRange { start: 0xFA70, end: 0xFAD9 },
    UcdRange { start: 0x016FE2, end: 0x016FE3 },
    UcdRange { start: 0x016FF0, end: 0x016FF1 },
    UcdRange { start: 0x020000, end: 0x02A6DF },
    UcdRange { start: 0x02A700, end: 0x02B739 },
    UcdRange { start: 0x02B740, end: 0x02B81D },
    UcdRange { start: 0x02B820, end: 0x02CEA1 },
    UcdRange { start: 0x02CEB0, end: 0x02EBE0 },
    UcdRange { start: 0x02EBF0, end: 0x02EE5D },
    UcdRange { start: 0x02F800, end: 0x02FA1D },
    UcdRange { start: 0x030000, end: 0x03134A },
    UcdRange { start: 0x031350, end: 0x0323AF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HANGUL: [14]UcdRange = [
    UcdRange { start: 0x1100, end: 0x11FF },
    UcdRange { start: 0x302E, end: 0x302F },
    UcdRange { start: 0x3131, end: 0x318E },
    UcdRange { start: 0x3200, end: 0x321E },
    UcdRange { start: 0x3260, end: 0x327E },
    UcdRange { start: 0xA960, end: 0xA97C },
    UcdRange { start: 0xAC00, end: 0xD7A3 },
    UcdRange { start: 0xD7B0, end: 0xD7C6 },
    UcdRange { start: 0xD7CB, end: 0xD7FB },
    UcdRange { start: 0xFFA0, end: 0xFFBE },
    UcdRange { start: 0xFFC2, end: 0xFFC7 },
    UcdRange { start: 0xFFCA, end: 0xFFCF },
    UcdRange { start: 0xFFD2, end: 0xFFD7 },
    UcdRange { start: 0xFFDA, end: 0xFFDC },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HANIFI_ROHINGYA: [2]UcdRange = [
    UcdRange { start: 0x010D00, end: 0x010D27 },
    UcdRange { start: 0x010D30, end: 0x010D39 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HANUNOO: [1]UcdRange = [
    UcdRange { start: 0x1720, end: 0x1734 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HATRAN: [3]UcdRange = [
    UcdRange { start: 0x0108E0, end: 0x0108F2 },
    UcdRange { start: 0x0108F4, end: 0x0108F5 },
    UcdRange { start: 0x0108FB, end: 0x0108FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HEBREW: [9]UcdRange = [
    UcdRange { start: 0x0591, end: 0x05C7 },
    UcdRange { start: 0x05D0, end: 0x05EA },
    UcdRange { start: 0x05EF, end: 0x05F4 },
    UcdRange { start: 0xFB1D, end: 0xFB36 },
    UcdRange { start: 0xFB38, end: 0xFB3C },
    UcdRange { start: 0xFB3E, end: 0xFB3E },
    UcdRange { start: 0xFB40, end: 0xFB41 },
    UcdRange { start: 0xFB43, end: 0xFB44 },
    UcdRange { start: 0xFB46, end: 0xFB4F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_HIRAGANA: [6]UcdRange = [
    UcdRange { start: 0x3041, end: 0x3096 },
    UcdRange { start: 0x309D, end: 0x309F },
    UcdRange { start: 0x01B001, end: 0x01B11F },
    UcdRange { start: 0x01B132, end: 0x01B132 },
    UcdRange { start: 0x01B150, end: 0x01B152 },
    UcdRange { start: 0x01F200, end: 0x01F200 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_IMPERIAL_ARAMAIC: [2]UcdRange = [
    UcdRange { start: 0x010840, end: 0x010855 },
    UcdRange { start: 0x010857, end: 0x01085F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_INHERITED: [29]UcdRange = [
    UcdRange { start: 0x0300, end: 0x036F },
    UcdRange { start: 0x0485, end: 0x0486 },
    UcdRange { start: 0x064B, end: 0x0655 },
    UcdRange { start: 0x0670, end: 0x0670 },
    UcdRange { start: 0x0951, end: 0x0954 },
    UcdRange { start: 0x1AB0, end: 0x1ACE },
    UcdRange { start: 0x1CD0, end: 0x1CD2 },
    UcdRange { start: 0x1CD4, end: 0x1CE0 },
    UcdRange { start: 0x1CE2, end: 0x1CE8 },
    UcdRange { start: 0x1CED, end: 0x1CED },
    UcdRange { start: 0x1CF4, end: 0x1CF4 },
    UcdRange { start: 0x1CF8, end: 0x1CF9 },
    UcdRange { start: 0x1DC0, end: 0x1DFF },
    UcdRange { start: 0x200C, end: 0x200D },
    UcdRange { start: 0x20D0, end: 0x20F0 },
    UcdRange { start: 0x302A, end: 0x302D },
    UcdRange { start: 0x3099, end: 0x309A },
    UcdRange { start: 0xFE00, end: 0xFE0F },
    UcdRange { start: 0xFE20, end: 0xFE2D },
    UcdRange { start: 0x0101FD, end: 0x0101FD },
    UcdRange { start: 0x0102E0, end: 0x0102E0 },
    UcdRange { start: 0x01133B, end: 0x01133B },
    UcdRange { start: 0x01CF00, end: 0x01CF2D },
    UcdRange { start: 0x01CF30, end: 0x01CF46 },
    UcdRange { start: 0x01D167, end: 0x01D169 },
    UcdRange { start: 0x01D17B, end: 0x01D182 },
    UcdRange { start: 0x01D185, end: 0x01D18B },
    UcdRange { start: 0x01D1AA, end: 0x01D1AD },
    UcdRange { start: 0x0E0100, end: 0x0E01EF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_INSCRIPTIONAL_PAHLAVI: [2]UcdRange = [
    UcdRange { start: 0x010B60, end: 0x010B72 },
    UcdRange { start: 0x010B78, end: 0x010B7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_INSCRIPTIONAL_PARTHIAN: [2]UcdRange = [
    UcdRange { start: 0x010B40, end: 0x010B55 },
    UcdRange { start: 0x010B58, end: 0x010B5F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_JAVANESE: [3]UcdRange = [
    UcdRange { start: 0xA980, end: 0xA9CD },
    UcdRange { start: 0xA9D0, end: 0xA9D9 },
    UcdRange { start: 0xA9DE, end: 0xA9DF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KAITHI: [2]UcdRange = [
    UcdRange { start: 0x011080, end: 0x0110C2 },
    UcdRange { start: 0x0110CD, end: 0x0110CD },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KANNADA: [13]UcdRange = [
    UcdRange { start: 0x0C80, end: 0x0C8C },
    UcdRange { start: 0x0C8E, end: 0x0C90 },
    UcdRange { start: 0x0C92, end: 0x0CA8 },
    UcdRange { start: 0x0CAA, end: 0x0CB3 },
    UcdRange { start: 0x0CB5, end: 0x0CB9 },
    UcdRange { start: 0x0CBC, end: 0x0CC4 },
    UcdRange { start: 0x0CC6, end: 0x0CC8 },
    UcdRange { start: 0x0CCA, end: 0x0CCD },
    UcdRange { start: 0x0CD5, end: 0x0CD6 },
    UcdRange { start: 0x0CDD, end: 0x0CDE },
    UcdRange { start: 0x0CE0, end: 0x0CE3 },
    UcdRange { start: 0x0CE6, end: 0x0CEF },
    UcdRange { start: 0x0CF1, end: 0x0CF3 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KATAKANA: [14]UcdRange = [
    UcdRange { start: 0x30A1, end: 0x30FA },
    UcdRange { start: 0x30FD, end: 0x30FF },
    UcdRange { start: 0x31F0, end: 0x31FF },
    UcdRange { start: 0x32D0, end: 0x32FE },
    UcdRange { start: 0x3300, end: 0x3357 },
    UcdRange { start: 0xFF66, end: 0xFF6F },
    UcdRange { start: 0xFF71, end: 0xFF9D },
    UcdRange { start: 0x01AFF0, end: 0x01AFF3 },
    UcdRange { start: 0x01AFF5, end: 0x01AFFB },
    UcdRange { start: 0x01AFFD, end: 0x01AFFE },
    UcdRange { start: 0x01B000, end: 0x01B000 },
    UcdRange { start: 0x01B120, end: 0x01B122 },
    UcdRange { start: 0x01B155, end: 0x01B155 },
    UcdRange { start: 0x01B164, end: 0x01B167 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KAWI: [3]UcdRange = [
    UcdRange { start: 0x011F00, end: 0x011F10 },
    UcdRange { start: 0x011F12, end: 0x011F3A },
    UcdRange { start: 0x011F3E, end: 0x011F5A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KAYAH_LI: [2]UcdRange = [
    UcdRange { start: 0xA900, end: 0xA92D },
    UcdRange { start: 0xA92F, end: 0xA92F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KHAROSHTHI: [8]UcdRange = [
    UcdRange { start: 0x010A00, end: 0x010A03 },
    UcdRange { start: 0x010A05, end: 0x010A06 },
    UcdRange { start: 0x010A0C, end: 0x010A13 },
    UcdRange { start: 0x010A15, end: 0x010A17 },
    UcdRange { start: 0x010A19, end: 0x010A35 },
    UcdRange { start: 0x010A38, end: 0x010A3A },
    UcdRange { start: 0x010A3F, end: 0x010A48 },
    UcdRange { start: 0x010A50, end: 0x010A58 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KHITAN_SMALL_SCRIPT: [3]UcdRange = [
    UcdRange { start: 0x016FE4, end: 0x016FE4 },
    UcdRange { start: 0x018B00, end: 0x018CD5 },
    UcdRange { start: 0x018CFF, end: 0x018CFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KHMER: [4]UcdRange = [
    UcdRange { start: 0x1780, end: 0x17DD },
    UcdRange { start: 0x17E0, end: 0x17E9 },
    UcdRange { start: 0x17F0, end: 0x17F9 },
    UcdRange { start: 0x19E0, end: 0x19FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KHOJKI: [2]UcdRange = [
    UcdRange { start: 0x011200, end: 0x011211 },
    UcdRange { start: 0x011213, end: 0x011241 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KHUDAWADI: [2]UcdRange = [
    UcdRange { start: 0x0112B0, end: 0x0112EA },
    UcdRange { start: 0x0112F0, end: 0x0112F9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_KIRAT_RAI: [1]UcdRange = [
    UcdRange { start: 0x016D40, end: 0x016D79 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LAO: [11]UcdRange = [
    UcdRange { start: 0x0E81, end: 0x0E82 },
    UcdRange { start: 0x0E84, end: 0x0E84 },
    UcdRange { start: 0x0E86, end: 0x0E8A },
    UcdRange { start: 0x0E8C, end: 0x0EA3 },
    UcdRange { start: 0x0EA5, end: 0x0EA5 },
    UcdRange { start: 0x0EA7, end: 0x0EBD },
    UcdRange { start: 0x0EC0, end: 0x0EC4 },
    UcdRange { start: 0x0EC6, end: 0x0EC6 },
    UcdRange { start: 0x0EC8, end: 0x0ECE },
    UcdRange { start: 0x0ED0, end: 0x0ED9 },
    UcdRange { start: 0x0EDC, end: 0x0EDF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LATIN: [39]UcdRange = [
    UcdRange { start: 0x0041, end: 0x005A },
    UcdRange { start: 0x0061, end: 0x007A },
    UcdRange { start: 0x00AA, end: 0x00AA },
    UcdRange { start: 0x00BA, end: 0x00BA },
    UcdRange { start: 0x00C0, end: 0x00D6 },
    UcdRange { start: 0x00D8, end: 0x00F6 },
    UcdRange { start: 0x00F8, end: 0x02B8 },
    UcdRange { start: 0x02E0, end: 0x02E4 },
    UcdRange { start: 0x1D00, end: 0x1D25 },
    UcdRange { start: 0x1D2C, end: 0x1D5C },
    UcdRange { start: 0x1D62, end: 0x1D65 },
    UcdRange { start: 0x1D6B, end: 0x1D77 },
    UcdRange { start: 0x1D79, end: 0x1DBE },
    UcdRange { start: 0x1E00, end: 0x1EFF },
    UcdRange { start: 0x2071, end: 0x2071 },
    UcdRange { start: 0x207F, end: 0x207F },
    UcdRange { start: 0x2090, end: 0x209C },
    UcdRange { start: 0x212A, end: 0x212B },
    UcdRange { start: 0x2132, end: 0x2132 },
    UcdRange { start: 0x214E, end: 0x214E },
    UcdRange { start: 0x2160, end: 0x2188 },
    UcdRange { start: 0x2C60, end: 0x2C7F },
    UcdRange { start: 0xA722, end: 0xA787 },
    UcdRange { start: 0xA78B, end: 0xA7CD },
    UcdRange { start: 0xA7D0, end: 0xA7D1 },
    UcdRange { start: 0xA7D3, end: 0xA7D3 },
    UcdRange { start: 0xA7D5, end: 0xA7DC },
    UcdRange { start: 0xA7F2, end: 0xA7FF },
    UcdRange { start: 0xAB30, end: 0xAB5A },
    UcdRange { start: 0xAB5C, end: 0xAB64 },
    UcdRange { start: 0xAB66, end: 0xAB69 },
    UcdRange { start: 0xFB00, end: 0xFB06 },
    UcdRange { start: 0xFF21, end: 0xFF3A },
    UcdRange { start: 0xFF41, end: 0xFF5A },
    UcdRange { start: 0x010780, end: 0x010785 },
    UcdRange { start: 0x010787, end: 0x0107B0 },
    UcdRange { start: 0x0107B2, end: 0x0107BA },
    UcdRange { start: 0x01DF00, end: 0x01DF1E },
    UcdRange { start: 0x01DF25, end: 0x01DF2A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LEPCHA: [3]UcdRange = [
    UcdRange { start: 0x1C00, end: 0x1C37 },
    UcdRange { start: 0x1C3B, end: 0x1C49 },
    UcdRange { start: 0x1C4D, end: 0x1C4F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LIMBU: [5]UcdRange = [
    UcdRange { start: 0x1900, end: 0x191E },
    UcdRange { start: 0x1920, end: 0x192B },
    UcdRange { start: 0x1930, end: 0x193B },
    UcdRange { start: 0x1940, end: 0x1940 },
    UcdRange { start: 0x1944, end: 0x194F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LINEAR_A: [3]UcdRange = [
    UcdRange { start: 0x010600, end: 0x010736 },
    UcdRange { start: 0x010740, end: 0x010755 },
    UcdRange { start: 0x010760, end: 0x010767 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LINEAR_B: [7]UcdRange = [
    UcdRange { start: 0x010000, end: 0x01000B },
    UcdRange { start: 0x01000D, end: 0x010026 },
    UcdRange { start: 0x010028, end: 0x01003A },
    UcdRange { start: 0x01003C, end: 0x01003D },
    UcdRange { start: 0x01003F, end: 0x01004D },
    UcdRange { start: 0x010050, end: 0x01005D },
    UcdRange { start: 0x010080, end: 0x0100FA },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LISU: [2]UcdRange = [
    UcdRange { start: 0xA4D0, end: 0xA4FF },
    UcdRange { start: 0x011FB0, end: 0x011FB0 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LYCIAN: [1]UcdRange = [
    UcdRange { start: 0x010280, end: 0x01029C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_LYDIAN: [2]UcdRange = [
    UcdRange { start: 0x010920, end: 0x010939 },
    UcdRange { start: 0x01093F, end: 0x01093F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MAHAJANI: [1]UcdRange = [
    UcdRange { start: 0x011150, end: 0x011176 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MAKASAR: [1]UcdRange = [
    UcdRange { start: 0x011EE0, end: 0x011EF8 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MALAYALAM: [7]UcdRange = [
    UcdRange { start: 0x0D00, end: 0x0D0C },
    UcdRange { start: 0x0D0E, end: 0x0D10 },
    UcdRange { start: 0x0D12, end: 0x0D44 },
    UcdRange { start: 0x0D46, end: 0x0D48 },
    UcdRange { start: 0x0D4A, end: 0x0D4F },
    UcdRange { start: 0x0D54, end: 0x0D63 },
    UcdRange { start: 0x0D66, end: 0x0D7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MANDAIC: [2]UcdRange = [
    UcdRange { start: 0x0840, end: 0x085B },
    UcdRange { start: 0x085E, end: 0x085E },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MANICHAEAN: [2]UcdRange = [
    UcdRange { start: 0x010AC0, end: 0x010AE6 },
    UcdRange { start: 0x010AEB, end: 0x010AF6 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MARCHEN: [3]UcdRange = [
    UcdRange { start: 0x011C70, end: 0x011C8F },
    UcdRange { start: 0x011C92, end: 0x011CA7 },
    UcdRange { start: 0x011CA9, end: 0x011CB6 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MASARAM_GONDI: [7]UcdRange = [
    UcdRange { start: 0x011D00, end: 0x011D06 },
    UcdRange { start: 0x011D08, end: 0x011D09 },
    UcdRange { start: 0x011D0B, end: 0x011D36 },
    UcdRange { start: 0x011D3A, end: 0x011D3A },
    UcdRange { start: 0x011D3C, end: 0x011D3D },
    UcdRange { start: 0x011D3F, end: 0x011D47 },
    UcdRange { start: 0x011D50, end: 0x011D59 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MEDEFAIDRIN: [1]UcdRange = [
    UcdRange { start: 0x016E40, end: 0x016E9A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MEETEI_MAYEK: [3]UcdRange = [
    UcdRange { start: 0xAAE0, end: 0xAAF6 },
    UcdRange { start: 0xABC0, end: 0xABED },
    UcdRange { start: 0xABF0, end: 0xABF9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MENDE_KIKAKUI: [2]UcdRange = [
    UcdRange { start: 0x01E800, end: 0x01E8C4 },
    UcdRange { start: 0x01E8C7, end: 0x01E8D6 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MEROITIC_CURSIVE: [3]UcdRange = [
    UcdRange { start: 0x0109A0, end: 0x0109B7 },
    UcdRange { start: 0x0109BC, end: 0x0109CF },
    UcdRange { start: 0x0109D2, end: 0x0109FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MEROITIC_HIEROGLYPHS: [1]UcdRange = [
    UcdRange { start: 0x010980, end: 0x01099F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MIAO: [3]UcdRange = [
    UcdRange { start: 0x016F00, end: 0x016F4A },
    UcdRange { start: 0x016F4F, end: 0x016F87 },
    UcdRange { start: 0x016F8F, end: 0x016F9F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MODI: [2]UcdRange = [
    UcdRange { start: 0x011600, end: 0x011644 },
    UcdRange { start: 0x011650, end: 0x011659 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MONGOLIAN: [6]UcdRange = [
    UcdRange { start: 0x1800, end: 0x1801 },
    UcdRange { start: 0x1804, end: 0x1804 },
    UcdRange { start: 0x1806, end: 0x1819 },
    UcdRange { start: 0x1820, end: 0x1878 },
    UcdRange { start: 0x1880, end: 0x18AA },
    UcdRange { start: 0x011660, end: 0x01166C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MRO: [3]UcdRange = [
    UcdRange { start: 0x016A40, end: 0x016A5E },
    UcdRange { start: 0x016A60, end: 0x016A69 },
    UcdRange { start: 0x016A6E, end: 0x016A6F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MULTANI: [5]UcdRange = [
    UcdRange { start: 0x011280, end: 0x011286 },
    UcdRange { start: 0x011288, end: 0x011288 },
    UcdRange { start: 0x01128A, end: 0x01128D },
    UcdRange { start: 0x01128F, end: 0x01129D },
    UcdRange { start: 0x01129F, end: 0x0112A9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_MYANMAR: [4]UcdRange = [
    UcdRange { start: 0x1000, end: 0x109F },
    UcdRange { start: 0xA9E0, end: 0xA9FE },
    UcdRange { start: 0xAA60, end: 0xAA7F },
    UcdRange { start: 0x0116D0, end: 0x0116E3 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NABATAEAN: [2]UcdRange = [
    UcdRange { start: 0x010880, end: 0x01089E },
    UcdRange { start: 0x0108A7, end: 0x0108AF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NAG_MUNDARI: [1]UcdRange = [
    UcdRange { start: 0x01E4D0, end: 0x01E4F9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NANDINAGARI: [3]UcdRange = [
    UcdRange { start: 0x0119A0, end: 0x0119A7 },
    UcdRange { start: 0x0119AA, end: 0x0119D7 },
    UcdRange { start: 0x0119DA, end: 0x0119E4 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NEW_TAI_LUE: [4]UcdRange = [
    UcdRange { start: 0x1980, end: 0x19AB },
    UcdRange { start: 0x19B0, end: 0x19C9 },
    UcdRange { start: 0x19D0, end: 0x19DA },
    UcdRange { start: 0x19DE, end: 0x19DF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NEWA: [2]UcdRange = [
    UcdRange { start: 0x011400, end: 0x01145B },
    UcdRange { start: 0x01145D, end: 0x011461 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NKO: [2]UcdRange = [
    UcdRange { start: 0x07C0, end: 0x07FA },
    UcdRange { start: 0x07FD, end: 0x07FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NUSHU: [2]UcdRange = [
    UcdRange { start: 0x016FE1, end: 0x016FE1 },
    UcdRange { start: 0x01B170, end: 0x01B2FB },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_NYIAKENG_PUACHUE_HMONG: [4]UcdRange = [
    UcdRange { start: 0x01E100, end: 0x01E12C },
    UcdRange { start: 0x01E130, end: 0x01E13D },
    UcdRange { start: 0x01E140, end: 0x01E149 },
    UcdRange { start: 0x01E14E, end: 0x01E14F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OGHAM: [1]UcdRange = [
    UcdRange { start: 0x1680, end: 0x169C },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OL_CHIKI: [1]UcdRange = [
    UcdRange { start: 0x1C50, end: 0x1C7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OL_ONAL: [2]UcdRange = [
    UcdRange { start: 0x01E5D0, end: 0x01E5FA },
    UcdRange { start: 0x01E5FF, end: 0x01E5FF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_HUNGARIAN: [3]UcdRange = [
    UcdRange { start: 0x010C80, end: 0x010CB2 },
    UcdRange { start: 0x010CC0, end: 0x010CF2 },
    UcdRange { start: 0x010CFA, end: 0x010CFF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_ITALIC: [2]UcdRange = [
    UcdRange { start: 0x010300, end: 0x010323 },
    UcdRange { start: 0x01032D, end: 0x01032F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_NORTH_ARABIAN: [1]UcdRange = [
    UcdRange { start: 0x010A80, end: 0x010A9F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_PERMIC: [1]UcdRange = [
    UcdRange { start: 0x010350, end: 0x01037A },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_PERSIAN: [2]UcdRange = [
    UcdRange { start: 0x0103A0, end: 0x0103C3 },
    UcdRange { start: 0x0103C8, end: 0x0103D5 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_SOGDIAN: [1]UcdRange = [
    UcdRange { start: 0x010F00, end: 0x010F27 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_SOUTH_ARABIAN: [1]UcdRange = [
    UcdRange { start: 0x010A60, end: 0x010A7F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_TURKIC: [1]UcdRange = [
    UcdRange { start: 0x010C00, end: 0x010C48 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OLD_UYGHUR: [1]UcdRange = [
    UcdRange { start: 0x010F70, end: 0x010F89 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_ORIYA: [14]UcdRange = [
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
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OSAGE: [2]UcdRange = [
    UcdRange { start: 0x0104B0, end: 0x0104D3 },
    UcdRange { start: 0x0104D8, end: 0x0104FB },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_OSMANYA: [2]UcdRange = [
    UcdRange { start: 0x010480, end: 0x01049D },
    UcdRange { start: 0x0104A0, end: 0x0104A9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_PAHAWH_HMONG: [5]UcdRange = [
    UcdRange { start: 0x016B00, end: 0x016B45 },
    UcdRange { start: 0x016B50, end: 0x016B59 },
    UcdRange { start: 0x016B5B, end: 0x016B61 },
    UcdRange { start: 0x016B63, end: 0x016B77 },
    UcdRange { start: 0x016B7D, end: 0x016B8F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_PALMYRENE: [1]UcdRange = [
    UcdRange { start: 0x010860, end: 0x01087F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_PAU_CIN_HAU: [1]UcdRange = [
    UcdRange { start: 0x011AC0, end: 0x011AF8 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_PHAGS_PA: [1]UcdRange = [
    UcdRange { start: 0xA840, end: 0xA877 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_PHOENICIAN: [2]UcdRange = [
    UcdRange { start: 0x010900, end: 0x01091B },
    UcdRange { start: 0x01091F, end: 0x01091F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_PSALTER_PAHLAVI: [3]UcdRange = [
    UcdRange { start: 0x010B80, end: 0x010B91 },
    UcdRange { start: 0x010B99, end: 0x010B9C },
    UcdRange { start: 0x010BA9, end: 0x010BAF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_REJANG: [2]UcdRange = [
    UcdRange { start: 0xA930, end: 0xA953 },
    UcdRange { start: 0xA95F, end: 0xA95F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_RUNIC: [2]UcdRange = [
    UcdRange { start: 0x16A0, end: 0x16EA },
    UcdRange { start: 0x16EE, end: 0x16F8 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SAMARITAN: [2]UcdRange = [
    UcdRange { start: 0x0800, end: 0x082D },
    UcdRange { start: 0x0830, end: 0x083E },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SAURASHTRA: [2]UcdRange = [
    UcdRange { start: 0xA880, end: 0xA8C5 },
    UcdRange { start: 0xA8CE, end: 0xA8D9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SHARADA: [1]UcdRange = [
    UcdRange { start: 0x011180, end: 0x0111DF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SHAVIAN: [1]UcdRange = [
    UcdRange { start: 0x010450, end: 0x01047F },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SIDDHAM: [2]UcdRange = [
    UcdRange { start: 0x011580, end: 0x0115B5 },
    UcdRange { start: 0x0115B8, end: 0x0115DD },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SIGNWRITING: [3]UcdRange = [
    UcdRange { start: 0x01D800, end: 0x01DA8B },
    UcdRange { start: 0x01DA9B, end: 0x01DA9F },
    UcdRange { start: 0x01DAA1, end: 0x01DAAF },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SINHALA: [13]UcdRange = [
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
    UcdRange { start: 0x0111E1, end: 0x0111F4 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SOGDIAN: [1]UcdRange = [
    UcdRange { start: 0x010F30, end: 0x010F59 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SORA_SOMPENG: [2]UcdRange = [
    UcdRange { start: 0x0110D0, end: 0x0110E8 },
    UcdRange { start: 0x0110F0, end: 0x0110F9 },
];

@cfg(FEATURE_UNICODE_SCRIPT)
pub const SC_SOYOMBO: [1]UcdRange = [
    UcdRange { start: 0x011A50, end: 0x011AA2 },
];

