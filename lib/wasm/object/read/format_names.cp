// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete ELF, Mach-O, and XCOFF format metadata name formatters
// (machine types, section types, program headers, dynamic tags, load commands,
// Mach-O & XCOFF relocations) mirroring `object::read`.

const FEATURE_OBJECT_FORMAT_NAMES: bool = true;

/// Return the canonical ELF `EM_*` machine name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn elfMachineName(val: u16): string {
    match (val) {
        0 => { return "EM_NONE"; }
        1 => { return "EM_M32"; }
        2 => { return "EM_SPARC"; }
        3 => { return "EM_386"; }
        4 => { return "EM_68K"; }
        5 => { return "EM_88K"; }
        6 => { return "EM_IAMCU"; }
        7 => { return "EM_860"; }
        8 => { return "EM_MIPS"; }
        9 => { return "EM_S370"; }
        10 => { return "EM_MIPS_RS3_LE"; }
        15 => { return "EM_PARISC"; }
        17 => { return "EM_VPP500"; }
        18 => { return "EM_SPARC32PLUS"; }
        19 => { return "EM_960"; }
        20 => { return "EM_PPC"; }
        21 => { return "EM_PPC64"; }
        22 => { return "EM_S390"; }
        23 => { return "EM_SPU"; }
        36 => { return "EM_V800"; }
        37 => { return "EM_FR20"; }
        38 => { return "EM_RH32"; }
        39 => { return "EM_RCE"; }
        40 => { return "EM_ARM"; }
        41 => { return "EM_FAKE_ALPHA"; }
        42 => { return "EM_SH"; }
        43 => { return "EM_SPARCV9"; }
        44 => { return "EM_TRICORE"; }
        45 => { return "EM_ARC"; }
        46 => { return "EM_H8_300"; }
        47 => { return "EM_H8_300H"; }
        48 => { return "EM_H8S"; }
        49 => { return "EM_H8_500"; }
        50 => { return "EM_IA_64"; }
        51 => { return "EM_MIPS_X"; }
        52 => { return "EM_COLDFIRE"; }
        53 => { return "EM_68HC12"; }
        54 => { return "EM_MMA"; }
        55 => { return "EM_PCP"; }
        56 => { return "EM_NCPU"; }
        57 => { return "EM_NDR1"; }
        58 => { return "EM_STARCORE"; }
        59 => { return "EM_ME16"; }
        60 => { return "EM_ST100"; }
        61 => { return "EM_TINYJ"; }
        62 => { return "EM_X86_64"; }
        63 => { return "EM_PDSP"; }
        64 => { return "EM_PDP10"; }
        65 => { return "EM_PDP11"; }
        66 => { return "EM_FX66"; }
        67 => { return "EM_ST9PLUS"; }
        68 => { return "EM_ST7"; }
        69 => { return "EM_68HC16"; }
        70 => { return "EM_68HC11"; }
        71 => { return "EM_68HC08"; }
        72 => { return "EM_68HC05"; }
        73 => { return "EM_SVX"; }
        74 => { return "EM_ST19"; }
        75 => { return "EM_VAX"; }
        76 => { return "EM_CRIS"; }
        77 => { return "EM_JAVELIN"; }
        78 => { return "EM_FIREPATH"; }
        79 => { return "EM_ZSP"; }
        80 => { return "EM_MMIX"; }
        81 => { return "EM_HUANY"; }
        82 => { return "EM_PRISM"; }
        83 => { return "EM_AVR"; }
        84 => { return "EM_FR30"; }
        85 => { return "EM_D10V"; }
        86 => { return "EM_D30V"; }
        87 => { return "EM_V850"; }
        88 => { return "EM_M32R"; }
        89 => { return "EM_MN10300"; }
        90 => { return "EM_MN10200"; }
        91 => { return "EM_PJ"; }
        92 => { return "EM_OPENRISC"; }
        93 => { return "EM_ARC_COMPACT"; }
        94 => { return "EM_XTENSA"; }
        95 => { return "EM_VIDEOCORE"; }
        96 => { return "EM_TMM_GPP"; }
        97 => { return "EM_NS32K"; }
        98 => { return "EM_TPC"; }
        99 => { return "EM_SNP1K"; }
        100 => { return "EM_ST200"; }
        101 => { return "EM_IP2K"; }
        102 => { return "EM_MAX"; }
        103 => { return "EM_CR"; }
        104 => { return "EM_F2MC16"; }
        105 => { return "EM_MSP430"; }
        106 => { return "EM_BLACKFIN"; }
        107 => { return "EM_SE_C33"; }
        108 => { return "EM_SEP"; }
        109 => { return "EM_ARCA"; }
        110 => { return "EM_UNICORE"; }
        111 => { return "EM_EXCESS"; }
        112 => { return "EM_DXP"; }
        113 => { return "EM_ALTERA_NIOS2"; }
        114 => { return "EM_CRX"; }
        115 => { return "EM_XGATE"; }
        116 => { return "EM_C166"; }
        117 => { return "EM_M16C"; }
        118 => { return "EM_DSPIC30F"; }
        119 => { return "EM_CE"; }
        120 => { return "EM_M32C"; }
        131 => { return "EM_TSK3000"; }
        132 => { return "EM_RS08"; }
        133 => { return "EM_SHARC"; }
        134 => { return "EM_ECOG2"; }
        135 => { return "EM_SCORE7"; }
        136 => { return "EM_DSP24"; }
        137 => { return "EM_VIDEOCORE3"; }
        138 => { return "EM_LATTICEMICO32"; }
        139 => { return "EM_SE_C17"; }
        140 => { return "EM_TI_C6000"; }
        141 => { return "EM_TI_C2000"; }
        142 => { return "EM_TI_C5500"; }
        143 => { return "EM_TI_ARP32"; }
        144 => { return "EM_TI_PRU"; }
        160 => { return "EM_MMDSP_PLUS"; }
        161 => { return "EM_CYPRESS_M8C"; }
        162 => { return "EM_R32C"; }
        163 => { return "EM_TRIMEDIA"; }
        164 => { return "EM_HEXAGON"; }
        165 => { return "EM_8051"; }
        166 => { return "EM_STXP7X"; }
        167 => { return "EM_NDS32"; }
        168 => { return "EM_ECOG1X"; }
        169 => { return "EM_MAXQ30"; }
        170 => { return "EM_XIMO16"; }
        171 => { return "EM_MANIK"; }
        172 => { return "EM_CRAYNV2"; }
        173 => { return "EM_RX"; }
        174 => { return "EM_METAG"; }
        175 => { return "EM_MCST_ELBRUS"; }
        176 => { return "EM_ECOG16"; }
        177 => { return "EM_CR16"; }
        178 => { return "EM_ETPU"; }
        179 => { return "EM_SLE9X"; }
        180 => { return "EM_L10M"; }
        181 => { return "EM_K10M"; }
        183 => { return "EM_AARCH64"; }
        185 => { return "EM_AVR32"; }
        186 => { return "EM_STM8"; }
        187 => { return "EM_TILE64"; }
        188 => { return "EM_TILEPRO"; }
        189 => { return "EM_MICROBLAZE"; }
        190 => { return "EM_CUDA"; }
        191 => { return "EM_TILEGX"; }
        192 => { return "EM_CLOUDSHIELD"; }
        193 => { return "EM_COREA_1ST"; }
        194 => { return "EM_COREA_2ND"; }
        195 => { return "EM_ARC_COMPACT2"; }
        196 => { return "EM_OPEN8"; }
        197 => { return "EM_RL78"; }
        198 => { return "EM_VIDEOCORE5"; }
        199 => { return "EM_78KOR"; }
        200 => { return "EM_56800EX"; }
        201 => { return "EM_BA1"; }
        202 => { return "EM_BA2"; }
        203 => { return "EM_XCORE"; }
        204 => { return "EM_MCHP_PIC"; }
        210 => { return "EM_KM32"; }
        211 => { return "EM_KMX32"; }
        212 => { return "EM_EMX16"; }
        213 => { return "EM_EMX8"; }
        214 => { return "EM_KVARC"; }
        215 => { return "EM_CDP"; }
        216 => { return "EM_COGE"; }
        217 => { return "EM_COOL"; }
        218 => { return "EM_NORC"; }
        219 => { return "EM_CSR_KALIMBA"; }
        220 => { return "EM_Z80"; }
        221 => { return "EM_VISIUM"; }
        222 => { return "EM_FT32"; }
        223 => { return "EM_MOXIE"; }
        224 => { return "EM_AMDGPU"; }
        243 => { return "EM_RISCV"; }
        247 => { return "EM_BPF"; }
        252 => { return "EM_CSKY"; }
        258 => { return "EM_LOONGARCH"; }
        263 => { return "EM_SBF"; }
        36902 => { return "EM_ALPHA"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical ELF `SHT_*` section type name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn elfSectionTypeName(val: u32): string {
    match (val) {
        0 => { return "SHT_NULL"; }
        1 => { return "SHT_PROGBITS"; }
        2 => { return "SHT_SYMTAB"; }
        3 => { return "SHT_STRTAB"; }
        4 => { return "SHT_RELA"; }
        5 => { return "SHT_HASH"; }
        6 => { return "SHT_DYNAMIC"; }
        7 => { return "SHT_NOTE"; }
        8 => { return "SHT_NOBITS"; }
        9 => { return "SHT_REL"; }
        10 => { return "SHT_SHLIB"; }
        11 => { return "SHT_DYNSYM"; }
        14 => { return "SHT_INIT_ARRAY"; }
        15 => { return "SHT_FINI_ARRAY"; }
        16 => { return "SHT_PREINIT_ARRAY"; }
        17 => { return "SHT_GROUP"; }
        18 => { return "SHT_SYMTAB_SHNDX"; }
        19 => { return "SHT_RELR"; }
        1073741844 => { return "SHT_CREL"; }
        1610612736 => { return "SHT_LOOS"; }
        1879002116 => { return "SHT_LLVM_DEPENDENT_LIBRARIES"; }
        1879048180 => { return "SHT_GNU_SFRAME"; }
        1879048181 => { return "SHT_GNU_ATTRIBUTES"; }
        1879048182 => { return "SHT_GNU_HASH"; }
        1879048183 => { return "SHT_GNU_LIBLIST"; }
        1879048184 => { return "SHT_CHECKSUM"; }
        1879048186 => { return "SHT_LOSUNW"; }
        1879048187 => { return "SHT_SUNW_COMDAT"; }
        1879048189 => { return "SHT_GNU_VERDEF"; }
        1879048190 => { return "SHT_GNU_VERNEED"; }
        1879048191 => { return "SHT_GNU_VERSYM"; }
        1879048192 => { return "SHT_LOPROC"; }
        2147483647 => { return "SHT_HIPROC"; }
        2147483648 => { return "SHT_LOUSER"; }
        2415919103 => { return "SHT_HIUSER"; }
        1879048194 => { return "SHT_SHARC_ADI_ATTRIBUTES"; }
        1879048193 => { return "SHT_MIPS_MSYM"; }
        1879048195 => { return "SHT_MIPS_GPTAB"; }
        1879048196 => { return "SHT_MIPS_UCODE"; }
        1879048197 => { return "SHT_MIPS_DEBUG"; }
        1879048198 => { return "SHT_MIPS_REGINFO"; }
        1879048199 => { return "SHT_MIPS_PACKAGE"; }
        1879048200 => { return "SHT_MIPS_PACKSYM"; }
        1879048201 => { return "SHT_MIPS_RELD"; }
        1879048203 => { return "SHT_MIPS_IFACE"; }
        1879048204 => { return "SHT_MIPS_CONTENT"; }
        1879048205 => { return "SHT_MIPS_OPTIONS"; }
        1879048208 => { return "SHT_MIPS_SHDR"; }
        1879048209 => { return "SHT_MIPS_FDESC"; }
        1879048210 => { return "SHT_MIPS_EXTSYM"; }
        1879048211 => { return "SHT_MIPS_DENSE"; }
        1879048212 => { return "SHT_MIPS_PDESC"; }
        1879048213 => { return "SHT_MIPS_LOCSYM"; }
        1879048214 => { return "SHT_MIPS_AUXSYM"; }
        1879048215 => { return "SHT_MIPS_OPTSYM"; }
        1879048216 => { return "SHT_MIPS_LOCSTR"; }
        1879048217 => { return "SHT_MIPS_LINE"; }
        1879048218 => { return "SHT_MIPS_RFDESC"; }
        1879048219 => { return "SHT_MIPS_DELTASYM"; }
        1879048220 => { return "SHT_MIPS_DELTAINST"; }
        1879048221 => { return "SHT_MIPS_DELTACLASS"; }
        1879048222 => { return "SHT_MIPS_DWARF"; }
        1879048223 => { return "SHT_MIPS_DELTADECL"; }
        1879048224 => { return "SHT_MIPS_SYMBOL_LIB"; }
        1879048225 => { return "SHT_MIPS_EVENTS"; }
        1879048226 => { return "SHT_MIPS_TRANSLATE"; }
        1879048227 => { return "SHT_MIPS_PIXIE"; }
        1879048228 => { return "SHT_MIPS_XLATE"; }
        1879048229 => { return "SHT_MIPS_XLATE_DEBUG"; }
        1879048230 => { return "SHT_MIPS_WHIRL"; }
        1879048231 => { return "SHT_MIPS_EH_REGION"; }
        1879048232 => { return "SHT_MIPS_XLATE_OLD"; }
        1879048233 => { return "SHT_MIPS_PDR_EXCEPTION"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical ELF `PT_*` segment type name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn elfSegmentTypeName(val: u32): string {
    match (val) {
        0 => { return "PT_NULL"; }
        1 => { return "PT_LOAD"; }
        2 => { return "PT_DYNAMIC"; }
        3 => { return "PT_INTERP"; }
        4 => { return "PT_NOTE"; }
        5 => { return "PT_SHLIB"; }
        6 => { return "PT_PHDR"; }
        7 => { return "PT_TLS"; }
        1610612736 => { return "PT_LOOS"; }
        1685382480 => { return "PT_GNU_EH_FRAME"; }
        1685382481 => { return "PT_GNU_STACK"; }
        1685382482 => { return "PT_GNU_RELRO"; }
        1685382483 => { return "PT_GNU_PROPERTY"; }
        1685382484 => { return "PT_GNU_SFRAME"; }
        1879048191 => { return "PT_HIOS"; }
        1879048192 => { return "PT_LOPROC"; }
        2147483647 => { return "PT_HIPROC"; }
        1879048193 => { return "PT_MIPS_RTPROC"; }
        1879048194 => { return "PT_MIPS_OPTIONS"; }
        1879048195 => { return "PT_MIPS_ABIFLAGS"; }
        1610612737 => { return "PT_HP_CORE_NONE"; }
        1610612738 => { return "PT_HP_CORE_VERSION"; }
        1610612739 => { return "PT_HP_CORE_KERNEL"; }
        1610612740 => { return "PT_HP_CORE_COMM"; }
        1610612741 => { return "PT_HP_CORE_PROC"; }
        1610612742 => { return "PT_HP_CORE_LOADABLE"; }
        1610612743 => { return "PT_HP_CORE_STACK"; }
        1610612744 => { return "PT_HP_CORE_SHM"; }
        1610612745 => { return "PT_HP_CORE_MMF"; }
        1610612752 => { return "PT_HP_PARALLEL"; }
        1610612753 => { return "PT_HP_FASTBIND"; }
        1610612754 => { return "PT_HP_OPT_ANNOT"; }
        1610612755 => { return "PT_HP_HSL_ANNOT"; }
        1610612756 => { return "PT_HP_STACK"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical ELF `DT_*` dynamic tag name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn elfDynamicTagName(val: u32): string {
    match (val) {
        0 => { return "DT_NULL"; }
        1 => { return "DT_NEEDED"; }
        2 => { return "DT_PLTRELSZ"; }
        3 => { return "DT_PLTGOT"; }
        4 => { return "DT_HASH"; }
        5 => { return "DT_STRTAB"; }
        6 => { return "DT_SYMTAB"; }
        7 => { return "DT_RELA"; }
        8 => { return "DT_RELASZ"; }
        9 => { return "DT_RELAENT"; }
        10 => { return "DT_STRSZ"; }
        11 => { return "DT_SYMENT"; }
        12 => { return "DT_INIT"; }
        13 => { return "DT_FINI"; }
        14 => { return "DT_SONAME"; }
        15 => { return "DT_RPATH"; }
        16 => { return "DT_SYMBOLIC"; }
        17 => { return "DT_REL"; }
        18 => { return "DT_RELSZ"; }
        19 => { return "DT_RELENT"; }
        20 => { return "DT_PLTREL"; }
        21 => { return "DT_DEBUG"; }
        22 => { return "DT_TEXTREL"; }
        23 => { return "DT_JMPREL"; }
        24 => { return "DT_BIND_NOW"; }
        25 => { return "DT_INIT_ARRAY"; }
        26 => { return "DT_FINI_ARRAY"; }
        27 => { return "DT_INIT_ARRAYSZ"; }
        28 => { return "DT_FINI_ARRAYSZ"; }
        29 => { return "DT_RUNPATH"; }
        30 => { return "DT_FLAGS"; }
        32 => { return "DT_ENCODING"; }
        33 => { return "DT_PREINIT_ARRAYSZ"; }
        34 => { return "DT_SYMTAB_SHNDX"; }
        1610612749 => { return "DT_LOOS"; }
        1879044096 => { return "DT_HIOS"; }
        1879048192 => { return "DT_LOPROC"; }
        2147483647 => { return "DT_HIPROC"; }
        1879047424 => { return "DT_VALRNGLO"; }
        1879047669 => { return "DT_GNU_PRELINKED"; }
        1879047670 => { return "DT_GNU_CONFLICTSZ"; }
        1879047671 => { return "DT_GNU_LIBLISTSZ"; }
        1879047672 => { return "DT_CHECKSUM"; }
        1879047673 => { return "DT_PLTPADSZ"; }
        1879047674 => { return "DT_MOVEENT"; }
        1879047675 => { return "DT_MOVESZ"; }
        1879047676 => { return "DT_FEATURE_1"; }
        1879047677 => { return "DT_POSFLAG_1"; }
        1879047678 => { return "DT_SYMINSZ"; }
        1879047679 => { return "DT_SYMINENT"; }
        1879047680 => { return "DT_ADDRRNGLO"; }
        1879047925 => { return "DT_GNU_HASH"; }
        1879047926 => { return "DT_TLSDESC_PLT"; }
        1879047927 => { return "DT_TLSDESC_GOT"; }
        1879047928 => { return "DT_GNU_CONFLICT"; }
        1879047929 => { return "DT_GNU_LIBLIST"; }
        1879047930 => { return "DT_CONFIG"; }
        1879047931 => { return "DT_DEPAUDIT"; }
        1879047932 => { return "DT_AUDIT"; }
        1879047933 => { return "DT_PLTPAD"; }
        1879047934 => { return "DT_MOVETAB"; }
        1879047935 => { return "DT_SYMINFO"; }
        1879048176 => { return "DT_VERSYM"; }
        1879048185 => { return "DT_RELACOUNT"; }
        1879048186 => { return "DT_RELCOUNT"; }
        1879048187 => { return "DT_FLAGS_1"; }
        1879048188 => { return "DT_VERDEF"; }
        1879048189 => { return "DT_VERDEFNUM"; }
        1879048190 => { return "DT_VERNEED"; }
        1879048191 => { return "DT_VERNEEDNUM"; }
        2147483645 => { return "DT_AUXILIARY"; }
        1879048193 => { return "DT_SPARC_REGISTER"; }
        1879048194 => { return "DT_MIPS_TIME_STAMP"; }
        1879048195 => { return "DT_MIPS_ICHECKSUM"; }
        1879048196 => { return "DT_MIPS_IVERSION"; }
        1879048197 => { return "DT_MIPS_FLAGS"; }
        1879048198 => { return "DT_MIPS_BASE_ADDRESS"; }
        1879048199 => { return "DT_MIPS_MSYM"; }
        1879048200 => { return "DT_MIPS_CONFLICT"; }
        1879048201 => { return "DT_MIPS_LIBLIST"; }
        1879048202 => { return "DT_MIPS_LOCAL_GOTNO"; }
        1879048203 => { return "DT_MIPS_CONFLICTNO"; }
        1879048208 => { return "DT_MIPS_LIBLISTNO"; }
        1879048209 => { return "DT_MIPS_SYMTABNO"; }
        1879048210 => { return "DT_MIPS_UNREFEXTNO"; }
        1879048211 => { return "DT_MIPS_GOTSYM"; }
        1879048212 => { return "DT_MIPS_HIPAGENO"; }
        1879048214 => { return "DT_MIPS_RLD_MAP"; }
        1879048215 => { return "DT_MIPS_DELTA_CLASS"; }
        1879048216 => { return "DT_MIPS_DELTA_CLASS_NO"; }
        1879048217 => { return "DT_MIPS_DELTA_INSTANCE"; }
        1879048218 => { return "DT_MIPS_DELTA_INSTANCE_NO"; }
        1879048219 => { return "DT_MIPS_DELTA_RELOC"; }
        1879048220 => { return "DT_MIPS_DELTA_RELOC_NO"; }
        1879048221 => { return "DT_MIPS_DELTA_SYM"; }
        1879048222 => { return "DT_MIPS_DELTA_SYM_NO"; }
        1879048224 => { return "DT_MIPS_DELTA_CLASSSYM"; }
        1879048225 => { return "DT_MIPS_DELTA_CLASSSYM_NO"; }
        1879048226 => { return "DT_MIPS_CXX_FLAGS"; }
        1879048227 => { return "DT_MIPS_PIXIE_INIT"; }
        1879048228 => { return "DT_MIPS_SYMBOL_LIB"; }
        1879048229 => { return "DT_MIPS_LOCALPAGE_GOTIDX"; }
        1879048230 => { return "DT_MIPS_LOCAL_GOTIDX"; }
        1879048231 => { return "DT_MIPS_HIDDEN_GOTIDX"; }
        1879048232 => { return "DT_MIPS_PROTECTED_GOTIDX"; }
        1879048233 => { return "DT_MIPS_OPTIONS"; }
        1879048234 => { return "DT_MIPS_INTERFACE"; }
        1879048235 => { return "DT_MIPS_DYNSTR_ALIGN"; }
        1879048236 => { return "DT_MIPS_INTERFACE_SIZE"; }
        1879048237 => { return "DT_MIPS_RLD_TEXT_RESOLVE_ADDR"; }
        1879048238 => { return "DT_MIPS_PERF_SUFFIX"; }
        1879048239 => { return "DT_MIPS_COMPACT_SIZE"; }
        1879048240 => { return "DT_MIPS_GP_VALUE"; }
        1879048241 => { return "DT_MIPS_AUX_DYNAMIC"; }
        1879048242 => { return "DT_MIPS_PLTGOT"; }
        1879048244 => { return "DT_MIPS_RWPLT"; }
        1879048245 => { return "DT_MIPS_RLD_MAP_REL"; }
        1879052316 => { return "DT_E2K_INIT_GOT"; }
        1879052317 => { return "DT_E2K_EXPORT_PL"; }
        1879052318 => { return "DT_E2K_EXPORT_PLSZ"; }
        1879052319 => { return "DT_E2K_REAL_PLTGOT"; }
        1879052320 => { return "DT_E2K_NO_SELFINIT"; }
        4129 => { return "DT_E2K_NUM"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical ELF `ELFOSABI_*` OS/ABI name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn elfOsAbiName(val: u8): string {
    match (val) {
        0 => { return "ELFOSABI_NONE"; }
        1 => { return "ELFOSABI_HPUX"; }
        2 => { return "ELFOSABI_NETBSD"; }
        3 => { return "ELFOSABI_GNU"; }
        4 => { return "ELFOSABI_HURD"; }
        6 => { return "ELFOSABI_SOLARIS"; }
        7 => { return "ELFOSABI_AIX"; }
        8 => { return "ELFOSABI_IRIX"; }
        9 => { return "ELFOSABI_FREEBSD"; }
        10 => { return "ELFOSABI_TRU64"; }
        11 => { return "ELFOSABI_MODESTO"; }
        12 => { return "ELFOSABI_OPENBSD"; }
        13 => { return "ELFOSABI_OPENVMS"; }
        14 => { return "ELFOSABI_NSK"; }
        15 => { return "ELFOSABI_AROS"; }
        16 => { return "ELFOSABI_FENIXOS"; }
        17 => { return "ELFOSABI_CLOUDABI"; }
        64 => { return "ELFOSABI_ARM_AEABI"; }
        97 => { return "ELFOSABI_ARM"; }
        255 => { return "ELFOSABI_STANDALONE"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical Mach-O `LC_*` load command name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn machoLoadCommandName(val: u32): string {
    match (val) {
        2147483648 => { return "LC_REQ_DYLD"; }
        1 => { return "LC_SEGMENT"; }
        2 => { return "LC_SYMTAB"; }
        3 => { return "LC_SYMSEG"; }
        4 => { return "LC_THREAD"; }
        5 => { return "LC_UNIXTHREAD"; }
        6 => { return "LC_LOADFVMLIB"; }
        7 => { return "LC_IDFVMLIB"; }
        8 => { return "LC_IDENT"; }
        9 => { return "LC_FVMFILE"; }
        10 => { return "LC_PREPAGE"; }
        11 => { return "LC_DYSYMTAB"; }
        12 => { return "LC_LOAD_DYLIB"; }
        13 => { return "LC_ID_DYLIB"; }
        14 => { return "LC_LOAD_DYLINKER"; }
        15 => { return "LC_ID_DYLINKER"; }
        16 => { return "LC_PREBOUND_DYLIB"; }
        17 => { return "LC_ROUTINES"; }
        18 => { return "LC_SUB_FRAMEWORK"; }
        19 => { return "LC_SUB_UMBRELLA"; }
        20 => { return "LC_SUB_CLIENT"; }
        21 => { return "LC_SUB_LIBRARY"; }
        22 => { return "LC_TWOLEVEL_HINTS"; }
        23 => { return "LC_PREBIND_CKSUM"; }
        2147483672 => { return "LC_LOAD_WEAK_DYLIB"; }
        25 => { return "LC_SEGMENT_64"; }
        26 => { return "LC_ROUTINES_64"; }
        27 => { return "LC_UUID"; }
        2147483676 => { return "LC_RPATH"; }
        29 => { return "LC_CODE_SIGNATURE"; }
        30 => { return "LC_SEGMENT_SPLIT_INFO"; }
        2147483679 => { return "LC_REEXPORT_DYLIB"; }
        32 => { return "LC_LAZY_LOAD_DYLIB"; }
        33 => { return "LC_ENCRYPTION_INFO"; }
        34 => { return "LC_DYLD_INFO"; }
        2147483682 => { return "LC_DYLD_INFO_ONLY"; }
        2147483683 => { return "LC_LOAD_UPWARD_DYLIB"; }
        36 => { return "LC_VERSION_MIN_MACOSX"; }
        37 => { return "LC_VERSION_MIN_IPHONEOS"; }
        38 => { return "LC_FUNCTION_STARTS"; }
        39 => { return "LC_DYLD_ENVIRONMENT"; }
        2147483688 => { return "LC_MAIN"; }
        41 => { return "LC_DATA_IN_CODE"; }
        42 => { return "LC_SOURCE_VERSION"; }
        43 => { return "LC_DYLIB_CODE_SIGN_DRS"; }
        44 => { return "LC_ENCRYPTION_INFO_64"; }
        45 => { return "LC_LINKER_OPTION"; }
        46 => { return "LC_LINKER_OPTIMIZATION_HINT"; }
        47 => { return "LC_VERSION_MIN_TVOS"; }
        48 => { return "LC_VERSION_MIN_WATCHOS"; }
        49 => { return "LC_NOTE"; }
        50 => { return "LC_BUILD_VERSION"; }
        2147483699 => { return "LC_DYLD_EXPORTS_TRIE"; }
        2147483700 => { return "LC_DYLD_CHAINED_FIXUPS"; }
        2147483701 => { return "LC_FILESET_ENTRY"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical Mach-O `CPU_TYPE_*` name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn machoCpuTypeName(val: u32): string {
    match (val) {
        1 => { return "CPU_TYPE_VAX"; }
        6 => { return "CPU_TYPE_MC680X0"; }
        7 => { return "CPU_TYPE_X86"; }
        16777223 => { return "CPU_TYPE_X86_64"; }
        8 => { return "CPU_TYPE_MIPS"; }
        10 => { return "CPU_TYPE_MC98000"; }
        11 => { return "CPU_TYPE_HPPA"; }
        12 => { return "CPU_TYPE_ARM"; }
        16777228 => { return "CPU_TYPE_ARM64"; }
        33554444 => { return "CPU_TYPE_ARM64_32"; }
        13 => { return "CPU_TYPE_MC88000"; }
        14 => { return "CPU_TYPE_SPARC"; }
        15 => { return "CPU_TYPE_I860"; }
        16 => { return "CPU_TYPE_ALPHA"; }
        18 => { return "CPU_TYPE_POWERPC"; }
        16777234 => { return "CPU_TYPE_POWERPC64"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical Mach-O `MH_*` file type name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn machoFileTypeName(val: u32): string {
    match (val) {
        1 => { return "MH_OBJECT"; }
        2 => { return "MH_EXECUTE"; }
        3 => { return "MH_FVMLIB"; }
        4 => { return "MH_CORE"; }
        5 => { return "MH_PRELOAD"; }
        6 => { return "MH_DYLIB"; }
        7 => { return "MH_DYLINKER"; }
        8 => { return "MH_BUNDLE"; }
        9 => { return "MH_DYLIB_STUB"; }
        10 => { return "MH_DSYM"; }
        11 => { return "MH_KEXT_BUNDLE"; }
        12 => { return "MH_FILESET"; }
        16 => { return "MH_PREBOUND"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical Mach-O `X86_64_RELOC_*` name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn machoRelocX86_64Name(val: u8): string {
    match (val) {
        0 => { return "X86_64_RELOC_UNSIGNED"; }
        1 => { return "X86_64_RELOC_SIGNED"; }
        2 => { return "X86_64_RELOC_BRANCH"; }
        3 => { return "X86_64_RELOC_GOT_LOAD"; }
        4 => { return "X86_64_RELOC_GOT"; }
        5 => { return "X86_64_RELOC_SUBTRACTOR"; }
        6 => { return "X86_64_RELOC_SIGNED_1"; }
        7 => { return "X86_64_RELOC_SIGNED_2"; }
        8 => { return "X86_64_RELOC_SIGNED_4"; }
        9 => { return "X86_64_RELOC_TLV"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical Mach-O `ARM64_RELOC_*` name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn machoRelocArm64Name(val: u8): string {
    match (val) {
        0 => { return "ARM64_RELOC_UNSIGNED"; }
        1 => { return "ARM64_RELOC_SUBTRACTOR"; }
        2 => { return "ARM64_RELOC_BRANCH26"; }
        3 => { return "ARM64_RELOC_PAGE21"; }
        4 => { return "ARM64_RELOC_PAGEOFF12"; }
        5 => { return "ARM64_RELOC_GOT_LOAD_PAGE21"; }
        6 => { return "ARM64_RELOC_GOT_LOAD_PAGEOFF12"; }
        7 => { return "ARM64_RELOC_POINTER_TO_GOT"; }
        8 => { return "ARM64_RELOC_TLVP_LOAD_PAGE21"; }
        9 => { return "ARM64_RELOC_TLVP_LOAD_PAGEOFF12"; }
        10 => { return "ARM64_RELOC_ADDEND"; }
        11 => { return "ARM64_RELOC_AUTHENTICATED_POINTER"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical Mach-O `ARM_RELOC_*` name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn machoRelocArmName(val: u8): string {
    match (val) {
        0 => { return "ARM_RELOC_VANILLA"; }
        1 => { return "ARM_RELOC_PAIR"; }
        2 => { return "ARM_RELOC_SECTDIFF"; }
        3 => { return "ARM_RELOC_LOCAL_SECTDIFF"; }
        4 => { return "ARM_RELOC_PB_LA_PTR"; }
        5 => { return "ARM_RELOC_BR24"; }
        8 => { return "ARM_RELOC_HALF"; }
        9 => { return "ARM_RELOC_HALF_SECTDIFF"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical XCOFF `R_*` relocation name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn xcoffRelocName(val: u8): string {
    match (val) {
        0 => { return "R_POS"; }
        12 => { return "R_RL"; }
        13 => { return "R_RLA"; }
        1 => { return "R_NEG"; }
        2 => { return "R_REL"; }
        3 => { return "R_TOC"; }
        18 => { return "R_TRL"; }
        19 => { return "R_TRLA"; }
        5 => { return "R_GL"; }
        6 => { return "R_TCL"; }
        15 => { return "R_REF"; }
        8 => { return "R_BA"; }
        10 => { return "R_BR"; }
        24 => { return "R_RBA"; }
        26 => { return "R_RBR"; }
        32 => { return "R_TLS"; }
        33 => { return "R_TLS_IE"; }
        34 => { return "R_TLS_LD"; }
        35 => { return "R_TLS_LE"; }
        36 => { return "R_TLSM"; }
        37 => { return "R_TLSML"; }
        48 => { return "R_TOCU"; }
        49 => { return "R_TOCL"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical XCOFF `C_*` storage class name.
@cfg(FEATURE_OBJECT_FORMAT_NAMES)
pub fn xcoffStorageClassName(val: u8): string {
    match (val) {
        103 => { return "XCOFF_C_FILE"; }
        108 => { return "C_BINCL"; }
        109 => { return "C_EINCL"; }
        128 => { return "C_GSYM"; }
        133 => { return "C_STSYM"; }
        135 => { return "C_BCOMM"; }
        137 => { return "C_ECOMM"; }
        141 => { return "C_ENTRY"; }
        143 => { return "C_BSTAT"; }
        144 => { return "C_ESTAT"; }
        145 => { return "C_GTLS"; }
        146 => { return "C_STTLS"; }
        112 => { return "XCOFF_C_DWARF"; }
        129 => { return "C_LSYM"; }
        130 => { return "C_PSYM"; }
        131 => { return "C_RSYM"; }
        132 => { return "C_RPSYM"; }
        136 => { return "C_ECOML"; }
        142 => { return "C_FUN"; }
        2 => { return "XCOFF_C_EXT"; }
        111 => { return "XCOFF_C_WEAKEXT"; }
        0 => { return "XCOFF_C_NULL"; }
        3 => { return "XCOFF_C_STAT"; }
        100 => { return "C_BLOCK"; }
        101 => { return "C_FCN"; }
        107 => { return "XCOFF_C_HIDEXT"; }
        110 => { return "C_INFO"; }
        140 => { return "C_DECL"; }
        1 => { return "C_AUTO"; }
        4 => { return "C_REG"; }
        5 => { return "C_EXTDEF"; }
        6 => { return "C_LABEL"; }
        7 => { return "C_ULABEL"; }
        8 => { return "C_MOS"; }
        9 => { return "C_ARG"; }
        10 => { return "C_STRTAG"; }
        11 => { return "C_MOU"; }
        12 => { return "C_UNTAG"; }
        13 => { return "C_TPDEF"; }
        14 => { return "C_USTATIC"; }
        15 => { return "C_ENTAG"; }
        16 => { return "C_MOE"; }
        17 => { return "C_REGPARM"; }
        18 => { return "C_FIELD"; }
        102 => { return "C_EOS"; }
        105 => { return "C_ALIAS"; }
        106 => { return "C_HIDDEN"; }
        255 => { return "C_EFCN"; }
        134 => { return "C_TCSYM"; }
        _ => { return "UNKNOWN"; }
    }
}
