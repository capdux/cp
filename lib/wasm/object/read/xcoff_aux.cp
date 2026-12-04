// Source: crates.io/object (https://github.com/gimli-rs/object)
// XCOFF32/XCOFF64 auxiliary header, auxiliary symbol records (FileAux, CsectAux,
// FcnAux, SectAux), and `.loader` section parser mirroring
// `object::read::xcoff::{file, symbol, section}`.

import { ReadObjError, StringTable, trimNulBytes } from "./mod.cp";
import {
    XcoffAuxHeader,
    XcoffCsectAux,
    XcoffFileAux,
    xcoffReadU16,
    xcoffReadU32,
    xcoffReadU64,
} from "./xcoff.cp";

const FEATURE_OBJECT_XCOFF_AUX: bool = true;

/// Decoded XCOFF32 (72-byte) or XCOFF64 (120-byte) auxiliary header implementing `XcoffAuxHeader`.
@cfg(FEATURE_OBJECT_XCOFF_AUX)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedXcoffAuxHeader {
    /// True if XCOFF64.
    pub is_64: bool = true,
    /// Flags (`o_mflag`).
    pub mflag: u16 = 0,
    /// Version stamp (`o_vstamp`).
    pub vstamp: u16 = 0,
    /// Text size (`o_tsize`).
    pub tsize: u64 = 0,
    /// Data size (`o_dsize`).
    pub dsize: u64 = 0,
    /// BSS size (`o_bsize`).
    pub bsize: u64 = 0,
    /// Entry point virtual address (`o_entry`).
    pub entry_addr: u64 = 0,
    /// Text start address (`o_text_start`).
    pub text_start: u64 = 0,
    /// Data start address (`o_data_start`).
    pub data_start: u64 = 0,
    /// TOC anchor address (`o_toc`).
    pub toc_addr: u64 = 0,
    /// Section number for entry point (`o_snentry`).
    pub snentry: u16 = 0,
    /// Section number for `.text` (`o_sntext`).
    pub sntext: u16 = 0,
    /// Section number for `.data` (`o_sndata`).
    pub sndata: u16 = 0,
    /// Section number for TOC (`o_sntoc`).
    pub sntoc: u16 = 0,
    /// Section number for `.loader` (`o_snloader`).
    pub snloader: u16 = 0,
    /// Section number for `.bss` (`o_snbss`).
    pub snbss: u16 = 0,

    /// Parse an XCOFF32 or XCOFF64 auxiliary header at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool): ReadObjError!ParsedXcoffAuxHeader {
        if (is_64) {
            if (off + 80 > data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedXcoffAuxHeader {
                is_64: true,
                mflag: xcoffReadU16(data, off)?,
                vstamp: xcoffReadU16(data, off + 2)?,
                tsize: xcoffReadU64(data, off + 8)?,
                dsize: xcoffReadU64(data, off + 16)?,
                bsize: xcoffReadU64(data, off + 24)?,
                entry_addr: xcoffReadU64(data, off + 32)?,
                text_start: xcoffReadU64(data, off + 40)?,
                data_start: xcoffReadU64(data, off + 48)?,
                toc_addr: xcoffReadU64(data, off + 56)?,
                snentry: xcoffReadU16(data, off + 64)?,
                sntext: xcoffReadU16(data, off + 66)?,
                sndata: xcoffReadU16(data, off + 68)?,
                sntoc: xcoffReadU16(data, off + 70)?,
                snloader: xcoffReadU16(data, off + 72)?,
                snbss: xcoffReadU16(data, off + 74)?,
            };
        }
        if (off + 48 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedXcoffAuxHeader {
            is_64: false,
            mflag: xcoffReadU16(data, off)?,
            vstamp: xcoffReadU16(data, off + 2)?,
            tsize: (xcoffReadU32(data, off + 4)?) as u64,
            dsize: (xcoffReadU32(data, off + 8)?) as u64,
            bsize: (xcoffReadU32(data, off + 12)?) as u64,
            entry_addr: (xcoffReadU32(data, off + 16)?) as u64,
            text_start: (xcoffReadU32(data, off + 20)?) as u64,
            data_start: (xcoffReadU32(data, off + 24)?) as u64,
            toc_addr: (xcoffReadU32(data, off + 28)?) as u64,
            snentry: xcoffReadU16(data, off + 32)?,
            sntext: xcoffReadU16(data, off + 34)?,
            sndata: xcoffReadU16(data, off + 36)?,
            sntoc: xcoffReadU16(data, off + 38)?,
            snloader: xcoffReadU16(data, off + 40)?,
            snbss: xcoffReadU16(data, off + 42)?,
        };
    }
}

impl XcoffAuxHeader for ParsedXcoffAuxHeader {
    fn oMflag(): u16 { return _.mflag; }
    fn oVstamp(): u16 { return _.vstamp; }
    fn oTsize(): u64 { return _.tsize; }
    fn oDsize(): u64 { return _.dsize; }
    fn oBsize(): u64 { return _.bsize; }
    fn oEntry(): u64 { return _.entry_addr; }
    fn oTextStart(): u64 { return _.text_start; }
    fn oDataStart(): u64 { return _.data_start; }
}

/// Decoded 18-byte XCOFF `FileAux` auxiliary symbol implementing `XcoffFileAux`.
@cfg(FEATURE_OBJECT_XCOFF_AUX)
@[derive(Clone, Copy, Debug)]
pub struct ParsedXcoffFileAux {
    /// Raw 14-byte filename field (or `[0,0,0,0, off0..off3]` into string table).
    pub fname: [14]u8,
    /// Auxiliary file string type (`XFT_*`).
    pub ftype: u8 = 0,

    /// Parse an 18-byte `FileAux` record at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedXcoffFileAux {
        if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
        let fn_arr: [14]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 14) {
            fn_arr[i] = data[off + i];
            i += 1;
        }
        return ParsedXcoffFileAux { fname: fn_arr, ftype: data[off + 16] };
    }

    /// Resolve the filename using `strings` if stored out-of-line.
    pub fn resolveName(strings: StringTable): ReadObjError![]const u8 {
        if (_.fname[0] == 0 && _.fname[1] == 0 && _.fname[2] == 0 && _.fname[3] == 0) {
            const off = ((_.fname[4] as u32) << 24)
                | ((_.fname[5] as u32) << 16)
                | ((_.fname[6] as u32) << 8)
                | (_.fname[7] as u32);
            return strings.get(off);
        }
        return trimNulBytes(_.fname[0..14]);
    }
}

impl XcoffFileAux for ParsedXcoffFileAux {
    fn xFname(): [14]u8 { return _.fname; }
    fn xFtype(): u8 { return _.ftype; }
}

/// Decoded 18-byte XCOFF `CsectAux` auxiliary symbol implementing `XcoffCsectAux`.
@cfg(FEATURE_OBJECT_XCOFF_AUX)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedXcoffCsectAux {
    /// Section length (for `XTY_SD`/`XTY_CM`) or containing csect symbol index (for `XTY_LD`).
    pub scnlen: u64 = 0,
    /// Alignment (bits 3..7) and symbol type (bits 0..2).
    pub smtyp: u8 = 0,
    /// Storage mapping class (`XMC_*`).
    pub smclas: u8 = 0,

    /// Parse an 18-byte `CsectAux32` or `CsectAux64` record at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool): ReadObjError!ParsedXcoffCsectAux {
        if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
        let len_val: u64 = (xcoffReadU32(data, off)?) as u64;
        if (is_64) {
            const hi = (xcoffReadU32(data, off + 12)?) as u64;
            len_val = (hi << 32) | len_val;
        }
        return ParsedXcoffCsectAux {
            scnlen: len_val,
            smtyp: data[off + 10],
            smclas: data[off + 11],
        };
    }

    /// Return the csect alignment exponent (`x_smtyp >> 3`).
    pub fn alignExp(): u8 { return _.smtyp >> 3; }

    /// Return the csect symbol type (`x_smtyp & 0x07`).
    pub fn symbolType(): u8 { return _.smtyp & 0x07; }
}

impl XcoffCsectAux for ParsedXcoffCsectAux {
    fn xScnlen(): u64 { return _.scnlen; }
    fn xSmtyp(): u8 { return _.smtyp; }
    fn xSmclas(): u8 { return _.smclas; }
}

/// Parsed XCOFF `.loader` section header (`LoaderHeader32` / `LoaderHeader64`).
@cfg(FEATURE_OBJECT_XCOFF_AUX)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedXcoffLoaderHeader {
    /// Loader section version (1 for 32-bit, 2 for 64-bit).
    pub l_version: u32 = 0,
    /// Number of loader symbol table entries.
    pub l_nsyms: u32 = 0,
    /// Number of loader relocation table entries.
    pub l_nreloc: u32 = 0,
    /// Length of import file ID string table.
    pub l_istlen: u32 = 0,
    /// Number of import file IDs.
    pub l_nimpid: u32 = 0,
    /// Offset to import file ID strings.
    pub l_impoff: u64 = 0,
    /// Length of loader string table.
    pub l_stlen: u32 = 0,
    /// Offset to loader string table.
    pub l_stoff: u64 = 0,

    /// Parse a `.loader` section header from `data`.
    pub static fn parse(data: []const u8, is_64: bool): ReadObjError!ParsedXcoffLoaderHeader {
        if (is_64) {
            if (data.len < 56) { return ReadObjError.UnexpectedEof; }
            return ParsedXcoffLoaderHeader {
                l_version: xcoffReadU32(data, 0)?,
                l_nsyms: xcoffReadU32(data, 4)?,
                l_nreloc: xcoffReadU32(data, 8)?,
                l_istlen: xcoffReadU32(data, 12)?,
                l_nimpid: xcoffReadU32(data, 16)?,
                l_stlen: xcoffReadU32(data, 20)?,
                l_impoff: xcoffReadU64(data, 40)?,
                l_stoff: xcoffReadU64(data, 48)?,
            };
        }
        if (data.len < 32) { return ReadObjError.UnexpectedEof; }
        return ParsedXcoffLoaderHeader {
            l_version: xcoffReadU32(data, 0)?,
            l_nsyms: xcoffReadU32(data, 4)?,
            l_nreloc: xcoffReadU32(data, 8)?,
            l_istlen: xcoffReadU32(data, 12)?,
            l_nimpid: xcoffReadU32(data, 16)?,
            l_impoff: (xcoffReadU32(data, 20)?) as u64,
            l_stlen: xcoffReadU32(data, 24)?,
            l_stoff: (xcoffReadU32(data, 28)?) as u64,
        };
    }
}
