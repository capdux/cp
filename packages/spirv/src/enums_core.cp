// packages/spirv/src/enums_core.cp — SPIR-V Enumerations & Conversion Helpers

const std = @import("std");

pub enum SourceLanguage: u32 {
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
    Rust = 13,
}

pub fn sourceLanguageToU32(v: SourceLanguage): u32 {
    return @intFromEnum(v);
}

pub fn sourceLanguageFromU32(n: u32): (SourceLanguage)? {
    switch (n) {
        0...13 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn sourceLanguageName(v: SourceLanguage): []const u8 {
    return @tagName(v);
}

pub fn sourceLanguageFromStr(s: []const u8): (SourceLanguage)? {
    return std.meta.stringToEnum(SourceLanguage, s);
}

pub enum ExecutionModel: u32 {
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
}

pub fn executionModelToU32(v: ExecutionModel): u32 {
    return @intFromEnum(v);
}

pub fn executionModelFromU32(n: u32): (ExecutionModel)? {
    switch (n) {
        0...6 => return @enumFromInt(n),
        5267...5268 => return @enumFromInt(n),
        5313...5318 => return @enumFromInt(n),
        5364...5365 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn executionModelName(v: ExecutionModel): []const u8 {
    return @tagName(v);
}

pub fn executionModelFromStr(s: []const u8): (ExecutionModel)? {
    return std.meta.stringToEnum(ExecutionModel, s);
}

pub struct ExecutionModelAlias {
    pub const RayGenerationNV: ExecutionModel = ExecutionModel.RayGenerationKHR;
    pub const IntersectionNV: ExecutionModel = ExecutionModel.IntersectionKHR;
    pub const AnyHitNV: ExecutionModel = ExecutionModel.AnyHitKHR;
    pub const ClosestHitNV: ExecutionModel = ExecutionModel.ClosestHitKHR;
    pub const MissNV: ExecutionModel = ExecutionModel.MissKHR;
    pub const CallableNV: ExecutionModel = ExecutionModel.CallableKHR;
}

pub enum AddressingModel: u32 {
    Logical = 0,
    Physical32 = 1,
    Physical64 = 2,
    PhysicalStorageBuffer64 = 5348,
}

pub fn addressingModelToU32(v: AddressingModel): u32 {
    return @intFromEnum(v);
}

pub fn addressingModelFromU32(n: u32): (AddressingModel)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        5348 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn addressingModelName(v: AddressingModel): []const u8 {
    return @tagName(v);
}

pub fn addressingModelFromStr(s: []const u8): (AddressingModel)? {
    return std.meta.stringToEnum(AddressingModel, s);
}

pub struct AddressingModelAlias {
    pub const PhysicalStorageBuffer64EXT: AddressingModel = AddressingModel.PhysicalStorageBuffer64;
}

pub enum MemoryModel: u32 {
    Simple = 0,
    GLSL450 = 1,
    OpenCL = 2,
    Vulkan = 3,
}

pub fn memoryModelToU32(v: MemoryModel): u32 {
    return @intFromEnum(v);
}

pub fn memoryModelFromU32(n: u32): (MemoryModel)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn memoryModelName(v: MemoryModel): []const u8 {
    return @tagName(v);
}

pub fn memoryModelFromStr(s: []const u8): (MemoryModel)? {
    return std.meta.stringToEnum(MemoryModel, s);
}

pub struct MemoryModelAlias {
    pub const VulkanKHR: MemoryModel = MemoryModel.Vulkan;
}

pub enum ExecutionMode: u32 {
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
    NamedMaximumRegistersINTEL = 6463,
}

pub fn executionModeToU32(v: ExecutionMode): u32 {
    return @intFromEnum(v);
}

pub fn executionModeFromU32(n: u32): (ExecutionMode)? {
    switch (n) {
        0...12 => return @enumFromInt(n),
        14...31 => return @enumFromInt(n),
        33...39 => return @enumFromInt(n),
        4169...4171 => return @enumFromInt(n),
        4421 => return @enumFromInt(n),
        4446 => return @enumFromInt(n),
        4459...4463 => return @enumFromInt(n),
        4489...4490 => return @enumFromInt(n),
        5017 => return @enumFromInt(n),
        5027 => return @enumFromInt(n),
        5069...5073 => return @enumFromInt(n),
        5077 => return @enumFromInt(n),
        5079...5084 => return @enumFromInt(n),
        5088...5089 => return @enumFromInt(n),
        5102 => return @enumFromInt(n),
        5269...5270 => return @enumFromInt(n),
        5289...5290 => return @enumFromInt(n),
        5298 => return @enumFromInt(n),
        5366...5371 => return @enumFromInt(n),
        5427 => return @enumFromInt(n),
        5618 => return @enumFromInt(n),
        5620...5623 => return @enumFromInt(n),
        5893...5896 => return @enumFromInt(n),
        5903 => return @enumFromInt(n),
        6023 => return @enumFromInt(n),
        6028 => return @enumFromInt(n),
        6154 => return @enumFromInt(n),
        6160 => return @enumFromInt(n),
        6417 => return @enumFromInt(n),
        6461...6463 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn executionModeName(v: ExecutionMode): []const u8 {
    return @tagName(v);
}

pub fn executionModeFromStr(s: []const u8): (ExecutionMode)? {
    return std.meta.stringToEnum(ExecutionMode, s);
}

pub struct ExecutionModeAlias {
    pub const OutputLinesNV: ExecutionMode = ExecutionMode.OutputLinesEXT;
    pub const OutputPrimitivesNV: ExecutionMode = ExecutionMode.OutputPrimitivesEXT;
    pub const DerivativeGroupQuadsNV: ExecutionMode = ExecutionMode.DerivativeGroupQuadsKHR;
    pub const DerivativeGroupLinearNV: ExecutionMode = ExecutionMode.DerivativeGroupLinearKHR;
    pub const OutputTrianglesNV: ExecutionMode = ExecutionMode.OutputTrianglesEXT;
}

pub enum StorageClass: u32 {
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
    HostOnlyALTERA = 5937,
}

pub fn storageClassToU32(v: StorageClass): u32 {
    return @intFromEnum(v);
}

pub fn storageClassFromU32(n: u32): (StorageClass)? {
    switch (n) {
        0...12 => return @enumFromInt(n),
        4172 => return @enumFromInt(n),
        4491 => return @enumFromInt(n),
        5068 => return @enumFromInt(n),
        5328...5329 => return @enumFromInt(n),
        5338...5339 => return @enumFromInt(n),
        5342...5343 => return @enumFromInt(n),
        5349 => return @enumFromInt(n),
        5385 => return @enumFromInt(n),
        5402 => return @enumFromInt(n),
        5411 => return @enumFromInt(n),
        5605 => return @enumFromInt(n),
        5936...5937 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn storageClassName(v: StorageClass): []const u8 {
    return @tagName(v);
}

pub fn storageClassFromStr(s: []const u8): (StorageClass)? {
    return std.meta.stringToEnum(StorageClass, s);
}

pub struct StorageClassAlias {
    pub const CallableDataNV: StorageClass = StorageClass.CallableDataKHR;
    pub const IncomingCallableDataNV: StorageClass = StorageClass.IncomingCallableDataKHR;
    pub const RayPayloadNV: StorageClass = StorageClass.RayPayloadKHR;
    pub const HitAttributeNV: StorageClass = StorageClass.HitAttributeKHR;
    pub const IncomingRayPayloadNV: StorageClass = StorageClass.IncomingRayPayloadKHR;
    pub const ShaderRecordBufferNV: StorageClass = StorageClass.ShaderRecordBufferKHR;
    pub const PhysicalStorageBufferEXT: StorageClass = StorageClass.PhysicalStorageBuffer;
    pub const DeviceOnlyINTEL: StorageClass = StorageClass.DeviceOnlyALTERA;
    pub const HostOnlyINTEL: StorageClass = StorageClass.HostOnlyALTERA;
}

pub enum Dim: u32 {
    Dim1D = 0,
    Dim2D = 1,
    Dim3D = 2,
    DimCube = 3,
    DimRect = 4,
    DimBuffer = 5,
    DimSubpassData = 6,
    DimTileImageDataEXT = 4173,
}

pub fn dimToU32(v: Dim): u32 {
    return @intFromEnum(v);
}

pub fn dimFromU32(n: u32): (Dim)? {
    switch (n) {
        0...6 => return @enumFromInt(n),
        4173 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn dimName(v: Dim): []const u8 {
    return @tagName(v);
}

pub fn dimFromStr(s: []const u8): (Dim)? {
    return std.meta.stringToEnum(Dim, s);
}

pub enum SamplerAddressingMode: u32 {
    None = 0,
    ClampToEdge = 1,
    Clamp = 2,
    Repeat = 3,
    RepeatMirrored = 4,
}

pub fn samplerAddressingModeToU32(v: SamplerAddressingMode): u32 {
    return @intFromEnum(v);
}

pub fn samplerAddressingModeFromU32(n: u32): (SamplerAddressingMode)? {
    switch (n) {
        0...4 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn samplerAddressingModeName(v: SamplerAddressingMode): []const u8 {
    return @tagName(v);
}

pub fn samplerAddressingModeFromStr(s: []const u8): (SamplerAddressingMode)? {
    return std.meta.stringToEnum(SamplerAddressingMode, s);
}

pub enum SamplerFilterMode: u32 {
    Nearest = 0,
    Linear = 1,
}

pub fn samplerFilterModeToU32(v: SamplerFilterMode): u32 {
    return @intFromEnum(v);
}

pub fn samplerFilterModeFromU32(n: u32): (SamplerFilterMode)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn samplerFilterModeName(v: SamplerFilterMode): []const u8 {
    return @tagName(v);
}

pub fn samplerFilterModeFromStr(s: []const u8): (SamplerFilterMode)? {
    return std.meta.stringToEnum(SamplerFilterMode, s);
}

pub enum ImageFormat: u32 {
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
}

pub fn imageFormatToU32(v: ImageFormat): u32 {
    return @intFromEnum(v);
}

pub fn imageFormatFromU32(n: u32): (ImageFormat)? {
    switch (n) {
        0...41 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn imageFormatName(v: ImageFormat): []const u8 {
    return @tagName(v);
}

pub fn imageFormatFromStr(s: []const u8): (ImageFormat)? {
    return std.meta.stringToEnum(ImageFormat, s);
}

pub enum ImageChannelOrder: u32 {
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
    ABGR = 19,
}

pub fn imageChannelOrderToU32(v: ImageChannelOrder): u32 {
    return @intFromEnum(v);
}

pub fn imageChannelOrderFromU32(n: u32): (ImageChannelOrder)? {
    switch (n) {
        0...19 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn imageChannelOrderName(v: ImageChannelOrder): []const u8 {
    return @tagName(v);
}

pub fn imageChannelOrderFromStr(s: []const u8): (ImageChannelOrder)? {
    return std.meta.stringToEnum(ImageChannelOrder, s);
}

pub enum ImageChannelDataType: u32 {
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
    UnormInt14X2EXT = 26,
}

pub fn imageChannelDataTypeToU32(v: ImageChannelDataType): u32 {
    return @intFromEnum(v);
}

pub fn imageChannelDataTypeFromU32(n: u32): (ImageChannelDataType)? {
    switch (n) {
        0...17 => return @enumFromInt(n),
        19...26 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn imageChannelDataTypeName(v: ImageChannelDataType): []const u8 {
    return @tagName(v);
}

pub fn imageChannelDataTypeFromStr(s: []const u8): (ImageChannelDataType)? {
    return std.meta.stringToEnum(ImageChannelDataType, s);
}

pub enum FPRoundingMode: u32 {
    RTE = 0,
    RTZ = 1,
    RTP = 2,
    RTN = 3,
}

pub fn fpRoundingModeToU32(v: FPRoundingMode): u32 {
    return @intFromEnum(v);
}

pub fn fpRoundingModeFromU32(n: u32): (FPRoundingMode)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn fpRoundingModeName(v: FPRoundingMode): []const u8 {
    return @tagName(v);
}

pub fn fpRoundingModeFromStr(s: []const u8): (FPRoundingMode)? {
    return std.meta.stringToEnum(FPRoundingMode, s);
}

pub enum FPDenormMode: u32 {
    Preserve = 0,
    FlushToZero = 1,
}

pub fn fpDenormModeToU32(v: FPDenormMode): u32 {
    return @intFromEnum(v);
}

pub fn fpDenormModeFromU32(n: u32): (FPDenormMode)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn fpDenormModeName(v: FPDenormMode): []const u8 {
    return @tagName(v);
}

pub fn fpDenormModeFromStr(s: []const u8): (FPDenormMode)? {
    return std.meta.stringToEnum(FPDenormMode, s);
}

pub enum QuantizationModes: u32 {
    TRN = 0,
    TRN_ZERO = 1,
    RND = 2,
    RND_ZERO = 3,
    RND_INF = 4,
    RND_MIN_INF = 5,
    RND_CONV = 6,
    RND_CONV_ODD = 7,
}

pub fn quantizationModesToU32(v: QuantizationModes): u32 {
    return @intFromEnum(v);
}

pub fn quantizationModesFromU32(n: u32): (QuantizationModes)? {
    switch (n) {
        0...7 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn quantizationModesName(v: QuantizationModes): []const u8 {
    return @tagName(v);
}

pub fn quantizationModesFromStr(s: []const u8): (QuantizationModes)? {
    return std.meta.stringToEnum(QuantizationModes, s);
}

pub enum FPOperationMode: u32 {
    IEEE = 0,
    ALT = 1,
}

pub fn fpOperationModeToU32(v: FPOperationMode): u32 {
    return @intFromEnum(v);
}

pub fn fpOperationModeFromU32(n: u32): (FPOperationMode)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn fpOperationModeName(v: FPOperationMode): []const u8 {
    return @tagName(v);
}

pub fn fpOperationModeFromStr(s: []const u8): (FPOperationMode)? {
    return std.meta.stringToEnum(FPOperationMode, s);
}

pub enum OverflowModes: u32 {
    WRAP = 0,
    SAT = 1,
    SAT_ZERO = 2,
    SAT_SYM = 3,
}

pub fn overflowModesToU32(v: OverflowModes): u32 {
    return @intFromEnum(v);
}

pub fn overflowModesFromU32(n: u32): (OverflowModes)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn overflowModesName(v: OverflowModes): []const u8 {
    return @tagName(v);
}

pub fn overflowModesFromStr(s: []const u8): (OverflowModes)? {
    return std.meta.stringToEnum(OverflowModes, s);
}

pub enum LinkageType: u32 {
    Export = 0,
    Import = 1,
    LinkOnceODR = 2,
}

pub fn linkageTypeToU32(v: LinkageType): u32 {
    return @intFromEnum(v);
}

pub fn linkageTypeFromU32(n: u32): (LinkageType)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn linkageTypeName(v: LinkageType): []const u8 {
    return @tagName(v);
}

pub fn linkageTypeFromStr(s: []const u8): (LinkageType)? {
    return std.meta.stringToEnum(LinkageType, s);
}

pub enum AccessQualifier: u32 {
    ReadOnly = 0,
    WriteOnly = 1,
    ReadWrite = 2,
}

pub fn accessQualifierToU32(v: AccessQualifier): u32 {
    return @intFromEnum(v);
}

pub fn accessQualifierFromU32(n: u32): (AccessQualifier)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn accessQualifierName(v: AccessQualifier): []const u8 {
    return @tagName(v);
}

pub fn accessQualifierFromStr(s: []const u8): (AccessQualifier)? {
    return std.meta.stringToEnum(AccessQualifier, s);
}

pub enum HostAccessQualifier: u32 {
    NoneINTEL = 0,
    ReadINTEL = 1,
    WriteINTEL = 2,
    ReadWriteINTEL = 3,
}

pub fn hostAccessQualifierToU32(v: HostAccessQualifier): u32 {
    return @intFromEnum(v);
}

pub fn hostAccessQualifierFromU32(n: u32): (HostAccessQualifier)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn hostAccessQualifierName(v: HostAccessQualifier): []const u8 {
    return @tagName(v);
}

pub fn hostAccessQualifierFromStr(s: []const u8): (HostAccessQualifier)? {
    return std.meta.stringToEnum(HostAccessQualifier, s);
}

pub enum FunctionParameterAttribute: u32 {
    Zext = 0,
    Sext = 1,
    ByVal = 2,
    Sret = 3,
    NoAlias = 4,
    NoCapture = 5,
    NoWrite = 6,
    NoReadWrite = 7,
    RuntimeAlignedALTERA = 5940,
}

pub fn functionParameterAttributeToU32(v: FunctionParameterAttribute): u32 {
    return @intFromEnum(v);
}

pub fn functionParameterAttributeFromU32(n: u32): (FunctionParameterAttribute)? {
    switch (n) {
        0...7 => return @enumFromInt(n),
        5940 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn functionParameterAttributeName(v: FunctionParameterAttribute): []const u8 {
    return @tagName(v);
}

pub fn functionParameterAttributeFromStr(s: []const u8): (FunctionParameterAttribute)? {
    return std.meta.stringToEnum(FunctionParameterAttribute, s);
}

pub struct FunctionParameterAttributeAlias {
    pub const RuntimeAlignedINTEL: FunctionParameterAttribute = FunctionParameterAttribute.RuntimeAlignedALTERA;
}

pub enum Decoration: u32 {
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
    CacheControlStoreINTEL = 6443,
}

pub fn decorationToU32(v: Decoration): u32 {
    return @intFromEnum(v);
}

pub fn decorationFromU32(n: u32): (Decoration)? {
    switch (n) {
        0...11 => return @enumFromInt(n),
        13...47 => return @enumFromInt(n),
        4216 => return @enumFromInt(n),
        4469...4470 => return @enumFromInt(n),
        4487...4488 => return @enumFromInt(n),
        4499 => return @enumFromInt(n),
        4999 => return @enumFromInt(n),
        5019...5020 => return @enumFromInt(n),
        5078 => return @enumFromInt(n),
        5091 => return @enumFromInt(n),
        5098...5100 => return @enumFromInt(n),
        5105 => return @enumFromInt(n),
        5124...5125 => return @enumFromInt(n),
        5248 => return @enumFromInt(n),
        5250 => return @enumFromInt(n),
        5252 => return @enumFromInt(n),
        5256 => return @enumFromInt(n),
        5271...5273 => return @enumFromInt(n),
        5285 => return @enumFromInt(n),
        5300 => return @enumFromInt(n),
        5355...5356 => return @enumFromInt(n),
        5358 => return @enumFromInt(n),
        5386 => return @enumFromInt(n),
        5389 => return @enumFromInt(n),
        5397...5401 => return @enumFromInt(n),
        5599 => return @enumFromInt(n),
        5602 => return @enumFromInt(n),
        5607...5608 => return @enumFromInt(n),
        5624...5628 => return @enumFromInt(n),
        5634...5636 => return @enumFromInt(n),
        5822...5823 => return @enumFromInt(n),
        5825...5836 => return @enumFromInt(n),
        5883...5885 => return @enumFromInt(n),
        5899...5902 => return @enumFromInt(n),
        5905 => return @enumFromInt(n),
        5907 => return @enumFromInt(n),
        5909 => return @enumFromInt(n),
        5914...5915 => return @enumFromInt(n),
        5917...5919 => return @enumFromInt(n),
        5921 => return @enumFromInt(n),
        5944 => return @enumFromInt(n),
        6080 => return @enumFromInt(n),
        6085 => return @enumFromInt(n),
        6087 => return @enumFromInt(n),
        6140 => return @enumFromInt(n),
        6151 => return @enumFromInt(n),
        6170 => return @enumFromInt(n),
        6172...6173 => return @enumFromInt(n),
        6175...6183 => return @enumFromInt(n),
        6188 => return @enumFromInt(n),
        6190...6191 => return @enumFromInt(n),
        6247 => return @enumFromInt(n),
        6442...6443 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn decorationName(v: Decoration): []const u8 {
    return @tagName(v);
}

pub fn decorationFromStr(s: []const u8): (Decoration)? {
    return std.meta.stringToEnum(Decoration, s);
}

pub struct DecorationAlias {
    pub const PerPrimitiveNV: Decoration = Decoration.PerPrimitiveEXT;
    pub const PerVertexNV: Decoration = Decoration.PerVertexKHR;
    pub const NonUniformEXT: Decoration = Decoration.NonUniform;
    pub const RestrictPointerEXT: Decoration = Decoration.RestrictPointer;
    pub const AliasedPointerEXT: Decoration = Decoration.AliasedPointer;
    pub const HlslCounterBufferGOOGLE: Decoration = Decoration.CounterBuffer;
    pub const HlslSemanticGOOGLE: Decoration = Decoration.UserSemantic;
    pub const RegisterINTEL: Decoration = Decoration.RegisterALTERA;
    pub const MemoryINTEL: Decoration = Decoration.MemoryALTERA;
    pub const NumbanksINTEL: Decoration = Decoration.NumbanksALTERA;
    pub const BankwidthINTEL: Decoration = Decoration.BankwidthALTERA;
    pub const MaxPrivateCopiesINTEL: Decoration = Decoration.MaxPrivateCopiesALTERA;
    pub const SinglepumpINTEL: Decoration = Decoration.SinglepumpALTERA;
    pub const DoublepumpINTEL: Decoration = Decoration.DoublepumpALTERA;
    pub const MaxReplicatesINTEL: Decoration = Decoration.MaxReplicatesALTERA;
    pub const SimpleDualPortINTEL: Decoration = Decoration.SimpleDualPortALTERA;
    pub const MergeINTEL: Decoration = Decoration.MergeALTERA;
    pub const BankBitsINTEL: Decoration = Decoration.BankBitsALTERA;
    pub const ForcePow2DepthINTEL: Decoration = Decoration.ForcePow2DepthALTERA;
    pub const StridesizeINTEL: Decoration = Decoration.StridesizeALTERA;
    pub const WordsizeINTEL: Decoration = Decoration.WordsizeALTERA;
    pub const TrueDualPortINTEL: Decoration = Decoration.TrueDualPortALTERA;
    pub const BurstCoalesceINTEL: Decoration = Decoration.BurstCoalesceALTERA;
    pub const CacheSizeINTEL: Decoration = Decoration.CacheSizeALTERA;
    pub const DontStaticallyCoalesceINTEL: Decoration = Decoration.DontStaticallyCoalesceALTERA;
    pub const PrefetchINTEL: Decoration = Decoration.PrefetchALTERA;
    pub const StallEnableINTEL: Decoration = Decoration.StallEnableALTERA;
    pub const FuseLoopsInFunctionINTEL: Decoration = Decoration.FuseLoopsInFunctionALTERA;
    pub const MathOpDSPModeINTEL: Decoration = Decoration.MathOpDSPModeALTERA;
    pub const InitiationIntervalINTEL: Decoration = Decoration.InitiationIntervalALTERA;
    pub const MaxConcurrencyINTEL: Decoration = Decoration.MaxConcurrencyALTERA;
    pub const PipelineEnableINTEL: Decoration = Decoration.PipelineEnableALTERA;
    pub const BufferLocationINTEL: Decoration = Decoration.BufferLocationALTERA;
    pub const IOPipeStorageINTEL: Decoration = Decoration.IOPipeStorageALTERA;
    pub const StallFreeINTEL: Decoration = Decoration.StallFreeALTERA;
    pub const LatencyControlLabelINTEL: Decoration = Decoration.LatencyControlLabelALTERA;
    pub const LatencyControlConstraintINTEL: Decoration = Decoration.LatencyControlConstraintALTERA;
    pub const ConduitKernelArgumentINTEL: Decoration = Decoration.ConduitKernelArgumentALTERA;
    pub const RegisterMapKernelArgumentINTEL: Decoration = Decoration.RegisterMapKernelArgumentALTERA;
    pub const MMHostInterfaceAddressWidthINTEL: Decoration = Decoration.MMHostInterfaceAddressWidthALTERA;
    pub const MMHostInterfaceDataWidthINTEL: Decoration = Decoration.MMHostInterfaceDataWidthALTERA;
    pub const MMHostInterfaceLatencyINTEL: Decoration = Decoration.MMHostInterfaceLatencyALTERA;
    pub const MMHostInterfaceReadWriteModeINTEL: Decoration = Decoration.MMHostInterfaceReadWriteModeALTERA;
    pub const MMHostInterfaceMaxBurstINTEL: Decoration = Decoration.MMHostInterfaceMaxBurstALTERA;
    pub const MMHostInterfaceWaitRequestINTEL: Decoration = Decoration.MMHostInterfaceWaitRequestALTERA;
    pub const StableKernelArgumentINTEL: Decoration = Decoration.StableKernelArgumentALTERA;
    pub const InitModeINTEL: Decoration = Decoration.InitModeALTERA;
    pub const ImplementInRegisterMapINTEL: Decoration = Decoration.ImplementInRegisterMapALTERA;
}

pub enum BuiltIn: u32 {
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
    CullMaskKHR = 6021,
}

pub fn builtInToU32(v: BuiltIn): u32 {
    return @intFromEnum(v);
}

pub fn builtInFromU32(n: u32): (BuiltIn)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        3...20 => return @enumFromInt(n),
        22...34 => return @enumFromInt(n),
        36...43 => return @enumFromInt(n),
        4160...4164 => return @enumFromInt(n),
        4416...4420 => return @enumFromInt(n),
        4424...4426 => return @enumFromInt(n),
        4432 => return @enumFromInt(n),
        4438 => return @enumFromInt(n),
        4440 => return @enumFromInt(n),
        4444 => return @enumFromInt(n),
        4492...4494 => return @enumFromInt(n),
        4992...4998 => return @enumFromInt(n),
        5014 => return @enumFromInt(n),
        5021 => return @enumFromInt(n),
        5073 => return @enumFromInt(n),
        5122...5123 => return @enumFromInt(n),
        5253 => return @enumFromInt(n),
        5257...5258 => return @enumFromInt(n),
        5261...5262 => return @enumFromInt(n),
        5264 => return @enumFromInt(n),
        5274...5281 => return @enumFromInt(n),
        5286...5287 => return @enumFromInt(n),
        5292...5296 => return @enumFromInt(n),
        5299 => return @enumFromInt(n),
        5319...5327 => return @enumFromInt(n),
        5330...5335 => return @enumFromInt(n),
        5337 => return @enumFromInt(n),
        5344 => return @enumFromInt(n),
        5351...5352 => return @enumFromInt(n),
        5359...5361 => return @enumFromInt(n),
        5374...5377 => return @enumFromInt(n),
        5396 => return @enumFromInt(n),
        5405...5406 => return @enumFromInt(n),
        5420...5421 => return @enumFromInt(n),
        5436 => return @enumFromInt(n),
        6021 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn builtInName(v: BuiltIn): []const u8 {
    return @tagName(v);
}

pub fn builtInFromStr(s: []const u8): (BuiltIn)? {
    return std.meta.stringToEnum(BuiltIn, s);
}

pub struct BuiltInAlias {
    pub const SubgroupEqMaskKHR: BuiltIn = BuiltIn.SubgroupEqMask;
    pub const SubgroupGeMaskKHR: BuiltIn = BuiltIn.SubgroupGeMask;
    pub const SubgroupGtMaskKHR: BuiltIn = BuiltIn.SubgroupGtMask;
    pub const SubgroupLeMaskKHR: BuiltIn = BuiltIn.SubgroupLeMask;
    pub const SubgroupLtMaskKHR: BuiltIn = BuiltIn.SubgroupLtMask;
    pub const BaryCoordNV: BuiltIn = BuiltIn.BaryCoordKHR;
    pub const BaryCoordNoPerspNV: BuiltIn = BuiltIn.BaryCoordNoPerspKHR;
    pub const FragmentSizeNV: BuiltIn = BuiltIn.FragSizeEXT;
    pub const InvocationsPerPixelNV: BuiltIn = BuiltIn.FragInvocationCountEXT;
    pub const LaunchIdNV: BuiltIn = BuiltIn.LaunchIdKHR;
    pub const LaunchSizeNV: BuiltIn = BuiltIn.LaunchSizeKHR;
    pub const WorldRayOriginNV: BuiltIn = BuiltIn.WorldRayOriginKHR;
    pub const WorldRayDirectionNV: BuiltIn = BuiltIn.WorldRayDirectionKHR;
    pub const ObjectRayOriginNV: BuiltIn = BuiltIn.ObjectRayOriginKHR;
    pub const ObjectRayDirectionNV: BuiltIn = BuiltIn.ObjectRayDirectionKHR;
    pub const RayTminNV: BuiltIn = BuiltIn.RayTminKHR;
    pub const RayTmaxNV: BuiltIn = BuiltIn.RayTmaxKHR;
    pub const InstanceCustomIndexNV: BuiltIn = BuiltIn.InstanceCustomIndexKHR;
    pub const ObjectToWorldNV: BuiltIn = BuiltIn.ObjectToWorldKHR;
    pub const WorldToObjectNV: BuiltIn = BuiltIn.WorldToObjectKHR;
    pub const HitKindNV: BuiltIn = BuiltIn.HitKindKHR;
    pub const IncomingRayFlagsNV: BuiltIn = BuiltIn.IncomingRayFlagsKHR;
}

pub enum Scope: u32 {
    CrossDevice = 0,
    Device = 1,
    Workgroup = 2,
    Subgroup = 3,
    Invocation = 4,
    QueueFamily = 5,
    ShaderCallKHR = 6,
}

pub fn scopeToU32(v: Scope): u32 {
    return @intFromEnum(v);
}

pub fn scopeFromU32(n: u32): (Scope)? {
    switch (n) {
        0...6 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn scopeName(v: Scope): []const u8 {
    return @tagName(v);
}

pub fn scopeFromStr(s: []const u8): (Scope)? {
    return std.meta.stringToEnum(Scope, s);
}

pub struct ScopeAlias {
    pub const QueueFamilyKHR: Scope = Scope.QueueFamily;
}

pub enum GroupOperation: u32 {
    Reduce = 0,
    InclusiveScan = 1,
    ExclusiveScan = 2,
    ClusteredReduce = 3,
    PartitionedReduceEXT = 6,
    PartitionedInclusiveScanEXT = 7,
    PartitionedExclusiveScanEXT = 8,
}

pub fn groupOperationToU32(v: GroupOperation): u32 {
    return @intFromEnum(v);
}

pub fn groupOperationFromU32(n: u32): (GroupOperation)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        6...8 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn groupOperationName(v: GroupOperation): []const u8 {
    return @tagName(v);
}

pub fn groupOperationFromStr(s: []const u8): (GroupOperation)? {
    return std.meta.stringToEnum(GroupOperation, s);
}

pub struct GroupOperationAlias {
    pub const PartitionedReduceNV: GroupOperation = GroupOperation.PartitionedReduceEXT;
    pub const PartitionedInclusiveScanNV: GroupOperation = GroupOperation.PartitionedInclusiveScanEXT;
    pub const PartitionedExclusiveScanNV: GroupOperation = GroupOperation.PartitionedExclusiveScanEXT;
}

pub enum KernelEnqueueFlags: u32 {
    NoWait = 0,
    WaitKernel = 1,
    WaitWorkGroup = 2,
}

pub fn kernelEnqueueFlagsToU32(v: KernelEnqueueFlags): u32 {
    return @intFromEnum(v);
}

pub fn kernelEnqueueFlagsFromU32(n: u32): (KernelEnqueueFlags)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn kernelEnqueueFlagsName(v: KernelEnqueueFlags): []const u8 {
    return @tagName(v);
}

pub fn kernelEnqueueFlagsFromStr(s: []const u8): (KernelEnqueueFlags)? {
    return std.meta.stringToEnum(KernelEnqueueFlags, s);
}

