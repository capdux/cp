// Source: npm/uc.micro@3.0.0 (https://github.com/markdown-it/uc.micro, MIT) | Upstream LOC: 8 -> CP LOC: 337 (4212.5%)

const std = @import("std");

/// Inclusive Unicode codepoint range `[start, end]`.
pub struct CodepointRange {
    pub start: u21,
    pub end: u21,
}

/// Unicode general category classification supported by `uc.micro@3.0.0`.
pub enum Category: u8 {
    Cc,
    Cf,
    P,
    S,
    Z,
    Other,
}

/// Unicode General Category `Cc` (Control characters, 65 codepoints).
pub const CC_RANGES: [2]CodepointRange = [
    CodepointRange { start: 0x0000, end: 0x001F }, CodepointRange { start: 0x007F, end: 0x009F },
];

/// Unicode General Category `Cf` (Format characters, 170 codepoints).
pub const CF_RANGES: [21]CodepointRange = [
    CodepointRange { start: 0x00AD, end: 0x00AD }, CodepointRange { start: 0x0600, end: 0x0605 }, CodepointRange { start: 0x061C, end: 0x061C }, CodepointRange { start: 0x06DD, end: 0x06DD },
    CodepointRange { start: 0x070F, end: 0x070F }, CodepointRange { start: 0x0890, end: 0x0891 }, CodepointRange { start: 0x08E2, end: 0x08E2 }, CodepointRange { start: 0x180E, end: 0x180E },
    CodepointRange { start: 0x200B, end: 0x200F }, CodepointRange { start: 0x202A, end: 0x202E }, CodepointRange { start: 0x2060, end: 0x2064 }, CodepointRange { start: 0x2066, end: 0x206F },
    CodepointRange { start: 0xFEFF, end: 0xFEFF }, CodepointRange { start: 0xFFF9, end: 0xFFFB }, CodepointRange { start: 0x110BD, end: 0x110BD }, CodepointRange { start: 0x110CD, end: 0x110CD },
    CodepointRange { start: 0x13430, end: 0x1343F }, CodepointRange { start: 0x1BCA0, end: 0x1BCA3 }, CodepointRange { start: 0x1D173, end: 0x1D17A }, CodepointRange { start: 0xE0001, end: 0xE0001 },
    CodepointRange { start: 0xE0020, end: 0xE007F },
];

/// Unicode General Category `Z` (Separator characters, 19 codepoints).
pub const Z_RANGES: [8]CodepointRange = [
    CodepointRange { start: 0x0020, end: 0x0020 }, CodepointRange { start: 0x00A0, end: 0x00A0 }, CodepointRange { start: 0x1680, end: 0x1680 }, CodepointRange { start: 0x2000, end: 0x200A },
    CodepointRange { start: 0x2028, end: 0x2029 }, CodepointRange { start: 0x202F, end: 0x202F }, CodepointRange { start: 0x205F, end: 0x205F }, CodepointRange { start: 0x3000, end: 0x3000 },
];

/// Unicode General Category `P` (Punctuation characters, 856 codepoints).
pub const P_RANGES: [199]CodepointRange = [
    CodepointRange { start: 0x0021, end: 0x0023 }, CodepointRange { start: 0x0025, end: 0x002A }, CodepointRange { start: 0x002C, end: 0x002F }, CodepointRange { start: 0x003A, end: 0x003B },
    CodepointRange { start: 0x003F, end: 0x0040 }, CodepointRange { start: 0x005B, end: 0x005D }, CodepointRange { start: 0x005F, end: 0x005F }, CodepointRange { start: 0x007B, end: 0x007B },
    CodepointRange { start: 0x007D, end: 0x007D }, CodepointRange { start: 0x00A1, end: 0x00A1 }, CodepointRange { start: 0x00A7, end: 0x00A7 }, CodepointRange { start: 0x00AB, end: 0x00AB },
    CodepointRange { start: 0x00B6, end: 0x00B7 }, CodepointRange { start: 0x00BB, end: 0x00BB }, CodepointRange { start: 0x00BF, end: 0x00BF }, CodepointRange { start: 0x037E, end: 0x037E },
    CodepointRange { start: 0x0387, end: 0x0387 }, CodepointRange { start: 0x055A, end: 0x055F }, CodepointRange { start: 0x0589, end: 0x058A }, CodepointRange { start: 0x05BE, end: 0x05BE },
    CodepointRange { start: 0x05C0, end: 0x05C0 }, CodepointRange { start: 0x05C3, end: 0x05C3 }, CodepointRange { start: 0x05C6, end: 0x05C6 }, CodepointRange { start: 0x05F3, end: 0x05F4 },
    CodepointRange { start: 0x0609, end: 0x060A }, CodepointRange { start: 0x060C, end: 0x060D }, CodepointRange { start: 0x061B, end: 0x061B }, CodepointRange { start: 0x061D, end: 0x061F },
    CodepointRange { start: 0x066A, end: 0x066D }, CodepointRange { start: 0x06D4, end: 0x06D4 }, CodepointRange { start: 0x0700, end: 0x070D }, CodepointRange { start: 0x07F7, end: 0x07F9 },
    CodepointRange { start: 0x0830, end: 0x083E }, CodepointRange { start: 0x085E, end: 0x085E }, CodepointRange { start: 0x0964, end: 0x0965 }, CodepointRange { start: 0x0970, end: 0x0970 },
    CodepointRange { start: 0x09FD, end: 0x09FD }, CodepointRange { start: 0x0A76, end: 0x0A76 }, CodepointRange { start: 0x0AF0, end: 0x0AF0 }, CodepointRange { start: 0x0C77, end: 0x0C77 },
    CodepointRange { start: 0x0C84, end: 0x0C84 }, CodepointRange { start: 0x0DF4, end: 0x0DF4 }, CodepointRange { start: 0x0E4F, end: 0x0E4F }, CodepointRange { start: 0x0E5A, end: 0x0E5B },
    CodepointRange { start: 0x0F04, end: 0x0F12 }, CodepointRange { start: 0x0F14, end: 0x0F14 }, CodepointRange { start: 0x0F3A, end: 0x0F3D }, CodepointRange { start: 0x0F85, end: 0x0F85 },
    CodepointRange { start: 0x0FD0, end: 0x0FD4 }, CodepointRange { start: 0x0FD9, end: 0x0FDA }, CodepointRange { start: 0x104A, end: 0x104F }, CodepointRange { start: 0x10FB, end: 0x10FB },
    CodepointRange { start: 0x1360, end: 0x1368 }, CodepointRange { start: 0x1400, end: 0x1400 }, CodepointRange { start: 0x166E, end: 0x166E }, CodepointRange { start: 0x169B, end: 0x169C },
    CodepointRange { start: 0x16EB, end: 0x16ED }, CodepointRange { start: 0x1735, end: 0x1736 }, CodepointRange { start: 0x17D4, end: 0x17D6 }, CodepointRange { start: 0x17D8, end: 0x17DA },
    CodepointRange { start: 0x1800, end: 0x180A }, CodepointRange { start: 0x1944, end: 0x1945 }, CodepointRange { start: 0x1A1E, end: 0x1A1F }, CodepointRange { start: 0x1AA0, end: 0x1AA6 },
    CodepointRange { start: 0x1AA8, end: 0x1AAD }, CodepointRange { start: 0x1B4E, end: 0x1B4F }, CodepointRange { start: 0x1B5A, end: 0x1B60 }, CodepointRange { start: 0x1B7D, end: 0x1B7F },
    CodepointRange { start: 0x1BFC, end: 0x1BFF }, CodepointRange { start: 0x1C3B, end: 0x1C3F }, CodepointRange { start: 0x1C7E, end: 0x1C7F }, CodepointRange { start: 0x1CC0, end: 0x1CC7 },
    CodepointRange { start: 0x1CD3, end: 0x1CD3 }, CodepointRange { start: 0x2010, end: 0x2027 }, CodepointRange { start: 0x2030, end: 0x2043 }, CodepointRange { start: 0x2045, end: 0x2051 },
    CodepointRange { start: 0x2053, end: 0x205E }, CodepointRange { start: 0x207D, end: 0x207E }, CodepointRange { start: 0x208D, end: 0x208E }, CodepointRange { start: 0x2308, end: 0x230B },
    CodepointRange { start: 0x2329, end: 0x232A }, CodepointRange { start: 0x2768, end: 0x2775 }, CodepointRange { start: 0x27C5, end: 0x27C6 }, CodepointRange { start: 0x27E6, end: 0x27EF },
    CodepointRange { start: 0x2983, end: 0x2998 }, CodepointRange { start: 0x29D8, end: 0x29DB }, CodepointRange { start: 0x29FC, end: 0x29FD }, CodepointRange { start: 0x2CF9, end: 0x2CFC },
    CodepointRange { start: 0x2CFE, end: 0x2CFF }, CodepointRange { start: 0x2D70, end: 0x2D70 }, CodepointRange { start: 0x2E00, end: 0x2E2E }, CodepointRange { start: 0x2E30, end: 0x2E4F },
    CodepointRange { start: 0x2E52, end: 0x2E5D }, CodepointRange { start: 0x3001, end: 0x3003 }, CodepointRange { start: 0x3008, end: 0x3011 }, CodepointRange { start: 0x3014, end: 0x301F },
    CodepointRange { start: 0x3030, end: 0x3030 }, CodepointRange { start: 0x303D, end: 0x303D }, CodepointRange { start: 0x30A0, end: 0x30A0 }, CodepointRange { start: 0x30FB, end: 0x30FB },
    CodepointRange { start: 0xA4FE, end: 0xA4FF }, CodepointRange { start: 0xA60D, end: 0xA60F }, CodepointRange { start: 0xA673, end: 0xA673 }, CodepointRange { start: 0xA67E, end: 0xA67E },
    CodepointRange { start: 0xA6F2, end: 0xA6F7 }, CodepointRange { start: 0xA874, end: 0xA877 }, CodepointRange { start: 0xA8CE, end: 0xA8CF }, CodepointRange { start: 0xA8F8, end: 0xA8FA },
    CodepointRange { start: 0xA8FC, end: 0xA8FC }, CodepointRange { start: 0xA92E, end: 0xA92F }, CodepointRange { start: 0xA95F, end: 0xA95F }, CodepointRange { start: 0xA9C1, end: 0xA9CD },
    CodepointRange { start: 0xA9DE, end: 0xA9DF }, CodepointRange { start: 0xAA5C, end: 0xAA5F }, CodepointRange { start: 0xAADE, end: 0xAADF }, CodepointRange { start: 0xAAF0, end: 0xAAF1 },
    CodepointRange { start: 0xABEB, end: 0xABEB }, CodepointRange { start: 0xFD3E, end: 0xFD3F }, CodepointRange { start: 0xFE10, end: 0xFE19 }, CodepointRange { start: 0xFE30, end: 0xFE52 },
    CodepointRange { start: 0xFE54, end: 0xFE61 }, CodepointRange { start: 0xFE63, end: 0xFE63 }, CodepointRange { start: 0xFE68, end: 0xFE68 }, CodepointRange { start: 0xFE6A, end: 0xFE6B },
    CodepointRange { start: 0xFF01, end: 0xFF03 }, CodepointRange { start: 0xFF05, end: 0xFF0A }, CodepointRange { start: 0xFF0C, end: 0xFF0F }, CodepointRange { start: 0xFF1A, end: 0xFF1B },
    CodepointRange { start: 0xFF1F, end: 0xFF20 }, CodepointRange { start: 0xFF3B, end: 0xFF3D }, CodepointRange { start: 0xFF3F, end: 0xFF3F }, CodepointRange { start: 0xFF5B, end: 0xFF5B },
    CodepointRange { start: 0xFF5D, end: 0xFF5D }, CodepointRange { start: 0xFF5F, end: 0xFF65 }, CodepointRange { start: 0x10100, end: 0x10102 }, CodepointRange { start: 0x1039F, end: 0x1039F },
    CodepointRange { start: 0x103D0, end: 0x103D0 }, CodepointRange { start: 0x1056F, end: 0x1056F }, CodepointRange { start: 0x10857, end: 0x10857 }, CodepointRange { start: 0x1091F, end: 0x1091F },
    CodepointRange { start: 0x1093F, end: 0x1093F }, CodepointRange { start: 0x10A50, end: 0x10A58 }, CodepointRange { start: 0x10A7F, end: 0x10A7F }, CodepointRange { start: 0x10AF0, end: 0x10AF6 },
    CodepointRange { start: 0x10B39, end: 0x10B3F }, CodepointRange { start: 0x10B99, end: 0x10B9C }, CodepointRange { start: 0x10D6E, end: 0x10D6E }, CodepointRange { start: 0x10EAD, end: 0x10EAD },
    CodepointRange { start: 0x10ED0, end: 0x10ED0 }, CodepointRange { start: 0x10F55, end: 0x10F59 }, CodepointRange { start: 0x10F86, end: 0x10F89 }, CodepointRange { start: 0x11047, end: 0x1104D },
    CodepointRange { start: 0x110BB, end: 0x110BC }, CodepointRange { start: 0x110BE, end: 0x110C1 }, CodepointRange { start: 0x11140, end: 0x11143 }, CodepointRange { start: 0x11174, end: 0x11175 },
    CodepointRange { start: 0x111C5, end: 0x111C8 }, CodepointRange { start: 0x111CD, end: 0x111CD }, CodepointRange { start: 0x111DB, end: 0x111DB }, CodepointRange { start: 0x111DD, end: 0x111DF },
    CodepointRange { start: 0x11238, end: 0x1123D }, CodepointRange { start: 0x112A9, end: 0x112A9 }, CodepointRange { start: 0x113D4, end: 0x113D5 }, CodepointRange { start: 0x113D7, end: 0x113D8 },
    CodepointRange { start: 0x1144B, end: 0x1144F }, CodepointRange { start: 0x1145A, end: 0x1145B }, CodepointRange { start: 0x1145D, end: 0x1145D }, CodepointRange { start: 0x114C6, end: 0x114C6 },
    CodepointRange { start: 0x115C1, end: 0x115D7 }, CodepointRange { start: 0x11641, end: 0x11643 }, CodepointRange { start: 0x11660, end: 0x1166C }, CodepointRange { start: 0x116B9, end: 0x116B9 },
    CodepointRange { start: 0x1173C, end: 0x1173E }, CodepointRange { start: 0x1183B, end: 0x1183B }, CodepointRange { start: 0x11944, end: 0x11946 }, CodepointRange { start: 0x119E2, end: 0x119E2 },
    CodepointRange { start: 0x11A3F, end: 0x11A46 }, CodepointRange { start: 0x11A9A, end: 0x11A9C }, CodepointRange { start: 0x11A9E, end: 0x11AA2 }, CodepointRange { start: 0x11B00, end: 0x11B09 },
    CodepointRange { start: 0x11BE1, end: 0x11BE1 }, CodepointRange { start: 0x11C41, end: 0x11C45 }, CodepointRange { start: 0x11C70, end: 0x11C71 }, CodepointRange { start: 0x11EF7, end: 0x11EF8 },
    CodepointRange { start: 0x11F43, end: 0x11F4F }, CodepointRange { start: 0x11FFF, end: 0x11FFF }, CodepointRange { start: 0x12470, end: 0x12474 }, CodepointRange { start: 0x12FF1, end: 0x12FF2 },
    CodepointRange { start: 0x16A6E, end: 0x16A6F }, CodepointRange { start: 0x16AF5, end: 0x16AF5 }, CodepointRange { start: 0x16B37, end: 0x16B3B }, CodepointRange { start: 0x16B44, end: 0x16B44 },
    CodepointRange { start: 0x16D6D, end: 0x16D6F }, CodepointRange { start: 0x16E97, end: 0x16E9A }, CodepointRange { start: 0x16FE2, end: 0x16FE2 }, CodepointRange { start: 0x1BC9F, end: 0x1BC9F },
    CodepointRange { start: 0x1DA87, end: 0x1DA8B }, CodepointRange { start: 0x1E5FF, end: 0x1E5FF }, CodepointRange { start: 0x1E95E, end: 0x1E95F },
];

/// Unicode General Category `S` (Symbol characters, 8617 codepoints).
pub const S_RANGES: [242]CodepointRange = [
    CodepointRange { start: 0x0024, end: 0x0024 }, CodepointRange { start: 0x002B, end: 0x002B }, CodepointRange { start: 0x003C, end: 0x003E }, CodepointRange { start: 0x005E, end: 0x005E },
    CodepointRange { start: 0x0060, end: 0x0060 }, CodepointRange { start: 0x007C, end: 0x007C }, CodepointRange { start: 0x007E, end: 0x007E }, CodepointRange { start: 0x00A2, end: 0x00A6 },
    CodepointRange { start: 0x00A8, end: 0x00A9 }, CodepointRange { start: 0x00AC, end: 0x00AC }, CodepointRange { start: 0x00AE, end: 0x00B1 }, CodepointRange { start: 0x00B4, end: 0x00B4 },
    CodepointRange { start: 0x00B8, end: 0x00B8 }, CodepointRange { start: 0x00D7, end: 0x00D7 }, CodepointRange { start: 0x00F7, end: 0x00F7 }, CodepointRange { start: 0x02C2, end: 0x02C5 },
    CodepointRange { start: 0x02D2, end: 0x02DF }, CodepointRange { start: 0x02E5, end: 0x02EB }, CodepointRange { start: 0x02ED, end: 0x02ED }, CodepointRange { start: 0x02EF, end: 0x02FF },
    CodepointRange { start: 0x0375, end: 0x0375 }, CodepointRange { start: 0x0384, end: 0x0385 }, CodepointRange { start: 0x03F6, end: 0x03F6 }, CodepointRange { start: 0x0482, end: 0x0482 },
    CodepointRange { start: 0x058D, end: 0x058F }, CodepointRange { start: 0x0606, end: 0x0608 }, CodepointRange { start: 0x060B, end: 0x060B }, CodepointRange { start: 0x060E, end: 0x060F },
    CodepointRange { start: 0x06DE, end: 0x06DE }, CodepointRange { start: 0x06E9, end: 0x06E9 }, CodepointRange { start: 0x06FD, end: 0x06FE }, CodepointRange { start: 0x07F6, end: 0x07F6 },
    CodepointRange { start: 0x07FE, end: 0x07FF }, CodepointRange { start: 0x0888, end: 0x0888 }, CodepointRange { start: 0x09F2, end: 0x09F3 }, CodepointRange { start: 0x09FA, end: 0x09FB },
    CodepointRange { start: 0x0AF1, end: 0x0AF1 }, CodepointRange { start: 0x0B70, end: 0x0B70 }, CodepointRange { start: 0x0BF3, end: 0x0BFA }, CodepointRange { start: 0x0C7F, end: 0x0C7F },
    CodepointRange { start: 0x0D4F, end: 0x0D4F }, CodepointRange { start: 0x0D79, end: 0x0D79 }, CodepointRange { start: 0x0E3F, end: 0x0E3F }, CodepointRange { start: 0x0F01, end: 0x0F03 },
    CodepointRange { start: 0x0F13, end: 0x0F13 }, CodepointRange { start: 0x0F15, end: 0x0F17 }, CodepointRange { start: 0x0F1A, end: 0x0F1F }, CodepointRange { start: 0x0F34, end: 0x0F34 },
    CodepointRange { start: 0x0F36, end: 0x0F36 }, CodepointRange { start: 0x0F38, end: 0x0F38 }, CodepointRange { start: 0x0FBE, end: 0x0FC5 }, CodepointRange { start: 0x0FC7, end: 0x0FCC },
    CodepointRange { start: 0x0FCE, end: 0x0FCF }, CodepointRange { start: 0x0FD5, end: 0x0FD8 }, CodepointRange { start: 0x109E, end: 0x109F }, CodepointRange { start: 0x1390, end: 0x1399 },
    CodepointRange { start: 0x166D, end: 0x166D }, CodepointRange { start: 0x17DB, end: 0x17DB }, CodepointRange { start: 0x1940, end: 0x1940 }, CodepointRange { start: 0x19DE, end: 0x19FF },
    CodepointRange { start: 0x1B61, end: 0x1B6A }, CodepointRange { start: 0x1B74, end: 0x1B7C }, CodepointRange { start: 0x1FBD, end: 0x1FBD }, CodepointRange { start: 0x1FBF, end: 0x1FC1 },
    CodepointRange { start: 0x1FCD, end: 0x1FCF }, CodepointRange { start: 0x1FDD, end: 0x1FDF }, CodepointRange { start: 0x1FED, end: 0x1FEF }, CodepointRange { start: 0x1FFD, end: 0x1FFE },
    CodepointRange { start: 0x2044, end: 0x2044 }, CodepointRange { start: 0x2052, end: 0x2052 }, CodepointRange { start: 0x207A, end: 0x207C }, CodepointRange { start: 0x208A, end: 0x208C },
    CodepointRange { start: 0x20A0, end: 0x20C1 }, CodepointRange { start: 0x2100, end: 0x2101 }, CodepointRange { start: 0x2103, end: 0x2106 }, CodepointRange { start: 0x2108, end: 0x2109 },
    CodepointRange { start: 0x2114, end: 0x2114 }, CodepointRange { start: 0x2116, end: 0x2118 }, CodepointRange { start: 0x211E, end: 0x2123 }, CodepointRange { start: 0x2125, end: 0x2125 },
    CodepointRange { start: 0x2127, end: 0x2127 }, CodepointRange { start: 0x2129, end: 0x2129 }, CodepointRange { start: 0x212E, end: 0x212E }, CodepointRange { start: 0x213A, end: 0x213B },
    CodepointRange { start: 0x2140, end: 0x2144 }, CodepointRange { start: 0x214A, end: 0x214D }, CodepointRange { start: 0x214F, end: 0x214F }, CodepointRange { start: 0x218A, end: 0x218B },
    CodepointRange { start: 0x2190, end: 0x2307 }, CodepointRange { start: 0x230C, end: 0x2328 }, CodepointRange { start: 0x232B, end: 0x2429 }, CodepointRange { start: 0x2440, end: 0x244A },
    CodepointRange { start: 0x249C, end: 0x24E9 }, CodepointRange { start: 0x2500, end: 0x2767 }, CodepointRange { start: 0x2794, end: 0x27C4 }, CodepointRange { start: 0x27C7, end: 0x27E5 },
    CodepointRange { start: 0x27F0, end: 0x2982 }, CodepointRange { start: 0x2999, end: 0x29D7 }, CodepointRange { start: 0x29DC, end: 0x29FB }, CodepointRange { start: 0x29FE, end: 0x2B73 },
    CodepointRange { start: 0x2B76, end: 0x2BFF }, CodepointRange { start: 0x2CE5, end: 0x2CEA }, CodepointRange { start: 0x2E50, end: 0x2E51 }, CodepointRange { start: 0x2E80, end: 0x2E99 },
    CodepointRange { start: 0x2E9B, end: 0x2EF3 }, CodepointRange { start: 0x2F00, end: 0x2FD5 }, CodepointRange { start: 0x2FF0, end: 0x2FFF }, CodepointRange { start: 0x3004, end: 0x3004 },
    CodepointRange { start: 0x3012, end: 0x3013 }, CodepointRange { start: 0x3020, end: 0x3020 }, CodepointRange { start: 0x3036, end: 0x3037 }, CodepointRange { start: 0x303E, end: 0x303F },
    CodepointRange { start: 0x309B, end: 0x309C }, CodepointRange { start: 0x3190, end: 0x3191 }, CodepointRange { start: 0x3196, end: 0x319F }, CodepointRange { start: 0x31C0, end: 0x31E5 },
    CodepointRange { start: 0x31EF, end: 0x31EF }, CodepointRange { start: 0x3200, end: 0x321E }, CodepointRange { start: 0x322A, end: 0x3247 }, CodepointRange { start: 0x3250, end: 0x3250 },
    CodepointRange { start: 0x3260, end: 0x327F }, CodepointRange { start: 0x328A, end: 0x32B0 }, CodepointRange { start: 0x32C0, end: 0x33FF }, CodepointRange { start: 0x4DC0, end: 0x4DFF },
    CodepointRange { start: 0xA490, end: 0xA4C6 }, CodepointRange { start: 0xA700, end: 0xA716 }, CodepointRange { start: 0xA720, end: 0xA721 }, CodepointRange { start: 0xA789, end: 0xA78A },
    CodepointRange { start: 0xA828, end: 0xA82B }, CodepointRange { start: 0xA836, end: 0xA839 }, CodepointRange { start: 0xAA77, end: 0xAA79 }, CodepointRange { start: 0xAB5B, end: 0xAB5B },
    CodepointRange { start: 0xAB6A, end: 0xAB6B }, CodepointRange { start: 0xFB29, end: 0xFB29 }, CodepointRange { start: 0xFBB2, end: 0xFBD2 }, CodepointRange { start: 0xFD40, end: 0xFD4F },
    CodepointRange { start: 0xFD90, end: 0xFD91 }, CodepointRange { start: 0xFDC8, end: 0xFDCF }, CodepointRange { start: 0xFDFC, end: 0xFDFF }, CodepointRange { start: 0xFE62, end: 0xFE62 },
    CodepointRange { start: 0xFE64, end: 0xFE66 }, CodepointRange { start: 0xFE69, end: 0xFE69 }, CodepointRange { start: 0xFF04, end: 0xFF04 }, CodepointRange { start: 0xFF0B, end: 0xFF0B },
    CodepointRange { start: 0xFF1C, end: 0xFF1E }, CodepointRange { start: 0xFF3E, end: 0xFF3E }, CodepointRange { start: 0xFF40, end: 0xFF40 }, CodepointRange { start: 0xFF5C, end: 0xFF5C },
    CodepointRange { start: 0xFF5E, end: 0xFF5E }, CodepointRange { start: 0xFFE0, end: 0xFFE6 }, CodepointRange { start: 0xFFE8, end: 0xFFEE }, CodepointRange { start: 0xFFFC, end: 0xFFFD },
    CodepointRange { start: 0x10137, end: 0x1013F }, CodepointRange { start: 0x10179, end: 0x10189 }, CodepointRange { start: 0x1018C, end: 0x1018E }, CodepointRange { start: 0x10190, end: 0x1019C },
    CodepointRange { start: 0x101A0, end: 0x101A0 }, CodepointRange { start: 0x101D0, end: 0x101FC }, CodepointRange { start: 0x10877, end: 0x10878 }, CodepointRange { start: 0x10AC8, end: 0x10AC8 },
    CodepointRange { start: 0x10D8E, end: 0x10D8F }, CodepointRange { start: 0x10ED1, end: 0x10ED8 }, CodepointRange { start: 0x1173F, end: 0x1173F }, CodepointRange { start: 0x11FD5, end: 0x11FF1 },
    CodepointRange { start: 0x16B3C, end: 0x16B3F }, CodepointRange { start: 0x16B45, end: 0x16B45 }, CodepointRange { start: 0x1BC9C, end: 0x1BC9C }, CodepointRange { start: 0x1CC00, end: 0x1CCEF },
    CodepointRange { start: 0x1CCFA, end: 0x1CCFC }, CodepointRange { start: 0x1CD00, end: 0x1CEB3 }, CodepointRange { start: 0x1CEBA, end: 0x1CED0 }, CodepointRange { start: 0x1CEE0, end: 0x1CEF0 },
    CodepointRange { start: 0x1CF50, end: 0x1CFC3 }, CodepointRange { start: 0x1D000, end: 0x1D0F5 }, CodepointRange { start: 0x1D100, end: 0x1D126 }, CodepointRange { start: 0x1D129, end: 0x1D164 },
    CodepointRange { start: 0x1D16A, end: 0x1D16C }, CodepointRange { start: 0x1D183, end: 0x1D184 }, CodepointRange { start: 0x1D18C, end: 0x1D1A9 }, CodepointRange { start: 0x1D1AE, end: 0x1D1EA },
    CodepointRange { start: 0x1D200, end: 0x1D241 }, CodepointRange { start: 0x1D245, end: 0x1D245 }, CodepointRange { start: 0x1D300, end: 0x1D356 }, CodepointRange { start: 0x1D6C1, end: 0x1D6C1 },
    CodepointRange { start: 0x1D6DB, end: 0x1D6DB }, CodepointRange { start: 0x1D6FB, end: 0x1D6FB }, CodepointRange { start: 0x1D715, end: 0x1D715 }, CodepointRange { start: 0x1D735, end: 0x1D735 },
    CodepointRange { start: 0x1D74F, end: 0x1D74F }, CodepointRange { start: 0x1D76F, end: 0x1D76F }, CodepointRange { start: 0x1D789, end: 0x1D789 }, CodepointRange { start: 0x1D7A9, end: 0x1D7A9 },
    CodepointRange { start: 0x1D7C3, end: 0x1D7C3 }, CodepointRange { start: 0x1D800, end: 0x1D9FF }, CodepointRange { start: 0x1DA37, end: 0x1DA3A }, CodepointRange { start: 0x1DA6D, end: 0x1DA74 },
    CodepointRange { start: 0x1DA76, end: 0x1DA83 }, CodepointRange { start: 0x1DA85, end: 0x1DA86 }, CodepointRange { start: 0x1E14F, end: 0x1E14F }, CodepointRange { start: 0x1E2FF, end: 0x1E2FF },
    CodepointRange { start: 0x1ECAC, end: 0x1ECAC }, CodepointRange { start: 0x1ECB0, end: 0x1ECB0 }, CodepointRange { start: 0x1ED2E, end: 0x1ED2E }, CodepointRange { start: 0x1EEF0, end: 0x1EEF1 },
    CodepointRange { start: 0x1F000, end: 0x1F02B }, CodepointRange { start: 0x1F030, end: 0x1F093 }, CodepointRange { start: 0x1F0A0, end: 0x1F0AE }, CodepointRange { start: 0x1F0B1, end: 0x1F0BF },
    CodepointRange { start: 0x1F0C1, end: 0x1F0CF }, CodepointRange { start: 0x1F0D1, end: 0x1F0F5 }, CodepointRange { start: 0x1F10D, end: 0x1F1AD }, CodepointRange { start: 0x1F1E6, end: 0x1F202 },
    CodepointRange { start: 0x1F210, end: 0x1F23B }, CodepointRange { start: 0x1F240, end: 0x1F248 }, CodepointRange { start: 0x1F250, end: 0x1F251 }, CodepointRange { start: 0x1F260, end: 0x1F265 },
    CodepointRange { start: 0x1F300, end: 0x1F6D8 }, CodepointRange { start: 0x1F6DC, end: 0x1F6EC }, CodepointRange { start: 0x1F6F0, end: 0x1F6FC }, CodepointRange { start: 0x1F700, end: 0x1F7D9 },
    CodepointRange { start: 0x1F7E0, end: 0x1F7EB }, CodepointRange { start: 0x1F7F0, end: 0x1F7F0 }, CodepointRange { start: 0x1F800, end: 0x1F80B }, CodepointRange { start: 0x1F810, end: 0x1F847 },
    CodepointRange { start: 0x1F850, end: 0x1F859 }, CodepointRange { start: 0x1F860, end: 0x1F887 }, CodepointRange { start: 0x1F890, end: 0x1F8AD }, CodepointRange { start: 0x1F8B0, end: 0x1F8BB },
    CodepointRange { start: 0x1F8C0, end: 0x1F8C1 }, CodepointRange { start: 0x1F8D0, end: 0x1F8D8 }, CodepointRange { start: 0x1F900, end: 0x1FA57 }, CodepointRange { start: 0x1FA60, end: 0x1FA6D },
    CodepointRange { start: 0x1FA70, end: 0x1FA7C }, CodepointRange { start: 0x1FA80, end: 0x1FA8A }, CodepointRange { start: 0x1FA8E, end: 0x1FAC6 }, CodepointRange { start: 0x1FAC8, end: 0x1FAC8 },
    CodepointRange { start: 0x1FACD, end: 0x1FADC }, CodepointRange { start: 0x1FADF, end: 0x1FAEA }, CodepointRange { start: 0x1FAEF, end: 0x1FAF8 }, CodepointRange { start: 0x1FB00, end: 0x1FB92 },
    CodepointRange { start: 0x1FB94, end: 0x1FBEF }, CodepointRange { start: 0x1FBFA, end: 0x1FBFA },
];

/// Binary-search a sorted slice of inclusive `CodepointRange` entries for `cp`.
pub fn inRanges(ranges: []const CodepointRange, cp: u21) -> bool {
    let lo: usize = 0;
    let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const r = ranges[mid];
        if (cp < r.start) {
            hi = mid;
        } else if (cp > r.end) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

/// Returns `true` if `cp` is any valid Unicode scalar value (mirrors `Any` in `uc.micro`).
pub fn isAny(cp: u21) -> bool {
    return cp <= 0x10FFFF;
}

/// Returns `true` if `cp` is in Unicode General Category `Cc` (Control).
pub fn isCc(cp: u21) -> bool {
    return inRanges(&CC_RANGES, cp);
}

/// Returns `true` if `cp` is in Unicode General Category `Cf` (Format).
pub fn isCf(cp: u21) -> bool {
    return inRanges(&CF_RANGES, cp);
}

/// Returns `true` if `cp` is in Unicode General Category `P` (Punctuation).
pub fn isP(cp: u21) -> bool {
    return inRanges(&P_RANGES, cp);
}

/// Returns `true` if `cp` is in Unicode General Category `S` (Symbol).
pub fn isS(cp: u21) -> bool {
    return inRanges(&S_RANGES, cp);
}

/// Returns `true` if `cp` is in Unicode General Category `Z` (Separator).
pub fn isZ(cp: u21) -> bool {
    return inRanges(&Z_RANGES, cp);
}

/// Classify a Unicode codepoint into its `uc.micro` category (`Cc`, `Cf`, `P`, `S`, `Z`, or `Other`).
pub fn classify(cp: u21) -> Category {
    if (isCc(cp)) {
        return Category.Cc;
    }
    if (isCf(cp)) {
        return Category.Cf;
    }
    if (isZ(cp)) {
        return Category.Z;
    }
    if (isP(cp)) {
        return Category.P;
    }
    if (isS(cp)) {
        return Category.S;
    }
    return Category.Other;
}

fn anyCodepointMatches(s: []const u8, pred: fn(u21) -> bool) -> bool {
    let i: usize = 0;
    while (i < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        if (i + seq_len <= s.len) {
            const cp = std.unicode.utf8Decode(s[i..i + seq_len]) catch @as(u21, s[i]);
            if (pred(cp)) {
                return true;
            }
            i += seq_len;
        } else {
            if (pred(@as(u21, s[i]))) {
                return true;
            }
            i += 1;
        }
    }
    return false;
}

/// Mirrors `Any.test(str)` in npm `uc.micro@3.0.0`.
pub fn testAny(s: []const u8) -> bool {
    return s.len > 0;
}

/// Mirrors `Cc.test(str)` in npm `uc.micro@3.0.0`.
pub fn testCc(s: []const u8) -> bool {
    return anyCodepointMatches(s, isCc);
}

/// Mirrors `Cf.test(str)` in npm `uc.micro@3.0.0`.
pub fn testCf(s: []const u8) -> bool {
    return anyCodepointMatches(s, isCf);
}

/// Mirrors `P.test(str)` in npm `uc.micro@3.0.0`.
pub fn testP(s: []const u8) -> bool {
    return anyCodepointMatches(s, isP);
}

/// Mirrors `S.test(str)` in npm `uc.micro@3.0.0`.
pub fn testS(s: []const u8) -> bool {
    return anyCodepointMatches(s, isS);
}

/// Mirrors `Z.test(str)` in npm `uc.micro@3.0.0`.
pub fn testZ(s: []const u8) -> bool {
    return anyCodepointMatches(s, isZ);
}

/// Namespace matcher mirroring upstream `Any` export.
pub struct Any {
    pub static fn testChar(cp: u21) -> bool {
        return isAny(cp);
    }
    pub static fn testStr(s: []const u8) -> bool {
        return testAny(s);
    }
}

/// Namespace matcher mirroring upstream `Cc` export.
pub struct Cc {
    pub static fn testChar(cp: u21) -> bool {
        return isCc(cp);
    }
    pub static fn testStr(s: []const u8) -> bool {
        return testCc(s);
    }
}

/// Namespace matcher mirroring upstream `Cf` export.
pub struct Cf {
    pub static fn testChar(cp: u21) -> bool {
        return isCf(cp);
    }
    pub static fn testStr(s: []const u8) -> bool {
        return testCf(s);
    }
}

/// Namespace matcher mirroring upstream `P` export.
pub struct P {
    pub static fn testChar(cp: u21) -> bool {
        return isP(cp);
    }
    pub static fn testStr(s: []const u8) -> bool {
        return testP(s);
    }
}

/// Namespace matcher mirroring upstream `S` export.
pub struct S {
    pub static fn testChar(cp: u21) -> bool {
        return isS(cp);
    }
    pub static fn testStr(s: []const u8) -> bool {
        return testS(s);
    }
}

/// Namespace matcher mirroring upstream `Z` export.
pub struct Z {
    pub static fn testChar(cp: u21) -> bool {
        return isZ(cp);
    }
    pub static fn testStr(s: []const u8) -> bool {
        return testZ(s);
    }
}
