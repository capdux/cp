// Source: crates.io/object (https://github.com/gimli-rs/object)
// `Pod` trait implementations and binary layout size constants for all
// Archive, ELF, PE/COFF, Mach-O, and XCOFF binary format structures.

import { Pod } from "./pod.cp";
import { ArchiveHeader, ArchiveAixHeader, ArchiveAixFileHeader, ArchiveAixMemberOffset } from "./archive.cp";
import { ElfFileHeader32, ElfFileHeader64, ElfIdent, ElfSectionHeader32, ElfSectionHeader64, ElfCompressionHeader32, ElfCompressionHeader64, ElfSym32, ElfSym64, ElfSyminfo32, ElfSyminfo64, ElfRel32, ElfRela32, ElfRel64, ElfRela64, ElfRelr32, ElfRelr64, ElfProgramHeader32, ElfProgramHeader64, ElfDyn32, ElfDyn64, ElfVersym, ElfVerdef, ElfVerdaux, ElfVerneed, ElfVernaux, ElfNoteHeader32, ElfNoteHeader64, ElfHashHeader, ElfGnuHashHeader } from "./elf_struct.cp";
import { ImageDosHeader, ImageOs2Header, ImageVxdHeader, MaskedRichHeaderEntry, ImageFileHeader, ImageDataDirectory, ImageOptionalHeader32, ImageRomOptionalHeader, ImageOptionalHeader64, ImageNtHeaders64, ImageNtHeaders32, ImageRomHeaders, Guid, AnonObjectHeader, AnonObjectHeaderV2, AnonObjectHeaderBigobj, ImageSectionHeader, ImageSymbol, ImageSymbolBytes, ImageSymbolEx, ImageSymbolExBytes, ImageAuxSymbolTokenDef, ImageAuxSymbolFunction, ImageAuxSymbolFunctionBeginEnd, ImageAuxSymbolWeak, ImageAuxSymbolSection, ImageAuxSymbolCrc, ImageRelocation, ImageLinenumber, ImageBaseRelocation, ImageArchiveMemberHeader, ImageExportDirectory, ImageImportByName, ImageThunkData64, ImageThunkData32, ImageTlsDirectory64, ImageTlsDirectory32, ImageImportDescriptor, ImageBoundImportDescriptor, ImageBoundForwarderRef, ImageDelayloadDescriptor, ImageResourceDirectory, ImageResourceDirectoryEntry, ImageResourceDirectoryString, ImageResourceDirStringU, ImageResourceDataEntry, ImageLoadConfigCodeIntegrity, ImageDynamicRelocationTable, ImageDynamicRelocation32, ImageDynamicRelocation64, ImageDynamicRelocation32V2, ImageDynamicRelocation64V2, ImagePrologueDynamicRelocationHeader, ImageEpilogueDynamicRelocationHeader, ImageImportControlTransferDynamicRelocation, ImageIndirControlTransferDynamicRelocation, ImageSwitchtableBranchDynamicRelocation, ImageLoadConfigDirectory32, ImageLoadConfigDirectory64, ImageHotPatchInfo, ImageHotPatchBase, ImageHotPatchHashes, ImageCeRuntimeFunctionEntry, ImageArmRuntimeFunctionEntry, ImageArm64RuntimeFunctionEntry, ImageAlpha64RuntimeFunctionEntry, ImageAlphaRuntimeFunctionEntry, ImageRuntimeFunctionEntry, ImageEnclaveConfig32, ImageEnclaveConfig64, ImageEnclaveImport, ImageDebugDirectory, ImageCoffSymbolsHeader, FpoData, ImageDebugMisc, ImageFunctionEntry, ImageFunctionEntry64, ImageSeparateDebugHeader, NonPagedDebugInfo, ImageArchitectureHeader, ImageArchitectureEntry, ImportObjectHeader, ImageCor20Header } from "./pe_struct_1.cp";
import { DyldCacheHeader, DyldCacheMappingInfo, DyldCacheMappingAndSlideInfo, DyldCacheImageInfo, DyldCacheSlideInfo2, DyldCacheSlideInfo3, DyldCacheSlidePointer3, DyldCacheSlideInfo5, DyldCacheSlidePointer5, DyldSubCacheEntryV1, DyldSubCacheEntryV2, FatHeader, FatArch32, FatArch64, MachHeader32, MachHeader64, MachOLoadCommand, MachOLcStr, MachOSegmentCommand32, MachOSegmentCommand64, MachOSection32, MachOSection64, MachOFvmlib, MachOFvmlibCommand, MachODylib, MachODylibCommand, MachOSubFrameworkCommand, MachOSubClientCommand, MachOSubUmbrellaCommand, MachOSubLibraryCommand, MachOPreboundDylibCommand, MachODylinkerCommand, MachOThreadCommand, MachORoutinesCommand32, MachORoutinesCommand64, MachOSymtabCommand, MachODysymtabCommand, MachODylibTableOfContents, MachODylibModule32, MachODylibModule64, MachODylibReference, MachOTwolevelHintsCommand, MachOTwolevelHint, MachOPrebindCksumCommand, MachOUuidCommand, MachORpathCommand, MachOLinkeditDataCommand, MachOFilesetEntryCommand, MachOEncryptionInfoCommand32, MachOEncryptionInfoCommand64, MachOVersionMinCommand, MachOBuildVersionCommand, MachOBuildToolVersion, DyldInfoCommand, MachOLinkerOptionCommand, MachOSymsegCommand, MachOIdentCommand, MachOFvmfileCommand, MachOEntryPointCommand, MachOSourceVersionCommand, MachODataInCodeEntry, MachONoteCommand, MachONlist32, MachONlist64, MachORelocation, MachORelocationInfo, MachOScatteredRelocationInfo } from "./macho_struct_1.cp";
import { XcoffFileHeader32, XcoffFileHeader64, XcoffAuxHeader32, XcoffAuxHeader64, XcoffSectionHeader32, XcoffSectionHeader64, XcoffSymbolBytes, XcoffSymbol32, XcoffSymbol64, XcoffFileAux32, XcoffFileAux64, XcoffCsectAux32, XcoffCsectAux64, XcoffFunAux32, XcoffFunAux64, XcoffExpAux, XcoffBlockAux32, XcoffBlockAux64, XcoffStatAux, XcoffDwarfAux32, XcoffDwarfAux64, XcoffRel32, XcoffRel64 } from "./xcoff.cp";

const FEATURE_OBJECT_POD: bool = true;

// === ARCHIVE Pod Implementations (4 structs) ===
/// Serialized binary byte size of `ArchiveHeader` (`60` bytes).
pub const SIZEOF_ARCHIVE_HEADER: usize = 60;
impl Pod for ArchiveHeader {
    fn podSize(): usize { return SIZEOF_ARCHIVE_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ArchiveAixHeader` (`112` bytes).
pub const SIZEOF_ARCHIVE_AIX_HEADER: usize = 112;
impl Pod for ArchiveAixHeader {
    fn podSize(): usize { return SIZEOF_ARCHIVE_AIX_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ArchiveAixFileHeader` (`128` bytes).
pub const SIZEOF_ARCHIVE_AIX_FILE_HEADER: usize = 128;
impl Pod for ArchiveAixFileHeader {
    fn podSize(): usize { return SIZEOF_ARCHIVE_AIX_FILE_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ArchiveAixMemberOffset` (`20` bytes).
pub const SIZEOF_ARCHIVE_AIX_MEMBER_OFFSET: usize = 20;
impl Pod for ArchiveAixMemberOffset {
    fn podSize(): usize { return SIZEOF_ARCHIVE_AIX_MEMBER_OFFSET; }
    fn podAlign(): usize { return 1; }
}

// === ELF Pod Implementations (30 structs) ===
/// Serialized binary byte size of `ElfFileHeader32` (`40` bytes).
pub const SIZEOF_ELF_FILE_HEADER32: usize = 40;
impl Pod for ElfFileHeader32 {
    fn podSize(): usize { return SIZEOF_ELF_FILE_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfFileHeader64` (`52` bytes).
pub const SIZEOF_ELF_FILE_HEADER64: usize = 52;
impl Pod for ElfFileHeader64 {
    fn podSize(): usize { return SIZEOF_ELF_FILE_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfIdent` (`16` bytes).
pub const SIZEOF_ELF_IDENT: usize = 16;
impl Pod for ElfIdent {
    fn podSize(): usize { return SIZEOF_ELF_IDENT; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfSectionHeader32` (`40` bytes).
pub const SIZEOF_ELF_SECTION_HEADER32: usize = 40;
impl Pod for ElfSectionHeader32 {
    fn podSize(): usize { return SIZEOF_ELF_SECTION_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfSectionHeader64` (`64` bytes).
pub const SIZEOF_ELF_SECTION_HEADER64: usize = 64;
impl Pod for ElfSectionHeader64 {
    fn podSize(): usize { return SIZEOF_ELF_SECTION_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfCompressionHeader32` (`12` bytes).
pub const SIZEOF_ELF_COMPRESSION_HEADER32: usize = 12;
impl Pod for ElfCompressionHeader32 {
    fn podSize(): usize { return SIZEOF_ELF_COMPRESSION_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfCompressionHeader64` (`24` bytes).
pub const SIZEOF_ELF_COMPRESSION_HEADER64: usize = 24;
impl Pod for ElfCompressionHeader64 {
    fn podSize(): usize { return SIZEOF_ELF_COMPRESSION_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfSym32` (`16` bytes).
pub const SIZEOF_ELF_SYM32: usize = 16;
impl Pod for ElfSym32 {
    fn podSize(): usize { return SIZEOF_ELF_SYM32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfSym64` (`24` bytes).
pub const SIZEOF_ELF_SYM64: usize = 24;
impl Pod for ElfSym64 {
    fn podSize(): usize { return SIZEOF_ELF_SYM64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfSyminfo32` (`4` bytes).
pub const SIZEOF_ELF_SYMINFO32: usize = 4;
impl Pod for ElfSyminfo32 {
    fn podSize(): usize { return SIZEOF_ELF_SYMINFO32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfSyminfo64` (`4` bytes).
pub const SIZEOF_ELF_SYMINFO64: usize = 4;
impl Pod for ElfSyminfo64 {
    fn podSize(): usize { return SIZEOF_ELF_SYMINFO64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfRel32` (`8` bytes).
pub const SIZEOF_ELF_REL32: usize = 8;
impl Pod for ElfRel32 {
    fn podSize(): usize { return SIZEOF_ELF_REL32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfRela32` (`12` bytes).
pub const SIZEOF_ELF_RELA32: usize = 12;
impl Pod for ElfRela32 {
    fn podSize(): usize { return SIZEOF_ELF_RELA32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfRel64` (`16` bytes).
pub const SIZEOF_ELF_REL64: usize = 16;
impl Pod for ElfRel64 {
    fn podSize(): usize { return SIZEOF_ELF_REL64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfRela64` (`24` bytes).
pub const SIZEOF_ELF_RELA64: usize = 24;
impl Pod for ElfRela64 {
    fn podSize(): usize { return SIZEOF_ELF_RELA64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfRelr32` (`4` bytes).
pub const SIZEOF_ELF_RELR32: usize = 4;
impl Pod for ElfRelr32 {
    fn podSize(): usize { return SIZEOF_ELF_RELR32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfRelr64` (`8` bytes).
pub const SIZEOF_ELF_RELR64: usize = 8;
impl Pod for ElfRelr64 {
    fn podSize(): usize { return SIZEOF_ELF_RELR64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfProgramHeader32` (`32` bytes).
pub const SIZEOF_ELF_PROGRAM_HEADER32: usize = 32;
impl Pod for ElfProgramHeader32 {
    fn podSize(): usize { return SIZEOF_ELF_PROGRAM_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfProgramHeader64` (`56` bytes).
pub const SIZEOF_ELF_PROGRAM_HEADER64: usize = 56;
impl Pod for ElfProgramHeader64 {
    fn podSize(): usize { return SIZEOF_ELF_PROGRAM_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfDyn32` (`8` bytes).
pub const SIZEOF_ELF_DYN32: usize = 8;
impl Pod for ElfDyn32 {
    fn podSize(): usize { return SIZEOF_ELF_DYN32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfDyn64` (`16` bytes).
pub const SIZEOF_ELF_DYN64: usize = 16;
impl Pod for ElfDyn64 {
    fn podSize(): usize { return SIZEOF_ELF_DYN64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfVersym` (`2` bytes).
pub const SIZEOF_ELF_VERSYM: usize = 2;
impl Pod for ElfVersym {
    fn podSize(): usize { return SIZEOF_ELF_VERSYM; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfVerdef` (`20` bytes).
pub const SIZEOF_ELF_VERDEF: usize = 20;
impl Pod for ElfVerdef {
    fn podSize(): usize { return SIZEOF_ELF_VERDEF; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfVerdaux` (`8` bytes).
pub const SIZEOF_ELF_VERDAUX: usize = 8;
impl Pod for ElfVerdaux {
    fn podSize(): usize { return SIZEOF_ELF_VERDAUX; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfVerneed` (`16` bytes).
pub const SIZEOF_ELF_VERNEED: usize = 16;
impl Pod for ElfVerneed {
    fn podSize(): usize { return SIZEOF_ELF_VERNEED; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfVernaux` (`16` bytes).
pub const SIZEOF_ELF_VERNAUX: usize = 16;
impl Pod for ElfVernaux {
    fn podSize(): usize { return SIZEOF_ELF_VERNAUX; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfNoteHeader32` (`12` bytes).
pub const SIZEOF_ELF_NOTE_HEADER32: usize = 12;
impl Pod for ElfNoteHeader32 {
    fn podSize(): usize { return SIZEOF_ELF_NOTE_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfNoteHeader64` (`12` bytes).
pub const SIZEOF_ELF_NOTE_HEADER64: usize = 12;
impl Pod for ElfNoteHeader64 {
    fn podSize(): usize { return SIZEOF_ELF_NOTE_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfHashHeader` (`8` bytes).
pub const SIZEOF_ELF_HASH_HEADER: usize = 8;
impl Pod for ElfHashHeader {
    fn podSize(): usize { return SIZEOF_ELF_HASH_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ElfGnuHashHeader` (`16` bytes).
pub const SIZEOF_ELF_GNU_HASH_HEADER: usize = 16;
impl Pod for ElfGnuHashHeader {
    fn podSize(): usize { return SIZEOF_ELF_GNU_HASH_HEADER; }
    fn podAlign(): usize { return 1; }
}

// === PE Pod Implementations (83 structs) ===
/// Serialized binary byte size of `ImageDosHeader` (`64` bytes).
pub const SIZEOF_IMAGE_DOS_HEADER: usize = 64;
impl Pod for ImageDosHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_DOS_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageOs2Header` (`64` bytes).
pub const SIZEOF_IMAGE_OS2_HEADER: usize = 64;
impl Pod for ImageOs2Header {
    fn podSize(): usize { return SIZEOF_IMAGE_OS2_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageVxdHeader` (`196` bytes).
pub const SIZEOF_IMAGE_VXD_HEADER: usize = 196;
impl Pod for ImageVxdHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_VXD_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MaskedRichHeaderEntry` (`8` bytes).
pub const SIZEOF_MASKED_RICH_HEADER_ENTRY: usize = 8;
impl Pod for MaskedRichHeaderEntry {
    fn podSize(): usize { return SIZEOF_MASKED_RICH_HEADER_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageFileHeader` (`20` bytes).
pub const SIZEOF_IMAGE_FILE_HEADER: usize = 20;
impl Pod for ImageFileHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_FILE_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDataDirectory` (`8` bytes).
pub const SIZEOF_IMAGE_DATA_DIRECTORY: usize = 8;
impl Pod for ImageDataDirectory {
    fn podSize(): usize { return SIZEOF_IMAGE_DATA_DIRECTORY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageOptionalHeader32` (`96` bytes).
pub const SIZEOF_IMAGE_OPTIONAL_HEADER32: usize = 96;
impl Pod for ImageOptionalHeader32 {
    fn podSize(): usize { return SIZEOF_IMAGE_OPTIONAL_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageRomOptionalHeader` (`56` bytes).
pub const SIZEOF_IMAGE_ROM_OPTIONAL_HEADER: usize = 56;
impl Pod for ImageRomOptionalHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_ROM_OPTIONAL_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageOptionalHeader64` (`112` bytes).
pub const SIZEOF_IMAGE_OPTIONAL_HEADER64: usize = 112;
impl Pod for ImageOptionalHeader64 {
    fn podSize(): usize { return SIZEOF_IMAGE_OPTIONAL_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageNtHeaders64` (`136` bytes).
pub const SIZEOF_IMAGE_NT_HEADERS64: usize = 136;
impl Pod for ImageNtHeaders64 {
    fn podSize(): usize { return SIZEOF_IMAGE_NT_HEADERS64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageNtHeaders32` (`120` bytes).
pub const SIZEOF_IMAGE_NT_HEADERS32: usize = 120;
impl Pod for ImageNtHeaders32 {
    fn podSize(): usize { return SIZEOF_IMAGE_NT_HEADERS32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageRomHeaders` (`76` bytes).
pub const SIZEOF_IMAGE_ROM_HEADERS: usize = 76;
impl Pod for ImageRomHeaders {
    fn podSize(): usize { return SIZEOF_IMAGE_ROM_HEADERS; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `Guid` (`16` bytes).
pub const SIZEOF_GUID: usize = 16;
impl Pod for Guid {
    fn podSize(): usize { return SIZEOF_GUID; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `AnonObjectHeader` (`32` bytes).
pub const SIZEOF_ANON_OBJECT_HEADER: usize = 32;
impl Pod for AnonObjectHeader {
    fn podSize(): usize { return SIZEOF_ANON_OBJECT_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `AnonObjectHeaderV2` (`44` bytes).
pub const SIZEOF_ANON_OBJECT_HEADER_V2: usize = 44;
impl Pod for AnonObjectHeaderV2 {
    fn podSize(): usize { return SIZEOF_ANON_OBJECT_HEADER_V2; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `AnonObjectHeaderBigobj` (`50` bytes).
pub const SIZEOF_ANON_OBJECT_HEADER_BIGOBJ: usize = 50;
impl Pod for AnonObjectHeaderBigobj {
    fn podSize(): usize { return SIZEOF_ANON_OBJECT_HEADER_BIGOBJ; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSectionHeader` (`40` bytes).
pub const SIZEOF_IMAGE_SECTION_HEADER: usize = 40;
impl Pod for ImageSectionHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_SECTION_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSymbol` (`18` bytes).
pub const SIZEOF_IMAGE_SYMBOL: usize = 18;
impl Pod for ImageSymbol {
    fn podSize(): usize { return SIZEOF_IMAGE_SYMBOL; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSymbolBytes` (`18` bytes).
pub const SIZEOF_IMAGE_SYMBOL_BYTES: usize = 18;
impl Pod for ImageSymbolBytes {
    fn podSize(): usize { return SIZEOF_IMAGE_SYMBOL_BYTES; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSymbolEx` (`20` bytes).
pub const SIZEOF_IMAGE_SYMBOL_EX: usize = 20;
impl Pod for ImageSymbolEx {
    fn podSize(): usize { return SIZEOF_IMAGE_SYMBOL_EX; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSymbolExBytes` (`20` bytes).
pub const SIZEOF_IMAGE_SYMBOL_EX_BYTES: usize = 20;
impl Pod for ImageSymbolExBytes {
    fn podSize(): usize { return SIZEOF_IMAGE_SYMBOL_EX_BYTES; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAuxSymbolTokenDef` (`18` bytes).
pub const SIZEOF_IMAGE_AUX_SYMBOL_TOKEN_DEF: usize = 18;
impl Pod for ImageAuxSymbolTokenDef {
    fn podSize(): usize { return SIZEOF_IMAGE_AUX_SYMBOL_TOKEN_DEF; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAuxSymbolFunction` (`18` bytes).
pub const SIZEOF_IMAGE_AUX_SYMBOL_FUNCTION: usize = 18;
impl Pod for ImageAuxSymbolFunction {
    fn podSize(): usize { return SIZEOF_IMAGE_AUX_SYMBOL_FUNCTION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAuxSymbolFunctionBeginEnd` (`18` bytes).
pub const SIZEOF_IMAGE_AUX_SYMBOL_FUNCTION_BEGIN_END: usize = 18;
impl Pod for ImageAuxSymbolFunctionBeginEnd {
    fn podSize(): usize { return SIZEOF_IMAGE_AUX_SYMBOL_FUNCTION_BEGIN_END; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAuxSymbolWeak` (`8` bytes).
pub const SIZEOF_IMAGE_AUX_SYMBOL_WEAK: usize = 8;
impl Pod for ImageAuxSymbolWeak {
    fn podSize(): usize { return SIZEOF_IMAGE_AUX_SYMBOL_WEAK; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAuxSymbolSection` (`18` bytes).
pub const SIZEOF_IMAGE_AUX_SYMBOL_SECTION: usize = 18;
impl Pod for ImageAuxSymbolSection {
    fn podSize(): usize { return SIZEOF_IMAGE_AUX_SYMBOL_SECTION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAuxSymbolCrc` (`4` bytes).
pub const SIZEOF_IMAGE_AUX_SYMBOL_CRC: usize = 4;
impl Pod for ImageAuxSymbolCrc {
    fn podSize(): usize { return SIZEOF_IMAGE_AUX_SYMBOL_CRC; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageRelocation` (`10` bytes).
pub const SIZEOF_IMAGE_RELOCATION: usize = 10;
impl Pod for ImageRelocation {
    fn podSize(): usize { return SIZEOF_IMAGE_RELOCATION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageLinenumber` (`6` bytes).
pub const SIZEOF_IMAGE_LINENUMBER: usize = 6;
impl Pod for ImageLinenumber {
    fn podSize(): usize { return SIZEOF_IMAGE_LINENUMBER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageBaseRelocation` (`8` bytes).
pub const SIZEOF_IMAGE_BASE_RELOCATION: usize = 8;
impl Pod for ImageBaseRelocation {
    fn podSize(): usize { return SIZEOF_IMAGE_BASE_RELOCATION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageArchiveMemberHeader` (`60` bytes).
pub const SIZEOF_IMAGE_ARCHIVE_MEMBER_HEADER: usize = 60;
impl Pod for ImageArchiveMemberHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_ARCHIVE_MEMBER_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageExportDirectory` (`40` bytes).
pub const SIZEOF_IMAGE_EXPORT_DIRECTORY: usize = 40;
impl Pod for ImageExportDirectory {
    fn podSize(): usize { return SIZEOF_IMAGE_EXPORT_DIRECTORY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageImportByName` (`2` bytes).
pub const SIZEOF_IMAGE_IMPORT_BY_NAME: usize = 2;
impl Pod for ImageImportByName {
    fn podSize(): usize { return SIZEOF_IMAGE_IMPORT_BY_NAME; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageThunkData64` (`8` bytes).
pub const SIZEOF_IMAGE_THUNK_DATA64: usize = 8;
impl Pod for ImageThunkData64 {
    fn podSize(): usize { return SIZEOF_IMAGE_THUNK_DATA64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageThunkData32` (`4` bytes).
pub const SIZEOF_IMAGE_THUNK_DATA32: usize = 4;
impl Pod for ImageThunkData32 {
    fn podSize(): usize { return SIZEOF_IMAGE_THUNK_DATA32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageTlsDirectory64` (`40` bytes).
pub const SIZEOF_IMAGE_TLS_DIRECTORY64: usize = 40;
impl Pod for ImageTlsDirectory64 {
    fn podSize(): usize { return SIZEOF_IMAGE_TLS_DIRECTORY64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageTlsDirectory32` (`24` bytes).
pub const SIZEOF_IMAGE_TLS_DIRECTORY32: usize = 24;
impl Pod for ImageTlsDirectory32 {
    fn podSize(): usize { return SIZEOF_IMAGE_TLS_DIRECTORY32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageImportDescriptor` (`20` bytes).
pub const SIZEOF_IMAGE_IMPORT_DESCRIPTOR: usize = 20;
impl Pod for ImageImportDescriptor {
    fn podSize(): usize { return SIZEOF_IMAGE_IMPORT_DESCRIPTOR; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageBoundImportDescriptor` (`8` bytes).
pub const SIZEOF_IMAGE_BOUND_IMPORT_DESCRIPTOR: usize = 8;
impl Pod for ImageBoundImportDescriptor {
    fn podSize(): usize { return SIZEOF_IMAGE_BOUND_IMPORT_DESCRIPTOR; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageBoundForwarderRef` (`8` bytes).
pub const SIZEOF_IMAGE_BOUND_FORWARDER_REF: usize = 8;
impl Pod for ImageBoundForwarderRef {
    fn podSize(): usize { return SIZEOF_IMAGE_BOUND_FORWARDER_REF; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDelayloadDescriptor` (`32` bytes).
pub const SIZEOF_IMAGE_DELAYLOAD_DESCRIPTOR: usize = 32;
impl Pod for ImageDelayloadDescriptor {
    fn podSize(): usize { return SIZEOF_IMAGE_DELAYLOAD_DESCRIPTOR; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageResourceDirectory` (`16` bytes).
pub const SIZEOF_IMAGE_RESOURCE_DIRECTORY: usize = 16;
impl Pod for ImageResourceDirectory {
    fn podSize(): usize { return SIZEOF_IMAGE_RESOURCE_DIRECTORY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageResourceDirectoryEntry` (`8` bytes).
pub const SIZEOF_IMAGE_RESOURCE_DIRECTORY_ENTRY: usize = 8;
impl Pod for ImageResourceDirectoryEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_RESOURCE_DIRECTORY_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageResourceDirectoryString` (`2` bytes).
pub const SIZEOF_IMAGE_RESOURCE_DIRECTORY_STRING: usize = 2;
impl Pod for ImageResourceDirectoryString {
    fn podSize(): usize { return SIZEOF_IMAGE_RESOURCE_DIRECTORY_STRING; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageResourceDirStringU` (`2` bytes).
pub const SIZEOF_IMAGE_RESOURCE_DIR_STRING_U: usize = 2;
impl Pod for ImageResourceDirStringU {
    fn podSize(): usize { return SIZEOF_IMAGE_RESOURCE_DIR_STRING_U; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageResourceDataEntry` (`16` bytes).
pub const SIZEOF_IMAGE_RESOURCE_DATA_ENTRY: usize = 16;
impl Pod for ImageResourceDataEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_RESOURCE_DATA_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageLoadConfigCodeIntegrity` (`12` bytes).
pub const SIZEOF_IMAGE_LOAD_CONFIG_CODE_INTEGRITY: usize = 12;
impl Pod for ImageLoadConfigCodeIntegrity {
    fn podSize(): usize { return SIZEOF_IMAGE_LOAD_CONFIG_CODE_INTEGRITY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDynamicRelocationTable` (`8` bytes).
pub const SIZEOF_IMAGE_DYNAMIC_RELOCATION_TABLE: usize = 8;
impl Pod for ImageDynamicRelocationTable {
    fn podSize(): usize { return SIZEOF_IMAGE_DYNAMIC_RELOCATION_TABLE; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDynamicRelocation32` (`8` bytes).
pub const SIZEOF_IMAGE_DYNAMIC_RELOCATION32: usize = 8;
impl Pod for ImageDynamicRelocation32 {
    fn podSize(): usize { return SIZEOF_IMAGE_DYNAMIC_RELOCATION32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDynamicRelocation64` (`12` bytes).
pub const SIZEOF_IMAGE_DYNAMIC_RELOCATION64: usize = 12;
impl Pod for ImageDynamicRelocation64 {
    fn podSize(): usize { return SIZEOF_IMAGE_DYNAMIC_RELOCATION64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDynamicRelocation32V2` (`20` bytes).
pub const SIZEOF_IMAGE_DYNAMIC_RELOCATION32_V2: usize = 20;
impl Pod for ImageDynamicRelocation32V2 {
    fn podSize(): usize { return SIZEOF_IMAGE_DYNAMIC_RELOCATION32_V2; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDynamicRelocation64V2` (`24` bytes).
pub const SIZEOF_IMAGE_DYNAMIC_RELOCATION64_V2: usize = 24;
impl Pod for ImageDynamicRelocation64V2 {
    fn podSize(): usize { return SIZEOF_IMAGE_DYNAMIC_RELOCATION64_V2; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImagePrologueDynamicRelocationHeader` (`1` bytes).
pub const SIZEOF_IMAGE_PROLOGUE_DYNAMIC_RELOCATION_HEADER: usize = 1;
impl Pod for ImagePrologueDynamicRelocationHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_PROLOGUE_DYNAMIC_RELOCATION_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageEpilogueDynamicRelocationHeader` (`8` bytes).
pub const SIZEOF_IMAGE_EPILOGUE_DYNAMIC_RELOCATION_HEADER: usize = 8;
impl Pod for ImageEpilogueDynamicRelocationHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_EPILOGUE_DYNAMIC_RELOCATION_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageImportControlTransferDynamicRelocation` (`1` bytes).
pub const SIZEOF_IMAGE_IMPORT_CONTROL_TRANSFER_DYNAMIC_RELOCATION: usize = 1;
impl Pod for ImageImportControlTransferDynamicRelocation {
    fn podSize(): usize { return SIZEOF_IMAGE_IMPORT_CONTROL_TRANSFER_DYNAMIC_RELOCATION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageIndirControlTransferDynamicRelocation` (`1` bytes).
pub const SIZEOF_IMAGE_INDIR_CONTROL_TRANSFER_DYNAMIC_RELOCATION: usize = 1;
impl Pod for ImageIndirControlTransferDynamicRelocation {
    fn podSize(): usize { return SIZEOF_IMAGE_INDIR_CONTROL_TRANSFER_DYNAMIC_RELOCATION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSwitchtableBranchDynamicRelocation` (`1` bytes).
pub const SIZEOF_IMAGE_SWITCHTABLE_BRANCH_DYNAMIC_RELOCATION: usize = 1;
impl Pod for ImageSwitchtableBranchDynamicRelocation {
    fn podSize(): usize { return SIZEOF_IMAGE_SWITCHTABLE_BRANCH_DYNAMIC_RELOCATION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageLoadConfigDirectory32` (`164` bytes).
pub const SIZEOF_IMAGE_LOAD_CONFIG_DIRECTORY32: usize = 164;
impl Pod for ImageLoadConfigDirectory32 {
    fn podSize(): usize { return SIZEOF_IMAGE_LOAD_CONFIG_DIRECTORY32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageLoadConfigDirectory64` (`264` bytes).
pub const SIZEOF_IMAGE_LOAD_CONFIG_DIRECTORY64: usize = 264;
impl Pod for ImageLoadConfigDirectory64 {
    fn podSize(): usize { return SIZEOF_IMAGE_LOAD_CONFIG_DIRECTORY64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageHotPatchInfo` (`28` bytes).
pub const SIZEOF_IMAGE_HOT_PATCH_INFO: usize = 28;
impl Pod for ImageHotPatchInfo {
    fn podSize(): usize { return SIZEOF_IMAGE_HOT_PATCH_INFO; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageHotPatchBase` (`32` bytes).
pub const SIZEOF_IMAGE_HOT_PATCH_BASE: usize = 32;
impl Pod for ImageHotPatchBase {
    fn podSize(): usize { return SIZEOF_IMAGE_HOT_PATCH_BASE; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageHotPatchHashes` (`52` bytes).
pub const SIZEOF_IMAGE_HOT_PATCH_HASHES: usize = 52;
impl Pod for ImageHotPatchHashes {
    fn podSize(): usize { return SIZEOF_IMAGE_HOT_PATCH_HASHES; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageCeRuntimeFunctionEntry` (`4` bytes).
pub const SIZEOF_IMAGE_CE_RUNTIME_FUNCTION_ENTRY: usize = 4;
impl Pod for ImageCeRuntimeFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_CE_RUNTIME_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageArmRuntimeFunctionEntry` (`8` bytes).
pub const SIZEOF_IMAGE_ARM_RUNTIME_FUNCTION_ENTRY: usize = 8;
impl Pod for ImageArmRuntimeFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_ARM_RUNTIME_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageArm64RuntimeFunctionEntry` (`8` bytes).
pub const SIZEOF_IMAGE_ARM64_RUNTIME_FUNCTION_ENTRY: usize = 8;
impl Pod for ImageArm64RuntimeFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_ARM64_RUNTIME_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAlpha64RuntimeFunctionEntry` (`40` bytes).
pub const SIZEOF_IMAGE_ALPHA64_RUNTIME_FUNCTION_ENTRY: usize = 40;
impl Pod for ImageAlpha64RuntimeFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_ALPHA64_RUNTIME_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageAlphaRuntimeFunctionEntry` (`20` bytes).
pub const SIZEOF_IMAGE_ALPHA_RUNTIME_FUNCTION_ENTRY: usize = 20;
impl Pod for ImageAlphaRuntimeFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_ALPHA_RUNTIME_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageRuntimeFunctionEntry` (`12` bytes).
pub const SIZEOF_IMAGE_RUNTIME_FUNCTION_ENTRY: usize = 12;
impl Pod for ImageRuntimeFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_RUNTIME_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageEnclaveConfig32` (`76` bytes).
pub const SIZEOF_IMAGE_ENCLAVE_CONFIG32: usize = 76;
impl Pod for ImageEnclaveConfig32 {
    fn podSize(): usize { return SIZEOF_IMAGE_ENCLAVE_CONFIG32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageEnclaveConfig64` (`80` bytes).
pub const SIZEOF_IMAGE_ENCLAVE_CONFIG64: usize = 80;
impl Pod for ImageEnclaveConfig64 {
    fn podSize(): usize { return SIZEOF_IMAGE_ENCLAVE_CONFIG64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageEnclaveImport` (`80` bytes).
pub const SIZEOF_IMAGE_ENCLAVE_IMPORT: usize = 80;
impl Pod for ImageEnclaveImport {
    fn podSize(): usize { return SIZEOF_IMAGE_ENCLAVE_IMPORT; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDebugDirectory` (`28` bytes).
pub const SIZEOF_IMAGE_DEBUG_DIRECTORY: usize = 28;
impl Pod for ImageDebugDirectory {
    fn podSize(): usize { return SIZEOF_IMAGE_DEBUG_DIRECTORY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageCoffSymbolsHeader` (`32` bytes).
pub const SIZEOF_IMAGE_COFF_SYMBOLS_HEADER: usize = 32;
impl Pod for ImageCoffSymbolsHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_COFF_SYMBOLS_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `FpoData` (`14` bytes).
pub const SIZEOF_FPO_DATA: usize = 14;
impl Pod for FpoData {
    fn podSize(): usize { return SIZEOF_FPO_DATA; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageDebugMisc` (`12` bytes).
pub const SIZEOF_IMAGE_DEBUG_MISC: usize = 12;
impl Pod for ImageDebugMisc {
    fn podSize(): usize { return SIZEOF_IMAGE_DEBUG_MISC; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageFunctionEntry` (`12` bytes).
pub const SIZEOF_IMAGE_FUNCTION_ENTRY: usize = 12;
impl Pod for ImageFunctionEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_FUNCTION_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageFunctionEntry64` (`24` bytes).
pub const SIZEOF_IMAGE_FUNCTION_ENTRY64: usize = 24;
impl Pod for ImageFunctionEntry64 {
    fn podSize(): usize { return SIZEOF_IMAGE_FUNCTION_ENTRY64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageSeparateDebugHeader` (`48` bytes).
pub const SIZEOF_IMAGE_SEPARATE_DEBUG_HEADER: usize = 48;
impl Pod for ImageSeparateDebugHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_SEPARATE_DEBUG_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `NonPagedDebugInfo` (`32` bytes).
pub const SIZEOF_NON_PAGED_DEBUG_INFO: usize = 32;
impl Pod for NonPagedDebugInfo {
    fn podSize(): usize { return SIZEOF_NON_PAGED_DEBUG_INFO; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageArchitectureHeader` (`1` bytes).
pub const SIZEOF_IMAGE_ARCHITECTURE_HEADER: usize = 1;
impl Pod for ImageArchitectureHeader {
    fn podSize(): usize { return SIZEOF_IMAGE_ARCHITECTURE_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageArchitectureEntry` (`8` bytes).
pub const SIZEOF_IMAGE_ARCHITECTURE_ENTRY: usize = 8;
impl Pod for ImageArchitectureEntry {
    fn podSize(): usize { return SIZEOF_IMAGE_ARCHITECTURE_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImportObjectHeader` (`20` bytes).
pub const SIZEOF_IMPORT_OBJECT_HEADER: usize = 20;
impl Pod for ImportObjectHeader {
    fn podSize(): usize { return SIZEOF_IMPORT_OBJECT_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `ImageCor20Header` (`72` bytes).
pub const SIZEOF_IMAGE_COR20_HEADER: usize = 72;
impl Pod for ImageCor20Header {
    fn podSize(): usize { return SIZEOF_IMAGE_COR20_HEADER; }
    fn podAlign(): usize { return 1; }
}

// === MACHO Pod Implementations (67 structs) ===
/// Serialized binary byte size of `DyldCacheHeader` (`508` bytes).
pub const SIZEOF_DYLD_CACHE_HEADER: usize = 508;
impl Pod for DyldCacheHeader {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheMappingInfo` (`32` bytes).
pub const SIZEOF_DYLD_CACHE_MAPPING_INFO: usize = 32;
impl Pod for DyldCacheMappingInfo {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_MAPPING_INFO; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheMappingAndSlideInfo` (`56` bytes).
pub const SIZEOF_DYLD_CACHE_MAPPING_AND_SLIDE_INFO: usize = 56;
impl Pod for DyldCacheMappingAndSlideInfo {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_MAPPING_AND_SLIDE_INFO; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheImageInfo` (`32` bytes).
pub const SIZEOF_DYLD_CACHE_IMAGE_INFO: usize = 32;
impl Pod for DyldCacheImageInfo {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_IMAGE_INFO; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheSlideInfo2` (`12` bytes).
pub const SIZEOF_DYLD_CACHE_SLIDE_INFO2: usize = 12;
impl Pod for DyldCacheSlideInfo2 {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_SLIDE_INFO2; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheSlideInfo3` (`12` bytes).
pub const SIZEOF_DYLD_CACHE_SLIDE_INFO3: usize = 12;
impl Pod for DyldCacheSlideInfo3 {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_SLIDE_INFO3; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheSlidePointer3` (`8` bytes).
pub const SIZEOF_DYLD_CACHE_SLIDE_POINTER3: usize = 8;
impl Pod for DyldCacheSlidePointer3 {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_SLIDE_POINTER3; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheSlideInfo5` (`12` bytes).
pub const SIZEOF_DYLD_CACHE_SLIDE_INFO5: usize = 12;
impl Pod for DyldCacheSlideInfo5 {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_SLIDE_INFO5; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldCacheSlidePointer5` (`8` bytes).
pub const SIZEOF_DYLD_CACHE_SLIDE_POINTER5: usize = 8;
impl Pod for DyldCacheSlidePointer5 {
    fn podSize(): usize { return SIZEOF_DYLD_CACHE_SLIDE_POINTER5; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldSubCacheEntryV1` (`24` bytes).
pub const SIZEOF_DYLD_SUB_CACHE_ENTRY_V1: usize = 24;
impl Pod for DyldSubCacheEntryV1 {
    fn podSize(): usize { return SIZEOF_DYLD_SUB_CACHE_ENTRY_V1; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldSubCacheEntryV2` (`56` bytes).
pub const SIZEOF_DYLD_SUB_CACHE_ENTRY_V2: usize = 56;
impl Pod for DyldSubCacheEntryV2 {
    fn podSize(): usize { return SIZEOF_DYLD_SUB_CACHE_ENTRY_V2; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `FatHeader` (`8` bytes).
pub const SIZEOF_FAT_HEADER: usize = 8;
impl Pod for FatHeader {
    fn podSize(): usize { return SIZEOF_FAT_HEADER; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `FatArch32` (`20` bytes).
pub const SIZEOF_FAT_ARCH32: usize = 20;
impl Pod for FatArch32 {
    fn podSize(): usize { return SIZEOF_FAT_ARCH32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `FatArch64` (`32` bytes).
pub const SIZEOF_FAT_ARCH64: usize = 32;
impl Pod for FatArch64 {
    fn podSize(): usize { return SIZEOF_FAT_ARCH64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachHeader32` (`28` bytes).
pub const SIZEOF_MACH_HEADER32: usize = 28;
impl Pod for MachHeader32 {
    fn podSize(): usize { return SIZEOF_MACH_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachHeader64` (`32` bytes).
pub const SIZEOF_MACH_HEADER64: usize = 32;
impl Pod for MachHeader64 {
    fn podSize(): usize { return SIZEOF_MACH_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOLoadCommand` (`8` bytes).
pub const SIZEOF_MACH_OLOAD_COMMAND: usize = 8;
impl Pod for MachOLoadCommand {
    fn podSize(): usize { return SIZEOF_MACH_OLOAD_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOLcStr` (`4` bytes).
pub const SIZEOF_MACH_OLC_STR: usize = 4;
impl Pod for MachOLcStr {
    fn podSize(): usize { return SIZEOF_MACH_OLC_STR; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSegmentCommand32` (`56` bytes).
pub const SIZEOF_MACH_OSEGMENT_COMMAND32: usize = 56;
impl Pod for MachOSegmentCommand32 {
    fn podSize(): usize { return SIZEOF_MACH_OSEGMENT_COMMAND32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSegmentCommand64` (`72` bytes).
pub const SIZEOF_MACH_OSEGMENT_COMMAND64: usize = 72;
impl Pod for MachOSegmentCommand64 {
    fn podSize(): usize { return SIZEOF_MACH_OSEGMENT_COMMAND64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSection32` (`68` bytes).
pub const SIZEOF_MACH_OSECTION32: usize = 68;
impl Pod for MachOSection32 {
    fn podSize(): usize { return SIZEOF_MACH_OSECTION32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSection64` (`80` bytes).
pub const SIZEOF_MACH_OSECTION64: usize = 80;
impl Pod for MachOSection64 {
    fn podSize(): usize { return SIZEOF_MACH_OSECTION64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOFvmlib` (`12` bytes).
pub const SIZEOF_MACH_OFVMLIB: usize = 12;
impl Pod for MachOFvmlib {
    fn podSize(): usize { return SIZEOF_MACH_OFVMLIB; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOFvmlibCommand` (`20` bytes).
pub const SIZEOF_MACH_OFVMLIB_COMMAND: usize = 20;
impl Pod for MachOFvmlibCommand {
    fn podSize(): usize { return SIZEOF_MACH_OFVMLIB_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylib` (`16` bytes).
pub const SIZEOF_MACH_ODYLIB: usize = 16;
impl Pod for MachODylib {
    fn podSize(): usize { return SIZEOF_MACH_ODYLIB; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylibCommand` (`24` bytes).
pub const SIZEOF_MACH_ODYLIB_COMMAND: usize = 24;
impl Pod for MachODylibCommand {
    fn podSize(): usize { return SIZEOF_MACH_ODYLIB_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSubFrameworkCommand` (`12` bytes).
pub const SIZEOF_MACH_OSUB_FRAMEWORK_COMMAND: usize = 12;
impl Pod for MachOSubFrameworkCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSUB_FRAMEWORK_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSubClientCommand` (`12` bytes).
pub const SIZEOF_MACH_OSUB_CLIENT_COMMAND: usize = 12;
impl Pod for MachOSubClientCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSUB_CLIENT_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSubUmbrellaCommand` (`12` bytes).
pub const SIZEOF_MACH_OSUB_UMBRELLA_COMMAND: usize = 12;
impl Pod for MachOSubUmbrellaCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSUB_UMBRELLA_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSubLibraryCommand` (`12` bytes).
pub const SIZEOF_MACH_OSUB_LIBRARY_COMMAND: usize = 12;
impl Pod for MachOSubLibraryCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSUB_LIBRARY_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOPreboundDylibCommand` (`20` bytes).
pub const SIZEOF_MACH_OPREBOUND_DYLIB_COMMAND: usize = 20;
impl Pod for MachOPreboundDylibCommand {
    fn podSize(): usize { return SIZEOF_MACH_OPREBOUND_DYLIB_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylinkerCommand` (`12` bytes).
pub const SIZEOF_MACH_ODYLINKER_COMMAND: usize = 12;
impl Pod for MachODylinkerCommand {
    fn podSize(): usize { return SIZEOF_MACH_ODYLINKER_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOThreadCommand` (`8` bytes).
pub const SIZEOF_MACH_OTHREAD_COMMAND: usize = 8;
impl Pod for MachOThreadCommand {
    fn podSize(): usize { return SIZEOF_MACH_OTHREAD_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachORoutinesCommand32` (`36` bytes).
pub const SIZEOF_MACH_OROUTINES_COMMAND32: usize = 36;
impl Pod for MachORoutinesCommand32 {
    fn podSize(): usize { return SIZEOF_MACH_OROUTINES_COMMAND32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachORoutinesCommand64` (`68` bytes).
pub const SIZEOF_MACH_OROUTINES_COMMAND64: usize = 68;
impl Pod for MachORoutinesCommand64 {
    fn podSize(): usize { return SIZEOF_MACH_OROUTINES_COMMAND64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSymtabCommand` (`24` bytes).
pub const SIZEOF_MACH_OSYMTAB_COMMAND: usize = 24;
impl Pod for MachOSymtabCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSYMTAB_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODysymtabCommand` (`52` bytes).
pub const SIZEOF_MACH_ODYSYMTAB_COMMAND: usize = 52;
impl Pod for MachODysymtabCommand {
    fn podSize(): usize { return SIZEOF_MACH_ODYSYMTAB_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylibTableOfContents` (`8` bytes).
pub const SIZEOF_MACH_ODYLIB_TABLE_OF_CONTENTS: usize = 8;
impl Pod for MachODylibTableOfContents {
    fn podSize(): usize { return SIZEOF_MACH_ODYLIB_TABLE_OF_CONTENTS; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylibModule32` (`52` bytes).
pub const SIZEOF_MACH_ODYLIB_MODULE32: usize = 52;
impl Pod for MachODylibModule32 {
    fn podSize(): usize { return SIZEOF_MACH_ODYLIB_MODULE32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylibModule64` (`56` bytes).
pub const SIZEOF_MACH_ODYLIB_MODULE64: usize = 56;
impl Pod for MachODylibModule64 {
    fn podSize(): usize { return SIZEOF_MACH_ODYLIB_MODULE64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODylibReference` (`1` bytes).
pub const SIZEOF_MACH_ODYLIB_REFERENCE: usize = 1;
impl Pod for MachODylibReference {
    fn podSize(): usize { return SIZEOF_MACH_ODYLIB_REFERENCE; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOTwolevelHintsCommand` (`16` bytes).
pub const SIZEOF_MACH_OTWOLEVEL_HINTS_COMMAND: usize = 16;
impl Pod for MachOTwolevelHintsCommand {
    fn podSize(): usize { return SIZEOF_MACH_OTWOLEVEL_HINTS_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOTwolevelHint` (`1` bytes).
pub const SIZEOF_MACH_OTWOLEVEL_HINT: usize = 1;
impl Pod for MachOTwolevelHint {
    fn podSize(): usize { return SIZEOF_MACH_OTWOLEVEL_HINT; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOPrebindCksumCommand` (`12` bytes).
pub const SIZEOF_MACH_OPREBIND_CKSUM_COMMAND: usize = 12;
impl Pod for MachOPrebindCksumCommand {
    fn podSize(): usize { return SIZEOF_MACH_OPREBIND_CKSUM_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOUuidCommand` (`24` bytes).
pub const SIZEOF_MACH_OUUID_COMMAND: usize = 24;
impl Pod for MachOUuidCommand {
    fn podSize(): usize { return SIZEOF_MACH_OUUID_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachORpathCommand` (`12` bytes).
pub const SIZEOF_MACH_ORPATH_COMMAND: usize = 12;
impl Pod for MachORpathCommand {
    fn podSize(): usize { return SIZEOF_MACH_ORPATH_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOLinkeditDataCommand` (`16` bytes).
pub const SIZEOF_MACH_OLINKEDIT_DATA_COMMAND: usize = 16;
impl Pod for MachOLinkeditDataCommand {
    fn podSize(): usize { return SIZEOF_MACH_OLINKEDIT_DATA_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOFilesetEntryCommand` (`32` bytes).
pub const SIZEOF_MACH_OFILESET_ENTRY_COMMAND: usize = 32;
impl Pod for MachOFilesetEntryCommand {
    fn podSize(): usize { return SIZEOF_MACH_OFILESET_ENTRY_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOEncryptionInfoCommand32` (`20` bytes).
pub const SIZEOF_MACH_OENCRYPTION_INFO_COMMAND32: usize = 20;
impl Pod for MachOEncryptionInfoCommand32 {
    fn podSize(): usize { return SIZEOF_MACH_OENCRYPTION_INFO_COMMAND32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOEncryptionInfoCommand64` (`24` bytes).
pub const SIZEOF_MACH_OENCRYPTION_INFO_COMMAND64: usize = 24;
impl Pod for MachOEncryptionInfoCommand64 {
    fn podSize(): usize { return SIZEOF_MACH_OENCRYPTION_INFO_COMMAND64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOVersionMinCommand` (`16` bytes).
pub const SIZEOF_MACH_OVERSION_MIN_COMMAND: usize = 16;
impl Pod for MachOVersionMinCommand {
    fn podSize(): usize { return SIZEOF_MACH_OVERSION_MIN_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOBuildVersionCommand` (`24` bytes).
pub const SIZEOF_MACH_OBUILD_VERSION_COMMAND: usize = 24;
impl Pod for MachOBuildVersionCommand {
    fn podSize(): usize { return SIZEOF_MACH_OBUILD_VERSION_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOBuildToolVersion` (`8` bytes).
pub const SIZEOF_MACH_OBUILD_TOOL_VERSION: usize = 8;
impl Pod for MachOBuildToolVersion {
    fn podSize(): usize { return SIZEOF_MACH_OBUILD_TOOL_VERSION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `DyldInfoCommand` (`28` bytes).
pub const SIZEOF_DYLD_INFO_COMMAND: usize = 28;
impl Pod for DyldInfoCommand {
    fn podSize(): usize { return SIZEOF_DYLD_INFO_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOLinkerOptionCommand` (`12` bytes).
pub const SIZEOF_MACH_OLINKER_OPTION_COMMAND: usize = 12;
impl Pod for MachOLinkerOptionCommand {
    fn podSize(): usize { return SIZEOF_MACH_OLINKER_OPTION_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSymsegCommand` (`16` bytes).
pub const SIZEOF_MACH_OSYMSEG_COMMAND: usize = 16;
impl Pod for MachOSymsegCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSYMSEG_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOIdentCommand` (`8` bytes).
pub const SIZEOF_MACH_OIDENT_COMMAND: usize = 8;
impl Pod for MachOIdentCommand {
    fn podSize(): usize { return SIZEOF_MACH_OIDENT_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOFvmfileCommand` (`16` bytes).
pub const SIZEOF_MACH_OFVMFILE_COMMAND: usize = 16;
impl Pod for MachOFvmfileCommand {
    fn podSize(): usize { return SIZEOF_MACH_OFVMFILE_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOEntryPointCommand` (`24` bytes).
pub const SIZEOF_MACH_OENTRY_POINT_COMMAND: usize = 24;
impl Pod for MachOEntryPointCommand {
    fn podSize(): usize { return SIZEOF_MACH_OENTRY_POINT_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOSourceVersionCommand` (`16` bytes).
pub const SIZEOF_MACH_OSOURCE_VERSION_COMMAND: usize = 16;
impl Pod for MachOSourceVersionCommand {
    fn podSize(): usize { return SIZEOF_MACH_OSOURCE_VERSION_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachODataInCodeEntry` (`8` bytes).
pub const SIZEOF_MACH_ODATA_IN_CODE_ENTRY: usize = 8;
impl Pod for MachODataInCodeEntry {
    fn podSize(): usize { return SIZEOF_MACH_ODATA_IN_CODE_ENTRY; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachONoteCommand` (`40` bytes).
pub const SIZEOF_MACH_ONOTE_COMMAND: usize = 40;
impl Pod for MachONoteCommand {
    fn podSize(): usize { return SIZEOF_MACH_ONOTE_COMMAND; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachONlist32` (`12` bytes).
pub const SIZEOF_MACH_ONLIST32: usize = 12;
impl Pod for MachONlist32 {
    fn podSize(): usize { return SIZEOF_MACH_ONLIST32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachONlist64` (`16` bytes).
pub const SIZEOF_MACH_ONLIST64: usize = 16;
impl Pod for MachONlist64 {
    fn podSize(): usize { return SIZEOF_MACH_ONLIST64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachORelocation` (`8` bytes).
pub const SIZEOF_MACH_ORELOCATION: usize = 8;
impl Pod for MachORelocation {
    fn podSize(): usize { return SIZEOF_MACH_ORELOCATION; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachORelocationInfo` (`12` bytes).
pub const SIZEOF_MACH_ORELOCATION_INFO: usize = 12;
impl Pod for MachORelocationInfo {
    fn podSize(): usize { return SIZEOF_MACH_ORELOCATION_INFO; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `MachOScatteredRelocationInfo` (`11` bytes).
pub const SIZEOF_MACH_OSCATTERED_RELOCATION_INFO: usize = 11;
impl Pod for MachOScatteredRelocationInfo {
    fn podSize(): usize { return SIZEOF_MACH_OSCATTERED_RELOCATION_INFO; }
    fn podAlign(): usize { return 1; }
}

// === XCOFF Pod Implementations (23 structs) ===
/// Serialized binary byte size of `XcoffFileHeader32` (`20` bytes).
pub const SIZEOF_XCOFF_FILE_HEADER32: usize = 20;
impl Pod for XcoffFileHeader32 {
    fn podSize(): usize { return SIZEOF_XCOFF_FILE_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffFileHeader64` (`24` bytes).
pub const SIZEOF_XCOFF_FILE_HEADER64: usize = 24;
impl Pod for XcoffFileHeader64 {
    fn podSize(): usize { return SIZEOF_XCOFF_FILE_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffAuxHeader32` (`72` bytes).
pub const SIZEOF_XCOFF_AUX_HEADER32: usize = 72;
impl Pod for XcoffAuxHeader32 {
    fn podSize(): usize { return SIZEOF_XCOFF_AUX_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffAuxHeader64` (`120` bytes).
pub const SIZEOF_XCOFF_AUX_HEADER64: usize = 120;
impl Pod for XcoffAuxHeader64 {
    fn podSize(): usize { return SIZEOF_XCOFF_AUX_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffSectionHeader32` (`40` bytes).
pub const SIZEOF_XCOFF_SECTION_HEADER32: usize = 40;
impl Pod for XcoffSectionHeader32 {
    fn podSize(): usize { return SIZEOF_XCOFF_SECTION_HEADER32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffSectionHeader64` (`72` bytes).
pub const SIZEOF_XCOFF_SECTION_HEADER64: usize = 72;
impl Pod for XcoffSectionHeader64 {
    fn podSize(): usize { return SIZEOF_XCOFF_SECTION_HEADER64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffSymbolBytes` (`18` bytes).
pub const SIZEOF_XCOFF_SYMBOL_BYTES: usize = 18;
impl Pod for XcoffSymbolBytes {
    fn podSize(): usize { return SIZEOF_XCOFF_SYMBOL_BYTES; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffSymbol32` (`18` bytes).
pub const SIZEOF_XCOFF_SYMBOL32: usize = 18;
impl Pod for XcoffSymbol32 {
    fn podSize(): usize { return SIZEOF_XCOFF_SYMBOL32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffSymbol64` (`18` bytes).
pub const SIZEOF_XCOFF_SYMBOL64: usize = 18;
impl Pod for XcoffSymbol64 {
    fn podSize(): usize { return SIZEOF_XCOFF_SYMBOL64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffFileAux32` (`18` bytes).
pub const SIZEOF_XCOFF_FILE_AUX32: usize = 18;
impl Pod for XcoffFileAux32 {
    fn podSize(): usize { return SIZEOF_XCOFF_FILE_AUX32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffFileAux64` (`18` bytes).
pub const SIZEOF_XCOFF_FILE_AUX64: usize = 18;
impl Pod for XcoffFileAux64 {
    fn podSize(): usize { return SIZEOF_XCOFF_FILE_AUX64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffCsectAux32` (`18` bytes).
pub const SIZEOF_XCOFF_CSECT_AUX32: usize = 18;
impl Pod for XcoffCsectAux32 {
    fn podSize(): usize { return SIZEOF_XCOFF_CSECT_AUX32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffCsectAux64` (`18` bytes).
pub const SIZEOF_XCOFF_CSECT_AUX64: usize = 18;
impl Pod for XcoffCsectAux64 {
    fn podSize(): usize { return SIZEOF_XCOFF_CSECT_AUX64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffFunAux32` (`18` bytes).
pub const SIZEOF_XCOFF_FUN_AUX32: usize = 18;
impl Pod for XcoffFunAux32 {
    fn podSize(): usize { return SIZEOF_XCOFF_FUN_AUX32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffFunAux64` (`18` bytes).
pub const SIZEOF_XCOFF_FUN_AUX64: usize = 18;
impl Pod for XcoffFunAux64 {
    fn podSize(): usize { return SIZEOF_XCOFF_FUN_AUX64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffExpAux` (`18` bytes).
pub const SIZEOF_XCOFF_EXP_AUX: usize = 18;
impl Pod for XcoffExpAux {
    fn podSize(): usize { return SIZEOF_XCOFF_EXP_AUX; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffBlockAux32` (`18` bytes).
pub const SIZEOF_XCOFF_BLOCK_AUX32: usize = 18;
impl Pod for XcoffBlockAux32 {
    fn podSize(): usize { return SIZEOF_XCOFF_BLOCK_AUX32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffBlockAux64` (`18` bytes).
pub const SIZEOF_XCOFF_BLOCK_AUX64: usize = 18;
impl Pod for XcoffBlockAux64 {
    fn podSize(): usize { return SIZEOF_XCOFF_BLOCK_AUX64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffStatAux` (`18` bytes).
pub const SIZEOF_XCOFF_STAT_AUX: usize = 18;
impl Pod for XcoffStatAux {
    fn podSize(): usize { return SIZEOF_XCOFF_STAT_AUX; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffDwarfAux32` (`18` bytes).
pub const SIZEOF_XCOFF_DWARF_AUX32: usize = 18;
impl Pod for XcoffDwarfAux32 {
    fn podSize(): usize { return SIZEOF_XCOFF_DWARF_AUX32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffDwarfAux64` (`18` bytes).
pub const SIZEOF_XCOFF_DWARF_AUX64: usize = 18;
impl Pod for XcoffDwarfAux64 {
    fn podSize(): usize { return SIZEOF_XCOFF_DWARF_AUX64; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffRel32` (`10` bytes).
pub const SIZEOF_XCOFF_REL32: usize = 10;
impl Pod for XcoffRel32 {
    fn podSize(): usize { return SIZEOF_XCOFF_REL32; }
    fn podAlign(): usize { return 1; }
}

/// Serialized binary byte size of `XcoffRel64` (`14` bytes).
pub const SIZEOF_XCOFF_REL64: usize = 14;
impl Pod for XcoffRel64 {
    fn podSize(): usize { return SIZEOF_XCOFF_REL64; }
    fn podAlign(): usize { return 1; }
}
