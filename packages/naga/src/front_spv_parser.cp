// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// SPIR-V binary word-stream header parser, instruction decoder, decoration accumulator,
// image operand decoder, and OpConstantNull synthesis helpers.
// Ported from `src/front/spv/{mod,image,null}.rs`.

const std = @import("std");
import {
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    ImageDimension,
    StorageFormat,
    BuiltIn,
    Interpolation,
    Sampling,
} from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import { ShaderStage } from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// SPIR-V Binary Constants & Header Parser (`src/front/spv/mod.rs`)
// ---------------------------------------------------------------------------

pub const SPV_MAGIC_NUMBER: u32 = 0x0723_0203;
pub const SPV_MAGIC_REVERSED: u32 = 0x0302_2307;

pub enum SpvParseErrorKind: u8 {
    Ok,
    IncompleteHeader,
    InvalidMagic,
    UnsupportedVersion,
    ZeroWordCount,
    TruncatedInstruction,
    InvalidUtf8String,
    InvalidIdBound,
    DuplicateId,
    MissingType,
    UnsupportedCapability,
    UnsupportedExecutionModel,
    UnsupportedStorageClass,
    UnsupportedImageDim,
    UnsupportedImageFormat,
    UnsupportedDecoration,
    InvalidOperands,
}

pub struct SpvBinaryHeader {
    pub magic: u32,
    pub version_major: u8,
    pub version_minor: u8,
    pub generator_magic: u32,
    pub bound: u32,
    pub schema: u32,
    pub byte_swapped: bool,

    pub fn versionU32() -> u32 {
        return (@as(u32, _.version_major) << 16) | (@as(u32, _.version_minor) << 8);
    }

    pub fn isSupportedVersion() -> bool {
        return _.version_major == 1 and _.version_minor <= 6;
    }
}

pub struct SpvHeaderRes {
    pub header: SpvBinaryHeader?,
    pub err: SpvParseErrorKind,
}

pub fn swapU32(w: u32) -> u32 {
    return @byteSwap(w);
}

/// Parse a 5-word SPIR-V binary header from a slice of 32-bit words.
pub fn parseSpvHeader(words: []const u32) -> SpvHeaderRes {
    if (words.len < 5) {
        return SpvHeaderRes{ header: null, err: SpvParseErrorKind.IncompleteHeader };
    }
    const raw_magic = words[0];
    let swapped = false;
    if (raw_magic == SPV_MAGIC_NUMBER) {
        swapped = false;
    } else if (raw_magic == SPV_MAGIC_REVERSED) {
        swapped = true;
    } else {
        return SpvHeaderRes{ header: null, err: SpvParseErrorKind.InvalidMagic };
    }

    const ver_word = if (swapped) swapU32(words[1]) else words[1];
    const gen_word = if (swapped) swapU32(words[2]) else words[2];
    const bound_word = if (swapped) swapU32(words[3]) else words[3];
    const schema_word = if (swapped) swapU32(words[4]) else words[4];

    const major: u8 = @intCast((ver_word >> 16) & 0xFF);
    const minor: u8 = @intCast((ver_word >> 8) & 0xFF);

    const hdr = SpvBinaryHeader{
        magic: SPV_MAGIC_NUMBER,
        version_major: major,
        version_minor: minor,
        generator_magic: gen_word,
        bound: bound_word,
        schema: schema_word,
        byte_swapped: swapped,
    };
    if (!hdr.isSupportedVersion()) {
        return SpvHeaderRes{ header: hdr, err: SpvParseErrorKind.UnsupportedVersion };
    }
    if (bound_word == 0) {
        return SpvHeaderRes{ header: hdr, err: SpvParseErrorKind.InvalidIdBound };
    }
    return SpvHeaderRes{ header: hdr, err: SpvParseErrorKind.Ok };
}

// ---------------------------------------------------------------------------
// SPIR-V Instruction Word Stream Iterator
// ---------------------------------------------------------------------------

pub struct SpvDecodedInst {
    pub opcode: u16,
    pub word_count: u16,
    pub operand_start: usize,
    pub operand_len: usize,
}

pub struct SpvWordStream {
    pub words: []const u32,
    pub cursor: usize,
    pub byte_swapped: bool,

    pub static fn init(words: []const u32, byte_swapped: bool) -> SpvWordStream {
        return SpvWordStream{
            words: words,
            cursor: if (words.len >= 5) 5 else words.len,
            byte_swapped: byte_swapped,
        };
    }

    pub fn readWord(idx: usize) -> u32 {
        const w = _.words[idx];
        return if (_.byte_swapped) swapU32(w) else w;
    }

    pub fn hasMore() -> bool {
        return _.cursor < _.words.len;
    }

    pub fn nextInstruction(*_) -> SpvDecodedInst? {
        if (_.cursor >= _.words.len) return null;
        const first = _.readWord(_.cursor);
        const word_count: u16 = @intCast((first >> 16) & 0xFFFF);
        const opcode: u16 = @intCast(first & 0xFFFF);
        if (word_count == 0) return null;
        const wc: usize = @intCast(word_count);
        if (_.cursor + wc > _.words.len) return null;
        const inst = SpvDecodedInst{
            opcode: opcode,
            word_count: word_count,
            operand_start: _.cursor + 1,
            operand_len: wc - 1,
        };
        _.cursor += wc;
        return inst;
    }

    /// Decode a NUL-terminated UTF-8 literal string embedded in SPIR-V operand words.
    pub fn decodeString(allocator: std.mem.Allocator, start_word: usize, max_words: usize) -> []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let w_i: usize = 0;
        while (w_i < max_words and start_word + w_i < _.words.len) {
            const w = _.readWord(start_word + w_i);
            const b0: u8 = @intCast(w & 0xFF);
            const b1: u8 = @intCast((w >> 8) & 0xFF);
            const b2: u8 = @intCast((w >> 16) & 0xFF);
            const b3: u8 = @intCast((w >> 24) & 0xFF);
            if (b0 == 0) break;
            try out.append(allocator, b0);
            if (b1 == 0) break;
            try out.append(allocator, b1);
            if (b2 == 0) break;
            try out.append(allocator, b2);
            if (b3 == 0) break;
            try out.append(allocator, b3);
            w_i += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

// ---------------------------------------------------------------------------
// SPIR-V Decoration Accumulator (`src/front/spv/mod.rs`)
// ---------------------------------------------------------------------------

pub struct SpvDecorationInfo {
    pub name: ([]const u8)?,
    pub built_in: BuiltIn?,
    pub location: u32?,
    pub descriptor_set: u32?,
    pub binding: u32?,
    pub offset: u32?,
    pub array_stride: u32?,
    pub matrix_stride: u32?,
    pub spec_id: u32?,
    pub non_readable: bool,
    pub non_writable: bool,
    pub flat: bool,
    pub no_perspective: bool,
    pub centroid: bool,
    pub sample: bool,
    pub invariant: bool,
    pub block: bool,
    pub buffer_block: bool,
    pub row_major: bool,
    pub col_major: bool,

    pub static fn empty() -> SpvDecorationInfo {
        return SpvDecorationInfo{
            name: null,
            built_in: null,
            location: null,
            descriptor_set: null,
            binding: null,
            offset: null,
            array_stride: null,
            matrix_stride: null,
            spec_id: null,
            non_readable: false,
            non_writable: false,
            flat: false,
            no_perspective: false,
            centroid: false,
            sample: false,
            invariant: false,
            block: false,
            buffer_block: false,
            row_major: false,
            col_major: false,
        };
    }

    /// Apply a SPIR-V `OpDecorate` / `OpMemberDecorate` code and optional literal operand.
    pub fn applyDecoration(*_, dec_code: u32, operand0: u32?) {
        switch (dec_code) {
            2 => _.block = true, // Block
            3 => _.buffer_block = true, // BufferBlock
            4 => _.row_major = true, // RowMajor
            5 => _.col_major = true, // ColMajor
            6 => _.array_stride = operand0, // ArrayStride
            7 => _.matrix_stride = operand0, // MatrixStride
            11 => { if (op := operand0) { _.built_in = mapSpvBuiltIn(op); } }, // BuiltIn
            13 => _.no_perspective = true, // NoPerspective
            14 => _.flat = true, // Flat
            16 => _.centroid = true, // Centroid
            17 => _.sample = true, // Sample
            18 => _.invariant = true, // Invariant
            24 => _.non_writable = true, // NonWritable
            25 => _.non_readable = true, // NonReadable
            30 => _.location = operand0, // Location
            33 => _.binding = operand0, // Binding
            34 => _.descriptor_set = operand0, // DescriptorSet
            35 => _.offset = operand0, // Offset
            1 => _.spec_id = operand0, // SpecId
            else => {},
        }
    }

    pub fn resolveStorageAccess() -> StorageAccess {
        if (_.non_writable and _.non_readable) return StorageAccess.empty();
        if (_.non_writable) return StorageAccess.LOAD;
        if (_.non_readable) return StorageAccess.STORE;
        return StorageAccess.LOAD.unionWith(StorageAccess.STORE);
    }

    pub fn resolveInterpolation() -> Interpolation {
        if (_.flat) return Interpolation.Flat;
        if (_.no_perspective) return Interpolation.Linear;
        return Interpolation.Perspective;
    }

    pub fn resolveSampling() -> Sampling {
        if (_.centroid) return Sampling.Centroid;
        if (_.sample) return Sampling.Sample;
        return Sampling.Center;
    }
}

// ---------------------------------------------------------------------------
// SPIR-V Enum Mappers (ExecutionModel, StorageClass, BuiltIn, Dim, Format)
// ---------------------------------------------------------------------------

pub fn mapSpvExecutionModel(model: u32) -> ShaderStage? {
    return switch (model) {
        0 => ShaderStage.Vertex,
        4 => ShaderStage.Fragment,
        5 => ShaderStage.Compute,
        5267 => ShaderStage.Task,
        5268 => ShaderStage.Mesh,
        else => null,
    };
}

pub fn mapSpvStorageClass(sc: u32, access: StorageAccess) -> AddressSpace? {
    return switch (sc) {
        0 => AddressSpace.Handle, // UniformConstant
        1 => AddressSpace.Private, // Input (lowered to stage args)
        2 => AddressSpace.Uniform, // Uniform
        3 => AddressSpace.Private, // Output (lowered to stage results)
        4 => AddressSpace.WorkGroup, // Workgroup
        6 => AddressSpace.Private, // Private
        7 => AddressSpace.Function, // Function
        9 => AddressSpace.Immediate, // PushConstant
        12 => AddressSpace{ .Storage = access }, // StorageBuffer
        else => null,
    };
}

pub fn mapSpvBuiltIn(code: u32) -> BuiltIn? {
    return switch (code) {
        0 => BuiltIn{ .Position = .{ .invariant = false } }, // Position
        1 => BuiltIn.PointSize,
        3 => BuiltIn.ClipDistance,
        4 => BuiltIn.CullDistance,
        5 => BuiltIn.VertexIndex, // VertexId
        6 => BuiltIn.InstanceIndex, // InstanceId
        7 => BuiltIn.PrimitiveIndex,
        15 => BuiltIn.FragCoord, // FragCoord (maps to Position in fragment)
        16 => BuiltIn.PointCoord,
        17 => BuiltIn.FrontFacing,
        18 => BuiltIn.SampleIndex,
        20 => BuiltIn.SampleMask,
        22 => BuiltIn.FragDepth,
        24 => BuiltIn.NumWorkGroups,
        25 => BuiltIn.WorkGroupSize,
        26 => BuiltIn.WorkGroupId,
        27 => BuiltIn.LocalInvocationId,
        28 => BuiltIn.GlobalInvocationId,
        29 => BuiltIn.LocalInvocationIndex,
        36 => BuiltIn.SubgroupSize,
        38 => BuiltIn.NumSubgroups,
        40 => BuiltIn.SubgroupId,
        41 => BuiltIn.SubgroupInvocationId,
        42 => BuiltIn.VertexIndex,
        43 => BuiltIn.InstanceIndex,
        4424 => BuiltIn.BaseVertex,
        4425 => BuiltIn.BaseInstance,
        4426 => BuiltIn.DrawID,
        4440 => BuiltIn.ViewIndex,
        else => null,
    };
}

pub fn mapSpvImageDim(dim_code: u32) -> ImageDimension? {
    return switch (dim_code) {
        0 => ImageDimension.D1,
        1 => ImageDimension.D2,
        2 => ImageDimension.D3,
        3 => ImageDimension.Cube,
        else => null,
    };
}

pub fn mapSpvImageFormat(fmt_code: u32) -> StorageFormat? {
    return switch (fmt_code) {
        1 => StorageFormat.Rgba32Float,
        2 => StorageFormat.Rgba16Float,
        3 => StorageFormat.R32Float,
        4 => StorageFormat.Rgba8Unorm,
        5 => StorageFormat.Rgba8Snorm,
        6 => StorageFormat.Rg32Float,
        7 => StorageFormat.Rg16Float,
        8 => StorageFormat.Rg11b10Ufloat,
        9 => StorageFormat.R16Float,
        10 => StorageFormat.Rgba16Unorm,
        11 => StorageFormat.Rgb10a2Unorm,
        12 => StorageFormat.Rg16Unorm,
        13 => StorageFormat.Rg8Unorm,
        14 => StorageFormat.R16Unorm,
        15 => StorageFormat.R8Unorm,
        16 => StorageFormat.Rgba16Snorm,
        17 => StorageFormat.Rg16Snorm,
        18 => StorageFormat.Rg8Snorm,
        19 => StorageFormat.R16Snorm,
        20 => StorageFormat.R8Snorm,
        21 => StorageFormat.Rgba32Sint,
        22 => StorageFormat.Rgba16Sint,
        23 => StorageFormat.Rgba8Sint,
        24 => StorageFormat.R32Sint,
        25 => StorageFormat.Rg32Sint,
        26 => StorageFormat.Rg16Sint,
        27 => StorageFormat.Rg8Sint,
        28 => StorageFormat.R16Sint,
        29 => StorageFormat.R8Sint,
        30 => StorageFormat.Rgba32Uint,
        31 => StorageFormat.Rgba16Uint,
        32 => StorageFormat.Rgba8Uint,
        33 => StorageFormat.R32Uint,
        34 => StorageFormat.Rgb10a2Uint,
        35 => StorageFormat.Rg32Uint,
        36 => StorageFormat.Rg16Uint,
        37 => StorageFormat.Rg8Uint,
        38 => StorageFormat.R16Uint,
        39 => StorageFormat.R8Uint,
        else => null,
    };
}

// ---------------------------------------------------------------------------
// SPIR-V Image Operands Decoder (`src/front/spv/image.rs`)
// ---------------------------------------------------------------------------

pub struct SpvImageOperands {
    pub bias_id: u32?,
    pub lod_id: u32?,
    pub grad_dx_id: u32?,
    pub grad_dy_id: u32?,
    pub const_offset_id: u32?,
    pub offset_id: u32?,
    pub sample_id: u32?,
    pub min_lod_id: u32?,

    pub static fn empty() -> SpvImageOperands {
        return SpvImageOperands{
            bias_id: null,
            lod_id: null,
            grad_dx_id: null,
            grad_dy_id: null,
            const_offset_id: null,
            offset_id: null,
            sample_id: null,
            min_lod_id: null,
        };
    }

    /// Decode SPIR-V ImageOperands bitmask + trailing operand words.
    pub static fn decode(mask: u32, extra_words: []const u32) -> SpvImageOperands? {
        let out = SpvImageOperands.empty();
        let pos: usize = 0;
        if ((mask & 0x0001) != 0) { // Bias
            if (pos >= extra_words.len) return null;
            out.bias_id = extra_words[pos];
            pos += 1;
        }
        if ((mask & 0x0002) != 0) { // Lod
            if (pos >= extra_words.len) return null;
            out.lod_id = extra_words[pos];
            pos += 1;
        }
        if ((mask & 0x0004) != 0) { // Grad
            if (pos + 1 >= extra_words.len) return null;
            out.grad_dx_id = extra_words[pos];
            out.grad_dy_id = extra_words[pos + 1];
            pos += 2;
        }
        if ((mask & 0x0008) != 0) { // ConstOffset
            if (pos >= extra_words.len) return null;
            out.const_offset_id = extra_words[pos];
            pos += 1;
        }
        if ((mask & 0x0010) != 0) { // Offset
            if (pos >= extra_words.len) return null;
            out.offset_id = extra_words[pos];
            pos += 1;
        }
        if ((mask & 0x0040) != 0) { // Sample
            if (pos >= extra_words.len) return null;
            out.sample_id = extra_words[pos];
            pos += 1;
        }
        if ((mask & 0x0080) != 0) { // MinLod
            if (pos >= extra_words.len) return null;
            out.min_lod_id = extra_words[pos];
            pos += 1;
        }
        return out;
    }
}

// ---------------------------------------------------------------------------
// SPIR-V GLSL.std.450 Extended Instruction Mapper & Null Constant Helper
// ---------------------------------------------------------------------------

pub fn mapGlslStd450Op(op_code: u32) -> MathFunction? {
    return switch (op_code) {
        1 => MathFunction.Round, // Round
        2 => MathFunction.Round, // RoundEven
        3 => MathFunction.Trunc,
        4 => MathFunction.Abs, // FAbs
        5 => MathFunction.Abs, // SAbs
        6 => MathFunction.Sign, // FSign
        7 => MathFunction.Sign, // SSign
        8 => MathFunction.Floor,
        9 => MathFunction.Ceil,
        10 => MathFunction.Fract,
        11 => MathFunction.Radians,
        12 => MathFunction.Degrees,
        13 => MathFunction.Sin,
        14 => MathFunction.Cos,
        15 => MathFunction.Tan,
        16 => MathFunction.Asin,
        17 => MathFunction.Acos,
        18 => MathFunction.Atan,
        19 => MathFunction.Sinh,
        20 => MathFunction.Cosh,
        21 => MathFunction.Tanh,
        22 => MathFunction.Asinh,
        23 => MathFunction.Acosh,
        24 => MathFunction.Atanh,
        25 => MathFunction.Atan2,
        26 => MathFunction.Pow,
        27 => MathFunction.Exp,
        28 => MathFunction.Log,
        29 => MathFunction.Exp2,
        30 => MathFunction.Log2,
        31 => MathFunction.Sqrt,
        32 => MathFunction.InverseSqrt,
        33 => MathFunction.Determinant,
        34 => MathFunction.Inverse,
        35 => MathFunction.Modf,
        37 => MathFunction.Min, // FMin
        38 => MathFunction.Min, // UMin
        39 => MathFunction.Min, // SMin
        40 => MathFunction.Max, // FMax
        41 => MathFunction.Max, // UMax
        42 => MathFunction.Max, // SMax
        43 => MathFunction.Clamp, // FClamp
        44 => MathFunction.Clamp, // UClamp
        45 => MathFunction.Clamp, // SClamp
        46 => MathFunction.Mix, // FMix
        48 => MathFunction.Step,
        49 => MathFunction.SmoothStep,
        50 => MathFunction.Fma,
        51 => MathFunction.Frexp,
        53 => MathFunction.Ldexp,
        54 => MathFunction.Pack4x8snorm,
        55 => MathFunction.Pack4x8unorm,
        56 => MathFunction.Pack2x16snorm,
        57 => MathFunction.Pack2x16unorm,
        58 => MathFunction.Pack2x16float,
        62 => MathFunction.Unpack4x8snorm,
        63 => MathFunction.Unpack4x8unorm,
        64 => MathFunction.Unpack2x16snorm,
        65 => MathFunction.Unpack2x16unorm,
        66 => MathFunction.Unpack2x16float,
        67 => MathFunction.Length,
        68 => MathFunction.Distance,
        69 => MathFunction.Cross,
        70 => MathFunction.Normalize,
        71 => MathFunction.FaceForward,
        72 => MathFunction.Reflect,
        73 => MathFunction.Refract,
        74 => MathFunction.FirstTrailingBit, // FindILsb
        75 => MathFunction.FirstLeadingBit, // FindSMsb
        76 => MathFunction.FirstLeadingBit, // FindUMsb
        else => null,
    };
}

/// Synthesize a zero `Literal` for a SPIR-V `OpConstantNull` scalar type (`src/front/spv/null.rs`).
pub fn spvNullLiteralForScalar(s: Scalar) -> Literal? {
    return switch (s.kind) {
        .Bool => Literal{ .Bool = false },
        .Sint => if (s.width == 4) Literal{ .I32 = 0 } else if (s.width == 8) Literal{ .I64 = 0 } else null,
        .Uint => if (s.width == 4) Literal{ .U32 = 0 } else if (s.width == 8) Literal{ .U64 = 0 } else null,
        .Float => if (s.width == 4) Literal{ .F32 = 0.0 } else if (s.width == 8) Literal{ .F64 = 0.0 } else null,
        else => null,
    };
}

/// Summary statistics from scanning a SPIR-V binary word stream.
pub struct SpvModuleScanSummary {
    pub version_major: u8,
    pub version_minor: u8,
    pub id_bound: u32,
    pub instruction_count: usize,
    pub capability_count: usize,
    pub entry_point_count: usize,
    pub function_count: usize,
    pub type_count: usize,
    pub decoration_count: usize,
    pub err: SpvParseErrorKind,
}

/// Scan a SPIR-V binary module word slice and summarize its structural sections.
pub fn scanSpvBinaryModule(words: []const u32) -> SpvModuleScanSummary {
    const hres = parseSpvHeader(words);
    if (hres.err != SpvParseErrorKind.Ok) {
        return SpvModuleScanSummary{
            version_major: 0,
            version_minor: 0,
            id_bound: 0,
            instruction_count: 0,
            capability_count: 0,
            entry_point_count: 0,
            function_count: 0,
            type_count: 0,
            decoration_count: 0,
            err: hres.err,
        };
    }
    const hdr = hres.header.?;
    let stream = SpvWordStream.init(words, hdr.byte_swapped);
    let summary = SpvModuleScanSummary{
        version_major: hdr.version_major,
        version_minor: hdr.version_minor,
        id_bound: hdr.bound,
        instruction_count: 0,
        capability_count: 0,
        entry_point_count: 0,
        function_count: 0,
        type_count: 0,
        decoration_count: 0,
        err: SpvParseErrorKind.Ok,
    };

    while (inst := stream.nextInstruction()) {
        summary.instruction_count += 1;
        switch (inst.opcode) {
            17 => summary.capability_count += 1, // OpCapability
            15 => summary.entry_point_count += 1, // OpEntryPoint
            54 => summary.function_count += 1, // OpFunction
            19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33 => summary.type_count += 1, // OpType*
            71, 72 => summary.decoration_count += 1, // OpDecorate / OpMemberDecorate
            else => {},
        }
    }
    return summary;
}
