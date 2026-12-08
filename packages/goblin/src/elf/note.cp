// goblin/src/elf/note.cp — ELF Note parsing (PT_NOTE / SHT_NOTE)

import { GoblinError } from "../error.cp";
import { Endian, greadU32, preadSlice, checkedAdd } from "../container.cp";

pub const SIZEOF_NHDR: usize = 12;

// Standard core note types
pub const NT_PRSTATUS: u32 = 1;
pub const NT_FPREGSET: u32 = 2;
pub const NT_PRPSINFO: u32 = 3;
pub const NT_PRXREG: u32 = 4;
pub const NT_TASKSTRUCT: u32 = 4;
pub const NT_PLATFORM: u32 = 5;
pub const NT_AUXV: u32 = 6;
pub const NT_GWINDOWS: u32 = 7;
pub const NT_ASRS: u32 = 8;
pub const NT_PSTATUS: u32 = 10;
pub const NT_PSINFO: u32 = 13;
pub const NT_PRCRED: u32 = 14;
pub const NT_UTSNAME: u32 = 15;
pub const NT_LWPSTATUS: u32 = 16;
pub const NT_LWPSINFO: u32 = 17;
pub const NT_PRFPXREG: u32 = 20;
pub const NT_SIGINFO: u32 = 0x53494749;
pub const NT_FILE: u32 = 0x46494c45;
pub const NT_PRXFPREG: u32 = 0x46e62b7f;

// GNU note types
pub const NT_GNU_ABI_TAG: u32 = 1;
pub const NT_GNU_HWCAP: u32 = 2;
pub const NT_GNU_BUILD_ID: u32 = 3;
pub const NT_GNU_GOLD_VERSION: u32 = 4;
pub const NT_GNU_PROPERTY_TYPE_0: u32 = 5;

// GNU ABI OS values
pub const ELF_NOTE_OS_LINUX: u32 = 0;
pub const ELF_NOTE_OS_GNU: u32 = 1;
pub const ELF_NOTE_OS_SOLARIS2: u32 = 2;
pub const ELF_NOTE_OS_FREEBSD: u32 = 3;

pub fn noteTypeToStr(n_type: u32): []const u8 {
    switch (n_type) {
        NT_GNU_ABI_TAG => return "NT_GNU_ABI_TAG",
        NT_GNU_HWCAP => return "NT_GNU_HWCAP",
        NT_GNU_BUILD_ID => return "NT_GNU_BUILD_ID",
        NT_GNU_GOLD_VERSION => return "NT_GNU_GOLD_VERSION",
        NT_GNU_PROPERTY_TYPE_0 => return "NT_GNU_PROPERTY_TYPE_0",
        NT_AUXV => return "NT_AUXV",
        NT_FILE => return "NT_FILE",
        NT_SIGINFO => return "NT_SIGINFO",
        else => return "UNKNOWN_NT",
    }
}

pub struct Nhdr32 {
    pub n_namesz: u32;
    pub n_descsz: u32;
    pub n_type: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Nhdr32 {
        const n_namesz = try greadU32(bytes, offset, endian);
        const n_descsz = try greadU32(bytes, offset, endian);
        const n_type = try greadU32(bytes, offset, endian);
        return Nhdr32{ n_namesz: n_namesz, n_descsz: n_descsz, n_type: n_type };
    }
}

pub struct Nhdr64 {
    pub n_namesz: u32;
    pub n_descsz: u32;
    pub n_type: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Nhdr64 {
        const n_namesz = try greadU32(bytes, offset, endian);
        const n_descsz = try greadU32(bytes, offset, endian);
        const n_type = try greadU32(bytes, offset, endian);
        return Nhdr64{ n_namesz: n_namesz, n_descsz: n_descsz, n_type: n_type };
    }
}

pub struct Note {
    pub n_type: u32;
    pub name: []const u8;
    pub desc: []const u8;

    pub fn typeStr(): []const u8 {
        return noteTypeToStr(_.n_type);
    }

    pub fn nameWithoutNull(): []const u8 {
        if (_.name.len > 0 and _.name[_.name.len - 1] == 0) {
            return _.name[0 .. _.name.len - 1];
        }
        return _.name;
    }
}

fn alignUp(val: usize, alignment: usize): usize {
    if (alignment <= 1) return val;
    const rem = val % alignment;
    if (rem == 0) return val;
    return val + (alignment - rem);
}

/// Iterator over notes in a PT_NOTE segment or SHT_NOTE section.
pub struct NoteIterator {
    pub data: []const u8;
    pub offset: usize;
    pub alignment: usize;
    pub endian: Endian;

    pub static fn init(data: []const u8, alignment: usize, endian: Endian): NoteIterator {
        const eff_align: usize = if (alignment == 8) 8 else 4;
        return NoteIterator{
            data: data,
            offset: 0,
            alignment: eff_align,
            endian: endian,
        };
    }

    pub fn next(*_): !(Note?) {
        if (_.offset + SIZEOF_NHDR > _.data.len) return null;
        let cur: usize = _.offset + 0;
        const n_namesz = try greadU32(_.data, *cur, _.endian);
        const n_descsz = try greadU32(_.data, *cur, _.endian);
        const n_type = try greadU32(_.data, *cur, _.endian);

        const name_len: usize = @as(usize, n_namesz);
        const desc_len: usize = @as(usize, n_descsz);

        const name_end = try checkedAdd(cur, name_len);
        if (name_end > _.data.len) return GoblinError.BufferTooShort;
        const name_slice = _.data[cur..name_end];

        const desc_start = alignUp(name_end, _.alignment);
        const desc_end = try checkedAdd(desc_start, desc_len);
        if (desc_end > _.data.len) return GoblinError.BufferTooShort;
        const desc_slice = _.data[desc_start..desc_end];

        _.offset = alignUp(desc_end, _.alignment);
        return Note{
            n_type: n_type,
            name: name_slice,
            desc: desc_slice,
        };
    }
}
