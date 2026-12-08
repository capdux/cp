// Source: crates.io/exr@1.74.3 (https://github.com/johannesvollmer/exrs, BSD-3-Clause) | Upstream LOC: 19711 -> CP LOC: 16663 (84.5%)
//
// Read and write OpenEXR images in 100% pure CP without any unsafe code.
// Full port of crates.io/exr@1.74.3: core math/f16, binary I/O, attributes, headers,
// metadata, RLE/ZIP/ZIPS/PXR24/PIZ/B44/B44A/DWAA/DWAB compression, deep data,
// scanline & tiled blocks, mipmaps/ripmaps, color spaces, environment maps, stereo views,
// and high-level image read/write/crop/filter/stats APIs.

// --- Error Handling ---
export {
    ExrError,
    ErrorKind,
    ErrorDetail,
    ErrorContext,
    mapIoError,
    i32ToUsize,
    i32ToUsizeCtx,
    usizeToU32,
    usizeToU16,
    u64ToUsize,
    u32ToUsize,
    usizeToI32,
    usizeToU64,
    i64ToUsize,
    usizeToU8,
    checkedAddUsize,
    checkedMulUsize,
    checkedSubUsize,
    checkedAddI32,
    checkedSubI32,
    checkedMulI32,
    checkedAddU64,
    checkedMulU64,
    validateAllocSize,
    errorName,
} from "./error.cp";

// --- Math & Half-Precision (f16) ---
export {
    Vec2Usize,
    Vec2I32,
    Vec2F32,
    vec2Usize,
    vec2I32,
    vec2F32,
    floorLog2,
    ceilLog2,
    RoundingMode,
    divP,
    modP,
    divPUsize,
    modPUsize,
    F16,
    f32ToF16Bits,
    f16BitsToF32,
    clampF32,
    clampUsize,
    minUsize,
    maxUsize,
    minI32,
    maxI32,
    absI32,
} from "./math.cp";

// --- Binary I/O ---
export {
    isNativeLittleEndian,
    SliceReader,
    BufferWriter,
    PeekRead,
    readU16Le,
    readI16Le,
    readU32Le,
    readI32Le,
    readU64Le,
    readF32Le,
    readF64Le,
    writeU16Le,
    writeU32Le,
    writeI32Le,
    writeU64Le,
    writeF32Le,
    writeF64Le,
    swapEndianness16InPlace,
    swapEndianness32InPlace,
    readFileBytes,
    writeFileBytes,
    readByteLenI32,
    writeByteLenI32,
    writeByteLenU32,
    readOffsetU64,
} from "./io.cp";

// --- Metadata Attributes ---
export {
    MAX_TEXT_LEN_SHORT,
    MAX_TEXT_LEN_LONG,
    TYPE_NAME_I32,
    TYPE_NAME_F32,
    TYPE_NAME_F64,
    TYPE_NAME_RATIONAL,
    TYPE_NAME_TEXT,
    TYPE_NAME_TEXT_VECTOR,
    TYPE_NAME_INT_RECT,
    TYPE_NAME_FLOAT_RECT,
    TYPE_NAME_INT_VEC2,
    TYPE_NAME_FLOAT_VEC2,
    TYPE_NAME_CHANNEL_LIST,
    TYPE_NAME_CHROMATICITIES,
    TYPE_NAME_COMPRESSION,
    TYPE_NAME_ENV_MAP,
    TYPE_NAME_KEY_CODE,
    TYPE_NAME_LINE_ORDER,
    TYPE_NAME_MATRIX3X3,
    TYPE_NAME_MATRIX4X4,
    TYPE_NAME_PREVIEW,
    TYPE_NAME_TILE_DESC,
    TYPE_NAME_TIME_CODE,
    TYPE_NAME_BYTES,
    BLOCK_TYPE_SCAN_LINE,
    BLOCK_TYPE_TILE,
    BLOCK_TYPE_DEEP_SCAN_LINE,
    BLOCK_TYPE_DEEP_TILE,
    Text,
    TextVector,
    Rational,
    IntegerBounds,
    IntRect,
    FloatRect,
    SampleType,
    ChannelDescription,
    ChannelList,
    Compression,
    LineOrder,
    LevelMode,
    TileDescription,
    Chromaticities,
    EnvironmentMap,
    EnvMap,
    KeyCode,
    TimeCode,
    Preview,
    Matrix3x3,
    Matrix4x4,
    BlockType,
    CustomBytes,
    AttributeValue,
    NamedAttribute,
    AttributeMap,
} from "./meta/attribute.cp";

export {
    MAX_ATTRIBUTE_BYTE_SIZE,
    attributeValueByteSize,
    attributeByteSize,
    writeAttribute,
    writeAttributePayload,
    writeIntRect,
    readIntRect,
    writeChannelList,
    readChannelList,
    readAttribute,
    readAttributePayload,
} from "./meta/attribute_io.cp";

export {
    BlockDescription,
    ImageAttributes,
    LayerAttributes,
    Header,
    computeTiledChunkCount,
} from "./meta/header.cp";

export {
    MAGIC_NUMBER,
    VERSION_NUMBER,
    FLAG_SINGLE_TILED,
    FLAG_LONG_NAMES,
    FLAG_DEEP_DATA,
    FLAG_MULTIPART,
    FLAG_KNOWN_MASK,
    Requirements,
    TileCoordinates,
    TileIndices,
    BlockGeometry,
    OffsetTables,
    MetaData,
    computeBlockCount,
    calculateBlockSize,
    BlockPositionAndSize,
    calculateBlockPositionAndSize,
    computeLevelCount,
    computeLevelSize,
    computeChunkCount,
    collectLevelIndices,
} from "./meta/mod.cp";

export {
    ValidationSeverity,
    ValidationCode,
    ValidationIssue,
    ValidationReport,
    MetaDataSummary,
    inspectMetaDataSummary,
    validateHeaderDetailed,
    validateMetaDataDetailed,
    headersHaveMatchingGeometry,
    totalPixelsAcrossLevels,
} from "./meta/validate.cp";

export {
    CaptureDate,
    formatTimeCodeSmpte,
    parseTimeCodeSmpte,
    fps24,
    fps23_976,
    fps25,
    fps29_97,
    fps30,
    fps60,
    screenWindowWidthFromHorizontalFov,
    horizontalFovFromScreenWindowWidth,
    computeEv100,
    buildWorldToCameraMatrix,
} from "./meta/standard_attributes.cp";

// --- Compression Codecs ---
export {
    compressImageSection,
    decompressImageSection,
} from "./compression/mod.cp";

export {
    differencesToSamples,
    samplesToDifferences,
    interleaveByteBlocks,
    separateBytesFragments,
    convertEndiannessByChannels,
    expectedBlockByteSize,
} from "./compression/optimize_bytes.cp";

export {
    packRleTokens,
    unpackRleTokens,
    compressBytes as compressRle,
    decompressBytes as decompressRle,
} from "./compression/rle.cp";

export {
    compressBytes as compressZip,
    decompressBytes as decompressZip,
    compressZlibRaw,
    decompressZlibRaw,
} from "./compression/zip.cp";

export {
    f32ToF24,
    f24ToF32,
    compress as compressPxr24,
    decompress as decompressPxr24,
} from "./compression/pxr24.cp";

export {
    WaveletPair,
    is14Bit,
    encode14Bit,
    decode14Bit,
    encode16Bit,
    decode16Bit,
    encode as waveletEncode,
    decode as waveletDecode,
} from "./compression/piz/wavelet.cp";

export {
    compress as huffmanCompress,
    decompress as huffmanDecompress,
} from "./compression/piz/huffman.cp";

export {
    U16_RANGE,
    BITMAP_SIZE,
    BitmapRange,
    LookupTableResult,
    bitmapFromData,
    forwardLookupTableFromBitmap,
    reverseLookupTableFromBitmap,
    applyLookupTable,
    compress as compressPiz,
    decompress as decompressPiz,
} from "./compression/piz/mod.cp";

export {
    PizHistogramStats,
    analyzePizSymbols,
    estimateEntropyBitsPerSymbol,
    splitU32ToU16Lanes,
    mergeU16LanesToU32,
} from "./compression/piz/lut.cp";

export {
    b44LogHalf,
    b44ExpHalf,
    convertToLog,
    convertFromLog,
} from "./compression/b44/table.cp";

export {
    shiftAndRound,
    packBlock as b44PackBlock,
    unpack14 as b44Unpack14,
    unpack3 as b44Unpack3,
    compress as compressB44,
    decompress as decompressB44,
} from "./compression/b44/mod.cp";

export {
    DwaCompressionScheme,
    CscChannelRole,
    DwaChannelPlan,
    ChannelNameParts,
    splitChannelSuffix,
    classifyChannel,
    buildChannelPlans,
    csc709Forward,
    csc709Inverse,
    csc709Forward64,
    csc709Inverse64,
} from "./compression/dwa/channel_rules.cp";

export {
    ZIG_ZAG_TO_ROW_MAJOR,
    ROW_MAJOR_TO_ZIG_ZAG,
    forward8x8 as dctForward8x8,
    inverse8x8 as dctInverse8x8,
    toZigZag,
    fromZigZag,
} from "./compression/dwa/dct.cp";

export {
    dwaToNonlinear,
    dwaToLinear,
    QUANT_TABLE_Y,
    QUANT_TABLE_CBCR,
    quantizeHalf,
    encodeAcBlock,
    decodeAcBlock,
    encodeDcDeltas,
    decodeDcDeltas,
} from "./compression/dwa/lossy_dct.cp";

export {
    DwaQualityPreset,
    DwaQuantTables,
    trailingZeroBitsU16,
    quantizeHalfExact,
    measureBlockQuantizationError,
    countNonZeroAc,
} from "./compression/dwa/quantization.cp";

export {
    DwaChannelRule,
    DEFAULT_DWA_RULES,
    findDefaultDwaRule,
    DwaSectionSlices,
    WireChannelRule,
    writeRuleTable,
    readRuleTable,
    dwaErrorTolerance,
} from "./compression/dwa/section_stream.cp";

export {
    AcCompression,
    DwaHeader,
    compress as compressDwa,
    decompress as decompressDwa,
} from "./compression/dwa/mod.cp";

// --- Blocks, Chunks, Lines, Deep Data, Reader & Writer ---
export {
    Sample,
    readSamplesIntoF32,
    readSamplesIntoF16,
    readSamplesIntoU32,
    writeF32SamplesAs,
    writeF16SamplesAs,
    writeU32SamplesAs,
} from "./block/samples.cp";

export {
    CompressedScanLineBlock,
    CompressedTileBlock,
    CompressedDeepScanLineBlock,
    CompressedDeepTileBlock,
    CompressedBlock,
    Chunk,
} from "./block/chunk.cp";

export {
    LineIndex,
    LineRef,
    LineRefMut,
    LineRange,
    enumerateBlockLines,
} from "./block/lines.cp";

export {
    BlockIndex,
    UncompressedBlock,
} from "./block/mod.cp";

export {
    ProgressCallback,
    LayerFilter,
    BlockReader,
} from "./block/reader.cp";

export {
    BlockWriter,
} from "./block/writer.cp";

export {
    DeepSampleCountTable,
    compressDeepBuffer,
    decompressDeepBuffer,
    DeepScanLineBlock,
    DeepRgbaSample,
    compositeDeepSamplesFrontToBack,
    sortDeepSamplesByDepth,
} from "./block/deep.cp";

// --- High-Level Image API ---
export {
    NoneMore,
    RgbF32,
    RgbaF32,
    RgbF16,
    RgbaF16,
    RgbaSample,
    linearToSrgb,
    srgbToLinear,
} from "./image/recursive.cp";

export {
    ChannelGroup,
    ChannelGroups,
    extractPrefix,
    extractLeafName,
} from "./image/channel_groups.cp";

export {
    CropMode,
    CropWindow,
    detectCropWindowRgbaF32,
    detectCropWindowF32,
    cropSamplesF32,
    cropSamplesF16,
    cropSamplesU32,
    cropRgbaF32,
} from "./image/crop.cp";

export {
    PixelVecRgbaF32,
    PixelVecRgbF32,
    PixelVecRgbaF16,
    PixelVecRgbF16,
} from "./image/pixel_vec.cp";

export {
    Blocks,
    Encoding,
    FlatSamples,
    AnyChannel,
    AnyChannels,
    Layer,
    FlatImage,
    RgbaImage,
    RgbImage,
} from "./image/mod.cp";

export {
    LevelData,
    RipMaps,
    Levels,
    downsampleBoxF32,
    downsampleBoxF16,
    downsampleFlatSamples,
    generateMipMaps,
    generateRipMaps,
} from "./image/levels.cp";

export {
    chromaticitiesRec709,
    chromaticitiesRec2020,
    chromaticitiesAcesCg,
    chromaticitiesAces2065,
    chromaticitiesDisplayP3,
    rgbToXyzMatrix,
    invertMatrix3x3,
    xyzToRgbMatrix,
    transformRgb,
    mulMatrix3x3,
    applyExposureRgb,
    toneMapReinhard,
    toneMapAcesFilmic,
    rgbaHdrToSrgb8,
    srgb8ToLinearRgba,
    premultiplyAlpha,
    unpremultiplyAlpha,
} from "./image/color.cp";

export {
    Vec3F32,
    CubeFace,
    CubeFaceCoord,
    latLongAnglesToDirection,
    directionToLatLongAngles,
    latLongPixelToDirection,
    directionToLatLongPixel,
    directionToCubeFace,
    cubeFaceToDirection,
    cubeFaceCoordToStripPixel,
    sampleBilinearRgba,
    sampleEnvMapRgba,
    cubeMapToLatLong,
} from "./image/envmap.cp";

export {
    defaultViewName,
    viewFromChannelName,
    removeViewName,
    insertViewName,
    channelIndicesInView,
    areViewCounterparts,
} from "./image/stereo.cp";

export {
    flipHorizontalRgba,
    flipVerticalRgba,
    rotate90CwRgba,
    rotate90CcwRgba,
    resizeBilinearRgba,
    BlendMode,
    compositeRgbaInPlace,
    alignDataWindowToDisplayWindow,
} from "./image/transform.cp";

export {
    ChannelStats,
    computeStatsF32,
    computeStatsFlatSamples,
    logAverageLuminance,
    ImageDiffMetrics,
    compareBuffersF32,
} from "./image/stats.cp";

export {
    generatePreviewFromRgbaF32,
    fitPreviewSize,
} from "./image/preview.cp";

export {
    DeepRgbaImage,
} from "./image/deep_image.cp";

export {
    sanitizeNonFiniteRgba,
    clampRgbRange,
    extractBrightPassRgba,
    boxBlurRgba,
    gaussianBlurRgba,
    sobelLuminanceGradient,
} from "./image/filter.cp";

export {
    ReadConfig,
    readMetaDataFromSlice,
    readMetaDataFromFile,
    readAllFlatLayersFromSlice,
    readFirstFlatLayerFromSlice,
    layerToRgbaF32,
    layerToRgbF32,
    readFirstRgbaLayerFromSlice,
    readFirstRgbLayerFromSlice,
    readAllFlatLayersFromFile,
    readFirstFlatLayerFromFile,
    readFirstRgbaLayerFromFile,
} from "./image/read/mod.cp";

export {
    ChannelRequest,
    ExtractedChannel,
    ExtractedChannels,
    extractSpecificChannelsFromLayer,
    readSpecificChannelsFromSlice,
    readSpecificChannelsFromNamedLayer,
} from "./image/read/specific_channels.cp";

export {
    MultiLevelChannel,
    MultiLevelLayer,
    readAllLevelsFromSlice,
} from "./image/read/levels.cp";

export {
    ReadBuilder,
    read,
} from "./image/read/builder.cp";

export {
    writeFlatImageToBuffer,
    writeRgbaF32ToBuffer,
    writeRgbF32ToBuffer,
    writeRgbaImageToBuffer,
    writeRgbImageToBuffer,
    writeFlatImageToFile,
    writeRgbaFile,
    writeRgbFile,
} from "./image/write/mod.cp";

export {
    WriteBuilder,
    write,
    writeMultiLevelLayerToBuffer,
} from "./image/write/builder.cp";
