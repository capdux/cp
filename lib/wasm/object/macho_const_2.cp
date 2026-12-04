// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O format constants part 2 mirroring `object::macho`.

const FEATURE_OBJECT_MACHO: bool = true;

pub const PPC_RELOC_LO14_SECTDIFF: u8 = 14;

/// like PPC_RELOC_SECTDIFF, but the symbol referenced was local.
pub const PPC_RELOC_LOCAL_SECTDIFF: u8 = 15;

/// for absolute addresses
pub const X86_64_RELOC_UNSIGNED: u8 = 0;

/// for signed 32-bit displacement
pub const X86_64_RELOC_SIGNED: u8 = 1;

/// a CALL/JMP instruction with 32-bit displacement
pub const X86_64_RELOC_BRANCH: u8 = 2;

/// a MOVQ load of a GOT entry
pub const X86_64_RELOC_GOT_LOAD: u8 = 3;

/// other GOT references
pub const X86_64_RELOC_GOT: u8 = 4;

/// must be followed by a X86_64_RELOC_UNSIGNED
pub const X86_64_RELOC_SUBTRACTOR: u8 = 5;

/// for signed 32-bit displacement with a -1 addend
pub const X86_64_RELOC_SIGNED_1: u8 = 6;

/// for signed 32-bit displacement with a -2 addend
pub const X86_64_RELOC_SIGNED_2: u8 = 7;

/// for signed 32-bit displacement with a -4 addend
pub const X86_64_RELOC_SIGNED_4: u8 = 8;

/// for thread local variables
pub const X86_64_RELOC_TLV: u8 = 9;
