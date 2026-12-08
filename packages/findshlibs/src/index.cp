// Source: crates.io/findshlibs@0.10.2 (https://github.com/gimli-rs/findshlibs, MIT OR Apache-2.0) | Upstream LOC: 1598 -> CP LOC: 1370 (85.7%)
//
// Cross-platform shared library enumeration, SVMA/AVMA/Bias address translation,
// and ELF / Mach-O / PE-COFF metadata parsing ported to pure CP.
const builtin = @import("builtin");

import { LinuxSharedLibrary, LinuxSegment, LinuxSegmentIter } from "./linux.cp";
import { MacSharedLibrary, MacSegment, MacSegmentIter } from "./macos.cp";
import { WinSharedLibrary, WinSegment, WinSegmentIter } from "./windows.cp";
import { UnsupportedSharedLibrary, UnsupportedSegment, UnsupportedSegmentIter } from "./unsupported.cp";

export {
    TARGET_SUPPORTED,
    Svma,
    Avma,
    Bias,
    IterationControl,
    PeSignatureData,
    PdbSignatureData,
    SharedLibraryId,
} from "./types.cp";

export {
    UnsupportedSegment,
    UnsupportedSegmentIter,
    UnsupportedSharedLibrary,
} from "./unsupported.cp";

export {
    PT_NULL,
    PT_LOAD,
    PT_DYNAMIC,
    PT_INTERP,
    PT_NOTE,
    PT_SHLIB,
    PT_PHDR,
    PT_TLS,
    PT_GNU_EH_FRAME,
    PT_GNU_STACK,
    PT_GNU_RELRO,
    PF_X,
    PF_W,
    PF_R,
    NT_GNU_BUILD_ID,
    Elf64Phdr,
    ElfNhdr,
    ElfNote,
    ElfNoteIter,
    parseGnuBuildId,
    LinuxSegment,
    LinuxSegmentIter,
    LinuxSharedLibrary,
    ProcMapEntry,
    parseProcMapsLine,
    iterateProcMaps,
} from "./linux.cp";

export {
    MH_MAGIC,
    MH_MAGIC_64,
    LC_SEGMENT,
    LC_SEGMENT_64,
    LC_UUID,
    MachHeader64,
    SegmentCommand64,
    MacSegment,
    MacSegmentIter,
    ParsedMachO,
    parseMachO64,
    MacSharedLibrary,
} from "./macos.cp";

export {
    IMAGE_DOS_SIGNATURE,
    IMAGE_NT_SIGNATURE,
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_MEM_EXECUTE,
    CV_SIGNATURE_RSDS,
    PeSectionHeader,
    CodeViewPdb70,
    parseCodeViewPdb70,
    WinSegment,
    WinSegmentIter,
    ParsedPeImage,
    parsePeHeaders,
    WinSharedLibrary,
} from "./windows.cp";

/// Platform-native `SharedLibrary` type alias for the current compilation target.
pub const TargetSharedLibrary = switch (builtin.os.tag) {
    .linux => LinuxSharedLibrary,
    .macos, .ios => MacSharedLibrary,
    .windows => WinSharedLibrary,
    else => UnsupportedSharedLibrary,
};

/// Platform-native `Segment` type alias for the current compilation target.
pub const TargetSegment = switch (builtin.os.tag) {
    .linux => LinuxSegment,
    .macos, .ios => MacSegment,
    .windows => WinSegment,
    else => UnsupportedSegment,
};
