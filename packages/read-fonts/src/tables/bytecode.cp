// TrueType Hinting Bytecode Decoder, Opcode Metadata & Program Diagnostics.
//
// Ported from `read_fonts::tables::glyf::bytecode` (crates.io/read-fonts@0.47.0).
// Supports:
// - `Opcode` (all 256 TrueType opcodes with FreeType-compatible names,
//   instruction byte lengths, operand counts, and semantic categories)
// - `InlineOperands` & `InlineOperandsIter` (zero-copy byte/word operand views)
// - `Instruction` (decoded opcode, inline operands, and program counter)
// - `Program` (`Font` / `ControlValue` / `Glyph`)
// - `DecodeError`, `HintErrorKind`, `HintError`
// - `BytecodeDecoder` (`decodeNext`, `decodeAll`, `validate`, `countInstructions`)
// - `BytecodeEncoder` & `ProgramAnalysis`

const std = @import("std");
import {
    FontData,
    Cursor,
    ReadError,
    U16Array,
    I16Array,
    U32Array,
    Offset16Array,
    Offset32Array,
    Limits,
    checkedMulUsize,
    checkedAddUsize,
} from "../font_data.cp";
import {
    Tag,
    Fixed,
    F2Dot14,
    FWord,
    UfWord,
    GlyphId,
    GlyphId16,
    NameId,
    Offset16,
    Offset32,
    Version16Dot16,
    MajorMinor,
    BoundingBoxI32,
    PointI32,
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
} from "../../../font-types/src/index.cp";

// ============================================================================
// Program Source Identifier
// ============================================================================

/// Identifies which TrueType bytecode program is being decoded or executed.
pub enum Program {
    /// Font program (`fpgm` table) — defines reusable functions.
    Font,
    /// Control Value Program (`prep` table) — runs when font size/transform changes.
    ControlValue,
    /// Glyph program (`glyf` table) — hints an individual glyph outline.
    Glyph,
}

/// Return the 4-byte OpenType table tag for a `Program`.
pub fn programTag(prog: Program): Tag {
    if (prog == Program.Font) return Tag.new(['f', 'p', 'g', 'm']);
    if (prog == Program.ControlValue) return Tag.new(['p', 'r', 'e', 'p']);
    return Tag.new(['g', 'l', 'y', 'f']);
}

/// Return the short table name (`"fpgm"`, `"prep"`, or `"glyf"`) for a `Program`.
pub fn programName(prog: Program): []const u8 {
    if (prog == Program.Font) return "fpgm";
    if (prog == Program.ControlValue) return "prep";
    return "glyf";
}

// ============================================================================
// Decode & Hinting Errors
// ============================================================================

/// Error returned when TrueType bytecode is truncated or malformed.
pub err DecodeError {
    /// Unexpected end of bytecode stream while reading inline operands or count byte.
    UnexpectedEndOfBytecode,
    /// Memory allocation failed while materializing decoded instructions.
    OutOfMemory,
    /// Seek or program counter offset is out of bounds.
    InvalidProgramCounter,
}

/// Semantic category of TrueType hinting runtime errors (`read_fonts::tables::glyf::bytecode::HintErrorKind`).
pub enum HintErrorKind {
    UnexpectedEndOfBytecode,
    UnhandledOpcode,
    DefinitionInGlyphProgram,
    NestedDefinition,
    DefinitionTooLarge,
    TooManyDefinitions,
    InvalidDefinition,
    ValueStackOverflow,
    ValueStackUnderflow,
    CallStackOverflow,
    CallStackUnderflow,
    InvalidStackValue,
    InvalidPointIndex,
    InvalidPointRange,
    InvalidContourIndex,
    InvalidCvtIndex,
    InvalidStorageIndex,
    DivideByZero,
    InvalidZoneIndex,
    NegativeLoopCounter,
    InvalidJump,
    ExceededExecutionBudget,
}

/// Return a human-readable description for a `HintErrorKind`.
pub fn hintErrorKindMessage(kind: HintErrorKind): []const u8 {
    switch (kind) {
        HintErrorKind.UnexpectedEndOfBytecode => return "unexpected end of bytecode",
        HintErrorKind.UnhandledOpcode => return "unhandled instruction opcode",
        HintErrorKind.DefinitionInGlyphProgram => return "function or instruction definition present in glyph program",
        HintErrorKind.NestedDefinition => return "nested function or instruction definition",
        HintErrorKind.DefinitionTooLarge => return "function or instruction definition exceeded the maximum size of 64k",
        HintErrorKind.TooManyDefinitions => return "too many function or instruction definitions",
        HintErrorKind.InvalidDefinition => return "function or instruction definition not found",
        HintErrorKind.ValueStackOverflow => return "value stack overflow",
        HintErrorKind.ValueStackUnderflow => return "value stack underflow",
        HintErrorKind.CallStackOverflow => return "call stack overflow",
        HintErrorKind.CallStackUnderflow => return "call stack underflow",
        HintErrorKind.InvalidStackValue => return "stack value was invalid for the current operation",
        HintErrorKind.InvalidPointIndex => return "point index was out of bounds",
        HintErrorKind.InvalidPointRange => return "point range was out of bounds",
        HintErrorKind.InvalidContourIndex => return "contour index was out of bounds",
        HintErrorKind.InvalidCvtIndex => return "cvt index was out of bounds",
        HintErrorKind.InvalidStorageIndex => return "storage area index was out of bounds",
        HintErrorKind.DivideByZero => return "attempt to divide by 0",
        HintErrorKind.InvalidZoneIndex => return "zone index was invalid (only 0 or 1 are permitted)",
        HintErrorKind.NegativeLoopCounter => return "attempt to set the loop counter to a negative value",
        HintErrorKind.InvalidJump => return "the target of a jump instruction was invalid",
        HintErrorKind.ExceededExecutionBudget => return "too many instructions executed",
    }
}

/// Detailed TrueType hinting error carrying program location and context.
pub struct HintError {
    pub program: Program;
    pub glyphId: GlyphId?;
    pub pc: usize;
    pub opcode: Opcode?;
    pub kind: HintErrorKind;
    /// Optional numeric payload (e.g. invalid index, stack value, or range start).
    pub value: i64;
    /// Optional secondary payload (e.g. range end for `InvalidPointRange`).
    pub value2: i64;

    pub static fn new(program: Program, pc: usize, kind: HintErrorKind): HintError {
        return HintError {
            program: program,
            glyphId: null,
            pc: pc,
            opcode: null,
            kind: kind,
            value: 0,
            value2: 0,
        };
    }

    pub static fn withContext(
        program: Program,
        glyphId: GlyphId?,
        pc: usize,
        opcode: Opcode?,
        kind: HintErrorKind,
    ): HintError {
        return HintError {
            program: program,
            glyphId: glyphId,
            pc: pc,
            opcode: opcode,
            kind: kind,
            value: 0,
            value2: 0,
        };
    }

    pub fn message(): []const u8 {
        return hintErrorKindMessage(_.kind);
    }
}

// ============================================================================
// Opcode Categories & MDRP/MIRP Distance Color / Flags
// ============================================================================

/// High-level semantic category of a TrueType instruction opcode.
pub enum OpcodeCategory {
    /// Push inline bytes or words onto the stack (`PUSHB*`, `PUSHW*`, `NPUSHB`, `NPUSHW`).
    Push,
    /// Manage the graphics state (vectors, reference points, zones, loop counter, rounding).
    GraphicsState,
    /// Stack manipulation (`DUP`, `POP`, `CLEAR`, `SWAP`, `DEPTH`, `CINDEX`, `MINDEX`, `ROLL`).
    Stack,
    /// Storage area and CVT reads/writes (`RS`, `WS`, `RCVT`, `WCVTP`, `WCVTF`).
    StorageAndCvt,
    /// Point movement and outline manipulation (`MDAP`, `MIAP`, `MDRP`, `MIRP`, `SHP`, `IP`, `IUP`, ...).
    Outline,
    /// Control flow and function definitions (`IF`, `ELSE`, `EIF`, `JMPR`, `JROT`, `JROF`, `FDEF`, `ENDF`, `CALL`, `LOOPCALL`, `IDEF`).
    ControlFlow,
    /// Arithmetic, comparison, logical, and rounding operations (`ADD`, `SUB`, `MUL`, `DIV`, `LT`, `AND`, `ROUND`, ...).
    ArithmeticAndLogic,
    /// Delta exceptions (`DELTAP1..3`, `DELTAC1..3`).
    Delta,
    /// Metrics, environment, and variation queries (`MPPEM`, `MPS`, `GETINFO`, `GETVARIATION`, `GETDATA`, `SCANCTRL`, `SCANTYPE`, `INSTCTRL`).
    Environment,
    /// Reserved / undefined / deprecated opcode slot.
    Reserved,
}

/// Engine compensation distance color encoded in bits 0..1 of `ROUND`, `NROUND`, `MDRP`, `MIRP`.
pub enum DistanceColor {
    Gray,
    Black,
    White,
    Reserved,
}

/// Decoded 5-bit flag field embedded in `MDRP` (0xC0..0xDF) and `MIRP` (0xE0..0xFF) opcodes.
pub struct MdrpMirpFlags {
    /// Bit 4 (0x10): Set `rp0` to the moved point after moving.
    pub setRp0: bool;
    /// Bit 3 (0x08): Keep distance >= minimum distance.
    pub keepMinDistance: bool;
    /// Bit 2 (0x04): Round the distance according to current round state.
    pub roundDistance: bool;
    /// Bits 0..1 (0x03): Engine compensation color (Gray / Black / White).
    pub color: DistanceColor;

    pub static fn fromOpcodeByte(byte: u8): MdrpMirpFlags {
        const cBits: u8 = byte & 0x03;
        let color = DistanceColor.Gray;
        if (cBits == 1) {
            color = DistanceColor.Black;
        } else if (cBits == 2) {
            color = DistanceColor.White;
        } else if (cBits == 3) {
            color = DistanceColor.Reserved;
        }
        return MdrpMirpFlags {
            setRp0: (byte & 0x10) != 0,
            keepMinDistance: (byte & 0x08) != 0,
            roundDistance: (byte & 0x04) != 0,
            color: color,
        };
    }
}

// ============================================================================
// Opcode — Complete 256-Entry TrueType Instruction Set
// ============================================================================

/// Operation code for a TrueType bytecode instruction (0x00..=0xFF).
///
/// Mirrors `read_fonts::tables::glyf::bytecode::Opcode` with a 1:1 mapping
/// between all 256 byte values and `Opcode` variants.
pub struct Opcode {
    pub raw: u8;

    // 0x00 .. 0x0F: Vectors & Intersection
    pub const SVTCA0: Opcode = Opcode { raw: 0x00 };
    pub const SVTCA1: Opcode = Opcode { raw: 0x01 };
    pub const SPVTCA0: Opcode = Opcode { raw: 0x02 };
    pub const SPVTCA1: Opcode = Opcode { raw: 0x03 };
    pub const SFVTCA0: Opcode = Opcode { raw: 0x04 };
    pub const SFVTCA1: Opcode = Opcode { raw: 0x05 };
    pub const SPVTL0: Opcode = Opcode { raw: 0x06 };
    pub const SPVTL1: Opcode = Opcode { raw: 0x07 };
    pub const SFVTL0: Opcode = Opcode { raw: 0x08 };
    pub const SFVTL1: Opcode = Opcode { raw: 0x09 };
    pub const SPVFS: Opcode = Opcode { raw: 0x0A };
    pub const SFVFS: Opcode = Opcode { raw: 0x0B };
    pub const GPV: Opcode = Opcode { raw: 0x0C };
    pub const GFV: Opcode = Opcode { raw: 0x0D };
    pub const SFVTPV: Opcode = Opcode { raw: 0x0E };
    pub const ISECT: Opcode = Opcode { raw: 0x0F };

    // 0x10 .. 0x1F: Reference Points, Zones, Loop, Rounding, Control Flow
    pub const SRP0: Opcode = Opcode { raw: 0x10 };
    pub const SRP1: Opcode = Opcode { raw: 0x11 };
    pub const SRP2: Opcode = Opcode { raw: 0x12 };
    pub const SZP0: Opcode = Opcode { raw: 0x13 };
    pub const SZP1: Opcode = Opcode { raw: 0x14 };
    pub const SZP2: Opcode = Opcode { raw: 0x15 };
    pub const SZPS: Opcode = Opcode { raw: 0x16 };
    pub const SLOOP: Opcode = Opcode { raw: 0x17 };
    pub const RTG: Opcode = Opcode { raw: 0x18 };
    pub const RTHG: Opcode = Opcode { raw: 0x19 };
    pub const SMD: Opcode = Opcode { raw: 0x1A };
    pub const ELSE: Opcode = Opcode { raw: 0x1B };
    pub const JMPR: Opcode = Opcode { raw: 0x1C };
    pub const SCVTCI: Opcode = Opcode { raw: 0x1D };
    pub const SSWCI: Opcode = Opcode { raw: 0x1E };
    pub const SSW: Opcode = Opcode { raw: 0x1F };

    // 0x20 .. 0x2F: Stack, Functions, MDAP
    pub const DUP: Opcode = Opcode { raw: 0x20 };
    pub const POP: Opcode = Opcode { raw: 0x21 };
    pub const CLEAR: Opcode = Opcode { raw: 0x22 };
    pub const SWAP: Opcode = Opcode { raw: 0x23 };
    pub const DEPTH: Opcode = Opcode { raw: 0x24 };
    pub const CINDEX: Opcode = Opcode { raw: 0x25 };
    pub const MINDEX: Opcode = Opcode { raw: 0x26 };
    pub const ALIGNPTS: Opcode = Opcode { raw: 0x27 };
    pub const INS28: Opcode = Opcode { raw: 0x28 };
    pub const UTP: Opcode = Opcode { raw: 0x29 };
    pub const LOOPCALL: Opcode = Opcode { raw: 0x2A };
    pub const CALL: Opcode = Opcode { raw: 0x2B };
    pub const FDEF: Opcode = Opcode { raw: 0x2C };
    pub const ENDF: Opcode = Opcode { raw: 0x2D };
    pub const MDAP0: Opcode = Opcode { raw: 0x2E };
    pub const MDAP1: Opcode = Opcode { raw: 0x2F };

    // 0x30 .. 0x3F: IUP, Shift, Interpolate, MIAP
    pub const IUP0: Opcode = Opcode { raw: 0x30 };
    pub const IUP1: Opcode = Opcode { raw: 0x31 };
    pub const SHP0: Opcode = Opcode { raw: 0x32 };
    pub const SHP1: Opcode = Opcode { raw: 0x33 };
    pub const SHC0: Opcode = Opcode { raw: 0x34 };
    pub const SHC1: Opcode = Opcode { raw: 0x35 };
    pub const SHZ0: Opcode = Opcode { raw: 0x36 };
    pub const SHZ1: Opcode = Opcode { raw: 0x37 };
    pub const SHPIX: Opcode = Opcode { raw: 0x38 };
    pub const IP: Opcode = Opcode { raw: 0x39 };
    pub const MSIRP0: Opcode = Opcode { raw: 0x3A };
    pub const MSIRP1: Opcode = Opcode { raw: 0x3B };
    pub const ALIGNRP: Opcode = Opcode { raw: 0x3C };
    pub const RTDG: Opcode = Opcode { raw: 0x3D };
    pub const MIAP0: Opcode = Opcode { raw: 0x3E };
    pub const MIAP1: Opcode = Opcode { raw: 0x3F };

    // 0x40 .. 0x4F: NPUSH, Storage, CVT, Measure
    pub const NPUSHB: Opcode = Opcode { raw: 0x40 };
    pub const NPUSHW: Opcode = Opcode { raw: 0x41 };
    pub const WS: Opcode = Opcode { raw: 0x42 };
    pub const RS: Opcode = Opcode { raw: 0x43 };
    pub const WCVTP: Opcode = Opcode { raw: 0x44 };
    pub const RCVT: Opcode = Opcode { raw: 0x45 };
    pub const GC0: Opcode = Opcode { raw: 0x46 };
    pub const GC1: Opcode = Opcode { raw: 0x47 };
    pub const SCFS: Opcode = Opcode { raw: 0x48 };
    pub const MD0: Opcode = Opcode { raw: 0x49 };
    pub const MD1: Opcode = Opcode { raw: 0x4A };
    pub const MPPEM: Opcode = Opcode { raw: 0x4B };
    pub const MPS: Opcode = Opcode { raw: 0x4C };
    pub const FLIPON: Opcode = Opcode { raw: 0x4D };
    pub const FLIPOFF: Opcode = Opcode { raw: 0x4E };
    pub const DEBUG: Opcode = Opcode { raw: 0x4F };

    // 0x50 .. 0x5F: Comparisons, IF/EIF, Logic, DELTAP1
    pub const LT: Opcode = Opcode { raw: 0x50 };
    pub const LTEQ: Opcode = Opcode { raw: 0x51 };
    pub const GT: Opcode = Opcode { raw: 0x52 };
    pub const GTEQ: Opcode = Opcode { raw: 0x53 };
    pub const EQ: Opcode = Opcode { raw: 0x54 };
    pub const NEQ: Opcode = Opcode { raw: 0x55 };
    pub const ODD: Opcode = Opcode { raw: 0x56 };
    pub const EVEN: Opcode = Opcode { raw: 0x57 };
    pub const IF: Opcode = Opcode { raw: 0x58 };
    pub const EIF: Opcode = Opcode { raw: 0x59 };
    pub const AND: Opcode = Opcode { raw: 0x5A };
    pub const OR: Opcode = Opcode { raw: 0x5B };
    pub const NOT: Opcode = Opcode { raw: 0x5C };
    pub const DELTAP1: Opcode = Opcode { raw: 0x5D };
    pub const SDB: Opcode = Opcode { raw: 0x5E };
    pub const SDS: Opcode = Opcode { raw: 0x5F };

    // 0x60 .. 0x6F: Arithmetic & Rounding
    pub const ADD: Opcode = Opcode { raw: 0x60 };
    pub const SUB: Opcode = Opcode { raw: 0x61 };
    pub const DIV: Opcode = Opcode { raw: 0x62 };
    pub const MUL: Opcode = Opcode { raw: 0x63 };
    pub const ABS: Opcode = Opcode { raw: 0x64 };
    pub const NEG: Opcode = Opcode { raw: 0x65 };
    pub const FLOOR: Opcode = Opcode { raw: 0x66 };
    pub const CEILING: Opcode = Opcode { raw: 0x67 };
    pub const ROUND00: Opcode = Opcode { raw: 0x68 };
    pub const ROUND01: Opcode = Opcode { raw: 0x69 };
    pub const ROUND10: Opcode = Opcode { raw: 0x6A };
    pub const ROUND11: Opcode = Opcode { raw: 0x6B };
    pub const NROUND00: Opcode = Opcode { raw: 0x6C };
    pub const NROUND01: Opcode = Opcode { raw: 0x6D };
    pub const NROUND10: Opcode = Opcode { raw: 0x6E };
    pub const NROUND11: Opcode = Opcode { raw: 0x6F };

    // 0x70 .. 0x7F: WCVTF, Deltas, Super-Rounding, Jumps
    pub const WCVTF: Opcode = Opcode { raw: 0x70 };
    pub const DELTAP2: Opcode = Opcode { raw: 0x71 };
    pub const DELTAP3: Opcode = Opcode { raw: 0x72 };
    pub const DELTAC1: Opcode = Opcode { raw: 0x73 };
    pub const DELTAC2: Opcode = Opcode { raw: 0x74 };
    pub const DELTAC3: Opcode = Opcode { raw: 0x75 };
    pub const SROUND: Opcode = Opcode { raw: 0x76 };
    pub const S45ROUND: Opcode = Opcode { raw: 0x77 };
    pub const JROT: Opcode = Opcode { raw: 0x78 };
    pub const JROF: Opcode = Opcode { raw: 0x79 };
    pub const ROFF: Opcode = Opcode { raw: 0x7A };
    pub const INS7B: Opcode = Opcode { raw: 0x7B };
    pub const RUTG: Opcode = Opcode { raw: 0x7C };
    pub const RDTG: Opcode = Opcode { raw: 0x7D };
    pub const SANGW: Opcode = Opcode { raw: 0x7E };
    pub const AA: Opcode = Opcode { raw: 0x7F };

    // 0x80 .. 0x8F: Flip, Scan Control, SDPVTL, GETINFO, IDEF, ROLL, MAX/MIN
    pub const FLIPPT: Opcode = Opcode { raw: 0x80 };
    pub const FLIPRGON: Opcode = Opcode { raw: 0x81 };
    pub const FLIPRGOFF: Opcode = Opcode { raw: 0x82 };
    pub const INS83: Opcode = Opcode { raw: 0x83 };
    pub const INS84: Opcode = Opcode { raw: 0x84 };
    pub const SCANCTRL: Opcode = Opcode { raw: 0x85 };
    pub const SDPVTL0: Opcode = Opcode { raw: 0x86 };
    pub const SDPVTL1: Opcode = Opcode { raw: 0x87 };
    pub const GETINFO: Opcode = Opcode { raw: 0x88 };
    pub const IDEF: Opcode = Opcode { raw: 0x89 };
    pub const ROLL: Opcode = Opcode { raw: 0x8A };
    pub const MAX: Opcode = Opcode { raw: 0x8B };
    pub const MIN: Opcode = Opcode { raw: 0x8C };
    pub const SCANTYPE: Opcode = Opcode { raw: 0x8D };
    pub const INSTCTRL: Opcode = Opcode { raw: 0x8E };
    pub const INS8F: Opcode = Opcode { raw: 0x8F };

    // 0x90 .. 0xAF: Variations & Reserved
    pub const INS90: Opcode = Opcode { raw: 0x90 };
    pub const GETVARIATION: Opcode = Opcode { raw: 0x91 };
    pub const GETDATA: Opcode = Opcode { raw: 0x92 };
    pub const INS93: Opcode = Opcode { raw: 0x93 };
    pub const INS94: Opcode = Opcode { raw: 0x94 };
    pub const INS95: Opcode = Opcode { raw: 0x95 };
    pub const INS96: Opcode = Opcode { raw: 0x96 };
    pub const INS97: Opcode = Opcode { raw: 0x97 };
    pub const INS98: Opcode = Opcode { raw: 0x98 };
    pub const INS99: Opcode = Opcode { raw: 0x99 };
    pub const INS9A: Opcode = Opcode { raw: 0x9A };
    pub const INS9B: Opcode = Opcode { raw: 0x9B };
    pub const INS9C: Opcode = Opcode { raw: 0x9C };
    pub const INS9D: Opcode = Opcode { raw: 0x9D };
    pub const INS9E: Opcode = Opcode { raw: 0x9E };
    pub const INS9F: Opcode = Opcode { raw: 0x9F };
    pub const INSA0: Opcode = Opcode { raw: 0xA0 };
    pub const INSA1: Opcode = Opcode { raw: 0xA1 };
    pub const INSA2: Opcode = Opcode { raw: 0xA2 };
    pub const INSA3: Opcode = Opcode { raw: 0xA3 };
    pub const INSA4: Opcode = Opcode { raw: 0xA4 };
    pub const INSA5: Opcode = Opcode { raw: 0xA5 };
    pub const INSA6: Opcode = Opcode { raw: 0xA6 };
    pub const INSA7: Opcode = Opcode { raw: 0xA7 };
    pub const INSA8: Opcode = Opcode { raw: 0xA8 };
    pub const INSA9: Opcode = Opcode { raw: 0xA9 };
    pub const INSAA: Opcode = Opcode { raw: 0xAA };
    pub const INSAB: Opcode = Opcode { raw: 0xAB };
    pub const INSAC: Opcode = Opcode { raw: 0xAC };
    pub const INSAD: Opcode = Opcode { raw: 0xAD };
    pub const INSAE: Opcode = Opcode { raw: 0xAE };
    pub const INSAF: Opcode = Opcode { raw: 0xAF };

    // 0xB0 .. 0xBF: Fixed-count Push Bytes & Push Words
    pub const PUSHB000: Opcode = Opcode { raw: 0xB0 };
    pub const PUSHB001: Opcode = Opcode { raw: 0xB1 };
    pub const PUSHB010: Opcode = Opcode { raw: 0xB2 };
    pub const PUSHB011: Opcode = Opcode { raw: 0xB3 };
    pub const PUSHB100: Opcode = Opcode { raw: 0xB4 };
    pub const PUSHB101: Opcode = Opcode { raw: 0xB5 };
    pub const PUSHB110: Opcode = Opcode { raw: 0xB6 };
    pub const PUSHB111: Opcode = Opcode { raw: 0xB7 };
    pub const PUSHW000: Opcode = Opcode { raw: 0xB8 };
    pub const PUSHW001: Opcode = Opcode { raw: 0xB9 };
    pub const PUSHW010: Opcode = Opcode { raw: 0xBA };
    pub const PUSHW011: Opcode = Opcode { raw: 0xBB };
    pub const PUSHW100: Opcode = Opcode { raw: 0xBC };
    pub const PUSHW101: Opcode = Opcode { raw: 0xBD };
    pub const PUSHW110: Opcode = Opcode { raw: 0xBE };
    pub const PUSHW111: Opcode = Opcode { raw: 0xBF };

    // 0xC0 .. 0xDF: Move Direct Relative Point (MDRP)
    pub const MDRP00000: Opcode = Opcode { raw: 0xC0 };
    pub const MDRP00001: Opcode = Opcode { raw: 0xC1 };
    pub const MDRP00010: Opcode = Opcode { raw: 0xC2 };
    pub const MDRP00011: Opcode = Opcode { raw: 0xC3 };
    pub const MDRP00100: Opcode = Opcode { raw: 0xC4 };
    pub const MDRP00101: Opcode = Opcode { raw: 0xC5 };
    pub const MDRP00110: Opcode = Opcode { raw: 0xC6 };
    pub const MDRP00111: Opcode = Opcode { raw: 0xC7 };
    pub const MDRP01000: Opcode = Opcode { raw: 0xC8 };
    pub const MDRP01001: Opcode = Opcode { raw: 0xC9 };
    pub const MDRP01010: Opcode = Opcode { raw: 0xCA };
    pub const MDRP01011: Opcode = Opcode { raw: 0xCB };
    pub const MDRP01100: Opcode = Opcode { raw: 0xCC };
    pub const MDRP01101: Opcode = Opcode { raw: 0xCD };
    pub const MDRP01110: Opcode = Opcode { raw: 0xCE };
    pub const MDRP01111: Opcode = Opcode { raw: 0xCF };
    pub const MDRP10000: Opcode = Opcode { raw: 0xD0 };
    pub const MDRP10001: Opcode = Opcode { raw: 0xD1 };
    pub const MDRP10010: Opcode = Opcode { raw: 0xD2 };
    pub const MDRP10011: Opcode = Opcode { raw: 0xD3 };
    pub const MDRP10100: Opcode = Opcode { raw: 0xD4 };
    pub const MDRP10101: Opcode = Opcode { raw: 0xD5 };
    pub const MDRP10110: Opcode = Opcode { raw: 0xD6 };
    pub const MDRP10111: Opcode = Opcode { raw: 0xD7 };
    pub const MDRP11000: Opcode = Opcode { raw: 0xD8 };
    pub const MDRP11001: Opcode = Opcode { raw: 0xD9 };
    pub const MDRP11010: Opcode = Opcode { raw: 0xDA };
    pub const MDRP11011: Opcode = Opcode { raw: 0xDB };
    pub const MDRP11100: Opcode = Opcode { raw: 0xDC };
    pub const MDRP11101: Opcode = Opcode { raw: 0xDD };
    pub const MDRP11110: Opcode = Opcode { raw: 0xDE };
    pub const MDRP11111: Opcode = Opcode { raw: 0xDF };

    // 0xE0 .. 0xFF: Move Indirect Relative Point (MIRP)
    pub const MIRP00000: Opcode = Opcode { raw: 0xE0 };
    pub const MIRP00001: Opcode = Opcode { raw: 0xE1 };
    pub const MIRP00010: Opcode = Opcode { raw: 0xE2 };
    pub const MIRP00011: Opcode = Opcode { raw: 0xE3 };
    pub const MIRP00100: Opcode = Opcode { raw: 0xE4 };
    pub const MIRP00101: Opcode = Opcode { raw: 0xE5 };
    pub const MIRP00110: Opcode = Opcode { raw: 0xE6 };
    pub const MIRP00111: Opcode = Opcode { raw: 0xE7 };
    pub const MIRP01000: Opcode = Opcode { raw: 0xE8 };
    pub const MIRP01001: Opcode = Opcode { raw: 0xE9 };
    pub const MIRP01010: Opcode = Opcode { raw: 0xEA };
    pub const MIRP01011: Opcode = Opcode { raw: 0xEB };
    pub const MIRP01100: Opcode = Opcode { raw: 0xEC };
    pub const MIRP01101: Opcode = Opcode { raw: 0xED };
    pub const MIRP01110: Opcode = Opcode { raw: 0xEE };
    pub const MIRP01111: Opcode = Opcode { raw: 0xEF };
    pub const MIRP10000: Opcode = Opcode { raw: 0xF0 };
    pub const MIRP10001: Opcode = Opcode { raw: 0xF1 };
    pub const MIRP10010: Opcode = Opcode { raw: 0xF2 };
    pub const MIRP10011: Opcode = Opcode { raw: 0xF3 };
    pub const MIRP10100: Opcode = Opcode { raw: 0xF4 };
    pub const MIRP10101: Opcode = Opcode { raw: 0xF5 };
    pub const MIRP10110: Opcode = Opcode { raw: 0xF6 };
    pub const MIRP10111: Opcode = Opcode { raw: 0xF7 };
    pub const MIRP11000: Opcode = Opcode { raw: 0xF8 };
    pub const MIRP11001: Opcode = Opcode { raw: 0xF9 };
    pub const MIRP11010: Opcode = Opcode { raw: 0xFA };
    pub const MIRP11011: Opcode = Opcode { raw: 0xFB };
    pub const MIRP11100: Opcode = Opcode { raw: 0xFC };
    pub const MIRP11101: Opcode = Opcode { raw: 0xFD };
    pub const MIRP11110: Opcode = Opcode { raw: 0xFE };
    pub const MIRP11111: Opcode = Opcode { raw: 0xFF };

    /// Construct an `Opcode` from any raw byte `0x00..=0xFF`.
    pub static fn fromByte(byte: u8): Opcode {
        return Opcode { raw: byte };
    }

    /// Return the underlying raw byte value.
    pub fn toByte(): u8 {
        return _.raw;
    }

    /// Return the FreeType-compatible mnemonic name for this opcode.
    pub fn name(): []const u8 {
        return OPCODE_NAMES[@as(usize, _.raw)];
    }

    /// Return the encoded length entry from `OPCODE_LENGTHS`:
    /// - positive: fixed instruction length in bytes (including opcode byte)
    /// - `-1`: `NPUSHB` (1-byte count + count * 1-byte operands)
    /// - `-2`: `NPUSHW` (1-byte count + count * 2-byte operands)
    pub fn encodedLength(): i8 {
        return OPCODE_LENGTHS[@as(usize, _.raw)];
    }

    /// Return `true` if this opcode pushes inline operands onto the stack.
    pub fn isPush(): bool {
        return (_.raw >= 0xB0 && _.raw <= 0xBF) || _.raw == 0x40 || _.raw == 0x41;
    }

    /// Return `true` if this opcode pushes 16-bit signed words (`PUSHW*` or `NPUSHW`).
    pub fn isPushWords(): bool {
        return (_.raw >= 0xB8 && _.raw <= 0xBF) || _.raw == 0x41;
    }

    /// Return `true` if this opcode pushes 8-bit unsigned bytes (`PUSHB*` or `NPUSHB`).
    pub fn isPushBytes(): bool {
        return (_.raw >= 0xB0 && _.raw <= 0xB7) || _.raw == 0x40;
    }

    /// Return `true` if this opcode has a variable-length inline operand stream (`NPUSHB` or `NPUSHW`).
    pub fn isVariableLength(): bool {
        return _.raw == 0x40 || _.raw == 0x41;
    }

    /// Fixed inline operand count for `PUSHB*` / `PUSHW*`, `0` for non-push ops,
    /// or `null` for variable-length `NPUSHB` / `NPUSHW`.
    pub fn fixedInlineOperandCount(): usize? {
        if (_.raw == 0x40 || _.raw == 0x41) return null;
        if (_.raw >= 0xB0 && _.raw <= 0xB7) return @as(usize, _.raw - 0xB0) + 1;
        if (_.raw >= 0xB8 && _.raw <= 0xBF) return @as(usize, _.raw - 0xB8) + 1;
        return 0;
    }

    /// Return `true` if this opcode is an `MDRP` variant (0xC0..=0xDF).
    pub fn isMdrp(): bool {
        return _.raw >= 0xC0 && _.raw <= 0xDF;
    }

    /// Return `true` if this opcode is an `MIRP` variant (0xE0..=0xFF).
    pub fn isMirp(): bool {
        return _.raw >= 0xE0;
    }

    /// Decode the 5-bit `MDRP`/`MIRP` flags if this opcode is `MDRP` or `MIRP`.
    pub fn mdrpMirpFlags(): MdrpMirpFlags? {
        if (_.isMdrp() || _.isMirp()) {
            return MdrpMirpFlags.fromOpcodeByte(_.raw);
        }
        return null;
    }

    /// Return `true` if this opcode is a `DELTAP*` or `DELTAC*` exception instruction.
    pub fn isDelta(): bool {
        return _.raw == 0x5D || (_.raw >= 0x71 && _.raw <= 0x75);
    }

    /// Return `true` if this opcode is a reserved / unassigned slot.
    pub fn isReserved(): bool {
        if (_.raw == 0x28 || _.raw == 0x7B || _.raw == 0x83 || _.raw == 0x84) return true;
        if (_.raw == 0x8F || _.raw == 0x90) return true;
        if (_.raw >= 0x93 && _.raw <= 0xAF) return true;
        return false;
    }

    /// Return the semantic `OpcodeCategory` for this opcode.
    pub fn category(): OpcodeCategory {
        const b = _.raw;
        if (_.isPush()) return OpcodeCategory.Push;
        if (_.isReserved()) return OpcodeCategory.Reserved;
        if (_.isDelta()) return OpcodeCategory.Delta;
        if (b >= 0xC0) return OpcodeCategory.Outline;

        // Control flow & function definitions
        if (b == 0x1B || b == 0x1C || b == 0x2A || b == 0x2B || b == 0x2C || b == 0x2D ||
            b == 0x58 || b == 0x59 || b == 0x78 || b == 0x79 || b == 0x89)
        {
            return OpcodeCategory.ControlFlow;
        }
        // Stack manipulation
        if ((b >= 0x20 && b <= 0x26) || b == 0x8A) {
            return OpcodeCategory.Stack;
        }
        // Storage and CVT
        if ((b >= 0x42 && b <= 0x45) || b == 0x70) {
            return OpcodeCategory.StorageAndCvt;
        }
        // Arithmetic, comparison, logic, rounding
        if ((b >= 0x50 && b <= 0x57) || (b >= 0x5A && b <= 0x5C) ||
            (b >= 0x60 && b <= 0x6F) || b == 0x8B || b == 0x8C)
        {
            return OpcodeCategory.ArithmeticAndLogic;
        }
        // Outline / point manipulation
        if (b == 0x0F || b == 0x27 || b == 0x29 || (b >= 0x2E && b <= 0x3C) ||
            b == 0x3E || b == 0x3F || (b >= 0x46 && b <= 0x4A) ||
            (b >= 0x80 && b <= 0x82))
        {
            return OpcodeCategory.Outline;
        }
        // Environment / metrics / variations
        if (b == 0x4B || b == 0x4C || b == 0x4F || b == 0x85 || b == 0x88 ||
            b == 0x8D || b == 0x8E || b == 0x91 || b == 0x92)
        {
            return OpcodeCategory.Environment;
        }
        return OpcodeCategory.GraphicsState;
    }

    pub fn eql(other: Opcode): bool {
        return _.raw == other.raw;
    }
}

/// FreeType-compatible mnemonic table for all 256 TrueType opcodes.
pub const OPCODE_NAMES: [256][]const u8 = [
    "SVTCA[y]", "SVTCA[x]", "SPVTCA[y]", "SPVTCA[x]",
    "SFVTCA[y]", "SFVTCA[x]", "SPVTL[||]", "SPVTL[+]",
    "SFVTL[||]", "SFVTL[+]", "SPVFS", "SFVFS",
    "GPV", "GFV", "SFVTPV", "ISECT",
    "SRP0", "SRP1", "SRP2", "SZP0",
    "SZP1", "SZP2", "SZPS", "SLOOP",
    "RTG", "RTHG", "SMD", "ELSE",
    "JMPR", "SCVTCI", "SSWCI", "SSW",
    "DUP", "POP", "CLEAR", "SWAP",
    "DEPTH", "CINDEX", "MINDEX", "ALIGNPTS",
    "INS_$28", "UTP", "LOOPCALL", "CALL",
    "FDEF", "ENDF", "MDAP[]", "MDAP[rnd]",
    "IUP[y]", "IUP[x]", "SHP[rp2]", "SHP[rp1]",
    "SHC[rp2]", "SHC[rp1]", "SHZ[rp2]", "SHZ[rp1]",
    "SHPIX", "IP", "MSIRP[]", "MSIRP[rp0]",
    "ALIGNRP", "RTDG", "MIAP[]", "MIAP[rnd]",
    "NPUSHB", "NPUSHW", "WS", "RS",
    "WCVTP", "RCVT", "GC[curr]", "GC[orig]",
    "SCFS", "MD[curr]", "MD[orig]", "MPPEM",
    "MPS", "FLIPON", "FLIPOFF", "DEBUG",
    "LT", "LTEQ", "GT", "GTEQ",
    "EQ", "NEQ", "ODD", "EVEN",
    "IF", "EIF", "AND", "OR",
    "NOT", "DELTAP1", "SDB", "SDS",
    "ADD", "SUB", "DIV", "MUL",
    "ABS", "NEG", "FLOOR", "CEILING",
    "ROUND[G]", "ROUND[B]", "ROUND[W]", "ROUND[]",
    "NROUND[G]", "NROUND[B]", "NROUND[W]", "NROUND[]",
    "WCVTF", "DELTAP2", "DELTAP3", "DELTAC1",
    "DELTAC2", "DELTAC3", "SROUND", "S45ROUND",
    "JROT", "JROF", "ROFF", "INS_$7B",
    "RUTG", "RDTG", "SANGW", "AA",
    "FLIPPT", "FLIPRGON", "FLIPRGOFF", "INS_$83",
    "INS_$84", "SCANCTRL", "SDPVTL[||]", "SDPVTL[+]",
    "GETINFO", "IDEF", "ROLL", "MAX",
    "MIN", "SCANTYPE", "INSTCTRL", "INS_$8F",
    "INS_$90", "GETVARIATION", "GETDATA", "INS_$93",
    "INS_$94", "INS_$95", "INS_$96", "INS_$97",
    "INS_$98", "INS_$99", "INS_$9A", "INS_$9B",
    "INS_$9C", "INS_$9D", "INS_$9E", "INS_$9F",
    "INS_$A0", "INS_$A1", "INS_$A2", "INS_$A3",
    "INS_$A4", "INS_$A5", "INS_$A6", "INS_$A7",
    "INS_$A8", "INS_$A9", "INS_$AA", "INS_$AB",
    "INS_$AC", "INS_$AD", "INS_$AE", "INS_$AF",
    "PUSHB[0]", "PUSHB[1]", "PUSHB[2]", "PUSHB[3]",
    "PUSHB[4]", "PUSHB[5]", "PUSHB[6]", "PUSHB[7]",
    "PUSHW[0]", "PUSHW[1]", "PUSHW[2]", "PUSHW[3]",
    "PUSHW[4]", "PUSHW[5]", "PUSHW[6]", "PUSHW[7]",
    "MDRP[G]", "MDRP[B]", "MDRP[W]", "MDRP[]",
    "MDRP[rG]", "MDRP[rB]", "MDRP[rW]", "MDRP[r]",
    "MDRP[mG]", "MDRP[mB]", "MDRP[mW]", "MDRP[m]",
    "MDRP[mrG]", "MDRP[mrB]", "MDRP[mrW]", "MDRP[mr]",
    "MDRP[pG]", "MDRP[pB]", "MDRP[pW]", "MDRP[p]",
    "MDRP[prG]", "MDRP[prB]", "MDRP[prW]", "MDRP[pr]",
    "MDRP[pmG]", "MDRP[pmB]", "MDRP[pmW]", "MDRP[pm]",
    "MDRP[pmrG]", "MDRP[pmrB]", "MDRP[pmrW]", "MDRP[pmr]",
    "MIRP[G]", "MIRP[B]", "MIRP[W]", "MIRP[]",
    "MIRP[rG]", "MIRP[rB]", "MIRP[rW]", "MIRP[r]",
    "MIRP[mG]", "MIRP[mB]", "MIRP[mW]", "MIRP[m]",
    "MIRP[mrG]", "MIRP[mrB]", "MIRP[mrW]", "MIRP[mr]",
    "MIRP[pG]", "MIRP[pB]", "MIRP[pW]", "MIRP[p]",
    "MIRP[prG]", "MIRP[prB]", "MIRP[prW]", "MIRP[pr]",
    "MIRP[pmG]", "MIRP[pmB]", "MIRP[pmW]", "MIRP[pm]",
    "MIRP[pmrG]", "MIRP[pmrB]", "MIRP[pmrW]", "MIRP[pmr]",
];

/// Encoded instruction byte lengths for all 256 TrueType opcodes.
/// Negative entries (`-1` for `NPUSHB`, `-2` for `NPUSHW`) denote variable-length
/// instructions where the next byte is the count and `|entry|` is operand width.
pub const OPCODE_LENGTHS: [256]i8 = [
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    -1, -2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 3, 4, 5, 6, 7, 8, 9, 3, 5, 7, 9, 11, 13, 15, 17,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
];

// ============================================================================
// InlineOperands & Instruction
// ============================================================================

/// Sequence of inline instruction operands encoded directly in TrueType bytecode
/// (used exclusively by `PUSHB*`, `PUSHW*`, `NPUSHB`, and `NPUSHW`).
pub struct InlineOperands {
    pub bytes: []const u8;
    pub isWords: bool;

    pub const EMPTY: InlineOperands = InlineOperands {
        bytes: "",
        isWords: false,
    };

    pub static fn empty(): InlineOperands {
        return EMPTY;
    }

    pub static fn new(bytes: []const u8, useWords: bool): InlineOperands {
        return InlineOperands { bytes: bytes, isWords: useWords };
    }

    /// Number of decoded integer operands.
    pub fn len(): usize {
        if (_.isWords) {
            return _.bytes.len / 2;
        }
        return _.bytes.len;
    }

    /// Returns `true` if there are no inline operands.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Read the operand at `index` as a sign-extended `i32`, or `null` if out of bounds.
    ///
    /// - For byte pushes (`isWords == false`): unsigned `u8` zero-extended to `i32` (`0..=255`).
    /// - For word pushes (`isWords == true`): big-endian signed `i16` sign-extended to `i32`.
    pub fn get(index: usize): i32? {
        if (_.isWords) {
            const off = index * 2;
            if (off + 2 > _.bytes.len) return null;
            const w = readBeI16([_.bytes[off], _.bytes[off + 1]]);
            return @as(i32, w);
        }
        if (index >= _.bytes.len) return null;
        return @as(i32, _.bytes[index]);
    }

    /// Create an iterator over all operand values.
    pub fn values(): InlineOperandsIter {
        return InlineOperandsIter {
            operands: _,
            index: 0,
        };
    }

    /// Copy all operand values into `out`, returning the number of values written.
    pub fn copyInto(out: *[]i32): usize {
        const count = _.len();
        const limit = if (count < out.*.len) count else out.*.len;
        let i: usize = 0;
        while (i < limit) {
            out.*[i] = _.get(i) orelse 0;
            i += 1;
        }
        return limit;
    }
}

/// Iterator over decoded `i32` values in an `InlineOperands` slice.
pub struct InlineOperandsIter {
    pub operands: InlineOperands;
    pub index: usize;

    pub fn remaining(): usize {
        const total = _.operands.len();
        if (_.index >= total) return 0;
        return total - _.index;
    }

    pub fn next(*_): i32? {
        const v = _.operands.get(_.index) orelse return null;
        _.index += 1;
        return v;
    }
}

/// A single decoded TrueType bytecode instruction.
pub struct Instruction {
    /// Operation code.
    pub opcode: Opcode;
    /// Inline push operands (empty for non-push instructions).
    pub inlineOperands: InlineOperands;
    /// Program counter (byte offset in the bytecode stream where this instruction starts).
    pub pc: usize;
    /// Total encoded byte length of this instruction in the bytecode stream.
    pub byteLen: usize;

    /// Program counter immediately following this instruction.
    pub fn nextPc(): usize {
        return _.pc + _.byteLen;
    }

    /// Mnemonic name of the instruction's opcode.
    pub fn name(): []const u8 {
        return _.opcode.name();
    }

    /// Returns `true` if this is a push instruction.
    pub fn isPush(): bool {
        return _.opcode.isPush();
    }

    /// Number of inline operands carried by this instruction.
    pub fn operandCount(): usize {
        return _.inlineOperands.len();
    }
}

// ============================================================================
// BytecodeDecoder — Streaming & Batch TrueType Instruction Decoder
// ============================================================================

/// Decodes instructions sequentially from a TrueType bytecode slice.
pub struct BytecodeDecoder {
    /// Underlying raw bytecode buffer.
    pub bytecode: []const u8;
    /// Current program counter (byte offset).
    pub pc: usize;

    /// Create a new decoder for `bytecode` starting at `startPc`.
    pub static fn new(bytecode: []const u8, startPc: usize): BytecodeDecoder {
        return BytecodeDecoder {
            bytecode: bytecode,
            pc: startPc,
        };
    }

    /// Current program counter offset.
    pub fn position(): usize {
        return _.pc;
    }

    /// Remaining undecoded bytes in the stream.
    pub fn remainingBytes(): usize {
        if (_.pc >= _.bytecode.len) return 0;
        return _.bytecode.len - _.pc;
    }

    /// Returns `true` when the program counter has reached or passed the end of bytecode.
    pub fn isFinished(): bool {
        return _.pc >= _.bytecode.len;
    }

    /// Seek the program counter to `targetPc`, failing if out of bounds.
    pub fn seek(*_, targetPc: usize): void! {
        if (targetPc > _.bytecode.len) {
            return DecodeError.InvalidProgramCounter;
        }
        _.pc = targetPc;
    }

    /// Peek the opcode at the current program counter without advancing.
    pub fn peekOpcode(): Opcode? {
        if (_.pc >= _.bytecode.len) return null;
        return Opcode.fromByte(_.bytecode[_.pc]);
    }

    /// Decode the next instruction at `pc`, advancing `pc` past the instruction.
    ///
    /// Returns `null` cleanly at end of stream, or `DecodeError.UnexpectedEndOfBytecode`
    /// if a push instruction's inline operands extend past the end of `bytecode`.
    pub fn decodeNext(*_): Instruction?! {
        if (_.pc >= _.bytecode.len) {
            return null;
        }
        const startPc = _.pc;
        const opcode = Opcode.fromByte(_.bytecode[startPc]);
        const rawLen = opcode.encodedLength();

        let totalLen: usize = 0;
        let countLen: usize = 0;
        if (rawLen < 0) {
            if (startPc + 1 >= _.bytecode.len) {
                return DecodeError.UnexpectedEndOfBytecode;
            }
            const inlineCount: usize = @as(usize, _.bytecode[startPc + 1]);
            const elemSize: usize = @as(usize, @intCast(-@as(i32, rawLen)));
            totalLen = elemSize * inlineCount + 2;
            countLen = 1;
        } else {
            totalLen = @as(usize, @intCast(rawLen));
        }

        if (totalLen > _.bytecode.len - startPc) {
            return DecodeError.UnexpectedEndOfBytecode;
        }

        const inlineStart = startPc + 1 + countLen;
        const nextOffset = startPc + totalLen;
        let operands = InlineOperands.EMPTY;
        if (nextOffset > inlineStart) {
            operands = InlineOperands.new(_.bytecode[inlineStart..nextOffset], opcode.isPushWords());
        }

        _.pc = nextOffset;
        return Instruction {
            opcode: opcode,
            inlineOperands: operands,
            pc: startPc,
            byteLen: totalLen,
        };
    }

    /// Skip the next instruction without constructing an `Instruction` struct.
    /// Returns `true` if an instruction was skipped, `false` at EOF.
    pub fn skipNext(*_): bool! {
        if (_.pc >= _.bytecode.len) return false;
        const startPc = _.pc;
        const opcode = Opcode.fromByte(_.bytecode[startPc]);
        const rawLen = opcode.encodedLength();
        let totalLen: usize = 0;
        if (rawLen < 0) {
            if (startPc + 1 >= _.bytecode.len) {
                return DecodeError.UnexpectedEndOfBytecode;
            }
            const inlineCount: usize = @as(usize, _.bytecode[startPc + 1]);
            const elemSize: usize = @as(usize, @intCast(-@as(i32, rawLen)));
            totalLen = elemSize * inlineCount + 2;
        } else {
            totalLen = @as(usize, @intCast(rawLen));
        }
        if (totalLen > _.bytecode.len - startPc) {
            return DecodeError.UnexpectedEndOfBytecode;
        }
        _.pc = startPc + totalLen;
        return true;
    }
}

/// Decode all instructions in `bytecode` starting at `startPc` into an owned slice.
pub fn decodeAll(
    allocator: std.mem.Allocator,
    bytecode: []const u8,
    startPc: usize,
): ([]Instruction)! {
    let list: std.ArrayList(Instruction) = .empty;
    errdefer list.deinit(allocator);

    let reader = BytecodeDecoder.new(bytecode, startPc);
    while (true) {
        const maybeIns = try reader.decodeNext();
        if (ins := maybeIns) {
            list.append(allocator, ins) catch return DecodeError.OutOfMemory;
        } else {
            break;
        }
    }
    return list.toOwnedSlice(allocator) catch return DecodeError.OutOfMemory;
}

/// Validate that `bytecode` decodes cleanly from `startPc` to EOF without truncation.
pub fn validateBytecode(bytecode: []const u8, startPc: usize): bool {
    let reader = BytecodeDecoder.new(bytecode, startPc);
    while (true) {
        const skipped = reader.skipNext() catch return false;
        if (!skipped) break;
    }
    return true;
}

/// Count the total number of instructions in `bytecode` starting at `startPc`.
pub fn countInstructions(bytecode: []const u8, startPc: usize): usize! {
    let reader = BytecodeDecoder.new(bytecode, startPc);
    let count: usize = 0;
    while (try reader.skipNext()) {
        count += 1;
    }
    return count;
}

// ============================================================================
// ProgramAnalysis — Static Bytecode Inspection
// ============================================================================

/// Summary statistics produced by scanning a TrueType bytecode program.
pub struct ProgramAnalysis {
    pub instructionCount: usize;
    pub pushCount: usize;
    pub totalInlineOperands: usize;
    pub maxInlineOperands: usize;
    pub hasFunctionDefs: bool;
    pub hasCalls: bool;
    pub hasDeltas: bool;
    pub hasVariations: bool;
    pub hasReservedOpcodes: bool;
    pub isTruncated: bool;

    pub static fn analyze(bytecode: []const u8): ProgramAnalysis {
        let result = ProgramAnalysis {
            instructionCount: 0,
            pushCount: 0,
            totalInlineOperands: 0,
            maxInlineOperands: 0,
            hasFunctionDefs: false,
            hasCalls: false,
            hasDeltas: false,
            hasVariations: false,
            hasReservedOpcodes: false,
            isTruncated: false,
        };
        let reader = BytecodeDecoder.new(bytecode, 0);
        while (true) {
            const maybeIns = reader.decodeNext() catch {
                result.isTruncated = true;
                break;
            };
            if (ins := maybeIns) {
                result.instructionCount += 1;
                if (ins.isPush()) {
                    result.pushCount += 1;
                    const opCount = ins.operandCount();
                    result.totalInlineOperands += opCount;
                    if (opCount > result.maxInlineOperands) {
                        result.maxInlineOperands = opCount;
                    }
                }
                const raw = ins.opcode.raw;
                if (raw == 0x2C || raw == 0x89) {
                    result.hasFunctionDefs = true;
                } else if (raw == 0x2A || raw == 0x2B) {
                    result.hasCalls = true;
                } else if (ins.opcode.isDelta()) {
                    result.hasDeltas = true;
                } else if (raw == 0x91 || raw == 0x92) {
                    result.hasVariations = true;
                } else if (ins.opcode.isReserved()) {
                    result.hasReservedOpcodes = true;
                }
            } else {
                break;
            }
        }
        return result;
    }
}

// ============================================================================
// BytecodeEncoder — Helper for Encoding TrueType Instructions & Pushes
// ============================================================================

/// Minimal TrueType bytecode encoder useful for tests and bytecode rewriting.
pub struct BytecodeEncoder {
    pub buffer: std.ArrayList(u8);

    pub static fn init(): BytecodeEncoder {
        return BytecodeEncoder { buffer: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buffer.deinit(allocator);
    }

    pub fn asBytes(): []const u8 {
        return _.buffer.items;
    }

    /// Append a single non-push opcode byte.
    pub fn encodeOpcode(*_, allocator: std.mem.Allocator, opcode: Opcode): void! {
        _.buffer.append(allocator, opcode.raw) catch return DecodeError.OutOfMemory;
    }

    /// Encode a slice of signed 16-bit values using the most compact push instruction
    /// (`PUSHB*`, `NPUSHB`, `PUSHW*`, or `NPUSHW`).
    pub fn encodePush(*_, allocator: std.mem.Allocator, values: []const i16): void! {
        if (values.len == 0) return;

        let offset: usize = 0;
        while (offset < values.len) {
            const rem = values.len - offset;
            const chunkLen: usize = if (rem > 255) 255 else rem;
            const chunk = values[offset..(offset + chunkLen)];

            let allBytes: bool = true;
            let i: usize = 0;
            while (i < chunk.len) {
                if (chunk[i] < 0 || chunk[i] > 255) {
                    allBytes = false;
                    break;
                }
                i += 1;
            }

            if (allBytes) {
                if (chunk.len <= 8) {
                    const opByte: u8 = 0xB0 + @as(u8, @intCast(chunk.len - 1));
                    _.buffer.append(allocator, opByte) catch return DecodeError.OutOfMemory;
                } else {
                    _.buffer.append(allocator, Opcode.NPUSHB.raw) catch return DecodeError.OutOfMemory;
                    _.buffer.append(allocator, @as(u8, @intCast(chunk.len))) catch return DecodeError.OutOfMemory;
                }
                i = 0;
                while (i < chunk.len) {
                    _.buffer.append(allocator, @as(u8, @intCast(chunk[i]))) catch return DecodeError.OutOfMemory;
                    i += 1;
                }
            } else {
                if (chunk.len <= 8) {
                    const opByte: u8 = 0xB8 + @as(u8, @intCast(chunk.len - 1));
                    _.buffer.append(allocator, opByte) catch return DecodeError.OutOfMemory;
                } else {
                    _.buffer.append(allocator, Opcode.NPUSHW.raw) catch return DecodeError.OutOfMemory;
                    _.buffer.append(allocator, @as(u8, @intCast(chunk.len))) catch return DecodeError.OutOfMemory;
                }
                i = 0;
                while (i < chunk.len) {
                    const bits: u16 = @as(u16, @bitCast(chunk[i]));
                    _.buffer.append(allocator, @as(u8, @truncate(bits >> 8))) catch return DecodeError.OutOfMemory;
                    _.buffer.append(allocator, @as(u8, @truncate(bits & 0xFF))) catch return DecodeError.OutOfMemory;
                    i += 1;
                }
            }

            offset += chunkLen;
        }
    }
}
