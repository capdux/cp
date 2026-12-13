// Type definitions for CP

export fn encodeVersion(major: u8, minor: u8): u32;
export fn decodeMajorVersion(version_word: u32): u8;
export fn decodeMinorVersion(version_word: u32): u8;
export fn encodeInstructionWord(word_count: u16, opcode: u16): Word;
export fn decodeWordCount(instruction_word: Word): u16;
export fn decodeOpcode(instruction_word: Word): u16;
export class SpirvHeader {
    magic: Word,
    version: Word,
    generator: Word,
    bound: Word,
    schema: Word,
    fn init(generator: Word, bound: Word): SpirvHeader;
    fn isValid(): bool;
    fn majorVersion(): u8;
    fn minorVersion(): u8;
}

export class ImageOperands {
    bits: u32,
    fn empty(): ImageOperands;
    fn fromBits(bits: u32): ImageOperands;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: ImageOperands): bool;
    fn unionWith(other: ImageOperands): ImageOperands;
    fn intersect(other: ImageOperands): ImageOperands;
    fn difference(other: ImageOperands): ImageOperands;
}

export class FPFastMathMode {
    bits: u32,
    fn empty(): FPFastMathMode;
    fn fromBits(bits: u32): FPFastMathMode;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: FPFastMathMode): bool;
    fn unionWith(other: FPFastMathMode): FPFastMathMode;
    fn intersect(other: FPFastMathMode): FPFastMathMode;
    fn difference(other: FPFastMathMode): FPFastMathMode;
}

export class SelectionControl {
    bits: u32,
    fn empty(): SelectionControl;
    fn fromBits(bits: u32): SelectionControl;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: SelectionControl): bool;
    fn unionWith(other: SelectionControl): SelectionControl;
    fn intersect(other: SelectionControl): SelectionControl;
    fn difference(other: SelectionControl): SelectionControl;
}

export class LoopControl {
    bits: u32,
    fn empty(): LoopControl;
    fn fromBits(bits: u32): LoopControl;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: LoopControl): bool;
    fn unionWith(other: LoopControl): LoopControl;
    fn intersect(other: LoopControl): LoopControl;
    fn difference(other: LoopControl): LoopControl;
}

export class FunctionControl {
    bits: u32,
    fn empty(): FunctionControl;
    fn fromBits(bits: u32): FunctionControl;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: FunctionControl): bool;
    fn unionWith(other: FunctionControl): FunctionControl;
    fn intersect(other: FunctionControl): FunctionControl;
    fn difference(other: FunctionControl): FunctionControl;
}

export class MemorySemantics {
    bits: u32,
    fn empty(): MemorySemantics;
    fn fromBits(bits: u32): MemorySemantics;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: MemorySemantics): bool;
    fn unionWith(other: MemorySemantics): MemorySemantics;
    fn intersect(other: MemorySemantics): MemorySemantics;
    fn difference(other: MemorySemantics): MemorySemantics;
}

export class MemoryAccess {
    bits: u32,
    fn empty(): MemoryAccess;
    fn fromBits(bits: u32): MemoryAccess;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: MemoryAccess): bool;
    fn unionWith(other: MemoryAccess): MemoryAccess;
    fn intersect(other: MemoryAccess): MemoryAccess;
    fn difference(other: MemoryAccess): MemoryAccess;
}

export class KernelProfilingInfo {
    bits: u32,
    fn empty(): KernelProfilingInfo;
    fn fromBits(bits: u32): KernelProfilingInfo;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: KernelProfilingInfo): bool;
    fn unionWith(other: KernelProfilingInfo): KernelProfilingInfo;
    fn intersect(other: KernelProfilingInfo): KernelProfilingInfo;
    fn difference(other: KernelProfilingInfo): KernelProfilingInfo;
}

export class RayFlags {
    bits: u32,
    fn empty(): RayFlags;
    fn fromBits(bits: u32): RayFlags;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: RayFlags): bool;
    fn unionWith(other: RayFlags): RayFlags;
    fn intersect(other: RayFlags): RayFlags;
    fn difference(other: RayFlags): RayFlags;
}

export class FragmentShadingRate {
    bits: u32,
    fn empty(): FragmentShadingRate;
    fn fromBits(bits: u32): FragmentShadingRate;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: FragmentShadingRate): bool;
    fn unionWith(other: FragmentShadingRate): FragmentShadingRate;
    fn intersect(other: FragmentShadingRate): FragmentShadingRate;
    fn difference(other: FragmentShadingRate): FragmentShadingRate;
}

export class RawAccessChainOperands {
    bits: u32,
    fn empty(): RawAccessChainOperands;
    fn fromBits(bits: u32): RawAccessChainOperands;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: RawAccessChainOperands): bool;
    fn unionWith(other: RawAccessChainOperands): RawAccessChainOperands;
    fn intersect(other: RawAccessChainOperands): RawAccessChainOperands;
    fn difference(other: RawAccessChainOperands): RawAccessChainOperands;
}

export class CooperativeMatrixOperands {
    bits: u32,
    fn empty(): CooperativeMatrixOperands;
    fn fromBits(bits: u32): CooperativeMatrixOperands;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: CooperativeMatrixOperands): bool;
    fn unionWith(other: CooperativeMatrixOperands): CooperativeMatrixOperands;
    fn intersect(other: CooperativeMatrixOperands): CooperativeMatrixOperands;
    fn difference(other: CooperativeMatrixOperands): CooperativeMatrixOperands;
}

export class CooperativeMatrixReduce {
    bits: u32,
    fn empty(): CooperativeMatrixReduce;
    fn fromBits(bits: u32): CooperativeMatrixReduce;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: CooperativeMatrixReduce): bool;
    fn unionWith(other: CooperativeMatrixReduce): CooperativeMatrixReduce;
    fn intersect(other: CooperativeMatrixReduce): CooperativeMatrixReduce;
    fn difference(other: CooperativeMatrixReduce): CooperativeMatrixReduce;
}

export class TensorAddressingOperands {
    bits: u32,
    fn empty(): TensorAddressingOperands;
    fn fromBits(bits: u32): TensorAddressingOperands;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: TensorAddressingOperands): bool;
    fn unionWith(other: TensorAddressingOperands): TensorAddressingOperands;
    fn intersect(other: TensorAddressingOperands): TensorAddressingOperands;
    fn difference(other: TensorAddressingOperands): TensorAddressingOperands;
}

export class MatrixMultiplyAccumulateOperands {
    bits: u32,
    fn empty(): MatrixMultiplyAccumulateOperands;
    fn fromBits(bits: u32): MatrixMultiplyAccumulateOperands;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: MatrixMultiplyAccumulateOperands): bool;
    fn unionWith(other: MatrixMultiplyAccumulateOperands): MatrixMultiplyAccumulateOperands;
    fn intersect(other: MatrixMultiplyAccumulateOperands): MatrixMultiplyAccumulateOperands;
    fn difference(other: MatrixMultiplyAccumulateOperands): MatrixMultiplyAccumulateOperands;
}

export class TensorOperands {
    bits: u32,
    fn empty(): TensorOperands;
    fn fromBits(bits: u32): TensorOperands;
    fn raw(): u32;
    fn isEmpty(): bool;
    fn contains(other: TensorOperands): bool;
    fn unionWith(other: TensorOperands): TensorOperands;
    fn intersect(other: TensorOperands): TensorOperands;
    fn difference(other: TensorOperands): TensorOperands;
}

export enum SourceLanguage {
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
    Zig = 12,
    Rust = 13
}

export fn sourceLanguageToU32(v: SourceLanguage): u32;
export fn sourceLanguageFromU32(n: u32): SourceLanguage?;
export fn sourceLanguageName(v: SourceLanguage): &[]u8;
export fn sourceLanguageFromStr(s: &[]u8): SourceLanguage?;
export enum ExecutionModel {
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
    MeshEXT = 5365
}

export fn executionModelToU32(v: ExecutionModel): u32;
export fn executionModelFromU32(n: u32): ExecutionModel?;
export fn executionModelName(v: ExecutionModel): &[]u8;
export fn executionModelFromStr(s: &[]u8): ExecutionModel?;
export class ExecutionModelAlias {
}

export enum AddressingModel {
    Logical = 0,
    Physical32 = 1,
    Physical64 = 2,
    PhysicalStorageBuffer64 = 5348
}

export fn addressingModelToU32(v: AddressingModel): u32;
export fn addressingModelFromU32(n: u32): AddressingModel?;
export fn addressingModelName(v: AddressingModel): &[]u8;
export fn addressingModelFromStr(s: &[]u8): AddressingModel?;
export class AddressingModelAlias {
}

export enum MemoryModel {
    Simple = 0,
    GLSL450 = 1,
    OpenCL = 2,
    Vulkan = 3
}

export fn memoryModelToU32(v: MemoryModel): u32;
export fn memoryModelFromU32(n: u32): MemoryModel?;
export fn memoryModelName(v: MemoryModel): &[]u8;
export fn memoryModelFromStr(s: &[]u8): MemoryModel?;
export class MemoryModelAlias {
}

export enum ExecutionMode {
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
    NonCoherentTileAttachmentReadQCOM = 4489,
    TileShadingRateQCOM = 4490,
    EarlyAndLateFragmentTestsAMD = 5017,
    StencilRefReplacingEXT = 5027,
    CoalescingAMDX = 5069,
    IsApiEntryAMDX = 5070,
    MaxNodeRecursionAMDX = 5071,
    StaticNumWorkgroupsAMDX = 5072,
    ShaderIndexAMDX = 5073,
    MaxNumWorkgroupsAMDX = 5077,
    StencilRefUnchangedFrontAMD = 5079,
    StencilRefGreaterFrontAMD = 5080,
    StencilRefLessFrontAMD = 5081,
    StencilRefUnchangedBackAMD = 5082,
    StencilRefGreaterBackAMD = 5083,
    StencilRefLessBackAMD = 5084,
    QuadDerivativesKHR = 5088,
    RequireFullQuadsKHR = 5089,
    SharesInputWithAMDX = 5102,
    OutputLinesEXT = 5269,
    OutputPrimitivesEXT = 5270,
    DerivativeGroupQuadsKHR = 5289,
    DerivativeGroupLinearKHR = 5290,
    OutputTrianglesEXT = 5298,
    PixelInterlockOrderedEXT = 5366,
    PixelInterlockUnorderedEXT = 5367,
    SampleInterlockOrderedEXT = 5368,
    SampleInterlockUnorderedEXT = 5369,
    ShadingRateInterlockOrderedEXT = 5370,
    ShadingRateInterlockUnorderedEXT = 5371,
    Shader64BitIndexingEXT = 5427,
    SharedLocalMemorySizeINTEL = 5618,
    RoundingModeRTPINTEL = 5620,
    RoundingModeRTNINTEL = 5621,
    FloatingPointModeALTINTEL = 5622,
    FloatingPointModeIEEEINTEL = 5623,
    MaxWorkgroupSizeINTEL = 5893,
    MaxWorkDimINTEL = 5894,
    NoGlobalOffsetINTEL = 5895,
    NumSIMDWorkitemsINTEL = 5896,
    SchedulerTargetFmaxMhzINTEL = 5903,
    MaximallyReconvergesKHR = 6023,
    FPFastMathDefault = 6028,
    StreamingInterfaceINTEL = 6154,
    RegisterMapInterfaceINTEL = 6160,
    NamedBarrierCountINTEL = 6417,
    MaximumRegistersINTEL = 6461,
    MaximumRegistersIdINTEL = 6462,
    NamedMaximumRegistersINTEL = 6463
}

export fn executionModeToU32(v: ExecutionMode): u32;
export fn executionModeFromU32(n: u32): ExecutionMode?;
export fn executionModeName(v: ExecutionMode): &[]u8;
export fn executionModeFromStr(s: &[]u8): ExecutionMode?;
export class ExecutionModeAlias {
}

export enum StorageClass {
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
    TileImageEXT = 4172,
    TileAttachmentQCOM = 4491,
    NodePayloadAMDX = 5068,
    CallableDataKHR = 5328,
    IncomingCallableDataKHR = 5329,
    RayPayloadKHR = 5338,
    HitAttributeKHR = 5339,
    IncomingRayPayloadKHR = 5342,
    ShaderRecordBufferKHR = 5343,
    PhysicalStorageBuffer = 5349,
    HitObjectAttributeNV = 5385,
    TaskPayloadWorkgroupEXT = 5402,
    HitObjectAttributeEXT = 5411,
    CodeSectionINTEL = 5605,
    DeviceOnlyALTERA = 5936,
    HostOnlyALTERA = 5937
}

export fn storageClassToU32(v: StorageClass): u32;
export fn storageClassFromU32(n: u32): StorageClass?;
export fn storageClassName(v: StorageClass): &[]u8;
export fn storageClassFromStr(s: &[]u8): StorageClass?;
export class StorageClassAlias {
}

export enum Dim {
    Dim1D = 0,
    Dim2D = 1,
    Dim3D = 2,
    DimCube = 3,
    DimRect = 4,
    DimBuffer = 5,
    DimSubpassData = 6,
    DimTileImageDataEXT = 4173
}

export fn dimToU32(v: Dim): u32;
export fn dimFromU32(n: u32): Dim?;
export fn dimName(v: Dim): &[]u8;
export fn dimFromStr(s: &[]u8): Dim?;
export enum SamplerAddressingMode {
    None = 0,
    ClampToEdge = 1,
    Clamp = 2,
    Repeat = 3,
    RepeatMirrored = 4
}

export fn samplerAddressingModeToU32(v: SamplerAddressingMode): u32;
export fn samplerAddressingModeFromU32(n: u32): SamplerAddressingMode?;
export fn samplerAddressingModeName(v: SamplerAddressingMode): &[]u8;
export fn samplerAddressingModeFromStr(s: &[]u8): SamplerAddressingMode?;
export enum SamplerFilterMode {
    Nearest = 0,
    Linear = 1
}

export fn samplerFilterModeToU32(v: SamplerFilterMode): u32;
export fn samplerFilterModeFromU32(n: u32): SamplerFilterMode?;
export fn samplerFilterModeName(v: SamplerFilterMode): &[]u8;
export fn samplerFilterModeFromStr(s: &[]u8): SamplerFilterMode?;
export enum ImageFormat {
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
    R64i = 41
}

export fn imageFormatToU32(v: ImageFormat): u32;
export fn imageFormatFromU32(n: u32): ImageFormat?;
export fn imageFormatName(v: ImageFormat): &[]u8;
export fn imageFormatFromStr(s: &[]u8): ImageFormat?;
export enum ImageChannelOrder {
    R = 0,
    A = 1,
    RG = 2,
    RA = 3,
    RGB = 4,
    RGBA = 5,
    BGRA = 6,
    ARGB = 7,
    Intensity = 8,
    Luminance = 9,
    Rx = 10,
    RGx = 11,
    RGBx = 12,
    Depth = 13,
    DepthStencil = 14,
    sRGB = 15,
    sRGBx = 16,
    sRGBA = 17,
    sBGRA = 18,
    ABGR = 19
}

export fn imageChannelOrderToU32(v: ImageChannelOrder): u32;
export fn imageChannelOrderFromU32(n: u32): ImageChannelOrder?;
export fn imageChannelOrderName(v: ImageChannelOrder): &[]u8;
export fn imageChannelOrderFromStr(s: &[]u8): ImageChannelOrder?;
export enum ImageChannelDataType {
    SnormInt8 = 0,
    SnormInt16 = 1,
    UnormInt8 = 2,
    UnormInt16 = 3,
    UnormShort565 = 4,
    UnormShort555 = 5,
    UnormInt101010 = 6,
    SignedInt8 = 7,
    SignedInt16 = 8,
    SignedInt32 = 9,
    UnsignedInt8 = 10,
    UnsignedInt16 = 11,
    UnsignedInt32 = 12,
    HalfFloat = 13,
    Float = 14,
    UnormInt24 = 15,
    UnormInt101010_2 = 16,
    UnormInt10X6EXT = 17,
    UnsignedIntRaw10EXT = 19,
    UnsignedIntRaw12EXT = 20,
    UnormInt2_101010EXT = 21,
    UnsignedInt10X6EXT = 22,
    UnsignedInt12X4EXT = 23,
    UnsignedInt14X2EXT = 24,
    UnormInt12X4EXT = 25,
    UnormInt14X2EXT = 26
}

export fn imageChannelDataTypeToU32(v: ImageChannelDataType): u32;
export fn imageChannelDataTypeFromU32(n: u32): ImageChannelDataType?;
export fn imageChannelDataTypeName(v: ImageChannelDataType): &[]u8;
export fn imageChannelDataTypeFromStr(s: &[]u8): ImageChannelDataType?;
export enum FPRoundingMode {
    RTE = 0,
    RTZ = 1,
    RTP = 2,
    RTN = 3
}

export fn fpRoundingModeToU32(v: FPRoundingMode): u32;
export fn fpRoundingModeFromU32(n: u32): FPRoundingMode?;
export fn fpRoundingModeName(v: FPRoundingMode): &[]u8;
export fn fpRoundingModeFromStr(s: &[]u8): FPRoundingMode?;
export enum FPDenormMode {
    Preserve = 0,
    FlushToZero = 1
}

export fn fpDenormModeToU32(v: FPDenormMode): u32;
export fn fpDenormModeFromU32(n: u32): FPDenormMode?;
export fn fpDenormModeName(v: FPDenormMode): &[]u8;
export fn fpDenormModeFromStr(s: &[]u8): FPDenormMode?;
export enum QuantizationModes {
    TRN = 0,
    TRN_ZERO = 1,
    RND = 2,
    RND_ZERO = 3,
    RND_INF = 4,
    RND_MIN_INF = 5,
    RND_CONV = 6,
    RND_CONV_ODD = 7
}

export fn quantizationModesToU32(v: QuantizationModes): u32;
export fn quantizationModesFromU32(n: u32): QuantizationModes?;
export fn quantizationModesName(v: QuantizationModes): &[]u8;
export fn quantizationModesFromStr(s: &[]u8): QuantizationModes?;
export enum FPOperationMode {
    IEEE = 0,
    ALT = 1
}

export fn fpOperationModeToU32(v: FPOperationMode): u32;
export fn fpOperationModeFromU32(n: u32): FPOperationMode?;
export fn fpOperationModeName(v: FPOperationMode): &[]u8;
export fn fpOperationModeFromStr(s: &[]u8): FPOperationMode?;
export enum OverflowModes {
    WRAP = 0,
    SAT = 1,
    SAT_ZERO = 2,
    SAT_SYM = 3
}

export fn overflowModesToU32(v: OverflowModes): u32;
export fn overflowModesFromU32(n: u32): OverflowModes?;
export fn overflowModesName(v: OverflowModes): &[]u8;
export fn overflowModesFromStr(s: &[]u8): OverflowModes?;
export enum LinkageType {
    Export = 0,
    Import = 1,
    LinkOnceODR = 2
}

export fn linkageTypeToU32(v: LinkageType): u32;
export fn linkageTypeFromU32(n: u32): LinkageType?;
export fn linkageTypeName(v: LinkageType): &[]u8;
export fn linkageTypeFromStr(s: &[]u8): LinkageType?;
export enum AccessQualifier {
    ReadOnly = 0,
    WriteOnly = 1,
    ReadWrite = 2
}

export fn accessQualifierToU32(v: AccessQualifier): u32;
export fn accessQualifierFromU32(n: u32): AccessQualifier?;
export fn accessQualifierName(v: AccessQualifier): &[]u8;
export fn accessQualifierFromStr(s: &[]u8): AccessQualifier?;
export enum HostAccessQualifier {
    NoneINTEL = 0,
    ReadINTEL = 1,
    WriteINTEL = 2,
    ReadWriteINTEL = 3
}

export fn hostAccessQualifierToU32(v: HostAccessQualifier): u32;
export fn hostAccessQualifierFromU32(n: u32): HostAccessQualifier?;
export fn hostAccessQualifierName(v: HostAccessQualifier): &[]u8;
export fn hostAccessQualifierFromStr(s: &[]u8): HostAccessQualifier?;
export enum FunctionParameterAttribute {
    Zext = 0,
    Sext = 1,
    ByVal = 2,
    Sret = 3,
    NoAlias = 4,
    NoCapture = 5,
    NoWrite = 6,
    NoReadWrite = 7,
    RuntimeAlignedALTERA = 5940
}

export fn functionParameterAttributeToU32(v: FunctionParameterAttribute): u32;
export fn functionParameterAttributeFromU32(n: u32): FunctionParameterAttribute?;
export fn functionParameterAttributeName(v: FunctionParameterAttribute): &[]u8;
export fn functionParameterAttributeFromStr(s: &[]u8): FunctionParameterAttribute?;
export class FunctionParameterAttributeAlias {
}

export enum Decoration {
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
    SaturatedToLargestFloat8NormalConversionEXT = 4216,
    NoSignedWrap = 4469,
    NoUnsignedWrap = 4470,
    WeightTextureQCOM = 4487,
    BlockMatchTextureQCOM = 4488,
    BlockMatchSamplerQCOM = 4499,
    ExplicitInterpAMD = 4999,
    NodeSharesPayloadLimitsWithAMDX = 5019,
    NodeMaxPayloadsAMDX = 5020,
    TrackFinishWritingAMDX = 5078,
    PayloadNodeNameAMDX = 5091,
    PayloadNodeBaseIndexAMDX = 5098,
    PayloadNodeSparseArrayAMDX = 5099,
    PayloadNodeArraySizeAMDX = 5100,
    PayloadDispatchIndirectAMDX = 5105,
    ArrayStrideIdEXT = 5124,
    OffsetIdEXT = 5125,
    OverrideCoverageNV = 5248,
    PassthroughNV = 5250,
    ViewportRelativeNV = 5252,
    SecondaryViewportRelativeNV = 5256,
    PerPrimitiveEXT = 5271,
    PerViewNV = 5272,
    PerTaskNV = 5273,
    PerVertexKHR = 5285,
    NonUniform = 5300,
    RestrictPointer = 5355,
    AliasedPointer = 5356,
    MemberOffsetNV = 5358,
    HitObjectShaderRecordBufferNV = 5386,
    HitObjectShaderRecordBufferEXT = 5389,
    BankNV = 5397,
    BindlessSamplerNV = 5398,
    BindlessImageNV = 5399,
    BoundSamplerNV = 5400,
    BoundImageNV = 5401,
    SIMTCallINTEL = 5599,
    ReferencedIndirectlyINTEL = 5602,
    ClobberINTEL = 5607,
    SideEffectsINTEL = 5608,
    VectorComputeVariableINTEL = 5624,
    FuncParamIOKindINTEL = 5625,
    VectorComputeFunctionINTEL = 5626,
    StackCallINTEL = 5627,
    GlobalVariableOffsetINTEL = 5628,
    CounterBuffer = 5634,
    UserSemantic = 5635,
    UserTypeGOOGLE = 5636,
    FunctionRoundingModeINTEL = 5822,
    FunctionDenormModeINTEL = 5823,
    RegisterALTERA = 5825,
    MemoryALTERA = 5826,
    NumbanksALTERA = 5827,
    BankwidthALTERA = 5828,
    MaxPrivateCopiesALTERA = 5829,
    SinglepumpALTERA = 5830,
    DoublepumpALTERA = 5831,
    MaxReplicatesALTERA = 5832,
    SimpleDualPortALTERA = 5833,
    MergeALTERA = 5834,
    BankBitsALTERA = 5835,
    ForcePow2DepthALTERA = 5836,
    StridesizeALTERA = 5883,
    WordsizeALTERA = 5884,
    TrueDualPortALTERA = 5885,
    BurstCoalesceALTERA = 5899,
    CacheSizeALTERA = 5900,
    DontStaticallyCoalesceALTERA = 5901,
    PrefetchALTERA = 5902,
    StallEnableALTERA = 5905,
    FuseLoopsInFunctionALTERA = 5907,
    MathOpDSPModeALTERA = 5909,
    AliasScopeINTEL = 5914,
    NoAliasINTEL = 5915,
    InitiationIntervalALTERA = 5917,
    MaxConcurrencyALTERA = 5918,
    PipelineEnableALTERA = 5919,
    BufferLocationALTERA = 5921,
    IOPipeStorageALTERA = 5944,
    FunctionFloatingPointModeINTEL = 6080,
    SingleElementVectorINTEL = 6085,
    VectorComputeCallableFunctionINTEL = 6087,
    MediaBlockIOINTEL = 6140,
    StallFreeALTERA = 6151,
    FPMaxErrorDecorationINTEL = 6170,
    LatencyControlLabelALTERA = 6172,
    LatencyControlConstraintALTERA = 6173,
    ConduitKernelArgumentALTERA = 6175,
    RegisterMapKernelArgumentALTERA = 6176,
    MMHostInterfaceAddressWidthALTERA = 6177,
    MMHostInterfaceDataWidthALTERA = 6178,
    MMHostInterfaceLatencyALTERA = 6179,
    MMHostInterfaceReadWriteModeALTERA = 6180,
    MMHostInterfaceMaxBurstALTERA = 6181,
    MMHostInterfaceWaitRequestALTERA = 6182,
    StableKernelArgumentALTERA = 6183,
    HostAccessINTEL = 6188,
    InitModeALTERA = 6190,
    ImplementInRegisterMapALTERA = 6191,
    ConditionalINTEL = 6247,
    CacheControlLoadINTEL = 6442,
    CacheControlStoreINTEL = 6443
}

export fn decorationToU32(v: Decoration): u32;
export fn decorationFromU32(n: u32): Decoration?;
export fn decorationName(v: Decoration): &[]u8;
export fn decorationFromStr(s: &[]u8): Decoration?;
export class DecorationAlias {
}

export enum BuiltIn {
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
    CoreIDARM = 4160,
    CoreCountARM = 4161,
    CoreMaxIDARM = 4162,
    WarpIDARM = 4163,
    WarpMaxIDARM = 4164,
    SubgroupEqMask = 4416,
    SubgroupGeMask = 4417,
    SubgroupGtMask = 4418,
    SubgroupLeMask = 4419,
    SubgroupLtMask = 4420,
    BaseVertex = 4424,
    BaseInstance = 4425,
    DrawIndex = 4426,
    PrimitiveShadingRateKHR = 4432,
    DeviceIndex = 4438,
    ViewIndex = 4440,
    ShadingRateKHR = 4444,
    TileOffsetQCOM = 4492,
    TileDimensionQCOM = 4493,
    TileApronSizeQCOM = 4494,
    BaryCoordNoPerspAMD = 4992,
    BaryCoordNoPerspCentroidAMD = 4993,
    BaryCoordNoPerspSampleAMD = 4994,
    BaryCoordSmoothAMD = 4995,
    BaryCoordSmoothCentroidAMD = 4996,
    BaryCoordSmoothSampleAMD = 4997,
    BaryCoordPullModelAMD = 4998,
    FragStencilRefEXT = 5014,
    RemainingRecursionLevelsAMDX = 5021,
    ShaderIndexAMDX = 5073,
    SamplerHeapEXT = 5122,
    ResourceHeapEXT = 5123,
    ViewportMaskNV = 5253,
    SecondaryPositionNV = 5257,
    SecondaryViewportMaskNV = 5258,
    PositionPerViewNV = 5261,
    ViewportMaskPerViewNV = 5262,
    FullyCoveredEXT = 5264,
    TaskCountNV = 5274,
    PrimitiveCountNV = 5275,
    PrimitiveIndicesNV = 5276,
    ClipDistancePerViewNV = 5277,
    CullDistancePerViewNV = 5278,
    LayerPerViewNV = 5279,
    MeshViewCountNV = 5280,
    MeshViewIndicesNV = 5281,
    BaryCoordKHR = 5286,
    BaryCoordNoPerspKHR = 5287,
    FragSizeEXT = 5292,
    FragInvocationCountEXT = 5293,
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
    CurrentRayTimeNV = 5334,
    HitTriangleVertexPositionsKHR = 5335,
    HitMicroTriangleVertexPositionsNV = 5337,
    HitMicroTriangleVertexBarycentricsNV = 5344,
    IncomingRayFlagsKHR = 5351,
    RayGeometryIndexKHR = 5352,
    HitIsSphereNV = 5359,
    HitIsLSSNV = 5360,
    HitSpherePositionNV = 5361,
    WarpsPerSMNV = 5374,
    SMCountNV = 5375,
    WarpIDNV = 5376,
    SMIDNV = 5377,
    HitLSSPositionsNV = 5396,
    HitKindFrontFacingMicroTriangleNV = 5405,
    HitKindBackFacingMicroTriangleNV = 5406,
    HitSphereRadiusNV = 5420,
    HitLSSRadiiNV = 5421,
    ClusterIDNV = 5436,
    CullMaskKHR = 6021
}

export fn builtInToU32(v: BuiltIn): u32;
export fn builtInFromU32(n: u32): BuiltIn?;
export fn builtInName(v: BuiltIn): &[]u8;
export fn builtInFromStr(s: &[]u8): BuiltIn?;
export class BuiltInAlias {
}

export enum Scope {
    CrossDevice = 0,
    Device = 1,
    Workgroup = 2,
    Subgroup = 3,
    Invocation = 4,
    QueueFamily = 5,
    ShaderCallKHR = 6
}

export fn scopeToU32(v: Scope): u32;
export fn scopeFromU32(n: u32): Scope?;
export fn scopeName(v: Scope): &[]u8;
export fn scopeFromStr(s: &[]u8): Scope?;
export class ScopeAlias {
}

export enum GroupOperation {
    Reduce = 0,
    InclusiveScan = 1,
    ExclusiveScan = 2,
    ClusteredReduce = 3,
    PartitionedReduceEXT = 6,
    PartitionedInclusiveScanEXT = 7,
    PartitionedExclusiveScanEXT = 8
}

export fn groupOperationToU32(v: GroupOperation): u32;
export fn groupOperationFromU32(n: u32): GroupOperation?;
export fn groupOperationName(v: GroupOperation): &[]u8;
export fn groupOperationFromStr(s: &[]u8): GroupOperation?;
export class GroupOperationAlias {
}

export enum KernelEnqueueFlags {
    NoWait = 0,
    WaitKernel = 1,
    WaitWorkGroup = 2
}

export fn kernelEnqueueFlagsToU32(v: KernelEnqueueFlags): u32;
export fn kernelEnqueueFlagsFromU32(n: u32): KernelEnqueueFlags?;
export fn kernelEnqueueFlagsName(v: KernelEnqueueFlags): &[]u8;
export fn kernelEnqueueFlagsFromStr(s: &[]u8): KernelEnqueueFlags?;
export enum Capability {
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
    CoreBuiltinsARM = 4165,
    TileImageColorReadAccessEXT = 4166,
    TileImageDepthReadAccessEXT = 4167,
    TileImageStencilReadAccessEXT = 4168,
    TensorsARM = 4174,
    StorageTensorArrayDynamicIndexingARM = 4175,
    StorageTensorArrayNonUniformIndexingARM = 4176,
    GraphARM = 4191,
    CooperativeMatrixLayoutsARM = 4201,
    Float8EXT = 4212,
    Float8CooperativeMatrixEXT = 4213,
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
    UntypedPointersKHR = 4473,
    RayTraversalPrimitiveCullingKHR = 4478,
    RayTracingKHR = 4479,
    TextureSampleWeightedQCOM = 4484,
    TextureBoxFilterQCOM = 4485,
    TextureBlockMatchQCOM = 4486,
    TileShadingQCOM = 4495,
    CooperativeMatrixConversionQCOM = 4496,
    TextureBlockMatch2QCOM = 4498,
    Float16ImageAMD = 5008,
    ImageGatherBiasLodAMD = 5009,
    FragmentMaskAMD = 5010,
    StencilExportEXT = 5013,
    ImageReadWriteLodAMD = 5015,
    Int64ImageEXT = 5016,
    ShaderClockKHR = 5055,
    ShaderEnqueueAMDX = 5067,
    QuadControlKHR = 5087,
    Int4TypeINTEL = 5112,
    Int4CooperativeMatrixINTEL = 5114,
    BFloat16TypeKHR = 5116,
    BFloat16DotProductKHR = 5117,
    BFloat16CooperativeMatrixKHR = 5118,
    DescriptorHeapEXT = 5128,
    SampleMaskOverrideCoverageNV = 5249,
    GeometryShaderPassthroughNV = 5251,
    ShaderViewportIndexLayerEXT = 5254,
    ShaderViewportMaskNV = 5255,
    ShaderStereoViewNV = 5259,
    PerViewAttributesNV = 5260,
    FragmentFullyCoveredEXT = 5265,
    MeshShadingNV = 5266,
    ImageFootprintNV = 5282,
    MeshShadingEXT = 5283,
    FragmentBarycentricKHR = 5284,
    ComputeDerivativeGroupQuadsKHR = 5288,
    FragmentDensityEXT = 5291,
    GroupNonUniformPartitionedEXT = 5297,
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
    RayTracingNV = 5340,
    RayTracingMotionBlurNV = 5341,
    VulkanMemoryModel = 5345,
    VulkanMemoryModelDeviceScope = 5346,
    PhysicalStorageBufferAddresses = 5347,
    ComputeDerivativeGroupLinearKHR = 5350,
    RayTracingProvisionalKHR = 5353,
    CooperativeMatrixNV = 5357,
    FragmentShaderSampleInterlockEXT = 5363,
    FragmentShaderShadingRateInterlockEXT = 5372,
    ShaderSMBuiltinsNV = 5373,
    FragmentShaderPixelInterlockEXT = 5378,
    DemoteToHelperInvocation = 5379,
    DisplacementMicromapNV = 5380,
    RayTracingOpacityMicromapEXT = 5381,
    ShaderInvocationReorderNV = 5383,
    ShaderInvocationReorderEXT = 5388,
    BindlessTextureNV = 5390,
    RayQueryPositionFetchKHR = 5391,
    CooperativeVectorNV = 5394,
    AtomicFloat16VectorNV = 5404,
    RayTracingDisplacementMicromapNV = 5409,
    RawAccessChainsNV = 5414,
    RayTracingSpheresGeometryNV = 5418,
    RayTracingLinearSweptSpheresGeometryNV = 5419,
    PushConstantBanksNV = 5423,
    LongVectorEXT = 5425,
    Shader64BitIndexingEXT = 5426,
    CooperativeMatrixReductionsNV = 5430,
    CooperativeMatrixConversionsNV = 5431,
    CooperativeMatrixPerElementOperationsNV = 5432,
    CooperativeMatrixTensorAddressingNV = 5433,
    CooperativeMatrixBlockLoadsNV = 5434,
    CooperativeVectorTrainingNV = 5435,
    RayTracingClusterAccelerationStructureNV = 5437,
    TensorAddressingNV = 5439,
    SubgroupShuffleINTEL = 5568,
    SubgroupBufferBlockIOINTEL = 5569,
    SubgroupImageBlockIOINTEL = 5570,
    SubgroupImageMediaBlockIOINTEL = 5579,
    RoundToInfinityINTEL = 5582,
    FloatingPointModeINTEL = 5583,
    IntegerFunctions2INTEL = 5584,
    FunctionPointersINTEL = 5603,
    IndirectReferencesINTEL = 5604,
    AsmINTEL = 5606,
    AtomicFloat32MinMaxEXT = 5612,
    AtomicFloat64MinMaxEXT = 5613,
    AtomicFloat16MinMaxEXT = 5616,
    VectorComputeINTEL = 5617,
    VectorAnyINTEL = 5619,
    ExpectAssumeKHR = 5629,
    SubgroupAvcMotionEstimationINTEL = 5696,
    SubgroupAvcMotionEstimationIntraINTEL = 5697,
    SubgroupAvcMotionEstimationChromaINTEL = 5698,
    VariableLengthArrayINTEL = 5817,
    FunctionFloatControlINTEL = 5821,
    FPGAMemoryAttributesALTERA = 5824,
    FPFastMathModeINTEL = 5837,
    ArbitraryPrecisionIntegersALTERA = 5844,
    ArbitraryPrecisionFloatingPointALTERA = 5845,
    UnstructuredLoopControlsINTEL = 5886,
    FPGALoopControlsALTERA = 5888,
    KernelAttributesINTEL = 5892,
    FPGAKernelAttributesINTEL = 5897,
    FPGAMemoryAccessesALTERA = 5898,
    FPGAClusterAttributesALTERA = 5904,
    LoopFuseALTERA = 5906,
    FPGADSPControlALTERA = 5908,
    MemoryAccessAliasingINTEL = 5910,
    FPGAInvocationPipeliningAttributesALTERA = 5916,
    FPGABufferLocationALTERA = 5920,
    ArbitraryPrecisionFixedPointALTERA = 5922,
    USMStorageClassesALTERA = 5935,
    RuntimeAlignedAttributeALTERA = 5939,
    IOPipesALTERA = 5943,
    BlockingPipesALTERA = 5945,
    FPGARegALTERA = 5948,
    DotProductInputAll = 6016,
    DotProductInput4x8Bit = 6017,
    DotProductInput4x8BitPacked = 6018,
    DotProduct = 6019,
    RayCullMaskKHR = 6020,
    CooperativeMatrixKHR = 6022,
    ReplicatedCompositesEXT = 6024,
    BitInstructions = 6025,
    GroupNonUniformRotateKHR = 6026,
    FloatControls2 = 6029,
    FMAKHR = 6030,
    AtomicFloat32AddEXT = 6033,
    AtomicFloat64AddEXT = 6034,
    LongCompositesINTEL = 6089,
    OptNoneEXT = 6094,
    AtomicFloat16AddEXT = 6095,
    DebugInfoModuleINTEL = 6114,
    BFloat16ConversionINTEL = 6115,
    SplitBarrierINTEL = 6141,
    ArithmeticFenceEXT = 6144,
    FPGAClusterAttributesV2ALTERA = 6150,
    FPGAKernelAttributesv2INTEL = 6161,
    TaskSequenceALTERA = 6162,
    FPMaxErrorINTEL = 6169,
    FPGALatencyControlALTERA = 6171,
    FPGAArgumentInterfacesALTERA = 6174,
    GlobalVariableHostAccessINTEL = 6187,
    GlobalVariableFPGADecorationsALTERA = 6189,
    SubgroupBufferPrefetchINTEL = 6220,
    Subgroup2DBlockIOINTEL = 6228,
    Subgroup2DBlockTransformINTEL = 6229,
    Subgroup2DBlockTransposeINTEL = 6230,
    SubgroupMatrixMultiplyAccumulateINTEL = 6236,
    TernaryBitwiseFunctionINTEL = 6241,
    UntypedVariableLengthArrayINTEL = 6243,
    SpecConditionalINTEL = 6245,
    FunctionVariantsINTEL = 6246,
    GroupUniformArithmeticKHR = 6400,
    TensorFloat32RoundingINTEL = 6425,
    MaskedGatherScatterINTEL = 6427,
    CacheControlsINTEL = 6441,
    RegisterLimitsINTEL = 6460,
    BindlessImagesINTEL = 6528
}

export fn capabilityToU32(v: Capability): u32;
export fn capabilityFromU32(n: u32): Capability?;
export fn capabilityName(v: Capability): &[]u8;
export fn capabilityFromStr(s: &[]u8): Capability?;
export class CapabilityAlias {
}

export enum RayQueryIntersection {
    RayQueryCandidateIntersectionKHR = 0,
    RayQueryCommittedIntersectionKHR = 1
}

export fn rayQueryIntersectionToU32(v: RayQueryIntersection): u32;
export fn rayQueryIntersectionFromU32(n: u32): RayQueryIntersection?;
export fn rayQueryIntersectionName(v: RayQueryIntersection): &[]u8;
export fn rayQueryIntersectionFromStr(s: &[]u8): RayQueryIntersection?;
export enum RayQueryCommittedIntersectionType {
    RayQueryCommittedIntersectionNoneKHR = 0,
    RayQueryCommittedIntersectionTriangleKHR = 1,
    RayQueryCommittedIntersectionGeneratedKHR = 2
}

export fn rayQueryCommittedIntersectionTypeToU32(v: RayQueryCommittedIntersectionType): u32;
export fn rayQueryCommittedIntersectionTypeFromU32(n: u32): RayQueryCommittedIntersectionType?;
export fn rayQueryCommittedIntersectionTypeName(v: RayQueryCommittedIntersectionType): &[]u8;
export fn rayQueryCommittedIntersectionTypeFromStr(s: &[]u8): RayQueryCommittedIntersectionType?;
export enum RayQueryCandidateIntersectionType {
    RayQueryCandidateIntersectionTriangleKHR = 0,
    RayQueryCandidateIntersectionAABBKHR = 1
}

export fn rayQueryCandidateIntersectionTypeToU32(v: RayQueryCandidateIntersectionType): u32;
export fn rayQueryCandidateIntersectionTypeFromU32(n: u32): RayQueryCandidateIntersectionType?;
export fn rayQueryCandidateIntersectionTypeName(v: RayQueryCandidateIntersectionType): &[]u8;
export fn rayQueryCandidateIntersectionTypeFromStr(s: &[]u8): RayQueryCandidateIntersectionType?;
export enum PackedVectorFormat {
    PackedVectorFormat4x8Bit = 0
}

export fn packedVectorFormatToU32(v: PackedVectorFormat): u32;
export fn packedVectorFormatFromU32(n: u32): PackedVectorFormat?;
export fn packedVectorFormatName(v: PackedVectorFormat): &[]u8;
export fn packedVectorFormatFromStr(s: &[]u8): PackedVectorFormat?;
export class PackedVectorFormatAlias {
}

export enum CooperativeMatrixLayout {
    RowMajorKHR = 0,
    ColumnMajorKHR = 1,
    RowBlockedInterleavedARM = 4202,
    ColumnBlockedInterleavedARM = 4203
}

export fn cooperativeMatrixLayoutToU32(v: CooperativeMatrixLayout): u32;
export fn cooperativeMatrixLayoutFromU32(n: u32): CooperativeMatrixLayout?;
export fn cooperativeMatrixLayoutName(v: CooperativeMatrixLayout): &[]u8;
export fn cooperativeMatrixLayoutFromStr(s: &[]u8): CooperativeMatrixLayout?;
export enum CooperativeMatrixUse {
    MatrixAKHR = 0,
    MatrixBKHR = 1,
    MatrixAccumulatorKHR = 2
}

export fn cooperativeMatrixUseToU32(v: CooperativeMatrixUse): u32;
export fn cooperativeMatrixUseFromU32(n: u32): CooperativeMatrixUse?;
export fn cooperativeMatrixUseName(v: CooperativeMatrixUse): &[]u8;
export fn cooperativeMatrixUseFromStr(s: &[]u8): CooperativeMatrixUse?;
export enum TensorClampMode {
    Undefined = 0,
    Constant = 1,
    ClampToEdge = 2,
    Repeat = 3,
    RepeatMirrored = 4
}

export fn tensorClampModeToU32(v: TensorClampMode): u32;
export fn tensorClampModeFromU32(n: u32): TensorClampMode?;
export fn tensorClampModeName(v: TensorClampMode): &[]u8;
export fn tensorClampModeFromStr(s: &[]u8): TensorClampMode?;
export enum InitializationModeQualifier {
    InitOnDeviceReprogramALTERA = 0,
    InitOnDeviceResetALTERA = 1
}

export fn initializationModeQualifierToU32(v: InitializationModeQualifier): u32;
export fn initializationModeQualifierFromU32(n: u32): InitializationModeQualifier?;
export fn initializationModeQualifierName(v: InitializationModeQualifier): &[]u8;
export fn initializationModeQualifierFromStr(s: &[]u8): InitializationModeQualifier?;
export class InitializationModeQualifierAlias {
}

export enum LoadCacheControl {
    UncachedINTEL = 0,
    CachedINTEL = 1,
    StreamingINTEL = 2,
    InvalidateAfterReadINTEL = 3,
    ConstCachedINTEL = 4
}

export fn loadCacheControlToU32(v: LoadCacheControl): u32;
export fn loadCacheControlFromU32(n: u32): LoadCacheControl?;
export fn loadCacheControlName(v: LoadCacheControl): &[]u8;
export fn loadCacheControlFromStr(s: &[]u8): LoadCacheControl?;
export enum StoreCacheControl {
    UncachedINTEL = 0,
    WriteThroughINTEL = 1,
    WriteBackINTEL = 2,
    StreamingINTEL = 3
}

export fn storeCacheControlToU32(v: StoreCacheControl): u32;
export fn storeCacheControlFromU32(n: u32): StoreCacheControl?;
export fn storeCacheControlName(v: StoreCacheControl): &[]u8;
export fn storeCacheControlFromStr(s: &[]u8): StoreCacheControl?;
export enum NamedMaximumNumberOfRegisters {
    AutoINTEL = 0
}

export fn namedMaximumNumberOfRegistersToU32(v: NamedMaximumNumberOfRegisters): u32;
export fn namedMaximumNumberOfRegistersFromU32(n: u32): NamedMaximumNumberOfRegisters?;
export fn namedMaximumNumberOfRegistersName(v: NamedMaximumNumberOfRegisters): &[]u8;
export fn namedMaximumNumberOfRegistersFromStr(s: &[]u8): NamedMaximumNumberOfRegisters?;
export enum FPEncoding {
    BFloat16KHR = 0,
    Float8E4M3EXT = 4214,
    Float8E5M2EXT = 4215
}

export fn fpEncodingToU32(v: FPEncoding): u32;
export fn fpEncodingFromU32(n: u32): FPEncoding?;
export fn fpEncodingName(v: FPEncoding): &[]u8;
export fn fpEncodingFromStr(s: &[]u8): FPEncoding?;
export enum CooperativeVectorMatrixLayout {
    RowMajorNV = 0,
    ColumnMajorNV = 1,
    InferencingOptimalNV = 2,
    TrainingOptimalNV = 3
}

export fn cooperativeVectorMatrixLayoutToU32(v: CooperativeVectorMatrixLayout): u32;
export fn cooperativeVectorMatrixLayoutFromU32(n: u32): CooperativeVectorMatrixLayout?;
export fn cooperativeVectorMatrixLayoutName(v: CooperativeVectorMatrixLayout): &[]u8;
export fn cooperativeVectorMatrixLayoutFromStr(s: &[]u8): CooperativeVectorMatrixLayout?;
export enum ComponentType {
    Float16NV = 0,
    Float32NV = 1,
    Float64NV = 2,
    SignedInt8NV = 3,
    SignedInt16NV = 4,
    SignedInt32NV = 5,
    SignedInt64NV = 6,
    UnsignedInt8NV = 7,
    UnsignedInt16NV = 8,
    UnsignedInt32NV = 9,
    UnsignedInt64NV = 10,
    SignedInt8PackedNV = 1000491000,
    UnsignedInt8PackedNV = 1000491001,
    FloatE4M3NV = 1000491002,
    FloatE5M2NV = 1000491003
}

export fn componentTypeToU32(v: ComponentType): u32;
export fn componentTypeFromU32(n: u32): ComponentType?;
export fn componentTypeName(v: ComponentType): &[]u8;
export fn componentTypeFromStr(s: &[]u8): ComponentType?;
export enum Op {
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
    EmitStreamVertex = 220,
    EndStreamPrimitive = 221,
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
    GroupAsyncCopy = 259,
    GroupWaitEvents = 260,
    GroupAll = 261,
    GroupAny = 262,
    GroupBroadcast = 263,
    GroupIAdd = 264,
    GroupFAdd = 265,
    GroupFMin = 266,
    GroupUMin = 267,
    GroupSMin = 268,
    GroupFMax = 269,
    GroupUMax = 270,
    GroupSMax = 271,
    ReadPipe = 274,
    WritePipe = 275,
    ReservedReadPipe = 276,
    ReservedWritePipe = 277,
    ReserveReadPipePackets = 278,
    ReserveWritePipePackets = 279,
    CommitReadPipe = 280,
    CommitWritePipe = 281,
    IsValidReserveId = 282,
    GetNumPipePackets = 283,
    GetMaxPipePackets = 284,
    GroupReserveReadPipePackets = 285,
    GroupReserveWritePipePackets = 286,
    GroupCommitReadPipe = 287,
    GroupCommitWritePipe = 288,
    EnqueueMarker = 291,
    EnqueueKernel = 292,
    GetKernelNDrangeSubGroupCount = 293,
    GetKernelNDrangeMaxSubGroupSize = 294,
    GetKernelWorkGroupSize = 295,
    GetKernelPreferredWorkGroupSizeMultiple = 296,
    RetainEvent = 297,
    ReleaseEvent = 298,
    CreateUserEvent = 299,
    IsValidEvent = 300,
    SetUserEventStatus = 301,
    CaptureEventProfilingInfo = 302,
    GetDefaultQueue = 303,
    BuildNDRange = 304,
    ImageSparseSampleImplicitLod = 305,
    ImageSparseSampleExplicitLod = 306,
    ImageSparseSampleDrefImplicitLod = 307,
    ImageSparseSampleDrefExplicitLod = 308,
    ImageSparseSampleProjImplicitLod = 309,
    ImageSparseSampleProjExplicitLod = 310,
    ImageSparseSampleProjDrefImplicitLod = 311,
    ImageSparseSampleProjDrefExplicitLod = 312,
    ImageSparseFetch = 313,
    ImageSparseGather = 314,
    ImageSparseDrefGather = 315,
    ImageSparseTexelsResident = 316,
    NoLine = 317,
    AtomicFlagTestAndSet = 318,
    AtomicFlagClear = 319,
    ImageSparseRead = 320,
    SizeOf = 321,
    TypePipeStorage = 322,
    ConstantPipeStorage = 323,
    CreatePipeFromPipeStorage = 324,
    GetKernelLocalSizeForSubgroupCount = 325,
    GetKernelMaxNumSubgroups = 326,
    TypeNamedBarrier = 327,
    NamedBarrierInitialize = 328,
    MemoryNamedBarrier = 329,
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
    PtrEqual = 401,
    PtrNotEqual = 402,
    PtrDiff = 403,
    ColorAttachmentReadEXT = 4160,
    DepthAttachmentReadEXT = 4161,
    StencilAttachmentReadEXT = 4162,
    TypeTensorARM = 4163,
    TensorReadARM = 4164,
    TensorWriteARM = 4165,
    TensorQuerySizeARM = 4166,
    GraphConstantARM = 4181,
    GraphEntryPointARM = 4182,
    GraphARM = 4183,
    GraphInputARM = 4184,
    GraphSetOutputARM = 4185,
    GraphEndARM = 4186,
    TypeGraphARM = 4190,
    TerminateInvocation = 4416,
    TypeUntypedPointerKHR = 4417,
    UntypedVariableKHR = 4418,
    UntypedAccessChainKHR = 4419,
    UntypedInBoundsAccessChainKHR = 4420,
    SubgroupBallotKHR = 4421,
    SubgroupFirstInvocationKHR = 4422,
    UntypedPtrAccessChainKHR = 4423,
    UntypedInBoundsPtrAccessChainKHR = 4424,
    UntypedArrayLengthKHR = 4425,
    UntypedPrefetchKHR = 4426,
    FmaKHR = 4427,
    SubgroupAllKHR = 4428,
    SubgroupAnyKHR = 4429,
    SubgroupAllEqualKHR = 4430,
    GroupNonUniformRotateKHR = 4431,
    SubgroupReadInvocationKHR = 4432,
    ExtInstWithForwardRefsKHR = 4433,
    UntypedGroupAsyncCopyKHR = 4434,
    TraceRayKHR = 4445,
    ExecuteCallableKHR = 4446,
    ConvertUToAccelerationStructureKHR = 4447,
    IgnoreIntersectionKHR = 4448,
    TerminateRayKHR = 4449,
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
    ConstantCompositeReplicateEXT = 4461,
    SpecConstantCompositeReplicateEXT = 4462,
    CompositeConstructReplicateEXT = 4463,
    TypeRayQueryKHR = 4472,
    RayQueryInitializeKHR = 4473,
    RayQueryTerminateKHR = 4474,
    RayQueryGenerateIntersectionKHR = 4475,
    RayQueryConfirmIntersectionKHR = 4476,
    RayQueryProceedKHR = 4477,
    RayQueryGetIntersectionTypeKHR = 4479,
    ImageSampleWeightedQCOM = 4480,
    ImageBoxFilterQCOM = 4481,
    ImageBlockMatchSSDQCOM = 4482,
    ImageBlockMatchSADQCOM = 4483,
    BitCastArrayQCOM = 4497,
    ImageBlockMatchWindowSSDQCOM = 4500,
    ImageBlockMatchWindowSADQCOM = 4501,
    ImageBlockMatchGatherSSDQCOM = 4502,
    ImageBlockMatchGatherSADQCOM = 4503,
    CompositeConstructCoopMatQCOM = 4540,
    CompositeExtractCoopMatQCOM = 4541,
    ExtractSubArrayQCOM = 4542,
    GroupIAddNonUniformAMD = 5000,
    GroupFAddNonUniformAMD = 5001,
    GroupFMinNonUniformAMD = 5002,
    GroupUMinNonUniformAMD = 5003,
    GroupSMinNonUniformAMD = 5004,
    GroupFMaxNonUniformAMD = 5005,
    GroupUMaxNonUniformAMD = 5006,
    GroupSMaxNonUniformAMD = 5007,
    FragmentMaskFetchAMD = 5011,
    FragmentFetchAMD = 5012,
    ReadClockKHR = 5056,
    AllocateNodePayloadsAMDX = 5074,
    EnqueueNodePayloadsAMDX = 5075,
    TypeNodePayloadArrayAMDX = 5076,
    FinishWritingNodePayloadAMDX = 5078,
    NodePayloadArrayLengthAMDX = 5090,
    IsNodePayloadValidAMDX = 5101,
    ConstantStringAMDX = 5103,
    SpecConstantStringAMDX = 5104,
    GroupNonUniformQuadAllKHR = 5110,
    GroupNonUniformQuadAnyKHR = 5111,
    TypeBufferEXT = 5115,
    BufferPointerEXT = 5119,
    UntypedImageTexelPointerEXT = 5126,
    MemberDecorateIdEXT = 5127,
    ConstantSizeOfEXT = 5129,
    HitObjectRecordHitMotionNV = 5249,
    HitObjectRecordHitWithIndexMotionNV = 5250,
    HitObjectRecordMissMotionNV = 5251,
    HitObjectGetWorldToObjectNV = 5252,
    HitObjectGetObjectToWorldNV = 5253,
    HitObjectGetObjectRayDirectionNV = 5254,
    HitObjectGetObjectRayOriginNV = 5255,
    HitObjectTraceRayMotionNV = 5256,
    HitObjectGetShaderRecordBufferHandleNV = 5257,
    HitObjectGetShaderBindingTableRecordIndexNV = 5258,
    HitObjectRecordEmptyNV = 5259,
    HitObjectTraceRayNV = 5260,
    HitObjectRecordHitNV = 5261,
    HitObjectRecordHitWithIndexNV = 5262,
    HitObjectRecordMissNV = 5263,
    HitObjectExecuteShaderNV = 5264,
    HitObjectGetCurrentTimeNV = 5265,
    HitObjectGetAttributesNV = 5266,
    HitObjectGetHitKindNV = 5267,
    HitObjectGetPrimitiveIndexNV = 5268,
    HitObjectGetGeometryIndexNV = 5269,
    HitObjectGetInstanceIdNV = 5270,
    HitObjectGetInstanceCustomIndexNV = 5271,
    HitObjectGetWorldRayDirectionNV = 5272,
    HitObjectGetWorldRayOriginNV = 5273,
    HitObjectGetRayTMaxNV = 5274,
    HitObjectGetRayTMinNV = 5275,
    HitObjectIsEmptyNV = 5276,
    HitObjectIsHitNV = 5277,
    HitObjectIsMissNV = 5278,
    ReorderThreadWithHitObjectNV = 5279,
    ReorderThreadWithHintNV = 5280,
    TypeHitObjectNV = 5281,
    ImageSampleFootprintNV = 5283,
    TypeVectorIdEXT = 5288,
    CooperativeVectorMatrixMulNV = 5289,
    CooperativeVectorOuterProductAccumulateNV = 5290,
    CooperativeVectorReduceSumAccumulateNV = 5291,
    CooperativeVectorMatrixMulAddNV = 5292,
    CooperativeMatrixConvertNV = 5293,
    EmitMeshTasksEXT = 5294,
    SetMeshOutputsEXT = 5295,
    GroupNonUniformPartitionEXT = 5296,
    WritePackedPrimitiveIndices4x8NV = 5299,
    FetchMicroTriangleVertexPositionNV = 5300,
    FetchMicroTriangleVertexBarycentricNV = 5301,
    CooperativeVectorLoadNV = 5302,
    CooperativeVectorStoreNV = 5303,
    HitObjectRecordFromQueryEXT = 5304,
    HitObjectRecordMissEXT = 5305,
    HitObjectRecordMissMotionEXT = 5306,
    HitObjectGetIntersectionTriangleVertexPositionsEXT = 5307,
    HitObjectGetRayFlagsEXT = 5308,
    HitObjectSetShaderBindingTableRecordIndexEXT = 5309,
    HitObjectReorderExecuteShaderEXT = 5310,
    HitObjectTraceReorderExecuteEXT = 5311,
    HitObjectTraceMotionReorderExecuteEXT = 5312,
    TypeHitObjectEXT = 5313,
    ReorderThreadWithHintEXT = 5314,
    ReorderThreadWithHitObjectEXT = 5315,
    HitObjectTraceRayEXT = 5316,
    HitObjectTraceRayMotionEXT = 5317,
    HitObjectRecordEmptyEXT = 5318,
    HitObjectExecuteShaderEXT = 5319,
    HitObjectGetCurrentTimeEXT = 5320,
    HitObjectGetAttributesEXT = 5321,
    HitObjectGetHitKindEXT = 5322,
    HitObjectGetPrimitiveIndexEXT = 5323,
    HitObjectGetGeometryIndexEXT = 5324,
    HitObjectGetInstanceIdEXT = 5325,
    HitObjectGetInstanceCustomIndexEXT = 5326,
    HitObjectGetObjectRayOriginEXT = 5327,
    HitObjectGetObjectRayDirectionEXT = 5328,
    HitObjectGetWorldRayDirectionEXT = 5329,
    HitObjectGetWorldRayOriginEXT = 5330,
    HitObjectGetObjectToWorldEXT = 5331,
    HitObjectGetWorldToObjectEXT = 5332,
    HitObjectGetRayTMaxEXT = 5333,
    ReportIntersectionKHR = 5334,
    IgnoreIntersectionNV = 5335,
    TerminateRayNV = 5336,
    TraceNV = 5337,
    TraceMotionNV = 5338,
    TraceRayMotionNV = 5339,
    RayQueryGetIntersectionTriangleVertexPositionsKHR = 5340,
    TypeAccelerationStructureKHR = 5341,
    ExecuteCallableNV = 5344,
    RayQueryGetIntersectionClusterIdNV = 5345,
    HitObjectGetClusterIdNV = 5346,
    HitObjectGetRayTMinEXT = 5347,
    HitObjectGetShaderBindingTableRecordIndexEXT = 5348,
    HitObjectGetShaderRecordBufferHandleEXT = 5349,
    HitObjectIsEmptyEXT = 5350,
    HitObjectIsHitEXT = 5351,
    HitObjectIsMissEXT = 5352,
    TypeCooperativeMatrixNV = 5358,
    CooperativeMatrixLoadNV = 5359,
    CooperativeMatrixStoreNV = 5360,
    CooperativeMatrixMulAddNV = 5361,
    CooperativeMatrixLengthNV = 5362,
    BeginInvocationInterlockEXT = 5364,
    EndInvocationInterlockEXT = 5365,
    CooperativeMatrixReduceNV = 5366,
    CooperativeMatrixLoadTensorNV = 5367,
    CooperativeMatrixStoreTensorNV = 5368,
    CooperativeMatrixPerElementOpNV = 5369,
    TypeTensorLayoutNV = 5370,
    TypeTensorViewNV = 5371,
    CreateTensorLayoutNV = 5372,
    TensorLayoutSetDimensionNV = 5373,
    TensorLayoutSetStrideNV = 5374,
    TensorLayoutSliceNV = 5375,
    TensorLayoutSetClampValueNV = 5376,
    CreateTensorViewNV = 5377,
    TensorViewSetDimensionNV = 5378,
    TensorViewSetStrideNV = 5379,
    DemoteToHelperInvocation = 5380,
    IsHelperInvocationEXT = 5381,
    TensorViewSetClipNV = 5382,
    TensorLayoutSetBlockSizeNV = 5384,
    CooperativeMatrixTransposeNV = 5390,
    ConvertUToImageNV = 5391,
    ConvertUToSamplerNV = 5392,
    ConvertImageToUNV = 5393,
    ConvertSamplerToUNV = 5394,
    ConvertUToSampledImageNV = 5395,
    ConvertSampledImageToUNV = 5396,
    SamplerImageAddressingModeNV = 5397,
    RawAccessChainNV = 5398,
    RayQueryGetIntersectionSpherePositionNV = 5427,
    RayQueryGetIntersectionSphereRadiusNV = 5428,
    RayQueryGetIntersectionLSSPositionsNV = 5429,
    RayQueryGetIntersectionLSSRadiiNV = 5430,
    RayQueryGetIntersectionLSSHitValueNV = 5431,
    HitObjectGetSpherePositionNV = 5432,
    HitObjectGetSphereRadiusNV = 5433,
    HitObjectGetLSSPositionsNV = 5434,
    HitObjectGetLSSRadiiNV = 5435,
    HitObjectIsSphereHitNV = 5436,
    HitObjectIsLSSHitNV = 5437,
    RayQueryIsSphereHitNV = 5438,
    RayQueryIsLSSHitNV = 5439,
    SubgroupShuffleINTEL = 5571,
    SubgroupShuffleDownINTEL = 5572,
    SubgroupShuffleUpINTEL = 5573,
    SubgroupShuffleXorINTEL = 5574,
    SubgroupBlockReadINTEL = 5575,
    SubgroupBlockWriteINTEL = 5576,
    SubgroupImageBlockReadINTEL = 5577,
    SubgroupImageBlockWriteINTEL = 5578,
    SubgroupImageMediaBlockReadINTEL = 5580,
    SubgroupImageMediaBlockWriteINTEL = 5581,
    UCountLeadingZerosINTEL = 5585,
    UCountTrailingZerosINTEL = 5586,
    AbsISubINTEL = 5587,
    AbsUSubINTEL = 5588,
    IAddSatINTEL = 5589,
    UAddSatINTEL = 5590,
    IAverageINTEL = 5591,
    UAverageINTEL = 5592,
    IAverageRoundedINTEL = 5593,
    UAverageRoundedINTEL = 5594,
    ISubSatINTEL = 5595,
    USubSatINTEL = 5596,
    IMul32x16INTEL = 5597,
    UMul32x16INTEL = 5598,
    ConstantFunctionPointerINTEL = 5600,
    FunctionPointerCallINTEL = 5601,
    AsmTargetINTEL = 5609,
    AsmINTEL = 5610,
    AsmCallINTEL = 5611,
    AtomicFMinEXT = 5614,
    AtomicFMaxEXT = 5615,
    AssumeTrueKHR = 5630,
    ExpectKHR = 5631,
    DecorateString = 5632,
    MemberDecorateString = 5633,
    VmeImageINTEL = 5699,
    TypeVmeImageINTEL = 5700,
    TypeAvcImePayloadINTEL = 5701,
    TypeAvcRefPayloadINTEL = 5702,
    TypeAvcSicPayloadINTEL = 5703,
    TypeAvcMcePayloadINTEL = 5704,
    TypeAvcMceResultINTEL = 5705,
    TypeAvcImeResultINTEL = 5706,
    TypeAvcImeResultSingleReferenceStreamoutINTEL = 5707,
    TypeAvcImeResultDualReferenceStreamoutINTEL = 5708,
    TypeAvcImeSingleReferenceStreaminINTEL = 5709,
    TypeAvcImeDualReferenceStreaminINTEL = 5710,
    TypeAvcRefResultINTEL = 5711,
    TypeAvcSicResultINTEL = 5712,
    SubgroupAvcMceGetDefaultInterBaseMultiReferencePenaltyINTEL = 5713,
    SubgroupAvcMceSetInterBaseMultiReferencePenaltyINTEL = 5714,
    SubgroupAvcMceGetDefaultInterShapePenaltyINTEL = 5715,
    SubgroupAvcMceSetInterShapePenaltyINTEL = 5716,
    SubgroupAvcMceGetDefaultInterDirectionPenaltyINTEL = 5717,
    SubgroupAvcMceSetInterDirectionPenaltyINTEL = 5718,
    SubgroupAvcMceGetDefaultIntraLumaShapePenaltyINTEL = 5719,
    SubgroupAvcMceGetDefaultInterMotionVectorCostTableINTEL = 5720,
    SubgroupAvcMceGetDefaultHighPenaltyCostTableINTEL = 5721,
    SubgroupAvcMceGetDefaultMediumPenaltyCostTableINTEL = 5722,
    SubgroupAvcMceGetDefaultLowPenaltyCostTableINTEL = 5723,
    SubgroupAvcMceSetMotionVectorCostFunctionINTEL = 5724,
    SubgroupAvcMceGetDefaultIntraLumaModePenaltyINTEL = 5725,
    SubgroupAvcMceGetDefaultNonDcLumaIntraPenaltyINTEL = 5726,
    SubgroupAvcMceGetDefaultIntraChromaModeBasePenaltyINTEL = 5727,
    SubgroupAvcMceSetAcOnlyHaarINTEL = 5728,
    SubgroupAvcMceSetSourceInterlacedFieldPolarityINTEL = 5729,
    SubgroupAvcMceSetSingleReferenceInterlacedFieldPolarityINTEL = 5730,
    SubgroupAvcMceSetDualReferenceInterlacedFieldPolaritiesINTEL = 5731,
    SubgroupAvcMceConvertToImePayloadINTEL = 5732,
    SubgroupAvcMceConvertToImeResultINTEL = 5733,
    SubgroupAvcMceConvertToRefPayloadINTEL = 5734,
    SubgroupAvcMceConvertToRefResultINTEL = 5735,
    SubgroupAvcMceConvertToSicPayloadINTEL = 5736,
    SubgroupAvcMceConvertToSicResultINTEL = 5737,
    SubgroupAvcMceGetMotionVectorsINTEL = 5738,
    SubgroupAvcMceGetInterDistortionsINTEL = 5739,
    SubgroupAvcMceGetBestInterDistortionsINTEL = 5740,
    SubgroupAvcMceGetInterMajorShapeINTEL = 5741,
    SubgroupAvcMceGetInterMinorShapeINTEL = 5742,
    SubgroupAvcMceGetInterDirectionsINTEL = 5743,
    SubgroupAvcMceGetInterMotionVectorCountINTEL = 5744,
    SubgroupAvcMceGetInterReferenceIdsINTEL = 5745,
    SubgroupAvcMceGetInterReferenceInterlacedFieldPolaritiesINTEL = 5746,
    SubgroupAvcImeInitializeINTEL = 5747,
    SubgroupAvcImeSetSingleReferenceINTEL = 5748,
    SubgroupAvcImeSetDualReferenceINTEL = 5749,
    SubgroupAvcImeRefWindowSizeINTEL = 5750,
    SubgroupAvcImeAdjustRefOffsetINTEL = 5751,
    SubgroupAvcImeConvertToMcePayloadINTEL = 5752,
    SubgroupAvcImeSetMaxMotionVectorCountINTEL = 5753,
    SubgroupAvcImeSetUnidirectionalMixDisableINTEL = 5754,
    SubgroupAvcImeSetEarlySearchTerminationThresholdINTEL = 5755,
    SubgroupAvcImeSetWeightedSadINTEL = 5756,
    SubgroupAvcImeEvaluateWithSingleReferenceINTEL = 5757,
    SubgroupAvcImeEvaluateWithDualReferenceINTEL = 5758,
    SubgroupAvcImeEvaluateWithSingleReferenceStreaminINTEL = 5759,
    SubgroupAvcImeEvaluateWithDualReferenceStreaminINTEL = 5760,
    SubgroupAvcImeEvaluateWithSingleReferenceStreamoutINTEL = 5761,
    SubgroupAvcImeEvaluateWithDualReferenceStreamoutINTEL = 5762,
    SubgroupAvcImeEvaluateWithSingleReferenceStreaminoutINTEL = 5763,
    SubgroupAvcImeEvaluateWithDualReferenceStreaminoutINTEL = 5764,
    SubgroupAvcImeConvertToMceResultINTEL = 5765,
    SubgroupAvcImeGetSingleReferenceStreaminINTEL = 5766,
    SubgroupAvcImeGetDualReferenceStreaminINTEL = 5767,
    SubgroupAvcImeStripSingleReferenceStreamoutINTEL = 5768,
    SubgroupAvcImeStripDualReferenceStreamoutINTEL = 5769,
    SubgroupAvcImeGetStreamoutSingleReferenceMajorShapeMotionVectorsINTEL = 5770,
    SubgroupAvcImeGetStreamoutSingleReferenceMajorShapeDistortionsINTEL = 5771,
    SubgroupAvcImeGetStreamoutSingleReferenceMajorShapeReferenceIdsINTEL = 5772,
    SubgroupAvcImeGetStreamoutDualReferenceMajorShapeMotionVectorsINTEL = 5773,
    SubgroupAvcImeGetStreamoutDualReferenceMajorShapeDistortionsINTEL = 5774,
    SubgroupAvcImeGetStreamoutDualReferenceMajorShapeReferenceIdsINTEL = 5775,
    SubgroupAvcImeGetBorderReachedINTEL = 5776,
    SubgroupAvcImeGetTruncatedSearchIndicationINTEL = 5777,
    SubgroupAvcImeGetUnidirectionalEarlySearchTerminationINTEL = 5778,
    SubgroupAvcImeGetWeightingPatternMinimumMotionVectorINTEL = 5779,
    SubgroupAvcImeGetWeightingPatternMinimumDistortionINTEL = 5780,
    SubgroupAvcFmeInitializeINTEL = 5781,
    SubgroupAvcBmeInitializeINTEL = 5782,
    SubgroupAvcRefConvertToMcePayloadINTEL = 5783,
    SubgroupAvcRefSetBidirectionalMixDisableINTEL = 5784,
    SubgroupAvcRefSetBilinearFilterEnableINTEL = 5785,
    SubgroupAvcRefEvaluateWithSingleReferenceINTEL = 5786,
    SubgroupAvcRefEvaluateWithDualReferenceINTEL = 5787,
    SubgroupAvcRefEvaluateWithMultiReferenceINTEL = 5788,
    SubgroupAvcRefEvaluateWithMultiReferenceInterlacedINTEL = 5789,
    SubgroupAvcRefConvertToMceResultINTEL = 5790,
    SubgroupAvcSicInitializeINTEL = 5791,
    SubgroupAvcSicConfigureSkcINTEL = 5792,
    SubgroupAvcSicConfigureIpeLumaINTEL = 5793,
    SubgroupAvcSicConfigureIpeLumaChromaINTEL = 5794,
    SubgroupAvcSicGetMotionVectorMaskINTEL = 5795,
    SubgroupAvcSicConvertToMcePayloadINTEL = 5796,
    SubgroupAvcSicSetIntraLumaShapePenaltyINTEL = 5797,
    SubgroupAvcSicSetIntraLumaModeCostFunctionINTEL = 5798,
    SubgroupAvcSicSetIntraChromaModeCostFunctionINTEL = 5799,
    SubgroupAvcSicSetBilinearFilterEnableINTEL = 5800,
    SubgroupAvcSicSetSkcForwardTransformEnableINTEL = 5801,
    SubgroupAvcSicSetBlockBasedRawSkipSadINTEL = 5802,
    SubgroupAvcSicEvaluateIpeINTEL = 5803,
    SubgroupAvcSicEvaluateWithSingleReferenceINTEL = 5804,
    SubgroupAvcSicEvaluateWithDualReferenceINTEL = 5805,
    SubgroupAvcSicEvaluateWithMultiReferenceINTEL = 5806,
    SubgroupAvcSicEvaluateWithMultiReferenceInterlacedINTEL = 5807,
    SubgroupAvcSicConvertToMceResultINTEL = 5808,
    SubgroupAvcSicGetIpeLumaShapeINTEL = 5809,
    SubgroupAvcSicGetBestIpeLumaDistortionINTEL = 5810,
    SubgroupAvcSicGetBestIpeChromaDistortionINTEL = 5811,
    SubgroupAvcSicGetPackedIpeLumaModesINTEL = 5812,
    SubgroupAvcSicGetIpeChromaModeINTEL = 5813,
    SubgroupAvcSicGetPackedSkcLumaCountThresholdINTEL = 5814,
    SubgroupAvcSicGetPackedSkcLumaSumThresholdINTEL = 5815,
    SubgroupAvcSicGetInterRawSadsINTEL = 5816,
    VariableLengthArrayINTEL = 5818,
    SaveMemoryINTEL = 5819,
    RestoreMemoryINTEL = 5820,
    ArbitraryFloatSinCosPiALTERA = 5840,
    ArbitraryFloatCastALTERA = 5841,
    ArbitraryFloatCastFromIntALTERA = 5842,
    ArbitraryFloatCastToIntALTERA = 5843,
    ArbitraryFloatAddALTERA = 5846,
    ArbitraryFloatSubALTERA = 5847,
    ArbitraryFloatMulALTERA = 5848,
    ArbitraryFloatDivALTERA = 5849,
    ArbitraryFloatGTALTERA = 5850,
    ArbitraryFloatGEALTERA = 5851,
    ArbitraryFloatLTALTERA = 5852,
    ArbitraryFloatLEALTERA = 5853,
    ArbitraryFloatEQALTERA = 5854,
    ArbitraryFloatRecipALTERA = 5855,
    ArbitraryFloatRSqrtALTERA = 5856,
    ArbitraryFloatCbrtALTERA = 5857,
    ArbitraryFloatHypotALTERA = 5858,
    ArbitraryFloatSqrtALTERA = 5859,
    ArbitraryFloatLogINTEL = 5860,
    ArbitraryFloatLog2INTEL = 5861,
    ArbitraryFloatLog10INTEL = 5862,
    ArbitraryFloatLog1pINTEL = 5863,
    ArbitraryFloatExpINTEL = 5864,
    ArbitraryFloatExp2INTEL = 5865,
    ArbitraryFloatExp10INTEL = 5866,
    ArbitraryFloatExpm1INTEL = 5867,
    ArbitraryFloatSinINTEL = 5868,
    ArbitraryFloatCosINTEL = 5869,
    ArbitraryFloatSinCosINTEL = 5870,
    ArbitraryFloatSinPiINTEL = 5871,
    ArbitraryFloatCosPiINTEL = 5872,
    ArbitraryFloatASinINTEL = 5873,
    ArbitraryFloatASinPiINTEL = 5874,
    ArbitraryFloatACosINTEL = 5875,
    ArbitraryFloatACosPiINTEL = 5876,
    ArbitraryFloatATanINTEL = 5877,
    ArbitraryFloatATanPiINTEL = 5878,
    ArbitraryFloatATan2INTEL = 5879,
    ArbitraryFloatPowINTEL = 5880,
    ArbitraryFloatPowRINTEL = 5881,
    ArbitraryFloatPowNINTEL = 5882,
    LoopControlINTEL = 5887,
    AliasDomainDeclINTEL = 5911,
    AliasScopeDeclINTEL = 5912,
    AliasScopeListDeclINTEL = 5913,
    FixedSqrtALTERA = 5923,
    FixedRecipALTERA = 5924,
    FixedRsqrtALTERA = 5925,
    FixedSinALTERA = 5926,
    FixedCosALTERA = 5927,
    FixedSinCosALTERA = 5928,
    FixedSinPiALTERA = 5929,
    FixedCosPiALTERA = 5930,
    FixedSinCosPiALTERA = 5931,
    FixedLogALTERA = 5932,
    FixedExpALTERA = 5933,
    PtrCastToCrossWorkgroupALTERA = 5934,
    CrossWorkgroupCastToPtrALTERA = 5938,
    ReadPipeBlockingALTERA = 5946,
    WritePipeBlockingALTERA = 5947,
    FPGARegALTERA = 5949,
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
    AtomicFAddEXT = 6035,
    TypeBufferSurfaceINTEL = 6086,
    TypeStructContinuedINTEL = 6090,
    ConstantCompositeContinuedINTEL = 6091,
    SpecConstantCompositeContinuedINTEL = 6092,
    CompositeConstructContinuedINTEL = 6096,
    ConvertFToBF16INTEL = 6116,
    ConvertBF16ToFINTEL = 6117,
    ControlBarrierArriveINTEL = 6142,
    ControlBarrierWaitINTEL = 6143,
    ArithmeticFenceEXT = 6145,
    TaskSequenceCreateALTERA = 6163,
    TaskSequenceAsyncALTERA = 6164,
    TaskSequenceGetALTERA = 6165,
    TaskSequenceReleaseALTERA = 6166,
    TypeTaskSequenceALTERA = 6199,
    SubgroupBlockPrefetchINTEL = 6221,
    Subgroup2DBlockLoadINTEL = 6231,
    Subgroup2DBlockLoadTransformINTEL = 6232,
    Subgroup2DBlockLoadTransposeINTEL = 6233,
    Subgroup2DBlockPrefetchINTEL = 6234,
    Subgroup2DBlockStoreINTEL = 6235,
    SubgroupMatrixMultiplyAccumulateINTEL = 6237,
    BitwiseFunctionINTEL = 6242,
    UntypedVariableLengthArrayINTEL = 6244,
    ConditionalExtensionINTEL = 6248,
    ConditionalEntryPointINTEL = 6249,
    ConditionalCapabilityINTEL = 6250,
    SpecConstantTargetINTEL = 6251,
    SpecConstantArchitectureINTEL = 6252,
    SpecConstantCapabilitiesINTEL = 6253,
    ConditionalCopyObjectINTEL = 6254,
    GroupIMulKHR = 6401,
    GroupFMulKHR = 6402,
    GroupBitwiseAndKHR = 6403,
    GroupBitwiseOrKHR = 6404,
    GroupBitwiseXorKHR = 6405,
    GroupLogicalAndKHR = 6406,
    GroupLogicalOrKHR = 6407,
    GroupLogicalXorKHR = 6408,
    RoundFToTF32INTEL = 6426,
    MaskedGatherINTEL = 6428,
    MaskedScatterINTEL = 6429,
    ConvertHandleToImageINTEL = 6529,
    ConvertHandleToSamplerINTEL = 6530,
    ConvertHandleToSampledImageINTEL = 6531
}

export fn opToU32(v: Op): u32;
export fn opFromU32(n: u32): Op?;
export fn opName(v: Op): &[]u8;
export fn opFromStr(s: &[]u8): Op?;
export class OpAlias {
}

export enum ArmMotionEngine100Op {
    MIN_SAD = 0,
    MIN_SAD_COST = 1,
    RAW_SAD = 2
}

export fn armMotionEngine100OpToU32(v: ArmMotionEngine100Op): u32;
export fn armMotionEngine100OpFromU32(n: u32): ArmMotionEngine100Op?;
export fn armMotionEngine100OpName(v: ArmMotionEngine100Op): &[]u8;
export fn armMotionEngine100OpFromStr(s: &[]u8): ArmMotionEngine100Op?;
export enum DebuginfoOp {
    DebugInfoNone = 0,
    DebugCompilationUnit = 1,
    DebugTypeBasic = 2,
    DebugTypePointer = 3,
    DebugTypeQualifier = 4,
    DebugTypeArray = 5,
    DebugTypeVector = 6,
    DebugTypedef = 7,
    DebugTypeFunction = 8,
    DebugTypeEnum = 9,
    DebugTypeComposite = 10,
    DebugTypeMember = 11,
    DebugTypeInheritance = 12,
    DebugTypePtrToMember = 13,
    DebugTypeTemplate = 14,
    DebugTypeTemplateParameter = 15,
    DebugTypeTemplateTemplateParameter = 16,
    DebugTypeTemplateParameterPack = 17,
    DebugGlobalVariable = 18,
    DebugFunctionDeclaration = 19,
    DebugFunction = 20,
    DebugLexicalBlock = 21,
    DebugLexicalBlockDiscriminator = 22,
    DebugScope = 23,
    DebugNoScope = 24,
    DebugInlinedAt = 25,
    DebugLocalVariable = 26,
    DebugInlinedVariable = 27,
    DebugDeclare = 28,
    DebugValue = 29,
    DebugOperation = 30,
    DebugExpression = 31,
    DebugMacroDef = 32,
    DebugMacroUndef = 33
}

export fn debuginfoOpToU32(v: DebuginfoOp): u32;
export fn debuginfoOpFromU32(n: u32): DebuginfoOp?;
export fn debuginfoOpName(v: DebuginfoOp): &[]u8;
export fn debuginfoOpFromStr(s: &[]u8): DebuginfoOp?;
export enum GlslStd450Op {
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
    IMix = 47,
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
    NClamp = 81
}

export fn glslStd450OpToU32(v: GlslStd450Op): u32;
export fn glslStd450OpFromU32(n: u32): GlslStd450Op?;
export fn glslStd450OpName(v: GlslStd450Op): &[]u8;
export fn glslStd450OpFromStr(s: &[]u8): GlslStd450Op?;
export enum NonsemanticClspvreflectionOp {
    Kernel = 1,
    ArgumentInfo = 2,
    ArgumentStorageBuffer = 3,
    ArgumentUniform = 4,
    ArgumentPodStorageBuffer = 5,
    ArgumentPodUniform = 6,
    ArgumentPodPushConstant = 7,
    ArgumentSampledImage = 8,
    ArgumentStorageImage = 9,
    ArgumentSampler = 10,
    ArgumentWorkgroup = 11,
    SpecConstantWorkgroupSize = 12,
    SpecConstantGlobalOffset = 13,
    SpecConstantWorkDim = 14,
    PushConstantGlobalOffset = 15,
    PushConstantEnqueuedLocalSize = 16,
    PushConstantGlobalSize = 17,
    PushConstantRegionOffset = 18,
    PushConstantNumWorkgroups = 19,
    PushConstantRegionGroupOffset = 20,
    ConstantDataStorageBuffer = 21,
    ConstantDataUniform = 22,
    LiteralSampler = 23,
    PropertyRequiredWorkgroupSize = 24,
    SpecConstantSubgroupMaxSize = 25,
    ArgumentPointerPushConstant = 26,
    ArgumentPointerUniform = 27,
    ProgramScopeVariablesStorageBuffer = 28,
    ProgramScopeVariablePointerRelocation = 29,
    ImageArgumentInfoChannelOrderPushConstant = 30,
    ImageArgumentInfoChannelDataTypePushConstant = 31,
    ImageArgumentInfoChannelOrderUniform = 32,
    ImageArgumentInfoChannelDataTypeUniform = 33,
    ArgumentStorageTexelBuffer = 34,
    ArgumentUniformTexelBuffer = 35,
    ConstantDataPointerPushConstant = 36,
    ProgramScopeVariablePointerPushConstant = 37,
    PrintfInfo = 38,
    PrintfBufferStorageBuffer = 39,
    PrintfBufferPointerPushConstant = 40,
    NormalizedSamplerMaskPushConstant = 41,
    WorkgroupVariableSize = 42
}

export fn nonsemanticClspvreflectionOpToU32(v: NonsemanticClspvreflectionOp): u32;
export fn nonsemanticClspvreflectionOpFromU32(n: u32): NonsemanticClspvreflectionOp?;
export fn nonsemanticClspvreflectionOpName(v: NonsemanticClspvreflectionOp): &[]u8;
export fn nonsemanticClspvreflectionOpFromStr(s: &[]u8): NonsemanticClspvreflectionOp?;
export enum NonsemanticDebugbreakOp {
    DebugBreak = 1
}

export fn nonsemanticDebugbreakOpToU32(v: NonsemanticDebugbreakOp): u32;
export fn nonsemanticDebugbreakOpFromU32(n: u32): NonsemanticDebugbreakOp?;
export fn nonsemanticDebugbreakOpName(v: NonsemanticDebugbreakOp): &[]u8;
export fn nonsemanticDebugbreakOpFromStr(s: &[]u8): NonsemanticDebugbreakOp?;
export enum NonsemanticDebugprintfOp {
    DebugPrintf = 1
}

export fn nonsemanticDebugprintfOpToU32(v: NonsemanticDebugprintfOp): u32;
export fn nonsemanticDebugprintfOpFromU32(n: u32): NonsemanticDebugprintfOp?;
export fn nonsemanticDebugprintfOpName(v: NonsemanticDebugprintfOp): &[]u8;
export fn nonsemanticDebugprintfOpFromStr(s: &[]u8): NonsemanticDebugprintfOp?;
export enum NonsemanticShaderDebuginfo100Op {
    DebugInfoNone = 0,
    DebugCompilationUnit = 1,
    DebugTypeBasic = 2,
    DebugTypePointer = 3,
    DebugTypeQualifier = 4,
    DebugTypeArray = 5,
    DebugTypeVector = 6,
    DebugTypedef = 7,
    DebugTypeFunction = 8,
    DebugTypeEnum = 9,
    DebugTypeComposite = 10,
    DebugTypeMember = 11,
    DebugTypeInheritance = 12,
    DebugTypePtrToMember = 13,
    DebugTypeTemplate = 14,
    DebugTypeTemplateParameter = 15,
    DebugTypeTemplateTemplateParameter = 16,
    DebugTypeTemplateParameterPack = 17,
    DebugGlobalVariable = 18,
    DebugFunctionDeclaration = 19,
    DebugFunction = 20,
    DebugLexicalBlock = 21,
    DebugLexicalBlockDiscriminator = 22,
    DebugScope = 23,
    DebugNoScope = 24,
    DebugInlinedAt = 25,
    DebugLocalVariable = 26,
    DebugInlinedVariable = 27,
    DebugDeclare = 28,
    DebugValue = 29,
    DebugOperation = 30,
    DebugExpression = 31,
    DebugMacroDef = 32,
    DebugMacroUndef = 33,
    DebugImportedEntity = 34,
    DebugSource = 35,
    DebugFunctionDefinition = 101,
    DebugSourceContinued = 102,
    DebugLine = 103,
    DebugNoLine = 104,
    DebugBuildIdentifier = 105,
    DebugStoragePath = 106,
    DebugEntryPoint = 107,
    DebugTypeMatrix = 108
}

export fn nonsemanticShaderDebuginfo100OpToU32(v: NonsemanticShaderDebuginfo100Op): u32;
export fn nonsemanticShaderDebuginfo100OpFromU32(n: u32): NonsemanticShaderDebuginfo100Op?;
export fn nonsemanticShaderDebuginfo100OpName(v: NonsemanticShaderDebuginfo100Op): &[]u8;
export fn nonsemanticShaderDebuginfo100OpFromStr(s: &[]u8): NonsemanticShaderDebuginfo100Op?;
export enum NonsemanticVkspreflectionOp {
    Configuration = 1,
    StartCounter = 2,
    StopCounter = 3,
    PushConstants = 4,
    SpecializationMapEntry = 5,
    DescriptorSetBuffer = 6,
    DescriptorSetImage = 7,
    DescriptorSetSampler = 8
}

export fn nonsemanticVkspreflectionOpToU32(v: NonsemanticVkspreflectionOp): u32;
export fn nonsemanticVkspreflectionOpFromU32(n: u32): NonsemanticVkspreflectionOp?;
export fn nonsemanticVkspreflectionOpName(v: NonsemanticVkspreflectionOp): &[]u8;
export fn nonsemanticVkspreflectionOpFromStr(s: &[]u8): NonsemanticVkspreflectionOp?;
export enum OpenclDebuginfo100Op {
    DebugInfoNone = 0,
    DebugCompilationUnit = 1,
    DebugTypeBasic = 2,
    DebugTypePointer = 3,
    DebugTypeQualifier = 4,
    DebugTypeArray = 5,
    DebugTypeVector = 6,
    DebugTypedef = 7,
    DebugTypeFunction = 8,
    DebugTypeEnum = 9,
    DebugTypeComposite = 10,
    DebugTypeMember = 11,
    DebugTypeInheritance = 12,
    DebugTypePtrToMember = 13,
    DebugTypeTemplate = 14,
    DebugTypeTemplateParameter = 15,
    DebugTypeTemplateTemplateParameter = 16,
    DebugTypeTemplateParameterPack = 17,
    DebugGlobalVariable = 18,
    DebugFunctionDeclaration = 19,
    DebugFunction = 20,
    DebugLexicalBlock = 21,
    DebugLexicalBlockDiscriminator = 22,
    DebugScope = 23,
    DebugNoScope = 24,
    DebugInlinedAt = 25,
    DebugLocalVariable = 26,
    DebugInlinedVariable = 27,
    DebugDeclare = 28,
    DebugValue = 29,
    DebugOperation = 30,
    DebugExpression = 31,
    DebugMacroDef = 32,
    DebugMacroUndef = 33,
    DebugImportedEntity = 34,
    DebugSource = 35,
    DebugModuleINTEL = 36
}

export fn openclDebuginfo100OpToU32(v: OpenclDebuginfo100Op): u32;
export fn openclDebuginfo100OpFromU32(n: u32): OpenclDebuginfo100Op?;
export fn openclDebuginfo100OpName(v: OpenclDebuginfo100Op): &[]u8;
export fn openclDebuginfo100OpFromStr(s: &[]u8): OpenclDebuginfo100Op?;
export enum OpenclStd100Op {
    acos = 0,
    acosh = 1,
    acospi = 2,
    asin = 3,
    asinh = 4,
    asinpi = 5,
    atan = 6,
    atan2 = 7,
    atanh = 8,
    atanpi = 9,
    atan2pi = 10,
    cbrt = 11,
    ceil = 12,
    copysign = 13,
    cos = 14,
    cosh = 15,
    cospi = 16,
    erfc = 17,
    erf = 18,
    exp = 19,
    exp2 = 20,
    exp10 = 21,
    expm1 = 22,
    fabs = 23,
    fdim = 24,
    floor = 25,
    fma = 26,
    fmax = 27,
    fmin = 28,
    fmod = 29,
    fract = 30,
    frexp = 31,
    hypot = 32,
    ilogb = 33,
    ldexp = 34,
    lgamma = 35,
    lgamma_r = 36,
    log = 37,
    log2 = 38,
    log10 = 39,
    log1p = 40,
    logb = 41,
    mad = 42,
    maxmag = 43,
    minmag = 44,
    modf = 45,
    nan = 46,
    nextafter = 47,
    pow = 48,
    pown = 49,
    powr = 50,
    remainder = 51,
    remquo = 52,
    rint = 53,
    rootn = 54,
    round = 55,
    rsqrt = 56,
    sin = 57,
    sincos = 58,
    sinh = 59,
    sinpi = 60,
    sqrt = 61,
    tan = 62,
    tanh = 63,
    tanpi = 64,
    tgamma = 65,
    trunc = 66,
    half_cos = 67,
    half_divide = 68,
    half_exp = 69,
    half_exp2 = 70,
    half_exp10 = 71,
    half_log = 72,
    half_log2 = 73,
    half_log10 = 74,
    half_powr = 75,
    half_recip = 76,
    half_rsqrt = 77,
    half_sin = 78,
    half_sqrt = 79,
    half_tan = 80,
    native_cos = 81,
    native_divide = 82,
    native_exp = 83,
    native_exp2 = 84,
    native_exp10 = 85,
    native_log = 86,
    native_log2 = 87,
    native_log10 = 88,
    native_powr = 89,
    native_recip = 90,
    native_rsqrt = 91,
    native_sin = 92,
    native_sqrt = 93,
    native_tan = 94,
    fclamp = 95,
    degrees = 96,
    fmax_common = 97,
    fmin_common = 98,
    mix = 99,
    radians = 100,
    step = 101,
    smoothstep = 102,
    sign = 103,
    cross = 104,
    distance = 105,
    length = 106,
    normalize = 107,
    fast_distance = 108,
    fast_length = 109,
    fast_normalize = 110,
    s_abs = 141,
    s_abs_diff = 142,
    s_add_sat = 143,
    u_add_sat = 144,
    s_hadd = 145,
    u_hadd = 146,
    s_rhadd = 147,
    u_rhadd = 148,
    s_clamp = 149,
    u_clamp = 150,
    clz = 151,
    ctz = 152,
    s_mad_hi = 153,
    u_mad_sat = 154,
    s_mad_sat = 155,
    s_max = 156,
    u_max = 157,
    s_min = 158,
    u_min = 159,
    s_mul_hi = 160,
    rotate = 161,
    s_sub_sat = 162,
    u_sub_sat = 163,
    u_upsample = 164,
    s_upsample = 165,
    popcount = 166,
    s_mad24 = 167,
    u_mad24 = 168,
    s_mul24 = 169,
    u_mul24 = 170,
    vloadn = 171,
    vstoren = 172,
    vload_half = 173,
    vload_halfn = 174,
    vstore_half = 175,
    vstore_half_r = 176,
    vstore_halfn = 177,
    vstore_halfn_r = 178,
    vloada_halfn = 179,
    vstorea_halfn = 180,
    vstorea_halfn_r = 181,
    shuffle = 182,
    shuffle2 = 183,
    printf = 184,
    prefetch = 185,
    bitselect = 186,
    select = 187,
    u_abs = 201,
    u_abs_diff = 202,
    u_mul_hi = 203,
    u_mad_hi = 204
}

export fn openclStd100OpToU32(v: OpenclStd100Op): u32;
export fn openclStd100OpFromU32(n: u32): OpenclStd100Op?;
export fn openclStd100OpName(v: OpenclStd100Op): &[]u8;
export fn openclStd100OpFromStr(s: &[]u8): OpenclStd100Op?;
export enum SpvAmdGcnShaderOp {
    CubeFaceIndexAMD = 1,
    CubeFaceCoordAMD = 2,
    TimeAMD = 3
}

export fn spvAmdGcnShaderOpToU32(v: SpvAmdGcnShaderOp): u32;
export fn spvAmdGcnShaderOpFromU32(n: u32): SpvAmdGcnShaderOp?;
export fn spvAmdGcnShaderOpName(v: SpvAmdGcnShaderOp): &[]u8;
export fn spvAmdGcnShaderOpFromStr(s: &[]u8): SpvAmdGcnShaderOp?;
export enum SpvAmdShaderBallotOp {
    SwizzleInvocationsAMD = 1,
    SwizzleInvocationsMaskedAMD = 2,
    WriteInvocationAMD = 3,
    MbcntAMD = 4
}

export fn spvAmdShaderBallotOpToU32(v: SpvAmdShaderBallotOp): u32;
export fn spvAmdShaderBallotOpFromU32(n: u32): SpvAmdShaderBallotOp?;
export fn spvAmdShaderBallotOpName(v: SpvAmdShaderBallotOp): &[]u8;
export fn spvAmdShaderBallotOpFromStr(s: &[]u8): SpvAmdShaderBallotOp?;
export enum SpvAmdShaderExplicitVertexParameterOp {
    InterpolateAtVertexAMD = 1
}

export fn spvAmdShaderExplicitVertexParameterOpToU32(v: SpvAmdShaderExplicitVertexParameterOp): u32;
export fn spvAmdShaderExplicitVertexParameterOpFromU32(n: u32): SpvAmdShaderExplicitVertexParameterOp?;
export fn spvAmdShaderExplicitVertexParameterOpName(v: SpvAmdShaderExplicitVertexParameterOp): &[]u8;
export fn spvAmdShaderExplicitVertexParameterOpFromStr(s: &[]u8): SpvAmdShaderExplicitVertexParameterOp?;
export enum SpvAmdShaderTrinaryMinmaxOp {
    FMin3AMD = 1,
    UMin3AMD = 2,
    SMin3AMD = 3,
    FMax3AMD = 4,
    UMax3AMD = 5,
    SMax3AMD = 6,
    FMid3AMD = 7,
    UMid3AMD = 8,
    SMid3AMD = 9
}

export fn spvAmdShaderTrinaryMinmaxOpToU32(v: SpvAmdShaderTrinaryMinmaxOp): u32;
export fn spvAmdShaderTrinaryMinmaxOpFromU32(n: u32): SpvAmdShaderTrinaryMinmaxOp?;
export fn spvAmdShaderTrinaryMinmaxOpName(v: SpvAmdShaderTrinaryMinmaxOp): &[]u8;
export fn spvAmdShaderTrinaryMinmaxOpFromStr(s: &[]u8): SpvAmdShaderTrinaryMinmaxOp?;
export enum Tosa0010001Op {
    ARGMAX = 0,
    AVG_POOL2D = 1,
    CONV2D = 2,
    CONV3D = 3,
    DEPTHWISE_CONV2D = 4,
    FFT2D = 5,
    MATMUL = 6,
    MAX_POOL2D = 7,
    RFFT2D = 8,
    TRANSPOSE_CONV2D = 9,
    CLAMP = 10,
    ERF = 11,
    SIGMOID = 12,
    TANH = 13,
    ADD = 14,
    ARITHMETIC_RIGHT_SHIFT = 15,
    BITWISE_AND = 16,
    BITWISE_OR = 17,
    BITWISE_XOR = 18,
    INTDIV = 19,
    LOGICAL_AND = 20,
    LOGICAL_LEFT_SHIFT = 21,
    LOGICAL_RIGHT_SHIFT = 22,
    LOGICAL_OR = 23,
    LOGICAL_XOR = 24,
    MAXIMUM = 25,
    MINIMUM = 26,
    MUL = 27,
    POW = 28,
    SUB = 29,
    TABLE = 30,
    ABS = 31,
    BITWISE_NOT = 32,
    CEIL = 33,
    CLZ = 34,
    COS = 35,
    EXP = 36,
    FLOOR = 37,
    LOG = 38,
    LOGICAL_NOT = 39,
    NEGATE = 40,
    RECIPROCAL = 41,
    RSQRT = 42,
    SIN = 43,
    SELECT = 44,
    EQUAL = 45,
    GREATER = 46,
    GREATER_EQUAL = 47,
    REDUCE_ALL = 48,
    REDUCE_ANY = 49,
    REDUCE_MAX = 50,
    REDUCE_MIN = 51,
    REDUCE_PRODUCT = 52,
    REDUCE_SUM = 53,
    CONCAT = 54,
    PAD = 55,
    RESHAPE = 56,
    REVERSE = 57,
    SLICE = 58,
    TILE = 59,
    TRANSPOSE = 60,
    GATHER = 61,
    SCATTER = 62,
    RESIZE = 63,
    CAST = 64,
    RESCALE = 65
}

export fn tosa0010001OpToU32(v: Tosa0010001Op): u32;
export fn tosa0010001OpFromU32(n: u32): Tosa0010001Op?;
export fn tosa0010001OpName(v: Tosa0010001Op): &[]u8;
export fn tosa0010001OpFromStr(s: &[]u8): Tosa0010001Op?;
