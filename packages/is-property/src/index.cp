// Source: npm/is-property@1.0.2 (https://github.com/mikolalysenko/is-property, MIT) | Upstream LOC: 5 -> CP LOC: 237 (4740.0%)

const std = @import("std");

/// Inclusive Unicode code point range [lo, hi].
pub struct CodeRange {
    pub lo: u21,
    pub hi: u21,
}

/// ECMAScript identifier start code point ranges (matching `is-property@1.0.2`).
const IDENTIFIER_START_RANGES: [374]CodeRange = [
    CodeRange { lo: 0x0024, hi: 0x0024 }, CodeRange { lo: 0x0041, hi: 0x005A }, CodeRange { lo: 0x005F, hi: 0x005F }, CodeRange { lo: 0x0061, hi: 0x007A },
    CodeRange { lo: 0x00AA, hi: 0x00AA }, CodeRange { lo: 0x00B5, hi: 0x00B5 }, CodeRange { lo: 0x00BA, hi: 0x00BA }, CodeRange { lo: 0x00C0, hi: 0x00D6 },
    CodeRange { lo: 0x00D8, hi: 0x00F6 }, CodeRange { lo: 0x00F8, hi: 0x02C1 }, CodeRange { lo: 0x02C6, hi: 0x02D1 }, CodeRange { lo: 0x02E0, hi: 0x02E4 },
    CodeRange { lo: 0x02EC, hi: 0x02EC }, CodeRange { lo: 0x02EE, hi: 0x02EE }, CodeRange { lo: 0x0370, hi: 0x0374 }, CodeRange { lo: 0x0376, hi: 0x0377 },
    CodeRange { lo: 0x037A, hi: 0x037D }, CodeRange { lo: 0x0386, hi: 0x0386 }, CodeRange { lo: 0x0388, hi: 0x038A }, CodeRange { lo: 0x038C, hi: 0x038C },
    CodeRange { lo: 0x038E, hi: 0x03A1 }, CodeRange { lo: 0x03A3, hi: 0x03F5 }, CodeRange { lo: 0x03F7, hi: 0x0481 }, CodeRange { lo: 0x048A, hi: 0x0527 },
    CodeRange { lo: 0x0531, hi: 0x0556 }, CodeRange { lo: 0x0559, hi: 0x0559 }, CodeRange { lo: 0x0561, hi: 0x0587 }, CodeRange { lo: 0x05D0, hi: 0x05EA },
    CodeRange { lo: 0x05F0, hi: 0x05F2 }, CodeRange { lo: 0x0620, hi: 0x064A }, CodeRange { lo: 0x066E, hi: 0x066F }, CodeRange { lo: 0x0671, hi: 0x06D3 },
    CodeRange { lo: 0x06D5, hi: 0x06D5 }, CodeRange { lo: 0x06E5, hi: 0x06E6 }, CodeRange { lo: 0x06EE, hi: 0x06EF }, CodeRange { lo: 0x06FA, hi: 0x06FC },
    CodeRange { lo: 0x06FF, hi: 0x06FF }, CodeRange { lo: 0x0710, hi: 0x0710 }, CodeRange { lo: 0x0712, hi: 0x072F }, CodeRange { lo: 0x074D, hi: 0x07A5 },
    CodeRange { lo: 0x07B1, hi: 0x07B1 }, CodeRange { lo: 0x07CA, hi: 0x07EA }, CodeRange { lo: 0x07F4, hi: 0x07F5 }, CodeRange { lo: 0x07FA, hi: 0x07FA },
    CodeRange { lo: 0x0800, hi: 0x0815 }, CodeRange { lo: 0x081A, hi: 0x081A }, CodeRange { lo: 0x0824, hi: 0x0824 }, CodeRange { lo: 0x0828, hi: 0x0828 },
    CodeRange { lo: 0x0840, hi: 0x0858 }, CodeRange { lo: 0x08A0, hi: 0x08A0 }, CodeRange { lo: 0x08A2, hi: 0x08AC }, CodeRange { lo: 0x0904, hi: 0x0939 },
    CodeRange { lo: 0x093D, hi: 0x093D }, CodeRange { lo: 0x0950, hi: 0x0950 }, CodeRange { lo: 0x0958, hi: 0x0961 }, CodeRange { lo: 0x0971, hi: 0x0977 },
    CodeRange { lo: 0x0979, hi: 0x097F }, CodeRange { lo: 0x0985, hi: 0x098C }, CodeRange { lo: 0x098F, hi: 0x0990 }, CodeRange { lo: 0x0993, hi: 0x09A8 },
    CodeRange { lo: 0x09AA, hi: 0x09B0 }, CodeRange { lo: 0x09B2, hi: 0x09B2 }, CodeRange { lo: 0x09B6, hi: 0x09B9 }, CodeRange { lo: 0x09BD, hi: 0x09BD },
    CodeRange { lo: 0x09CE, hi: 0x09CE }, CodeRange { lo: 0x09DC, hi: 0x09DD }, CodeRange { lo: 0x09DF, hi: 0x09E1 }, CodeRange { lo: 0x09F0, hi: 0x09F1 },
    CodeRange { lo: 0x0A05, hi: 0x0A0A }, CodeRange { lo: 0x0A0F, hi: 0x0A10 }, CodeRange { lo: 0x0A13, hi: 0x0A28 }, CodeRange { lo: 0x0A2A, hi: 0x0A30 },
    CodeRange { lo: 0x0A32, hi: 0x0A33 }, CodeRange { lo: 0x0A35, hi: 0x0A36 }, CodeRange { lo: 0x0A38, hi: 0x0A39 }, CodeRange { lo: 0x0A59, hi: 0x0A5C },
    CodeRange { lo: 0x0A5E, hi: 0x0A5E }, CodeRange { lo: 0x0A72, hi: 0x0A74 }, CodeRange { lo: 0x0A85, hi: 0x0A8D }, CodeRange { lo: 0x0A8F, hi: 0x0A91 },
    CodeRange { lo: 0x0A93, hi: 0x0AA8 }, CodeRange { lo: 0x0AAA, hi: 0x0AB0 }, CodeRange { lo: 0x0AB2, hi: 0x0AB3 }, CodeRange { lo: 0x0AB5, hi: 0x0AB9 },
    CodeRange { lo: 0x0ABD, hi: 0x0ABD }, CodeRange { lo: 0x0AD0, hi: 0x0AD0 }, CodeRange { lo: 0x0AE0, hi: 0x0AE1 }, CodeRange { lo: 0x0B05, hi: 0x0B0C },
    CodeRange { lo: 0x0B0F, hi: 0x0B10 }, CodeRange { lo: 0x0B13, hi: 0x0B28 }, CodeRange { lo: 0x0B2A, hi: 0x0B30 }, CodeRange { lo: 0x0B32, hi: 0x0B33 },
    CodeRange { lo: 0x0B35, hi: 0x0B39 }, CodeRange { lo: 0x0B3D, hi: 0x0B3D }, CodeRange { lo: 0x0B5C, hi: 0x0B5D }, CodeRange { lo: 0x0B5F, hi: 0x0B61 },
    CodeRange { lo: 0x0B71, hi: 0x0B71 }, CodeRange { lo: 0x0B83, hi: 0x0B83 }, CodeRange { lo: 0x0B85, hi: 0x0B8A }, CodeRange { lo: 0x0B8E, hi: 0x0B90 },
    CodeRange { lo: 0x0B92, hi: 0x0B95 }, CodeRange { lo: 0x0B99, hi: 0x0B9A }, CodeRange { lo: 0x0B9C, hi: 0x0B9C }, CodeRange { lo: 0x0B9E, hi: 0x0B9F },
    CodeRange { lo: 0x0BA3, hi: 0x0BA4 }, CodeRange { lo: 0x0BA8, hi: 0x0BAA }, CodeRange { lo: 0x0BAE, hi: 0x0BB9 }, CodeRange { lo: 0x0BD0, hi: 0x0BD0 },
    CodeRange { lo: 0x0C05, hi: 0x0C0C }, CodeRange { lo: 0x0C0E, hi: 0x0C10 }, CodeRange { lo: 0x0C12, hi: 0x0C28 }, CodeRange { lo: 0x0C2A, hi: 0x0C33 },
    CodeRange { lo: 0x0C35, hi: 0x0C39 }, CodeRange { lo: 0x0C3D, hi: 0x0C3D }, CodeRange { lo: 0x0C58, hi: 0x0C59 }, CodeRange { lo: 0x0C60, hi: 0x0C61 },
    CodeRange { lo: 0x0C85, hi: 0x0C8C }, CodeRange { lo: 0x0C8E, hi: 0x0C90 }, CodeRange { lo: 0x0C92, hi: 0x0CA8 }, CodeRange { lo: 0x0CAA, hi: 0x0CB3 },
    CodeRange { lo: 0x0CB5, hi: 0x0CB9 }, CodeRange { lo: 0x0CBD, hi: 0x0CBD }, CodeRange { lo: 0x0CDE, hi: 0x0CDE }, CodeRange { lo: 0x0CE0, hi: 0x0CE1 },
    CodeRange { lo: 0x0CF1, hi: 0x0CF2 }, CodeRange { lo: 0x0D05, hi: 0x0D0C }, CodeRange { lo: 0x0D0E, hi: 0x0D10 }, CodeRange { lo: 0x0D12, hi: 0x0D3A },
    CodeRange { lo: 0x0D3D, hi: 0x0D3D }, CodeRange { lo: 0x0D4E, hi: 0x0D4E }, CodeRange { lo: 0x0D60, hi: 0x0D61 }, CodeRange { lo: 0x0D7A, hi: 0x0D7F },
    CodeRange { lo: 0x0D85, hi: 0x0D96 }, CodeRange { lo: 0x0D9A, hi: 0x0DB1 }, CodeRange { lo: 0x0DB3, hi: 0x0DBB }, CodeRange { lo: 0x0DBD, hi: 0x0DBD },
    CodeRange { lo: 0x0DC0, hi: 0x0DC6 }, CodeRange { lo: 0x0E01, hi: 0x0E30 }, CodeRange { lo: 0x0E32, hi: 0x0E33 }, CodeRange { lo: 0x0E40, hi: 0x0E46 },
    CodeRange { lo: 0x0E81, hi: 0x0E82 }, CodeRange { lo: 0x0E84, hi: 0x0E84 }, CodeRange { lo: 0x0E87, hi: 0x0E88 }, CodeRange { lo: 0x0E8A, hi: 0x0E8A },
    CodeRange { lo: 0x0E8D, hi: 0x0E8D }, CodeRange { lo: 0x0E94, hi: 0x0E97 }, CodeRange { lo: 0x0E99, hi: 0x0E9F }, CodeRange { lo: 0x0EA1, hi: 0x0EA3 },
    CodeRange { lo: 0x0EA5, hi: 0x0EA5 }, CodeRange { lo: 0x0EA7, hi: 0x0EA7 }, CodeRange { lo: 0x0EAA, hi: 0x0EAB }, CodeRange { lo: 0x0EAD, hi: 0x0EB0 },
    CodeRange { lo: 0x0EB2, hi: 0x0EB3 }, CodeRange { lo: 0x0EBD, hi: 0x0EBD }, CodeRange { lo: 0x0EC0, hi: 0x0EC4 }, CodeRange { lo: 0x0EC6, hi: 0x0EC6 },
    CodeRange { lo: 0x0EDC, hi: 0x0EDF }, CodeRange { lo: 0x0F00, hi: 0x0F00 }, CodeRange { lo: 0x0F40, hi: 0x0F47 }, CodeRange { lo: 0x0F49, hi: 0x0F6C },
    CodeRange { lo: 0x0F88, hi: 0x0F8C }, CodeRange { lo: 0x1000, hi: 0x102A }, CodeRange { lo: 0x103F, hi: 0x103F }, CodeRange { lo: 0x1050, hi: 0x1055 },
    CodeRange { lo: 0x105A, hi: 0x105D }, CodeRange { lo: 0x1061, hi: 0x1061 }, CodeRange { lo: 0x1065, hi: 0x1066 }, CodeRange { lo: 0x106E, hi: 0x1070 },
    CodeRange { lo: 0x1075, hi: 0x1081 }, CodeRange { lo: 0x108E, hi: 0x108E }, CodeRange { lo: 0x10A0, hi: 0x10C5 }, CodeRange { lo: 0x10C7, hi: 0x10C7 },
    CodeRange { lo: 0x10CD, hi: 0x10CD }, CodeRange { lo: 0x10D0, hi: 0x10FA }, CodeRange { lo: 0x10FC, hi: 0x1248 }, CodeRange { lo: 0x124A, hi: 0x124D },
    CodeRange { lo: 0x1250, hi: 0x1256 }, CodeRange { lo: 0x1258, hi: 0x1258 }, CodeRange { lo: 0x125A, hi: 0x125D }, CodeRange { lo: 0x1260, hi: 0x1288 },
    CodeRange { lo: 0x128A, hi: 0x128D }, CodeRange { lo: 0x1290, hi: 0x12B0 }, CodeRange { lo: 0x12B2, hi: 0x12B5 }, CodeRange { lo: 0x12B8, hi: 0x12BE },
    CodeRange { lo: 0x12C0, hi: 0x12C0 }, CodeRange { lo: 0x12C2, hi: 0x12C5 }, CodeRange { lo: 0x12C8, hi: 0x12D6 }, CodeRange { lo: 0x12D8, hi: 0x1310 },
    CodeRange { lo: 0x1312, hi: 0x1315 }, CodeRange { lo: 0x1318, hi: 0x135A }, CodeRange { lo: 0x1380, hi: 0x138F }, CodeRange { lo: 0x13A0, hi: 0x13F4 },
    CodeRange { lo: 0x1401, hi: 0x166C }, CodeRange { lo: 0x166F, hi: 0x167F }, CodeRange { lo: 0x1681, hi: 0x169A }, CodeRange { lo: 0x16A0, hi: 0x16EA },
    CodeRange { lo: 0x16EE, hi: 0x16F0 }, CodeRange { lo: 0x1700, hi: 0x170C }, CodeRange { lo: 0x170E, hi: 0x1711 }, CodeRange { lo: 0x1720, hi: 0x1731 },
    CodeRange { lo: 0x1740, hi: 0x1751 }, CodeRange { lo: 0x1760, hi: 0x176C }, CodeRange { lo: 0x176E, hi: 0x1770 }, CodeRange { lo: 0x1780, hi: 0x17B3 },
    CodeRange { lo: 0x17D7, hi: 0x17D7 }, CodeRange { lo: 0x17DC, hi: 0x17DC }, CodeRange { lo: 0x1820, hi: 0x1877 }, CodeRange { lo: 0x1880, hi: 0x18A8 },
    CodeRange { lo: 0x18AA, hi: 0x18AA }, CodeRange { lo: 0x18B0, hi: 0x18F5 }, CodeRange { lo: 0x1900, hi: 0x191C }, CodeRange { lo: 0x1950, hi: 0x196D },
    CodeRange { lo: 0x1970, hi: 0x1974 }, CodeRange { lo: 0x1980, hi: 0x19AB }, CodeRange { lo: 0x19C1, hi: 0x19C7 }, CodeRange { lo: 0x1A00, hi: 0x1A16 },
    CodeRange { lo: 0x1A20, hi: 0x1A54 }, CodeRange { lo: 0x1AA7, hi: 0x1AA7 }, CodeRange { lo: 0x1B05, hi: 0x1B33 }, CodeRange { lo: 0x1B45, hi: 0x1B4B },
    CodeRange { lo: 0x1B83, hi: 0x1BA0 }, CodeRange { lo: 0x1BAE, hi: 0x1BAF }, CodeRange { lo: 0x1BBA, hi: 0x1BE5 }, CodeRange { lo: 0x1C00, hi: 0x1C23 },
    CodeRange { lo: 0x1C4D, hi: 0x1C4F }, CodeRange { lo: 0x1C5A, hi: 0x1C7D }, CodeRange { lo: 0x1CE9, hi: 0x1CEC }, CodeRange { lo: 0x1CEE, hi: 0x1CF1 },
    CodeRange { lo: 0x1CF5, hi: 0x1CF6 }, CodeRange { lo: 0x1D00, hi: 0x1DBF }, CodeRange { lo: 0x1E00, hi: 0x1F15 }, CodeRange { lo: 0x1F18, hi: 0x1F1D },
    CodeRange { lo: 0x1F20, hi: 0x1F45 }, CodeRange { lo: 0x1F48, hi: 0x1F4D }, CodeRange { lo: 0x1F50, hi: 0x1F57 }, CodeRange { lo: 0x1F59, hi: 0x1F59 },
    CodeRange { lo: 0x1F5B, hi: 0x1F5B }, CodeRange { lo: 0x1F5D, hi: 0x1F5D }, CodeRange { lo: 0x1F5F, hi: 0x1F7D }, CodeRange { lo: 0x1F80, hi: 0x1FB4 },
    CodeRange { lo: 0x1FB6, hi: 0x1FBC }, CodeRange { lo: 0x1FBE, hi: 0x1FBE }, CodeRange { lo: 0x1FC2, hi: 0x1FC4 }, CodeRange { lo: 0x1FC6, hi: 0x1FCC },
    CodeRange { lo: 0x1FD0, hi: 0x1FD3 }, CodeRange { lo: 0x1FD6, hi: 0x1FDB }, CodeRange { lo: 0x1FE0, hi: 0x1FEC }, CodeRange { lo: 0x1FF2, hi: 0x1FF4 },
    CodeRange { lo: 0x1FF6, hi: 0x1FFC }, CodeRange { lo: 0x2071, hi: 0x2071 }, CodeRange { lo: 0x207F, hi: 0x207F }, CodeRange { lo: 0x2090, hi: 0x209C },
    CodeRange { lo: 0x2102, hi: 0x2102 }, CodeRange { lo: 0x2107, hi: 0x2107 }, CodeRange { lo: 0x210A, hi: 0x2113 }, CodeRange { lo: 0x2115, hi: 0x2115 },
    CodeRange { lo: 0x2119, hi: 0x211D }, CodeRange { lo: 0x2124, hi: 0x2124 }, CodeRange { lo: 0x2126, hi: 0x2126 }, CodeRange { lo: 0x2128, hi: 0x2128 },
    CodeRange { lo: 0x212A, hi: 0x212D }, CodeRange { lo: 0x212F, hi: 0x2139 }, CodeRange { lo: 0x213C, hi: 0x213F }, CodeRange { lo: 0x2145, hi: 0x2149 },
    CodeRange { lo: 0x214E, hi: 0x214E }, CodeRange { lo: 0x2160, hi: 0x2188 }, CodeRange { lo: 0x2C00, hi: 0x2C2E }, CodeRange { lo: 0x2C30, hi: 0x2C5E },
    CodeRange { lo: 0x2C60, hi: 0x2CE4 }, CodeRange { lo: 0x2CEB, hi: 0x2CEE }, CodeRange { lo: 0x2CF2, hi: 0x2CF3 }, CodeRange { lo: 0x2D00, hi: 0x2D25 },
    CodeRange { lo: 0x2D27, hi: 0x2D27 }, CodeRange { lo: 0x2D2D, hi: 0x2D2D }, CodeRange { lo: 0x2D30, hi: 0x2D67 }, CodeRange { lo: 0x2D6F, hi: 0x2D6F },
    CodeRange { lo: 0x2D80, hi: 0x2D96 }, CodeRange { lo: 0x2DA0, hi: 0x2DA6 }, CodeRange { lo: 0x2DA8, hi: 0x2DAE }, CodeRange { lo: 0x2DB0, hi: 0x2DB6 },
    CodeRange { lo: 0x2DB8, hi: 0x2DBE }, CodeRange { lo: 0x2DC0, hi: 0x2DC6 }, CodeRange { lo: 0x2DC8, hi: 0x2DCE }, CodeRange { lo: 0x2DD0, hi: 0x2DD6 },
    CodeRange { lo: 0x2DD8, hi: 0x2DDE }, CodeRange { lo: 0x2E2F, hi: 0x2E2F }, CodeRange { lo: 0x3005, hi: 0x3007 }, CodeRange { lo: 0x3021, hi: 0x3029 },
    CodeRange { lo: 0x3031, hi: 0x3035 }, CodeRange { lo: 0x3038, hi: 0x303C }, CodeRange { lo: 0x3041, hi: 0x3096 }, CodeRange { lo: 0x309D, hi: 0x309F },
    CodeRange { lo: 0x30A1, hi: 0x30FA }, CodeRange { lo: 0x30FC, hi: 0x30FF }, CodeRange { lo: 0x3105, hi: 0x312D }, CodeRange { lo: 0x3131, hi: 0x318E },
    CodeRange { lo: 0x31A0, hi: 0x31BA }, CodeRange { lo: 0x31F0, hi: 0x31FF }, CodeRange { lo: 0x3400, hi: 0x4DB5 }, CodeRange { lo: 0x4E00, hi: 0x9FCC },
    CodeRange { lo: 0xA000, hi: 0xA48C }, CodeRange { lo: 0xA4D0, hi: 0xA4FD }, CodeRange { lo: 0xA500, hi: 0xA60C }, CodeRange { lo: 0xA610, hi: 0xA61F },
    CodeRange { lo: 0xA62A, hi: 0xA62B }, CodeRange { lo: 0xA640, hi: 0xA66E }, CodeRange { lo: 0xA67F, hi: 0xA697 }, CodeRange { lo: 0xA6A0, hi: 0xA6EF },
    CodeRange { lo: 0xA717, hi: 0xA71F }, CodeRange { lo: 0xA722, hi: 0xA788 }, CodeRange { lo: 0xA78B, hi: 0xA78E }, CodeRange { lo: 0xA790, hi: 0xA793 },
    CodeRange { lo: 0xA7A0, hi: 0xA7AA }, CodeRange { lo: 0xA7F8, hi: 0xA801 }, CodeRange { lo: 0xA803, hi: 0xA805 }, CodeRange { lo: 0xA807, hi: 0xA80A },
    CodeRange { lo: 0xA80C, hi: 0xA822 }, CodeRange { lo: 0xA840, hi: 0xA873 }, CodeRange { lo: 0xA882, hi: 0xA8B3 }, CodeRange { lo: 0xA8F2, hi: 0xA8F7 },
    CodeRange { lo: 0xA8FB, hi: 0xA8FB }, CodeRange { lo: 0xA90A, hi: 0xA925 }, CodeRange { lo: 0xA930, hi: 0xA946 }, CodeRange { lo: 0xA960, hi: 0xA97C },
    CodeRange { lo: 0xA984, hi: 0xA9B2 }, CodeRange { lo: 0xA9CF, hi: 0xA9CF }, CodeRange { lo: 0xAA00, hi: 0xAA28 }, CodeRange { lo: 0xAA40, hi: 0xAA42 },
    CodeRange { lo: 0xAA44, hi: 0xAA4B }, CodeRange { lo: 0xAA60, hi: 0xAA76 }, CodeRange { lo: 0xAA7A, hi: 0xAA7A }, CodeRange { lo: 0xAA80, hi: 0xAAAF },
    CodeRange { lo: 0xAAB1, hi: 0xAAB1 }, CodeRange { lo: 0xAAB5, hi: 0xAAB6 }, CodeRange { lo: 0xAAB9, hi: 0xAABD }, CodeRange { lo: 0xAAC0, hi: 0xAAC0 },
    CodeRange { lo: 0xAAC2, hi: 0xAAC2 }, CodeRange { lo: 0xAADB, hi: 0xAADD }, CodeRange { lo: 0xAAE0, hi: 0xAAEA }, CodeRange { lo: 0xAAF2, hi: 0xAAF4 },
    CodeRange { lo: 0xAB01, hi: 0xAB06 }, CodeRange { lo: 0xAB09, hi: 0xAB0E }, CodeRange { lo: 0xAB11, hi: 0xAB16 }, CodeRange { lo: 0xAB20, hi: 0xAB26 },
    CodeRange { lo: 0xAB28, hi: 0xAB2E }, CodeRange { lo: 0xABC0, hi: 0xABE2 }, CodeRange { lo: 0xAC00, hi: 0xD7A3 }, CodeRange { lo: 0xD7B0, hi: 0xD7C6 },
    CodeRange { lo: 0xD7CB, hi: 0xD7FB }, CodeRange { lo: 0xF900, hi: 0xFA6D }, CodeRange { lo: 0xFA70, hi: 0xFAD9 }, CodeRange { lo: 0xFB00, hi: 0xFB06 },
    CodeRange { lo: 0xFB13, hi: 0xFB17 }, CodeRange { lo: 0xFB1D, hi: 0xFB1D }, CodeRange { lo: 0xFB1F, hi: 0xFB28 }, CodeRange { lo: 0xFB2A, hi: 0xFB36 },
    CodeRange { lo: 0xFB38, hi: 0xFB3C }, CodeRange { lo: 0xFB3E, hi: 0xFB3E }, CodeRange { lo: 0xFB40, hi: 0xFB41 }, CodeRange { lo: 0xFB43, hi: 0xFB44 },
    CodeRange { lo: 0xFB46, hi: 0xFBB1 }, CodeRange { lo: 0xFBD3, hi: 0xFD3D }, CodeRange { lo: 0xFD50, hi: 0xFD8F }, CodeRange { lo: 0xFD92, hi: 0xFDC7 },
    CodeRange { lo: 0xFDF0, hi: 0xFDFB }, CodeRange { lo: 0xFE70, hi: 0xFE74 }, CodeRange { lo: 0xFE76, hi: 0xFEFC }, CodeRange { lo: 0xFF21, hi: 0xFF3A },
    CodeRange { lo: 0xFF41, hi: 0xFF5A }, CodeRange { lo: 0xFF66, hi: 0xFFBE }, CodeRange { lo: 0xFFC2, hi: 0xFFC7 }, CodeRange { lo: 0xFFCA, hi: 0xFFCF },
    CodeRange { lo: 0xFFD2, hi: 0xFFD7 }, CodeRange { lo: 0xFFDA, hi: 0xFFDC },
];

/// Additional ECMAScript identifier continuation code point ranges beyond start ranges.
const IDENTIFIER_PART_EXTRA_RANGES: [218]CodeRange = [
    CodeRange { lo: 0x0030, hi: 0x0039 }, CodeRange { lo: 0x0300, hi: 0x036F }, CodeRange { lo: 0x0483, hi: 0x0487 }, CodeRange { lo: 0x0591, hi: 0x05BD },
    CodeRange { lo: 0x05BF, hi: 0x05BF }, CodeRange { lo: 0x05C1, hi: 0x05C2 }, CodeRange { lo: 0x05C4, hi: 0x05C5 }, CodeRange { lo: 0x05C7, hi: 0x05C7 },
    CodeRange { lo: 0x0610, hi: 0x061A }, CodeRange { lo: 0x064B, hi: 0x0669 }, CodeRange { lo: 0x0670, hi: 0x0670 }, CodeRange { lo: 0x06D6, hi: 0x06DC },
    CodeRange { lo: 0x06DF, hi: 0x06E4 }, CodeRange { lo: 0x06E7, hi: 0x06E8 }, CodeRange { lo: 0x06EA, hi: 0x06ED }, CodeRange { lo: 0x06F0, hi: 0x06F9 },
    CodeRange { lo: 0x0711, hi: 0x0711 }, CodeRange { lo: 0x0730, hi: 0x074A }, CodeRange { lo: 0x07A6, hi: 0x07B0 }, CodeRange { lo: 0x07C0, hi: 0x07C9 },
    CodeRange { lo: 0x07EB, hi: 0x07F3 }, CodeRange { lo: 0x0816, hi: 0x0819 }, CodeRange { lo: 0x081B, hi: 0x0823 }, CodeRange { lo: 0x0825, hi: 0x0827 },
    CodeRange { lo: 0x0829, hi: 0x082D }, CodeRange { lo: 0x0859, hi: 0x085B }, CodeRange { lo: 0x08E4, hi: 0x08FE }, CodeRange { lo: 0x0900, hi: 0x0903 },
    CodeRange { lo: 0x093A, hi: 0x093C }, CodeRange { lo: 0x093E, hi: 0x094F }, CodeRange { lo: 0x0951, hi: 0x0957 }, CodeRange { lo: 0x0962, hi: 0x0963 },
    CodeRange { lo: 0x0966, hi: 0x096F }, CodeRange { lo: 0x0981, hi: 0x0983 }, CodeRange { lo: 0x09BC, hi: 0x09BC }, CodeRange { lo: 0x09BE, hi: 0x09C4 },
    CodeRange { lo: 0x09C7, hi: 0x09C8 }, CodeRange { lo: 0x09CB, hi: 0x09CD }, CodeRange { lo: 0x09D7, hi: 0x09D7 }, CodeRange { lo: 0x09E2, hi: 0x09E3 },
    CodeRange { lo: 0x09E6, hi: 0x09EF }, CodeRange { lo: 0x0A01, hi: 0x0A03 }, CodeRange { lo: 0x0A3C, hi: 0x0A3C }, CodeRange { lo: 0x0A3E, hi: 0x0A42 },
    CodeRange { lo: 0x0A47, hi: 0x0A48 }, CodeRange { lo: 0x0A4B, hi: 0x0A4D }, CodeRange { lo: 0x0A51, hi: 0x0A51 }, CodeRange { lo: 0x0A66, hi: 0x0A71 },
    CodeRange { lo: 0x0A75, hi: 0x0A75 }, CodeRange { lo: 0x0A81, hi: 0x0A83 }, CodeRange { lo: 0x0ABC, hi: 0x0ABC }, CodeRange { lo: 0x0ABE, hi: 0x0AC5 },
    CodeRange { lo: 0x0AC7, hi: 0x0AC9 }, CodeRange { lo: 0x0ACB, hi: 0x0ACD }, CodeRange { lo: 0x0AE2, hi: 0x0AE3 }, CodeRange { lo: 0x0AE6, hi: 0x0AEF },
    CodeRange { lo: 0x0B01, hi: 0x0B03 }, CodeRange { lo: 0x0B3C, hi: 0x0B3C }, CodeRange { lo: 0x0B3E, hi: 0x0B44 }, CodeRange { lo: 0x0B47, hi: 0x0B48 },
    CodeRange { lo: 0x0B4B, hi: 0x0B4D }, CodeRange { lo: 0x0B56, hi: 0x0B57 }, CodeRange { lo: 0x0B62, hi: 0x0B63 }, CodeRange { lo: 0x0B66, hi: 0x0B6F },
    CodeRange { lo: 0x0B82, hi: 0x0B82 }, CodeRange { lo: 0x0BBE, hi: 0x0BC2 }, CodeRange { lo: 0x0BC6, hi: 0x0BC8 }, CodeRange { lo: 0x0BCA, hi: 0x0BCD },
    CodeRange { lo: 0x0BD7, hi: 0x0BD7 }, CodeRange { lo: 0x0BE6, hi: 0x0BEF }, CodeRange { lo: 0x0C01, hi: 0x0C03 }, CodeRange { lo: 0x0C3E, hi: 0x0C44 },
    CodeRange { lo: 0x0C46, hi: 0x0C48 }, CodeRange { lo: 0x0C4A, hi: 0x0C4D }, CodeRange { lo: 0x0C55, hi: 0x0C56 }, CodeRange { lo: 0x0C62, hi: 0x0C63 },
    CodeRange { lo: 0x0C66, hi: 0x0C6F }, CodeRange { lo: 0x0C82, hi: 0x0C83 }, CodeRange { lo: 0x0CBC, hi: 0x0CBC }, CodeRange { lo: 0x0CBE, hi: 0x0CC4 },
    CodeRange { lo: 0x0CC6, hi: 0x0CC8 }, CodeRange { lo: 0x0CCA, hi: 0x0CCD }, CodeRange { lo: 0x0CD5, hi: 0x0CD6 }, CodeRange { lo: 0x0CE2, hi: 0x0CE3 },
    CodeRange { lo: 0x0CE6, hi: 0x0CEF }, CodeRange { lo: 0x0D02, hi: 0x0D03 }, CodeRange { lo: 0x0D3E, hi: 0x0D44 }, CodeRange { lo: 0x0D46, hi: 0x0D48 },
    CodeRange { lo: 0x0D4A, hi: 0x0D4D }, CodeRange { lo: 0x0D57, hi: 0x0D57 }, CodeRange { lo: 0x0D62, hi: 0x0D63 }, CodeRange { lo: 0x0D66, hi: 0x0D6F },
    CodeRange { lo: 0x0D82, hi: 0x0D83 }, CodeRange { lo: 0x0DCA, hi: 0x0DCA }, CodeRange { lo: 0x0DCF, hi: 0x0DD4 }, CodeRange { lo: 0x0DD6, hi: 0x0DD6 },
    CodeRange { lo: 0x0DD8, hi: 0x0DDF }, CodeRange { lo: 0x0DF2, hi: 0x0DF3 }, CodeRange { lo: 0x0E31, hi: 0x0E31 }, CodeRange { lo: 0x0E34, hi: 0x0E3A },
    CodeRange { lo: 0x0E47, hi: 0x0E4E }, CodeRange { lo: 0x0E50, hi: 0x0E59 }, CodeRange { lo: 0x0EB1, hi: 0x0EB1 }, CodeRange { lo: 0x0EB4, hi: 0x0EB9 },
    CodeRange { lo: 0x0EBB, hi: 0x0EBC }, CodeRange { lo: 0x0EC8, hi: 0x0ECD }, CodeRange { lo: 0x0ED0, hi: 0x0ED9 }, CodeRange { lo: 0x0F18, hi: 0x0F19 },
    CodeRange { lo: 0x0F20, hi: 0x0F29 }, CodeRange { lo: 0x0F35, hi: 0x0F35 }, CodeRange { lo: 0x0F37, hi: 0x0F37 }, CodeRange { lo: 0x0F39, hi: 0x0F39 },
    CodeRange { lo: 0x0F3E, hi: 0x0F3F }, CodeRange { lo: 0x0F71, hi: 0x0F84 }, CodeRange { lo: 0x0F86, hi: 0x0F87 }, CodeRange { lo: 0x0F8D, hi: 0x0F97 },
    CodeRange { lo: 0x0F99, hi: 0x0FBC }, CodeRange { lo: 0x0FC6, hi: 0x0FC6 }, CodeRange { lo: 0x102B, hi: 0x103E }, CodeRange { lo: 0x1040, hi: 0x1049 },
    CodeRange { lo: 0x1056, hi: 0x1059 }, CodeRange { lo: 0x105E, hi: 0x1060 }, CodeRange { lo: 0x1062, hi: 0x1064 }, CodeRange { lo: 0x1067, hi: 0x106D },
    CodeRange { lo: 0x1071, hi: 0x1074 }, CodeRange { lo: 0x1082, hi: 0x108D }, CodeRange { lo: 0x108F, hi: 0x109D }, CodeRange { lo: 0x135D, hi: 0x135F },
    CodeRange { lo: 0x1712, hi: 0x1714 }, CodeRange { lo: 0x1732, hi: 0x1734 }, CodeRange { lo: 0x1752, hi: 0x1753 }, CodeRange { lo: 0x1772, hi: 0x1773 },
    CodeRange { lo: 0x17B4, hi: 0x17D3 }, CodeRange { lo: 0x17DD, hi: 0x17DD }, CodeRange { lo: 0x17E0, hi: 0x17E9 }, CodeRange { lo: 0x180B, hi: 0x180D },
    CodeRange { lo: 0x1810, hi: 0x1819 }, CodeRange { lo: 0x18A9, hi: 0x18A9 }, CodeRange { lo: 0x1920, hi: 0x192B }, CodeRange { lo: 0x1930, hi: 0x193B },
    CodeRange { lo: 0x1946, hi: 0x194F }, CodeRange { lo: 0x19B0, hi: 0x19C0 }, CodeRange { lo: 0x19C8, hi: 0x19C9 }, CodeRange { lo: 0x19D0, hi: 0x19D9 },
    CodeRange { lo: 0x1A17, hi: 0x1A1B }, CodeRange { lo: 0x1A55, hi: 0x1A5E }, CodeRange { lo: 0x1A60, hi: 0x1A7C }, CodeRange { lo: 0x1A7F, hi: 0x1A89 },
    CodeRange { lo: 0x1A90, hi: 0x1A99 }, CodeRange { lo: 0x1B00, hi: 0x1B04 }, CodeRange { lo: 0x1B34, hi: 0x1B44 }, CodeRange { lo: 0x1B50, hi: 0x1B59 },
    CodeRange { lo: 0x1B6B, hi: 0x1B73 }, CodeRange { lo: 0x1B80, hi: 0x1B82 }, CodeRange { lo: 0x1BA1, hi: 0x1BAD }, CodeRange { lo: 0x1BB0, hi: 0x1BB9 },
    CodeRange { lo: 0x1BE6, hi: 0x1BF3 }, CodeRange { lo: 0x1C24, hi: 0x1C37 }, CodeRange { lo: 0x1C40, hi: 0x1C49 }, CodeRange { lo: 0x1C50, hi: 0x1C59 },
    CodeRange { lo: 0x1CD0, hi: 0x1CD2 }, CodeRange { lo: 0x1CD4, hi: 0x1CE8 }, CodeRange { lo: 0x1CED, hi: 0x1CED }, CodeRange { lo: 0x1CF2, hi: 0x1CF4 },
    CodeRange { lo: 0x1DC0, hi: 0x1DE6 }, CodeRange { lo: 0x1DFC, hi: 0x1DFF }, CodeRange { lo: 0x200C, hi: 0x200D }, CodeRange { lo: 0x203F, hi: 0x2040 },
    CodeRange { lo: 0x2054, hi: 0x2054 }, CodeRange { lo: 0x20D0, hi: 0x20DC }, CodeRange { lo: 0x20E1, hi: 0x20E1 }, CodeRange { lo: 0x20E5, hi: 0x20F0 },
    CodeRange { lo: 0x2CEF, hi: 0x2CF1 }, CodeRange { lo: 0x2D7F, hi: 0x2D7F }, CodeRange { lo: 0x2DE0, hi: 0x2DFF }, CodeRange { lo: 0x302A, hi: 0x302F },
    CodeRange { lo: 0x3099, hi: 0x309A }, CodeRange { lo: 0xA620, hi: 0xA629 }, CodeRange { lo: 0xA66F, hi: 0xA66F }, CodeRange { lo: 0xA674, hi: 0xA67D },
    CodeRange { lo: 0xA69F, hi: 0xA69F }, CodeRange { lo: 0xA6F0, hi: 0xA6F1 }, CodeRange { lo: 0xA802, hi: 0xA802 }, CodeRange { lo: 0xA806, hi: 0xA806 },
    CodeRange { lo: 0xA80B, hi: 0xA80B }, CodeRange { lo: 0xA823, hi: 0xA827 }, CodeRange { lo: 0xA880, hi: 0xA881 }, CodeRange { lo: 0xA8B4, hi: 0xA8C4 },
    CodeRange { lo: 0xA8D0, hi: 0xA8D9 }, CodeRange { lo: 0xA8E0, hi: 0xA8F1 }, CodeRange { lo: 0xA900, hi: 0xA909 }, CodeRange { lo: 0xA926, hi: 0xA92D },
    CodeRange { lo: 0xA947, hi: 0xA953 }, CodeRange { lo: 0xA980, hi: 0xA983 }, CodeRange { lo: 0xA9B3, hi: 0xA9C0 }, CodeRange { lo: 0xA9D0, hi: 0xA9D9 },
    CodeRange { lo: 0xAA29, hi: 0xAA36 }, CodeRange { lo: 0xAA43, hi: 0xAA43 }, CodeRange { lo: 0xAA4C, hi: 0xAA4D }, CodeRange { lo: 0xAA50, hi: 0xAA59 },
    CodeRange { lo: 0xAA7B, hi: 0xAA7B }, CodeRange { lo: 0xAAB0, hi: 0xAAB0 }, CodeRange { lo: 0xAAB2, hi: 0xAAB4 }, CodeRange { lo: 0xAAB7, hi: 0xAAB8 },
    CodeRange { lo: 0xAABE, hi: 0xAABF }, CodeRange { lo: 0xAAC1, hi: 0xAAC1 }, CodeRange { lo: 0xAAEB, hi: 0xAAEF }, CodeRange { lo: 0xAAF5, hi: 0xAAF6 },
    CodeRange { lo: 0xABE3, hi: 0xABEA }, CodeRange { lo: 0xABEC, hi: 0xABED }, CodeRange { lo: 0xABF0, hi: 0xABF9 }, CodeRange { lo: 0xFB1E, hi: 0xFB1E },
    CodeRange { lo: 0xFE00, hi: 0xFE0F }, CodeRange { lo: 0xFE20, hi: 0xFE26 }, CodeRange { lo: 0xFE33, hi: 0xFE34 }, CodeRange { lo: 0xFE4D, hi: 0xFE4F },
    CodeRange { lo: 0xFF10, hi: 0xFF19 }, CodeRange { lo: 0xFF3F, hi: 0xFF3F },
];

/// Binary search a sorted table of inclusive `CodeRange` entries.
fn inRanges(cp: u21, ranges: []const CodeRange): bool {
    let lo: usize = 0;
    let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const r = ranges[mid];
        if (cp < r.lo) {
            hi = mid;
        } else if (cp > r.hi) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

/// Returns `true` if `cp` is a valid ECMAScript identifier start character per `is-property@1.0.2`.
pub fn isIdentifierStart(cp: u21): bool {
    if (cp < 0x80) {
        return (cp >= 'a' && cp <= 'z') ||
            (cp >= 'A' && cp <= 'Z') ||
            cp == '_' ||
            cp == '$';
    }
    return inRanges(cp, &IDENTIFIER_START_RANGES);
}

/// Returns `true` if `cp` is a valid ECMAScript identifier continuation character per `is-property@1.0.2`.
pub fn isIdentifierPart(cp: u21): bool {
    if (cp < 0x80) {
        return (cp >= 'a' && cp <= 'z') ||
            (cp >= 'A' && cp <= 'Z') ||
            (cp >= '0' && cp <= '9') ||
            cp == '_' ||
            cp == '$';
    }
    return inRanges(cp, &IDENTIFIER_START_RANGES) ||
        inRanges(cp, &IDENTIFIER_PART_EXTRA_RANGES);
}

/// Tests if a JSON property name `str` can be accessed using JavaScript dot (`.`) syntax.
/// Mirrors `is-property@1.0.2` 1:1 across ASCII and Unicode BMP identifier ranges.
pub fn isProperty(str: []const u8): bool {
    if (str.len == 0) {
        return false;
    }
    let idx: usize = 0;
    let first = true;
    while (idx < str.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(str[idx]) catch return false;
        if (idx + seq_len > str.len) {
            return false;
        }
        const cp = std.unicode.utf8Decode(str[idx .. idx + seq_len]) catch return false;
        if (first) {
            if (!isIdentifierStart(cp)) {
                return false;
            }
            first = false;
        } else {
            if (!isIdentifierPart(cp)) {
                return false;
            }
        }
        idx += seq_len;
    }
    return !first;
}
