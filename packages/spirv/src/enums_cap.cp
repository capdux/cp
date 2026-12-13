// packages/spirv/src/enums_cap.cp — SPIR-V Enumerations & Conversion Helpers

const std = @import("std");

pub enum Capability: u32 {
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
    BindlessImagesINTEL = 6528,
}

pub fn capabilityToU32(v: Capability): u32 {
    return @intFromEnum(v);
}

pub fn capabilityFromU32(n: u32): (Capability)? {
    switch (n) {
        0...15 => return @enumFromInt(n),
        17...25 => return @enumFromInt(n),
        27...71 => return @enumFromInt(n),
        4165...4168 => return @enumFromInt(n),
        4174...4176 => return @enumFromInt(n),
        4191 => return @enumFromInt(n),
        4201 => return @enumFromInt(n),
        4212...4213 => return @enumFromInt(n),
        4422...4423 => return @enumFromInt(n),
        4427...4431 => return @enumFromInt(n),
        4433...4437 => return @enumFromInt(n),
        4439 => return @enumFromInt(n),
        4441...4442 => return @enumFromInt(n),
        4445 => return @enumFromInt(n),
        4447...4450 => return @enumFromInt(n),
        4464...4468 => return @enumFromInt(n),
        4471...4473 => return @enumFromInt(n),
        4478...4479 => return @enumFromInt(n),
        4484...4486 => return @enumFromInt(n),
        4495...4496 => return @enumFromInt(n),
        4498 => return @enumFromInt(n),
        5008...5010 => return @enumFromInt(n),
        5013 => return @enumFromInt(n),
        5015...5016 => return @enumFromInt(n),
        5055 => return @enumFromInt(n),
        5067 => return @enumFromInt(n),
        5087 => return @enumFromInt(n),
        5112 => return @enumFromInt(n),
        5114 => return @enumFromInt(n),
        5116...5118 => return @enumFromInt(n),
        5128 => return @enumFromInt(n),
        5249 => return @enumFromInt(n),
        5251 => return @enumFromInt(n),
        5254...5255 => return @enumFromInt(n),
        5259...5260 => return @enumFromInt(n),
        5265...5266 => return @enumFromInt(n),
        5282...5284 => return @enumFromInt(n),
        5288 => return @enumFromInt(n),
        5291 => return @enumFromInt(n),
        5297 => return @enumFromInt(n),
        5301...5312 => return @enumFromInt(n),
        5336 => return @enumFromInt(n),
        5340...5341 => return @enumFromInt(n),
        5345...5347 => return @enumFromInt(n),
        5350 => return @enumFromInt(n),
        5353 => return @enumFromInt(n),
        5357 => return @enumFromInt(n),
        5363 => return @enumFromInt(n),
        5372...5373 => return @enumFromInt(n),
        5378...5381 => return @enumFromInt(n),
        5383 => return @enumFromInt(n),
        5388 => return @enumFromInt(n),
        5390...5391 => return @enumFromInt(n),
        5394 => return @enumFromInt(n),
        5404 => return @enumFromInt(n),
        5409 => return @enumFromInt(n),
        5414 => return @enumFromInt(n),
        5418...5419 => return @enumFromInt(n),
        5423 => return @enumFromInt(n),
        5425...5426 => return @enumFromInt(n),
        5430...5435 => return @enumFromInt(n),
        5437 => return @enumFromInt(n),
        5439 => return @enumFromInt(n),
        5568...5570 => return @enumFromInt(n),
        5579 => return @enumFromInt(n),
        5582...5584 => return @enumFromInt(n),
        5603...5604 => return @enumFromInt(n),
        5606 => return @enumFromInt(n),
        5612...5613 => return @enumFromInt(n),
        5616...5617 => return @enumFromInt(n),
        5619 => return @enumFromInt(n),
        5629 => return @enumFromInt(n),
        5696...5698 => return @enumFromInt(n),
        5817 => return @enumFromInt(n),
        5821 => return @enumFromInt(n),
        5824 => return @enumFromInt(n),
        5837 => return @enumFromInt(n),
        5844...5845 => return @enumFromInt(n),
        5886 => return @enumFromInt(n),
        5888 => return @enumFromInt(n),
        5892 => return @enumFromInt(n),
        5897...5898 => return @enumFromInt(n),
        5904 => return @enumFromInt(n),
        5906 => return @enumFromInt(n),
        5908 => return @enumFromInt(n),
        5910 => return @enumFromInt(n),
        5916 => return @enumFromInt(n),
        5920 => return @enumFromInt(n),
        5922 => return @enumFromInt(n),
        5935 => return @enumFromInt(n),
        5939 => return @enumFromInt(n),
        5943 => return @enumFromInt(n),
        5945 => return @enumFromInt(n),
        5948 => return @enumFromInt(n),
        6016...6020 => return @enumFromInt(n),
        6022 => return @enumFromInt(n),
        6024...6026 => return @enumFromInt(n),
        6029...6030 => return @enumFromInt(n),
        6033...6034 => return @enumFromInt(n),
        6089 => return @enumFromInt(n),
        6094...6095 => return @enumFromInt(n),
        6114...6115 => return @enumFromInt(n),
        6141 => return @enumFromInt(n),
        6144 => return @enumFromInt(n),
        6150 => return @enumFromInt(n),
        6161...6162 => return @enumFromInt(n),
        6169 => return @enumFromInt(n),
        6171 => return @enumFromInt(n),
        6174 => return @enumFromInt(n),
        6187 => return @enumFromInt(n),
        6189 => return @enumFromInt(n),
        6220 => return @enumFromInt(n),
        6228...6230 => return @enumFromInt(n),
        6236 => return @enumFromInt(n),
        6241 => return @enumFromInt(n),
        6243 => return @enumFromInt(n),
        6245...6246 => return @enumFromInt(n),
        6400 => return @enumFromInt(n),
        6425 => return @enumFromInt(n),
        6427 => return @enumFromInt(n),
        6441 => return @enumFromInt(n),
        6460 => return @enumFromInt(n),
        6528 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn capabilityName(v: Capability): []const u8 {
    return @tagName(v);
}

pub fn capabilityFromStr(s: []const u8): (Capability)? {
    return std.meta.stringToEnum(Capability, s);
}

pub struct CapabilityAlias {
    pub const StorageUniformBufferBlock16: Capability = Capability.StorageBuffer16BitAccess;
    pub const StorageUniform16: Capability = Capability.UniformAndStorageBuffer16BitAccess;
    pub const ShaderViewportIndexLayerNV: Capability = Capability.ShaderViewportIndexLayerEXT;
    pub const FragmentBarycentricNV: Capability = Capability.FragmentBarycentricKHR;
    pub const ComputeDerivativeGroupQuadsNV: Capability = Capability.ComputeDerivativeGroupQuadsKHR;
    pub const ShadingRateNV: Capability = Capability.FragmentDensityEXT;
    pub const GroupNonUniformPartitionedNV: Capability = Capability.GroupNonUniformPartitionedEXT;
    pub const ShaderNonUniformEXT: Capability = Capability.ShaderNonUniform;
    pub const RuntimeDescriptorArrayEXT: Capability = Capability.RuntimeDescriptorArray;
    pub const InputAttachmentArrayDynamicIndexingEXT: Capability = Capability.InputAttachmentArrayDynamicIndexing;
    pub const UniformTexelBufferArrayDynamicIndexingEXT: Capability = Capability.UniformTexelBufferArrayDynamicIndexing;
    pub const StorageTexelBufferArrayDynamicIndexingEXT: Capability = Capability.StorageTexelBufferArrayDynamicIndexing;
    pub const UniformBufferArrayNonUniformIndexingEXT: Capability = Capability.UniformBufferArrayNonUniformIndexing;
    pub const SampledImageArrayNonUniformIndexingEXT: Capability = Capability.SampledImageArrayNonUniformIndexing;
    pub const StorageBufferArrayNonUniformIndexingEXT: Capability = Capability.StorageBufferArrayNonUniformIndexing;
    pub const StorageImageArrayNonUniformIndexingEXT: Capability = Capability.StorageImageArrayNonUniformIndexing;
    pub const InputAttachmentArrayNonUniformIndexingEXT: Capability = Capability.InputAttachmentArrayNonUniformIndexing;
    pub const UniformTexelBufferArrayNonUniformIndexingEXT: Capability = Capability.UniformTexelBufferArrayNonUniformIndexing;
    pub const StorageTexelBufferArrayNonUniformIndexingEXT: Capability = Capability.StorageTexelBufferArrayNonUniformIndexing;
    pub const VulkanMemoryModelKHR: Capability = Capability.VulkanMemoryModel;
    pub const VulkanMemoryModelDeviceScopeKHR: Capability = Capability.VulkanMemoryModelDeviceScope;
    pub const PhysicalStorageBufferAddressesEXT: Capability = Capability.PhysicalStorageBufferAddresses;
    pub const ComputeDerivativeGroupLinearNV: Capability = Capability.ComputeDerivativeGroupLinearKHR;
    pub const DemoteToHelperInvocationEXT: Capability = Capability.DemoteToHelperInvocation;
    pub const FPGAMemoryAttributesINTEL: Capability = Capability.FPGAMemoryAttributesALTERA;
    pub const ArbitraryPrecisionIntegersINTEL: Capability = Capability.ArbitraryPrecisionIntegersALTERA;
    pub const ArbitraryPrecisionFloatingPointINTEL: Capability = Capability.ArbitraryPrecisionFloatingPointALTERA;
    pub const FPGALoopControlsINTEL: Capability = Capability.FPGALoopControlsALTERA;
    pub const FPGAMemoryAccessesINTEL: Capability = Capability.FPGAMemoryAccessesALTERA;
    pub const FPGAClusterAttributesINTEL: Capability = Capability.FPGAClusterAttributesALTERA;
    pub const LoopFuseINTEL: Capability = Capability.LoopFuseALTERA;
    pub const FPGADSPControlINTEL: Capability = Capability.FPGADSPControlALTERA;
    pub const FPGAInvocationPipeliningAttributesINTEL: Capability = Capability.FPGAInvocationPipeliningAttributesALTERA;
    pub const FPGABufferLocationINTEL: Capability = Capability.FPGABufferLocationALTERA;
    pub const ArbitraryPrecisionFixedPointINTEL: Capability = Capability.ArbitraryPrecisionFixedPointALTERA;
    pub const USMStorageClassesINTEL: Capability = Capability.USMStorageClassesALTERA;
    pub const RuntimeAlignedAttributeINTEL: Capability = Capability.RuntimeAlignedAttributeALTERA;
    pub const IOPipesINTEL: Capability = Capability.IOPipesALTERA;
    pub const BlockingPipesINTEL: Capability = Capability.BlockingPipesALTERA;
    pub const FPGARegINTEL: Capability = Capability.FPGARegALTERA;
    pub const DotProductInputAllKHR: Capability = Capability.DotProductInputAll;
    pub const DotProductInput4x8BitKHR: Capability = Capability.DotProductInput4x8Bit;
    pub const DotProductInput4x8BitPackedKHR: Capability = Capability.DotProductInput4x8BitPacked;
    pub const DotProductKHR: Capability = Capability.DotProduct;
    pub const OptNoneINTEL: Capability = Capability.OptNoneEXT;
    pub const FPGAClusterAttributesV2INTEL: Capability = Capability.FPGAClusterAttributesV2ALTERA;
    pub const TaskSequenceINTEL: Capability = Capability.TaskSequenceALTERA;
    pub const FPGALatencyControlINTEL: Capability = Capability.FPGALatencyControlALTERA;
    pub const FPGAArgumentInterfacesINTEL: Capability = Capability.FPGAArgumentInterfacesALTERA;
    pub const GlobalVariableFPGADecorationsINTEL: Capability = Capability.GlobalVariableFPGADecorationsALTERA;
}

pub enum RayQueryIntersection: u32 {
    RayQueryCandidateIntersectionKHR = 0,
    RayQueryCommittedIntersectionKHR = 1,
}

pub fn rayQueryIntersectionToU32(v: RayQueryIntersection): u32 {
    return @intFromEnum(v);
}

pub fn rayQueryIntersectionFromU32(n: u32): (RayQueryIntersection)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn rayQueryIntersectionName(v: RayQueryIntersection): []const u8 {
    return @tagName(v);
}

pub fn rayQueryIntersectionFromStr(s: []const u8): (RayQueryIntersection)? {
    return std.meta.stringToEnum(RayQueryIntersection, s);
}

pub enum RayQueryCommittedIntersectionType: u32 {
    RayQueryCommittedIntersectionNoneKHR = 0,
    RayQueryCommittedIntersectionTriangleKHR = 1,
    RayQueryCommittedIntersectionGeneratedKHR = 2,
}

pub fn rayQueryCommittedIntersectionTypeToU32(v: RayQueryCommittedIntersectionType): u32 {
    return @intFromEnum(v);
}

pub fn rayQueryCommittedIntersectionTypeFromU32(n: u32): (RayQueryCommittedIntersectionType)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn rayQueryCommittedIntersectionTypeName(v: RayQueryCommittedIntersectionType): []const u8 {
    return @tagName(v);
}

pub fn rayQueryCommittedIntersectionTypeFromStr(s: []const u8): (RayQueryCommittedIntersectionType)? {
    return std.meta.stringToEnum(RayQueryCommittedIntersectionType, s);
}

pub enum RayQueryCandidateIntersectionType: u32 {
    RayQueryCandidateIntersectionTriangleKHR = 0,
    RayQueryCandidateIntersectionAABBKHR = 1,
}

pub fn rayQueryCandidateIntersectionTypeToU32(v: RayQueryCandidateIntersectionType): u32 {
    return @intFromEnum(v);
}

pub fn rayQueryCandidateIntersectionTypeFromU32(n: u32): (RayQueryCandidateIntersectionType)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn rayQueryCandidateIntersectionTypeName(v: RayQueryCandidateIntersectionType): []const u8 {
    return @tagName(v);
}

pub fn rayQueryCandidateIntersectionTypeFromStr(s: []const u8): (RayQueryCandidateIntersectionType)? {
    return std.meta.stringToEnum(RayQueryCandidateIntersectionType, s);
}

pub enum PackedVectorFormat: u32 {
    PackedVectorFormat4x8Bit = 0,
}

pub fn packedVectorFormatToU32(v: PackedVectorFormat): u32 {
    return @intFromEnum(v);
}

pub fn packedVectorFormatFromU32(n: u32): (PackedVectorFormat)? {
    switch (n) {
        0 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn packedVectorFormatName(v: PackedVectorFormat): []const u8 {
    return @tagName(v);
}

pub fn packedVectorFormatFromStr(s: []const u8): (PackedVectorFormat)? {
    return std.meta.stringToEnum(PackedVectorFormat, s);
}

pub struct PackedVectorFormatAlias {
    pub const PackedVectorFormat4x8BitKHR: PackedVectorFormat = PackedVectorFormat.PackedVectorFormat4x8Bit;
}

pub enum CooperativeMatrixLayout: u32 {
    RowMajorKHR = 0,
    ColumnMajorKHR = 1,
    RowBlockedInterleavedARM = 4202,
    ColumnBlockedInterleavedARM = 4203,
}

pub fn cooperativeMatrixLayoutToU32(v: CooperativeMatrixLayout): u32 {
    return @intFromEnum(v);
}

pub fn cooperativeMatrixLayoutFromU32(n: u32): (CooperativeMatrixLayout)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        4202...4203 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn cooperativeMatrixLayoutName(v: CooperativeMatrixLayout): []const u8 {
    return @tagName(v);
}

pub fn cooperativeMatrixLayoutFromStr(s: []const u8): (CooperativeMatrixLayout)? {
    return std.meta.stringToEnum(CooperativeMatrixLayout, s);
}

pub enum CooperativeMatrixUse: u32 {
    MatrixAKHR = 0,
    MatrixBKHR = 1,
    MatrixAccumulatorKHR = 2,
}

pub fn cooperativeMatrixUseToU32(v: CooperativeMatrixUse): u32 {
    return @intFromEnum(v);
}

pub fn cooperativeMatrixUseFromU32(n: u32): (CooperativeMatrixUse)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn cooperativeMatrixUseName(v: CooperativeMatrixUse): []const u8 {
    return @tagName(v);
}

pub fn cooperativeMatrixUseFromStr(s: []const u8): (CooperativeMatrixUse)? {
    return std.meta.stringToEnum(CooperativeMatrixUse, s);
}

pub enum TensorClampMode: u32 {
    Undefined = 0,
    Constant = 1,
    ClampToEdge = 2,
    Repeat = 3,
    RepeatMirrored = 4,
}

pub fn tensorClampModeToU32(v: TensorClampMode): u32 {
    return @intFromEnum(v);
}

pub fn tensorClampModeFromU32(n: u32): (TensorClampMode)? {
    switch (n) {
        0...4 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn tensorClampModeName(v: TensorClampMode): []const u8 {
    return @tagName(v);
}

pub fn tensorClampModeFromStr(s: []const u8): (TensorClampMode)? {
    return std.meta.stringToEnum(TensorClampMode, s);
}

pub enum InitializationModeQualifier: u32 {
    InitOnDeviceReprogramALTERA = 0,
    InitOnDeviceResetALTERA = 1,
}

pub fn initializationModeQualifierToU32(v: InitializationModeQualifier): u32 {
    return @intFromEnum(v);
}

pub fn initializationModeQualifierFromU32(n: u32): (InitializationModeQualifier)? {
    switch (n) {
        0...1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn initializationModeQualifierName(v: InitializationModeQualifier): []const u8 {
    return @tagName(v);
}

pub fn initializationModeQualifierFromStr(s: []const u8): (InitializationModeQualifier)? {
    return std.meta.stringToEnum(InitializationModeQualifier, s);
}

pub struct InitializationModeQualifierAlias {
    pub const InitOnDeviceReprogramINTEL: InitializationModeQualifier = InitializationModeQualifier.InitOnDeviceReprogramALTERA;
    pub const InitOnDeviceResetINTEL: InitializationModeQualifier = InitializationModeQualifier.InitOnDeviceResetALTERA;
}

pub enum LoadCacheControl: u32 {
    UncachedINTEL = 0,
    CachedINTEL = 1,
    StreamingINTEL = 2,
    InvalidateAfterReadINTEL = 3,
    ConstCachedINTEL = 4,
}

pub fn loadCacheControlToU32(v: LoadCacheControl): u32 {
    return @intFromEnum(v);
}

pub fn loadCacheControlFromU32(n: u32): (LoadCacheControl)? {
    switch (n) {
        0...4 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn loadCacheControlName(v: LoadCacheControl): []const u8 {
    return @tagName(v);
}

pub fn loadCacheControlFromStr(s: []const u8): (LoadCacheControl)? {
    return std.meta.stringToEnum(LoadCacheControl, s);
}

pub enum StoreCacheControl: u32 {
    UncachedINTEL = 0,
    WriteThroughINTEL = 1,
    WriteBackINTEL = 2,
    StreamingINTEL = 3,
}

pub fn storeCacheControlToU32(v: StoreCacheControl): u32 {
    return @intFromEnum(v);
}

pub fn storeCacheControlFromU32(n: u32): (StoreCacheControl)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn storeCacheControlName(v: StoreCacheControl): []const u8 {
    return @tagName(v);
}

pub fn storeCacheControlFromStr(s: []const u8): (StoreCacheControl)? {
    return std.meta.stringToEnum(StoreCacheControl, s);
}

pub enum NamedMaximumNumberOfRegisters: u32 {
    AutoINTEL = 0,
}

pub fn namedMaximumNumberOfRegistersToU32(v: NamedMaximumNumberOfRegisters): u32 {
    return @intFromEnum(v);
}

pub fn namedMaximumNumberOfRegistersFromU32(n: u32): (NamedMaximumNumberOfRegisters)? {
    switch (n) {
        0 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn namedMaximumNumberOfRegistersName(v: NamedMaximumNumberOfRegisters): []const u8 {
    return @tagName(v);
}

pub fn namedMaximumNumberOfRegistersFromStr(s: []const u8): (NamedMaximumNumberOfRegisters)? {
    return std.meta.stringToEnum(NamedMaximumNumberOfRegisters, s);
}

pub enum FPEncoding: u32 {
    BFloat16KHR = 0,
    Float8E4M3EXT = 4214,
    Float8E5M2EXT = 4215,
}

pub fn fpEncodingToU32(v: FPEncoding): u32 {
    return @intFromEnum(v);
}

pub fn fpEncodingFromU32(n: u32): (FPEncoding)? {
    switch (n) {
        0 => return @enumFromInt(n),
        4214...4215 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn fpEncodingName(v: FPEncoding): []const u8 {
    return @tagName(v);
}

pub fn fpEncodingFromStr(s: []const u8): (FPEncoding)? {
    return std.meta.stringToEnum(FPEncoding, s);
}

pub enum CooperativeVectorMatrixLayout: u32 {
    RowMajorNV = 0,
    ColumnMajorNV = 1,
    InferencingOptimalNV = 2,
    TrainingOptimalNV = 3,
}

pub fn cooperativeVectorMatrixLayoutToU32(v: CooperativeVectorMatrixLayout): u32 {
    return @intFromEnum(v);
}

pub fn cooperativeVectorMatrixLayoutFromU32(n: u32): (CooperativeVectorMatrixLayout)? {
    switch (n) {
        0...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn cooperativeVectorMatrixLayoutName(v: CooperativeVectorMatrixLayout): []const u8 {
    return @tagName(v);
}

pub fn cooperativeVectorMatrixLayoutFromStr(s: []const u8): (CooperativeVectorMatrixLayout)? {
    return std.meta.stringToEnum(CooperativeVectorMatrixLayout, s);
}

pub enum ComponentType: u32 {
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
    FloatE5M2NV = 1000491003,
}

pub fn componentTypeToU32(v: ComponentType): u32 {
    return @intFromEnum(v);
}

pub fn componentTypeFromU32(n: u32): (ComponentType)? {
    switch (n) {
        0...10 => return @enumFromInt(n),
        1000491000...1000491003 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn componentTypeName(v: ComponentType): []const u8 {
    return @tagName(v);
}

pub fn componentTypeFromStr(s: []const u8): (ComponentType)? {
    return std.meta.stringToEnum(ComponentType, s);
}

