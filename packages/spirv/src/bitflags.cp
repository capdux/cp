// packages/spirv/src/bitflags.cp — SPIR-V Header Constants & Operand Bitflags

pub type Word = u32;
pub const MAGIC_NUMBER: u32 = 0x07230203;
pub const MAJOR_VERSION: u8 = 1;
pub const MINOR_VERSION: u8 = 6;
pub const REVISION: u8 = 4;
pub const VERSION_WORD: u32 = 0x00010600;

pub fn encodeVersion(major: u8, minor: u8): u32 {
    return (@as(u32, major) << 16) | (@as(u32, minor) << 8);
}

pub fn decodeMajorVersion(version_word: u32): u8 {
    return @intCast((version_word >> 16) & 0xFF);
}

pub fn decodeMinorVersion(version_word: u32): u8 {
    return @intCast((version_word >> 8) & 0xFF);
}

pub fn encodeInstructionWord(word_count: u16, opcode: u16): Word {
    return (@as(u32, word_count) << 16) | @as(u32, opcode);
}

pub fn decodeWordCount(instruction_word: Word): u16 {
    return @intCast((instruction_word >> 16) & 0xFFFF);
}

pub fn decodeOpcode(instruction_word: Word): u16 {
    return @intCast(instruction_word & 0xFFFF);
}

pub struct SpirvHeader {
    pub magic: Word;
    pub version: Word;
    pub generator: Word;
    pub bound: Word;
    pub schema: Word;

    pub static fn init(generator: Word, bound: Word): SpirvHeader {
        return SpirvHeader {
            magic: MAGIC_NUMBER,
            version: VERSION_WORD,
            generator: generator,
            bound: bound,
            schema: 0,
        };
    }

    pub fn isValid(): bool {
        return _.magic == MAGIC_NUMBER && _.schema == 0;
    }

    pub fn majorVersion(): u8 {
        return decodeMajorVersion(_.version);
    }

    pub fn minorVersion(): u8 {
        return decodeMinorVersion(_.version);
    }
}

pub struct ImageOperands {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const BIAS: u32 = 1;
    pub const LOD: u32 = 2;
    pub const GRAD: u32 = 4;
    pub const CONST_OFFSET: u32 = 8;
    pub const OFFSET: u32 = 16;
    pub const CONST_OFFSETS: u32 = 32;
    pub const SAMPLE: u32 = 64;
    pub const MIN_LOD: u32 = 128;
    pub const MAKE_TEXEL_AVAILABLE: u32 = 256;
    pub const MAKE_TEXEL_VISIBLE: u32 = 512;
    pub const NON_PRIVATE_TEXEL: u32 = 1024;
    pub const VOLATILE_TEXEL: u32 = 2048;
    pub const SIGN_EXTEND: u32 = 4096;
    pub const ZERO_EXTEND: u32 = 8192;
    pub const NONTEMPORAL: u32 = 16384;
    pub const OFFSETS: u32 = 65536;

    pub static fn empty(): ImageOperands { return ImageOperands { bits: 0 }; }
    pub static fn fromBits(bits: u32): ImageOperands { return ImageOperands { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: ImageOperands): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: ImageOperands): ImageOperands { return ImageOperands { bits: _.bits | other.bits }; }
    pub fn intersect(other: ImageOperands): ImageOperands { return ImageOperands { bits: _.bits & other.bits }; }
    pub fn difference(other: ImageOperands): ImageOperands { return ImageOperands { bits: _.bits & (~other.bits) }; }
}

pub struct FPFastMathMode {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const NOT_NAN: u32 = 1;
    pub const NOT_INF: u32 = 2;
    pub const NSZ: u32 = 4;
    pub const ALLOW_RECIP: u32 = 8;
    pub const FAST: u32 = 16;
    pub const ALLOW_CONTRACT: u32 = 65536;
    pub const ALLOW_REASSOC: u32 = 131072;
    pub const ALLOW_TRANSFORM: u32 = 262144;

    pub static fn empty(): FPFastMathMode { return FPFastMathMode { bits: 0 }; }
    pub static fn fromBits(bits: u32): FPFastMathMode { return FPFastMathMode { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: FPFastMathMode): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: FPFastMathMode): FPFastMathMode { return FPFastMathMode { bits: _.bits | other.bits }; }
    pub fn intersect(other: FPFastMathMode): FPFastMathMode { return FPFastMathMode { bits: _.bits & other.bits }; }
    pub fn difference(other: FPFastMathMode): FPFastMathMode { return FPFastMathMode { bits: _.bits & (~other.bits) }; }
}

pub struct SelectionControl {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const FLATTEN: u32 = 1;
    pub const DONT_FLATTEN: u32 = 2;

    pub static fn empty(): SelectionControl { return SelectionControl { bits: 0 }; }
    pub static fn fromBits(bits: u32): SelectionControl { return SelectionControl { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: SelectionControl): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: SelectionControl): SelectionControl { return SelectionControl { bits: _.bits | other.bits }; }
    pub fn intersect(other: SelectionControl): SelectionControl { return SelectionControl { bits: _.bits & other.bits }; }
    pub fn difference(other: SelectionControl): SelectionControl { return SelectionControl { bits: _.bits & (~other.bits) }; }
}

pub struct LoopControl {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const UNROLL: u32 = 1;
    pub const DONT_UNROLL: u32 = 2;
    pub const DEPENDENCY_INFINITE: u32 = 4;
    pub const DEPENDENCY_LENGTH: u32 = 8;
    pub const MIN_ITERATIONS: u32 = 16;
    pub const MAX_ITERATIONS: u32 = 32;
    pub const ITERATION_MULTIPLE: u32 = 64;
    pub const PEEL_COUNT: u32 = 128;
    pub const PARTIAL_COUNT: u32 = 256;
    pub const INITIATION_INTERVAL_ALTERA: u32 = 65536;
    pub const MAX_CONCURRENCY_ALTERA: u32 = 131072;
    pub const DEPENDENCY_ARRAY_ALTERA: u32 = 262144;
    pub const PIPELINE_ENABLE_ALTERA: u32 = 524288;
    pub const LOOP_COALESCE_ALTERA: u32 = 1048576;
    pub const MAX_INTERLEAVING_ALTERA: u32 = 2097152;
    pub const SPECULATED_ITERATIONS_ALTERA: u32 = 4194304;
    pub const NO_FUSION_ALTERA: u32 = 8388608;
    pub const LOOP_COUNT_ALTERA: u32 = 16777216;
    pub const MAX_REINVOCATION_DELAY_ALTERA: u32 = 33554432;

    pub static fn empty(): LoopControl { return LoopControl { bits: 0 }; }
    pub static fn fromBits(bits: u32): LoopControl { return LoopControl { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: LoopControl): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: LoopControl): LoopControl { return LoopControl { bits: _.bits | other.bits }; }
    pub fn intersect(other: LoopControl): LoopControl { return LoopControl { bits: _.bits & other.bits }; }
    pub fn difference(other: LoopControl): LoopControl { return LoopControl { bits: _.bits & (~other.bits) }; }
}

pub struct FunctionControl {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const INLINE: u32 = 1;
    pub const DONT_INLINE: u32 = 2;
    pub const PURE: u32 = 4;
    pub const CONST: u32 = 8;
    pub const OPT_NONE_EXT: u32 = 65536;

    pub static fn empty(): FunctionControl { return FunctionControl { bits: 0 }; }
    pub static fn fromBits(bits: u32): FunctionControl { return FunctionControl { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: FunctionControl): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: FunctionControl): FunctionControl { return FunctionControl { bits: _.bits | other.bits }; }
    pub fn intersect(other: FunctionControl): FunctionControl { return FunctionControl { bits: _.bits & other.bits }; }
    pub fn difference(other: FunctionControl): FunctionControl { return FunctionControl { bits: _.bits & (~other.bits) }; }
}

pub struct MemorySemantics {
    pub bits: u32;

    pub const RELAXED: u32 = 0;
    pub const ACQUIRE: u32 = 2;
    pub const RELEASE: u32 = 4;
    pub const ACQUIRE_RELEASE: u32 = 8;
    pub const SEQUENTIALLY_CONSISTENT: u32 = 16;
    pub const UNIFORM_MEMORY: u32 = 64;
    pub const SUBGROUP_MEMORY: u32 = 128;
    pub const WORKGROUP_MEMORY: u32 = 256;
    pub const CROSS_WORKGROUP_MEMORY: u32 = 512;
    pub const ATOMIC_COUNTER_MEMORY: u32 = 1024;
    pub const IMAGE_MEMORY: u32 = 2048;
    pub const OUTPUT_MEMORY: u32 = 4096;
    pub const MAKE_AVAILABLE: u32 = 8192;
    pub const MAKE_VISIBLE: u32 = 16384;
    pub const VOLATILE: u32 = 32768;

    pub static fn empty(): MemorySemantics { return MemorySemantics { bits: 0 }; }
    pub static fn fromBits(bits: u32): MemorySemantics { return MemorySemantics { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: MemorySemantics): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: MemorySemantics): MemorySemantics { return MemorySemantics { bits: _.bits | other.bits }; }
    pub fn intersect(other: MemorySemantics): MemorySemantics { return MemorySemantics { bits: _.bits & other.bits }; }
    pub fn difference(other: MemorySemantics): MemorySemantics { return MemorySemantics { bits: _.bits & (~other.bits) }; }
}

pub struct MemoryAccess {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const VOLATILE: u32 = 1;
    pub const ALIGNED: u32 = 2;
    pub const NONTEMPORAL: u32 = 4;
    pub const MAKE_POINTER_AVAILABLE: u32 = 8;
    pub const MAKE_POINTER_VISIBLE: u32 = 16;
    pub const NON_PRIVATE_POINTER: u32 = 32;
    pub const ALIAS_SCOPE_INTEL_MASK: u32 = 65536;
    pub const NO_ALIAS_INTEL_MASK: u32 = 131072;

    pub static fn empty(): MemoryAccess { return MemoryAccess { bits: 0 }; }
    pub static fn fromBits(bits: u32): MemoryAccess { return MemoryAccess { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: MemoryAccess): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: MemoryAccess): MemoryAccess { return MemoryAccess { bits: _.bits | other.bits }; }
    pub fn intersect(other: MemoryAccess): MemoryAccess { return MemoryAccess { bits: _.bits & other.bits }; }
    pub fn difference(other: MemoryAccess): MemoryAccess { return MemoryAccess { bits: _.bits & (~other.bits) }; }
}

pub struct KernelProfilingInfo {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const CMD_EXEC_TIME: u32 = 1;

    pub static fn empty(): KernelProfilingInfo { return KernelProfilingInfo { bits: 0 }; }
    pub static fn fromBits(bits: u32): KernelProfilingInfo { return KernelProfilingInfo { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: KernelProfilingInfo): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: KernelProfilingInfo): KernelProfilingInfo { return KernelProfilingInfo { bits: _.bits | other.bits }; }
    pub fn intersect(other: KernelProfilingInfo): KernelProfilingInfo { return KernelProfilingInfo { bits: _.bits & other.bits }; }
    pub fn difference(other: KernelProfilingInfo): KernelProfilingInfo { return KernelProfilingInfo { bits: _.bits & (~other.bits) }; }
}

pub struct RayFlags {
    pub bits: u32;

    pub const NONE_KHR: u32 = 0;
    pub const OPAQUE_KHR: u32 = 1;
    pub const NO_OPAQUE_KHR: u32 = 2;
    pub const TERMINATE_ON_FIRST_HIT_KHR: u32 = 4;
    pub const SKIP_CLOSEST_HIT_SHADER_KHR: u32 = 8;
    pub const CULL_BACK_FACING_TRIANGLES_KHR: u32 = 16;
    pub const CULL_FRONT_FACING_TRIANGLES_KHR: u32 = 32;
    pub const CULL_OPAQUE_KHR: u32 = 64;
    pub const CULL_NO_OPAQUE_KHR: u32 = 128;
    pub const SKIP_TRIANGLES_KHR: u32 = 256;
    pub const SKIP_AAB_BS_KHR: u32 = 512;
    pub const FORCE_OPACITY_MICROMAP2_STATE_EXT: u32 = 1024;

    pub static fn empty(): RayFlags { return RayFlags { bits: 0 }; }
    pub static fn fromBits(bits: u32): RayFlags { return RayFlags { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: RayFlags): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: RayFlags): RayFlags { return RayFlags { bits: _.bits | other.bits }; }
    pub fn intersect(other: RayFlags): RayFlags { return RayFlags { bits: _.bits & other.bits }; }
    pub fn difference(other: RayFlags): RayFlags { return RayFlags { bits: _.bits & (~other.bits) }; }
}

pub struct FragmentShadingRate {
    pub bits: u32;

    pub const VERTICAL2_PIXELS: u32 = 1;
    pub const VERTICAL4_PIXELS: u32 = 2;
    pub const HORIZONTAL2_PIXELS: u32 = 4;
    pub const HORIZONTAL4_PIXELS: u32 = 8;

    pub static fn empty(): FragmentShadingRate { return FragmentShadingRate { bits: 0 }; }
    pub static fn fromBits(bits: u32): FragmentShadingRate { return FragmentShadingRate { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: FragmentShadingRate): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: FragmentShadingRate): FragmentShadingRate { return FragmentShadingRate { bits: _.bits | other.bits }; }
    pub fn intersect(other: FragmentShadingRate): FragmentShadingRate { return FragmentShadingRate { bits: _.bits & other.bits }; }
    pub fn difference(other: FragmentShadingRate): FragmentShadingRate { return FragmentShadingRate { bits: _.bits & (~other.bits) }; }
}

pub struct RawAccessChainOperands {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const ROBUSTNESS_PER_COMPONENT_NV: u32 = 1;
    pub const ROBUSTNESS_PER_ELEMENT_NV: u32 = 2;

    pub static fn empty(): RawAccessChainOperands { return RawAccessChainOperands { bits: 0 }; }
    pub static fn fromBits(bits: u32): RawAccessChainOperands { return RawAccessChainOperands { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: RawAccessChainOperands): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: RawAccessChainOperands): RawAccessChainOperands { return RawAccessChainOperands { bits: _.bits | other.bits }; }
    pub fn intersect(other: RawAccessChainOperands): RawAccessChainOperands { return RawAccessChainOperands { bits: _.bits & other.bits }; }
    pub fn difference(other: RawAccessChainOperands): RawAccessChainOperands { return RawAccessChainOperands { bits: _.bits & (~other.bits) }; }
}

pub struct CooperativeMatrixOperands {
    pub bits: u32;

    pub const NONE_KHR: u32 = 0;
    pub const MATRIX_A_SIGNED_COMPONENTS_KHR: u32 = 1;
    pub const MATRIX_B_SIGNED_COMPONENTS_KHR: u32 = 2;
    pub const MATRIX_C_SIGNED_COMPONENTS_KHR: u32 = 4;
    pub const MATRIX_RESULT_SIGNED_COMPONENTS_KHR: u32 = 8;
    pub const SATURATING_ACCUMULATION_KHR: u32 = 16;

    pub static fn empty(): CooperativeMatrixOperands { return CooperativeMatrixOperands { bits: 0 }; }
    pub static fn fromBits(bits: u32): CooperativeMatrixOperands { return CooperativeMatrixOperands { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: CooperativeMatrixOperands): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: CooperativeMatrixOperands): CooperativeMatrixOperands { return CooperativeMatrixOperands { bits: _.bits | other.bits }; }
    pub fn intersect(other: CooperativeMatrixOperands): CooperativeMatrixOperands { return CooperativeMatrixOperands { bits: _.bits & other.bits }; }
    pub fn difference(other: CooperativeMatrixOperands): CooperativeMatrixOperands { return CooperativeMatrixOperands { bits: _.bits & (~other.bits) }; }
}

pub struct CooperativeMatrixReduce {
    pub bits: u32;

    pub const ROW: u32 = 1;
    pub const COLUMN: u32 = 2;
    pub const _2X2: u32 = 4;

    pub static fn empty(): CooperativeMatrixReduce { return CooperativeMatrixReduce { bits: 0 }; }
    pub static fn fromBits(bits: u32): CooperativeMatrixReduce { return CooperativeMatrixReduce { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: CooperativeMatrixReduce): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: CooperativeMatrixReduce): CooperativeMatrixReduce { return CooperativeMatrixReduce { bits: _.bits | other.bits }; }
    pub fn intersect(other: CooperativeMatrixReduce): CooperativeMatrixReduce { return CooperativeMatrixReduce { bits: _.bits & other.bits }; }
    pub fn difference(other: CooperativeMatrixReduce): CooperativeMatrixReduce { return CooperativeMatrixReduce { bits: _.bits & (~other.bits) }; }
}

pub struct TensorAddressingOperands {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const TENSOR_VIEW: u32 = 1;
    pub const DECODE_FUNC: u32 = 2;

    pub static fn empty(): TensorAddressingOperands { return TensorAddressingOperands { bits: 0 }; }
    pub static fn fromBits(bits: u32): TensorAddressingOperands { return TensorAddressingOperands { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: TensorAddressingOperands): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: TensorAddressingOperands): TensorAddressingOperands { return TensorAddressingOperands { bits: _.bits | other.bits }; }
    pub fn intersect(other: TensorAddressingOperands): TensorAddressingOperands { return TensorAddressingOperands { bits: _.bits & other.bits }; }
    pub fn difference(other: TensorAddressingOperands): TensorAddressingOperands { return TensorAddressingOperands { bits: _.bits & (~other.bits) }; }
}

pub struct MatrixMultiplyAccumulateOperands {
    pub bits: u32;

    pub const NONE: u32 = 0;
    pub const MATRIX_A_SIGNED_COMPONENTS_INTEL: u32 = 1;
    pub const MATRIX_B_SIGNED_COMPONENTS_INTEL: u32 = 2;
    pub const MATRIX_CB_FLOAT16_INTEL: u32 = 4;
    pub const MATRIX_RESULT_B_FLOAT16_INTEL: u32 = 8;
    pub const MATRIX_A_PACKED_INT8_INTEL: u32 = 16;
    pub const MATRIX_B_PACKED_INT8_INTEL: u32 = 32;
    pub const MATRIX_A_PACKED_INT4_INTEL: u32 = 64;
    pub const MATRIX_B_PACKED_INT4_INTEL: u32 = 128;
    pub const MATRIX_ATF32INTEL: u32 = 256;
    pub const MATRIX_BTF32INTEL: u32 = 512;
    pub const MATRIX_A_PACKED_FLOAT16_INTEL: u32 = 1024;
    pub const MATRIX_B_PACKED_FLOAT16_INTEL: u32 = 2048;
    pub const MATRIX_A_PACKED_B_FLOAT16_INTEL: u32 = 4096;
    pub const MATRIX_B_PACKED_B_FLOAT16_INTEL: u32 = 8192;

    pub static fn empty(): MatrixMultiplyAccumulateOperands { return MatrixMultiplyAccumulateOperands { bits: 0 }; }
    pub static fn fromBits(bits: u32): MatrixMultiplyAccumulateOperands { return MatrixMultiplyAccumulateOperands { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: MatrixMultiplyAccumulateOperands): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: MatrixMultiplyAccumulateOperands): MatrixMultiplyAccumulateOperands { return MatrixMultiplyAccumulateOperands { bits: _.bits | other.bits }; }
    pub fn intersect(other: MatrixMultiplyAccumulateOperands): MatrixMultiplyAccumulateOperands { return MatrixMultiplyAccumulateOperands { bits: _.bits & other.bits }; }
    pub fn difference(other: MatrixMultiplyAccumulateOperands): MatrixMultiplyAccumulateOperands { return MatrixMultiplyAccumulateOperands { bits: _.bits & (~other.bits) }; }
}

pub struct TensorOperands {
    pub bits: u32;

    pub const NONE_ARM: u32 = 0;
    pub const NONTEMPORAL_ARM: u32 = 1;
    pub const OUT_OF_BOUNDS_VALUE_ARM: u32 = 2;
    pub const MAKE_ELEMENT_AVAILABLE_ARM: u32 = 4;
    pub const MAKE_ELEMENT_VISIBLE_ARM: u32 = 8;
    pub const NON_PRIVATE_ELEMENT_ARM: u32 = 16;

    pub static fn empty(): TensorOperands { return TensorOperands { bits: 0 }; }
    pub static fn fromBits(bits: u32): TensorOperands { return TensorOperands { bits: bits }; }
    pub fn raw(): u32 { return _.bits; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: TensorOperands): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: TensorOperands): TensorOperands { return TensorOperands { bits: _.bits | other.bits }; }
    pub fn intersect(other: TensorOperands): TensorOperands { return TensorOperands { bits: _.bits & other.bits }; }
    pub fn difference(other: TensorOperands): TensorOperands { return TensorOperands { bits: _.bits & (~other.bits) }; }
}

