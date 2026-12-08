// Comprehensive test suite for packages/ai (ai@7.1.1 Vercel AI SDK pure CP migration).
import {
    AI_SDK_VERSION,
    // Errors
    AIError,
    AIErrorKind,
    APICallErrorParams,
    ErrorHeader,
    AIErrorChain,
    apiCallError,
    noSuchToolError,
    isAPICallError,
    isRetryableError,
    // Util & Logger & Retry
    generateId,
    encodeBase64,
    decodeBase64,
    detectMediaType,
    parseSseStream,
    formatSseData,
    estimateTokens,
    memoryLogger,
    LogField,
    REDACTED_PLACEHOLDER,
    RetryOptions,
    AbortController,
    calculateBackoffDelay,
    parseRateLimitHeaders,
    executeWithRetry,
    CircuitBreaker,
    CircuitBreakerConfig,
    // Types & Schema
    JSONValue,
    JSONEntry,
    FinishReason,
    LanguageModelUsage,
    CallSettings,
    parseJson,
    stringifyJson,
    JsonSchema,
    Schema,
    SchemaProperty,
    stringSchema,
    numberSchema,
    integerSchema,
    objectSchema,
    safeParseJSON,
    parsePartialJson,
    fixJson,
    // Prompt & Tool & Stop Conditions
    CoreMessage,
    userMessage,
    assistantMessage,
    systemMessage,
    PromptInput,
    standardizePrompt,
    pruneMessages,
    PruneMessagesOptions,
    ToolSet,
    ToolDefinition,
    ToolExecOutput,
    ToolExecutionOptions,
    ToolApprovalResponse,
    defineTool,
    toolSearch,
    stepCountIs,
    hasToolCall,
    // GenerateText & StreamText & SmoothStream & GenerateObject
    OutputSpec,
    GenerateTextOptions,
    generateText,
    SmoothStreamOptions,
    SmoothStream,
    StreamTextOptions,
    streamText,
    GenerateObjectOptions,
    generateObject,
    streamObject,
    // Multimodal & Specialized
    EmbedOptions,
    EmbedManyOptions,
    embed,
    embedMany,
    cosineSimilarity,
    dotProduct,
    normalizeVector,
    GenerateImageOptions,
    generateImage,
    GenerateSpeechOptions,
    generateSpeech,
    estimateSpeechDurationMs,
    TranscribeOptions,
    transcribe,
    GenerateVideoOptions,
    generateVideo,
    RerankOptions,
    rerank,
    reciprocalRankFusion,
    TranslateOptions,
    translate,
    getLanguageName,
    ExtractOptions,
    extract,
    DecisionOption,
    DecideOptions,
    decide,
    BatchRequestItem,
    BatchOptions,
    runBatch,
    serializeBatchRequestsJsonl,
    // Realtime
    RealtimeSessionConfig,
    RealtimeSession,
    RealtimeEvent,
    parseRealtimeEventJson,
    computePcm16RmsEnergy,
    encodePcm16ToUlaw,
    decodeUlawToPcm16,
    encodePcm16ToWav,
    parseWavHeader,
    // Agent & UI & UI Message Stream
    AgentSettings,
    AgentCallParameters,
    ToolLoopAgent,
    serializeAgentCheckpoint,
    restoreAgentCheckpoint,
    Chat,
    ChatStatus,
    CompletionState,
    ExperimentalObjectState,
    UIMessageStreamPart,
    createUIMessageStream,
    parseUIMessageStreamSse,
    createUIMessageStreamResponse,
    textStreamPartsToUIMessageStream,
    // Middleware & Registry & Telemetry & Mock Models
    wrapLanguageModel,
    defaultSettingsMiddleware,
    extractReasoningMiddleware,
    ExtractReasoningOptions,
    simulateStreamingMiddleware,
    extractJsonMiddleware,
    NamedLanguageModel,
    CustomProviderConfig,
    customProvider,
    createProviderRegistry,
    TelemetrySettings,
    Tracer,
    MetricsRegistry,
    MockLanguageModelConfig,
    createMockLanguageModel,
    mockTextResponse,
    mockToolCallResponse,
    mockStreamTextChunks,
    getMockLanguageModelLastTemperature,
    createMockEmbeddingModel,
    createMockImageModel,
    createMockSpeechModel,
    createMockTranscriptionModel,
    createMockVideoModel,
    createMockRerankingModel,
    // Extended subsystems
    findCatalogModel,
    estimateUsageCostUsd,
    InMemoryVectorStore,
    VectorRecord,
    VectorQueryOptions,
    Bm25Index,
    applyJsonPatch,
    JsonPatchOp,
    diffJson,
    detectPii,
    redactPii,
    PiiDetectionConfig,
    levenshteinDistance,
    rougeLScore,
    evalMathExpression, MathEvalOptions,
    ConversationTree,
} from "../../packages/ai/src/index.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return error.TestAssertionFailed;
    }
}

fn containsSub(hay: string, needle: string): bool {
    return std.mem.indexOf(u8, hay, needle) != null;
}

fn weatherToolExec(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    * = opts;
    let city = input.getStringField("city") orelse "Unknown";
    let entries = try allocator.alloc(JSONEntry, 2);
    entries[0] = JSONEntry{ key: "city", value: JSONValue.fromString(city) };
    entries[1] = JSONEntry{ key: "tempC", value: JSONValue.fromInt(22) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn retryFlakyAttempt(attempt: usize, ctx: usize): AIError? {
    if (attempt < ctx) {
        return apiCallError(APICallErrorParams{
            message: "rate limited",
            status_code: 429,
        });
    }
    return null;
}

pub fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    try expect(strEq(AI_SDK_VERSION, "7.1.1"), "AI_SDK_VERSION is 7.1.1");

    // 1. Errors, Logger Redaction & Retry Logic
    {
        const headers: []const ErrorHeader = &.{ ErrorHeader{ name: "Retry-After", value: "3" } };
        let e = apiCallError(APICallErrorParams{
            message: "Too Many Requests",
            url: "https://api.example.com/v1/chat",
            status_code: 429,
            response_headers: headers,
        });
        try expect(isAPICallError(e), "isAPICallError");
        try expect(isRetryableError(e), "429 is retryable");
        try expect(e.isRateLimited(), "isRateLimited");
        let rl = parseRateLimitHeaders(headers);
        try expect(rl.retry_after_ms != null && rl.retry_after_ms.? == 3000, "Retry-After parsed as 3000ms");

        let retry_res = try executeWithRetry(alloc, RetryOptions{
            max_retries: 3,
            initial_delay_ms: 100,
            sleep_enabled: false,
        }, 2, retryFlakyAttempt);
        defer retry_res.deinit(alloc);
        try expect(retry_res.succeeded, "executeWithRetry succeeds on 3rd attempt");
        try expect(retry_res.attempts == 3, "executeWithRetry took 3 attempts");
        try expect(retry_res.total_delay_ms == 300, "backoff delays 100 + 200 = 300");

        let cb = CircuitBreaker.init(CircuitBreakerConfig{ failure_threshold: 2, success_threshold: 1, reset_timeout_ms: 1000 });
        cb.recordFailure(100);
        cb.recordFailure(200);
        try expect(!cb.allowRequest(500), "circuit breaker open before reset timeout");
        try expect(cb.allowRequest(1300), "circuit breaker half-open after timeout");
        cb.recordSuccess();
        try expect(cb.state == .Closed, "circuit breaker closes after success");

        let log = memoryLogger(.Debug);
        defer log.deinit(alloc);
        const fields: [2]LogField = .{ LogField{ key: "apiKey", value: "sk-secret12345" }, LogField{ key: "model", value: "gpt-4o" } };
        try log.info(alloc, "calling model", &fields);
        try expect(log.getEntries().len == 1, "logger captured 1 entry");
        try expect(strEq(log.getEntries()[0].fields[0].value, REDACTED_PLACEHOLDER), "apiKey redacted");
    }

    // 2. generateText + Telemetry Tracer
    {
        let r0 = try mockTextResponse(alloc, "Hello from pure CP AI SDK!", 12, 8);
        const resps: [1]LanguageModelV2GenerateResult = .{ r0 };
        let model = createMockLanguageModel(MockLanguageModelConfig{
            provider: "openai",
            model_id: "gpt-4o",
            generate_responses: &resps,
        });
        let tracer = Tracer.init("test-ai", true);
        defer tracer.deinit(alloc);

        let res = try generateText(alloc, GenerateTextOptions{
            model: model,
            system: "You are helpful.",
            prompt: "Say hello",
            telemetry: TelemetrySettings{ is_enabled: true, function_id: "hello-fn" },
            tracer: &tracer,
        });
        try expect(strEq(res.text, "Hello from pure CP AI SDK!"), "generateText text matches");
        try expect(res.total_usage.total_tokens == 20, "generateText usage total 20");
        try expect(tracer.spanCount() == 1, "telemetry recorded 1 span");
        let otlp = try tracer.exportOtlpJson(alloc);
        try expect(containsSub(otlp, "ai.generateText hello-fn"), "OTLP export contains operation name");
    }

    // 3. Multi-Step Tool Calling + Tool Search + Approval Flow
    {
        let city_s = stringSchema("City name");
        const props: [1]SchemaProperty = .{ SchemaProperty{ name: "city", schema: &city_s } };
        const req: [1]string = .{"city"};
        let weather_schema = Schema.fromJsonSchema(objectSchema(&props, &req, "Weather query"));

        let tools = ToolSet.init();
        defer tools.deinit(alloc);
        try tools.add(alloc, defineTool(ToolDefinition{
            name: "getWeather",
            description: "Get current weather temperature for a city",
            input_schema: weather_schema,
            execute: weatherToolExec,
        }));
        try tools.add(alloc, defineTool(ToolDefinition{
            name: "sendEmail",
            description: "Send an email message to a recipient",
            needs_approval: true,
        }));

        let hits = try toolSearch(alloc, &tools, "weather city", 5);
        try expect(hits.len >= 1 && strEq(hits[0].tool_name, "getWeather"), "toolSearch ranks getWeather first");

        let s0 = try mockToolCallResponse(alloc, "call_1", "getWeather", "{\"city\":\"Tokyo\"}");
        let s1 = try mockTextResponse(alloc, "It is 22C in Tokyo.", 20, 10);
        const resps: [2]LanguageModelV2GenerateResult = .{ s0, s1 };
        let model = createMockLanguageModel(MockLanguageModelConfig{ generate_responses: &resps });

        const stop_conds: [1]StopCondition = .{ stepCountIs(5) };
        let res = try generateText(alloc, GenerateTextOptions{
            model: model,
            prompt: "What is the weather in Tokyo?",
            tools: &tools,
            stop_when: &stop_conds,
        });
        try expect(res.stepCount() == 2, "multi-step tool loop ran 2 steps");
        try expect(strEq(res.text, "It is 22C in Tokyo."), "final answer after tool loop");
        try expect(res.steps[0].tool_results.len == 1, "step 0 executed 1 tool");
        try expect(containsSub(res.steps[0].tool_results[0].output_json, "Tokyo"), "tool result contains Tokyo");
    }

    // 4. streamText & SmoothStream Chunking
    {
        const chunks: [5]string = .{ "Hello ", "world ", "from ", "streaming ", "CP!" };
        let sr0 = try mockStreamTextChunks(alloc, &chunks);
        const sresps: [1]LanguageModelV2StreamResult = .{ sr0 };
        let model = createMockLanguageModel(MockLanguageModelConfig{ stream_responses: &sresps });

        let sres = try streamText(alloc, StreamTextOptions{
            model: model,
            prompt: "Stream a greeting",
            smooth_stream: SmoothStreamOptions{ chunking: .Word },
        });
        try expect(strEq(sres.text, "Hello world from streaming CP!"), "streamText accumulated full text");
        try expect(sres.chunkCount() >= 5, "smooth stream produced word chunks");
        let http_resp = try sres.toTextStreamResponse(alloc, 200);
        try expect(http_resp.status == 200 && strEq(http_resp.body, "Hello world from streaming CP!"), "toTextStreamResponse body matches");
    }

    // 5. generateObject, streamObject & Partial JSON Repair
    {
        let p_res = try parsePartialJson(alloc, "{\"name\":\"Alice\",\"age\":30,\"tags\":[\"ai\",\"cp\"");
        try expect(p_res.value != null, "parsePartialJson repaired truncated JSON");
        try expect(strEq(p_res.value.?.getStringField("name").?, "Alice"), "repaired name is Alice");

        let name_s = stringSchema("Person name");
        let age_s = integerSchema("Person age");
        const props: [2]SchemaProperty = .{
            SchemaProperty{ name: "name", schema: &name_s },
            SchemaProperty{ name: "age", schema: &age_s },
        };
        const req: [2]string = .{ "name", "age" };
        let person_schema = Schema.fromJsonSchema(objectSchema(&props, &req, "Person"));

        // Model returns markdown-fenced JSON (tests automatic repair/fence stripping)
        let r0 = try mockTextResponse(alloc, "```json\n{\"name\":\"Bob\",\"age\":42}\n```", 15, 12);
        const resps: [1]LanguageModelV2GenerateResult = .{ r0 };
        let model = createMockLanguageModel(MockLanguageModelConfig{ generate_responses: &resps });

        let obj_res = try generateObject(alloc, GenerateObjectOptions{
            model: model,
            output: .Object,
            schema: person_schema,
            prompt: "Generate a person",
        });
        try expect(obj_res.err_info == null, "generateObject succeeded");
        try expect(strEq(obj_res.object.getStringField("name").?, "Bob"), "generateObject parsed name");
        try expect(obj_res.object.getIntField("age").? == 42, "generateObject parsed age");

        const stream_chunks: [3]string = .{ "{\"name\":", "\"Cara\"", ",\"age\":28}" };
        let sr0 = try mockStreamTextChunks(alloc, &stream_chunks);
        const sresps: [1]LanguageModelV2StreamResult = .{ sr0 };
        let smodel = createMockLanguageModel(MockLanguageModelConfig{ stream_responses: &sresps });
        let sobj = try streamObject(alloc, GenerateObjectOptions{
            model: smodel,
            output: .Object,
            schema: person_schema,
            prompt: "Stream a person",
        });
        try expect(sobj.err_info == null, "streamObject succeeded");
        try expect(sobj.partial_objects.len >= 2, "streamObject emitted partial snapshots");
        try expect(strEq(sobj.object.getStringField("name").?, "Cara"), "streamObject final name");
    }

    // 6. embed, embedMany, cosineSimilarity, VectorStore & BM25
    {
        let emb_model = createMockEmbeddingModel(8, 2);
        let e1 = try embed(alloc, EmbedOptions{ model: emb_model, value: "hello world" });
        try expect(e1.embedding.len == 8, "embed returned 8-dim vector");
        let sim_self = try cosineSimilarity(e1.embedding, e1.embedding);
        try expect(sim_self > 0.999, "cosineSimilarity(v, v) ~= 1.0");

        const vals: [5]string = .{ "alpha", "beta", "gamma", "delta", "epsilon" };
        let em = try embedMany(alloc, EmbedManyOptions{ model: emb_model, values: &vals });
        try expect(em.embeddings.len == 5, "embedMany returned 5 embeddings across 3 chunked calls");
        try expect(em.responses.len == 3, "embedMany batched 5 values with max_per_call=2 into 3 calls");

        let store = InMemoryVectorStore.init(8);
        defer store.deinit(alloc);
        try store.upsert(alloc, VectorRecord{ id: "d1", text: "alpha", vector: em.embeddings[0] });
        try store.upsert(alloc, VectorRecord{ id: "d2", text: "beta", vector: em.embeddings[1] });
        let qhits = try store.query(alloc, em.embeddings[0], VectorQueryOptions{ top_k: 1 });
        try expect(qhits.len == 1 && strEq(qhits[0].id, "d1"), "vector store top-1 matches self");
    }

    // 7. Multimodal: generateImage, generateSpeech, transcribe, generateVideo, rerank, translate, extract, decide, runBatch
    {
        let img_res = try generateImage(alloc, GenerateImageOptions{
            model: createMockImageModel(2),
            prompt: "A futuristic city",
            n: 3,
        });
        try expect(img_res.err_info == null && img_res.images.len == 3, "generateImage batched 3 images");
        try expect(strEq(img_res.image.?.media_type, "image/png"), "detected PNG media type");

        let sp_res = try generateSpeech(alloc, GenerateSpeechOptions{
            model: createMockSpeechModel(),
            text: "Hello from AI SDK speech",
        });
        try expect(sp_res.err_info == null && sp_res.audio != null, "generateSpeech returned audio");
        try expect(estimateSpeechDurationMs("one two three four", 1.0) == 1600, "speech duration estimate");

        let tr_res = try transcribe(alloc, TranscribeOptions{
            model: createMockTranscriptionModel(),
            audio_bytes: sp_res.audio.?.bytes,
        });
        try expect(tr_res.err_info == null && tr_res.segments.len == 2, "transcribe returned 2 segments");
        let srt = try tr_res.toSrt(alloc);
        try expect(containsSub(srt, "00:00:00,000 --> 00:00:01,500"), "SRT formatting correct");

        let vid_res = try generateVideo(alloc, GenerateVideoOptions{
            model: createMockVideoModel(),
            prompt: "Ocean waves",
            duration_seconds: 4.0,
            fps: 24,
        });
        try expect(vid_res.err_info == null && vid_res.video.?.estimatedFrameCount() == 96, "generateVideo 96 frames");

        const docs: [3]string = .{ "The weather is rainy today", "Rust and Zig systems programming", "CP AI SDK language model" };
        let rr = try rerank(alloc, RerankOptions{
            model: createMockRerankingModel(),
            query: "AI SDK language model",
            documents: &docs,
            top_n: 2,
        });
        try expect(rr.ranking.len == 2 && rr.ranking[0].original_index == 2, "rerank puts most relevant doc first");

        let tr_resp = try mockTextResponse(alloc, "Bonjour le monde", 10, 5);
        const tr_resps: [1]LanguageModelV2GenerateResult = .{ tr_resp };
        let tr_model = createMockLanguageModel(MockLanguageModelConfig{ generate_responses: &tr_resps });
        let tl = try translate(alloc, TranslateOptions{
            model: tr_model,
            text: "Hello world",
            source_language: "en",
            target_language: "fr",
        });
        try expect(strEq(tl.text, "Bonjour le monde"), "translate returned French");
        try expect(strEq(getLanguageName("fr").?, "French"), "ISO 639-1 lookup");

        let dec_resp = try mockTextResponse(alloc, "{\"selectedId\":\"billing\",\"confidence\":0.95,\"rationale\":\"invoice question\"}", 10, 10);
        const dec_resps: [1]LanguageModelV2GenerateResult = .{ dec_resp };
        let dec_model = createMockLanguageModel(MockLanguageModelConfig{ generate_responses: &dec_resps });
        const dec_opts: [2]DecisionOption = .{
            DecisionOption{ id: "billing", label: "Billing" },
            DecisionOption{ id: "support", label: "Tech Support" },
        };
        let dec_res = try decide(alloc, DecideOptions{
            model: dec_model,
            input: "Where is my invoice?",
            options: &dec_opts,
        });
        try expect(strEq(dec_res.selected_id, "billing") && dec_res.confidence > 0.9, "decide selected billing");

        let b_resp = try mockTextResponse(alloc, "ok", 5, 2);
        const b_resps: [1]LanguageModelV2GenerateResult = .{ b_resp };
        let b_model = createMockLanguageModel(MockLanguageModelConfig{ generate_responses: &b_resps });
        const breqs: [2]BatchRequestItem = .{
            BatchRequestItem{ custom_id: "req-1", prompt: "one" },
            BatchRequestItem{ custom_id: "req-2", prompt: "two" },
        };
        let bres = try runBatch(alloc, BatchOptions{ model: b_model, requests: &breqs });
        try expect(bres.status == .Completed && bres.progress.succeeded == 2, "runBatch completed 2 items");
    }

    // 8. RealtimeSession & Audio Codecs
    {
        let sess = try RealtimeSession.init(alloc, RealtimeSessionConfig{ model: "gpt-4o-realtime" });
        defer sess.deinit(alloc);
        try sess.connect(alloc);
        try expect(sess.state == .Connected, "RealtimeSession connected");
        let pcm: [4]u8 = [0x00, 0x10, 0x00, 0x20];
        try sess.appendInputAudio(alloc, &pcm);
        try sess.commitInputAudio(alloc);
        try sess.handleServerEvent(alloc, RealtimeEvent{ kind: .ResponseCreated, response_id: "resp_1" });
        try sess.handleServerEvent(alloc, RealtimeEvent{ kind: .ResponseTextDelta, delta: "Hi " });
        try sess.handleServerEvent(alloc, RealtimeEvent{ kind: .ResponseTextDelta, delta: "there!" });
        try sess.handleServerEvent(alloc, RealtimeEvent{ kind: .ResponseDone });
        try expect(strEq(sess.currentTranscript(), "Hi there!"), "RealtimeSession assembled transcript");

        let ulaw = try encodePcm16ToUlaw(alloc, &pcm);
        let back = try decodeUlawToPcm16(alloc, ulaw);
        try expect(back.len == 4, "G.711 u-law encode/decode roundtrip length");
        let wav = try encodePcm16ToWav(alloc, &pcm, 24000, 1);
        let winfo = try parseWavHeader(wav);
        try expect(winfo.sample_rate == 24000 && winfo.data_size == 4, "WAV encode/parse roundtrip");
    }

    // 9. ToolLoopAgent, UIMessage Chat State & UI Message Stream Protocol v1 SSE
    {
        let a_resp = try mockTextResponse(alloc, "Agent reply!", 8, 4);
        const a_resps: [1]LanguageModelV2GenerateResult = .{ a_resp };
        let a_model = createMockLanguageModel(MockLanguageModelConfig{ generate_responses: &a_resps });
        let ag = try ToolLoopAgent.init(alloc, AgentSettings{
            name: "assistant-agent",
            instructions: "Be concise.",
            model: a_model,
        });
        defer ag.deinit(alloc);
        let chat_res = try ag.chat(alloc, "Hello agent");
        try expect(strEq(chat_res.text, "Agent reply!"), "ToolLoopAgent chat reply");
        try expect(ag.historyCount() == 2, "ToolLoopAgent stored user + assistant messages");
        let ckpt = try serializeAgentCheckpoint(alloc, &ag);
        let restored = try restoreAgentCheckpoint(alloc, ckpt);
        try expect(restored.messages.len == 2, "Agent checkpoint roundtrip");

        let chat = try Chat.init(alloc, "chat-1");
        defer chat.deinit(alloc);
        try chat.sendUserMessage(alloc, "Hi");
        try chat.beginAssistantStream(alloc, "msg-a1");
        try chat.appendAssistantTextDelta(alloc, "Hello ");
        try chat.appendAssistantTextDelta(alloc, "UI!");
        chat.finishStream();
        try expect(chat.status == .Ready && chat.messageCount() == 2, "Chat state machine");

        let uis = createUIMessageStream();
        defer uis.deinit(alloc);
        try uis.write(alloc, UIMessageStreamPart{ kind: .Start, message_id: "m1" });
        try uis.write(alloc, UIMessageStreamPart{ kind: .TextDelta, id: "t1", delta: "Streamed!" });
        try uis.write(alloc, UIMessageStreamPart{ kind: .Finish, finish_reason: "stop" });
        uis.close();
        let sse_resp = try createUIMessageStreamResponse(alloc, &uis, 200);
        let decoded_parts = try parseUIMessageStreamSse(alloc, sse_resp.body);
        try expect(decoded_parts.len == 3 && strEq(decoded_parts[1].delta, "Streamed!"), "UI Message Stream v1 SSE roundtrip");
    }

    // 10. Middleware & Provider Registry & Model Catalog
    {
        let r0 = try mockTextResponse(alloc, "<think>2+2 is 4</think>The answer is 4.", 10, 12);
        const resps: [1]LanguageModelV2GenerateResult = .{ r0 };
        let base = createMockLanguageModel(MockLanguageModelConfig{
            provider: "openai",
            model_id: "gpt-4o",
            generate_responses: &resps,
        });
        const mws: [3]LanguageModelMiddleware = .{
            defaultSettingsMiddleware(CallSettings{ temperature: 0.25 }),
            extractReasoningMiddleware(ExtractReasoningOptions{ tag_name: "think" }),
            simulateStreamingMiddleware(5),
        };
        let wrapped = try wrapLanguageModel(base, &mws, "gpt-4o-wrapped", null);
        let g = try generateText(alloc, GenerateTextOptions{ model: wrapped, prompt: "2+2?" });
        try expect(strEq(g.reasoning_text, "2+2 is 4"), "extractReasoningMiddleware extracted reasoning");
        try expect(strEq(g.text, "The answer is 4."), "extractReasoningMiddleware cleaned text");
        try expect(getMockLanguageModelLastTemperature(base).? == 0.25, "defaultSettingsMiddleware injected temperature");

        let sim_s = try streamText(alloc, StreamTextOptions{ model: wrapped, prompt: "2+2?" });
        try expect(sim_s.chunkCount() >= 2, "simulateStreamingMiddleware chunked non-streaming response");

        const named_models: [1]NamedLanguageModel = .{ NamedLanguageModel{ id: "fast", model: wrapped } };
        let prov = customProvider(CustomProviderConfig{ id: "acme", language_models: &named_models });
        const provs: [1]ProviderV2 = .{ prov };
        let reg = try createProviderRegistry(alloc, &provs, ':');
        defer reg.deinit(alloc);
        let resolved = try reg.languageModel("acme:fast");
        try expect(strEq(resolved.model_id, "gpt-4o-wrapped"), "ProviderRegistry resolved acme:fast");

        let cat = findCatalogModel("gpt-4o");
        try expect(cat != null && cat.?.capabilities.supports_tools, "ModelCatalog found gpt-4o");
        let cost = estimateUsageCostUsd("gpt-4o", LanguageModelUsage.create(1000000, 1000000));
        try expect(cost != null && cost.?.total_cost_usd > 12.0, "Cost estimate for gpt-4o");
    }

    // 11. Extended Subsystems: Guardrails PII, JSON Patch, Eval Harness, Math Sandbox, Conversation Tree
    {
        let pii_text = "Contact alice@example.com for details.";
        let red = try redactPii(alloc, pii_text, PiiDetectionConfig{});
        try expect(red.had_pii and red.matches.len >= 1 and !containsSub(red.redacted_text, "alice@example.com"), "PII email redacted");

        let doc_a = try parseJson(alloc, "{\"a\":1,\"b\":2}");
        let doc_b = try parseJson(alloc, "{\"a\":1,\"b\":3,\"c\":4}");
        let ops = try diffJson(alloc, doc_a, doc_b);
        let patched = try applyJsonPatch(alloc, doc_a, ops);
        try expect(patched.eql(doc_b), "JSON Patch diff + apply roundtrip");

        let dist = try levenshteinDistance(alloc, "kitten", "sitting");
        try expect(dist == 3, "Levenshtein distance kitten->sitting = 3");
        let rl_score = try rougeLScore(alloc, "the quick brown fox", "the quick brown fox");
        try expect(rl_score.f1 > 0.999, "ROUGE-L identical = 1.0");

        let math_res = try evalMathExpression(alloc, "2 + 3 * (4 + 1) + sqrt(16)", MathEvalOptions{});
        try expect(math_res.is_integer and math_res.value == 21.0, "evalMathExpression = 21.0");

        let tree = ConversationTree.init("tree-1", "Test Tree");
        defer tree.deinit(alloc);
        let n1 = try tree.appendToActive(alloc, userMessage("First"), "gpt-4o");
        * = try tree.appendToActive(alloc, assistantMessage("Reply A"), "gpt-4o");
        * = try tree.forkFromNode(alloc, n1, assistantMessage("Reply B"), "gpt-4o");
        try expect(tree.nodeCount() == 3, "ConversationTree has 3 nodes");
    }

    std.debug.print("ALL AI SDK TESTS PASSED!\n", .{});
}
