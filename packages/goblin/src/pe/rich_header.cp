// goblin/src/pe/rich_header.cp — PE Rich Header (DanS / Rich undocumented MSVC linker metadata)

import { GoblinError } from "../error.cp";
import { LE, preadU32, checkedAdd } from "../container.cp";
import { DOS_MAGIC, SIZEOF_DOS_HEADER } from "./header.cp";

pub const RICH_MAGIC: u32 = 0x6863_6952; // "Rich"
pub const DANS_MAGIC: u32 = 0x536e_6144; // "DanS"

// Common MSVC / Linker CompID Product IDs (ProdId)
pub const PROD_ID_UNKNOWN: u16 = 0x0000;
pub const PROD_ID_IMPORT0: u16 = 0x0001;
pub const PROD_ID_LINKER510: u16 = 0x0002;
pub const PROD_ID_CVTOMF510: u16 = 0x0003;
pub const PROD_ID_LINKER600: u16 = 0x0004;
pub const PROD_ID_CVTOMF600: u16 = 0x0005;
pub const PROD_ID_CVTRES500: u16 = 0x0006;
pub const PROD_ID_UTC11_BASIC: u16 = 0x0007;
pub const PROD_ID_UTC11_C: u16 = 0x0008;
pub const PROD_ID_UTC12_BASIC: u16 = 0x0009;
pub const PROD_ID_UTC12_C: u16 = 0x000a;
pub const PROD_ID_UTC12_CPP: u16 = 0x000b;
pub const PROD_ID_ALIASOBJ60: u16 = 0x000c;
pub const PROD_ID_VISUALBASIC60: u16 = 0x000d;
pub const PROD_ID_MASM613: u16 = 0x000e;
pub const PROD_ID_MASM710: u16 = 0x000f;
pub const PROD_ID_LINKER511: u16 = 0x0010;
pub const PROD_ID_CVTOMF511: u16 = 0x0011;
pub const PROD_ID_MASM614: u16 = 0x0012;
pub const PROD_ID_LINKER512: u16 = 0x0013;
pub const PROD_ID_CVTOMF512: u16 = 0x0014;
pub const PROD_ID_UTC12_C_STD: u16 = 0x0015;
pub const PROD_ID_UTC12_CPP_STD: u16 = 0x0016;
pub const PROD_ID_UTC12_C_BOOK: u16 = 0x0017;
pub const PROD_ID_UTC12_CPP_BOOK: u16 = 0x0018;
pub const PROD_ID_IMPLIB700: u16 = 0x0019;
pub const PROD_ID_CVTPGD700: u16 = 0x001a;
pub const PROD_ID_UTC13_BASIC: u16 = 0x001b;
pub const PROD_ID_UTC13_C: u16 = 0x001c;
pub const PROD_ID_UTC13_CPP: u16 = 0x001d;
pub const PROD_ID_LINKER610: u16 = 0x001e;
pub const PROD_ID_CVTOMF610: u16 = 0x001f;
pub const PROD_ID_LINKER601: u16 = 0x0020;
pub const PROD_ID_CVTOMF601: u16 = 0x0021;
pub const PROD_ID_UTC12_1_BASIC: u16 = 0x0022;
pub const PROD_ID_UTC12_1_C: u16 = 0x0023;
pub const PROD_ID_UTC12_1_CPP: u16 = 0x0024;
pub const PROD_ID_LINKER620: u16 = 0x0025;
pub const PROD_ID_CVTOMF620: u16 = 0x0026;
pub const PROD_ID_ALIASOBJ70: u16 = 0x0027;
pub const PROD_ID_LINKER621: u16 = 0x0028;
pub const PROD_ID_CVTOMF621: u16 = 0x0029;
pub const PROD_ID_MASM615: u16 = 0x002a;
pub const PROD_ID_UTC13_LTCG_C: u16 = 0x002b;
pub const PROD_ID_UTC13_LTCG_CPP: u16 = 0x002c;
pub const PROD_ID_MASM620: u16 = 0x002d;
pub const PROD_ID_ILASM100: u16 = 0x002e;
pub const PROD_ID_UTC12_2_BASIC: u16 = 0x002f;
pub const PROD_ID_UTC12_2_C: u16 = 0x0030;
pub const PROD_ID_UTC12_2_CPP: u16 = 0x0031;
pub const PROD_ID_UTC12_2_C_STD: u16 = 0x0032;
pub const PROD_ID_UTC12_2_CPP_STD: u16 = 0x0033;
pub const PROD_ID_UTC12_2_C_BOOK: u16 = 0x0034;
pub const PROD_ID_UTC12_2_CPP_BOOK: u16 = 0x0035;
pub const PROD_ID_IMPLIB622: u16 = 0x0036;
pub const PROD_ID_CVTPGD622: u16 = 0x0037;
pub const PROD_ID_LINKER622: u16 = 0x0038;
pub const PROD_ID_CVTOMF622: u16 = 0x0039;
pub const PROD_ID_CVTRES501: u16 = 0x003a;
pub const PROD_ID_UTC13_C_STD: u16 = 0x003b;
pub const PROD_ID_UTC13_CPP_STD: u16 = 0x003c;
pub const PROD_ID_CVTPGD1300: u16 = 0x003d;
pub const PROD_ID_LINKER700: u16 = 0x003e;
pub const PROD_ID_CVTOMF700: u16 = 0x003f;
pub const PROD_ID_UTC13_POGO_I_C: u16 = 0x0040;
pub const PROD_ID_UTC13_POGO_I_CPP: u16 = 0x0041;
pub const PROD_ID_UTC13_POGO_O_C: u16 = 0x0042;
pub const PROD_ID_UTC13_POGO_O_CPP: u16 = 0x0043;
pub const PROD_ID_CVTRES700: u16 = 0x0044;
pub const PROD_ID_CVTRES710P: u16 = 0x0045;
pub const PROD_ID_LINKER710P: u16 = 0x0046;
pub const PROD_ID_CVTOMF710P: u16 = 0x0047;
pub const PROD_ID_UTC1310P_C: u16 = 0x0048;
pub const PROD_ID_UTC1310P_CPP: u16 = 0x0049;
pub const PROD_ID_UTC1310P_LTCG_C: u16 = 0x004a;
pub const PROD_ID_UTC1310P_LTCG_CPP: u16 = 0x004b;
pub const PROD_ID_UTC1310P_POGO_I_C: u16 = 0x004c;
pub const PROD_ID_UTC1310P_POGO_I_CPP: u16 = 0x004d;
pub const PROD_ID_UTC1310P_POGO_O_C: u16 = 0x004e;
pub const PROD_ID_UTC1310P_POGO_O_CPP: u16 = 0x004f;
pub const PROD_ID_LINKER710: u16 = 0x005d;
pub const PROD_ID_LINKER800: u16 = 0x0078;
pub const PROD_ID_LINKER900: u16 = 0x0093;
pub const PROD_ID_LINKER1000: u16 = 0x00ab;
pub const PROD_ID_LINKER1100: u16 = 0x00c9;
pub const PROD_ID_LINKER1200: u16 = 0x00df;
pub const PROD_ID_LINKER1400: u16 = 0x0102;
pub const PROD_ID_UTC1900_C: u16 = 0x0104;
pub const PROD_ID_UTC1900_CPP: u16 = 0x0105;
pub const PROD_ID_UTC1900_LTCG_C: u16 = 0x0106;
pub const PROD_ID_UTC1900_LTCG_CPP: u16 = 0x0107;
pub const PROD_ID_MASM1400: u16 = 0x0103;
pub const PROD_ID_CVTRES1400: u16 = 0x00ff;
pub const PROD_ID_EXPORT1400: u16 = 0x0100;
pub const PROD_ID_IMPLIB1400: u16 = 0x0101;

pub fn productIdToStr(prod_id: u16): []const u8 {
    switch (prod_id) {
        PROD_ID_UNKNOWN => return "Unknown",
        PROD_ID_IMPORT0 => return "Import0",
        PROD_ID_LINKER510 => return "Linker510",
        PROD_ID_CVTOMF510 => return "Cvtomf510",
        PROD_ID_LINKER600 => return "Linker600",
        PROD_ID_CVTOMF600 => return "Cvtomf600",
        PROD_ID_CVTRES500 => return "Cvtres500",
        PROD_ID_UTC11_BASIC => return "Utc11_Basic",
        PROD_ID_UTC11_C => return "Utc11_C",
        PROD_ID_UTC12_BASIC => return "Utc12_Basic",
        PROD_ID_UTC12_C => return "Utc12_C",
        PROD_ID_UTC12_CPP => return "Utc12_CPP",
        PROD_ID_ALIASOBJ60 => return "AliasObj60",
        PROD_ID_VISUALBASIC60 => return "VisualBasic60",
        PROD_ID_MASM613 => return "Masm613",
        PROD_ID_MASM710 => return "Masm710",
        PROD_ID_LINKER700 => return "Linker700",
        PROD_ID_LINKER710 => return "Linker710",
        PROD_ID_LINKER800 => return "Linker800",
        PROD_ID_LINKER900 => return "Linker900",
        PROD_ID_LINKER1000 => return "Linker1000",
        PROD_ID_LINKER1100 => return "Linker1100",
        PROD_ID_LINKER1200 => return "Linker1200",
        PROD_ID_LINKER1400 => return "Linker1400",
        PROD_ID_CVTRES1400 => return "Cvtres1400",
        PROD_ID_EXPORT1400 => return "Export1400",
        PROD_ID_IMPLIB1400 => return "Implib1400",
        PROD_ID_MASM1400 => return "Masm1400",
        PROD_ID_UTC1900_C => return "Utc1900_C",
        PROD_ID_UTC1900_CPP => return "Utc1900_CPP",
        PROD_ID_UTC1900_LTCG_C => return "Utc1900_LTCG_C",
        PROD_ID_UTC1900_LTCG_CPP => return "Utc1900_LTCG_CPP",
        else => return "OtherTool",
    }
}

/// A single decoded CompID entry in the PE Rich Header.
pub struct RichHeaderEntry {
    pub product_id: u16;
    pub build_number: u16;
    pub count: u32;

    pub fn compId(): u32 {
        return (@as(u32, _.product_id) << 16) | @as(u32, _.build_number);
    }

    pub fn productStr(): []const u8 {
        return productIdToStr(_.product_id);
    }
}

fn rotl32(val: u32, shift: u5): u32 {
    if (shift == 0) return val;
    const inv: u5 = @intCast(32 - @as(u6, shift));
    return (val << shift) | (val >> inv);
}

/// Parsed PE Rich Header located between the DOS stub and the PE signature.
pub struct RichHeader {
    pub offset: usize;
    pub length: usize;
    pub xor_key: u32;
    pub entries: std.ArrayListUnmanaged(RichHeaderEntry);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !(RichHeader?) {
        if (bytes.len < SIZEOF_DOS_HEADER) return null;
        const dos_sig = try preadU32(bytes, 0, LE);
        if (@as(u16, @truncate(dos_sig)) != DOS_MAGIC) return null;

        const pe_off: usize = @as(usize, try preadU32(bytes, 0x3c, LE));
        if (pe_off <= SIZEOF_DOS_HEADER or pe_off > bytes.len) return null;

        // Search backwards from pe_off for "Rich" (0x68636952)
        let rich_pos: usize? = null;
        let scan = pe_off;
        while (scan >= SIZEOF_DOS_HEADER + 8) {
            scan -= 4;
            const word = preadU32(bytes, scan, LE) catch break;
            if (word == RICH_MAGIC) {
                rich_pos = scan;
                break;
            }
        }
        const rpos = rich_pos orelse return null;
        if (rpos + 8 > bytes.len) return null;
        const xor_key = try preadU32(bytes, rpos + 4, LE);

        // Search backwards from rpos for XOR-encoded "DanS"
        const encoded_dans = DANS_MAGIC ^ xor_key;
        let dans_pos: usize? = null;
        let dscan = rpos;
        while (dscan >= SIZEOF_DOS_HEADER + 4) {
            dscan -= 4;
            const word = preadU32(bytes, dscan, LE) catch break;
            if (word == encoded_dans) {
                dans_pos = dscan;
                break;
            }
        }
        const dpos = dans_pos orelse return null;

        // DanS is followed by 3 zero-padding DWORDs (16 bytes total header)
        if (dpos + 16 > rpos) return GoblinError.Malformed;
        let entries = std.ArrayListUnmanaged(RichHeaderEntry).empty;
        errdefer entries.deinit(allocator);

        let cur = dpos + 16;
        while (cur + 8 <= rpos) {
            const raw_comp = try preadU32(bytes, cur, LE);
            const raw_cnt = try preadU32(bytes, cur + 4, LE);
            const comp_id = raw_comp ^ xor_key;
            const count = raw_cnt ^ xor_key;
            entries.append(allocator, RichHeaderEntry{
                product_id: @truncate(comp_id >> 16),
                build_number: @truncate(comp_id & 0xffff),
                count: count,
            }) catch return GoblinError.OutOfMemory;
            cur += 8;
        }

        return RichHeader{
            offset: dpos,
            length: (rpos + 8) - dpos,
            xor_key: xor_key,
            entries: entries,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    /// Computes the expected Rich Header checksum (XOR key) over the DOS header + stub + entries.
    pub fn computeChecksum(bytes: []const u8): u32 {
        let sum: u32 = @truncate(_.offset);
        let i: usize = 0;
        while (i < _.offset and i < bytes.len) {
            // Skip e_lfanew (0x3c..0x40)
            if (i >= 0x3c and i < 0x40) {
                i += 1;
                continue;
            }
            const shift: u5 = @intCast(i & 31);
            sum = sum +% rotl32(@as(u32, bytes[i]), shift);
            i += 1;
        }
        let j: usize = 0;
        while (j < _.entries.items.len) {
            const e = _.entries.items[j];
            const shift: u5 = @intCast(e.count & 31);
            sum = sum +% rotl32(e.compId(), shift);
            j += 1;
        }
        return sum;
    }

    pub fn verifyChecksum(bytes: []const u8): bool {
        return _.computeChecksum(bytes) == _.xor_key;
    }
}
