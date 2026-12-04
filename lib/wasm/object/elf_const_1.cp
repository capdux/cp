// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 1 mirroring `object::elf`.

const FEATURE_OBJECT_ELF: bool = true;

/// File identification bytes stored in `Ident::magic`.
pub const ELFMAG: [4]u8 = [0x7f, 0x45, 0x4C, 0x46];

/// Invalid class.
pub const ELFCLASSNONE: u8 = 0;

/// 32-bit object.
pub const ELFCLASS32: u8 = 1;

/// 64-bit object.
pub const ELFCLASS64: u8 = 2;

/// Invalid data encoding.
pub const ELFDATANONE: u8 = 0;

/// 2's complement, little endian.
pub const ELFDATA2LSB: u8 = 1;

/// 2's complement, big endian.
pub const ELFDATA2MSB: u8 = 2;

/// UNIX System V ABI.
pub const ELFOSABI_NONE: u8 = 0;

/// UNIX System V ABI.
///
/// Alias.
pub const ELFOSABI_SYSV: u8 = 0;

/// HP-UX.
pub const ELFOSABI_HPUX: u8 = 1;

/// NetBSD.
pub const ELFOSABI_NETBSD: u8 = 2;

/// Object uses GNU ELF extensions.
pub const ELFOSABI_GNU: u8 = 3;

/// Object uses GNU ELF extensions.
///
/// Compatibility alias.
pub const ELFOSABI_LINUX: u8 = ELFOSABI_GNU;

/// GNU/Hurd.
pub const ELFOSABI_HURD: u8 = 4;

/// Sun Solaris.
pub const ELFOSABI_SOLARIS: u8 = 6;

/// IBM AIX.
pub const ELFOSABI_AIX: u8 = 7;

/// SGI Irix.
pub const ELFOSABI_IRIX: u8 = 8;

/// FreeBSD.
pub const ELFOSABI_FREEBSD: u8 = 9;

/// Compaq TRU64 UNIX.
pub const ELFOSABI_TRU64: u8 = 10;

/// Novell Modesto.
pub const ELFOSABI_MODESTO: u8 = 11;

/// OpenBSD.
pub const ELFOSABI_OPENBSD: u8 = 12;

/// OpenVMS.
pub const ELFOSABI_OPENVMS: u8 = 13;

/// Hewlett-Packard Non-Stop Kernel.
pub const ELFOSABI_NSK: u8 = 14;

/// AROS
pub const ELFOSABI_AROS: u8 = 15;

/// FenixOS
pub const ELFOSABI_FENIXOS: u8 = 16;

/// Nuxi CloudABI
pub const ELFOSABI_CLOUDABI: u8 = 17;

/// ARM EABI.
pub const ELFOSABI_ARM_AEABI: u8 = 64;

/// ARM.
pub const ELFOSABI_ARM: u8 = 97;

/// Standalone (embedded) application.
pub const ELFOSABI_STANDALONE: u8 = 255;

/// No file type.
pub const ET_NONE: u16 = 0;

/// Relocatable file.
pub const ET_REL: u16 = 1;

/// Executable file.
pub const ET_EXEC: u16 = 2;

/// Shared object file.
pub const ET_DYN: u16 = 3;

/// Core file.
pub const ET_CORE: u16 = 4;

/// OS-specific range start.
pub const ET_LOOS: u16 = 0xfe00;

/// OS-specific range end.
pub const ET_HIOS: u16 = 0xfeff;

/// Processor-specific range start.
pub const ET_LOPROC: u16 = 0xff00;

/// Processor-specific range end.
pub const ET_HIPROC: u16 = 0xffff;

/// No machine
pub const EM_NONE: u16 = 0;

/// AT&T WE 32100
pub const EM_M32: u16 = 1;

/// SUN SPARC
pub const EM_SPARC: u16 = 2;

/// Intel 80386
pub const EM_386: u16 = 3;

/// Motorola m68k family
pub const EM_68K: u16 = 4;

/// Motorola m88k family
pub const EM_88K: u16 = 5;

/// Intel MCU
pub const EM_IAMCU: u16 = 6;

/// Intel 80860
pub const EM_860: u16 = 7;

/// MIPS R3000 big-endian
pub const EM_MIPS: u16 = 8;

/// IBM System/370
pub const EM_S370: u16 = 9;

/// MIPS R3000 little-endian
pub const EM_MIPS_RS3_LE: u16 = 10;

/// HPPA
pub const EM_PARISC: u16 = 15;

/// Fujitsu VPP500
pub const EM_VPP500: u16 = 17;

/// Sun's "v8plus"
pub const EM_SPARC32PLUS: u16 = 18;

/// Intel 80960
pub const EM_960: u16 = 19;

/// PowerPC
pub const EM_PPC: u16 = 20;

/// PowerPC 64-bit
pub const EM_PPC64: u16 = 21;

/// IBM S390
pub const EM_S390: u16 = 22;

/// IBM SPU/SPC
pub const EM_SPU: u16 = 23;

/// NEC V800 series
pub const EM_V800: u16 = 36;

/// Fujitsu FR20
pub const EM_FR20: u16 = 37;

/// TRW RH-32
pub const EM_RH32: u16 = 38;

/// Motorola RCE
pub const EM_RCE: u16 = 39;

/// ARM
pub const EM_ARM: u16 = 40;

/// Digital Alpha
pub const EM_FAKE_ALPHA: u16 = 41;

/// Hitachi SH
pub const EM_SH: u16 = 42;

/// SPARC v9 64-bit
pub const EM_SPARCV9: u16 = 43;

/// Siemens Tricore
pub const EM_TRICORE: u16 = 44;

/// Argonaut RISC Core
pub const EM_ARC: u16 = 45;

/// Hitachi H8/300
pub const EM_H8_300: u16 = 46;

/// Hitachi H8/300H
pub const EM_H8_300H: u16 = 47;

/// Hitachi H8S
pub const EM_H8S: u16 = 48;

/// Hitachi H8/500
pub const EM_H8_500: u16 = 49;

/// Intel Merced
pub const EM_IA_64: u16 = 50;

/// Stanford MIPS-X
pub const EM_MIPS_X: u16 = 51;

/// Motorola Coldfire
pub const EM_COLDFIRE: u16 = 52;

/// Motorola M68HC12
pub const EM_68HC12: u16 = 53;

/// Fujitsu MMA Multimedia Accelerator
pub const EM_MMA: u16 = 54;

/// Siemens PCP
pub const EM_PCP: u16 = 55;

/// Sony nCPU embeeded RISC
pub const EM_NCPU: u16 = 56;

/// Denso NDR1 microprocessor
pub const EM_NDR1: u16 = 57;

/// Motorola Start*Core processor
pub const EM_STARCORE: u16 = 58;

/// Toyota ME16 processor
pub const EM_ME16: u16 = 59;

/// STMicroelectronic ST100 processor
pub const EM_ST100: u16 = 60;

/// Advanced Logic Corp. Tinyj emb.fam
pub const EM_TINYJ: u16 = 61;

/// AMD x86-64 architecture
pub const EM_X86_64: u16 = 62;

/// Sony DSP Processor
pub const EM_PDSP: u16 = 63;

/// Digital PDP-10
pub const EM_PDP10: u16 = 64;

/// Digital PDP-11
pub const EM_PDP11: u16 = 65;

/// Siemens FX66 microcontroller
pub const EM_FX66: u16 = 66;

/// STMicroelectronics ST9+ 8/16 mc
pub const EM_ST9PLUS: u16 = 67;

/// STmicroelectronics ST7 8 bit mc
pub const EM_ST7: u16 = 68;

/// Motorola MC68HC16 microcontroller
pub const EM_68HC16: u16 = 69;

/// Motorola MC68HC11 microcontroller
pub const EM_68HC11: u16 = 70;

/// Motorola MC68HC08 microcontroller
pub const EM_68HC08: u16 = 71;

/// Motorola MC68HC05 microcontroller
pub const EM_68HC05: u16 = 72;

/// Silicon Graphics SVx
pub const EM_SVX: u16 = 73;

/// STMicroelectronics ST19 8 bit mc
pub const EM_ST19: u16 = 74;

/// Digital VAX
pub const EM_VAX: u16 = 75;

/// Axis Communications 32-bit emb.proc
pub const EM_CRIS: u16 = 76;

/// Infineon Technologies 32-bit emb.proc
pub const EM_JAVELIN: u16 = 77;

/// Element 14 64-bit DSP Processor
pub const EM_FIREPATH: u16 = 78;

/// LSI Logic 16-bit DSP Processor
pub const EM_ZSP: u16 = 79;

/// Donald Knuth's educational 64-bit proc
pub const EM_MMIX: u16 = 80;

/// Harvard University machine-independent object files
pub const EM_HUANY: u16 = 81;

/// SiTera Prism
pub const EM_PRISM: u16 = 82;

/// Atmel AVR 8-bit microcontroller
pub const EM_AVR: u16 = 83;

/// Fujitsu FR30
pub const EM_FR30: u16 = 84;

/// Mitsubishi D10V
pub const EM_D10V: u16 = 85;

/// Mitsubishi D30V
pub const EM_D30V: u16 = 86;

/// NEC v850
pub const EM_V850: u16 = 87;

/// Mitsubishi M32R
pub const EM_M32R: u16 = 88;

/// Matsushita MN10300
pub const EM_MN10300: u16 = 89;

/// Matsushita MN10200
pub const EM_MN10200: u16 = 90;

/// picoJava
pub const EM_PJ: u16 = 91;

/// OpenRISC 32-bit embedded processor
pub const EM_OPENRISC: u16 = 92;

/// ARC International ARCompact
pub const EM_ARC_COMPACT: u16 = 93;

/// Tensilica Xtensa Architecture
pub const EM_XTENSA: u16 = 94;

/// Alphamosaic VideoCore
pub const EM_VIDEOCORE: u16 = 95;

/// Thompson Multimedia General Purpose Proc
pub const EM_TMM_GPP: u16 = 96;

/// National Semi. 32000
pub const EM_NS32K: u16 = 97;

/// Tenor Network TPC
pub const EM_TPC: u16 = 98;

/// Trebia SNP 1000
pub const EM_SNP1K: u16 = 99;

/// STMicroelectronics ST200
pub const EM_ST200: u16 = 100;

/// Ubicom IP2xxx
pub const EM_IP2K: u16 = 101;

/// MAX processor
pub const EM_MAX: u16 = 102;

/// National Semi. CompactRISC
pub const EM_CR: u16 = 103;

/// Fujitsu F2MC16
pub const EM_F2MC16: u16 = 104;

/// Texas Instruments msp430
pub const EM_MSP430: u16 = 105;

/// Analog Devices Blackfin DSP
pub const EM_BLACKFIN: u16 = 106;

/// Seiko Epson S1C33 family
pub const EM_SE_C33: u16 = 107;

/// Sharp embedded microprocessor
pub const EM_SEP: u16 = 108;

/// Arca RISC
pub const EM_ARCA: u16 = 109;

/// PKU-Unity & MPRC Peking Uni. mc series
pub const EM_UNICORE: u16 = 110;

/// eXcess configurable cpu
pub const EM_EXCESS: u16 = 111;

/// Icera Semi. Deep Execution Processor
pub const EM_DXP: u16 = 112;

/// Altera Nios II
pub const EM_ALTERA_NIOS2: u16 = 113;

/// National Semi. CompactRISC CRX
pub const EM_CRX: u16 = 114;

/// Motorola XGATE
pub const EM_XGATE: u16 = 115;

/// Infineon C16x/XC16x
pub const EM_C166: u16 = 116;

/// Renesas M16C
pub const EM_M16C: u16 = 117;

/// Microchip Technology dsPIC30F
pub const EM_DSPIC30F: u16 = 118;

/// Freescale Communication Engine RISC
pub const EM_CE: u16 = 119;

/// Renesas M32C
pub const EM_M32C: u16 = 120;

/// Altium TSK3000
pub const EM_TSK3000: u16 = 131;

/// Freescale RS08
pub const EM_RS08: u16 = 132;

/// Analog Devices SHARC family
pub const EM_SHARC: u16 = 133;

/// Cyan Technology eCOG2
pub const EM_ECOG2: u16 = 134;

/// Sunplus S+core7 RISC
pub const EM_SCORE7: u16 = 135;

/// New Japan Radio (NJR) 24-bit DSP
pub const EM_DSP24: u16 = 136;

/// Broadcom VideoCore III
pub const EM_VIDEOCORE3: u16 = 137;

/// RISC for Lattice FPGA
pub const EM_LATTICEMICO32: u16 = 138;

/// Seiko Epson C17
pub const EM_SE_C17: u16 = 139;

/// Texas Instruments TMS320C6000 DSP
pub const EM_TI_C6000: u16 = 140;

/// Texas Instruments TMS320C2000 DSP
pub const EM_TI_C2000: u16 = 141;

/// Texas Instruments TMS320C55x DSP
pub const EM_TI_C5500: u16 = 142;

/// Texas Instruments App. Specific RISC
pub const EM_TI_ARP32: u16 = 143;

/// Texas Instruments Prog. Realtime Unit
pub const EM_TI_PRU: u16 = 144;

/// STMicroelectronics 64bit VLIW DSP
pub const EM_MMDSP_PLUS: u16 = 160;

/// Cypress M8C
pub const EM_CYPRESS_M8C: u16 = 161;

/// Renesas R32C
pub const EM_R32C: u16 = 162;

/// NXP Semi. TriMedia
pub const EM_TRIMEDIA: u16 = 163;

/// QUALCOMM Hexagon
pub const EM_HEXAGON: u16 = 164;

/// Intel 8051 and variants
pub const EM_8051: u16 = 165;

/// STMicroelectronics STxP7x
pub const EM_STXP7X: u16 = 166;

/// Andes Tech. compact code emb. RISC
pub const EM_NDS32: u16 = 167;

/// Cyan Technology eCOG1X
pub const EM_ECOG1X: u16 = 168;

/// Dallas Semi. MAXQ30 mc
pub const EM_MAXQ30: u16 = 169;

/// New Japan Radio (NJR) 16-bit DSP
pub const EM_XIMO16: u16 = 170;

/// M2000 Reconfigurable RISC
pub const EM_MANIK: u16 = 171;

/// Cray NV2 vector architecture
pub const EM_CRAYNV2: u16 = 172;

/// Renesas RX
pub const EM_RX: u16 = 173;

/// Imagination Tech. META
pub const EM_METAG: u16 = 174;

/// MCST Elbrus
pub const EM_MCST_ELBRUS: u16 = 175;

/// Cyan Technology eCOG16
pub const EM_ECOG16: u16 = 176;

/// National Semi. CompactRISC CR16
pub const EM_CR16: u16 = 177;

/// Freescale Extended Time Processing Unit
pub const EM_ETPU: u16 = 178;

/// Infineon Tech. SLE9X
pub const EM_SLE9X: u16 = 179;

/// Intel L10M
pub const EM_L10M: u16 = 180;

/// Intel K10M
pub const EM_K10M: u16 = 181;

/// ARM AARCH64
pub const EM_AARCH64: u16 = 183;

/// Amtel 32-bit microprocessor
pub const EM_AVR32: u16 = 185;

/// STMicroelectronics STM8
pub const EM_STM8: u16 = 186;

/// Tileta TILE64
pub const EM_TILE64: u16 = 187;

/// Tilera TILEPro
pub const EM_TILEPRO: u16 = 188;

/// Xilinx MicroBlaze
pub const EM_MICROBLAZE: u16 = 189;

/// NVIDIA CUDA
pub const EM_CUDA: u16 = 190;

/// Tilera TILE-Gx
pub const EM_TILEGX: u16 = 191;

/// CloudShield
pub const EM_CLOUDSHIELD: u16 = 192;

/// KIPO-KAIST Core-A 1st gen.
pub const EM_COREA_1ST: u16 = 193;

/// KIPO-KAIST Core-A 2nd gen.
pub const EM_COREA_2ND: u16 = 194;

/// Synopsys ARCompact V2
pub const EM_ARC_COMPACT2: u16 = 195;

/// Open8 RISC
pub const EM_OPEN8: u16 = 196;

/// Renesas RL78
pub const EM_RL78: u16 = 197;

/// Broadcom VideoCore V
pub const EM_VIDEOCORE5: u16 = 198;

/// Renesas 78KOR
pub const EM_78KOR: u16 = 199;

/// Freescale 56800EX DSC
pub const EM_56800EX: u16 = 200;

/// Beyond BA1
pub const EM_BA1: u16 = 201;

/// Beyond BA2
pub const EM_BA2: u16 = 202;

/// XMOS xCORE
pub const EM_XCORE: u16 = 203;

/// Microchip 8-bit PIC(r)
pub const EM_MCHP_PIC: u16 = 204;

/// KM211 KM32
pub const EM_KM32: u16 = 210;

/// KM211 KMX32
pub const EM_KMX32: u16 = 211;

/// KM211 KMX16
pub const EM_EMX16: u16 = 212;

/// KM211 KMX8
pub const EM_EMX8: u16 = 213;

/// KM211 KVARC
pub const EM_KVARC: u16 = 214;

/// Paneve CDP
pub const EM_CDP: u16 = 215;

/// Cognitive Smart Memory Processor
pub const EM_COGE: u16 = 216;

/// Bluechip CoolEngine
pub const EM_COOL: u16 = 217;

/// Nanoradio Optimized RISC
pub const EM_NORC: u16 = 218;

/// CSR Kalimba
pub const EM_CSR_KALIMBA: u16 = 219;

/// Zilog Z80
pub const EM_Z80: u16 = 220;

/// Controls and Data Services VISIUMcore
pub const EM_VISIUM: u16 = 221;

/// FTDI Chip FT32
pub const EM_FT32: u16 = 222;

/// Moxie processor
pub const EM_MOXIE: u16 = 223;

/// AMD GPU
pub const EM_AMDGPU: u16 = 224;

/// RISC-V
pub const EM_RISCV: u16 = 243;

/// Linux BPF -- in-kernel virtual machine
pub const EM_BPF: u16 = 247;

/// C-SKY
pub const EM_CSKY: u16 = 252;

/// Loongson LoongArch
pub const EM_LOONGARCH: u16 = 258;

/// Solana Binary Format
pub const EM_SBF: u16 = 263;

/// Digital Alpha
pub const EM_ALPHA: u16 = 0x9026;

/// Invalid ELF version.
pub const EV_NONE: u8 = 0;

/// Current ELF version.
pub const EV_CURRENT: u8 = 1;

/// Undefined section.
pub const SHN_UNDEF: u16 = 0;

/// OS-specific range start.
/// Start of reserved section indices.
pub const SHN_LORESERVE: u16 = 0xff00;

/// Start of processor-specific section indices.
pub const SHN_LOPROC: u16 = 0xff00;

/// End of processor-specific section indices.
pub const SHN_HIPROC: u16 = 0xff1f;

/// Start of OS-specific section indices.
pub const SHN_LOOS: u16 = 0xff20;

/// End of OS-specific section indices.
pub const SHN_HIOS: u16 = 0xff3f;

/// Associated symbol is absolute.
pub const SHN_ABS: u16 = 0xfff1;

/// Associated symbol is common.
pub const SHN_COMMON: u16 = 0xfff2;

/// Section index is in the `SHT_SYMTAB_SHNDX` section.
pub const SHN_XINDEX: u16 = 0xffff;

/// End of reserved section indices.
pub const SHN_HIRESERVE: u16 = 0xffff;

/// Section header table entry is unused.
pub const SHT_NULL: u32 = 0;

/// Program data.
pub const SHT_PROGBITS: u32 = 1;

/// Symbol table.
pub const SHT_SYMTAB: u32 = 2;

/// String table.
pub const SHT_STRTAB: u32 = 3;

/// Relocation entries with explicit addends.
pub const SHT_RELA: u32 = 4;

/// Symbol hash table.
pub const SHT_HASH: u32 = 5;

/// Dynamic linking information.
pub const SHT_DYNAMIC: u32 = 6;

/// Notes.
pub const SHT_NOTE: u32 = 7;

/// Program space with no data (bss).
pub const SHT_NOBITS: u32 = 8;

/// Relocation entries without explicit addends.
pub const SHT_REL: u32 = 9;

/// Reserved section type.
pub const SHT_SHLIB: u32 = 10;

/// Dynamic linker symbol table.
pub const SHT_DYNSYM: u32 = 11;

/// Array of constructors.
pub const SHT_INIT_ARRAY: u32 = 14;

/// Array of destructors.
pub const SHT_FINI_ARRAY: u32 = 15;

/// Array of pre-constructors.
pub const SHT_PREINIT_ARRAY: u32 = 16;

/// Section group.
pub const SHT_GROUP: u32 = 17;

/// Extended section indices for a symbol table.
pub const SHT_SYMTAB_SHNDX: u32 = 18;

/// Relocation entries; only offsets.
pub const SHT_RELR: u32 = 19;

/// Experimental CREL relocations. LLVM will change the value and
/// break compatibility in the future.
pub const SHT_CREL: u32 = 0x40000014;

/// Start of OS-specific section types.
pub const SHT_LOOS: u32 = 0x6000_0000;

/// LLVM-style dependent libraries.
pub const SHT_LLVM_DEPENDENT_LIBRARIES: u32 = 0x6fff4c04;

/// GNU SFrame stack trace format.
pub const SHT_GNU_SFRAME: u32 = 0x6fff_fff4;

/// Object attributes.
pub const SHT_GNU_ATTRIBUTES: u32 = 0x6fff_fff5;

/// GNU-style hash table.
pub const SHT_GNU_HASH: u32 = 0x6fff_fff6;

/// Prelink library list
pub const SHT_GNU_LIBLIST: u32 = 0x6fff_fff7;

/// Checksum for DSO content.
pub const SHT_CHECKSUM: u32 = 0x6fff_fff8;

/// Sun-specific low bound.
pub const SHT_LOSUNW: u32 = 0x6fff_fffa;

pub const SHT_SUNW_move: u32 = 0x6fff_fffa;

pub const SHT_SUNW_COMDAT: u32 = 0x6fff_fffb;

pub const SHT_SUNW_syminfo: u32 = 0x6fff_fffc;

/// Version definition section.
pub const SHT_GNU_VERDEF: u32 = 0x6fff_fffd;

/// Version needs section.
pub const SHT_GNU_VERNEED: u32 = 0x6fff_fffe;

/// Version symbol table.
pub const SHT_GNU_VERSYM: u32 = 0x6fff_ffff;

/// Sun-specific high bound.
pub const SHT_HISUNW: u32 = 0x6fff_ffff;

/// End of OS-specific section types.
pub const SHT_HIOS: u32 = 0x6fff_ffff;

/// Start of processor-specific section types.
pub const SHT_LOPROC: u32 = 0x7000_0000;

/// End of processor-specific section types.
pub const SHT_HIPROC: u32 = 0x7fff_ffff;

/// Start of application-specific section types.
pub const SHT_LOUSER: u32 = 0x8000_0000;

/// End of application-specific section types.
pub const SHT_HIUSER: u32 = 0x8fff_ffff;

/// Section is writable.
pub const SHF_WRITE: u32 = 1 << 0;

/// Section occupies memory during execution.
pub const SHF_ALLOC: u32 = 1 << 1;

/// Section is executable.
pub const SHF_EXECINSTR: u32 = 1 << 2;

/// Section may be be merged to eliminate duplication.
pub const SHF_MERGE: u32 = 1 << 4;

/// Section contains nul-terminated strings.
pub const SHF_STRINGS: u32 = 1 << 5;

/// The `sh_info` field contains a section header table index.
pub const SHF_INFO_LINK: u32 = 1 << 6;

/// Section has special ordering requirements when combining sections.
pub const SHF_LINK_ORDER: u32 = 1 << 7;

/// Section requires special OS-specific handling.
pub const SHF_OS_NONCONFORMING: u32 = 1 << 8;

/// Section is a member of a group.
pub const SHF_GROUP: u32 = 1 << 9;

/// Section holds thread-local storage.
pub const SHF_TLS: u32 = 1 << 10;

/// Section is compressed.
///
/// Compressed sections begin with one of the `CompressionHeader*` headers.
pub const SHF_COMPRESSED: u32 = 1 << 11;

/// OS-specific section flags.
pub const SHF_MASKOS: u32 = 0x0ff0_0000;

/// Section should not be garbage collected by the linker.
pub const SHF_GNU_RETAIN: u32 = 1 << 21;

/// Mbind section.
pub const SHF_GNU_MBIND: u32 = 1 << 24;

/// Processor-specific section flags.
pub const SHF_MASKPROC: u32 = 0xf000_0000;

/// This section is excluded from the final executable or shared library.
pub const SHF_EXCLUDE: u32 = 0x8000_0000;

/// ZLIB/DEFLATE algorithm.
pub const ELFCOMPRESS_ZLIB: u32 = 1;

/// Zstandard algorithm.
pub const ELFCOMPRESS_ZSTD: u32 = 2;

/// Start of OS-specific compression types.
pub const ELFCOMPRESS_LOOS: u32 = 0x6000_0000;

/// End of OS-specific compression types.
pub const ELFCOMPRESS_HIOS: u32 = 0x6fff_ffff;

/// Start of processor-specific compression types.
pub const ELFCOMPRESS_LOPROC: u32 = 0x7000_0000;

/// End of processor-specific compression types.
pub const ELFCOMPRESS_HIPROC: u32 = 0x7fff_ffff;

/// Mark group as COMDAT.
pub const GRP_COMDAT: u32 = 1;

/// Symbol bound to self
pub const SYMINFO_BT_SELF: u16 = 0xffff;

/// Symbol bound to parent
pub const SYMINFO_BT_PARENT: u16 = 0xfffe;

/// Beginning of reserved entries
pub const SYMINFO_BT_LOWRESERVE: u16 = 0xff00;

/// Direct bound symbol
pub const SYMINFO_FLG_DIRECT: u16 = 0x0001;

/// Pass-thru symbol for translator
pub const SYMINFO_FLG_PASSTHRU: u16 = 0x0002;

/// Symbol is a copy-reloc
pub const SYMINFO_FLG_COPY: u16 = 0x0004;

/// Symbol bound to object to be lazy loaded
pub const SYMINFO_FLG_LAZYLOAD: u16 = 0x0008;

pub const SYMINFO_NONE: u16 = 0;

pub const SYMINFO_CURRENT: u16 = 1;

pub const SYMINFO_NUM: u16 = 2;

/// Local symbol.
pub const STB_LOCAL: u8 = 0;

/// Global symbol.
pub const STB_GLOBAL: u8 = 1;

/// Weak symbol.
pub const STB_WEAK: u8 = 2;

/// Start of OS-specific symbol binding.
pub const STB_LOOS: u8 = 10;

/// Unique symbol.
pub const STB_GNU_UNIQUE: u8 = 10;

/// End of OS-specific symbol binding.
pub const STB_HIOS: u8 = 12;

/// Start of processor-specific symbol binding.
pub const STB_LOPROC: u8 = 13;

/// End of processor-specific symbol binding.
pub const STB_HIPROC: u8 = 15;

/// Symbol type is unspecified.
pub const STT_NOTYPE: u8 = 0;

/// Symbol is a data object.
pub const STT_OBJECT: u8 = 1;

/// Symbol is a code object.
pub const STT_FUNC: u8 = 2;

/// Symbol is associated with a section.
pub const STT_SECTION: u8 = 3;

/// Symbol's name is a file name.
pub const STT_FILE: u8 = 4;

/// Symbol is a common data object.
pub const STT_COMMON: u8 = 5;

/// Symbol is a thread-local storage object.
pub const STT_TLS: u8 = 6;

/// Start of OS-specific symbol types.
pub const STT_LOOS: u8 = 10;

/// Symbol is an indirect code object.
pub const STT_GNU_IFUNC: u8 = 10;

/// End of OS-specific symbol types.
pub const STT_HIOS: u8 = 12;

/// Start of processor-specific symbol types.
pub const STT_LOPROC: u8 = 13;

/// End of processor-specific symbol types.
pub const STT_HIPROC: u8 = 15;

/// Default symbol visibility rules.
pub const STV_DEFAULT: u8 = 0;

/// Processor specific hidden class.
pub const STV_INTERNAL: u8 = 1;

/// Symbol is not visible to other components.
pub const STV_HIDDEN: u8 = 2;

/// Symbol is visible to other components, but is not preemptible.
pub const STV_PROTECTED: u8 = 3;

/// Special value for `FileHeader*::e_phnum`.
///
/// This indicates that the real number of program headers is too large to fit into e_phnum.
/// Instead the real value is in the field `sh_info` of section 0.
pub const PN_XNUM: u16 = 0xffff;

/// Program header table entry is unused.
pub const PT_NULL: u32 = 0;

/// Loadable program segment.
pub const PT_LOAD: u32 = 1;

/// Dynamic linking information.
pub const PT_DYNAMIC: u32 = 2;

/// Program interpreter.
pub const PT_INTERP: u32 = 3;

/// Auxiliary information.
pub const PT_NOTE: u32 = 4;

/// Reserved.
pub const PT_SHLIB: u32 = 5;

/// Segment contains the program header table.
pub const PT_PHDR: u32 = 6;

/// Thread-local storage segment.
pub const PT_TLS: u32 = 7;

/// Start of OS-specific segment types.
pub const PT_LOOS: u32 = 0x6000_0000;

/// GCC `.eh_frame_hdr` segment.
pub const PT_GNU_EH_FRAME: u32 = 0x6474_e550;

/// Indicates stack executability.
pub const PT_GNU_STACK: u32 = 0x6474_e551;

/// Read-only after relocation.
pub const PT_GNU_RELRO: u32 = 0x6474_e552;

/// Segment containing `.note.gnu.property` section.
pub const PT_GNU_PROPERTY: u32 = 0x6474_e553;

/// GNU SFrame stack trace format.
pub const PT_GNU_SFRAME: u32 = 0x6474_e554;

/// End of OS-specific segment types.
pub const PT_HIOS: u32 = 0x6fff_ffff;

/// Start of processor-specific segment types.
pub const PT_LOPROC: u32 = 0x7000_0000;

/// End of processor-specific segment types.
pub const PT_HIPROC: u32 = 0x7fff_ffff;

/// Segment is executable.
pub const PF_X: u32 = 1 << 0;

/// Segment is writable.
pub const PF_W: u32 = 1 << 1;

/// Segment is readable.
pub const PF_R: u32 = 1 << 2;

/// OS-specific segment flags.
pub const PF_MASKOS: u32 = 0x0ff0_0000;

/// Processor-specific segment flags.
pub const PF_MASKPROC: u32 = 0xf000_0000;

/// Note name for core files.
pub const ELF_NOTE_CORE: string = "CORE";

/// Note name for linux core files.
///
/// Notes in linux core files may also use `ELF_NOTE_CORE`.
pub const ELF_NOTE_LINUX: string = "LINUX";

/// Contains copy of prstatus struct.
pub const NT_PRSTATUS: u32 = 1;

/// Contains copy of fpregset struct.
pub const NT_PRFPREG: u32 = 2;

/// Contains copy of fpregset struct.
pub const NT_FPREGSET: u32 = 2;

/// Contains copy of prpsinfo struct.
pub const NT_PRPSINFO: u32 = 3;

/// Contains copy of prxregset struct.
pub const NT_PRXREG: u32 = 4;

/// Contains copy of task structure.
pub const NT_TASKSTRUCT: u32 = 4;

/// String from sysinfo(SI_PLATFORM).
pub const NT_PLATFORM: u32 = 5;

/// Contains copy of auxv array.
pub const NT_AUXV: u32 = 6;

/// Contains copy of gwindows struct.
pub const NT_GWINDOWS: u32 = 7;

/// Contains copy of asrset struct.
pub const NT_ASRS: u32 = 8;

/// Contains copy of pstatus struct.
pub const NT_PSTATUS: u32 = 10;

/// Contains copy of psinfo struct.
pub const NT_PSINFO: u32 = 13;

/// Contains copy of prcred struct.
pub const NT_PRCRED: u32 = 14;

/// Contains copy of utsname struct.
pub const NT_UTSNAME: u32 = 15;

/// Contains copy of lwpstatus struct.
pub const NT_LWPSTATUS: u32 = 16;

/// Contains copy of lwpinfo struct.
pub const NT_LWPSINFO: u32 = 17;

/// Contains copy of fprxregset struct.
pub const NT_PRFPXREG: u32 = 20;

/// Contains copy of siginfo_t, size might increase.
pub const NT_SIGINFO: u32 = 0x5349_4749;

/// Contains information about mapped files.
pub const NT_FILE: u32 = 0x4649_4c45;

/// Contains copy of user_fxsr_struct.
pub const NT_PRXFPREG: u32 = 0x46e6_2b7f;

/// PowerPC Altivec/VMX registers.
pub const NT_PPC_VMX: u32 = 0x100;

/// PowerPC SPE/EVR registers.
pub const NT_PPC_SPE: u32 = 0x101;

/// PowerPC VSX registers.
pub const NT_PPC_VSX: u32 = 0x102;

/// Target Address Register.
pub const NT_PPC_TAR: u32 = 0x103;

/// Program Priority Register.
pub const NT_PPC_PPR: u32 = 0x104;

/// Data Stream Control Register.
pub const NT_PPC_DSCR: u32 = 0x105;

/// Event Based Branch Registers.
pub const NT_PPC_EBB: u32 = 0x106;

/// Performance Monitor Registers.
pub const NT_PPC_PMU: u32 = 0x107;

/// TM checkpointed GPR Registers.
pub const NT_PPC_TM_CGPR: u32 = 0x108;

/// TM checkpointed FPR Registers.
pub const NT_PPC_TM_CFPR: u32 = 0x109;

/// TM checkpointed VMX Registers.
pub const NT_PPC_TM_CVMX: u32 = 0x10a;

/// TM checkpointed VSX Registers.
pub const NT_PPC_TM_CVSX: u32 = 0x10b;

/// TM Special Purpose Registers.
pub const NT_PPC_TM_SPR: u32 = 0x10c;

/// TM checkpointed Target Address Register.
pub const NT_PPC_TM_CTAR: u32 = 0x10d;

/// TM checkpointed Program Priority Register.
pub const NT_PPC_TM_CPPR: u32 = 0x10e;

/// TM checkpointed Data Stream Control Register.
pub const NT_PPC_TM_CDSCR: u32 = 0x10f;

/// Memory Protection Keys registers.
pub const NT_PPC_PKEY: u32 = 0x110;

/// i386 TLS slots (struct user_desc).
pub const NT_386_TLS: u32 = 0x200;

/// x86 io permission bitmap (1=deny).
pub const NT_386_IOPERM: u32 = 0x201;

/// x86 extended state using xsave.
pub const NT_X86_XSTATE: u32 = 0x202;

/// s390 upper register halves.
pub const NT_S390_HIGH_GPRS: u32 = 0x300;

/// s390 timer register.
pub const NT_S390_TIMER: u32 = 0x301;

/// s390 TOD clock comparator register.
pub const NT_S390_TODCMP: u32 = 0x302;

/// s390 TOD programmable register.
pub const NT_S390_TODPREG: u32 = 0x303;

/// s390 control registers.
pub const NT_S390_CTRS: u32 = 0x304;

/// s390 prefix register.
pub const NT_S390_PREFIX: u32 = 0x305;

/// s390 breaking event address.
pub const NT_S390_LAST_BREAK: u32 = 0x306;

/// s390 system call restart data.
pub const NT_S390_SYSTEM_CALL: u32 = 0x307;

/// s390 transaction diagnostic block.
pub const NT_S390_TDB: u32 = 0x308;

/// s390 vector registers 0-15 upper half.
pub const NT_S390_VXRS_LOW: u32 = 0x309;

/// s390 vector registers 16-31.
pub const NT_S390_VXRS_HIGH: u32 = 0x30a;

/// s390 guarded storage registers.
pub const NT_S390_GS_CB: u32 = 0x30b;

/// s390 guarded storage broadcast control block.
pub const NT_S390_GS_BC: u32 = 0x30c;

/// s390 runtime instrumentation.
pub const NT_S390_RI_CB: u32 = 0x30d;
