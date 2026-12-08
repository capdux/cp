// Source: npm/ai@7.1.1 (https://github.com/vercel/ai, Apache-2.0) | Upstream LOC: 55347 -> CP LOC: 48532 (87.7%)
//
// Pure CP port of `ai@7.1.1` (Vercel AI SDK).

pub const AI_SDK_VERSION: string = "7.1.1";

export {
    AI_ERROR_MARKER_PREFIX, AIErrorKind, RetryErrorReason, ModelTypeKind, ErrorHeader,
    ErrorResponseSummary, ErrorUsageSummary, AIError, AIErrorChain, errorKindName,
    errorKindMarker, retryReasonName, modelTypeName, isHttpStatusRetryable, aiSdkError,
    APICallErrorParams, apiCallError, downloadError, emptyResponseBodyError, invalidArgumentError,
    invalidDataContentError, invalidMessageRoleError, invalidPromptError, invalidResponseDataError, invalidToolInputError,
    jsonParseError, loadApiKeyError, loadSettingError, messageConversionError, noContentGeneratedError,
    noImageGeneratedError, NoObjectGeneratedParams, noObjectGeneratedError, noOutputGeneratedError, noSpeechGeneratedError,
    noTranscriptGeneratedError, noVideoGeneratedError, noSuchModelError, noSuchProviderError, noSuchToolError,
    retryError, toolCallRepairError, tooManyEmbeddingValuesError, typeValidationError, unsupportedFunctionalityError,
    unsupportedModelVersionError, abortError, timeoutError, isAISDKError, isAPICallError,
    isDownloadError, isEmptyResponseBodyError, isInvalidArgumentError, isInvalidDataContentError, isInvalidMessageRoleError,
    isInvalidPromptError, isInvalidResponseDataError, isInvalidToolInputError, isJSONParseError, isLoadAPIKeyError,
    isLoadSettingError, isMessageConversionError, isNoContentGeneratedError, isNoImageGeneratedError, isNoObjectGeneratedError,
    isNoOutputGeneratedError, isNoSpeechGeneratedError, isNoSuchModelError, isNoSuchProviderError, isNoSuchToolError,
    isNoTranscriptGeneratedError, isNoVideoGeneratedError, isRetryError, isToolCallRepairError, isTooManyEmbeddingValuesError,
    isTypeValidationError, isUnsupportedFunctionalityError, isUnsupportedModelVersionError, isAbortError, isTimeoutError,
    isRetryableError, getErrorMessage, hasErrorMarker,
} from "./errors.cp";

export {
    DEFAULT_ID_ALPHABET, DEFAULT_ID_SIZE, IdGeneratorOptions, IdGenerator, createIdGenerator,
    generateId, generatePrefixedId, generateUuidV4, encodeBase64, encodeBase64Url,
    decodeBase64, isValidBase64, ParsedDataUrl, parseDataUrl, formatDataUrl,
    detectMediaType, mediaTypeFromExtension, extensionFromMediaType, SseEvent, SseParser,
    parseSseStream, formatSseEvent, formatSseData, formatSseComment, StringStream,
    HeaderPair, HeadersMap, combineHeaders, estimateTokens, truncateToTokenBudget,
    isHttpUrl, isDataUrl, joinUrl, startsWith, endsWith,
    containsStr, indexOfChar, lastIndexOfChar, eqlIgnoreCase, trimWhitespace,
    toLowerAlloc, toUpperAlloc, escapeJsonString, appendEscapedJsonString, fnv1aHash64,
    currentTimeMs, isUtf8Valid, stripMarkdownCodeFence,
} from "./util.cp";

export {
    LogLevel, logLevelRank, logLevelName, parseLogLevel, LogField,
    LogEntry, REDACTED_PLACEHOLDER, DEFAULT_SENSITIVE_KEYS, isSensitiveKey, redactFieldValue,
    redactTextAlloc, LoggerOptions, Logger, createLogger, noopLogger,
    memoryLogger,
} from "./logger.cp";

export {
    AbortSignal, AbortController, combineAbortSignals, RateLimitInfo, parseRetryAfterMs,
    parseRateLimitHeaders, BackoffStrategy, RetryOptions, calculateBackoffDelay, delayMs,
    RetryAttemptRecord, RetryOutcome, RetryAttemptFn, executeWithRetry, shouldRetryHttpStatus,
    CircuitState, CircuitBreakerConfig, CircuitBreaker,
} from "./retry.cp";

export {
    JSONKind, JSONEntry, JSONValue, jsonKindName, jsonEqual,
    cloneJson, mergeJsonObjects, jsonGetPath, stringifyJson, stringifyJsonPretty,
    parseJson, FinishReason, finishReasonName, parseFinishReason, InputTokenDetails,
    OutputTokenDetails, LanguageModelUsage, addLanguageModelUsage, EmbeddingModelUsage, CallWarningKind,
    CallWarning, ProviderMetadataEntry, ProviderMetadata, ResponseMetadata, RequestMetadata,
    SourceKind, Source, GeneratedFile, CallSettings, ModelToolSpec,
    ModelToolChoiceKind, ModelToolChoice, ResponseFormatKind, ModelResponseFormat, ModelPromptMessage,
    LanguageModelV2CallOptions, ModelContentKind, ModelContentPart, LanguageModelV2GenerateResult, ModelStreamPartKind,
    LanguageModelV2StreamPart, LanguageModelV2StreamResult, DoGenerateFn, DoStreamFn, LanguageModelV2,
    EmbeddingModelV2CallOptions, EmbeddingModelV2Result, DoEmbedFn, EmbeddingModelV2, ImageModelV2CallOptions,
    ImageModelV2Result, DoGenerateImageFn, ImageModelV2, SpeechModelV2CallOptions, SpeechModelV2Result,
    DoGenerateSpeechFn, SpeechModelV2, TranscriptionModelV2CallOptions, ModelTranscriptSegment, TranscriptionModelV2Result,
    DoTranscribeFn, TranscriptionModelV2, VideoModelV2CallOptions, VideoModelV2Result, DoGenerateVideoFn,
    VideoModelV2, RerankingModelV2CallOptions, ModelRankedItem, RerankingModelV2Result, DoRerankFn,
    RerankingModelV2,
} from "./types.cp";

export {
    JsonSchemaType, schemaTypeName, SchemaProperty, JsonSchema, stringSchema,
    numberSchema, integerSchema, booleanSchema, nullSchema, anySchema,
    enumSchema, arraySchema, objectSchema, nullableSchema, Schema,
    jsonSchema, asSchema, schemaToJsonValue, ValidationIssue, ValidationResult,
    validateAgainstSchema, SafeParseResult, safeParseJSON, PartialJsonState, PartialJsonResult,
    fixJson, parsePartialJson, RepairTextResult, RepairTextFn, defaultRepairJsonText,
} from "./schema.cp";

export {
    MessageRole, messageRoleName, parseMessageRole, ContentPartKind, ContentPart,
    CoreMessage, systemMessage, userMessage, userPartsMessage, assistantMessage,
    assistantPartsMessage, toolResultMessage, PromptInput, PromptMode, StandardizedPrompt,
    PromptValidationResult, validatePrompt, standardizePrompt, convertToModelMessages, PruneStrategy,
    PruneMessagesOptions, pruneMessages, appendResponseMessages, extractAllTextFromMessages, estimatePromptTokens,
    cloneCoreMessage,
} from "./prompt.cp";

export {
    ToolChoiceKind, ToolChoice, ToolExecutionOptions, ToolExecOutput, ToolExecuteFn,
    ToolNeedsApprovalFn, ToolInputExample, ToolDefinition, defineTool, dynamicTool,
    ToolSet, ToolCall, ToolResult, ToolApprovalStatus, ToolApprovalRequest,
    ToolApprovalResponse, RepairToolCallContext, RepairedToolCall, RepairToolCallFn, parseToolCall,
    ExecuteToolCallResult, executeToolCall, ToolSearchResult, toolSearch,
} from "./tool.cp";

export {
    SpanStatusCode, SpanKind, spanStatusName, spanKindName, TelemetryMetadataEntry,
    TelemetrySettings, SpanAttribute, SpanEvent, SpanContext, Span,
    Tracer, assembleOperationName, getBaseTelemetryAttributes, selectTelemetryAttributes,
} from "./telemetry.cp";

export {
    StepSummary, StopConditionKind, CustomStopFn, StopCondition, stepCountIs,
    hasToolCall, maxTotalTokens, finishReasonIs, customStopCondition, isStopConditionMet,
    defaultStopConditions, defaultAgentStopConditions, PrepareStepContext, PrepareStepResult, PrepareStepFn,
} from "./stop_condition.cp";

export {
    OutputSpecKind, OutputSpec, OutputParseResult, parseCompleteOutput, PartialOutputParseResult,
    parsePartialOutput, injectJsonInstruction,
} from "./output.cp";

export {
    StepResult, OnStepFinishFn, OnGenerateFinishFn, GenerateTextOptions, GenerateTextResult,
    calculateTokensPerSecond, generateText,
} from "./generate_text.cp";

export {
    TextStreamPartKind, textStreamPartKindName, TextStreamPart, SmoothChunkingMode, SmoothStreamOptions,
    SmoothStream, collectTextFromStreamParts, collectReasoningFromStreamParts, filterTextDeltas, TextStreamResponse,
    createTextStreamResponse,
} from "./text_stream.cp";

export {
    OnStreamChunkFn, OnStreamErrorFn, OnStreamFinishFn, StreamTextOptions, StreamTextResult,
    streamText,
} from "./stream_text.cp";

export {
    ObjectOutputStrategy, GenerateObjectMode, GenerateObjectOptions, GenerateObjectResult, generateObject,
    StreamObjectResult, streamObject,
} from "./generate_object.cp";

export {
    EmbedOptions, EmbedResult, EmbedManyOptions, EmbedManyResult, embed,
    embedMany, dotProduct, l2Norm, l1Norm, cosineSimilarity,
    euclideanDistance, manhattanDistance, normalizeVector, meanPooling, SimilarItem,
    topKSimilar,
} from "./embed.cp";

export {
    ImageSize, parseImageSize, AspectRatio, parseAspectRatio, GenerateImageOptions,
    GenerateImageResult, generateImage,
} from "./generate_image.cp";

export {
    AudioFormat, audioFormatName, audioFormatMediaType, parseAudioFormat, GeneratedAudioFile,
    GenerateSpeechOptions, GenerateSpeechResult, generateSpeech, estimateSpeechDurationMs,
} from "./generate_speech.cp";

export {
    TranscriptionSegment, TranscribeOptions, TranscriptionResult, transcribe, formatTimestamp,
    segmentsToSrt, segmentsToVtt, mergeAdjacentSegments,
} from "./transcribe.cp";

export {
    VideoResolution, parseVideoResolution, GeneratedVideoFile, GenerateVideoOptions, GenerateVideoResult,
    generateVideo,
} from "./generate_video.cp";

export {
    RankedDocument, RerankOptions, RerankResult, rerank, sortRankedDocumentsDesc,
    minMaxNormalizeScores, reciprocalRankFusion,
} from "./rerank.cp";

export {
    LanguageEntry, KNOWN_LANGUAGES, getLanguageName, isValidLanguageCode, GlossaryEntry,
    TranslateOptions, TranslateResult, translate, TranslateManyResult, translateMany,
} from "./translate.cp";

export {
    ExtractExample, ExtractOptions, ExtractResult, extract, ExtractBatchResult,
    extractBatch, chunkDocument,
} from "./extract.cp";

export {
    DecisionOption, DecideOptions, DecideResult, decide,
} from "./decide.cp";

export {
    BatchStatus, batchStatusName, BatchRequestItem, BatchResultItem, BatchProgress,
    OnBatchProgressFn, BatchOptions, BatchJobResult, runBatch, serializeBatchRequestsJsonl,
    parseBatchResultsJsonl,
} from "./batch.cp";

export {
    RealtimeSessionState, realtimeStateName, TurnDetectionMode, turnDetectionModeName, VadConfig,
    RealtimeAudioFormat, realtimeAudioFormatName, RealtimeSessionConfig, RealtimeEventKind, realtimeEventName,
    parseRealtimeEventKind, RealtimeEvent, parseRealtimeEventJson, RealtimeConversationItem, RealtimeSession,
    computePcm16RmsEnergy, isPcm16SpeechFrame,
} from "./realtime.cp";

export {
    AgentSettings, AgentCallParameters, AgentMemory, ToolLoopAgent,
} from "./agent.cp";

export {
    UIMessageRole, uiMessageRoleName, UIMessagePartKind, ToolInvocationState, toolInvocationStateName,
    UIMessagePart, UIMessage, ChatStatus, chatStatusName, Chat,
    convertUIMessagesToCoreMessages, CompletionState, ExperimentalObjectState,
} from "./ui.cp";

export {
    UI_MESSAGE_STREAM_PROTOCOL_HEADER, UI_MESSAGE_STREAM_PROTOCOL_VERSION, UI_MESSAGE_STREAM_DONE_MARKER, UIMessageStreamPartKind, uiStreamPartKindName,
    parseUIStreamPartKind, UIMessageStreamPart, encodeUIMessageStreamPartJson, decodeUIMessageStreamPartJson, UIMessageStream,
    createUIMessageStream, parseUIMessageStreamSse, UIMessageStreamResponse, createUIMessageStreamHeaders, createUIMessageStreamResponse,
    textStreamPartsToUIMessageStream,
} from "./ui_message_stream.cp";

export {
    TransformParamsFn, PostGenerateFn, PostStreamFn, LanguageModelMiddleware, wrapLanguageModel,
    defaultSettingsMiddleware, ExtractReasoningOptions, ExtractedReasoning, extractReasoningTags, extractReasoningMiddleware,
    simulateStreamingMiddleware, extractJsonMiddleware, addToolInputExamplesMiddleware,
} from "./middleware.cp";

export {
    NamedLanguageModel, NamedEmbeddingModel, NamedImageModel, NamedSpeechModel, NamedTranscriptionModel,
    NamedVideoModel, NamedRerankingModel, CustomProviderConfig, ProviderV2, customProvider,
    ParsedModelId, parseRegistryModelId, ProviderRegistry, createProviderRegistry, UploadFileOptions,
    UploadFileResult, prepareFileUpload, UploadSkillOptions, UploadSkillResult, prepareSkillUpload,
} from "./registry.cp";

export {
    MockLanguageModelConfig, createMockLanguageModel, mockTextResponse, mockToolCallResponse, mockStreamTextChunks,
    getMockLanguageModelGenerateCallCount, getMockLanguageModelLastTemperature, createMockEmbeddingModel, createMockImageModel, createMockSpeechModel,
    createMockTranscriptionModel, createMockVideoModel, createMockRerankingModel,
} from "./mock_model.cp";

export {
    createAgentUIStreamResponse, PipelineStageTrace, SequentialPipelineResult, runSequentialAgentPipeline, ToolBudgetGuard,
    AgentCheckpoint, serializeAgentCheckpoint, restoreAgentCheckpoint,
} from "./agent_orchestrator.cp";

export {
    PI, TWO_PI, MIN_DB, EPSILON, DspAudioFormat,
    AudioStats, linearToDb, dbToLinear, clampF32, clampF64,
    pcm16ToFloat32, float32ToPcm16, floatSampleToI16, pcm16BytesToFloat32, float32ToPcm16Bytes,
    computeAudioStats, DownmixMode, stereoToMono, monoToStereo, monoToStereoPanned,
    linearResample, removeDcOffset, DcBlocker, applyPreEmphasis, applyDeEmphasis,
    BiquadKind, BiquadFilter, normalizePeak, normalizeRms, AgcConfig,
    AutomaticGainControl, SilenceTrimConfig, SilenceTrimBounds, findSpeechBounds, trimSilence,
    VadState, VadEventKind, DspVadConfig, VadFrameResult, SpeechSegment,
    HybridVad, computeFrameEnergyDb, computeFrameZcr, AudioFrame, AudioFrameChunker,
    freeAudioFrames, generateSineWaveFloat32, generateSineWavePcm16, generateChirpPcm16, generateDualTonePcm16,
    generateWhiteNoiseFloat32, DTMF_ROW_FREQS, DTMF_COL_FREQS, DTMF_KEYPAD, goertzelMagnitudeSq,
    goertzelPowerDb, DtmfDetection, detectDtmfTone, decodeDtmfSequence, generateDtmfTonePcm16,
    VoicePipelineConfig, VoicePipelineResult, VoiceDspPipeline, WindowKind, generateWindow,
    applyWindowInPlace, softClipTanh, crossfadeConcat, WavHeader, encodeWavPcm16,
    parseDspWavHeader,
} from "./audio_dsp.cp";

export {
    BatchPriority, priorityRank, ScheduledBatchItem, BatchPriorityQueue, hashBatchRequest,
    DeadLetterEntry, DeadLetterQueue, LatencyPercentiles, computeLatencyPercentiles,
} from "./batch_scheduler.cp";

export {
    mapAnthropicStopReason, parseAnthropicUsage, parseAnthropicMessageResponse, parseAnthropicSseStream,
} from "./compat_anthropic.cp";

export {
    mapGeminiFinishReason, serializeToGeminiRequest, parseGeminiUsage, parseGeminiResponse, parseGeminiSseStream,
} from "./compat_google.cp";

export {
    parseOpenAIChatResponse, mapOpenAIFinishReason, parseOpenAIUsage, parseOpenAIChatSseStream, parseOpenAIEmbeddingResponse,
} from "./compat_openai.cp";

export {
    NodeMetadataEntry, NodeMetadata, ConversationNode, SiblingInfo, NodeSearchOptions,
    NodeSearchHit, BranchDiffKind, branchDiffKindName, BranchDiffEntry, BranchDiffResult,
    PruneResult, TreeStats, TreeValidationResult, ConversationTree, BranchPointInfo,
    formatBranchDiffReport,
} from "./conversation_tree.cp";

export {
    FilterOp, MetadataPredicate, FilterCombinator, MetadataFilter, DistanceMetric,
    VectorRecord, VectorSearchHit, VectorQueryOptions, InMemoryVectorStore, Bm25Document,
    Bm25Index, tokenizeForBm25, hybridFuseSearchHits, TextSplitOptions, TextChunk,
    splitTextRecursive, CachedEmbeddingEntry, EmbeddingCache,
} from "./embedding_index.cp";

export {
    exactMatchScore, normalizedMatchScore, normalizeEvalText, levenshteinDistance, levenshteinSimilarity,
    TokenF1Score, tokenF1Score, rougeLScore, EvalCaseResult, EvalSummary,
    summarizeEvalResults,
} from "./eval_harness.cp";

export {
    ModelPricing, MODEL_PRICING_CATALOG, lookupModelPricing, CostEstimate, estimateUsageCostUsd,
    GatewayOptions, GatewayProviderMetadata, GatewayClient, createGateway,
} from "./gateway.cp";

export {
    GenerateEventKind, generateEventKindName, GenerateLifecycleEvent, GenerateEventListenerFn, GenerateEventBus,
    extractTextContent, ReasoningOutputPart, extractReasoningParts, extractReasoningText, extractFilesFromContent,
    extractSourcesFromContent, isToolExecutionAllowedForFinishReason, filterActiveTools, CollectedToolApprovals, collectToolApprovalsFromMessages,
    partitionToolCallsByApproval, GenerationMetricsSummary, summarizeGenerationSteps, resolveGeneratedFileData, formatStepReport,
} from "./generate_text_events.cp";

export {
    CallSettingsConstraints, PreparedCallSettings, prepareCallSettings, MessageNormalizationOptions, MessageNormalizationStats,
    NormalizedMessagesResult, normalizeResponseMessages, CacheProviderKind, cacheProviderName, CacheTtlKind,
    cacheTtlName, CacheBreakpointPlacement, CacheBreakpoint, CacheInjectionOptions, CacheInjectionResult,
    injectPromptCacheBreakpoints, ModelPricingRates, StepBudgetLimits, StepUsageSample, BudgetProjection,
    StepBudgetProjector, SanitizeStatus, sanitizeStatusName, SanitizedToolArguments, sanitizeToolArgumentsJson,
    findMissingRequiredToolArgs, coerceToolArgBool, coerceToolArgInt, coerceToolArgFloat, ToolArgSanitizeBatchStats,
    ToolArgSanitizeBatchResult, sanitizeToolArgumentsBatch,
} from "./generate_text_helpers.cp";

export {
    PiiKind, piiKindName, piiKindRedactionTag, piiKindSeverity, RedactionStrategy,
    PiiMatch, PiiDetectionConfig, PiiCountBreakdown, PiiRedactionResult, validateLuhn,
    detectCardNetwork, KNOWN_API_KEY_PREFIXES, detectPii, redactPii, InjectionRiskLevel,
    injectionRiskName, InjectionCategory, injectionCategoryName, InjectionFinding, InjectionScanConfig,
    InjectionScanResult, scanPromptInjection, TopicPolicyMode, TopicAction, TopicRule,
    TopicMatch, TopicClassificationResult, classifyTopics, LexiconMatch, LexiconFilterResult,
    filterBlockedTerms, ClaimSupportStatus, claimSupportName, SentenceGrounding, GroundingConfig,
    GroundingReport, checkResponseGrounding, GuardrailVerdict, guardrailVerdictName, GuardrailStage,
    guardrailStageName, GuardrailAuditEntry, GuardrailAuditStats, GuardrailAuditLog,
} from "./guardrails_engine.cp";

export {
    escapeJsonPointerToken, unescapeJsonPointerToken, splitJsonPointer, resolveJsonPointer, JsonPatchOpKind,
    patchOpName, JsonPatchOp, applyJsonPatch, diffJson, applyJsonMergePatch,
} from "./json_patch.cp";

export {
    parseJsonSchemaFromValue, parseJsonSchemaString, toOpenAIStrictSchema, generateSampleFromSchema,
} from "./json_schema_compiler.cp";

export {
    MCP_PROTOCOL_VERSION, JSONRPC_VERSION, JsonRpcRequest, JsonRpcError, JsonRpcResponse,
    parseJsonRpcResponse, McpToolDescriptor, McpResourceDescriptor, McpPromptDescriptor, McpServerCapabilities,
    McpClient,
} from "./mcp_client.cp";

export {
    MemoryKind, memoryKindName, parseMemoryKind, MemoryItem, MemoryScoreWeights,
    MemoryScoreBreakdown, ScoredMemoryHit, clampUnit, exponentialRecencyDecay, lexicalMemoryRelevance,
    scoreMemoryItem, WorkingMemoryConfig, WorkingMemory, RecallOptions, ConsolidationOptions,
    ConsolidationReport, EpisodicMemoryStore, SemanticFact, SemanticFactStore, KnowledgeGraphTriple,
    GraphNeighborNode, GraphPathResult, KnowledgeGraphStore, serializeMemoryStoreJson, MemoryImportStats,
    deserializeMemoryStoreJson, AgentMemoryManager,
} from "./memory_store.cp";

export {
    defaultInstructionsMiddleware, CachedModelResponse, ResponseCache, TokenBucketLimiter, GuardrailRule,
    GuardrailReport, evaluateGuardrails, FailoverResult, generateWithFailover,
} from "./middleware_extended.cp";

export {
    ModelModality, modelModalityName, ModelTier, modelTierName, ModelCapabilities,
    ModelCatalogEntry, AI_MODEL_CATALOG, findCatalogModel, ModelQueryFilter, queryModelCatalog,
    selectCheapestModel, selectLargestContextModel, ModelCompatibilityReport, checkCallCompatibility,
} from "./model_catalog.cp";

export {
    ImageDimensions, parsePngDimensions, parseGifDimensions, parseJpegDimensions, parseImageDimensions,
    ScaledDimensions, fitDimensionsWithinBox, parseSubtitleTimestampSeconds, parseSrtSubtitles, parseVttSubtitles,
} from "./multimodal_codec.cp";

export {
    TRACE_FLAG_SAMPLED, MAX_TRACESTATE_ENTRIES, TraceParent, parseTraceParent, formatTraceParent,
    generateTraceIdBytes, generateSpanIdBytes, createChildTraceParent, TraceStateEntry, TraceState,
    parseTraceState, formatTraceState, ObsSpanKind, SpanStatus, AttrValueKind,
    ObsSpanAttribute, ObsSpanEvent, TraceSpan, SpanNode, SpanTree,
    buildSpanTree, computeCriticalPathMs, getCriticalPathSpanIds, WaterfallOptions, renderTraceWaterfallAscii,
    renderTraceWaterfallJson, ObsModelPricing, DEFAULT_MODEL_PRICING, estimateModelCostUsd, ObsLatencyPercentiles,
    ModelStats, ToolStats, ObservabilityAggregator, computeObsLatencyPercentiles, AnomalyKind,
    AnomalySeverity, AnomalyConfig, AnomalyAlert, AnomalyDetector, OtlpResourceInfo,
    buildOtlpTracePayloadJson, bytesToHexLower, InMemorySpanCollector, SamplingDecision, TraceIdRatioSampler,
    TailSamplingPolicy, evaluateTailSampling, BaggageMember, W3CBaggage, parseBaggage,
    formatBaggage,
} from "./observability_trace.cp";

export {
    DataContentKind, NormalizedDataContent, normalizeDataContentFromString, ToolModelOutputKind, ToolModelOutput,
    createToolModelOutput, serializeToOpenAIChatRequest, serializeToAnthropicMessagesRequest,
} from "./prompt_converter.cp";

export {
    TemplateVar, renderPromptTemplate, FewShotExample, SystemPromptBuilder, wrapInXmlDelimiter,
} from "./prompt_templates.cp";

export {
    OpenAIImageQuality, openAIImageQualityName, OpenAIImageStyle, openAIImageStyleName, OpenAIImageResponseFormat,
    openAIImageResponseFormatName, OpenAIImageOutputFormat, openAIImageOutputFormatName, OpenAIImageBackground, openAIImageBackgroundName,
    OpenAIImageModeration, openAIImageModerationName, OpenAIImageRequest, OpenAIImageValidationIssue, isGptImageModel,
    validateOpenAIImageRequest, serializeOpenAIImageRequest, OpenAIImageItem, OpenAIImageInputTokenDetails, OpenAIImageUsage,
    OpenAIImageResponse, parseOpenAIImageUsage, parseOpenAIImageResponse, extractOpenAIImageFiles, OpenAISpeechFormat,
    openAISpeechFormatName, openAISpeechContentType, OPENAI_SPEECH_VOICES, isKnownOpenAISpeechVoice, OpenAISpeechRequest,
    validateOpenAISpeechRequest, serializeOpenAISpeechRequest, OpenAITranscriptionFormat, openAITranscriptionFormatName, OpenAITranscriptionRequest,
    FormField, buildOpenAITranscriptionFormFields, OpenAITranscriptionWord, OpenAITranscriptionSegment, OpenAITranscriptionUsage,
    OpenAITranscriptionResponse, parseOpenAITranscriptionWords, parseOpenAITranscriptionSegments, parseOpenAITranscriptionResponse, ElevenLabsOutputFormat,
    elevenLabsOutputFormatName, ElevenLabsTextNormalization, elevenLabsTextNormalizationName, ElevenLabsVoiceSettings, ElevenLabsRequest,
    buildElevenLabsEndpointUrl, serializeElevenLabsRequest, ElevenLabsCharAlignment, ElevenLabsWordTiming, ElevenLabsAlignmentResult,
    ElevenLabsWithTimestampsResponse, parseElevenLabsAlignment, groupElevenLabsCharsIntoWords, parseElevenLabsWithTimestampsResponse, DeepgramListenOptions,
    buildDeepgramQueryUrl, DeepgramWord, DeepgramAlternative, DeepgramChannel, DeepgramUtterance,
    DeepgramMetadata, DeepgramResponse, parseDeepgramWords, parseDeepgramChannels, parseDeepgramUtterances,
    parseDeepgramResponse, formatDeepgramDiarizedTranscript, AssemblyAIStatus, assemblyAIStatusName, parseAssemblyAIStatus,
    AssemblyAITranscriptRequest, validateAssemblyAIRequest, serializeAssemblyAIRequest, AssemblyAIWord, AssemblyAIUtterance,
    AssemblyAITranscriptResponse, parseAssemblyAIWords, parseAssemblyAIUtterances, parseAssemblyAITranscriptResponse, AssemblyAIPollAction,
    AssemblyAIPollPolicy, AssemblyAIPollDecision, evaluateAssemblyAIPollStatus, AssemblyAIWebhookPayload, parseAssemblyAIWebhookPayload,
    verifyAssemblyAIWebhookHeader,
} from "./provider_audio_media.cp";

export {
    mapBedrockStopReason, serializeToBedrockConverseRequest, parseBedrockUsage, parseBedrockConverseResponse, EventStreamMessage,
    decodeEventStreamFrame,
} from "./provider_bedrock.cp";

export {
    mapCohereFinishReason, serializeToCohereChatV2Request, parseCohereChatV2Response, serializeToCohereRerankRequest, parseCohereRerankResponse,
} from "./provider_cohere.cp";

export {
    withoutTrailingSlash, percentEncodeUriComponent, percentDecodeUriComponent, QueryParam, buildUrlWithQuery,
    MultipartField, MultipartPayload, buildMultipartFormData, ResolvedSetting, loadApiKey,
    loadOptionalSetting, JsonEventStreamItem, parseJsonEventStream,
} from "./provider_http.cp";

export {
    MistralFimRequest, serializeMistralFimRequest, serializeMistralChatRequest, parseMistralChatResponse, parseMistralSseStream,
} from "./provider_mistral.cp";

export {
    DeepSeekModelCapabilities, isDeepSeekReasonerModel, getDeepSeekModelCapabilities, DeepSeekChatOptions, DeepSeekSerializedRequest,
    serializeDeepSeekChatRequest, DeepSeekFimRequest, validateDeepSeekFimRequest, serializeDeepSeekFimRequest, DeepSeekFimResponse,
    parseDeepSeekFimResponse, DeepSeekCacheMetrics, extractDeepSeekCacheMetrics, parseDeepSeekUsage, parseDeepSeekChatResponse,
    parseDeepSeekSseStream, SearchMode, searchModeName, parseSearchMode, SearchSourceType,
    searchSourceTypeName, SearchSource, SearchParameters, XaiReasoningEffort, xaiReasoningEffortName,
    isXaiReasoningModel, XaiChatOptions, XaiSerializedRequest, serializeXaiChatRequest, XaiDeferredStatus,
    XaiDeferredInitResponse, XaiDeferredPollResult, buildXaiDeferredPollUrl, parseXaiDeferredInitResponse, parseXaiDeferredPollResponse,
    XaiCitation, extractXaiCitations, xaiCitationsToSources, XaiUsageMetrics, parseXaiUsage,
    parseXaiChatResponse, parseXaiSseStream,
} from "./provider_xai_deepseek.cp";

export {
    RagMetadataField, RagDocument, RagChunkLevel, RagChunk, DocumentStats,
    analyzeDocumentText, extractLeadingMarkdownTitle, ingestAndEnrichDocument, MarkdownSection, splitMarkdownSections,
    HierarchicalChunkOptions, HierarchicalChunkResult, HierarchicalChunker, ContextualHeaderConfig, summarizeLeadingContext,
    buildContextualHeaderForChunk, injectContextualHeaders, stripContextualHeader, HydeStyle, HydePromptOptions,
    buildHydePrompt, MultiQueryOptions, buildMultiQueryPrompt, buildStepBackPrompt, buildSubQuestionDecompositionPrompt,
    parseExpandedQueries, ContextOrderingStrategy, RetrievedCandidate, ContextPackOptions, CitationSourceRef,
    PackedContextResult, jaccardTokenOverlap, reorderLostInTheMiddle, packRetrievedContext, buildGroundedRagPrompt,
    CitationSpan, extractCitationSpans, extractCitationIndices, CitationClaimCheck, CitationVerificationReport,
    verifyCitations, formatVerificationSummary, RagPipelineConfig, RagPipeline,
} from "./rag_pipeline.cp";

export {
    KeyPoolStrategy, keyPoolStrategyName, KeySlotState, keySlotStateName, ProviderTier,
    providerTierName, RateLimitErrorKind, rateLimitErrorName, isTransientServerError, CooldownPolicy,
    computeExponentialCooldownMs, SLIDING_WINDOW_BUCKETS, SLIDING_WINDOW_BUCKET_MS, SLIDING_WINDOW_SPAN_MS, WindowBucket,
    SlidingWindowTracker, EwmaHealthMetrics, ApiKeySlotConfig, maskApiKeyValue, ApiKeySlot,
    AcquiredKeyLease, PoolSummary, RateLimitPool, HedgePolicy, HedgeLeg,
    HedgePlan, planHedgedRequest, QuotaRiskLevel, quotaRiskLevelName, QuotaBottleneck,
    quotaBottleneckName, QuotaForecast, forecastQuotaExhaustion, TokenBucketPacer, ProviderBudgetShare,
    allocateProviderTokenBudget, formatQuotaForecastJson,
} from "./rate_limit_pool.cp";

export {
    linearToUlaw, ulawToLinear, encodePcm16ToUlaw, decodeUlawToPcm16, linearToAlaw,
    alawToLinear, encodePcm16ToAlaw, decodeAlawToPcm16, resamplePcm16Mono, WavInfo,
    encodePcm16ToWav, parseWavHeader, TrackedRealtimeCommand, RealtimeCommandTracker, RealtimeSetupValidation,
    validateRealtimeSetup,
} from "./realtime_audio.cp";

export {
    AudioPlaybackChunk, AudioPlaybackQueue, TranscriptEntry, PendingToolCall, RateLimitEntry,
    RealtimeErrorRecord, TurnStatus, turnStatusName, TurnRecord, BargeInRecord,
    TurnLatencyPercentiles, computeTurnLatencyPercentiles, TurnHistory, ActiveResponseStatus, activeResponseStatusName,
    ActiveTurnState, ActiveResponseState, RealtimeSessionMetrics, RealtimeReducedState, RealtimeEventTopic,
    realtimeEventTopicName, classifyEventTopic, ReduceOutcome, reduceRealtimeEvent, reduceRealtimeEvents,
    ChannelHandlerFn, ChannelSubscriber, BufferedChannelEvent, RealtimeEventChannel, StateValidationIssue,
    validateReducedState, RealtimeSessionStore,
} from "./realtime_event_reducer.cp";

export {
    WsOpcode, wsOpcodeByte, parseWsOpcode, WsFrame, encodeWsFrame,
    DecodedWsFrame, decodeWsFrame, SdpSummary, parseSdpSummary, ReconnectPolicy,
    getRealtimeToolDefinitionsJson,
} from "./realtime_transport.cp";

export {
    JsonStreamTokenKind, tokenKindName, JsonStreamErrorKind, errorKindMessage, JsonStreamPosition,
    JsonStreamToken, JsonContainerKind, ContainerExpectation, JsonContainerFrame, hexDigitValue,
    parseHex4Bytes, isHighSurrogate, isLowSurrogate, combineSurrogatePair, appendUtf8Codepoint,
    decodeJsonStringContent, ScannerLexState, StreamScannerConfig, ScannerStats, StreamJsonScanner,
    JsonPathSegmentKind, JsonPathSegment, CompiledJsonPath, ExtractedFieldEvent, FieldWatchRule,
    StreamFieldExtractor, NdjsonErrorPolicy, NdjsonRecordKind, NdjsonRecord, NdjsonStats,
    NdjsonConfig, NdjsonStreamParser, JsonLineValidation, validateSingleJsonLine, scanJsonComplete,
    scanJsonChunked, parseNdjsonComplete, formatNdjsonLines, extractAllStringsAtPath, buildJsonStreamStatsReport,
} from "./stream_json_scanner.cp";

export {
    isOutputStreamChunk, isTextOrReasoningChunk, isTerminalStreamChunk, StreamLatencyTracker, PendingToolInput,
    ToolStreamAssembler, StreamPartBuffer, RecordedStreamFrame, StreamRecorder, mergeTextStreams,
} from "./stream_orchestrator.cp";

export {
    ExtractedCodeBlock, extractMarkdownCodeBlocks, ExtractedXmlBlock, extractXmlTaggedBlocks, MarkdownHeading,
    extractMarkdownHeadings,
} from "./streaming_markdown.cp";

export {
    UIRole, UIPartKind, UIToolState, UIMessageStatus, StoreUIMessagePart,
    UIRevision, StoreUIMessage, PartDiffKind, PartDiffEntry, StructuredPartDiff,
    diffMessageParts, OptimisticTxState, OptimisticTx, StreamDeltaKind, StreamReconcileDelta,
    ReconcileStats, RegeneratePlan, StoreMetrics, MessageFilter, UIMessageStore,
    ApprovalStatus, ApprovalRiskLevel, DiffToolApprovalRequest, ApprovalPolicy, BatchApprovalResult,
    ApprovalAuditEntry, ApprovalQueueStats, ToolApprovalQueue, ExportTheme, ExportFormat,
    ExportOptions, escapeHtml, redactSensitiveText, exportChatToMarkdown, exportChatToHtml,
    exportChatToPlainText, exportChatToJson, SESSION_SNAPSHOT_SCHEMA_VERSION, SessionTabState, SessionSnapshot,
    captureSessionSnapshot, serializeSessionSnapshot, DeserializedSnapshot, deserializeSessionSnapshot,
} from "./structured_diff_ui.cp";

export {
    evaluateJsonPath, stripJsonComments, removeTrailingCommas, repairJsonMultiPass, coerceValueToSchema,
} from "./structured_output_engine.cp";

export {
    GEN_AI_SYSTEM, GEN_AI_REQUEST_MODEL, GEN_AI_REQUEST_MAX_TOKENS, GEN_AI_REQUEST_TEMPERATURE, GEN_AI_REQUEST_TOP_P,
    GEN_AI_RESPONSE_ID, GEN_AI_RESPONSE_MODEL, GEN_AI_RESPONSE_FINISH_REASONS, GEN_AI_USAGE_INPUT_TOKENS, GEN_AI_USAGE_OUTPUT_TOKENS,
    GEN_AI_OPERATION_NAME, attachGenAISemanticAttributes, redactSpanAttributes, TracingChannelMessage, TracingSubscriberFn,
    TracingChannel, MetricCounter, MetricGauge, MetricHistogram, MetricsRegistry,
} from "./telemetry_dispatcher.cp";

export {
    ScenarioStepKind, ScenarioStep, BuiltScenarioModel, ScenarioBuilder, buildMockModelFromScenario,
    FaultKind, FaultProfile, FaultInjectionEvent, FaultInjectedStream, injectStreamFaults,
    injectPartStreamFaults, SseFixtureOptions, generateOpenAISseFixture, generateAnthropicSseFixture, generateGeminiSseFixture,
    generateUIV1SseFixture, DiffOpKind, DiffLine, SnapshotCompareOptions, SnapshotDiff,
    compareSnapshots, formatUnifiedDiff, GoldenEntry, GoldenCheckResult, GoldenFixtureRegistry,
    splitSseIntoChunkSlice, MockToolStub, ToolLoopTranscriptEntry, ToolLoopRunResult, DeterministicToolLoopHarness,
    SseValidationReport, validateSseStreamFormat, ProviderFixtureMatrix, generateAllProviderFixtures, normalizeVolatileTokens,
} from "./testing_fixtures.cp";

export {
    TokenizerEncoding, ModelContextSpec, MODEL_CONTEXT_SPECS, lookupModelContextSpec, SPECIAL_TOKENS,
    TokenSegment, countTokens, countMessagesTokens, TokenBudgetReport, computeTokenBudget,
    trimMessagesToTokenBudget,
} from "./tokenizer.cp";

export {
    SandboxEntryKind, SandboxFileStat, SandboxDirectoryEntry, SandboxSession, ToolResultCache,
    executeToolBatchWithCache,
} from "./tool_caller.cp";

export {
    MathTokenKind, MathToken, MathVar, MathEvalOptions, MathEvalResult,
    evalMathExpression, SandboxGrepMatch, SandboxGrepOptions, isSafeSandboxPath, sandboxReadFile,
    sandboxWriteFile, sandboxListDir, sandboxDeleteFile, sandboxGrepFiles, Weekday,
    weekdayName, IsoDateTime, isLeapYear, daysInMonth, daysFromCivil,
    CivilDate, civilFromDays, parseIsoTimestamp, isoToUnixSeconds, unixSecondsToIso,
    formatIsoTimestamp, addSeconds, diffSeconds, dayOfWeek, dayOfYear,
    ScratchpadEntry, ScratchpadStore, SandboxToolContext, registerSandboxToolContext, unregisterSandboxToolContext,
    registerBuiltInSandboxToolsWithContext, registerBuiltInSandboxTools,
} from "./tool_sandbox_ops.cp";

export {
    UIMessageStreamOutcome, classifyUIMessageStreamOutcome, getResponseUIMessageId, getModelToolErrorText, ReadUIStreamResult,
    readUIMessageStreamToMessage, formatSseStreamWithKeepAlives, encodeLegacyDataStreamPart, decodeLegacyDataStreamLine,
} from "./ui_stream_protocol.cp";

export {
    UIMessageValidationIssue, UIMessageValidationResult, validateUIMessages, processUIMessageStreamParts, processUIMessageSseString,
    processTextStreamIntoChat, transformTextChunksToUIStreamParts, ChatTransportKind, HttpChatTransportConfig, HttpChatRequestPayload,
    buildHttpChatRequest, DirectChatTransport, createUIApiCallError,
} from "./ui_transport.cp";

export {
    XorShift64, vqClampF64, roundToI8, squaredL2Distance, vectorMeanSquareError,
    signalToQuantizationNoiseRatioDb, ScalarQuantMode, QuantizedVectorI8, ScalarQuantizer, dotI8,
    cosineI8, l2DistanceI8, compressionRatio, popcount, BinaryVector,
    quantizeBinary, quantizeBinaryMeanCentered, quantizeBinaryPerDimThresholds, hammingDistance, hammingSimilarity,
    jaccardBinarySimilarity, reconstructFromBinary, STANDARD_MATRYOSHKA_DIMS, truncateMatryoshka, truncateMatryoshkaBatch,
    matryoshkaCompressionRatio, evaluateMatryoshkaRetention, KMeansOptions, KMeansResult, kMeansCluster,
    PqConfig, PqCode, PqDistanceTable, PqCodebook, QuantizedSearchHit,
    ScalarQuantizedEntry, ScalarQuantizedIndex, BinaryQuantizedEntry, BinaryQuantizedIndex, ProductQuantizedEntry,
    ProductQuantizedIndex, IvfPartition, IvfPqIndex, QuantizationQualityReport, evaluateScalarQuantizerQuality,
    computeRecallAtK, formatQuantizationReport,
} from "./vector_quantization.cp";

export {
    ChainStage, ChainStageOutput, PromptChainResult, runPromptChain, EvaluatorOptimizerOptions,
    EvaluatorOptimizerResult, runEvaluatorOptimizer, ConsensusResult, runConsensusVote,
} from "./workflow_primitives.cp";
