// SPIR-V binary format definitions, enumerations, bitmasks, opcodes, and GLSL.std.450 extended opcodes.
// Mirrors SPIR-V 1.6 specification & `rspirv::spirv` constants used by `naga-31.0.1/src/back/spv/`.

const std = @import("std");

/// Fundamental 32-bit SPIR-V binary word.
pub type Word = u32;

/// SPIR-V binary magic number (`0x07230203`).
pub const MAGIC_NUMBER: Word = 0x07230203;

/// Number of 32-bit words in the SPIR-V binary header.
pub const HEADER_SIZE: usize = 5;

/// Naga SPIR-V generator magic number (khronos registered ID 28, version 1).
pub const GENERATOR: Word = (28 << 16) | 1;

/// SPIR-V version pair `(major, minor)`.
pub struct SpvVersion {
    major: u8 = 1,
    minor: u8 = 3,

    pub const V1_0: SpvVersion = SpvVersion{ major: 1, minor: 0 };
    pub const V1_1: SpvVersion = SpvVersion{ major: 1, minor: 1 };
    pub const V1_2: SpvVersion = SpvVersion{ major: 1, minor: 2 };
    pub const V1_3: SpvVersion = SpvVersion{ major: 1, minor: 3 };
    pub const V1_4: SpvVersion = SpvVersion{ major: 1, minor: 4 };
    pub const V1_5: SpvVersion = SpvVersion{ major: 1, minor: 5 };
    pub const V1_6: SpvVersion = SpvVersion{ major: 1, minor: 6 };

    static fn new(major: u8, minor: u8): SpvVersion {
        return SpvVersion{ major: major, minor: minor };
    }

    fn toWord(): Word {
        return (Word(_.major) << 16) | (Word(_.minor) << 8);
    }

    fn atLeast(major: u8, minor: u8): bool {
        if (_.major != major) {
            return _.major > major;
        }
        return _.minor >= minor;
    }

    fn eql(other: SpvVersion): bool {
        return _.major == other.major && _.minor == other.minor;
    }
}

/// Standard SPIR-V extension names.
pub const EXT_GLSL_STD_450: string = "GLSL.std.450";
pub const EXT_SPV_KHR_STORAGE_BUFFER_STORAGE_CLASS: string = "SPV_KHR_storage_buffer_storage_class";
pub const EXT_SPV_KHR_SHADER_DRAW_PARAMETERS: string = "SPV_KHR_shader_draw_parameters";
pub const EXT_SPV_KHR_MULTIVIEW: string = "SPV_KHR_multiview";
pub const EXT_SPV_KHR_16BIT_STORAGE: string = "SPV_KHR_16bit_storage";
pub const EXT_SPV_KHR_8BIT_STORAGE: string = "SPV_KHR_8bit_storage";
pub const EXT_SPV_KHR_FLOAT_CONTROLS: string = "SPV_KHR_float_controls";
pub const EXT_SPV_KHR_RAY_QUERY: string = "SPV_KHR_ray_query";
pub const EXT_SPV_KHR_RAY_TRACING: string = "SPV_KHR_ray_tracing";
pub const EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH: string = "SPV_KHR_ray_tracing_position_fetch";
pub const EXT_SPV_KHR_TERMINATE_INVOCATION: string = "SPV_KHR_terminate_invocation";
pub const EXT_SPV_KHR_INTEGER_DOT_PRODUCT: string = "SPV_KHR_integer_dot_product";
pub const EXT_SPV_KHR_VULKAN_MEMORY_MODEL: string = "SPV_KHR_vulkan_memory_model";
pub const EXT_SPV_KHR_COOPERATIVE_MATRIX: string = "SPV_KHR_cooperative_matrix";
pub const EXT_SPV_KHR_FRAGMENT_SHADER_BARYCENTRIC: string = "SPV_KHR_fragment_shader_barycentric";
pub const EXT_SPV_KHR_NON_SEMANTIC_INFO: string = "SPV_KHR_non_semantic_info";
pub const EXT_SPV_EXT_DEMOTE_TO_HELPER_INVOCATION: string = "SPV_EXT_demote_to_helper_invocation";
pub const EXT_SPV_EXT_DESCRIPTOR_INDEXING: string = "SPV_EXT_descriptor_indexing";
pub const EXT_SPV_EXT_SHADER_VIEWPORT_INDEX_LAYER: string = "SPV_EXT_shader_viewport_index_layer";
pub const EXT_SPV_EXT_SHADER_ATOMIC_FLOAT_ADD: string = "SPV_EXT_shader_atomic_float_add";
pub const EXT_SPV_EXT_SHADER_ATOMIC_FLOAT_MIN_MAX: string = "SPV_EXT_shader_atomic_float_min_max";
pub const EXT_SPV_EXT_MESH_SHADER: string = "SPV_EXT_mesh_shader";
pub const EXT_SPV_NV_SHADER_INVOCATION_REORDER: string = "SPV_NV_shader_invocation_reorder";
pub const EXT_SPV_GOOGLE_HLSL_FUNCTIONALITY1: string = "SPV_GOOGLE_hlsl_functionality1";
pub const EXT_SPV_GOOGLE_USER_TYPE: string = "SPV_GOOGLE_user_type";
pub const EXT_NON_SEMANTIC_DEBUG_PRINTF: string = "NonSemantic.DebugPrintf";

/// SPIR-V `SourceLanguage` enumeration.
pub enum SourceLanguage: Word {
    Unknown = 0,
    ESSL = 1,
    GLSL = 2,
    OpenCL_C = 3,
    OpenCL_CPP = 4,
    HLSL = 5,
    CPP_for_OpenCL = 6,
    SYCL = 7,
    HERO_C = 8,
    NZSL = 9,
    WGSL = 10,
    Slang = 11,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `ExecutionModel` enumeration.
pub enum ExecutionModel: Word {
    Vertex = 0,
    TessellationControl = 1,
    TessellationEvaluation = 2,
    Geometry = 3,
    Fragment = 4,
    GLCompute = 5,
    Kernel = 6,
    TaskNV = 5267,
    MeshNV = 5268,
    RayGenerationKHR = 5313,
    IntersectionKHR = 5314,
    AnyHitKHR = 5315,
    ClosestHitKHR = 5316,
    MissKHR = 5317,
    CallableKHR = 5318,
    TaskEXT = 5364,
    MeshEXT = 5365,

    fn toWord(): Word {
        return _ as Word;
    }

    fn isRayTracing(): bool {
        return switch (_) {
            .RayGenerationKHR | .IntersectionKHR | .AnyHitKHR | .ClosestHitKHR | .MissKHR | .CallableKHR => true,
            else => false,
        };
    }

    fn isMeshPipeline(): bool {
        return switch (_) {
            .TaskEXT | .MeshEXT | .TaskNV | .MeshNV => true,
            else => false,
        };
    }
}

/// SPIR-V `AddressingModel` enumeration.
pub enum AddressingModel: Word {
    Logical = 0,
    Physical32 = 1,
    Physical64 = 2,
    PhysicalStorageBuffer64 = 5348,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `MemoryModel` enumeration.
pub enum MemoryModel: Word {
    Simple = 0,
    GLSL450 = 1,
    OpenCL = 2,
    Vulkan = 3,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `ExecutionMode` enumeration.
pub enum ExecutionMode: Word {
    Invocations = 0,
    SpacingEqual = 1,
    SpacingFractionalEven = 2,
    SpacingFractionalOdd = 3,
    VertexOrderCw = 4,
    VertexOrderCcw = 5,
    PixelCenterInteger = 6,
    OriginUpperLeft = 7,
    OriginLowerLeft = 8,
    EarlyFragmentTests = 9,
    PointMode = 10,
    Xfb = 11,
    DepthReplacing = 12,
    DepthGreater = 14,
    DepthLess = 15,
    DepthUnchanged = 16,
    LocalSize = 17,
    LocalSizeHint = 18,
    InputPoints = 19,
    InputLines = 20,
    InputLinesAdjacency = 21,
    Triangles = 22,
    InputTrianglesAdjacency = 23,
    Quads = 24,
    Isolines = 25,
    OutputVertices = 26,
    OutputPoints = 27,
    OutputLineStrip = 28,
    OutputTriangleStrip = 29,
    VecTypeHint = 30,
    ContractionOff = 31,
    Initializer = 33,
    Finalizer = 34,
    SubgroupSize = 35,
    SubgroupsPerWorkgroup = 36,
    SubgroupsPerWorkgroupId = 37,
    LocalSizeId = 38,
    LocalSizeHintId = 39,
    NonCoherentColorAttachmentReadEXT = 4169,
    NonCoherentDepthAttachmentReadEXT = 4170,
    NonCoherentStencilAttachmentReadEXT = 4171,
    SubgroupUniformControlFlowKHR = 4421,
    PostDepthCoverage = 4446,
    DenormPreserve = 4459,
    DenormFlushToZero = 4460,
    SignedZeroInfNanPreserve = 4461,
    RoundingModeRTE = 4462,
    RoundingModeRTZ = 4463,
    EarlyAndLateFragmentTestsAMD = 5017,
    StencilRefReplacingEXT = 5027,
    OutputLinesEXT = 5269,
    OutputPrimitivesEXT = 5270,
    DerivativeGroupQuadsNV = 5289,
    DerivativeGroupLinearNV = 5290,
    OutputTrianglesEXT = 5298,
    PixelInterlockOrderedEXT = 5366,
    PixelInterlockUnorderedEXT = 5367,
    SampleInterlockOrderedEXT = 5368,
    SampleInterlockUnorderedEXT = 5369,
    ShadingRateInterlockOrderedEXT = 5370,
    ShadingRateInterlockUnorderedEXT = 5371,
    SharedLocalMemorySizeINTEL = 5618,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `StorageClass` enumeration.
pub enum StorageClass: Word {
    UniformConstant = 0,
    Input = 1,
    Uniform = 2,
    Output = 3,
    Workgroup = 4,
    CrossWorkgroup = 5,
    Private = 6,
    Function = 7,
    Generic = 8,
    PushConstant = 9,
    AtomicCounter = 10,
    Image = 11,
    StorageBuffer = 12,
    CallableDataKHR = 5328,
    IncomingCallableDataKHR = 5329,
    RayPayloadKHR = 5338,
    HitAttributeKHR = 5339,
    IncomingRayPayloadKHR = 5342,
    ShaderRecordBufferKHR = 5343,
    PhysicalStorageBuffer = 5349,
    TaskPayloadWorkgroupEXT = 5402,

    fn toWord(): Word {
        return _ as Word;
    }

    fn requiresExplicitLayout(): bool {
        return switch (_) {
            .Uniform | .StorageBuffer | .PushConstant | .PhysicalStorageBuffer => true,
            else => false,
        };
    }

    fn isInterfaceClass(version: SpvVersion): bool {
        return switch (_) {
            .Input | .Output => true,
            .UniformConstant | .Uniform | .Workgroup | .Private | .PushConstant | .StorageBuffer | .RayPayloadKHR | .IncomingRayPayloadKHR | .TaskPayloadWorkgroupEXT => version.atLeast(1, 4),
            else => false,
        };
    }
}

/// SPIR-V `Dim` (image dimensionality) enumeration.
pub enum Dim: Word {
    Dim1D = 0,
    Dim2D = 1,
    Dim3D = 2,
    DimCube = 3,
    DimRect = 4,
    DimBuffer = 5,
    DimSubpassData = 6,

    fn toWord(): Word {
        return _ as Word;
    }

    fn coordinateCount(): u32 {
        return switch (_) {
            .Dim1D | .DimBuffer => 1,
            .Dim2D | .DimRect | .DimSubpassData => 2,
            .Dim3D | .DimCube => 3,
        };
    }
}

/// SPIR-V `SamplerAddressingMode` enumeration.
pub enum SamplerAddressingMode: Word {
    None = 0,
    ClampToEdge = 1,
    Clamp = 2,
    Repeat = 3,
    RepeatMirrored = 4,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `SamplerFilterMode` enumeration.
pub enum SamplerFilterMode: Word {
    Nearest = 0,
    Linear = 1,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `ImageFormat` enumeration.
pub enum ImageFormat: Word {
    Unknown = 0,
    Rgba32f = 1,
    Rgba16f = 2,
    R32f = 3,
    Rgba8 = 4,
    Rgba8Snorm = 5,
    Rg32f = 6,
    Rg16f = 7,
    R11fG11fB10f = 8,
    R16f = 9,
    Rgba16 = 10,
    Rgb10A2 = 11,
    Rg16 = 12,
    Rg8 = 13,
    R16 = 14,
    R8 = 15,
    Rgba16Snorm = 16,
    Rg16Snorm = 17,
    Rg8Snorm = 18,
    R16Snorm = 19,
    R8Snorm = 20,
    Rgba32i = 21,
    Rgba16i = 22,
    Rgba8i = 23,
    R32i = 24,
    Rg32i = 25,
    Rg16i = 26,
    Rg8i = 27,
    R16i = 28,
    R8i = 29,
    Rgba32ui = 30,
    Rgba16ui = 31,
    Rgba8ui = 32,
    R32ui = 33,
    Rgb10a2ui = 34,
    Rg32ui = 35,
    Rg16ui = 36,
    Rg8ui = 37,
    R16ui = 38,
    R8ui = 39,
    R64ui = 40,
    R64i = 41,

    fn toWord(): Word {
        return _ as Word;
    }

    fn requiredCapability(): Capability? {
        return switch (_) {
            .Rg32f | .Rg16f | .R11fG11fB10f | .R16f | .Rgba16 | .Rgb10A2 | .Rg16 | .Rg8 | .R16 | .R8 | .Rgba16Snorm | .Rg16Snorm | .Rg8Snorm | .R16Snorm | .R8Snorm | .Rg32i | .Rg16i | .Rg8i | .R16i | .R8i | .Rgb10a2ui | .Rg32ui | .Rg16ui | .Rg8ui | .R16ui | .R8ui => .StorageImageExtendedFormats,
            .R64ui | .R64i => .Int64ImageEXT,
            else => null,
        };
    }
}

/// SPIR-V `ImageOperands` bitmask.
pub struct ImageOperands {
    bits: Word = 0,

    pub const NONE: ImageOperands = ImageOperands{ bits: 0x0000 };
    pub const BIAS: ImageOperands = ImageOperands{ bits: 0x0001 };
    pub const LOD: ImageOperands = ImageOperands{ bits: 0x0002 };
    pub const GRAD: ImageOperands = ImageOperands{ bits: 0x0004 };
    pub const CONST_OFFSET: ImageOperands = ImageOperands{ bits: 0x0008 };
    pub const OFFSET: ImageOperands = ImageOperands{ bits: 0x0010 };
    pub const CONST_OFFSETS: ImageOperands = ImageOperands{ bits: 0x0020 };
    pub const SAMPLE: ImageOperands = ImageOperands{ bits: 0x0040 };
    pub const MIN_LOD: ImageOperands = ImageOperands{ bits: 0x0080 };
    pub const MAKE_TEXEL_AVAILABLE: ImageOperands = ImageOperands{ bits: 0x0100 };
    pub const MAKE_TEXEL_VISIBLE: ImageOperands = ImageOperands{ bits: 0x0200 };
    pub const NON_PRIVATE_TEXEL: ImageOperands = ImageOperands{ bits: 0x0400 };
    pub const VOLATILE_TEXEL: ImageOperands = ImageOperands{ bits: 0x0800 };
    pub const SIGN_EXTEND: ImageOperands = ImageOperands{ bits: 0x1000 };
    pub const ZERO_EXTEND: ImageOperands = ImageOperands{ bits: 0x2000 };
    pub const NONTEMPORAL: ImageOperands = ImageOperands{ bits: 0x4000 };
    pub const OFFSETS: ImageOperands = ImageOperands{ bits: 0x10000 };

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: ImageOperands): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: ImageOperands): ImageOperands {
        return ImageOperands{ bits: _.bits | other.bits };
    }

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `FPRoundingMode` enumeration.
pub enum FPRoundingMode: Word {
    RTE = 0,
    RTZ = 1,
    RTP = 2,
    RTN = 3,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `LinkageType` enumeration.
pub enum LinkageType: Word {
    Export = 0,
    Import = 1,
    LinkOnceODR = 2,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `AccessQualifier` enumeration.
pub enum AccessQualifier: Word {
    ReadOnly = 0,
    WriteOnly = 1,
    ReadWrite = 2,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `Decoration` enumeration.
pub enum Decoration: Word {
    RelaxedPrecision = 0,
    SpecId = 1,
    Block = 2,
    BufferBlock = 3,
    RowMajor = 4,
    ColMajor = 5,
    ArrayStride = 6,
    MatrixStride = 7,
    GLSLShared = 8,
    GLSLPacked = 9,
    CPacked = 10,
    BuiltIn = 11,
    NoPerspective = 13,
    Flat = 14,
    Patch = 15,
    Centroid = 16,
    Sample = 17,
    Invariant = 18,
    Restrict = 19,
    Aliased = 20,
    Volatile = 21,
    Constant = 22,
    Coherent = 23,
    NonWritable = 24,
    NonReadable = 25,
    Uniform = 26,
    UniformId = 27,
    SaturatedConversion = 28,
    Stream = 29,
    Location = 30,
    Component = 31,
    Index = 32,
    Binding = 33,
    DescriptorSet = 34,
    Offset = 35,
    XfbBuffer = 36,
    XfbStride = 37,
    FuncParamAttr = 38,
    FPRoundingMode = 39,
    FPFastMathMode = 40,
    LinkageAttributes = 41,
    NoContraction = 42,
    InputAttachmentIndex = 43,
    Alignment = 44,
    MaxByteOffset = 45,
    AlignmentId = 46,
    MaxByteOffsetId = 47,
    NoSignedWrap = 4469,
    NoUnsignedWrap = 4470,
    ExplicitInterpAMD = 4999,
    NonUniform = 5300,
    PerPrimitiveEXT = 5271,
    PerViewNV = 5272,
    PerTaskNV = 5273,
    PerVertexKHR = 5285,
    HlslCounterBufferGOOGLE = 5634,
    HlslSemanticGOOGLE = 5635,
    UserTypeGOOGLE = 5636,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `BuiltIn` enumeration.
pub enum BuiltIn: Word {
    Position = 0,
    PointSize = 1,
    ClipDistance = 3,
    CullDistance = 4,
    VertexId = 5,
    InstanceId = 6,
    PrimitiveId = 7,
    InvocationId = 8,
    Layer = 9,
    ViewportIndex = 10,
    TessLevelOuter = 11,
    TessLevelInner = 12,
    TessCoord = 13,
    PatchVertices = 14,
    FragCoord = 15,
    PointCoord = 16,
    FrontFacing = 17,
    SampleId = 18,
    SamplePosition = 19,
    SampleMask = 20,
    FragDepth = 22,
    HelperInvocation = 23,
    NumWorkgroups = 24,
    WorkgroupSize = 25,
    WorkgroupId = 26,
    LocalInvocationId = 27,
    GlobalInvocationId = 28,
    LocalInvocationIndex = 29,
    WorkDim = 30,
    GlobalSize = 31,
    EnqueuedWorkgroupSize = 32,
    GlobalOffset = 33,
    GlobalLinearId = 34,
    SubgroupSize = 36,
    SubgroupMaxSize = 37,
    NumSubgroups = 38,
    NumEnqueuedSubgroups = 39,
    SubgroupId = 40,
    SubgroupLocalInvocationId = 41,
    VertexIndex = 42,
    InstanceIndex = 43,
    SubgroupEqMask = 4416,
    SubgroupGeMask = 4417,
    SubgroupGtMask = 4418,
    SubgroupLeMask = 4419,
    SubgroupLtMask = 4420,
    BaseVertex = 4424,
    BaseInstance = 4425,
    DrawIndex = 4426,
    DeviceIndex = 4438,
    ViewIndex = 4440,
    BaryCoordNoPerspAMD = 4992,
    BaryCoordKHR = 5286,
    BaryCoordNoPerspKHR = 5287,
    PrimitivePointIndicesEXT = 5294,
    PrimitiveLineIndicesEXT = 5295,
    PrimitiveTriangleIndicesEXT = 5296,
    CullPrimitiveEXT = 5299,
    LaunchIdKHR = 5319,
    LaunchSizeKHR = 5320,
    WorldRayOriginKHR = 5321,
    WorldRayDirectionKHR = 5322,
    ObjectRayOriginKHR = 5323,
    ObjectRayDirectionKHR = 5324,
    RayTminKHR = 5325,
    RayTmaxKHR = 5326,
    InstanceCustomIndexKHR = 5327,
    ObjectToWorldKHR = 5330,
    WorldToObjectKHR = 5331,
    HitTNV = 5332,
    HitKindKHR = 5333,
    IncomingRayFlagsKHR = 5351,
    RayGeometryIndexKHR = 5352,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `SelectionControl` bitmask.
pub struct SelectionControl {
    bits: Word = 0,

    pub const NONE: SelectionControl = SelectionControl{ bits: 0x0 };
    pub const FLATTEN: SelectionControl = SelectionControl{ bits: 0x1 };
    pub const DONT_FLATTEN: SelectionControl = SelectionControl{ bits: 0x2 };

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `LoopControl` bitmask.
pub struct LoopControl {
    bits: Word = 0,

    pub const NONE: LoopControl = LoopControl{ bits: 0x0 };
    pub const UNROLL: LoopControl = LoopControl{ bits: 0x1 };
    pub const DONT_UNROLL: LoopControl = LoopControl{ bits: 0x2 };
    pub const DEPENDENCY_INFINITE: LoopControl = LoopControl{ bits: 0x4 };
    pub const DEPENDENCY_LENGTH: LoopControl = LoopControl{ bits: 0x8 };
    pub const MIN_ITERATIONS: LoopControl = LoopControl{ bits: 0x10 };
    pub const MAX_ITERATIONS: LoopControl = LoopControl{ bits: 0x20 };
    pub const ITERATION_MULTIPLE: LoopControl = LoopControl{ bits: 0x40 };
    pub const PEEL_COUNT: LoopControl = LoopControl{ bits: 0x80 };
    pub const PARTIAL_COUNT: LoopControl = LoopControl{ bits: 0x100 };

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `FunctionControl` bitmask.
pub struct FunctionControl {
    bits: Word = 0,

    pub const NONE: FunctionControl = FunctionControl{ bits: 0x0 };
    pub const INLINE: FunctionControl = FunctionControl{ bits: 0x1 };
    pub const DONT_INLINE: FunctionControl = FunctionControl{ bits: 0x2 };
    pub const PURE: FunctionControl = FunctionControl{ bits: 0x4 };
    pub const CONST: FunctionControl = FunctionControl{ bits: 0x8 };

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `MemorySemantics` bitmask.
pub struct MemorySemantics {
    bits: Word = 0,

    pub const NONE: MemorySemantics = MemorySemantics{ bits: 0x0000 };
    pub const ACQUIRE: MemorySemantics = MemorySemantics{ bits: 0x0002 };
    pub const RELEASE: MemorySemantics = MemorySemantics{ bits: 0x0004 };
    pub const ACQUIRE_RELEASE: MemorySemantics = MemorySemantics{ bits: 0x0008 };
    pub const SEQUENTIALLY_CONSISTENT: MemorySemantics = MemorySemantics{ bits: 0x0010 };
    pub const UNIFORM_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x0040 };
    pub const SUBGROUP_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x0080 };
    pub const WORKGROUP_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x0100 };
    pub const CROSS_WORKGROUP_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x0200 };
    pub const ATOMIC_COUNTER_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x0400 };
    pub const IMAGE_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x0800 };
    pub const OUTPUT_MEMORY: MemorySemantics = MemorySemantics{ bits: 0x1000 };
    pub const MAKE_AVAILABLE: MemorySemantics = MemorySemantics{ bits: 0x2000 };
    pub const MAKE_VISIBLE: MemorySemantics = MemorySemantics{ bits: 0x4000 };
    pub const VOLATILE: MemorySemantics = MemorySemantics{ bits: 0x8000 };

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: MemorySemantics): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: MemorySemantics): MemorySemantics {
        return MemorySemantics{ bits: _.bits | other.bits };
    }

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `MemoryAccess` bitmask.
pub struct MemoryAccess {
    bits: Word = 0,

    pub const NONE: MemoryAccess = MemoryAccess{ bits: 0x00 };
    pub const VOLATILE: MemoryAccess = MemoryAccess{ bits: 0x01 };
    pub const ALIGNED: MemoryAccess = MemoryAccess{ bits: 0x02 };
    pub const NONTEMPORAL: MemoryAccess = MemoryAccess{ bits: 0x04 };
    pub const MAKE_POINTER_AVAILABLE: MemoryAccess = MemoryAccess{ bits: 0x08 };
    pub const MAKE_POINTER_VISIBLE: MemoryAccess = MemoryAccess{ bits: 0x10 };
    pub const NON_PRIVATE_POINTER: MemoryAccess = MemoryAccess{ bits: 0x20 };

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn unionWith(other: MemoryAccess): MemoryAccess {
        return MemoryAccess{ bits: _.bits | other.bits };
    }

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `Scope` enumeration.
pub enum Scope: Word {
    CrossDevice = 0,
    Device = 1,
    Workgroup = 2,
    Subgroup = 3,
    Invocation = 4,
    QueueFamily = 5,
    ShaderCallKHR = 6,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `GroupOperation` enumeration.
pub enum GroupOperation: Word {
    Reduce = 0,
    InclusiveScan = 1,
    ExclusiveScan = 2,
    ClusteredReduce = 3,
    PartitionedReduceNV = 6,
    PartitionedInclusiveScanNV = 7,
    PartitionedExclusiveScanNV = 8,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `RayQueryIntersection` operand values (committed vs candidate).
pub enum RayQueryIntersectionType: Word {
    Candidate = 0,
    Committed = 1,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `RayQueryCommittedIntersectionType` enumeration.
pub enum RayQueryCommittedIntersectionType: Word {
    None = 0,
    Triangle = 1,
    Generated = 2,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `RayQueryCandidateIntersectionType` enumeration.
pub enum RayQueryCandidateIntersectionType: Word {
    Triangle = 0,
    Aabb = 1,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `CooperativeMatrixLayout` enumeration.
pub enum CooperativeMatrixLayout: Word {
    RowMajorKHR = 0,
    ColumnMajorKHR = 1,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `CooperativeMatrixUse` enumeration.
pub enum CooperativeMatrixUse: Word {
    MatrixAKHR = 0,
    MatrixBKHR = 1,
    MatrixAccumulatorKHR = 2,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// SPIR-V `CooperativeMatrixOperands` bitmask.
pub struct CooperativeMatrixOperands {
    bits: Word = 0,

    pub const NONE: CooperativeMatrixOperands = CooperativeMatrixOperands{ bits: 0x0 };
    pub const MATRIX_A_SIGNED_COMPONENTS: CooperativeMatrixOperands = CooperativeMatrixOperands{ bits: 0x1 };
    pub const MATRIX_B_SIGNED_COMPONENTS: CooperativeMatrixOperands = CooperativeMatrixOperands{ bits: 0x2 };
    pub const MATRIX_C_SIGNED_COMPONENTS: CooperativeMatrixOperands = CooperativeMatrixOperands{ bits: 0x4 };
    pub const MATRIX_RESULT_SIGNED_COMPONENTS: CooperativeMatrixOperands = CooperativeMatrixOperands{ bits: 0x8 };
    pub const SATURATING_ACCUMULATION: CooperativeMatrixOperands = CooperativeMatrixOperands{ bits: 0x10 };

    fn unionWith(other: CooperativeMatrixOperands): CooperativeMatrixOperands {
        return CooperativeMatrixOperands{ bits: _.bits | other.bits };
    }

    fn toWord(): Word {
        return _.bits;
    }
}

/// SPIR-V `Capability` enumeration.
pub enum Capability: Word {
    Matrix = 0,
    Shader = 1,
    Geometry = 2,
    Tessellation = 3,
    Addresses = 4,
    Linkage = 5,
    Kernel = 6,
    Vector16 = 7,
    Float16Buffer = 8,
    Float16 = 9,
    Float64 = 10,
    Int64 = 11,
    Int64Atomics = 12,
    ImageBasic = 13,
    ImageReadWrite = 14,
    ImageMipmap = 15,
    Pipes = 17,
    Groups = 18,
    DeviceEnqueue = 19,
    LiteralSampler = 20,
    AtomicStorage = 21,
    Int16 = 22,
    TessellationPointSize = 23,
    GeometryPointSize = 24,
    ImageGatherExtended = 25,
    StorageImageMultisample = 27,
    UniformBufferArrayDynamicIndexing = 28,
    SampledImageArrayDynamicIndexing = 29,
    StorageBufferArrayDynamicIndexing = 30,
    StorageImageArrayDynamicIndexing = 31,
    ClipDistance = 32,
    CullDistance = 33,
    ImageCubeArray = 34,
    SampleRateShading = 35,
    ImageRect = 36,
    SampledRect = 37,
    GenericPointer = 38,
    Int8 = 39,
    InputAttachment = 40,
    SparseResidency = 41,
    MinLod = 42,
    Sampled1D = 43,
    Image1D = 44,
    SampledCubeArray = 45,
    SampledBuffer = 46,
    ImageBuffer = 47,
    ImageMSArray = 48,
    StorageImageExtendedFormats = 49,
    ImageQuery = 50,
    DerivativeControl = 51,
    InterpolationFunction = 52,
    TransformFeedback = 53,
    GeometryStreams = 54,
    StorageImageReadWithoutFormat = 55,
    StorageImageWriteWithoutFormat = 56,
    MultiViewport = 57,
    SubgroupDispatch = 58,
    NamedBarrier = 59,
    PipeStorage = 60,
    GroupNonUniform = 61,
    GroupNonUniformVote = 62,
    GroupNonUniformArithmetic = 63,
    GroupNonUniformBallot = 64,
    GroupNonUniformShuffle = 65,
    GroupNonUniformShuffleRelative = 66,
    GroupNonUniformClustered = 67,
    GroupNonUniformQuad = 68,
    ShaderLayer = 69,
    ShaderViewportIndex = 70,
    UniformDecoration = 71,
    FragmentShadingRateKHR = 4422,
    SubgroupBallotKHR = 4423,
    DrawParameters = 4427,
    WorkgroupMemoryExplicitLayoutKHR = 4428,
    WorkgroupMemoryExplicitLayout8BitAccessKHR = 4429,
    WorkgroupMemoryExplicitLayout16BitAccessKHR = 4430,
    SubgroupVoteKHR = 4431,
    StorageBuffer16BitAccess = 4433,
    UniformAndStorageBuffer16BitAccess = 4434,
    StoragePushConstant16 = 4435,
    StorageInputOutput16 = 4436,
    DeviceGroup = 4437,
    MultiView = 4439,
    VariablePointersStorageBuffer = 4441,
    VariablePointers = 4442,
    AtomicStorageOps = 4445,
    SampleMaskPostDepthCoverage = 4447,
    StorageBuffer8BitAccess = 4448,
    UniformAndStorageBuffer8BitAccess = 4449,
    StoragePushConstant8 = 4450,
    DenormPreserve = 4464,
    DenormFlushToZero = 4465,
    SignedZeroInfNanPreserve = 4466,
    RoundingModeRTE = 4467,
    RoundingModeRTZ = 4468,
    RayQueryProvisionalKHR = 4471,
    RayQueryKHR = 4472,
    RayTraversalPrimitiveCullingKHR = 4478,
    RayTracingKHR = 4479,
    Float16ImageAMD = 5008,
    ImageGatherBiasLodAMD = 5009,
    FragmentMaskAMD = 5010,
    StencilExportEXT = 5013,
    ImageReadWriteLodAMD = 5015,
    Int64ImageEXT = 5016,
    ShaderClockKHR = 5055,
    FragmentBarycentricKHR = 5284,
    MeshShadingEXT = 5283,
    ShaderNonUniform = 5301,
    RuntimeDescriptorArray = 5302,
    InputAttachmentArrayDynamicIndexing = 5303,
    UniformTexelBufferArrayDynamicIndexing = 5304,
    StorageTexelBufferArrayDynamicIndexing = 5305,
    UniformBufferArrayNonUniformIndexing = 5306,
    SampledImageArrayNonUniformIndexing = 5307,
    StorageBufferArrayNonUniformIndexing = 5308,
    StorageImageArrayNonUniformIndexing = 5309,
    InputAttachmentArrayNonUniformIndexing = 5310,
    UniformTexelBufferArrayNonUniformIndexing = 5311,
    StorageTexelBufferArrayNonUniformIndexing = 5312,
    RayTracingPositionFetchKHR = 5336,
    RayQueryPositionFetchKHR = 5335,
    VulkanMemoryModel = 5345,
    VulkanMemoryModelDeviceScope = 5346,
    PhysicalStorageBufferAddresses = 5347,
    DemoteToHelperInvocation = 5379,
    ShaderInvocationReorderNV = 5383,
    DotProductInputAll = 6016,
    DotProductInput4x8Bit = 6017,
    DotProductInput4x8BitPacked = 6018,
    DotProduct = 6019,
    CooperativeMatrixKHR = 6022,
    AtomicFloat32AddEXT = 6033,
    AtomicFloat64AddEXT = 6034,
    AtomicFloat16AddEXT = 6095,
    AtomicFloat16MinMaxEXT = 5616,
    AtomicFloat32MinMaxEXT = 5617,
    AtomicFloat64MinMaxEXT = 5618,

    fn toWord(): Word {
        return _ as Word;
    }

    fn eql(other: Capability): bool {
        return (_ as Word) == (other as Word);
    }
}

/// SPIR-V `Op` opcode enumeration.
pub enum Op: Word {
    Nop = 0,
    Undef = 1,
    SourceContinued = 2,
    Source = 3,
    SourceExtension = 4,
    Name = 5,
    MemberName = 6,
    String = 7,
    Line = 8,
    Extension = 10,
    ExtInstImport = 11,
    ExtInst = 12,
    MemoryModel = 14,
    EntryPoint = 15,
    ExecutionMode = 16,
    Capability = 17,
    TypeVoid = 19,
    TypeBool = 20,
    TypeInt = 21,
    TypeFloat = 22,
    TypeVector = 23,
    TypeMatrix = 24,
    TypeImage = 25,
    TypeSampler = 26,
    TypeSampledImage = 27,
    TypeArray = 28,
    TypeRuntimeArray = 29,
    TypeStruct = 30,
    TypeOpaque = 31,
    TypePointer = 32,
    TypeFunction = 33,
    TypeEvent = 34,
    TypeDeviceEvent = 35,
    TypeReserveId = 36,
    TypeQueue = 37,
    TypePipe = 38,
    TypeForwardPointer = 39,
    ConstantTrue = 41,
    ConstantFalse = 42,
    Constant = 43,
    ConstantComposite = 44,
    ConstantSampler = 45,
    ConstantNull = 46,
    SpecConstantTrue = 48,
    SpecConstantFalse = 49,
    SpecConstant = 50,
    SpecConstantComposite = 51,
    SpecConstantOp = 52,
    Function = 54,
    FunctionParameter = 55,
    FunctionEnd = 56,
    FunctionCall = 57,
    Variable = 59,
    ImageTexelPointer = 60,
    Load = 61,
    Store = 62,
    CopyMemory = 63,
    CopyMemorySized = 64,
    AccessChain = 65,
    InBoundsAccessChain = 66,
    PtrAccessChain = 67,
    ArrayLength = 68,
    GenericPtrMemSemantics = 69,
    InBoundsPtrAccessChain = 70,
    Decorate = 71,
    MemberDecorate = 72,
    DecorationGroup = 73,
    GroupDecorate = 74,
    GroupMemberDecorate = 75,
    VectorExtractDynamic = 77,
    VectorInsertDynamic = 78,
    VectorShuffle = 79,
    CompositeConstruct = 80,
    CompositeExtract = 81,
    CompositeInsert = 82,
    CopyObject = 83,
    Transpose = 84,
    SampledImage = 86,
    ImageSampleImplicitLod = 87,
    ImageSampleExplicitLod = 88,
    ImageSampleDrefImplicitLod = 89,
    ImageSampleDrefExplicitLod = 90,
    ImageSampleProjImplicitLod = 91,
    ImageSampleProjExplicitLod = 92,
    ImageSampleProjDrefImplicitLod = 93,
    ImageSampleProjDrefExplicitLod = 94,
    ImageFetch = 95,
    ImageGather = 96,
    ImageDrefGather = 97,
    ImageRead = 98,
    ImageWrite = 99,
    Image = 100,
    ImageQueryFormat = 101,
    ImageQueryOrder = 102,
    ImageQuerySizeLod = 103,
    ImageQuerySize = 104,
    ImageQueryLod = 105,
    ImageQueryLevels = 106,
    ImageQuerySamples = 107,
    ConvertFToU = 109,
    ConvertFToS = 110,
    ConvertSToF = 111,
    ConvertUToF = 112,
    UConvert = 113,
    SConvert = 114,
    FConvert = 115,
    QuantizeToF16 = 116,
    ConvertPtrToU = 117,
    SatConvertSToU = 118,
    SatConvertUToS = 119,
    ConvertUToPtr = 120,
    PtrCastToGeneric = 121,
    GenericCastToPtr = 122,
    GenericCastToPtrExplicit = 123,
    Bitcast = 124,
    SNegate = 126,
    FNegate = 127,
    IAdd = 128,
    FAdd = 129,
    ISub = 130,
    FSub = 131,
    IMul = 132,
    FMul = 133,
    UDiv = 134,
    SDiv = 135,
    FDiv = 136,
    UMod = 137,
    SRem = 138,
    SMod = 139,
    FRem = 140,
    FMod = 141,
    VectorTimesScalar = 142,
    MatrixTimesScalar = 143,
    VectorTimesMatrix = 144,
    MatrixTimesVector = 145,
    MatrixTimesMatrix = 146,
    OuterProduct = 147,
    Dot = 148,
    IAddCarry = 149,
    ISubBorrow = 150,
    UMulExtended = 151,
    SMulExtended = 152,
    Any = 154,
    All = 155,
    IsNan = 156,
    IsInf = 157,
    IsFinite = 158,
    IsNormal = 159,
    SignBitSet = 160,
    LessOrGreater = 161,
    Ordered = 162,
    Unordered = 163,
    LogicalEqual = 164,
    LogicalNotEqual = 165,
    LogicalOr = 166,
    LogicalAnd = 167,
    LogicalNot = 168,
    Select = 169,
    IEqual = 170,
    INotEqual = 171,
    UGreaterThan = 172,
    SGreaterThan = 173,
    UGreaterThanEqual = 174,
    SGreaterThanEqual = 175,
    ULessThan = 176,
    SLessThan = 177,
    ULessThanEqual = 178,
    SLessThanEqual = 179,
    FOrdEqual = 180,
    FUnordEqual = 181,
    FOrdNotEqual = 182,
    FUnordNotEqual = 183,
    FOrdLessThan = 184,
    FUnordLessThan = 185,
    FOrdGreaterThan = 186,
    FUnordGreaterThan = 187,
    FOrdLessThanEqual = 188,
    FUnordLessThanEqual = 189,
    FOrdGreaterThanEqual = 190,
    FUnordGreaterThanEqual = 191,
    ShiftRightLogical = 194,
    ShiftRightArithmetic = 195,
    ShiftLeftLogical = 196,
    BitwiseOr = 197,
    BitwiseXor = 198,
    BitwiseAnd = 199,
    Not = 200,
    BitFieldInsert = 201,
    BitFieldSExtract = 202,
    BitFieldUExtract = 203,
    BitReverse = 204,
    BitCount = 205,
    DPdx = 207,
    DPdy = 208,
    Fwidth = 209,
    DPdxFine = 210,
    DPdyFine = 211,
    FwidthFine = 212,
    DPdxCoarse = 213,
    DPdyCoarse = 214,
    FwidthCoarse = 215,
    EmitVertex = 218,
    EndPrimitive = 219,
    ControlBarrier = 224,
    MemoryBarrier = 225,
    AtomicLoad = 227,
    AtomicStore = 228,
    AtomicExchange = 229,
    AtomicCompareExchange = 230,
    AtomicCompareExchangeWeak = 231,
    AtomicIIncrement = 232,
    AtomicIDecrement = 233,
    AtomicIAdd = 234,
    AtomicISub = 235,
    AtomicSMin = 236,
    AtomicUMin = 237,
    AtomicSMax = 238,
    AtomicUMax = 239,
    AtomicAnd = 240,
    AtomicOr = 241,
    AtomicXor = 242,
    Phi = 245,
    LoopMerge = 246,
    SelectionMerge = 247,
    Label = 248,
    Branch = 249,
    BranchConditional = 250,
    Switch = 251,
    Kill = 252,
    Return = 253,
    ReturnValue = 254,
    Unreachable = 255,
    LifetimeStart = 256,
    LifetimeStop = 257,
    NoLine = 317,
    ModuleProcessed = 330,
    ExecutionModeId = 331,
    DecorateId = 332,
    GroupNonUniformElect = 333,
    GroupNonUniformAll = 334,
    GroupNonUniformAny = 335,
    GroupNonUniformAllEqual = 336,
    GroupNonUniformBroadcast = 337,
    GroupNonUniformBroadcastFirst = 338,
    GroupNonUniformBallot = 339,
    GroupNonUniformInverseBallot = 340,
    GroupNonUniformBallotBitExtract = 341,
    GroupNonUniformBallotBitCount = 342,
    GroupNonUniformBallotFindLSB = 343,
    GroupNonUniformBallotFindMSB = 344,
    GroupNonUniformShuffle = 345,
    GroupNonUniformShuffleXor = 346,
    GroupNonUniformShuffleUp = 347,
    GroupNonUniformShuffleDown = 348,
    GroupNonUniformIAdd = 349,
    GroupNonUniformFAdd = 350,
    GroupNonUniformIMul = 351,
    GroupNonUniformFMul = 352,
    GroupNonUniformSMin = 353,
    GroupNonUniformUMin = 354,
    GroupNonUniformFMin = 355,
    GroupNonUniformSMax = 356,
    GroupNonUniformUMax = 357,
    GroupNonUniformFMax = 358,
    GroupNonUniformBitwiseAnd = 359,
    GroupNonUniformBitwiseOr = 360,
    GroupNonUniformBitwiseXor = 361,
    GroupNonUniformLogicalAnd = 362,
    GroupNonUniformLogicalOr = 363,
    GroupNonUniformLogicalXor = 364,
    GroupNonUniformQuadBroadcast = 365,
    GroupNonUniformQuadSwap = 366,
    CopyLogical = 400,
    SDot = 4450,
    UDot = 4451,
    SUDot = 4452,
    SDotAccSat = 4453,
    UDotAccSat = 4454,
    SUDotAccSat = 4455,
    TypeCooperativeMatrixKHR = 4456,
    CooperativeMatrixLoadKHR = 4457,
    CooperativeMatrixStoreKHR = 4458,
    CooperativeMatrixMulAddKHR = 4459,
    CooperativeMatrixLengthKHR = 4460,
    TypeRayQueryKHR = 4472,
    RayQueryInitializeKHR = 4473,
    RayQueryTerminateKHR = 4474,
    RayQueryGenerateIntersectionKHR = 4475,
    RayQueryConfirmIntersectionKHR = 4476,
    RayQueryProceedKHR = 4477,
    RayQueryGetIntersectionTypeKHR = 4479,
    TerminateInvocation = 4416,
    IgnoreIntersectionKHR = 4448,
    TerminateRayKHR = 4449,
    TraceRayKHR = 4445,
    ExecuteCallableKHR = 4446,
    ConvertUToAccelerationStructureKHR = 4447,
    TypeAccelerationStructureKHR = 5341,
    ReportIntersectionKHR = 5334,
    DemoteToHelperInvocation = 5380,
    IsHelperInvocationEXT = 5381,
    EmitMeshTasksEXT = 5294,
    SetMeshOutputsEXT = 5295,
    RayQueryGetRayTMinKHR = 6016,
    RayQueryGetRayFlagsKHR = 6017,
    RayQueryGetIntersectionTKHR = 6018,
    RayQueryGetIntersectionInstanceCustomIndexKHR = 6019,
    RayQueryGetIntersectionInstanceIdKHR = 6020,
    RayQueryGetIntersectionInstanceShaderBindingTableRecordOffsetKHR = 6021,
    RayQueryGetIntersectionGeometryIndexKHR = 6022,
    RayQueryGetIntersectionPrimitiveIndexKHR = 6023,
    RayQueryGetIntersectionBarycentricsKHR = 6024,
    RayQueryGetIntersectionFrontFaceKHR = 6025,
    RayQueryGetIntersectionCandidateAABBOpaqueKHR = 6026,
    RayQueryGetIntersectionObjectRayDirectionKHR = 6027,
    RayQueryGetIntersectionObjectRayOriginKHR = 6028,
    RayQueryGetWorldRayDirectionKHR = 6029,
    RayQueryGetWorldRayOriginKHR = 6030,
    RayQueryGetIntersectionObjectToWorldKHR = 6031,
    RayQueryGetIntersectionWorldToObjectKHR = 6032,
    RayQueryGetIntersectionTriangleVertexPositionsKHR = 5340,
    AtomicFAddEXT = 6035,
    AtomicFMinEXT = 5614,
    AtomicFMaxEXT = 5615,
    DecorateString = 5632,
    MemberDecorateString = 5633,
    TypeHitObjectNV = 5274,
    HitObjectTraceRayNV = 5259,
    HitObjectTraceRayMotionNV = 5260,
    HitObjectRecordHitNV = 5261,
    HitObjectRecordHitMotionNV = 5262,
    HitObjectRecordHitWithIndexNV = 5263,
    HitObjectRecordHitWithIndexMotionNV = 5264,
    HitObjectRecordMissNV = 5265,
    HitObjectRecordMissMotionNV = 5266,
    HitObjectRecordEmptyNV = 5267,
    HitObjectExecuteShaderNV = 5268,
    HitObjectGetCurrentTimeNV = 5269,
    HitObjectGetAttributesNV = 5270,
    HitObjectGetHitKindNV = 5271,
    HitObjectGetPrimitiveIndexNV = 5272,
    HitObjectGetGeometryIndexNV = 5273,
    HitObjectGetInstanceIdNV = 5275,
    HitObjectGetInstanceCustomIndexNV = 5276,
    HitObjectGetWorldRayOriginNV = 5277,
    HitObjectGetWorldRayDirectionNV = 5278,
    HitObjectGetObjectRayOriginNV = 5279,
    HitObjectGetObjectRayDirectionNV = 5280,
    HitObjectGetRayTMinNV = 5281,
    HitObjectGetRayTMaxNV = 5282,
    HitObjectGetObjectToWorldNV = 5283,
    HitObjectGetWorldToObjectNV = 5284,
    HitObjectGetShaderBindingTableRecordIndexNV = 5285,
    HitObjectIsEmptyNV = 5286,
    HitObjectIsMissNV = 5287,
    HitObjectIsHitNV = 5288,
    ReorderThreadWithHitObjectNV = 5289,
    ReorderThreadWithHintNV = 5290,

    fn toWord(): Word {
        return _ as Word;
    }

    /// Returns true if this opcode terminates a basic block.
    fn isBlockTerminator(): bool {
        return switch (_) {
            .Branch | .BranchConditional | .Switch | .Kill | .Return | .ReturnValue | .Unreachable | .TerminateInvocation | .IgnoreIntersectionKHR | .TerminateRayKHR | .EmitMeshTasksEXT => true,
            else => false,
        };
    }

    /// Returns true if this opcode is a merge instruction.
    fn isMerge(): bool {
        return switch (_) {
            .LoopMerge | .SelectionMerge => true,
            else => false,
        };
    }
}

/// GLSL.std.450 extended instruction set opcodes.
pub enum GLSLstd450: Word {
    Round = 1,
    RoundEven = 2,
    Trunc = 3,
    FAbs = 4,
    SAbs = 5,
    FSign = 6,
    SSign = 7,
    Floor = 8,
    Ceil = 9,
    Fract = 10,
    Radians = 11,
    Degrees = 12,
    Sin = 13,
    Cos = 14,
    Tan = 15,
    Asin = 16,
    Acos = 17,
    Atan = 18,
    Sinh = 19,
    Cosh = 20,
    Tanh = 21,
    Asinh = 22,
    Acosh = 23,
    Atanh = 24,
    Atan2 = 25,
    Pow = 26,
    Exp = 27,
    Log = 28,
    Exp2 = 29,
    Log2 = 30,
    Sqrt = 31,
    InverseSqrt = 32,
    Determinant = 33,
    MatrixInverse = 34,
    Modf = 35,
    ModfStruct = 36,
    FMin = 37,
    UMin = 38,
    SMin = 39,
    FMax = 40,
    UMax = 41,
    SMax = 42,
    FClamp = 43,
    UClamp = 44,
    SClamp = 45,
    FMix = 46,
    Step = 48,
    SmoothStep = 49,
    Fma = 50,
    Frexp = 51,
    FrexpStruct = 52,
    Ldexp = 53,
    PackSnorm4x8 = 54,
    PackUnorm4x8 = 55,
    PackSnorm2x16 = 56,
    PackUnorm2x16 = 57,
    PackHalf2x16 = 58,
    PackDouble2x32 = 59,
    UnpackSnorm2x16 = 60,
    UnpackUnorm2x16 = 61,
    UnpackHalf2x16 = 62,
    UnpackSnorm4x8 = 63,
    UnpackUnorm4x8 = 64,
    UnpackDouble2x32 = 65,
    Length = 66,
    Distance = 67,
    Cross = 68,
    Normalize = 69,
    FaceForward = 70,
    Reflect = 71,
    Refract = 72,
    FindILsb = 73,
    FindSMsb = 74,
    FindUMsb = 75,
    InterpolateAtCentroid = 76,
    InterpolateAtSample = 77,
    InterpolateAtOffset = 78,
    NMin = 79,
    NMax = 80,
    NClamp = 81,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// NonSemantic.DebugPrintf extended instruction opcodes.
pub enum DebugPrintfOp: Word {
    DebugPrintf = 1,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// Packed vector format operand for integer dot product instructions (`OpSDot`, `OpUDot`, `OpSUDot`).
pub enum PackedVectorFormat: Word {
    PackedVectorFormat4x8Bit = 0,

    fn toWord(): Word {
        return _ as Word;
    }
}

/// Quad swap direction operand for `OpGroupNonUniformQuadSwap`.
pub enum QuadSwapDirection: Word {
    Horizontal = 0,
    Vertical = 1,
    Diagonal = 2,

    fn toWord(): Word {
        return _ as Word;
    }
}
