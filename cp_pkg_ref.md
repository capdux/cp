# CP 可安装包完整参考手册 (`cp_pkg_ref.md`)

> 更新日期：2026-12-27 | 收录可安装包：**2303** 个（本地 `packages/` 实装：**2305** 个，含 `registry.json` 总映射 **2612** 条，其中内置 `cap:*` 标准库映射 235 条请查阅 `cp_lib_ref.md` / `cp_agent_lib_ref.md`）
>
> 本文档由 `python3 scripts/gen_pkg_ref.py` 自动生成，面向人类程序员提供完整分类检索；AI Agent 请直接阅读极简版 `cp_agent_pkg_ref.md`（< 45KB 单次可读）。

## 一、检索、查看 API 与安装指南

```bash
# 1. 双源检索（优先查本机 packages/registry.json，无命中或加 --online 自动同步在线源）
cap search playwright
cap search browser automation
cap search jwt --json           # 供工具链 / AI Agent 程序化解析
cap search http --online        # 强制联网刷新并缓存至 ~/.cap/cache/registry.json

# 2. 查看包元信息与精确导出 API 签名（零猜测直接调用）
cap info playwright             # 元信息 + 前 40 行 API 签名
cap info playwright --api       # 完整导出 API 签名（读取 src/index.d.cp 或 index.cp）
cap brief playwright            # 查看 README_AGENT.md + 类型声明

# 3. 一键安装与使用
cap add playwright              # 写入 cap.json 并安装到 cap_modules/
# 代码中直接导入：import { chromium } from "playwright";

# 4. 从 TypeScript / Rust 项目自动迁移依赖映射
cap from -ts ./my-ts-project
cap from -rs ./my-rs-project
```

## 二、功能域目录

1. [Browser & Automation（浏览器自动化 / CDP / DOM / 爬虫）](#1-browser-automation) — **29** 个包
2. [AI, LLM, MCP & Agent（AI / LLM / MCP / Token / 向量与智能体）](#2-ai-llm-mcp-agent) — **123** 个包
3. [Crypto, Hashing & Security（密码学 / 哈希 / JWT / 签名 / 安全编码）](#3-crypto-hashing-security) — **319** 个包
4. [Web, HTTP, URL & Network（Web / HTTP / URL / DNS / 网络协议与云服务）](#4-web-http-url-network) — **649** 个包
5. [JSON, YAML, XML, TOML & Parsers（JSON / YAML / XML / TOML / CSV / 语法解析）](#5-json-yaml-xml-toml-parsers) — **318** 个包
6. [Compression, Archive & Binary Encoding（压缩 / 归档 / 二进制编解码）](#6-compression-archive-binary-encoding) — **106** 个包
7. [CLI, Terminal, TUI & Logging（命令行 / 终端样式 / TUI / 日志）](#7-cli-terminal-tui-logging) — **149** 个包
8. [Date, Time & Scheduling（日期时间 / 时区 / 定时与 Cron 调度）](#8-date-time-scheduling) — **65** 个包
9. [Async, Concurrency & Data Structures（异步调度 / 并发原语 / 缓存与数据结构）](#9-async-concurrency-data-structures) — **178** 个包
10. [Database, Storage & Media（数据库 / 文件存储 / 音视频与图像处理）](#10-database-storage-media) — **135** 个包
11. [Testing, Validation & Diagnostics（测试 / 断言 / Schema 校验 / 诊断与错误处理）](#11-testing-validation-diagnostics) — **96** 个包
12. [Text, Math & General Utilities（文本处理 / 数学计算 / 通用工具）](#12-text-math-general-utilities) — **136** 个包

## 1. Browser & Automation

> 浏览器自动化 / CDP / DOM / 爬虫（共 29 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@agent/browser` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent Browser-Use kit for CapSurf & Capdux/CapClaw with… | `NodeRole`, `InputKind`, `ActionKind`, `PolicyDecisionKind`, `DomainRuleKind` |
| `@cap/browser-use` | cp-native | - | Pure-CP Browser-Use Agent observation/action loop adapter bridging cap:harness (initBrows… | `std`, `BROWSER_USE_VERSION`, `MAX_JSON_DEPTH`, `TRACKER_RING_CAPACITY`, `FNV1A_OFFSET_BASIS` |
| `@cap/codemode-engine` | cp-native | - | Pure-CP Strict-RAII CodeMode execution engine: AST tool-call scanner, BM25 tool search, O… | `std`, `MAX_VALUE_DEPTH`, `BM25_K1`, `OPENAPI_MAX_ERROR_BODY_CHARS`, `BROWSER_TUNNEL_DEFAULT_TTL_MS` |
| `@cap/html5ever` | crates.io:html5ever | `html5ever`, `parse5` | html5ever native Rust Servo HTML5 parser, RcDom rewriter & serializer C-ABI bindings for… | `version`, `parseAndSerialize`, `rewriteIndexHtml`, `extractAssetLinks` |
| `@cap/machine-link` | cp-native | - | Pure-CP Strict-RAII cross-machine control plane: Orca-grade X25519 Relay pairing & splice… | `std`, `MAX_TUNNELS`, `MAX_HANDSHAKES`, `DEFAULT_PAIRING_TTL_MS`, `DEFAULT_HEARTBEAT_TIMEOUT_MS` |
| `browserslist` | npm:browserslist | `browserslist-query` | Zero-heap Browserslist query clause parser and browser version matcher | `BrowserOp`, `BrowserClause`, `blqStartsWithWord`, `blqParseU32`, `blqIsDeadBrowser` |
| `caniuse-api` | npm:caniuse-api | - | Browser feature support query engine: isSupported, getSupport, find, setBrowserScope, get… | `BrowserStat`, `FeatureData`, `BrowserSupport`, `contains`, `parseLeftVersion` |
| `cheerio-select` | npm:cheerio-select | - | CSS selector engine supporting jQuery positional pseudo-selectors (:first, :last, :eq, :g… | `isFilterName`, `findMatchingParen`, `hasPositionalFilter`, `parseIntArg`, `getLimit` |
| `chromium-bidi` | npm:chromium-bidi | - | WebDriver BiDi protocol mapper and CDP bridge for Chromium (session, browsingContext, scr… | `ErrorCode`, `errorCodeStr`, `parseErrorCode`, `BidiException`, `invalidArgument` |
| `create-hash` | npm:create-hash | - | Node crypto.createHash compatible factory supporting md5, sha1, sha224, sha256, sha384, s… | `update`, `digestHex`, `createHash`, `md5` |
| `css-select` | npm:css-select | - | Zero-heap CSS selector parser, W3C Selectors Level 4 specificity calculator, and compound… | `csssIsCombinator`, `csssIsIdentStart`, `csssIsIdentChar`, `csssEqMaybeCi`, `csssSkipIdent` |
| `css-what` | npm:css-what, npm:postcss-selector-parser | - | Zero-allocation CSS selector tokenizer, parser, and serializer (Cheerio / css-select core… | `CssTokenKind`, `AttrAction`, `CssSelectorToken`, `legacy_tok`, `parseCssSelector` |
| `detect-node` | npm:detect-node | - | Detect Node.JS (as opposite to browser environment) (reliable) (npm detect-node 1:1 port… | `detectCompileTimeNode`, `detectNodeFromTag`, `detectNodeFromEnv`, `detectNode`, `detectBrowserEntry` |
| `keyboard-types` | crates.io:keyboard-types | - | W3C UI Events KeyboardEvent, Key, NamedKey, Code, Modifiers, Location, CompositionEvent… | `Code`, `NamedKey`, `Modifiers`, `empty`, `default` |
| `metro-file-map` | npm:metro-file-map | - | Metro bundler hierarchical file system map (TreeFS), Haste/Mock/Dependency plugins, Node… | `SymlinkKind`, `FileMetaData`, `isSymlink`, `hasSha1`, `hasId` |
| `parse5` | npm:parse5 | `cheerio`, `htmlparser2` | Zero-heap WHATWG HTML5 streaming tokenizer, attribute extractor, and text stripper (clean… | `HtmlToken`, `HtmlAttr`, `p5IsWs`, `p5IsTagNameChar`, `p5Trim` |
| `parse5-htmlparser2-tree-adapter` | npm:parse5-htmlparser2-tree-adapter | - | htmlparser2 tree adapter for parse5 HTML parser (npm/parse5-htmlparser2-tree-adapter@8.0.… | `DocumentMode`, `NodeKind`, `Attr`, `SourceLocation`, `DomNode` |
| `parse5-parser-stream` | npm:parse5-parser-stream | - | Streaming HTML parser with fragment mode, character flushing, and script pause/resume doc… | `ParserStreamOptions`, `HtmlTokenKind`, `HtmlToken`, `ParserStream`, `init` |
| `playwright` | npm:playwright | `playwright-chromium`, `playwright-core` | Playwright browser automation and end-to-end testing library for CP (playwright / playwri… | `RouteAction`, `NameValue`, `ResourceTiming`, `RequestSizes`, `RequestFailure` |
| `puppeteer` | npm:puppeteer, npm:puppeteer-core | `puppeteer-core` | High-level browser automation API for CP over the Chrome DevTools Protocol (cap:cdp) | `WaitUntil`, `DialogType`, `ResourceType`, `TargetType`, `InterceptResolutionAction` |
| `roarr` | npm:roarr | - | The perfect JSON structured logger for Node.js, browser, and CP | `Roarr`, `create`, `createFromEnv`, `withContext`, `mock` |
| `robots-parser` | npm:robots-parser | - | Zero-allocation RFC 9309 robots.txt parser and URL allow/disallow evaluator | `isSpaceOrTab`, `trimSpaces`, `startsWithIgnoreCase`, `stripBom`, `cleanLine` |
| `scraper` | crates.io:scraper | - | HTML parsing and querying with CSS selectors (1:1 port of crates.io/scraper) | `SelectorErrorKind`, `SelectorError`, `ok`, `init`, `isOk` |
| `sfv` | crates.io:sfv, npm:ua-client-hints | `sec-ch-ua`, `sec-ch-ua-parser` | Zero-allocation W3C User-Agent Client Hints (Sec-CH-UA*) RFC 8941 structured header parse… | `BrandVersion`, `uahToLower`, `uahIsOws`, `uahTrimOws`, `uahEqIgnoreCase` |
| `sitemap` | npm:sitemap | `sitemap.js` | Zero-heap Sitemaps.org 0.9 XML sitemap & sitemapindex generator and validator in pure CP… | `SitemapUrl`, `freqName`, `isValidPriorityTenths`, `SitemapWriter`, `init` |
| `stylehacks` | npm:stylehacks | - | CSS browser hack detector for IE/Firefox/Safari/Opera selector, property, value, and medi… | `makeRule`, `makeDecl`, `makeAtRule`, `freeFindings`, `parseTargetBrowser` |
| `ua-parser-js` | npm:ua-parser-js | `bowser`, `isbot`, `uaparser`, `woothee` | Zero-allocation User-Agent parser with Browser/OS/Device/Engine detection, Search & AI Bo… | `DeviceKind`, `BrowserKind`, `OsKind`, `UserAgent`, `findSubstrCI` |
| `webbrowser` | crates.io:webbrowser | - | Cross-platform library to open URLs and local files in web browsers with consistent behav… | `open`, `openBrowser`, `openBrowserWithOptions`, `browserExists`, `isBrowserAvailable` |
| `webdriver` | crates.io:moli-protocol-webdriver-bidi, crates.io:moli-protocol-webdriver-classic | `@cap/webdriver`, `@cap/webdriver-bidi`, `@cap/webdriver-classic`, `webdriver-bidi` | Unified pure-CP W3C WebDriver protocol suite: WebDriver BiDi client connection engine & 7… | `BidiErrorCode`, `BidiError`, `init`, `withStacktrace`, `BidiMessageKind` |

## 2. AI, LLM, MCP & Agent

> AI / LLM / MCP / Token / 向量与智能体（共 123 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@agent/a2ui` | cp-native | - | Pure-CP zero-FFI Google A2UI v1.0 (v0.9-compatible) generative UI protocol core: wire cod… | - |
| `@agent/acp` | cp-native | - | Pure-CP zero-FFI Agent Client Protocol (ACP) JSON-RPC 2.0 wire codec, multi-agent dialect… | - |
| `@agent/approval` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent human-in-the-loop approval gate, wildcard policy… | `PolicyDecision`, `RiskTier`, `TicketStatus`, `VoteDecision`, `AuditEventKind` |
| `@agent/artifactVault` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent content-addressed artifact vault with SHA-256 ded… | `StorageEncoding`, `CompressionMode`, `AccessPermission`, `VaultConfig`, `validate` |
| `@agent/audit` | cp-native | - | Pure-CP, zero-FFI multi-tenant tamper-evident SHA-256 hash-chain audit trail for AI agent… | `AuditCategory`, `VerifyFailureReason`, `AuditEventInput`, `AuditEvent`, `clone` |
| `@agent/billing` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent micro-USD integer double-entry billing ledger, to… | `LedgerEntryKind`, `AccountStatus`, `HoldStatus`, `AlertKind`, `BillingLedgerConfig` |
| `@agent/channel` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent omnichannel IM/Web gateway router & session bindi… | `ChannelKind`, `DmPolicy`, `AccessListKind`, `SlashCommandKind`, `RouteAction` |
| `@agent/codeSession` | cp-native | - | Pure-CP multi-tenant coding agent session tree with branching & rewind, token-budgeted li… | `MessageRole`, `DiagnosticSeverity`, `ModelProvider`, `CapabilityTier`, `dupeOrEmpty` |
| `@agent/codeWorkspace` | cp-native | - | Pure-CP multi-tenant coding agent workspace, strict path sandbox jail, atomic Unified Dif… | `RevisionOp`, `SourceLang`, `TenantQuota`, `TenantStats`, `RepoMapOptions` |
| `@agent/contextRouter` | cp-native | - | Pure-CP, zero-FFI multi-tenant LLM prompt prefix cache planner, exact + 3-gram Jaccard se… | `MessageRole`, `roleName`, `ChatMessage`, `OwnedChatMessage`, `deinit` |
| `@agent/cron` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent proactive heartbeat, 5-field POSIX Cron wakeup &… | `ScheduleKind`, `MisfirePolicy`, `JobStatus`, `DeadLetterReason`, `CronSchedulerConfig` |
| `@agent/docChunker` | cp-native | - | Pure-CP, zero-FFI multi-tenant structured document chunking, content-hash incremental ded… | `DocFormat`, `ChunkKind`, `DiffStatus`, `CitationFailureReason`, `ChunkConfig` |
| `@agent/egressRelay` | cp-native | - | Pure-CP multi-tenant BYO-Edge LLM Egress Relay & Anti-Ban Control Plane with ChaCha20-Pol… | `EdgeKind`, `RelayFrameKind`, `RouteDecision`, `EdgeNode`, `deinit` |
| `@agent/eval` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI agent offline/online evaluation benchmark suite with un… | `AssertionKind`, `RegressionVerdict`, `verdictName`, `AssertionRuleSpec`, `EvalCaseSpec` |
| `@agent/eventBus` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent wildcard topic event bus, independent consumer-gr… | `EventPriority`, `DeliveryStatus`, `EventBusConfig`, `validate`, `TenantQuota` |
| `@agent/flags` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent feature flags, deterministic FNV-1a64 progressive… | `TenantTier`, `FlagStatus`, `MatchOp`, `OverrideKind`, `EvalReason` |
| `@agent/gateway` | cp-native | - | Pure-CP multi-tenant Agent Channel Gateway & Session Router with UTF-8-safe platform chun… | `ChannelKind`, `InboundEnvelope`, `OutboundEnvelope`, `freeChunks`, `freeEnvelopes` |
| `@agent/guardrail` | cp-native | - | Pure-CP, zero-FFI multi-tenant LLM input/output safety guardrail with prompt-injection ri… | `GuardDecision`, `OutputDecision`, `RuleCategory`, `PiiKind`, `GuardrailConfig` |
| `@agent/handoff` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent swarm handoff bus, cycle-safe capability router… | `AgentStatus`, `HandoffStatus`, `HandoffPriority`, `BlackboardOp`, `ConsensusPolicy` |
| `@agent/harness` | cp-native | - | Pure-CP, zero-FFI multi-tenant long-horizon Agent Harness (DeepSeek Harness plugin kernel… | `RunStatus`, `NodeStatus`, `CritiqueDecision`, `RunBudget`, `isExceeded` |
| `@agent/mcp` | cp-native | - | Pure-CP, zero-FFI multi-tenant MCP tool catalog, shared read-only schema pool, 3-tier ris… | `ToolRiskLevel`, `AuthDecisionKind`, `McpServerSpec`, `McpToolSpec`, `TenantRiskPolicy` |
| `@agent/memoryGraph` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent bi-temporal knowledge graph & episodic memory eng… | `EdgeStatus`, `TraversalDirection`, `MemoryGraphConfig`, `validate`, `AttrKv` |
| `@agent/memorySync` | cp-native | - | Pure-CP, zero-FFI cross-platform (Linux/macOS/Windows) multi-tenant Hot/Warm/Cold tiered… | `MemoryTier`, `EntryPriority`, `PoolConfig`, `TenantPolicy`, `fnv1a64` |
| `@agent/modelRouter` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent LLM model router with capability/context filterin… | `DataResidency`, `ModelHealth`, `RoutingStrategy`, `ExclusionReason`, `ParetoWeights` |
| `@agent/oauthVault` | cp-native | - | Pure-CP multi-tenant OAuth 2.0 + PKCE (RFC 7636 S256) + Device Code Flow (RFC 8628) + Cha… | `fillCsprngBytes`, `freeOwnedSlice`, `zeroAndFreeOwnedSlice`, `dupSlice`, `isRfc3986Unreserved` |
| `@agent/promptRegistry` | cp-native | - | Pure-CP, zero-FFI multi-tenant versioned prompt template registry with shared read-only p… | `ExperimentVariant`, `PromptVar`, `RenderOptions`, `RenderedPrompt`, `deinit` |
| `@agent/quota` | cp-native | - | Pure-CP, zero-FFI multi-tenant resource governance gate with 5-dimensional hard quotas (c… | `TenantTier`, `QuotaLimits`, `validate`, `equals`, `ClusterAdmissionPolicy` |
| `@agent/rag` | cp-native | - | Pure-CP, zero-FFI multi-tenant hybrid RAG index engine with Okapi BM25 lexical ranking, I… | `ChunkConfig`, `TextChunk`, `deinit`, `ChunkList`, `QuantizedVec` |
| `@agent/rateShield` | cp-native | - | Pure-CP, zero-FFI multi-tenant LLM upstream rate-limit shield and multi-key anti-429 rout… | `KeyTier`, `KeyHealthStatus`, `CircuitState`, `DenyReason`, `HeaderPair` |
| `@agent/rbac` | cp-native | - | Pure-CP, zero-FFI multi-tenant enterprise RBAC + ABAC + Agent least-privilege time-bounde… | `PolicyEffect`, `DecisionReason`, `AttrScope`, `ConditionOp`, `PrincipalKind` |
| `@agent/replay` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent deterministic flight recorder, time-travel replay… | `EventKind`, `GuardrailAction`, `SessionStatus`, `StubMatchMode`, `ToolDiffKind` |
| `@agent/saga` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent durable execution engine with deterministic step… | `WorkflowStatus`, `StepStatus`, `StepBeginOutcome`, `CompensationStatus`, `SignalWaitOutcome` |
| `@agent/scheduler` | cp-native | - | Pure-CP multi-tenant Agent Cron, Heartbeat & Delayed-Job Scheduler with 16-byte bitmask 5… | `UtcDateTime`, `isLeapYear`, `daysInMonth`, `daysFromCivil`, `utcToEpoch` |
| `@agent/schemaGuard` | cp-native | - | Pure-CP, zero-FFI multi-tenant LLM structured-output JSON extraction & auto-repair, recur… | `ValidationMode`, `GuardOutcome`, `RepairActionKind`, `JsonType`, `ViolationKind` |
| `@agent/sdk` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent Platform unified facade SDK & starter kit orchest… | `TurnOutcome`, `BundleSectionTag`, `AgentPlatformConfig`, `validate`, `ChannelSeed` |
| `@agent/secrets` | cp-native | - | Pure-CP, zero-FFI multi-tenant secrets envelope broker with HKDF-SHA256 per-tenant DEK de… | `SecretsBrokerConfig`, `validate`, `SecretVersionMeta`, `RotateResult`, `PruneReport` |
| `@agent/skillSandbox` | cp-native | - | Pure-CP, zero-FFI multi-tenant skill plugin manifest catalog, least-privilege capability… | `SkillPerm`, `fromMask`, `isValidMask`, `computeEffective`, `hasAll` |
| `@agent/telemetry` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI agent telemetry hub with distributed Trace/Span trees… | `SpanKind`, `SpanStatus`, `AlertSeverity`, `AlertMetric`, `SpanInput` |
| `@agent/toolCache` | cp-native | - | Pure-CP, zero-FFI multi-tenant AI Agent deterministic tool-call cache, hard byte-budget L… | `CacheScope`, `LookupOutcome`, `InFlightRole`, `EvictionReason`, `CacheAuditKind` |
| `@agent/usageLedger` | cp-native | - | Pure-CP multi-tenant LLM usage metering and billing ledger with 128-bit micro-USD pricing… | `ModelPrice`, `UsageEntry`, `TenantRollup`, `ModelRollup`, `computeUsageCostMicroUsd` |
| `@agent/webhook` | cp-native | - | Pure-CP, zero-FFI multi-tenant outbound webhook delivery engine with strict SSRF private… | `EndpointStatus`, `DeliveryStatus`, `UrlValidationOptions`, `ParsedWebhookUrl`, `hostSlice` |
| `@cap/acp` | npm:@agentclientprotocol/sdk | `acp`, `agent-client-protocol` | Pure-CP Agent Client Protocol (ACP) JSON-RPC 2.0 wire codec and session lifecycle bridge… | `AcpMethod`, `AcpMessageKind`, `AcpFrame`, `acpMethodFromString`, `acpMethodToString` |
| `@cap/agent-eval` | cp-native | - | Pure-CP offline Agent trajectory evaluator, declarative assertion grader, unbiased pass@k… | `std`, `AGENT_EVAL_SCHEMA_VERSION`, `EMPTY_STR_LIST_BUF`, `EMPTY_STR_LIST`, `dupeStr` |
| `@cap/agent-memory` | cp-native | - | Pure-CP hybrid BM25 + dense vector cosine-similarity memory store with Reciprocal Rank Fu… | `std`, `AGENT_MEMORY_SCHEMA_VERSION`, `DEFAULT_MAX_SNAPSHOT_BYTES`, `DEFAULT_BM25_K1`, `DEFAULT_BM25_B` |
| `@cap/agent-sse` | cp-native | - | Pure-CP OpenCode-style Client/Server real-time SSE wire protocol & multi-tenant event bus… | `std`, `DEFAULT_MAX_EVENT_BYTES`, `DEFAULT_RING_CAPACITY`, `SseEvent`, `dupeBytes` |
| `@cap/agent-trace` | cp-native | - | Pure-CP OpenTelemetry GenAI Semantic Conventions (gen_ai.*) trace recorder, W3C tracepare… | `std`, `AGENT_TRACE_VERSION`, `TRACEPARENT_LEN`, `TRACE_FLAG_SAMPLED`, `HEX_LOWER` |
| `@cap/llama` | c++:llama.cpp | `llama`, `llama.cpp` | llama.cpp (b12676) local LLM inference engine for CP via official prebuilt dynamic library | `cp_llama_backend_init`, `cp_llama_backend_free`, `cp_llama_max_devices`, `cp_llama_supports_mmap`, `cp_llama_supports_mlock` |
| `@cap/llm-router` | cp-native | - | Pure-CP multi-provider LLM failover router, circuit breaker, Retry-After backoff manager… | `std`, `DEFAULT_BASE_BACKOFF_MS`, `DEFAULT_MAX_BACKOFF_MS`, `DEFAULT_OPEN_COOLDOWN_MS`, `DEFAULT_EWMA_ALPHA` |
| `@cap/mcp-client` | cp-native | - | Pure-CP Model Context Protocol (MCP 2024-11-05 / 2025-03-26) JSON-RPC 2.0 client, transpo… | `std`, `MCP_JSONRPC_VERSION`, `MCP_PROTOCOL_VERSION`, `MCP_PROTOCOL_VERSION_2024_11_05`, `DEFAULT_MAX_LINE_BYTES` |
| `@cap/minify-html` | crates.io:minify-html | `html-minifier`, `html-minifier-terser`, `minify-html` | minify-html native Rust C-ABI bindings (HTML + inline JS/CSS minifier) & cap:task plugin | `version`, `minify`, `minifyHtmlVinyl`, `minifyHtmlPlugin` |
| `@cap/onnx` | c++:onnxruntime | `onnx`, `onnxruntime` | ONNX Runtime (v1.32.0) high-performance ML inference engine for CP via official prebuilt… | `cp_ort_version`, `cp_ort_create_env`, `cp_ort_release_env`, `cp_ort_create_session_options`, `cp_ort_set_intra_op_threads` |
| `@cap/prompt-kit` | cp-native | - | Pure-CP prompt template engine, YAML-frontmatter SKILL.md/AGENTS.md parser, and prompt-in… | `std`, `PROMPT_KIT_VERSION`, `isAsciiSpace`, `isAsciiInlineSpace`, `toLowerAscii` |
| `@cap/rnnoise` | c:rnnoise | `rnnoise` | Xiph RNNoise recurrent neural network speech denoising and VAD for CP voice AI agents | `rnnoise_get_size`, `rnnoise_get_frame_size`, `rnnoise_create`, `rnnoise_destroy`, `rnnoise_process_frame` |
| `@cap/tiktoken-lite` | cp-native | - | Pure-CP multi-language LLM token estimator (cl100k_base / o200k_base / Claude / DeepSeek)… | `std`, `MESSAGE_OVERHEAD_TOKENS`, `REPLY_PRIMING_TOKENS`, `DEFAULT_SEPARATOR`, `ModelEncoding` |
| `@cap/usearch` | c++:usearch | `usearch` | USearch (v2.26.6) high-performance HNSW vector search engine for CP AI Agents | `UsearchInitOptions`, `usearch_version`, `usearch_init`, `usearch_free`, `usearch_reserve` |
| `@web/mcp` | cp-native | - | Official Model Context Protocol (MCP) Streamable HTTP JSON-RPC 2.0 server plugin for cap… | `McpConfig`, `McpToolEntry`, `mcpBytesEql`, `mcpWriteByte`, `mcpWriteRaw` |
| `agentkeepalive` | npm:agentkeepalive | - | HTTP/HTTPS keep-alive connection pool agent with freeSocketTimeout, socketActiveTTL, TLS… | `SchedulingPolicy`, `nowMs`, `parseHumanDurationMs`, `AgentOptions`, `NormalizedAgentOptions` |
| `ansi-html-community` | npm:ansi-html-community | - | An elegant lib that converts ANSI escape coded text to HTML | `Colors`, `ColorOverrides`, `AnsiHtml`, `init`, `setColors` |
| `average` | crates.io:average | `simple-statistics`, `statrs`, `welford` | Zero-allocation Welford streaming statistics, Chan parallel merge, OLS linear regression… | `sqrtF64`, `RunningStats`, `init`, `push`, `merge` |
| `collect-v8-coverage` | npm:collect-v8-coverage | - | Collect V8 precise code coverage via inspector session (npm/collect-v8-coverage@1.0.3) | `CoverageRange`, `FunctionCoverage`, `ScriptCoverage`, `CoverageInstrumenter`, `init` |
| `cxx` | crates.io:cxx | - | Safe interop runtime between CP/Rust and C++ (CxxString, CxxVector, UniquePtr, SharedPtr… | `PtrLen`, `empty`, `create`, `isNull`, `CxxException` |
| `cytoscape-cose-bilkent` | npm:cytoscape-cose-bilkent | - | CoSE-Bilkent compound spring embedder layout extension for Cytoscape.js in pure CP | `CoseQuality`, `CoseAnimateMode`, `CoSEConstants`, `CoseBilkentOptions`, `defaultOptions` |
| `cytoscape-fcose` | npm:cytoscape-fcose | - | Fast Compound Spring Embedder (fCoSE) layout algorithm for Cytoscape.js with spectral ini… | `FcoseLayout`, `init`, `run`, `runFcoseLayout` |
| `embed-resource` | crates.io:embed-resource | - | Build-script library for compiling and linking Windows .rc resource files across MSVC RC.… | `RustcVersion`, `init`, `atLeast`, `CompilationStatus`, `CompilationResult` |
| `ena` | crates.io:ena | - | Union-find (InPlaceUnificationTable, PersistentUnificationTable), SnapshotVec, UndoLogs… | `UndoLogs`, `inSnapshot`, `numOpenSnapshots`, `clear`, `Snapshots` |
| `errno-dragonfly` | crates.io:errno-dragonfly | - | Thread-local errno location helper (DragonFly/POSIX C ABI) in pure CP (1:1 port of crates… | `errnoLocation` |
| `fast-socks5` | crates.io:fast-socks5, npm:socks | `socks`, `socks-proxy-agent` | Zero-allocation RFC 1928 SOCKS5 and RFC 1929 username/password authentication frame encod… | `Socks5Request`, `encodeGreeting`, `selectMethod`, `encodeUserPassAuth`, `encodeConnectDomain` |
| `gix-prompt` | crates.io:gix-prompt | - | Git-style terminal prompting with GIT_ASKPASS, SSH_ASKPASS, GIT_TERMINAL_PROMPT, and Unix… | `pipe`, `fork`, `dup2`, `close`, `read` |
| `gl-mat3` | npm:gl-mat3, crates.io:cgmath | `gl-mat2`, `mat2`, `mat3`, `quat` | Zero-allocation 3x3 row-major matrix and 2D affine transform library with built-in pure-C… | `Mat3`, `Vec2D`, `m3Abs`, `m3WrapPi`, `m3Sin` |
| `gl-mat4` | npm:gl-mat4, crates.io:nalgebra-glm | `mat4` | Zero-allocation 4x4 3D graphics transformation matrix library (translation, scale, rotati… | `absF64`, `sqrtF64`, `reduceAngle`, `sinF64`, `cosF64` |
| `gl-matrix` | npm:gl-matrix | `mat3`, `quat`, `vec3` | Zero-allocation 3D vector and spatial geometry library | `sqrtF64`, `absF64`, `minF64`, `maxF64`, `Vec3` |
| `half` | crates.io:half, npm:@petamoriken/float16 | `bfloat16`, `f16`, `float16` | - | `f32ToBits`, `bitsToF32`, `f32SliceToF16`, `f16SliceToF32` |
| `he` | npm:he | `escape-html`, `html-entities`, `html-escape` | Zero-allocation HTML5 named entity & numeric character reference UTF-8 encoder/decoder an… | `pushByte`, `writeUtf8`, `pushHexEntity`, `needsHtmlEscape`, `escapeHtml` |
| `html-encoding-sniffer` | npm:html-encoding-sniffer | - | Zero-allocation WHATWG HTML 13.2.3.2 byte stream encoding sniffer and label normalizer (n… | `SniffOptions`, `hesToLower`, `hesEqIgnoreCase`, `hesIsAsciiWs`, `hesTrimAsciiWs` |
| `html-escape` | crates.io:html-escape, npm:html-entities | `askama_escape` | Zero-heap HTML entity escaper and unescaper (named entities + decimal/hex numeric charact… | `appendStr`, `needsEscape`, `escapeHtml`, `encodeUtf8`, `decodeNamedEntity` |
| `html-minifier-terser` | npm:html-minifier-terser | - | Highly configurable, well-tested HTML5 minifier in pure CP | `QuoteCharacter`, `MinifyOptions`, `aggressive`, `preferSingleQuote`, `preferDoubleQuote` |
| `html-parse-stringify` | npm:html-parse-stringify | - | Parses well-formed HTML (meaning all tags closed) into an AST and back. quickly | `isVoidElement`, `NodeType`, `Attr`, `ASTNode`, `createTag` |
| `html-tags` | npm:html-tags | - | List of standard HTML tags and void HTML tags in pure CP (1:1 port of sindresorhus/html-t… | `containsSorted`, `isHtmlTag`, `isVoidHtmlTag` |
| `html-to-text` | npm:html-to-text | - | Configurable HTML-to-plain-text converter with block, inline, list, table, and wordwrap f… | `CompiledConverter`, `deinit`, `convert`, `compile`, `htmlToText` |
| `html-url-attributes` | npm:html-url-attributes | - | HTML URL properties and applicable element tag names (npm html-url-attributes 1:1 port in… | `UrlAttributeEntry`, `strEq`, `asciiLower`, `strEqIgnoreCase`, `getUrlAttributes` |
| `html-void-elements` | npm:html-void-elements | - | List of HTML void tag names (npm html-void-elements 1:1 port in pure CP) | `asciiLower`, `strEq`, `strEqIgnoreCase`, `getHtmlVoidElements`, `isHtmlVoidElement` |
| `https-proxy-agent` | npm:https-proxy-agent | `agent-base`, `http-proxy-agent` | Zero-heap HTTP/HTTPS proxy URL parser and RFC 9110 CONNECT tunnel request builder (covers… | `ProxyEndpoint`, `hpaParsePort`, `parseProxyUrl`, `hpaWriteBase64`, `buildConnectRequest` |
| `include-dir` | crates.io:include_dir | `include_dir` | Embed and query the contents of a directory tree in pure CP (1:1 port of crates.io/includ… | `Duration`, `Metadata`, `IncludeDirError`, `File`, `DirEntryTag` |
| `iovec` | crates.io:iovec | - | Portable scatter/gather vectored I/O byte slice wrapper (POSIX iovec / Windows WSABUF / W… | `IoVec`, `fromBytes`, `asBytes`, `len`, `isEmpty` |
| `istanbul-lib-coverage` | npm:istanbul-lib-coverage | `istanbul-lib-report`, `istanbul-reports` | Zero-heap code coverage metrics, summary aggregation, and LCOV codec | `CoverageMetric`, `pct`, `merge`, `CoverageSummary`, `isAboveThreshold` |
| `js-tokens` | npm:js-tokens | - | Zero-allocation tiny JavaScript/TypeScript lexer tokenizer (clean-room MIT implementation… | `JsTokenKind`, `JsToken`, `text`, `jstIsIdentStart`, `jstIsIdentPart` |
| `jsonrepair` | npm:jsonrepair | `dirty-json`, `json-repair`, `llm_json` | Zero-allocation malformed & LLM-generated JSON repair engine (jsonrepair / dirty-json / R… | `isIdentStart`, `isIdentChar`, `appendByte`, `stripMarkdownFence`, `skipWsAndComments` |
| `layout-base` | npm:layout-base | - | Basic graph layout model, compound graph manager, force-directed layout engine, geometry… | `Integer`, `clampToI32`, `maxI32`, `minI32`, `LayoutQuality` |
| `leac` | npm:leac | - | Lexer / tokenizer — 1:1 port of npm/leac | `Options`, `Position`, `PositionQuery`, `init`, `deinit` |
| `loom` | crates.io:loom | - | Permutation testing and C11 memory-model concurrency checker with DPOR vector clocks, ato… | `VersionVec`, `new`, `filled`, `clone`, `get` |
| `matrixmultiply` | crates.io:matrixmultiply | - | Zero-heap general dense matrix multiplication (sgemm / dgemm / matmulF64) with arbitrary… | `mmulMin`, `sgemm`, `dgemm`, `matmulF64` |
| `mint` | crates.io:mint | - | Zero-heap Math Interoperability Standard Types: Point2/3, Vector2/3/4, Quaternion, RowMat… | `Point2`, `new`, `fromSlice`, `toArray`, `Point3` |
| `moo` | npm:moo | - | Highly-optimised tokenizer/lexer generator | `KeywordEntry`, `KeywordMap`, `init`, `deinit`, `lookup` |
| `moving-averages` | npm:moving-averages, crates.io:simple_moving_average | `ema`, `sma`, `ta`, `wma` | Zero-heap Exponential Moving Average (EMA), Simple Moving Average (SMA), and Weighted Mov… | `maNan`, `Ema`, `new`, `fromPeriod`, `update` |
| `nalgebra` | crates.io:nalgebra | - | Zero-heap 2D/3D/4D linear algebra: Mat2/Mat3/Mat4 multiply, determinant, inverse, affine… | `vec2Add`, `vec2Sub`, `vec2Scale`, `vec2Norm`, `vec3Add` |
| `nan` | npm:nan | - | Native Abstractions for Node.js — V8 handles, persistent/weak refs, converters, AsyncWork… | `NanExportEntry`, `NanCleanupHook`, `NanAddonModule`, `init`, `deinit` |
| `ndarray` | crates.io:ndarray | - | Zero-heap fixed-capacity 2D/N-D numerical array with stride indexing, matmul, transpose… | `Array2D`, `zeros`, `filled`, `eye`, `fromSlice` |
| `nibble_vec` | crates.io:nibble_vec | `nibble-vec` | Zero-heap 4-bit nibble vector for radix trees and prefix compression | `nvecMaxNibbles`, `nvecGetRaw`, `NibbleVec`, `new`, `fromBytes` |
| `node-html-parser` | npm:node-html-parser | - | A very fast HTML parser, generating a simplified DOM, with basic element query support | `BlockTextElements`, `isBlockText`, `shouldKeepContent`, `ParseOptions`, `default` |
| `nonempty` | crates.io:nonempty | - | Correct by construction non-empty vector | `nonempty1`, `nonempty2`, `nonempty3`, `nonempty4`, `nonempty5` |
| `p521` | crates.io:p521 | - | the NIST P-521 (secp521r1) elliptic curve: 64-bit & 32-bit fiat-crypto prime field arithm… | `U576`, `zero`, `one`, `fromU64`, `fromLimbs` |
| `pac-proxy-agent` | npm:pac-proxy-agent | - | PAC (Proxy Auto-Config) proxy directive parser, credential sanitizer, SHA-1 script hash c… | `ProxyDirectiveKind`, `ProxyDirective`, `PacOptions`, `stripPacPrefix`, `isIpHost` |
| `pathfinding` | crates.io:pathfinding | `bellman-ford`, `dijkstra` | Zero-allocation weighted shortest-path engine with Dijkstra, Bellman-Ford negative-cycle… | `ShortestPaths`, `isReachable`, `distanceTo`, `reconstructPath`, `emptyShortestPaths` |
| `proxy-agent` | npm:proxy-agent | - | Protocol-aware HTTP/HTTPS/SOCKS/PAC proxy agent dispatcher with bounded LRU agent cache… | `AgentKind`, `isValidProtocol`, `resolveAgentKind`, `CachedAgent`, `ConnectMeta` |
| `pulp` | crates.io:pulp | - | Safe portable SIMD abstraction and runtime CPU feature dispatch (Scalar, x86 V1/V2/V3/V4… | `M8`, `new`, `fromBits`, `isValid`, `not` |
| `rmcp` | crates.io:rmcp | - | Official Rust SDK for the Model Context Protocol (MCP): JSON-RPC 2.0, Tools/Resources/Pro… | `ProtocolVersion`, `protocolVersionStr`, `parseProtocolVersion`, `ErrorData`, `init` |
| `rust-embed` | crates.io:rust-embed | - | Embedded binary assets directory with metadata, SHA-256 hash, and filename iteration in p… | `Metadata`, `init`, `sha256Hash`, `lastModified`, `created` |
| `rust-embed-utils` | crates.io:rust-embed-utils | - | Utilities for rust-embed: embedded file metadata, SHA-256 hashing, MIME lookup, and glob… | `FileEntry`, `deinit`, `CompressionMethod`, `Metadata`, `init` |
| `safetensors` | crates.io:safetensors | - | Fast, safe zero-copy serialization format for ML tensors with lazy slicing | `Dtype`, `dtypeBitsize`, `dtypeSize`, `dtypeName`, `parseDtype` |
| `serde-xml-rs` | crates.io:serde-xml-rs | - | XML serializer and deserializer over structured values: from_str, to_string, SerdeXmlErro… | `Error` |
| `simplify-js` | npm:simplify-js | `douglas-peucker` | Zero-heap Ramer-Douglas-Peucker 2D polyline simplification for GPS tracks and vector grap… | `SIMPLIFY_MAX_STACK_PTS`, `Pt2`, `Point2D`, `Point3D`, `getSqDist` |
| `smawk` | crates.io:smawk | - | Zero-heap SMAWK / monotone matrix row-minima algorithm and total monotonicity checker in… | `rowMinima`, `colMinima`, `isMonge`, `isTotallyMonotone`, `reduce` |
| `strtok3` | npm:strtok3 | - | Streaming & random-access binary tokenizer (BufferTokenizer, FileTokenizer, BlobTokenizer… | `fromBuffer`, `fromBlob`, `fromFile`, `fromStream`, `fromChunks` |
| `tokenizers` | crates.io:tokenizers | - | Fast State-of-the-Art Tokenizers (BPE, WordPiece, WordLevel, Unigram/SentencePiece, Norma… | `Offsets`, `init`, `len`, `isEmpty`, `eql` |
| `toml_edit` | crates.io:toml_edit, crates.io:toml_parser | `toml-edit` | Zero-allocation TOML v1.0 document parser, typed query/mutation engine, and canonical for… | `tmeStripComment`, `tmeParseInt`, `tmeWriteByte`, `tmeWriteQuotedStr`, `tmeWriteEntry` |
| `toml_writer` | crates.io:toml_writer, crates.io:toml_write | `toml-stringify` | Zero-heap TOML 1.0 serializer and formatter (bare/quoted keys, escaped strings, tables, a… | `isBareKey`, `TomlWriter`, `init`, `asSlice`, `putByte` |
| `tunnel` | npm:tunnel | - | Node HTTP/HTTPS Agents for tunneling proxies | `TunnelMode`, `HeaderPair`, `ProxyOptions`, `TunnelOptions`, `RequestTarget` |
| `universal-user-agent` | npm:universal-user-agent | - | Get a user agent string in both browser and Node/CP environments | `getUserAgentWith`, `getUserAgent` |
| `unstorage` | npm:unstorage | - | Universal key-value storage layer with mountable drivers, HTTP server handler, snapshots… | `DriverFlags`, `WatchEventKind`, `WatchEvent`, `StorageMeta`, `TransactionOptions` |
| `victor` | npm:victor, crates.io:euclid | `vec2` | Zero-allocation 2D vector math and planar geometry library with built-in pure-CP sqrt/sin… | `Vec2`, `v2Abs`, `v2Sqrt`, `v2WrapPi`, `v2Sin` |
| `xml-name-validator` | npm:xml-name-validator, npm:xmlchars | `xmlchars` | Zero-allocation W3C XML 1.0 (5th Ed.) & Namespaces in XML 1.0 Char, Name, NCName, and QNa… | `XnvDecoded`, `xnvDecodeUtf8`, `xnvValidateName`, `isXmlChar`, `isNameStartChar` |
| `yaml-ast-parser` | npm:yaml-ast-parser | - | YAML 1.2 AST parser with source offsets, scalar/mapping/sequence/anchor/alias nodes, scal… | `parse`, `parseSafe`, `parseAll`, `parseSafeAll`, `stringify` |
| `yaml-rust2` | crates.io:yaml-rust2 | - | A fully YAML 1.2 compliant YAML scanner, event parser, DOM loader, and emitter in pure CP… | `isZ`, `isBreak`, `isBreakz`, `isBlank`, `isBlankOrBreakz` |

## 3. Crypto, Hashing & Security

> 密码学 / 哈希 / JWT / 签名 / 安全编码（共 319 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/cappage-builder` | cp-native | - | Pure-CP Strict-RAII declarative CapPage Card/Page/App scaffolder, static contract & sandb… | `std`, `ArtifactKind`, `artifactKindName`, `isValidArtifactId`, `first` |
| `@cap/json-schema` | cp-native | - | Pure-CP JSON Schema Draft 2020-12 validator & LLM tool-call argument repair-diagnostic ge… | `std`, `MAX_DEPTH`, `DEFAULT_MAX_ERRORS`, `ValidationOptions`, `ValidationErrorItem` |
| `@cap/kicad` | github:kicad | `kicad`, `kicad-headless` | Strict-RAII CP bindings for KiCad S-Expression AST, verified SQLite PartStore, headless E… | - |
| `@cap/less` | crates.io:undercoat | `gulp-less`, `less`, `undercoat` | Less 4.x native Rust compiler (undercoat) C-ABI bindings & cap:task plugin for CP (zero N… | `LessOutput`, `deinit`, `version`, `compile`, `lessVinyl` |
| `@cap/mbedtls` | c:mbedtls | `mbedtls` | ARM Mbed TLS 3.6.2 core cryptography suite (SHA-256/512, AES-GCM, ChaCha20-Poly1305, Base… | `cp_mbedtls_version`, `cp_mbedtls_sha256`, `cp_mbedtls_aes_gcm_roundtrip_test`, `versionInto`, `sha256` |
| `@cap/sodium` | c:libsodium | `libsodium`, `sodium` | libsodium 1.0.20 modern cryptography suite (Ed25519, XChaCha20-Poly1305 AEAD, BLAKE2b, CS… | `sodium_init`, `sodium_version_string`, `randombytes_buf`, `crypto_sign_ed25519_keypair`, `crypto_sign_ed25519_detached` |
| `@cap/tailwind` | crates.io:tailwind | `@tailwindcss/cli`, `@tailwindcss/oxide`, `tailwind`, `tailwindcss` | Tailwind CSS v4 (native Rust compiler + tailwindcss-oxide scanner + lightningcss optimize… | `version`, `compile`, `scanAndCompile`, `tailwindVinyl`, `tailwindPlugin` |
| `@cap/xxhash` | crates.io:xxhash-rust, c:xxHash | - | xxHash 0.8.3 extremely fast non-cryptographic hash algorithm (XXH32/XXH64/XXH3) | `XXH_versionNumber`, `XXH32`, `XXH64`, `XXH3_64bits`, `versionNumber` |
| `@paralleldrive/cuid2` | npm:@paralleldrive/cuid2 | - | Zero-heap collision-resistant, URL-safe, lowercase CUID2 ID generator and validator (clea… | `c2Mix`, `c2Base36Char`, `c2LetterChar`, `isCuid2`, `isCuid2WithBounds` |
| `@sapphire/snowflake` | npm:@sapphire/snowflake, crates.io:sonyflake | `snowflaked` | Zero-heap 64-bit Twitter/Discord Snowflake distributed ID generator, decomposer, clock-ro… | `SnowflakeParts`, `SnowflakeGenerator`, `compose`, `decompose`, `initGenerator` |
| `@sindresorhus/fnv1a` | npm:@sindresorhus/fnv1a, crates.io:const-fnv1a-hash | `fnv-plus`, `fnv1a`, `fnv1a-const` | Zero-heap FNV-1 and FNV-1a 32-bit and 64-bit streaming non-cryptographic hash functions | `fnv64OffsetBasis`, `fnv64Prime`, `mulWrap32`, `mulFnv64Prime`, `fnv1a32Update` |
| `@web/cache` | cp-native | - | Official zero-heap response caching and Stripe-style Idempotency-Key plugin for cap:web | `CacheConfig`, `CacheEntry`, `matches`, `bodySlice`, `ctSlice` |
| `@web/jwt` | npm:jsonwebtoken, npm:jose | `jwa` | Official zero-heap HS256 JWT authentication plugin for cap:web (pure-CP SHA-256, HMAC-SHA… | `rotr32`, `sha256Compress`, `Sha256Hasher`, `init`, `update` |
| `accept-header` | crates.io:accept-header | - | Zero-heap RFC 7231 HTTP Accept header parser and media-type negotiator with quality-facto… | `acphFindSlash`, `acphIsStar`, `acphMediaSpecificity`, `acphMatchesRange`, `acphEmptyEntry` |
| `acme` | crates.io:instant-acme, npm:acme-client | `@cap/acme`, `acme-v2`, `letsencrypt`, `rfc8555` | Pure-CP zero-FFI RFC 8555 ACME v2 automated HTTPS/TLS certificate issuance and renewal li… | `base64UrlEncodeAlloc`, `buildP256JwkJson`, `computeJwkThumbprint`, `computeKeyAuthorization`, `computeDns01TxtValue` |
| `adler-32` | npm:adler-32 | - | Pure CP Adler-32 checksum implementation modeled 1:1 after SheetJS adler-32 | `toSignedI32`, `initWithSeed`, `bstr`, `buf`, `str` |
| `adler2` | crates.io:adler2 | `adler`, `adler-32`, `adler32` | Zero-heap RFC 1950 Adler-32 checksum with streaming, rolling window update, and combine i… | `Default`, `default`, `Hasher`, `finish`, `write` |
| `aes` | crates.io:aes | - | Zero-allocation pure CP FIPS-197 AES-128, AES-192, and AES-256 block cipher (RustCrypto a… | `aesXtime`, `aesMul`, `aesSubBytes`, `aesInvSubBytes`, `aesShiftRows` |
| `aes-gcm` | crates.io:aes-gcm | - | Zero-allocation NIST SP 800-38D AES-128-GCM and AES-256-GCM AEAD authenticated encryption… | `agcmZeroBlock`, `agcmMakeCounterBlock`, `agcmCtEq16`, `agcmComputeTag`, `Aes128Gcm` |
| `aes-gcm-siv` | crates.io:aes-gcm-siv | - | AES-GCM-SIV (RFC 8452) misuse-resistant authenticated encryption cipher | `Polyval`, `new`, `updateBlock`, `updatePadded`, `finalizeReset` |
| `ahash` | crates.io:ahash | - | Zero-allocation randomized high-speed non-cryptographic hasher with 4-key RandomState, fo… | `makeU64`, `addWrap64`, `mulWrap64`, `pow2_64`, `rotl64` |
| `ajv` | npm:ajv, crates.io:schemars | `jsonschema`, `zod` | Zero-heap JSON Schema Draft-07 / 2020-12 validation engine for CP (clean-room MIT impleme… | `ajvIsSpace`, `ajvTrimBounds`, `ajvParseNumber`, `ajvDecodeJsonString`, `ajvScanValue` |
| `alloy-primitives` | crates.io:alloy-primitives | - | Ethereum & EVM primitive types (U256, I256, FixedBytes, Address, Bloom, Bytes, Signature… | `HexErrorKind`, `HexError`, `invalidChar`, `oddLength`, `invalidLength` |
| `archery` | crates.io:archery | - | Abstract over the atomicity of reference-counting pointers (RcK, ArcK, ArcTK) via SharedP… | `PointerKindTag`, `ErasedPtr`, `nullPtr`, `fromAddr`, `addr` |
| `are-we-there-yet` | npm:are-we-there-yet | - | Keep track of the overall completion of many disparate processes | `Listener`, `nextTrackerId`, `emitListeners`, `removeListenerFrom`, `Tracker` |
| `argon2` | crates.io:argon2 | - | Pure-CP RFC 9106 Argon2d, Argon2i, and Argon2id password hashing and key derivation with… | `SegmentView`, `new`, `laneOf`, `sliceOf`, `getBlock` |
| `ark-ec` | crates.io:ark-ec | - | Pure CP elliptic curve cryptography library (ark-ec@0.6.0): Short Weierstrass, Twisted Ed… | `U256`, `zero`, `one`, `fromU64`, `fromLimbs` |
| `assert-matches` | crates.io:assert_matches | `assert_matches` | Pattern matching assertion utilities (assert_matches / debug_assert_matches) in pure CP —… | `debugAssertionsEnabled`, `formatMismatch`, `checkMatches`, `checkMatchesGuard`, `assertMatches` |
| `base16ct` | crates.io:base16ct | `ct-hex` | Pure CP zero-allocation constant-time (table-free) Base16 / Hex encoder and strict decode… | `HexDecodeResult`, `b16InRange`, `b16EncodeNibbleLower`, `b16EncodeNibbleUpper`, `b16DecodeNibble` |
| `bcrypt-pbkdf` | npm:bcrypt-pbkdf | - | Port of the OpenBSD bcrypt_pbkdf function to pure CP (npm bcrypt-pbkdf 1:1 port) | `blowfishF`, `stream2word`, `Blowfish`, `init`, `encipher` |
| `bitcoin-hashes` | crates.io:bitcoin_hashes | `bitcoin_hashes` | Bitcoin cryptographic hash types and streaming engines: SHA256, SHA256d, SHA256t, SHA512… | `fixedTimeEq`, `ctEq16`, `ctEq20`, `ctEq32`, `ctEq48` |
| `blake2` | crates.io:blake2 | - | Zero-allocation RFC 7693 BLAKE2s-256 streaming cryptographic hash & keyed MAC (Rust blake… | `bl2sAdd2`, `bl2sAdd3`, `bl2sRotr16`, `bl2sRotr12`, `bl2sRotr8` |
| `blake2b-simd` | crates.io:blake2b_simd | `blake2b_simd` | A pure CP BLAKE2b and BLAKE2bp implementation with 1-way, 2-way (SSE4.1-style), and 4-way… | `rotr64`, `readLeU64`, `writeLeU64`, `stateWordsToBytes`, `constantTimeEq` |
| `blake3-wasm` | npm:blake3-wasm | - | BLAKE3 hashing, keyed MAC, and key derivation with streaming API (npm/blake3-wasm@3.0.0) | `DigestEncoding`, `DigestOptions`, `load`, `isLoaded`, `NodeHash` |
| `block-buffer` | crates.io:block-buffer, crates.io:crypto-common | `block-padding`, `digest-block` | Zero-allocation fixed-size block streaming buffers (64/128-byte) and cryptographic paddin… | `bbWriteBe64`, `bbWriteLe64`, `BlockBuffer64`, `new`, `remaining` |
| `block-padding` | crates.io:block-padding | `cipher` | Zero-allocation PKCS#7 (constant-time padding-oracle-resistant unpad), ISO 7816-4, ANSI X… | `bpCopyBytes`, `pkcs7Pad`, `pkcs7UnpadCt`, `iso7816Pad`, `iso7816Unpad` |
| `blowfish` | crates.io:blowfish | - | Blowfish block cipher (big-endian, little-endian, and bcrypt salted key expansion) | `ByteOrder`, `nextU32Wrap`, `readU32Pair`, `writeU32Pair`, `Blowfish` |
| `bn.js` | npm:bn.js, crates.io:primitive-types | `bignumber.js`, `u256`, `uint` | Zero-allocation 256-bit unsigned big integer arithmetic (4x u64 limbs) | `Add64Res`, `Sub64Res`, `Mul64Res`, `addWithCarry64`, `subWithBorrow64` |
| `bollard-buildkit-proto` | crates.io:bollard-buildkit-proto | - | BuildKit LLB, Control, Frontend, FileSync, Secrets, SSHForward, Upload, and gRPC Health p… | `WireType`, `ProtoKeyValue`, `init`, `ProtoTag`, `GrpcMethodDescriptor` |
| `borrow-or-share` | crates.io:borrow-or-share | - | - | `BorrowMode`, `Ref`, `OwnedString`, `init`, `deinit` |
| `borsh` | crates.io:borsh | `borsh-derive` | Zero-allocation canonical little-endian Borsh binary serializer and deserializer | `i32ToBits`, `bitsToI32`, `i64ToBits`, `bitsToI64`, `BytesSpan` |
| `brorand` | npm:brorand | - | Cryptographically secure random byte generator (port of indutny/brorand) | `CustomRandSource`, `Rand`, `init`, `initCustom`, `generateInto` |
| `buildcheck` | npm:buildcheck | - | Build environment checking (a la autoconf) for C/C++ toolchains and Visual Studio detecti… | `VsVersion`, `VsModernSpec`, `VsOlderSpec`, `WinSdkParsed`, `VsSdkInfo` |
| `bwt` | crates.io:bwt | `burrows-wheeler`, `mtf` | Zero-allocation Burrows-Wheeler Transform (BWT) and Move-To-Front (MTF) reversible compre… | `BwtResult`, `cmpRotations`, `bwtForward`, `bwtInverse`, `mtfEncode` |
| `cache-control-parser` | npm:cache-control-parser | - | Zero-allocation RFC 9111 HTTP Cache-Control parser, formatter, and shared/private TTL cal… | `unquote`, `parseNonNegI64`, `writeStrChecked`, `writeU64Checked`, `appendDirectiveFlag` |
| `cacheable` | npm:cacheable | - | High-performance two-tier (primary/secondary) LRU+TTL caching library with shorthand TTLs… | `CacheableHooks`, `CacheableEvents`, `CacheableSyncEvents`, `HashAlgorithm`, `PerStoreTtl` |
| `cacheable-lookup` | npm:cacheable-lookup | - | A cacheable dns.lookup(...) that respects TTL | `LookupSource`, `RawDnsRecord`, `DnsEntry`, `clone`, `deinit` |
| `cacheable-request` | npm:cacheable-request | - | Wrap native HTTP requests with RFC compliant cache support | `ParsedUrl`, `parseWithWhatwg`, `normalizeUrlObject`, `formatNormalizedUrl`, `RequestOptions` |
| `cached` | crates.io:cached | - | High-performance caching structures, LRU/TTL/Expiring/Sharded stores, single-flight claim… | `Duration`, `fromNanos`, `fromMicros`, `fromMillis`, `fromSeconds` |
| `cbc` | crates.io:cbc | - | Zero-allocation pure CP AES-128-CBC and AES-256-CBC block cipher mode with PKCS#7 padding… | `cbcmReadBlock`, `cbcmWriteBlock`, `cbcmXorBlock`, `cbcmValidatePkcs7`, `aes128CbcEncryptBlocks` |
| `chacha20` | crates.io:chacha20 | - | Zero-allocation RFC 8439 ChaCha20 stream cipher (Rust chacha20 crate parity) | `cc20Add32`, `cc20Rotl16`, `cc20Rotl12`, `cc20Rotl8`, `cc20Rotl7` |
| `chacha20poly1305` | crates.io:chacha20poly1305 | - | Pure CP zero-allocation RFC 8439 ChaCha20-Poly1305 and XChaCha20-Poly1305 AEAD cipher (re… | `cp20Add32`, `cp20Rotl32`, `cp20ReadU32Le`, `cp20WriteU32Le`, `cp20WriteU64Le` |
| `change-case` | npm:change-case | `camelcase`, `convert_case`, `heck`, `idna` | Zero-heap full-featured case conversion library covering all 12 change-case v5 styles (ca… | `ccaseIsUpper`, `ccaseIsLower`, `ccaseIsDigit`, `ccaseIsAlnum`, `ccaseToUpper` |
| `chevrotain` | npm:chevrotain | - | Parser Building Toolkit for CP (migrated from npm/chevrotain@13.2.0) | `IRange`, `init`, `isValid`, `length`, `contains` |
| `chrome-launcher` | npm:chrome-launcher | - | Launch latest Chrome with the DevTools protocol port open | `defaultFlagsSlice`, `LauncherErrorInfo`, `errorInfo`, `Platform`, `isWslEnvironment` |
| `clf-parser` | npm:clf-parser | `apache-log`, `nginx-log` | Zero-allocation Apache/Nginx Common Log Format (CLF) and Combined Log Format parser and f… | `ClfRecord`, `invalidClf`, `isClfSpace`, `isLineEnd`, `parseClf` |
| `codespan-reporting` | crates.io:codespan-reporting | - | Zero-heap Rustc-style multi-line source code diagnostic renderer with line numbers, gutte… | `DiagSeverity`, `LineCol`, `Diagnostic`, `csrDigitWidth`, `severityLabel` |
| `commander` | npm:commander | `cac`, `clap`, `minimist`, `yargs` | Zero-allocation CLI command framework (npm commander v12 parity) composing yargs-parser a… | `cmdAppendByte`, `cmdIsFlagSep`, `cmdTrim`, `cmdEmptyItem`, `cmdMakeItem` |
| `const-oid` | crates.io:const-oid | `asn1-oid`, `oid` | Pure CP zero-allocation ITU-T X.690 ASN.1 Object Identifier (OID) parser, encoder, and co… | `coidZeroArcs`, `coidZeroDer`, `coidEncodeBase128U64`, `coidEncodeArcsToDer`, `coidWriteU32Dec` |
| `content-security-policy-builder` | npm:content-security-policy-builder | `csp`, `helmet-csp` | Zero-allocation W3C Content-Security-Policy 3 header builder and parser | `isValidDirectiveName`, `isValidSourceValue`, `CspBuilder`, `init`, `addDirective` |
| `crc-fast` | crates.io:crc-fast | - | Fast generic CRC-16, CRC-32, and CRC-64 checksum calculator with 16-lane lookup tables, G… | `CrcAlgorithm`, `CrcParams`, `new`, `paramsForAlgorithm`, `combineChecksums` |
| `crc16` | crates.io:crc16 | `crc-16`, `modbus-crc` | Zero-heap industrial CRC-16 checksums (CCITT-FALSE, XMODEM, MODBUS, KERMIT, ARC/IBM, USB)… | `reflectU16`, `crc16BuildTable`, `Crc16Hasher`, `initCustom`, `initCcittFalse` |
| `crc32c` | crates.io:crc32c | - | Zero-heap pure-CP CRC-32C (Castagnoli) checksum with streaming append, GF(2) combine, and… | `c32cByteStep`, `c32cGf2MatrixTimes`, `c32cGf2MatrixSquare`, `crc32cAppend`, `crc32c` |
| `crc32fast` | crates.io:crc32fast | - | Zero-heap IEEE 802.3 CRC-32 streaming Hasher with GF(2) combine, reset, and one-shot hash… | `crcByteStep`, `crcBuildTables`, `crcGf2MatrixTimes`, `crcGf2MatrixSquare`, `combineCrc32` |
| `crc64fast` | crates.io:crc64fast | `crc-64`, `crc64` | Zero-allocation 64-bit CRC checksum engine supporting ECMA-182, CRC-64/XZ, and CRC-64/GO… | `makeU64`, `buildSlice4Table`, `updateReflectedSlice4`, `updateNormalSlice4`, `Crc64Hasher` |
| `crc8` | crates.io:crc8 | `crc-8` | Zero-allocation CRC-8 checksum library (SMBus, Maxim 1-Wire, SAE-J1850, AUTOSAR, CDMA2000… | `reflect8`, `Crc8Hasher`, `initCustom`, `initSmbus`, `initMaxim` |
| `cronstrue` | npm:cronstrue | `cron-descriptor`, `cron-to-text` | Zero-allocation Cron expression to human-readable English & Chinese natural language tran… | `Locale`, `CronDescOptions`, `english`, `chinese`, `FieldItem` |
| `crypt` | npm:crypt | - | Utility functions for hashing and cryptography (rotl, rotr, endian, bytesToWords, wordsTo… | `rotl`, `rotr`, `endian`, `endianWords`, `randomBytes` |
| `crypto-bigint` | crates.io:crypto-bigint, crates.io:num-bigint-dig | - | Zero-allocation constant-time fixed-width 256-bit unsigned integer (U256) arithmetic and… | `cbiMask64`, `cbiAllOnes64`, `cbiCtMask`, `cbiReadBeU64`, `cbiReadLeU64` |
| `crypto-random-string` | npm:crypto-random-string | - | Generate a cryptographically strong random string (npm crypto-random-string 1:1 port in p… | `RandomStringType`, `Options`, `fillWithRandomBytes`, `parseTypeName`, `generateForCustomCharacters` |
| `ctr` | crates.io:ctr | - | Zero-allocation NIST SP 800-38A AES-CTR stream cipher modes (Ctr128BE / Ctr128LE) with O… | `ctrZeroBlock`, `ctrAddBe128`, `ctrAddLe128`, `Aes128Ctr128Be`, `new` |
| `curve25519-dalek` | crates.io:curve25519-dalek, crates.io:x25519-dalek | - | Zero-allocation constant-time RFC 7748 X25519 elliptic curve Diffie-Hellman and GF(2^255… | `c25Carry`, `c25Sel`, `FieldElement`, `fromBytes`, `toBytes` |
| `d3-random` | npm:d3-random | - | Generate random numbers from various distributions. (npm d3-random 1:1 port in pure CP) | `RandomLcg`, `init`, `next`, `randomLcg`, `RandomSource` |
| `d3-shape` | npm:d3-shape | - | Pure CP SVG shape and pie chart path generator (line, step, arc, pie) | `Point2D`, `PieSlice`, `d3shWriteByte`, `d3shWriteStr`, `d3shWriteU64` |
| `dary-heap` | crates.io:dary_heap | `dary_heap` | A d-ary heap (DaryHeap, BinaryHeap..OctonaryHeap, PeekMut, Drain, DrainSorted, IntoIterSo… | `BinaryHeap`, `TernaryHeap`, `QuaternaryHeap`, `QuinaryHeap`, `SenaryHeap` |
| `dataloader` | npm:dataloader | - | DataLoader is a generic utility for batching and caching data fetches as part of an appli… | `LoadResult`, `LoadCell`, `LoaderStats`, `Options`, `getValidMaxBatchSize` |
| `der` | crates.io:der, crates.io:der-parser | `asn1-der`, `pkcs8`, `spki` | Zero-allocation ITU-T X.690 ASN.1 DER encoder and strict decoder reusing const-oid for OI… | `derEmptySlice`, `derMinBytesUsize`, `DerHeader`, `DerTlvResult`, `DerSliceResult` |
| `deranged` | crates.io:deranged | `ranged-int` | Zero-heap ranged bounded integers with checked, saturating, and clamped arithmetic matchi… | `RangedI64`, `new`, `newSaturating`, `get`, `min` |
| `derive-getters` | cp-native | - | Simple boilerplate #[derive(Getters)] and #[derive(Dissolve)] generator (CP port of crate… | `getters`, `gettersAutoCopy`, `dissolve`, `deriveBoth`, `countGeneratedGetters` |
| `derive-new` | cp-native | - | #[derive(new)] constructor generator for structs and enums with #[new(default\|into\|into… | `FieldAttrKind`, `FieldAttr`, `none`, `defaultAttr`, `intoAttr` |
| `derive-utils` | cp-native | - | Procedural macro helper for deriving traits on enums by delegating to variants (CP port o… | `quickDerive`, `deriveInherentMethods`, `countAssociatedTypes` |
| `derive-where` | crates.io:derive-where | - | Custom derive engine with fine-grained where-clause bounds, skip groups, incomparable var… | `DiagSpan`, `unknown`, `at`, `range`, `isKnown` |
| `des` | crates.io:des | - | Pure CP Data Encryption Standard (DES) and Triple DES (TdesEde3, TdesEee3, TdesEde2, Tdes… | `readBeU64`, `writeBeU64`, `fp`, `ip`, `genKeys` |
| `des.js` | npm:des.js | - | DES, 3DES-EDE and CBC block cipher modes — pure CP port of indutny/des.js reusing package… | `readUInt32BE`, `writeUInt32BE`, `ip`, `rip`, `pc1` |
| `destr` | npm:destr | - | A faster, secure and convenient alternative for JSON.parse (npm destr 1:1 port in pure CP) | `DestrOptions`, `DestrKind`, `DestrValue`, `deinit`, `isNull` |
| `destroy` | npm:destroy | - | Zero-heap safe idempotent stream and file-descriptor destroyer with lifecycle completion… | `DestroyableStream`, `generic`, `readFile`, `zlib`, `isDestroyed` |
| `did-resolver` | npm:did-resolver, crates.io:ssi-dids | `did-jwt`, `did-url` | Zero-heap W3C DID Core 1.0 Decentralized Identifier & DID URL parser, strict character va… | `DidUrl`, `isValidMethod`, `isValidMethodId`, `parseDid`, `appendSlice` |
| `doctrine` | npm:doctrine | - | Zero-allocation JSDoc comment parser extracting description and @param/@returns/@type/@de… | `JsDocTag`, `docIsSpace`, `docStripLinePrefix`, `docTagHasName`, `docParseTagLine` |
| `dom-helpers` | npm:dom-helpers | - | Tiny modular DOM manipulation, class/style/attribute, traversal, geometry, scroll, event… | - |
| `ecc-jsbn` | npm:ecc-jsbn | - | Elliptic Curve Cryptography over jsbn BigInteger: secp128r1/secp160r1/secp192r1/secp224r1… | `NamedCurve`, `getCurveByName`, `ECKey`, `fromPrivateHex`, `fromPublicHex` |
| `ecdsa` | crates.io:ecdsa | `signature` | Pure CP zero-allocation ECDSA signature codec (RFC 3279 ASN.1 DER <-> fixed r\|\|s for P… | `ecsigZero48`, `ecsigIsAllZero`, `ecsigP256Order`, `ecsigP256HalfOrder`, `ecsigCmpBe32` |
| `ecdsa-sig-formatter` | npm:ecdsa-sig-formatter | - | Zero-allocation ASN.1 DER <-> JOSE IEEE P1363 (r \|\| s) ECDSA signature converter for ES… | `EcdsaAlg`, `paramBytes`, `esfParseDerInt`, `esfTrimLeadingZeros`, `derToJose` |
| `ed25519` | crates.io:ed25519, crates.io:ed25519-dalek | - | Zero-heap RFC 8032 Ed25519 signature & key containers, canonical scalar S < L validation… | `ed25Zero32`, `ed25Zero64`, `ed25GroupOrderL`, `ed25SpkiPrefix`, `ed25Pkcs8Prefix` |
| `elliptic` | npm:elliptic | - | Fast elliptic-curve cryptography in pure CP (ECDSA, ECDH, EdDSA, secp256k1, NIST P-192/P… | `ec`, `eddsa`, `rand` |
| `envsubst` | npm:dotenv-expand, crates.io:envsubst | `envsub`, `shellexpand` | Zero-allocation POSIX / Docker / K8s environment variable template expansion engine (dote… | `isVarStart`, `isVarCont`, `EnvMap`, `init`, `set` |
| `escape-html` | npm:escape-html, npm:entities | `decode-html` | - | `needsHtmlEscape`, `escapedHtmlLen`, `escapeHtml`, `unescapeHtml` |
| `fast-chemail` | crates.io:fast_chemail | `fast_chemail` | Fast RFC 5321/5322/3696/1034 email address validator (isValidEmail, parseEmail, ParseErro… | `isLocalAtomSpecial`, `isLetDig`, `isValidEmail`, `is_valid_email`, `parseEmail` |
| `faster-hex` | crates.io:faster-hex | - | Fast, checked hex encoding and decoding with SIMD and no_std support | `ErrorKind`, `HexError`, `invalidChar`, `outputTooSmall`, `lengthMismatch` |
| `fastrand` | crates.io:fastrand | `wyrand` | Zero-allocation WyRand 64-bit PRNG with unbiased range sampling, 53-bit unit floats, Fish… | `addWrap64`, `subWrap64`, `addWrap32`, `mulWrap32`, `negWrap32` |
| `file-entry-cache` | npm:file-entry-cache | `flat-cache` | Zero-heap incremental build and lint file metadata cache in pure CP (covers flat-cache) | `FileCacheEntry`, `fecStrEq`, `fecEmptyEntry`, `fecPathExists`, `FileEntryCache` |
| `filedescriptor` | crates.io:filedescriptor | - | Portable file descriptor wrapper with dup, dup2, cloexec, non-blocking, pipe, socketpair… | `StdioDescriptor`, `FileDescriptor`, `fromHandle`, `fromRawFd`, `fromFd` |
| `filenamify` | npm:filenamify | - | Zero-allocation cross-platform safe filename sanitizer (npm filenamify v6 parity) | `fnmIsInvalidChar`, `fnmHasInvalidChar`, `fnmToLowerAscii`, `fnmEq3IgnoreCase`, `fnmMatchAt` |
| `find-cache-dir` | npm:find-cache-dir | - | Finds the common standard cache directory (node_modules/.cache/<name>) respecting CACHE_D… | `FindCacheDirOptions`, `isIgnoredEnvVal`, `isWritable`, `useDirectory`, `findPkgDir` |
| `fixed-hash` | crates.io:fixed-hash | - | Fixed-size hash byte arrays H32/H64/H128/H160/H256/H512 with hex, bitwise, cmp, byteorder… | `Ordering`, `ByteOrder`, `isHostBigEndian`, `hexNibble`, `parseHexInto` |
| `fletcher` | crates.io:fletcher | `fletcher16`, `fletcher32` | Zero-heap Fletcher-16, Fletcher-32, and Fletcher-64 position-sensitive checksums in pure… | `Fletcher16`, `new`, `init`, `withInitialValues`, `update` |
| `fnv` | crates.io:fnv | `fnv1a` | Zero-allocation FNV-1a 32/64-bit and Rust rustc-hash FxHash 64-bit streaming non-cryptogr… | `Default`, `default`, `Hasher`, `finish`, `writeSlice` |
| `foldhash` | crates.io:foldhash | - | Zero-allocation 64x64->128-bit folded-multiply non-cryptographic hasher with Fast and Qua… | `makeU64`, `addWrap64`, `foldedMultiply`, `foldedMultiply32BitApprox`, `rotateRight` |
| `form-data-encoder` | npm:form-data-encoder | - | Spec-compliant RFC 7578 multipart/form-data encoder (npm form-data-encoder 1:1 port in pu… | `createBoundary`, `createDefaultBoundary`, `escapeName`, `normalizeValue`, `ChunkIterator` |
| `futoin-hkdf` | npm:futoin-hkdf | `hkdf` | Pure CP zero-allocation RFC 5869 HKDF-SHA256 key derivation function (RustCrypto hkdf par… | `hkdfStreamingHmac`, `hkdfExtract`, `hkdfExpand`, `hkdfDerive` |
| `fuzzy-matcher` | crates.io:fuzzy-matcher | - | Fuzzy matching algorithms (Skim V1/V2 affine-gap DP and Clangd DP) | `CaseMatching`, `MatchResult`, `deinit`, `decodeUtf8Chars`, `charEqual` |
| `gix-hash` | crates.io:gix-hash | - | Borrowed and owned git hash digests (ObjectId, oid, Kind, Prefix, ChangeId, Hasher, io) —… | `HashErrorKind`, `Ordering`, `compareBytes`, `hashDigestBytes`, `hexCharToNibble` |
| `gix-shallow` | crates.io:gix-shallow | - | Handle Git shallow boundary files (read, write, Update) — 1:1 port of crates.io/gix-shall… | `ShallowErrorKind`, `UpdateKind`, `Update`, `shallow`, `unshallow` |
| `gpu-descriptor` | crates.io:gpu-descriptor | - | Vulkan-style pooled GPU descriptor set allocator in pure CP (1:1 port of crates.io/gpu-de… | `DescriptorSet`, `DescriptorPoolEntry`, `BucketKey`, `eql`, `scaleDescriptorCount` |
| `gpu-descriptor-types` | crates.io:gpu-descriptor-types | - | Core types and device abstraction for gpu-descriptor in pure CP (1:1 port of crates.io/gp… | `std`, `DescriptorPoolCreateFlags`, `EMPTY`, `FREE_DESCRIPTOR_SET`, `UPDATE_AFTER_BIND` |
| `graphemer` | npm:graphemer | - | Unicode UAX #29 grapheme cluster splitter, iterator, and counter in pure CP | `Graphemer`, `init`, `getGraphemeBreakProperty`, `getEmojiProperty`, `nextBreak` |
| `gzip-header` | crates.io:gzip-header | - | Decode and encode gzip headers with a CRC-32 reader wrapper — 1:1 port of crates.io/gzip… | `FileSystemType`, `ExtraFlags`, `defaultHostOs`, `GzBuilder`, `new` |
| `handlebars` | npm:handlebars | `handlebars-rust`, `minijinja`, `mustache`, `tera` | Zero-allocation Handlebars template engine (npm handlebars v4 parity) composing escape-ht… | `HbsEntry`, `HbsContext`, `new`, `setStr`, `setBool` |
| `hash.js` | npm:hash.js | - | SHA-1, SHA-224, SHA-256, SHA-384, SHA-512, RIPEMD-160 and HMAC streaming hash library — p… | `toArray`, `toHex`, `htonl`, `zero2`, `zero8` |
| `hashery` | npm:hashery | - | Fast, extensible hashing with FIFO caching, fuzzy provider lookup, WebCrypto (SHA-256/384… | `ToHashContext`, `ToHashResult`, `HasheryOptions`, `ToHashOptions`, `ToNumberOptions` |
| `header-case` | npm:header-case | - | Transform into a dash separated string of capitalized words (npm header-case 1:1 port in… | `headerCaseWithOptions`, `headerCase` |
| `headers-polyfill` | npm:headers-polyfill | - | WHATWG Fetch Headers polyfill with append/delete/get/has/set/getSetCookie/raw/entries/key… | `HeaderEntry`, `isTokenChar`, `isValidHeaderName`, `isValidHeaderValue`, `normalizeHeaderValue` |
| `heck` | crates.io:heck | `convert_case` | Zero-allocation Rust heck-compatible case conversion engine (PascalCase, camelCase, snake… | `WordMode`, `CaseStyle`, `FmtBuffer`, `new`, `written` |
| `helmet` | npm:helmet | `content-security-policy-builder`, `csp-header` | Zero-heap HTTP security response headers policy generator (CSP, HSTS, COOP, CORP, X-Frame… | `HelmetOptions`, `defaultStrict`, `minimal`, `hlmWriteByte`, `hlmWriteStr` |
| `help-me` | npm:help-me | - | Help command for CLI applications, partner of minimist and commist | `HelpMeOptions`, `HelpFileEntry`, `deinit`, `isDirectory`, `matchHelpPattern` |
| `hex` | crates.io:hex | `const-hex`, `hex-encode` | Zero-allocation hexadecimal encoder/decoder, fixed-width integer hex formatter, and canon… | `appendByte`, `encodeHex`, `encodeHexUpper`, `isValidHex`, `decodeHex` |
| `hex-conservative` | crates.io:hex-conservative | - | A hex encoding and decoding crate with a conservative MSRV and dependency policy | `DecodeVecResult`, `DecodeFixedSliceResult`, `DecodeArrayResult`, `decodeToVec`, `decodeToSlice` |
| `hex-literal` | crates.io:hex-literal | - | Compile-time and runtime hexadecimal string literal decoder into byte arrays (migrated fr… | `HexErrorKind`, `StepResult`, `nextHexChar`, `nextByte`, `hexLen` |
| `hex-rgb` | npm:hex-rgb, npm:colord | `colord`, `rgb-hex`, `tinycolor2` | Zero-allocation CSS hex color (#RGB, #RGBA, #RRGGBB, #RRGGBBAA) parser, formatter, Porter… | `Rgba`, `parseHexColor`, `formatHex6`, `formatHex8`, `packRgba32` |
| `hexdump-nodejs` | npm:hexdump-nodejs, crates.io:pretty-hex | `buffer-hexdump`, `hexplay` | Zero-allocation canonical hexdump -C 16-byte-per-line binary debugger, spaced hex encoder… | `buildPrintableLut`, `formatLine`, `formatDump`, `encodeHexSpaced`, `firstDiffOffset` |
| `hexf-parse` | crates.io:hexf-parse | - | Parses hexadecimal float literals (f32 and f64) | `ParseHexfErrorKind`, `ParseHexfErrorInfo`, `fromError`, `text`, `description` |
| `hkdf` | crates.io:hkdf | - | Zero-heap RFC 5869 HKDF-SHA256 key derivation function (extract, expand, one-shot) (crate… | `HKDF_HASH_LEN`, `HKDF_MAX_OKM_LEN`, `HKDF_SHA256_HASH_LEN`, `HKDF_SHA256_MAX_OKM_LEN`, `HKDF_SHA384_HASH_LEN` |
| `hmac` | crates.io:hmac | - | Zero-heap RFC 2104 streaming HMAC-SHA256 MAC with constant-time verify and hex output (cr… | `HMAC_SHA256_LEN`, `HMAC_BLOCK_SIZE`, `HMAC_SHA512_LEN`, `HMAC_SHA512_BLOCK_SIZE`, `ctEqualBytes` |
| `hmac-drbg` | npm:hmac-drbg | - | Deterministic random bit generator (HMAC-DRBG, NIST SP 800-90A) in pure CP | `Encoding`, `Options`, `hmacStrength`, `hexNibble`, `decodeInput` |
| `hmac-sha256` | crates.io:hmac-sha256 | - | Self-contained SHA-256, HMAC-SHA256, and HKDF-SHA256 streaming & one-shot API (1:1 port o… | `Hash`, `new`, `default`, `blockSize`, `outputSize` |
| `http-digest-client` | npm:http-digest-client, crates.io:digest_auth | `digest-fetch` | Zero-allocation RFC 7616 / RFC 2617 HTTP Digest Authentication challenge & authorization… | `DigestChallenge`, `DigestResponse`, `digIsSpace`, `trimSlice`, `stripDigestPrefix` |
| `http-range-header` | crates.io:http-range-header | - | - | `RangePosition`, `SyntacticByteRange`, `ValidatedByteRange`, `byteLen`, `hrhIsSpace` |
| `http-status-codes` | npm:http-status-codes | - | Zero-allocation RFC 9110, WebDAV, and Cloudflare HTTP status code constants, bidirectiona… | `StatusClass`, `reasonPhrase`, `isSep`, `eqNormalizedPhrase`, `codeFromPhrase` |
| `hyperdyperid` | npm:hyperdyperid | - | Fast xorshift32-based random ID and base-36 string generators | `seedNonZeroU32`, `map1`, `map2`, `map3`, `Xorshift32` |
| `hyphenate-style-name` | npm:hyphenate-style-name | - | Hyphenates a camelcased CSS property name | `hyphenateStyleName` |
| `immer` | npm:immer | `immer-patches` | Zero-heap structured state patches (Immer / RFC 6902) and RFC 6901 JSON Pointer codec wit… | `PatchOp`, `StatePatch`, `StateEntry`, `immpStrEq`, `immpWriteByte` |
| `inherent` | crates.io:inherent | - | Attribute macro expander making trait impl methods callable inherently on Self without im… | `ReceiverKind`, `MethodParam`, `init`, `TraitMethod`, `withAsync` |
| `input-otp` | npm:input-otp | - | One-time password input state machine, caret/selection mirroring, slot renderer, paste tr… | `isAsciiDigit`, `isAsciiAlpha`, `isAsciiAlnum`, `matchesCharClass`, `matchesRegexPattern` |
| `iron-webcrypto` | npm:iron-webcrypto | - | Iron v2 authenticated encrypted cookie/token seal & unseal (PBKDF2-SHA1 + AES-256-CBC / A… | `AlgorithmKind`, `KeyOptions`, `SealOptions`, `defaults`, `PasswordSpec` |
| `is-accessor-descriptor` | npm:is-accessor-descriptor | - | Returns true if a value has the characteristics of a valid JavaScript accessor descriptor | `JsType`, `PropEntry`, `NamedDescriptor`, `isObject`, `isAccessorDescriptor` |
| `is-data-descriptor` | npm:is-data-descriptor | - | Returns true if a value has the characteristics of a valid JavaScript data descriptor | `JsType`, `PropEntry`, `NamedDescriptor`, `isObject`, `isDataDescriptor` |
| `is-descriptor` | npm:is-descriptor | - | Returns true if a value has the characteristics of a valid JavaScript descriptor | `toAccType`, `checkAccessor`, `isDescriptor`, `isDescriptorVal`, `isDescriptorProp` |
| `jsbarcode` | npm:jsbarcode | `barcoders`, `bwip-js`, `ean13` | Zero-allocation 1D barcode encoder & SVG renderer (JsBarcode / barcoders parity: EAN-13… | `Barcode`, `empty`, `pushBit`, `pushBits`, `pushWidths` |
| `json-schema-traverse` | npm:json-schema-traverse | - | Zero-allocation JSON Schema traversal engine with RFC 6901 JSON Pointer generation | `SchemaNodeKind`, `SchemaVisitEvent`, `pointer`, `schemaSlice`, `JstvSpan` |
| `jwks-rsa` | npm:jwks-rsa | - | Library to retrieve signing keys from a JWKS (JSON Web Key Set) endpoint (CP port of auth… | `ErrorKind`, `ErrorDetail`, `name`, `makeArgumentError`, `makeJwksError` |
| `jwt-decode` | npm:jwt-decode, crates.io:jsonwebtoken | `jws` | Zero-allocation RFC 7519 JWT segment splitter, Base64URL decoder, exp/nbf leeway validato… | `splitToken`, `decodeBase64Url`, `decodeHeader`, `decodePayload`, `isExpired` |
| `kafkajs` | npm:kafkajs, crates.io:rdkafka | `rskafka` | Zero-allocation Apache Kafka / Redpanda topic validator, official Murmur2 DefaultPartitio… | `TopicPartition`, `isTopicChar`, `isValidTopicName`, `hasMetricCollisionRisk`, `murmur2` |
| `kalman-filters` | crates.io:kalman-filters | `kalman`, `kfilter` | Zero-allocation 1D scalar and 2D constant-velocity Kalman filters with Joseph-form covari… | `Kalman1D`, `init`, `predict`, `update`, `step` |
| `ksuid` | npm:ksuid, crates.io:svix-ksuid | `ksuid-rs`, `svix-ksuid` | Zero-heap Segment KSUID (20-byte K-Sortable Unique IDentifier) 27-character Base62 encode… | `Ksuid`, `b62Char`, `b62Val`, `fromParts`, `timestampSecs` |
| `lerp` | npm:lerp, npm:eases | `clamp`, `easing`, `easing-functions`, `remap` | Zero-heap interpolation, range remapping, angle conversion, and easing curves in pure CP | `absF64`, `minF64`, `maxF64`, `clamp`, `clamp01` |
| `libsecp256k1` | crates.io:libsecp256k1 | - | Pure CP secp256k1 ECDSA signing (RFC 6979), verification, public key recovery, key tweaki… | `HmacDrbgSha256`, `new`, `newWithExtra`, `update`, `generate` |
| `libsecp256k1-core` | crates.io:libsecp256k1-core | - | Core secp256k1 finite field (10x26), scalar (8x32), affine/jacobian group arithmetic, ECM… | `Error`, `FieldSqrtResult`, `Ordering`, `FieldStorage`, `default` |
| `libsecp256k1-gen-ecmult` | crates.io:libsecp256k1-gen-ecmult | - | Precomputed secp256k1 ECMult table codegen formatter in pure CP (1:1 port of crates.io/li… | `FieldStorage`, `AffineStorage`, `generateTo` |
| `libsecp256k1-gen-genmult` | crates.io:libsecp256k1-gen-genmult | - | Precomputed secp256k1 ECMultGen 2D table codegen formatter in pure CP (1:1 port of crates… | `generateTo` |
| `loader-runner` | npm:loader-runner | - | Runs (webpack) loaders with pitching, normal execution, identifier parsing, and dependenc… | `utf8BufferToString`, `escapeHash`, `ParsedIdentifier`, `deinit`, `parseIdentifier` |
| `lodash` | npm:lodash, npm:dot-prop | `lodash-es`, `underscore` | Zero-allocation dot-path parser and deep JSON path reader (dot-prop / lodash.get / dlv pa… | `PathSegment`, `ParsedDotPath`, `get`, `emptySegment`, `invalidPath` |
| `lru-cache` | npm:lru-cache, crates.io:lru | `hashlink`, `lru`, `quick-lru` | Zero-allocation O(1) LRU cache with intrusive doubly-linked list, open-addressing FNV-1a… | `fnv1a64`, `copyBytes`, `LruConfig`, `LruStats`, `hitRate` |
| `map-cache` | npm:map-cache | - | Basic cache object for storing key-value pairs (pure CP 1:1 port of npm map-cache) | `isProtoKey`, `MapCache` |
| `matcher` | npm:matcher | - | Simple wildcard matching (pure CP 1:1 port of npm matcher) | `MatcherOptions`, `splitOnWildcards`, `matchesParts`, `normalizeCase`, `CompiledPattern` |
| `md-5` | crates.io:md-5 | `md5` | Zero-allocation RFC 1321 MD5 cryptographic hash streaming implementation (Rust md-5/md5 c… | `md5Add32`, `md5Add4`, `md5Rotl32`, `md5ShiftAt`, `md5ConstAt` |
| `md5` | npm:md5 | - | MD5 hex, bytes, and binary string hashing for strings and buffers backed by cap:crypto | `Encoding`, `Md5Options`, `Md5Error`, `bytesToHex`, `hexNibble` |
| `merge-descriptors` | npm:merge-descriptors, npm:defu | `defaults`, `extend-shallow` | Zero-allocation property descriptor table and safe descriptor merge engine for CP (clean… | `mgdStrEq`, `PropDescriptor`, `data`, `readonly`, `mgdEmptyDesc` |
| `metrics-exporter-prometheus` | crates.io:metrics-exporter-prometheus | - | Prometheus metrics recorder, text & protobuf exposition renderer, native histograms, HTTP… | `MetricKindMask`, `contains`, `unionWith`, `Label`, `new` |
| `metro-cache` | npm:metro-cache | - | Metro bundler multi-tier cache with FileStore, AutoCleanFileStore, HttpStore, HttpGetStor… | `HttpError`, `init`, `isClientError`, `isServerError`, `isSuccess` |
| `metro-cache-key` | npm:metro-cache-key | - | Compute deterministic MD5 cache keys across an ordered list of files reusing cap:fs and c… | `getCacheKey` |
| `micromark-util-sanitize-uri` | npm:micromark-util-sanitize-uri | `micromark-util-encode` | Zero-allocation safe URI sanitizer and RFC 3986 percent-encoder blocking unsafe schemes | `surIsSafeUriByte`, `isSafeUri`, `sanitizeUri` |
| `minimalistic-crypto-utils` | npm:minimalistic-crypto-utils | - | Minimalistic tools for JS crypto modules | `toArrayBytes`, `toArray`, `zero2`, `toHex`, `encode` |
| `miniz_oxide` | crates.io:miniz_oxide | `fflate`, `flate2`, `pako` | Single-file lossless compression & ZIP archive creation/extraction engine (miniz 3.0.2) | `versionString`, `compressBound`, `adler32`, `adler32Update`, `compressToVec` |
| `morse-decoder` | npm:morse-decoder, crates.io:morse | `morse` | Zero-heap ITU-R M.1677 International Morse Code encoder and decoder supporting A-Z, 0-9… | `encodeChar`, `decodeSymbol`, `encodeText`, `decodeText` |
| `morton-encoding` | crates.io:morton-encoding | `hilbert`, `zorder` | Zero-allocation 2D/3D Z-Order (Morton) bit-interleaving codec and 2D Hilbert space-fillin… | `Point2D`, `Point3D`, `splitBy1`, `compactBy1`, `encode2D` |
| `multihash` | crates.io:multihash | - | Self-describing hash digest format (Multihash, varint framing, no_std_io, SCALE & serde c… | `IoErrorKind`, `IoError`, `ok`, `new`, `isOk` |
| `murmur3` | crates.io:murmur3, npm:imurmurhash | `fastmurmur3`, `murmurhash3js` | Zero-heap MurmurHash3 (32-bit x86 & 128-bit x64) deterministic non-cryptographic hash fun… | `rotl32`, `rotl64`, `fmix32`, `fmix64`, `murmur3_32` |
| `mustache` | npm:mustache | - | Zero-heap Mustache v1.4 logic-less template engine for CP with XSS-safe HTML escaping via… | `mstCopyBytes`, `mstAppendSlice`, `mstAppendByte`, `mstFindSubstr2`, `mstFindSubstr3` |
| `named-placeholders` | npm:named-placeholders | - | Compile named SQL placeholders (:name) to positional (?) or numbered ($1) parameters | `Param`, `CompilerConfig`, `ParamMatch`, `CachedTree`, `ParseResult` |
| `nanoid` | npm:nanoid | - | Zero-heap, URL-safe, bitmask-unbiased unique ID generator with custom alphabet and determ… | `nidStepState`, `nidBitmask`, `nidContainsByte`, `nanoidFromBytes`, `customAlphabetFromBytes` |
| `nanorand` | crates.io:nanorand | - | Fast, zero-dependency random number generation (WyRand, Pcg64, ChaCha8/12/20, BufferedRng… | `nextEntropyWord`, `seedSystemEntropy`, `systemEntropy`, `rdseedEntropy`, `backupEntropy` |
| `needle` | npm:needle | - | Nimble, streamable HTTP client for CP supporting Basic/Digest auth, RFC 6265 cookies, que… | - |
| `nkeys` | crates.io:nkeys | - | NATS NKey Ed25519 signing and X25519 Curve keypair library with Base32 + CRC16-XMODEM enc… | `isWeakEd25519PublicKey`, `KeyPair`, `init`, `newFromRaw`, `ed25519FromRaw` |
| `node-emoji` | npm:node-emoji | - | Friendly emoji lookups and parsing utilities (:shortcode: <-> Unicode emoji: get, which… | `EmojiMatch`, `normalizeName`, `stripModifiersBuf`, `findByName`, `findByCode` |
| `nohash-hasher` | crates.io:nohash-hasher | - | Zero-overhead identity integer hasher and Fibonacci/SplitMix64 integer key mixers for has… | `INT_TABLE_CAP`, `IntHasher`, `writeU8`, `writeU16`, `writeU32` |
| `nth-check` | npm:nth-check | - | Zero-allocation CSS :nth-child(An+B) microsyntax parser and index matcher | `NthRule`, `matches`, `parseNth`, `nthCheck` |
| `num-conv` | crates.io:num-conv | `checked-cast` | Zero-heap lossless widening, explicit truncating, checked, and saturating integer convers… | `CheckedU8`, `CheckedU16`, `CheckedU32`, `CheckedI8`, `CheckedI16` |
| `num-order` | crates.io:num-order | - | Numerically consistent cross-type Eq, Ord, and Hash across signed/unsigned ints, floats… | `NumOrd`, `sortNums`, `minNum`, `maxNum`, `clampNum` |
| `numpy` | crates.io:numpy | - | NumPy N-dimensional array, ABI descriptors, DType system, runtime borrow checking, Dateti… | `NpyOrder`, `NpyScalarKind`, `NpySortKind`, `NpySearchSide`, `NpyDatetimeUnit` |
| `ohash` | npm:ohash | - | UnJS deterministic value serializer, SHA-256 base64url digest/hash, objectHash, murmurHas… | `ObjectEntry`, `NamedObject`, `MapEntry`, `FunctionVal`, `asciiWeight` |
| `oid-registry` | crates.io:oid-registry | - | Zero-allocation static X.509/PKCS/TLS/NIST/RFC OID registry with DER OID encoder and deco… | `OidEntry`, `oidrEntryAt`, `oidrStrEq`, `oidEntryCount`, `lookupOid` |
| `on-finished` | npm:on-finished | - | Zero-heap HTTP message/stream completion tracker with once-only finish/error/close lifecy… | `ListenerSlot`, `StreamLifecycle`, `new`, `isFinished`, `isReadableFinished` |
| `oorandom` | crates.io:oorandom | - | Zero-heap deterministic PCG32 (XSH RR 64/32) and dual-stream PCG64 PRNG in pure CP (model… | `RangeU32`, `new`, `isEmpty`, `len`, `RangeU64` |
| `ordered-float` | crates.io:ordered-float | - | Zero-heap IEEE-754 total ordering, canonical hashing, and NaN-safe min/max/clamp for f64… | `isNanF64`, `isInfiniteF64`, `isFiniteF64`, `cmpOrderedF64`, `eqOrderedF64` |
| `ordered-multimap` | crates.io:ordered-multimap | - | Zero-heap insertion-ordered multimap supporting multiple values per key | `ommEmptyStrings`, `ommStrEq`, `OrderedMultiMap`, `new`, `append` |
| `parse-link-header` | npm:parse-link-header | `http-link-header`, `parse_link_header` | Zero-allocation RFC 8288 HTTP Link header parser and builder with GitHub/REST pagination… | `LinkEntry`, `empty`, `relMatches`, `LinkHeader`, `entryAt` |
| `password-hash` | crates.io:password-hash | - | Zero-allocation pure CP PHC string format parser, serializer, and constant-time comparato… | `PhcParam`, `PhcHash`, `phchEmptyHash`, `phchIsLowerAlnumHyphen`, `phchIsParamValueChar` |
| `pathe` | npm:pathe, npm:path-is-absolute | - | Zero-allocation universal POSIX-normalized path utilities preserving Windows drive letter… | `pthIsSep`, `pthIsAlpha`, `pthIsSchemeChar`, `pthHasDrivePrefix`, `pthProtocolPrefixLen` |
| `pbkdf2` | crates.io:pbkdf2 | - | Pure CP zero-allocation RFC 2898 / RFC 8018 PBKDF2-HMAC-SHA256 password-based key derivat… | `Pbkdf2Pads`, `pbkdf2InitPads`, `pbkdf2HmacSaltBlock`, `pbkdf2Hmac32`, `pbkdf2HmacSha256` |
| `pcg-random` | npm:pcg-random | `pcg32` | Zero-heap Melissa O'Neill PCG-XSH-RR 32-bit deterministic PRNG with stream separation, un… | `pcgMult`, `defaultStream`, `add64`, `mul64`, `rotr32` |
| `pem` | crates.io:pem, crates.io:rustls-pemfile | `pem-jwk`, `pem-rs`, `pemfile`, `rfc7468` | Zero-heap RFC 7468 PEM armor multi-block parser, validator, and 64-column wrapped encoder… | `PemBlock`, `PemBundle`, `isValidLabel`, `parsePemFrom`, `parsePem` |
| `pem-rfc7468` | crates.io:pem-rfc7468 | - | Zero-allocation RFC 7468 PEM encoder and strict decoder reusing base64ct for constant-tim… | `PemLabel`, `empty`, `isEmpty`, `PemSlice`, `isOk` |
| `phf_generator` | crates.io:phf_generator | `phf`, `phf_shared` | Zero-allocation CHD Displace-Hash-Compress perfect hash table builder and O(1) lookup | `add64`, `mul64`, `mix64`, `PhfHashes`, `PhfBuildResult` |
| `pkcs1` | crates.io:pkcs1 | - | Zero-allocation RFC 8017 PKCS#1 RSAPublicKey and RSAPrivateKey DER/PEM codec reusing der… | `pk1WriteBigUint`, `pk1ReadBigUint`, `RsaPublicKey`, `empty`, `new` |
| `pkcs5` | crates.io:pkcs5 | - | Pure-CP implementation of PKCS#5 (RFC 8018): PBES1/PBES2, PBKDF2, scrypt, AES-CBC/AES-GCM… | `EncryptionSchemeKind`, `EncryptionScheme`, `fromPbes2`, `fromPbes1`, `oid` |
| `pkcs8` | crates.io:pkcs8 | - | Zero-allocation RFC 5958 PKCS#8 PrivateKeyInfo / OneAsymmetricKey & RFC 8410 Ed25519 DER… | `Pk8LenDecode`, `pk8ZeroPrivBuf`, `pk8ZeroPubBuf`, `pk8DerLenSize`, `pk8WriteDerLen` |
| `poly1305` | crates.io:poly1305 | - | Pure CP zero-allocation RFC 8439 Poly1305 one-time authenticator (Donna 26-bit limbs + co… | `p1305ReadU32Le`, `p1305WriteU32Le`, `Poly1305`, `init`, `processBlock` |
| `potpack` | npm:potpack | - | A tiny JavaScript library for packing 2D rectangles into a near-square container (useful… | `PotpackBox`, `PotpackStats`, `Space`, `compareBoxHeightDesc`, `potpack` |
| `primal-check` | crates.io:primal-check | - | Fast deterministic primality and perfect/prime power checks for u64 integers | `mod_mul`, `mod_sqr`, `mod_exp`, `miller_rabin`, `PerfectPower` |
| `priority-queue` | crates.io:priority-queue | `heap-js`, `indexed-heap` | Zero-allocation Indexed Binary Min-Heap with O(log N) dynamic changePriority and arbitrar… | `PqItem`, `IndexedMinHeap`, `init`, `len`, `isEmpty` |
| `prom-client` | npm:prom-client | `openmetrics`, `prometheus` | Zero-heap Prometheus / OpenMetrics text exposition format serializer with strict metric/l… | `Label`, `isValidMetricName`, `isValidLabelName`, `PromWriter`, `init` |
| `prometheus-client` | crates.io:prometheus-client | - | Official OpenMetrics & Prometheus client library: Counter, Gauge, Histogram, NativeHistog… | `encode` |
| `properties-reader` | npm:properties-reader | `java-properties` | Zero-heap Java / Spring Boot / i18n .properties parser and formatter with =/:/space separ… | `PropEntry`, `isLineWs`, `EscDecodeResult`, `decodeEscapeInto`, `Properties` |
| `prosemirror-schema-list` | npm:prosemirror-schema-list | - | ProseMirror list node specs (ordered_list, bullet_list, list_item) and list manipulation… | `DOMOutputSpec`, `NodeSpec`, `orderedListToDOM`, `bulletListToDOM`, `listItemToDOM` |
| `protocol-buffers-schema` | npm:protocol-buffers-schema | - | Protocol buffers schema parser and stringifier | `tokenize`, `freeTokens`, `OptionEntry`, `MapType`, `Extensions` |
| `proxy-protocol-js` | npm:proxy-protocol-js, crates.io:ppp | `findhit-proxywrap`, `proxy-header` | Zero-heap HAProxy PROXY Protocol v1 (ASCII) and v2 (binary) parser and encoder for L4 cli… | `ProxyV1Header`, `ProxyV2Header`, `isV1Prefix`, `isV2Signature`, `parsePortStrict` |
| `pure-rand` | npm:pure-rand | - | Zero-allocation pure functional immutable PRNG (Xoroshiro128Plus, SplitMix64 seeding, jum… | `prRotl64`, `prSplitMix64Step`, `Xoroshiro128Plus`, `fromSeed`, `fromState` |
| `query-selector-shadow-dom` | npm:query-selector-shadow-dom | - | Query selectors and selector normalizer piercing Shadow DOM roots (npm/query-selector-sha… | `DomNodeType`, `ShadowElement`, `deinit`, `matches`, `matchesAttr` |
| `quickcheck` | crates.io:quickcheck | - | Automatic property-based testing with shrinking — pure CP port of crates.io/quickcheck | `Gen`, `init`, `fromSizeAndSeed`, `size`, `withSize` |
| `rand-isaac` | crates.io:rand_isaac | `rand_isaac` | ISAAC and ISAAC-64 random number generators — 1:1 pure-CP port of crates.io/rand_isaac | `IsaacCore`, `initWithRounds`, `fromSeed`, `fromSeedSlice`, `seedFromU64` |
| `rand-jitter` | crates.io:rand_jitter | `rand_jitter` | Non-physical true random number generator based on CPU execution and memory access timing… | `TimerError`, `timerErrorCode`, `timerErrorFromCode`, `timerErrorDescription`, `timerErrorEq` |
| `rand-os` | crates.io:rand_os | `rand_os` | Interface to the random number generator of the operating system (OsRng) | `OsRngErrorKind`, `OsRngError`, `unavailable`, `unexpected`, `isUnavailable` |
| `rand_chacha` | crates.io:rand_chacha, crates.io:ppv-lite86 | `chacha-simd`, `chacha20-rng` | Zero-allocation RFC 8439 ChaCha8 / ChaCha12 / ChaCha20 block function and CSPRNG | `RngCore`, `next_u32`, `next_u64`, `fill_bytes`, `SeedableRng` |
| `rand_distr` | crates.io:rand_distr | - | Zero-heap probability distribution samplers (Uniform, Normal Box-Muller, Exponential, Ber… | `rdstAbs`, `rdstSqrt`, `rdstLn`, `rdstCos`, `rdstOpen01` |
| `rand_hc` | crates.io:rand_hc | `rand-hc` | Zero-allocation HC-128 eSTREAM cryptographic stream cipher PRNG (Hongjun Wu specification… | `rhcRotr32`, `rhcRotl32`, `rhcF1`, `rhcF2`, `rhcG1` |
| `rand_pcg` | crates.io:rand_pcg | `oorandom`, `pcg32` | Zero-heap PCG32 (XSH-RR) pseudorandom number generator with independent streams and O(log… | `wrapAdd64`, `wrapMul64`, `U128Pair`, `mul64Full`, `wrapMul128` |
| `rand_xorshift` | crates.io:rand_xorshift, npm:xorshift | `xorshift`, `xorshift128` | Pure CP zero-allocation Marsaglia Xorshift PRNG family: XorShift128 (rand_xorshift parity… | `xsU64FromHalves`, `xsAddWrap64`, `xsMulWrap64`, `xsSplitMixNext`, `xsReadU32Le` |
| `rand_xoshiro` | crates.io:rand_xoshiro | `xoshiro256` | Zero-allocation Blackman & Vigna xoshiro256** PRNG with SplitMix64 seeding, unbiased next… | `Xoshiro256`, `makeU64`, `rotl7`, `rotl45`, `splitmix64Next` |
| `randexp` | npm:randexp | - | Create random strings that match a given regular expression | `CharRange`, `empty`, `init`, `add`, `remove` |
| `randombytes` | npm:randombytes | - | CSPRNG random byte generator with max-bytes validation and chunked generation | `randomBytesInto`, `randomBytes`, `freeBytes` |
| `rapidhash` | crates.io:rapidhash | - | Fast, high-quality non-cryptographic hash function (V1, V2, V3, Micro, Nano, RapidStreamH… | `RapidMumPair`, `rapidMum`, `rapidMix`, `rapidMumNp`, `rapidMixNp` |
| `rdrand` | crates.io:rdrand | - | RdRand and RdSeed hardware RNG wrappers with portable cap:crypto fillRandom fallback (RdR… | `EntropyStats`, `RdRand`, `new`, `newHardwareOnly`, `newPortable` |
| `read-cache` | npm:read-cache | - | Reads and caches the entire contents of a file until it is modified (mtime-based cache in… | `CacheItem`, `getIo`, `resolvePath`, `convert`, `ReadCache` |
| `renderkid` | npm:renderkid | - | Console HTML/CSS layout engine with ANSI color painting, block/inline box model, bullets… | `RenderKidConfig`, `RenderKid`, `init`, `deinit`, `style` |
| `rfc6979` | crates.io:rfc6979 | `hmac-drbg` | Pure CP zero-allocation RFC 6979 deterministic ECDSA nonce generator (HMAC-SHA256 DRBG, R… | `rfcCopy32`, `rfcCmpBe32`, `rfcIsNonZero32`, `rfcOrderValid32`, `rfcSubBe32` |
| `ripemd` | crates.io:ripemd | `ripemd160` | Zero-heap pure-CP RIPEMD-160 160-bit cryptographic hash function (crates.io ripemd equiva… | `rmdAdd`, `rmdAdd3`, `rmdAdd4`, `rmdRol`, `rmdNot` |
| `ripemd160` | npm:ripemd160 | - | Streaming RIPEMD-160 cryptographic hash API compatible with npm ripemd160 / hash-base | `InputEncoding`, `DigestEncoding`, `parseInputEncoding`, `parseDigestEncoding`, `RIPEMD160` |
| `rot13-cipher` | npm:rot13-cipher, crates.io:rot13 | `caesar-shift` | Zero-heap ROT13, ROT47, arbitrary Caesar shift, and Atbash alphabet substitution utilities | `shiftLetter`, `rot13`, `rot13InPlace`, `rot47`, `caesar` |
| `rpassword` | crates.io:rpassword | - | Cross-platform console password reading with raw TTY echo suppression, masking feedback… | `readPasswordLoop`, `readPasswordWithConfig`, `readPassword`, `promptPasswordWithConfig`, `promptPassword` |
| `rtoolbox` | crates.io:rtoolbox | - | Utility functions for CLI applications, TTY detection, line normalization, and zeroized s… | `Stream`, `streamFd`, `isMsysPtyName`, `is`, `isnt` |
| `rustc-hash` | crates.io:rustc-hash | `fxhash` | Zero-heap pure-CP fast non-cryptographic FxHasher (64-bit & 32-bit, crates.io rustc-hash… | `Hasher`, `finish`, `write`, `writeU8`, `writeU16` |
| `rustls-pemfile` | crates.io:rustls-pemfile | - | Zero-allocation streaming TLS PEM bundle reader for X.509 certificates, PKCS#8/PKCS#1/SEC… | `rpfStrEq`, `isPrivateKeyKind`, `classifyPemLabel`, `PemItem`, `makeEof` |
| `salsa20` | crates.io:salsa20 | - | Zero-heap Salsa20/20 stream cipher (256-bit key, 64-bit nonce) verified against official… | `s20Rotl`, `s20LoadLe32`, `s20StoreLe32`, `salsa20Block`, `salsa20Apply` |
| `sanitize-filename` | npm:sanitize-filename | - | Sanitize a string to be safe for use as a filename by removing directory paths and invali… | `Options`, `isIllegalChar`, `isOnlyDots`, `isWindowsReserved`, `replaceTrailingDotsAndSpaces` |
| `sanitize-html` | npm:sanitize-html | - | Clean up user-submitted HTML, preserving allowlisted elements, attributes, URL schemes, c… | `Frame`, `deinit`, `ParsedTag`, `isTagAllowed`, `findTransform` |
| `scheduled-thread-pool` | crates.io:scheduled-thread-pool | - | Scheduled thread pool supporting immediate, delayed, fixed-rate, dynamic-rate, fixed-dela… | `PoolError`, `OnPoolDropBehavior`, `CancelFlag`, `create`, `retain` |
| `schema-utils` | npm:schema-utils | - | Zero-heap configuration option schema validator in pure CP | `SchemaType`, `schemaTypeName`, `FieldConstraint`, `ValidationResult`, `SchemaProperty` |
| `scrypt` | crates.io:scrypt | - | Scrypt password-based key derivation function (RFC 7914): Salsa20/8, BlockMix, ROMix, PBK… | `scryptWithScratch`, `scryptWithAllocator`, `scrypt`, `HashStringResult`, `isOk` |
| `sea-query-binder` | crates.io:sea-query-binder | - | SQLx parameter binder for SeaQuery (PostgreSQL, MySQL, SQLite, Any) in pure CP (1:1 port… | `SqlValue`, `nullVal`, `fromBool`, `fromI8`, `fromI16` |
| `seahash` | crates.io:seahash | - | Zero-heap pure-CP 4-lane parallel SeaHash 64-bit fast non-cryptographic hash function (cr… | `seaU64`, `seaMul64`, `seahashDiffuse`, `SeaHasher`, `new` |
| `sec1` | crates.io:sec1 | - | Pure CP zero-allocation SEC1 v2.0 elliptic curve point encoding & RFC 5915 ECPrivateKey D… | `Sec1LenDecode`, `sec1ZeroPointBuf`, `sec1ZeroPrivBuf`, `sec1DerLenSize`, `sec1WriteDerLen` |
| `selderee` | npm:selderee | - | Selectors decision tree - choose matching selectors, fast | `AttrMatcher`, `AttrModifier`, `CombinatorKind`, `compareSpecificity`, `SelectorEntry` |
| `selfsigned` | npm:selfsigned | - | Generate self-signed X.509 certificates, ECDSA key pairs, SHA-1 fingerprints, and PKCS#7… | `CertificateField`, `AltName`, `ExtensionSpec`, `ClientCertOptions`, `CaOptions` |
| `server-timing` | npm:server-timing | `server-timing-header` | Zero-allocation W3C Server-Timing HTTP response header parser and formatter in pure CP | `TimingMetric`, `ParsedFloat`, `parseFloatSimple`, `parseSingleMetric`, `parseHeader` |
| `sha.js` | npm:sha.js | - | Streaming SHA-0, SHA-1, SHA-224, SHA-256, SHA-384, and SHA-512 hash algorithms | `ShaAlgorithm`, `init`, `fromName`, `algorithm`, `digestLength` |
| `sha1` | crates.io:sha1, crates.io:sha1_smol | - | Zero-allocation FIPS 180-4 SHA-1 cryptographic hash streaming implementation (Rust sha1 c… | `sha1Add32`, `sha1Add5`, `sha1Rotl1`, `sha1Rotl5`, `sha1Rotl30` |
| `sha1-checked` | crates.io:sha1-checked | - | SHA-1 hash function with collision detection and mitigation (Marc Stevens' SHA-1DC / UBC… | `Builder`, `default`, `detectCollision`, `safeHash`, `useUbc` |
| `sha2` | crates.io:sha2 | - | Zero-heap FIPS 180-4 SHA-256 & SHA-224 streaming hashers with hex output (crates.io sha2… | `sh2HexDigit`, `sh2EncodeHex`, `Sha256`, `new`, `update` |
| `sha256` | crates.io:sha256 | - | Ergonomic SHA-256 digest and try_digest utilities for strings, bytes, codepoints, streams… | `HexDigest`, `fromRaw`, `asSlice`, `eql`, `eqlSlice` |
| `shallow-clone` | npm:shallow-clone | - | Creates a shallow clone of any JSON or structured value | `DateValue`, `RegExpValue`, `TypedArraySlice`, `kindOf`, `shallowClone` |
| `shallowequal` | npm:shallowequal | - | Like lodash isEqualWith but for shallow equal | `strictEqual`, `shallowEqual` |
| `sharded-slab` | crates.io:sharded-slab | - | Zero-allocation O(1) generational slab allocator and ABA-safe handle pool (Rust slab + ge… | `SlabKey`, `equals`, `nextGeneration`, `SlabI64`, `init` |
| `shared-child` | crates.io:shared_child | `shared_child` | A library for awaiting and killing child processes from multiple threads (1:1 port of cra… | `ExitStatus`, `fromTerm`, `success`, `code`, `signal` |
| `shebang-command` | npm:shebang-command | `shebang-cmd` | Zero-allocation shebang executable command extractor reusing shebang-regex | `ShebangCmd`, `Parts`, `skipSpaces`, `scanTokenEnd`, `trimRight` |
| `shebang-regex` | npm:shebang-regex | `shebang` | Zero-allocation shebang (#!) line matcher and stripper | `ShebangMatch`, `hasShebang`, `matchShebang`, `stripShebang` |
| `shell-escape` | npm:shell-escape, crates.io:shell-escape | - | Zero-allocation POSIX sh and Windows CommandLineToArgvW argument escaper, command joiner… | `isSafePosixByte`, `isSafePosixWord`, `escapePosix`, `needsWindowsQuotes`, `escapeWindows` |
| `shell-quote` | npm:shell-quote | - | Zero-heap POSIX shell argument quoting and command-line tokenization in pure CP (modeled… | `isSafeBareChar`, `needsQuoting`, `quoteArg`, `quoteArgs`, `ParsedArgSpan` |
| `shellexpand` | crates.io:shellexpand | - | Zero-allocation shell-like tilde (~) and environment variable ($VAR, ${VAR}, ${VAR:-defau… | `EnvEntry`, `sexpIsVarStart`, `sexpIsVarChar`, `sexpStrEq`, `sexpLookup` |
| `shlex` | npm:shell-quote, crates.io:shlex | `shell-words`, `shlex-rs` | Zero-allocation POSIX shell quoting, command-line lexical splitting & injection guard (sh… | `shlexBuildCharLut`, `unquotedOk`, `shlexBuildUnquotedLut`, `unquotedOkFast`, `singleQuotedOk` |
| `short-uuid` | npm:short-uuid | `short-uuid-rs`, `uuid-translator` | Zero-allocation 128-bit UUID to 22-char Flickr Base58 / Base62 / Cookie Base90 lossless s… | `parseHexNibble`, `hexNibbleLower`, `uuidToBytes`, `bytesToUuid`, `validateAlphabet` |
| `sieve-cache` | crates.io:sieve-cache | `quick_cache` | Zero-allocation NSDI'24 SIEVE cache eviction engine with static doubly-linked pool and op… | `SieveNode`, `emptyNode`, `mulWrap64`, `hashSlot`, `SieveCache` |
| `signatory` | crates.io:signatory | - | Multi-provider cryptographic signing library with Ed25519 and ECDSA (NIST P-256, P-384, s… | - |
| `simd-adler32` | crates.io:simd-adler32, crates.io:crc-catalog | `adler32`, `crc` | Zero-allocation IEEE CRC-32, Castagnoli CRC-32C, Adler-32, and O(log N) CRC-32 combine en… | `buildCrcTable`, `Crc32Hasher`, `init`, `update`, `finalize` |
| `simd-helpers` | crates.io:simd_helpers | `simd_helpers` | Helpers for compact SIMD dispatch: cold_for_target_arch and cold_for_target_feature cfg_a… | `coldForTargetArch`, `coldForTargetFeature`, `coldFor`, `parseStringList`, `isColdOnHostArch` |
| `siphash` | npm:siphash | `siphash24` | Zero-allocation SipHash-2-4 and SipHash-1-3 keyed 64-bit HashDoS-resistant PRF | `shU64`, `shAdd64`, `shRotl64`, `shReadLe64`, `SipState` |
| `siphasher` | crates.io:siphasher | - | Zero-allocation SipHash-2-4 and SipHash-1-3 keyed streaming PRF/hashers (HashDoS-resistan… | `SipKey`, `new`, `fromBytes`, `toBytes`, `SipState` |
| `sketches-ddsketch` | crates.io:sketches-ddsketch | - | Zero-heap DDSketch relative-accuracy quantile sketch for low-memory latency statistics | `ddskZeroBuckets`, `ddskClampAlpha`, `ddskAddKeyCount`, `DDSketch`, `new` |
| `snow` | crates.io:snow | - | the Noise Protocol Framework (HandshakeState, TransportState, StatelessTransportState, Bu… | `PatternProblem`, `InitStage`, `Prerequisite`, `StateProblem`, `SnowErrorKind` |
| `snowflake` | crates.io:snowflake | - | Zero-heap 64-bit Snowflake distributed ID generator, decoder, and comparator (Twitter/Dis… | `SnowflakeParts`, `encodeSnowflake`, `compose`, `decodeSnowflake`, `decompose` |
| `soup3` | crates.io:soup3 | - | HTTP client/server library (libsoup 3.x): HTTP/1.1 messages, headers, multipart, cookies… | `checkVersion`, `CacheType`, `CookieJarAcceptPolicy`, `DateFormat`, `Encoding` |
| `spdx` | crates.io:spdx | - | Zero-allocation SPDX 2.3 license expression parser, validator, and compatibility evaluator | `LicenseCategory`, `LicenseInfo`, `SpdxResult`, `getLicense`, `isIdChar` |
| `spdx-correct` | npm:spdx-correct | - | Correct invalid SPDX license expressions (spdx-correct 1:1 port in pure CP) | `CorrectOptions`, `ReplacementPair`, `valid`, `trimSlice`, `eqlIgnoreCase` |
| `spdx-expression-parse` | npm:spdx-expression-parse, npm:spdx-license-ids | `spdx-exceptions` | Zero-allocation SPDX license expression recursive-descent AST parser and evaluator | `SpdxAstNode`, `SpdxAst`, `SpdxpState`, `spdxpEmptyNode`, `spdxpEmptyAst` |
| `spirv` | crates.io:spirv | - | SPIR-V 1.6.4 binary header constants, operand bitflags, enumerations, extended instructio… | `encodeVersion`, `decodeMajorVersion`, `decodeMinorVersion`, `encodeInstructionWord`, `decodeWordCount` |
| `statuses` | npm:statuses | `http-status`, `http-status-codes`, `http-status-rs` | Zero-heap RFC 9110 / IANA HTTP status code lookup, reason phrases, reverse lookup, and ca… | `message`, `codeFromMessage`, `isValid`, `isInformational`, `isSuccess` |
| `stdin-discarder` | npm:stdin-discarder | - | Reference-counted stdin input discarder that preserves Ctrl+C (ETX) SIGINT handling (migr… | `StdinState`, `init`, `setRawMode`, `pause`, `resumeStream` |
| `string_decoder` | npm:string_decoder | `string-decoder` | Zero-allocation streaming multi-byte UTF-8/UTF-16/Latin1/Base64 string decoder preserving… | `DecoderEncoding`, `sdecUtf8ExpectedLen`, `sdecPushReplacement`, `sdecPushCodePointUtf8`, `StringDecoder` |
| `structured-headers` | npm:structured-headers | - | RFC 8941 / RFC 9651 HTTP Structured Field Values parser and serializer | `deinit`, `clone`, `Param`, `Parameters`, `init` |
| `subtle` | crates.io:subtle, npm:tsscmp | `constant-time`, `ct-equal`, `timing-safe-equal` | Zero-allocation branchless constant-time cryptographic primitives (Choice, ctEq, ctLt, ct… | `Choice`, `fromU8`, `toBool`, `not`, `and` |
| `tdigest` | crates.io:tdigest | `t-digest` | Zero-allocation Merging T-Digest streaming quantile (P50/P95/P99/P99.9) and CDF estimator… | `Centroid`, `emptyCentroid`, `TDigest`, `init`, `count` |
| `text-hex` | npm:text-hex | - | Generate a hex color from the given text — 1:1 port of npm/text-hex | `toInt32`, `hashText`, `colorValue`, `hexBuf`, `hex` |
| `tiny-keccak` | crates.io:tiny-keccak | `sha3` | Zero-allocation Keccak-f[1600] sponge with SHA3-256 (FIPS 202) and Keccak-256 (Ethereum)… | `kckU64`, `kckRotl64`, `kckReadLe64`, `kckWriteLe64`, `kckHexDigit` |
| `toidentifier` | npm:toidentifier | - | Convert a string of words to a PascalCase/camelCase identifier (clean-room CP implementat… | `toIdentifierLen`, `toIdentifier`, `toIdentifierChecked`, `toSafeIdentifier`, `toCamelIdentifier` |
| `totp-rs` | crates.io:totp-rs, npm:otpauth | `otplib`, `speakeasy` | Zero-allocation Google Authenticator otpauth:// TOTP/HOTP Key URI parser, Base32 secret v… | `OtpAuthUri`, `otpIsUnreserved`, `otpParseStrictU64`, `otpWriteRaw`, `otpWritePctEncoded` |
| `ts-interface-checker` | npm:ts-interface-checker | - | Runtime library to validate data against TypeScript interfaces, unions, intersections, tu… | `isOk`, `deinit`, `Checker`, `init`, `setReportedPath` |
| `tweetnacl` | npm:tweetnacl | - | Port of TweetNaCl cryptographic library (XSalsa20-Poly1305 secretbox, Curve25519 box & sc… | `BoxKeyPair`, `SignKeyPair`, `checkKeyAndNonce`, `checkBoxKeys`, `cleanup` |
| `twox-hash` | crates.io:twox-hash | - | Zero-heap pure-CP XXHash32 and XXHash64 fast non-cryptographic streaming hashers (crates.… | `xxhU64`, `xxhAdd32`, `xxhSub32`, `xxhMul32`, `xxhRol32` |
| `type-check` | npm:type-check | - | Zero-allocation runtime type expression parser and validator supporting primitives, union… | `DynValueKind`, `DynValue`, `of`, `arrayOf`, `tckMatchAtom` |
| `uid` | npm:uid | - | A tiny and fast utility to randomize unique IDs of fixed length (default, secure, and sin… | `byteToHex`, `UidGenerator`, `initWithSeed`, `init`, `refill` |
| `ulid` | crates.io:ulid, npm:ulid | `ulid-npm`, `ulid-rs`, `ulidx` | Zero-allocation ULID (48-bit Unix ms timestamp + 80-bit entropy, Crockford Base32) encode… | `Ulid`, `ulEncodeChar`, `ulDecodeChar`, `fromParts`, `timestampMs` |
| `uncrypto` | npm:uncrypto | - | Universal WebCrypto-compatible API (getRandomValues, randomUUID, subtle digest/HMAC) reus… | `DigestAlgorithm`, `parseAlgorithm`, `getRandomValues`, `randomUUID`, `subtleDigest` |
| `unicode-properties` | crates.io:unicode-properties | `unicode-xid` | Zero-allocation Unicode character properties, UAX #31 identifier validation (XID_Start/XI… | `decodeUtf8Strict`, `isXidStart`, `isXidContinue`, `isUnicodeWhitespace`, `isEmojiPresentation` |
| `unicode-segmentation` | crates.io:unicode-segmentation | `grapheme-splitter`, `graphemer` | Zero-allocation UAX #29 Unicode extended grapheme cluster and word boundary segmentation… | `UnicodeSegmentation`, `graphemes`, `grapheme_indices`, `unicode_words`, `unicode_word_indices` |
| `unicode-xid` | crates.io:unicode-xid | - | Zero-allocation UAX #31 Unicode Identifier (XID_Start / XID_Continue) classification and… | `UxidRune`, `uxidDecodeUtf8Strict`, `uxidIsExtraStart`, `uxidBsearchStart`, `uxidBsearchCont` |
| `unique-slug` | npm:unique-slug | - | Generate a unique character string suitible for use in files and URLs (MurmurHash3 / rand… | `MurmurHash3`, `init`, `hash`, `result`, `formatHex8` |
| `unique-string` | npm:unique-string | - | Generate a unique random string (npm unique-string 1:1 port in pure CP) | `encodeHexInto`, `uniqueStringBuf`, `uniqueStringInto`, `uniqueString`, `uniqueStringWithLength` |
| `universal-hash` | crates.io:universal-hash | `ghash`, `polyval` | Zero-allocation NIST SP 800-38D GF(2^128) universal hash (GHASH for AES-GCM) in pure CP | `bitToMask64`, `readBeU64`, `writeBeU64`, `Block128`, `zero` |
| `untrusted` | crates.io:untrusted, crates.io:byteorder | `endian-codec`, `safe-reader` | Zero-heap big-endian/little-endian binary codecs & bounds-checked untrusted ByteReader/By… | `readU16Be`, `readU16Le`, `readU32Be`, `readU32Le`, `readU64Be` |
| `uuid-simd` | crates.io:uuid-simd | - | SIMD-accelerated UUID parsing and formatting (simple, hyphenated, braced GUID, URN) — 1:1… | `stripUrnPrefixOk`, `parse`, `parseSimple`, `parse_simple`, `parseHyphenated` |
| `uuidv7` | npm:uuidv7, crates.io:uuid7 | `uuid-v4`, `uuid-v7` | Zero-allocation RFC 9562 UUIDv7 constructor, 36-byte formatter, parser, timestamp extract… | `fromParts`, `timestampMs`, `version`, `isRfcVariant`, `formatHyphenated` |
| `v8-compile-cache-lib` | npm:v8-compile-cache-lib | - | FileSystemBlobStore and NativeCompileCache for V8 bytecode caching (npm/v8-compile-cache… | `BlobRange`, `DumpResult`, `FileSystemBlobStore`, `init`, `deinit` |
| `void-elements` | npm:void-elements | - | Array and lookup table of void elements defined by the HTML specification | `VoidElements`, `init`, `has`, `count`, `isVoidElement` |
| `wasm-encoder` | crates.io:wasm-encoder | - | Zero-allocation WebAssembly 1.0 binary module encoder with LEB128 and standard section bu… | `ValType`, `ExportKind`, `wencValTypeByte`, `wencExportKindByte`, `wencLow7Signed` |
| `wcag-contrast` | npm:wcag-contrast | `color-contrast-checker`, `contrast`, `get-contrast` | Zero-allocation W3C WCAG 2.1/2.2 color contrast ratio calculator, AA/AAA compliance grade… | `Rgb`, `WcagLevel`, `hexNibble`, `nibbleToHexLower`, `parseHex` |
| `widest-line` | npm:widest-line | - | Zero-allocation widest visual terminal line width calculator (npm widest-line parity) com… | `wlTrimCr`, `wlLineWidthWithTab`, `countLines`, `widestLine`, `widestLineWithOptions` |
| `wyhash` | crates.io:wyhash | `wyrand` | Zero-allocation Wang Yi wyhash v4 64-bit hash and WyRng PRNG with overflow-free 128-bit m… | `Mul128`, `makeU64`, `mul128`, `wymum`, `read4` |
| `x509-cert` | crates.io:x509-cert | `x509-parser` | Pure CP zero-allocation RFC 5280 X.509 v1/v2/v3 certificate DER & PEM codec (reuses der… | `x509Zero20`, `x509Zero64`, `x509Zero8`, `x509Zero128`, `x509BytesEq` |
| `xmlbuilder2` | npm:xmlbuilder2 | - | An XML builder, parser, and multi-format converter (XML/JSON/YAML/Object/Streaming CB) in… | `ConvertKeys`, `DefaultNamespace`, `NamespaceAlias`, `BuilderOptions`, `WriterOptions` |
| `zeroize` | crates.io:zeroize | - | Zero-heap secure secret memory wiping and ZeroizingBuf32/ZeroizingBuf64 key containers (c… | `zeroizeBytes`, `zeroizeU32`, `zeroizeU64`, `isAllZeroBytes`, `ZeroizingKey32` |
| `zod-to-json-schema` | npm:zod-to-json-schema | - | Zero-heap JSON Schema (Draft-07 / 2020-12) builder and serializer for structured AI tool… | `SchemaType`, `SchemaProp`, `schemaTypeName`, `prop`, `stringProp` |

## 4. Web, HTTP, URL & Network

> Web / HTTP / URL / DNS / 网络协议与云服务（共 649 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@atproto/syntax` | npm:@atproto/syntax, crates.io:atrium-api | `at-uri` | Zero-allocation AT Protocol / Bluesky at:// URI, NSID, and Record Key (rkey) validator, p… | `AtUri`, `invalidAtUri`, `isLowerAlpha`, `isAlpha`, `isDigit` |
| `@aws-sdk/util-arn-parser` | npm:@aws-sdk/util-arn-parser, crates.io:aws-arn | `arn-parser` | Zero-heap AWS ARN (Amazon Resource Name) parser, formatter, partition validator, resource… | `Arn`, `bytesEq`, `isValidPartition`, `parseArn`, `appendSlice` |
| `@cap/bimcraft` | cp-native | - | Strict-RAII CP isolated OS worker bindings for pure-Rust BIMCraft headless BIM engine (in… | `WorkerResult`, `runWorkerWithTimeout`, `DEFAULT_BIMCRAFT_TIMEOUT_SEC`, `resolveTimeout`, `BimcraftClient` |
| `@cap/curl` | c:curl | `curl` | libcurl (v8.23.0) multiprotocol network transfer library (HTTP/FTP/Proxy/Multipart) for C… | `cp_curl_version`, `cp_curl_global_init`, `cp_curl_global_cleanup`, `cp_curl_http_get`, `cp_curl_free` |
| `@cap/host-io` | cp-native | - | Pure-CP Strict-RAII dual-mode Host I/O abstraction (Standalone vs Capdux Container v1.1)… | `std`, `HostIoMode`, `asStr`, `DuxCapability`, `name` |
| `@cap/http-wire` | cp-native | - | Zero-dependency RFC 9112 HTTP/1.1 wire parser/serializer and POSIX loopback TCP listener… | `std`, `MAX_HTTP_WIRE_BYTES`, `ParsedHttp1Request`, `Http1Response`, `deinit` |
| `@cap/libsrtp` | c:libsrtp | `libsrtp` | Cisco libsrtp2 2.6.0 SRTP/SRTCP encrypted media transport native C binding | `cp_srtp_init`, `cp_srtp_shutdown`, `cp_srtp_version`, `cp_srtp_create_aes128_sha1`, `cp_srtp_protect` |
| `@cap/oxc-resolver` | crates.io:oxc_resolver | `enhanced-resolve`, `oxc-resolver` | oxc_resolver native Rust C-ABI bindings (ESM/CJS/TypeScript/package.json exports module r… | `version`, `resolve` |
| `@cap/picohttp` | c:picohttpparser | `picohttp`, `picohttpparser` | - | `phr_header`, `phr_chunked_decoder`, `phr_parse_request`, `phr_parse_response`, `phr_decode_chunked` |
| `@cap/proxyline` | npm:@openclaw/proxyline | `proxyline` | Pure-CP zero-trust LLM egress allowlist, edge secret placeholder injection, RFC 9110 HTTP… | `asciiLower`, `asciiEqlIgnoreCase`, `isAlphaNum`, `isValidHostnameSyntax`, `isNumericOrIpLiteral` |
| `@cap/pty-ws` | cp-native | - | Pure-CP Strict-RAII RFC 6455 WebSocket PTY protocol, stream multiplexer with cursor/repla… | - |
| `@cap/rvt` | cp-native | - | Strict-RAII CP isolated OS worker bindings for pure-Rust rvt-rs headless Revit (.rvt/.rfa… | `WorkerResult`, `runWorkerWithTimeout`, `DEFAULT_RVT_TIMEOUT_SEC`, `resolveTimeout`, `joinToolPath` |
| `@cap/session-tree` | cp-native | - | Pure-CP OpenCode-style branching session DAG, token-budgeted context compaction engine, a… | `std`, `SESSION_TREE_SCHEMA_VERSION`, `DEFAULT_MAX_SNAPSHOT_BYTES`, `MAX_JSON_DEPTH`, `TOKEN_BASE_OVERHEAD` |
| `@cap/usrsctp` | c:usrsctp | `usrsctp` | Portable userland SCTP stack (usrsctp 0.9.5.0) for WebRTC DataChannel in CP | `cp_usrsctp_init`, `cp_usrsctp_finish`, `cp_usrsctp_socket_create`, `cp_usrsctp_socket_close`, `cp_usrsctp_socket_create_and_close` |
| `@web/a2a` | cp-native | - | Official Google Agent-to-Agent (A2A) protocol Agent Card & JSON-RPC 2.0 task plugin for c… | `A2aConfig`, `A2aTaskState`, `A2aTaskEntry`, `a2aBytesEql`, `a2aWriteByte` |
| `@web/audit` | cp-native | - | Official enterprise compliance write-operation audit log plugin with 32-slot ring buffer… | `AuditConfig`, `AuditRecord`, `AudRingSlot`, `audAsciiLower`, `audAsciiEqlIgnoreCase` |
| `@web/basic-auth` | cp-native | - | Official HTTP Basic Auth (RFC 7617) and X-API-Key constant-time authentication plugin for… | `BasicAuthConfig`, `baConstTimeEql`, `baDecodeVal`, `basicAuthDecodeBase64`, `baStartsWithIgnoreCase` |
| `@web/circuit-breaker` | cp-native | - | Official Envoy / Tower three-state circuit breaker (Closed / Open / HalfOpen) plugin for… | `CircuitState`, `CircuitBreakerConfig`, `cbNowSec`, `cbState`, `cbFailureCount` |
| `@web/compress` | npm:compression | - | Official HTTP response compression plugin for cap:web with pure-CP zero-heap RFC 1952 Gzi… | `CompressConfig`, `EncodingKind`, `cmpAsciiLower`, `cmpEqlIgnoreCase`, `cmpTrimSpaces` |
| `@web/cors` | cp-native | - | Official CORS middleware plugin for cap:web (preflight OPTIONS, origin allowlist, credent… | `CorsConfig`, `corsHasCtlOrCrlf`, `corsBytesEql`, `isOriginAllowed`, `applyCorsHeaders` |
| `@web/cron` | cp-native | - | Official zero-heap 5-field Cron scheduler plugin for cap:web (bitmap matcher, pause/resum… | `CronTime`, `CronExpr`, `CronConfig`, `CronJob`, `nameSlice` |
| `@web/db` | npm:pg | `better-sqlite3`, `mysql2` | Official unified database context and request-scoped automatic transaction plugin for cap… | `DbDialect`, `DbPluginConfig`, `DbTxStats`, `dbDefaultTxAction`, `dbRunTxAction` |
| `@web/env` | cp-native | - | Official startup environment schema validation & App state injection plugin for cap:web… | `EnvKind`, `EnvVarSpec`, `EnvKV`, `EnvValidationResult`, `envStrEql` |
| `@web/flags` | cp-native | - | Official deterministic FNV-1a Feature Flags & percentage rollout plugin for cap:web | `FlagsConfig`, `FeatureFlag`, `flgStrEql`, `flgInList`, `flagBucket` |
| `@web/graphql` | cp-native | - | Official GraphQL endpoint, depth-limit guard & GraphiQL Playground plugin for cap:web | `GraphQLConfig`, `GqlResolverEntry`, `gqlBytesEql`, `gqlWriteByte`, `gqlWriteRaw` |
| `@web/html` | cp-native | - | Official HTML SSR, zero-heap XSS escaping, and HTMX helpers plugin for cap:web | `HtmlConfig`, `htmAsciiLower`, `htmAsciiEqlIgnoreCase`, `htmWriteByte`, `htmWriteRaw` |
| `@web/i18n` | cp-native | - | Official Accept-Language / query / cookie locale negotiation & zero-heap translation plug… | `I18nConfig`, `I18nEntry`, `i18nAsciiLower`, `i18nEqlIgnoreCase`, `i18nStrEql` |
| `@web/logger` | cp-native | - | Official production observability plugin for cap:web (X-Request-Id, W3C traceparent, JSON… | `LoggerConfig`, `MetricsSnapshot`, `logWriteByte`, `logWriteRaw`, `logHexDigitLower` |
| `@web/multipart` | npm:form-data, npm:formdata-polyfill | `busboy`, `multer` | Official multipart/form-data parser and payload guard plugin for cap:web | `MultipartConfig`, `MultipartPart`, `MultipartForm`, `mpAsciiLower`, `mpStartsWithIgnoreCase` |
| `@web/oauth2` | cp-native | - | Official OAuth 2.0 + RFC 7636 PKCE authorization plugin for cap:web | `OAuth2Config`, `OaStateSlot`, `oaBytesEql`, `oaWriteByte`, `oaWriteRaw` |
| `@web/pressure` | cp-native | - | Official overload protection, body limit (413), load shedding (503), and K8s /healthz /re… | `PressureConfig`, `pressureSetReady`, `pressureSetInflightForTest`, `pressureShedCount`, `pressureResetStats` |
| `@web/proxy` | cp-native | - | Official zero-heap HTTP reverse proxy plugin for cap:web (prefix stripping, traversal gua… | `ProxyConfig`, `ProxyRequestPlan`, `targetPathSlice`, `hostHeaderSlice`, `pxAsciiLower` |
| `@web/ratelimit` | cp-native | - | Official zero-heap fixed-slot sliding-window rate limiter plugin for cap:web | `RateLimitConfig`, `RateLimitDecision`, `RateLimitSlot`, `matchesKey`, `setKey` |
| `@web/rbac` | cp-native | - | Official declarative Role-Based Access Control (RBAC) with wildcard permissions & route g… | `RbacConfig`, `RbacGrant`, `RbacPathRule`, `rbacStrEql`, `rbacStartsWith` |
| `@web/redis` | npm:ioredis | `redis` | Official thin Redis lifecycle, distributed namespace key builder, and zero-heap RESP2/3 c… | `RedisPluginConfig`, `rdsDefaultPing`, `rdsIsSafeKeySegment`, `rdsWriteByte`, `rdsWriteRaw` |
| `@web/s3` | cp-native | - | Official S3 object key sanitizer and pure-CP AWS SigV4 presigned URL endpoint plugin for… | `S3PluginConfig`, `s3wRotr32`, `s3wSha256Compress`, `S3wSha256Hasher`, `init` |
| `@web/security` | cp-native | - | Official Helmet security headers (HSTS/CSP/X-Frame-Options/Referrer-Policy) and Double-Su… | `SecurityConfig`, `constantTimeEql`, `isSafeHttpMethod`, `securityOnRequest`, `createSecurityPlugin` |
| `@web/sensible` | cp-native | - | Official RFC 9457 Problem Details & standard HTTP error helpers plugin for cap:web (inspi… | `SensibleConfig`, `sensWriteRaw`, `sensWriteEscaped`, `sensWriteU16`, `problemResponse` |
| `@web/session` | cp-native | - | Official zero-heap tamper-proof cookie session plugin for cap:web (pure-CP keyed MAC + fi… | `SessionConfig`, `SessionSlot`, `idSlice`, `valSlice`, `matchesId` |
| `@web/sse` | cp-native | - | Official Server-Sent Events (SSE) plugin with Last-Event-ID replay buffer & AI streaming… | `SseConfig`, `SseMessage`, `sseWriteRaw`, `sseWriteU64`, `sseParseU64` |
| `@web/static` | cp-native | - | Official zero-GC static file serving plugin for cap:web (path traversal guard, extension… | `StaticConfig`, `stAsciiLower`, `stAsciiEqlIgnoreCase`, `stTrimAsciiSpaces`, `stHexVal` |
| `@web/swagger` | cp-native | - | Official OpenAPI 3.1.0 & interactive Scalar/Swagger UI documentation plugin for cap:web | `SwaggerConfig`, `swAsciiLower`, `swAsciiEqlIgnoreCase`, `swWriteByte`, `swWriteRaw` |
| `@web/trpc` | cp-native | - | Official type-safe tRPC-style query & mutation RPC router plugin for cap:web | `TrpcConfig`, `TrpcProcKind`, `TrpcProcEntry`, `trpcBytesEql`, `trpcWriteRaw` |
| `@web/webhook` | cp-native | - | Official Stripe / GitHub / Standard Webhooks HMAC-SHA256 verification and replay protecti… | `WebhookConfig`, `WhEventSlot`, `whRotr32`, `whSha256Compress`, `WhSha256Hasher` |
| `ab-glyph` | crates.io:ab_glyph | `ab_glyph` | API for loading, scaling, positioning and rasterizing OpenType font glyphs (1:1 port of c… | `InvalidFont`, `truncF32`, `fractF32`, `roundF32`, `PxScale` |
| `accept-language-parser` | npm:accept-language-parser, crates.io:accept-language | `accept-language` | Zero-heap RFC 9110 / BCP-47 Accept-Language quality weight parser and language negotiatio… | `LangRange`, `isWs`, `isValidTag`, `parseQuality`, `parseAcceptLanguage` |
| `accepts` | npm:accepts | `negotiator` | Zero-allocation RFC 9110 HTTP content negotiation engine for Accept, Accept-Encoding, and… | `AcceptHeaders`, `Accepts`, `typeIndex`, `types`, `encodingIndex` |
| `actix-router` | crates.io:actix-router | - | Dynamic URL resource path matching and router with {param}, {param:regex}, {tail}* wildca… | `AsciiBitmap`, `default`, `setBit`, `bitAt`, `hexPairToChar` |
| `address` | npm:address | - | Get current machine IPv4, IPv6, MAC address, and /etc/resolv.conf DNS servers in pure CP… | `AddressFamily`, `NetworkInterfaceInfo`, `deinit`, `AddressInfo`, `getDefaultInterfaceName` |
| `addressparser` | npm:addressparser | `email-addresses`, `rfc5322-address` | Zero-allocation RFC 5322 email address and recipient list parser and formatter | `MailAddress`, `AddressList`, `get`, `invalidMail`, `stripEdgeComments` |
| `ai` | npm:ai | - | The AI Toolkit for TypeScript (1:1 pure CP port of npm/ai@7.1.1) | `AIErrorKind`, `RetryErrorReason`, `ModelTypeKind`, `ErrorHeader`, `ErrorResponseSummary` |
| `aliasable` | crates.io:aliasable | - | Basic aliasable (non-Unique) pointer, Box, Vec, and String types — 1:1 port of crates.io… | `Pin`, `AliasableMut`, `UniqueBox`, `AliasableBox`, `UniqueVec` |
| `alloca` | crates.io:alloca | - | Scoped stack buffer allocation (withAlloca / withAllocaZeroed / alloca) in pure CP (1:1 p… | `withAlloca`, `withAllocaZeroed`, `alloca`, `allocaZeroed` |
| `alloy-rlp` | crates.io:alloy-rlp | - | Fast Ethereum RLP encoder/decoder (Header, PayloadView, Rlp, encode/decode primitives, by… | `RlpErrorKind`, `RlpError`, `overflow`, `leadingZero`, `inputTooShort` |
| `amazon-s3-uri` | npm:amazon-s3-uri, crates.io:aws-sdk-s3 | `s3-uri` | Zero-heap AWS S3 / R2 / MinIO URI parser (s3://, virtual-hosted-style, path-style) and bu… | `S3Uri`, `indexOfByte`, `isValidBucketName`, `stripQueryAndFrag`, `parseS3Uri` |
| `ambient-authority` | crates.io:ambient-authority | - | Capability-oriented AmbientAuthority token and ambient_authority() constructor (1:1 port… | `AmbientAuthority`, `create`, `clone`, `eql`, `ambient_authority` |
| `amqplib` | npm:amqplib, crates.io:lapin | `amq-protocol-uri`, `amqp-uri` | Zero-allocation AMQP 0-9-1 / RabbitMQ URI parser (amqp/amqps, IPv6, %2F vhost, heartbeat)… | `AmqpConfig`, `invalidAmqp`, `amqpIsSpace`, `parseU16Strict`, `parseAmqpUrl` |
| `annotate-snippets` | crates.io:annotate-snippets | - | Format diagnostic reports, including highlighting snippets of text — 1:1 port of crates.i… | `normalizeUntrustedStr` |
| `anstyle-parse` | crates.io:anstyle-parse, crates.io:anstream | `strip-ansi-escapes`, `vte-ansi` | - | `ansiBuildClassLut`, `ansiFindEsc`, `ansiFindOscDelim`, `AnsiToken`, `SgrParams` |
| `append-field` | npm:append-field | - | A W3C HTML JSON forms spec compliant field appender for form-urlencoded and multipart/for… | `StepType`, `PathStep`, `ValueKind`, `initObject`, `initArray` |
| `approx` | crates.io:approx | - | Zero-heap IEEE-754 floating-point approximate equality: abs_diff_eq, relative_eq, and ulp… | `apxAbsF64`, `apxAbsF32`, `apxIsNanF64`, `apxIsNanF32`, `apxIsInfF64` |
| `arboard` | crates.io:arboard | - | Cross-platform OS clipboard library for text, HTML, RGBA images, and file lists across Li… | `describeArboardError`, `ImageData`, `fromRgba`, `solid`, `pixelCount` |
| `ark-poly` | crates.io:ark-poly | - | Pure CP polynomial arithmetic & FFT library (ark-poly@0.6.0): Radix-2, Mixed-Radix & Gene… | `nextPowerOfTwo`, `log2Exact`, `bitreverse`, `derange`, `computePowersSerial` |
| `arr-union` | npm:arr-union | - | Combines a list of arrays, returning a single array with unique values, using strict equa… | `contains`, `containsString`, `arrUnionInto`, `arrUnion`, `arrUnionStrings` |
| `array-back` | npm:array-back | - | Normalize scalar, optional, or slice input into an owned array in pure CP (port of 75lb/a… | `ArrayInput`, `empty`, `fromScalar`, `fromOptional`, `fromSlice` |
| `as-raw-xcb-connection` | crates.io:as-raw-xcb-connection | - | Opaque xcb_connection_t pointer wrapper and ValidConnection interoperability in pure CP… | `ValidConnection`, `init`, `fromNullable`, `asRawXcbConnection`, `asOpaquePtr` |
| `as-slice` | crates.io:as-slice | - | Generic AsSlice and AsMutSlice slice view adapters for arrays, slices, and pointers in CP… | `Element`, `isSliceable`, `isMutSliceable`, `asSlice`, `asMutSlice` |
| `ascii-utils` | crates.io:ascii_utils | `ascii_utils` | ASCII character classification, control-character table, and printable validation utiliti… | `Check`, `isLetter`, `isLower`, `isUpper`, `isDigit` |
| `askama` | crates.io:askama | - | Type-safe Jinja2-compatible template runtime, HTML/JSON/URL escapers, filters, and templa… | `AskamaErrorKind`, `AskamaError`, `fmt`, `custom`, `keyMissing` |
| `askama_escape` | crates.io:askama_escape | `askama-escape` | HTML and text escaping extracted from Askama — 1:1 pure CP port of crates.io/askama_escape | `AsciiChar`, `new`, `tryNew`, `asByte`, `eql` |
| `assert` | npm:assert | - | The Node.js assert module and AssertionError with deep/strict equality, diff formatting… | `makeFailure`, `ok`, `equal`, `notEqual`, `strictEqual` |
| `assert-cmd` | crates.io:assert_cmd | `assert_cmd` | Test CLI Applications — pure CP port of crates.io/assert_cmd | `BinFixtureConfig`, `default`, `run`, `commandWithArgs`, `runAndAssert` |
| `assert-plus` | npm:assert-plus | - | Extra assertions on top of node's assert module | `AssertionFailure`, `typeName`, `className`, `isNullOrUndefined`, `eql` |
| `async-graphql` | crates.io:async-graphql | - | Full-featured GraphQL server library in pure CP: Lexer/Parser, Dynamic Schema & Query Exe… | `Pos`, `init`, `eql`, `PathSegmentKind`, `PathSegment` |
| `async-graphql-parser` | crates.io:async-graphql-parser | - | GraphQL query (executable document) and schema (service document) lexer, AST, and parser… | `Pos`, `init`, `zero`, `eql`, `order` |
| `async-graphql-value` | crates.io:async-graphql-value | - | GraphQL Value, ConstValue, Name, Number, Variables, Extensions, JSON codec, and typed ser… | `Name`, `init`, `borrowed`, `deinit`, `clone` |
| `attohttpc` | crates.io:attohttpc | - | Small, lightweight synchronous HTTP/1.1 client with multipart, chunked transfer, proxy, r… | `get`, `post`, `put`, `delete`, `patch` |
| `attr-accept` | npm:attr-accept | - | JavaScript implementation of HTML5 input accept attribute | `FileWithType`, `baseMime`, `matchType`, `accept`, `acceptList` |
| `auto-bind` | npm:auto-bind | - | Automatically bind methods to their class instance with include/exclude filtering | `Pattern`, `exact`, `prefix`, `suffix`, `contains` |
| `av-scenechange` | crates.io:av-scenechange | - | Fast and accurate video scene change detector based on rav1e (1:1 port of crates.io/av-sc… | `hasSse2`, `hasSsse3`, `hasSse4`, `hasAvx2`, `hasAvx512icl` |
| `av1-grain` | crates.io:av1-grain | - | Helpers for generating, parsing, estimating, and diff-solving AV1 film grain data — 1:1 p… | `ScalingPoint`, `new`, `eql`, `ScalingPointsY`, `empty` |
| `aws-sign2` | npm:aws-sign2 | - | AWS S3 v2 request signing (HMAC-SHA1, canonicalizeHeaders, canonicalizeResource, stringTo… | `Header`, `SignOptions`, `QuerySignOptions`, `hmacSha1`, `stringToSign` |
| `aws4` | npm:aws4 | - | AWS Signature Version 4 HTTP request signer with canonical request, string-to-sign, HMAC… | `Credentials`, `fromEnv`, `Header`, `QueryPair`, `HostMatch` |
| `aws4fetch` | npm:aws4fetch | - | AWS Signature Version 4 (SigV4) request signer and presigned URL generator | `Header`, `QueryParam`, `ServiceRegion`, `SignOptions`, `SignedRequest` |
| `az` | crates.io:az | - | Explicit numeric casts (cast, checked, saturating, wrapping, overflowing, round/ceil/floo… | `cast`, `checkedCast`, `strictCast`, `unwrappedCast`, `saturatingCast` |
| `bare-url` | npm:bare-url | - | WHATWG URL and URLSearchParams implementation for Bare / CP | `parse`, `canParse`, `format` |
| `base64url` | npm:base64url | `base64-url` | Zero-heap RFC 4648 Section 5 Base64URL (no-padding) encoder, decoder, and standard Base64… | `encodeBase64Url`, `encode`, `encodePadded`, `decodeBase64Url`, `decode` |
| `basic-auth` | npm:basic-auth, crates.io:http-auth-basic | - | Zero-heap RFC 7617 HTTP Basic Authentication parser, encoder, constant-time verifier, and… | `BasicCredentials`, `isWs`, `b64EncChar`, `b64DecVal`, `b64Encode` |
| `basic-ftp` | npm:basic-ftp | - | FTP and FTPS client for CP: control response parser, Unix/DOS/MLSD directory listing pars… | - |
| `bb8` | crates.io:bb8 | - | Full-featured generic connection pool with FIFO/LIFO queue strategies, idle/lifetime reap… | `PooledConnection`, `PoolGetResult`, `PoolBuildResult`, `Builder`, `Pool` |
| `before-after-hook` | npm:before-after-hook | - | Before/after/wrap/error lifecycle hooks (before-after-hook 1:1 port in pure CP) | `HookKind`, `HookEntry`, `HookCollection`, `init`, `deinit` |
| `better-scoped-tls` | crates.io:better_scoped_tls | `better_scoped_tls` | Scoped thread-local storage with descriptive diagnostics when accessed outside set() (mig… | `ScopedKey` |
| `bigdecimal` | crates.io:bigdecimal, npm:bignumber.js | - | Zero-heap exact base-10 financial arithmetic library with 18-digit precision, rounding, p… | `bdecIsSpace`, `bdecIsDigit`, `bdecAbsU64`, `bdecSignedFromU64`, `bdecPow10U64` |
| `bimap` | crates.io:bimap | `bijection` | Zero-heap bidirectional 1-to-1 map (left <-> right) in pure CP, modeled after Rust bimap | `BiPair`, `BiMap`, `init`, `len`, `isEmpty` |
| `binary-extensions` | npm:binary-extensions | `bin-ext` | - | `cmpLowerToAscii`, `extensionCategory`, `isBinaryExtension`, `isBinaryPath` |
| `birpc` | npm:birpc | - | Message-based bidirectional RPC protocol in pure CP (npm/birpc 1:1 port) | `nanoid`, `RpcRequest`, `RpcResponse`, `serializeRequest`, `serializeResponse` |
| `bitcoin-io` | crates.io:bitcoin-io | - | no_std-compatible I/O traits, Cursor, Take, Sink, bridging adapters, and hashing writers… | `ErrorKind`, `BitcoinIoError`, `init`, `fromKind`, `fromIoError` |
| `bitfield` | crates.io:bitfield | - | Zero-overhead scalar and LSB0/MSB0 byte-slice bitfield manipulation with signed/unsigned… | - |
| `bitmaps` | crates.io:bitmaps | - | Fixed-size compact bitmaps (1 to 1024 bits) with BitOps, BitsImpl metadata, double-ended… | `BitOpsBool`, `get`, `set`, `len`, `firstIndex` |
| `block` | crates.io:block | - | Apple C Blocks ABI runtime representation (Block, ConcreteBlock, RcBlock) in pure CP (1:1… | `stackBlockIsa`, `globalBlockIsa`, `mallocBlockIsa`, `ConcreteBlock`, `RcBlock` |
| `bollard` | crates.io:bollard | - | Asynchronous Docker Engine API and BuildKit gRPC client library — 1:1 port of crates.io/b… | `DockerCredentials`, `defaultValue`, `withUserPass`, `withIdentityToken`, `withRegistryToken` |
| `bollard-stubs` | crates.io:bollard-stubs | - | Docker Engine API v1.41 OpenAPI model stubs (184 structs, 30 enums, JSON field descriptor… | `KeyValue`, `init`, `FieldDescriptor`, `JsonBuffer`, `deinit` |
| `bon` | crates.io:bon | - | Next-generation compile-time checked builder runtime, type-state tracker, cfg evaluator… | `MemberState`, `SetMarker`, `of`, `isSet`, `isUnset` |
| `bowser` | npm:bowser | - | Zero-allocation User-Agent parser for browser, OS, engine, and platform detection (npm bo… | `PlatformType`, `ParsedUA`, `BwsPair`, `bwsIsVersionChar`, `bwsFindSubstrCI` |
| `boxcar` | crates.io:boxcar | - | Lock-free concurrent append-only Vec with bucketed power-of-two storage — 1:1 port of cra… | `Vec`, `Iter`, `IterMut`, `ValuesIter`, `IntoIter` |
| `buffers` | npm:buffers | - | Treat a collection of Buffers as a single contiguous partially mutable Buffer — 1:1 port… | `BufferPos`, `Buffers`, `init`, `fromSlices`, `deinit` |
| `built` | crates.io:built | - | Provides a crate with information from the time it was built (CI, env, git, dependencies… | `BuiltOptions`, `default`, `writeBuiltToBuffer`, `writeBuiltFileWithOpts` |
| `builtin-modules` | npm:builtin-modules | - | List of the Node.js builtin modules (1:1 port of sindresorhus/builtin-modules@5.5.0) | `builtinModules`, `isBuiltin`, `isNodePrefixOnly` |
| `busboy` | npm:busboy, crates.io:multer | `dicer`, `multer` | Zero-heap RFC 7578 multipart/form-data boundary extractor, part iterator, and Content-Dis… | `MultipartPart`, `isWs`, `isBchar`, `isValidBoundary`, `extractBoundary` |
| `byte-tools` | crates.io:byte-tools | - | Bytes related utility functions (1:1 port of crates.io/byte-tools) | `copy`, `zero`, `set`, `copyChecked` |
| `byte-unit` | crates.io:byte-unit | - | A library for interacting with units of bytes and bits (pure CP 1:1 port of crates.io/byt… | `pow10U128`, `Decimal`, `init`, `fromU128`, `fromU64` |
| `camel-case` | npm:camel-case | - | Transform into a string with the separator denoted by the next word capitalized (npm came… | `Options`, `isLowerCodepoint`, `isUpperCodepoint`, `isDigitCodepoint`, `isLetterCodepoint` |
| `camelize` | npm:camelize | - | Recursively transform key strings to camel-case (pure CP 1:1 port of npm camelize) | `isWordChar`, `camelCase`, `walk`, `camelize` |
| `cap-primitives` | crates.io:cap-primitives | - | Capability-based filesystem, network pool, clock, path sandbox, POSIX open-beneath, and W… | `AmbientAuthority`, `acquire`, `isKnownAtCompileTime`, `eql`, `ambientAuthority` |
| `cap-std` | crates.io:cap-std | - | Capability-based version of the standard library: Dir, File, Utf8Dir, Utf8File, Pool, Tcp… | `File`, `fromHandle`, `fromStdFile`, `openAmbient`, `createAmbient` |
| `cassowary` | crates.io:cassowary | - | Incremental linear constraint solver implementing the Cassowary algorithm — 1:1 pure-CP p… | `Variable`, `new`, `fromId`, `getId`, `eql` |
| `cfb` | crates.io:cfb | - | Read and write Microsoft Compound File Binary (CFB / OLE2 structured storage) files in pu… | `create`, `createWithVersion`, `open`, `openStrict` |
| `charenc` | npm:charenc | - | Character encoding utilities for converting between UTF-8 / Latin-1 binary strings and by… | `Utf8Codec`, `stringToBytes`, `bytesToString`, `BinCodec` |
| `chunked-transfer` | crates.io:chunked_transfer | `chunked_transfer` | Encoder and decoder for HTTP chunked transfer coding (RFC 7230 § 4.1) — 1:1 port of crate… | `DecoderError`, `description`, `display`, `ChunkRead`, `read` |
| `cidr` | crates.io:cidr | - | IPv4/IPv6 CIDR, Inet, AnyIpCidr, InetPair, address/subnet iterators, and short-form parse… | `std`, `Family`, `Ipv4Addr`, `Ipv6Addr`, `IpAddr` |
| `cidr-tools` | npm:cidr-tools | `ip-cidr` | Zero-allocation IPv4 CIDR parser, formatter, overlap/containment checker, merge, and excl… | `Cidr4`, `invalidCidr`, `pow2_64`, `prefixMask`, `parseIpv4` |
| `clone-response` | npm:clone-response | - | Clone an HTTP response object/stream preserving status, headers, url, and body (migrated… | `cloneResponse` |
| `cluster-key-slot` | npm:cluster-key-slot | - | Calculate Redis Cluster hash slot using CRC16-XMODEM with {hashtag} extraction and multi… | `crc16`, `toUTF8Array`, `extractHashTag`, `generate`, `calculate` |
| `codepage` | npm:codepage | - | Pure CP character encoding / codepage conversion library (114 authentic SheetJS SBCS tabl… | `EncodeOptions`, `CodepageAlias`, `lookupSbcsTable`, `hascp`, `resolveCodepageName` |
| `color-support` | npm:color-support | - | A module which will endeavor to guess your terminal's level of color support | `ColorSupportResult`, `none`, `basic`, `color256`, `color16m` |
| `common-ancestor-path` | npm:common-ancestor-path | - | Find the common ancestor of 2 or more paths on Windows or Unix (pure CP 1:1 port of npm c… | `commonAncestorPairWithStyle`, `commonAncestorPathWithStyle`, `commonAncestorPath` |
| `common-tags` | npm:common-tags | - | A few common utility template tags for ES2015 — 1:1 port of npm/common-tags | `SubstitutionKind`, `Substitution`, `fromStr`, `fromList`, `fromInt` |
| `compare-versions` | npm:compare-versions | - | Compare semver version strings to find greater, equal or lesser (npm compare-versions@6.1… | `parseCompareOperator`, `CompareOperator`, `ParsedSemver`, `isAsciiDigit`, `isAsciiAlpha` |
| `compiler-builtins` | crates.io:compiler_builtins | `compiler_builtins` | Compiler intrinsics (compiler-rt & libm): 128-bit integer ops, IEEE-754 soft-float arithm… | `cbMemcpy`, `cbMemmove`, `cbMemset`, `cbMemcmp`, `cbBcmp` |
| `compressible` | npm:compressible | - | Zero-allocation HTTP Content-Type compressibility checker | `cmprIsSpace`, `cmprToLower`, `cmprEqlIgnoreCase`, `cmprHasPrefixIgnoreCase`, `cmprHasSuffixIgnoreCase` |
| `connect` | npm:connect | - | Extensible HTTP middleware dispatcher framework with route prefix mounting, URL stripping… | `Request`, `Response`, `init`, `deinit`, `write` |
| `console-api` | crates.io:console-api | - | Protobuf wire types and gRPC service definitions for Tokio Console (common, tasks, resour… | `WireType`, `WireTag`, `Timestamp`, `zero`, `fromNanos` |
| `console-control-strings` | npm:console-control-strings | - | Cross-platform ANSI console control strings in pure CP (1:1 port of iarna/console-control… | `formatCsiOpt`, `up`, `down`, `forward`, `back` |
| `console-subscriber` | crates.io:console-subscriber | - | Tokio Console tracing subscriber, aggregator, stats recorder, visitors, and server builde… | `ContextId`, `init`, `getId`, `isDuplicate`, `eql` |
| `const-fn` | crates.io:const_fn | `const_fn` | Conditional const-fn attribute parser and expander supporting compiler version, nightly… | `VersionReq`, `init`, `parse`, `eql`, `CompilerVersion` |
| `const-str` | crates.io:const-str | - | Compile-time and runtime string, byte, UTF-8/UTF-16, case-conversion, split, replace, hex… | `Ordering`, `equal`, `compare`, `eqIgnoreAsciiCase`, `cmpIgnoreAsciiCase` |
| `content-disposition` | npm:content-disposition | - | Zero-allocation RFC 6266 / RFC 5987 HTTP Content-Disposition header parser, formatter, fi… | `cdspIsOws`, `cdspIsTokenChar`, `cdspSkipOws`, `cdspHasNonAscii`, `cdspWriteByte` |
| `content-type` | npm:content-type | `media-typer`, `mime-parse` | Zero-heap RFC 7231 HTTP Content-Type header parser and formatter with quoted-string unesc… | `ctypIsOws`, `ctypIsTokenChar`, `ctypIsValidToken`, `ctypIsQuotedAllowed`, `ctypWriteByte` |
| `cookie` | crates.io:cookie, npm:cookie-es | `cookie-jar` | Zero-allocation Rust-style CookieBuilder, percent-encoded Set-Cookie helpers, and removal… | `EncodedCookieMeta`, `ckcDefaultCookie`, `CookieBuilder`, `new`, `domain` |
| `cookie-factory` | crates.io:cookie-factory | - | Nom-inspired composable binary serialization library with endian byte serializers, combin… | `GenError`, `GenErrorDetail`, `SeekFrom`, `SliceWriter`, `Cursor` |
| `cookie-parser` | npm:cookie-parser | - | Zero-heap HTTP Cookie header parser with HMAC-SHA256 signed cookie verification (s:), key… | `CookieEntry`, `cprStartsWith2`, `isSignedCookie`, `isJsonCookie`, `stripJsonCookiePrefix` |
| `cookie-signature` | npm:cookie-signature | `cookie-parser` | Zero-heap RFC 6265 Cookie parser, Set-Cookie header formatter, and built-in HMAC-SHA256 c… | `CookieSlice`, `CookieOptions`, `add32`, `rotr32`, `sha256K` |
| `core-detect` | crates.io:core_detect | `core_detect` | Runtime CPU feature detection and atomic bitset cache (x86/x86_64 CPUID + aarch64) in pur… | `detectedFeatureNames`, `hostArchName`, `isHostX86` |
| `core-maths` | crates.io:core_maths | `core_maths` | Extension trait CoreFloat and pure-CP f32/f64 math functions (floor, ceil, round, trunc… | `CoreFloat`, `floor`, `ceil`, `round`, `trunc` |
| `core2` | crates.io:core2 | - | no_std I/O traits and utilities re-exporting no-std-io2 in pure CP (1:1 port of crates.io… | `VERSION` |
| `cors` | npm:cors | - | Zero-heap Fetch/W3C CORS origin evaluator and preflight/actual response header builder (c… | `CorsOptions`, `permissive`, `restrictive`, `addOrigin`, `CorsDecision` |
| `countme` | crates.io:countme | - | Low-overhead live, total, and max-live allocation counter — 1:1 port of crates.io/countme | `Count`, `enable`, `isEnabled`, `get`, `getByName` |
| `cpu-features` | npm:cpu-features | - | Cross-architecture CPU feature, cache, microarchitecture, and ISA capability detection (p… | `extractBitRangeU32`, `extractBitRangeU64`, `isBitSetU32`, `isBitSetU64`, `setBitU32` |
| `cpubits` | crates.io:cpubits | - | Compile-time and runtime CPU word-size detection and heuristic 64-bit promotion (16/32/64… | `CpuBits`, `TargetArch`, `TargetOverride`, `none`, `force` |
| `cranelift-bforest` | crates.io:cranelift-bforest | - | A forest of B+-trees sharing a single node pool (MapForest, Map, MapCursor, MapCursorMut… | `Node`, `new`, `fromU32`, `reservedValue`, `isReservedValue` |
| `cranelift-entity` | crates.io:cranelift-entity | - | Data structures using densely numbered entity references as mapping keys (PrimaryMap, Sec… | `OutOfMemory`, `init`, `requestedBytes`, `GetDisjointMutError`, `EntityRef` |
| `cranelift-native` | crates.io:cranelift-native | - | Host ISA autodetection and Cranelift target flag builder in pure CP (1:1 port of crates.i… | `TargetTriple`, `host`, `formatAlloc`, `FlagEntry`, `IsaBuilder` |
| `crossws` | npm:crossws | - | Cross-platform WebSocket abstraction with Peers, Hooks, Pub/Sub, Sync drivers (BroadcastC… | `WSErrorCode`, `WSError`, `createWSError`, `isReservedCloseCode`, `isValidCloseCode` |
| `cssesc` | npm:cssesc, npm:css.escape | - | Zero-allocation CSSOM-compliant CSS identifier and string escaper in pure CP | `CssQuoteStyle`, `CssEscOptions`, `CescWriter`, `writeByte`, `writeHexEscape` |
| `cty` | crates.io:cty | - | Portable type aliases to C ABI primitive types (c_char, c_int, c_long, size_t, c_void, et… | `isCharUnsigned`, `pointerWidthBits`, `cIntBits`, `cLongBits`, `cCharBits` |
| `cxx-build` | crates.io:cxx-build | - | C++ code generator and Cargo build-script integration for `#[cxx::bridge]` FFI modules —… | `Atom`, `Lang`, `Safety`, `DeriveTrait`, `IncludeKind` |
| `cxxbridge-cmd` | crates.io:cxxbridge-cmd | - | C++ code generator CLI (`cxxbridge`) for integrating `#[cxx::bridge]` into non-Cargo buil… | `Atom`, `Lang`, `Safety`, `DeriveTrait`, `IncludeKind` |
| `cxxbridge-flags` | crates.io:cxxbridge-flags | - | Compiler configuration of the cxx crate (1:1 port of crates.io/cxxbridge-flags) | `selectStd` |
| `cytoscape` | npm:cytoscape | - | Graph theory (network) library for visualisation and analysis (pure CP port of npm/cytosc… | `ValueTag`, `MapEntry`, `Value`, `makeNull`, `makeBool` |
| `d3` | npm:d3 | - | Data-Driven Documents umbrella bundle re-exporting migrated d3-* modules | `hasModule` |
| `d3-contour` | npm:d3-contour | - | Compute contour polygons using marching squares. (npm d3-contour 1:1 port in pure CP) | `Point`, `init`, `Segment`, `Ring`, `deinit` |
| `d3-delaunay` | npm:d3-delaunay | - | Compute the Voronoi diagram and Delaunay triangulation of 2D points (d3-delaunay 1:1 port… | `Bounds`, `Path`, `init`, `deinit`, `moveTo` |
| `d3-dsv` | npm:d3-dsv | - | A parser and formatter for delimiter-separated values, such as CSV and TSV (npm d3-dsv 1… | `DsvField`, `DsvRow`, `get`, `deinit`, `DsvTable` |
| `d3-fetch` | npm:d3-fetch | - | Convenient parsing on top of Fetch for text, JSON, CSV, TSV, DSV, XML, HTML, SVG, Blob, a… | `FetchResponse`, `BlobData`, `ParsedDocument`, `DsvTable`, `deinit` |
| `d3-force` | npm:d3-force | - | Force-directed graph layout using velocity Verlet integration. (npm d3-force 1:1 port in… | `Lcg`, `init`, `next`, `jiggle`, `SimNode` |
| `d3-polygon` | npm:d3-polygon | - | Geometric operations for two-dimensional polygons. (npm d3-polygon 1:1 port in pure CP) | `Point`, `init`, `fromArray`, `toArray`, `IndexedPoint` |
| `dasp-sample` | crates.io:dasp_sample | `dasp_sample` | Digital audio PCM sample conversion & math across i8/u8/i16/u16/I24/U24/i32/u32/I48/U48/i… | `equilibrium`, `SignedType`, `FloatType`, `toSample`, `fromSample` |
| `data-uri-to-buffer` | npm:data-uri-to-buffer, npm:data-urls | `data-url`, `datauri`, `parse-data-url` | Zero-allocation RFC 2397 Data URI parser, Base64/percent decoder, and encoder | `DataUri`, `invalid`, `appendByte`, `appendStr`, `isUnreservedUriByte` |
| `data-url` | crates.io:data-url | - | Processing of data: URLs according to WHATWG Fetch Standard with MIME parsing and forgivi… | `sliceEq`, `toAsciiLowerByte`, `eqIgnoreAsciiCaseByte`, `toAsciiLowerAlloc`, `hexDigitValue` |
| `decamelize-keys` | npm:decamelize-keys | `snakecase-keys` | Zero-heap object key decamelizer with custom separator, exclude list, and fixed key buffe… | `DecamelizeKeysResult`, `empty`, `len`, `get`, `pushRaw` |
| `decode-uri-component` | npm:decode-uri-component | - | A better decodeURIComponent | `PercentByte`, `hexDigit`, `parsePercentByte`, `utf8SequenceLength`, `isContinuationByte` |
| `deepmerge-ts` | npm:deepmerge-ts | - | Deeply merge 2 or more objects respecting type information, metadata, cyclic refs, custom… | `std` |
| `defer-to-connect` | npm:defer-to-connect | - | Invoke connect, secureConnect, and close callbacks safely on net/TLS sockets (migrated fr… | `Listeners`, `SocketState`, `emitConnect`, `emitSecureConnect`, `emitClose` |
| `delaunator` | npm:delaunator | - | An incredibly fast and robust library for Delaunay triangulation of 2D points (Mapbox del… | `Point2D`, `fabs`, `Delaunator`, `from`, `fromPoints` |
| `delegate` | cp-native | - | Method, field, trait UFCS, associated const, async, and enum match delegation macro engin… | `validateSegmentKeyword`, `delegate`, `totalDelegatedMethods`, `extractOuterAttributes` |
| `directories-next` | crates.io:directories-next | - | Platform-specific standard directory paths (BaseDirs, UserDirs, ProjectDirs) for Linux/XD… | `Platform`, `EnvSnapshot`, `fromProcess`, `isAbsolutePosixPath`, `isAbsoluteWindowsPath` |
| `dlib` | crates.io:dlib | - | Dynamic C shared library loader (dlopen/dlsym/dlclose) and symbol resolver in pure CP (1… | `dlopen`, `dlsym`, `dlclose`, `dlerror`, `ErrorDetail` |
| `dlv` | npm:dlv | - | Safely get a dot-notated path within a nested object, with ability to return a default if… | `ValueKind`, `Entry`, `Value`, `fromUndef`, `fromNull` |
| `dns-lookup` | crates.io:dns-lookup | - | Native DNS lookup wrapper for libc getaddrinfo, getnameinfo, gethostname, lookup_host, an… | - |
| `dns-packet` | npm:dns-packet | - | Zero-heap RFC 1035 DNS binary packet encoder/decoder with 12-byte header, domain label en… | `DnsHeader`, `NameDecodeResult`, `putBeU16`, `getBeU16`, `encodeHeader` |
| `docker-credential` | crates.io:docker_credential | `docker_credential` | Retrieve Docker/Podman registry credentials from config.json, auth.json, and credential h… | `errorMessage`, `UsernamePassword`, `deinit`, `eql`, `credentialFromHelperStdout` |
| `dom-query` | crates.io:dom_query | `dom_query` | HTML DOM parsing, tree manipulation, CSS selector querying, MiniSelector, validation, HTM… | `Attr`, `init`, `deinit`, `clone`, `setValue` |
| `dompurify` | npm:dompurify | - | Zero-allocation HTML sanitizer stripping blocked tags, event attributes, and unsafe URI s… | `SanitizeHtmlOptions`, `defaultSanitizeOptions`, `dmpIsNameChar`, `dmpHasPrefixCI`, `dmpWriteByte` |
| `dot-case` | npm:dot-case | - | Transform into a lower case string with a period between words (npm dot-case 1:1 port in… | `Options`, `isLowerCodepoint`, `isUpperCodepoint`, `isDigitCodepoint`, `isLetterCodepoint` |
| `dpi` | crates.io:dpi | - | Types for handling UI scaling and DPI (Pixel trait, LogicalPosition, PhysicalPosition, Lo… | `copysign`, `trunc`, `round`, `clampF64`, `validateScaleFactor` |
| `dset` | npm:dset | - | A tiny utility for safely writing deep Object values, with dset/merge support and prototy… | `isUnsafeKey`, `isArrayIndexKey`, `parseArrayIndex`, `splitPath`, `merge` |
| `dtor` | crates.io:dtor | - | Global, no_std-compatible destructors for all platforms that run after main (ported from… | `TargetSpec`, `linuxGnu`, `linuxMusl`, `macosAarch64`, `windowsMsvc` |
| `duct` | crates.io:duct | - | A library for running child processes, pipelines, I/O redirections, and concurrent waitin… | - |
| `emath` | crates.io:emath | - | Minimal 2D geometry, UI math, transforms, easing, and history library (Vec2, Pos2, Rect… | `Numeric`, `numericToF64`, `numericFromF64`, `numericIsIntegral`, `FloatOrder` |
| `enabled` | npm:enabled | - | Check if a certain debug flag is enabled — 1:1 port of npm/enabled | `isDelimiter`, `matchPattern`, `enabled` |
| `encodeurl` | npm:encodeurl | - | Zero-heap idempotent URL encoder that percent-encodes unsafe characters without double-en… | `needsUrlEncode`, `encodedUrlLen`, `encodeUrl`, `encodeUrlChecked`, `encodeUrlNormalized` |
| `endi` | crates.io:endi | - | A simple endian-handling library (Endian, LE, BE, NATIVE_ENDIAN, NETWORK_ENDIAN, ReadByte… | `Endian`, `ReadBytes`, `readU8`, `readU16`, `readU32` |
| `engine.io` | npm:engine.io | - | Engine.IO v4 (and v3 compatible) server: BaseServer, Server, uServer, Socket heartbeat/up… | `serializeCookie`, `Base64Id`, `init`, `nextByte`, `generateId` |
| `enum-map` | crates.io:enum-map | - | Compact array-backed EnumMap<K, V> keyed by finite enum variants with double-ended iterat… | `Ordering`, `outOfBounds`, `isFiniteEnum`, `enumLen`, `EnumStorage` |
| `epaint` | crates.io:epaint | - | Minimal 2D graphics library for turning 2D shapes and text into textured triangles (Mesh… | `tessellateShapes`, `freeClippedPrimitives` |
| `err-code` | npm:err-code | - | Create an error with a code (npm err-code 1:1 port in pure CP) | `PropEntry`, `init`, `Extensions`, `deinit`, `set` |
| `errno` | npm:errno | - | libuv/POSIX errno lookup tables and custom error helpers (port of rvagg/node-errno) | `ErrnoEntry`, `byErrno`, `byCode`, `byCodeIgnoreCase`, `description` |
| `esaxx-rs` | crates.io:esaxx-rs | - | Enhanced suffix array (SA-IS + Kasai/Karkkainen PLCP + suffix tree) for frequent substrin… | `decodeUtf8Codepoints`, `encodeUtf8Codepoints`, `Suffix`, `deinit`, `len` |
| `escape8259` | crates.io:escape8259 | - | RFC 8259 compliant JSON string escaping and unescaping — 1:1 pure CP port of crates.io/es… | `unescapeErrorMessage`, `CowStr`, `borrowed`, `fromOwned`, `asStr` |
| `etag` | npm:etag | `etag-rs` | Zero-allocation RFC 9110 HTTP ETag generator, parser, and If-None-Match / If-Match evalua… | `EntityTag`, `etgIsSpace`, `etgIsEtagChar`, `etgStrEq`, `parseEtag` |
| `ethnum` | crates.io:ethnum | - | 256-bit unsigned (U256) and signed (I256) integer arithmetic, native 2x128-bit intrinsics… | `Ordering`, `IntErrorKind`, `pie`, `parseErrorKind`, `OverflowResult` |
| `eventsource-parser` | npm:eventsource-parser, npm:eventsource | `eventsource-stream`, `sse-parser` | Zero-allocation W3C Server-Sent Events (text/event-stream) incremental streaming parser | `sseBytesEq`, `SseParser`, `init`, `processLine`, `pushByte` |
| `eventsource-stream` | crates.io:eventsource-stream | - | A basic building block for building an Eventsource from a stream of bytes | `Event`, `init`, `deinit`, `clone`, `eql` |
| `exit` | npm:exit | - | A replacement for process.exit that ensures stdio are fully drained before exiting (npm e… | `ExitStream`, `write`, `flush`, `ExitState`, `exitWithStreams` |
| `exit-x` | npm:exit-x | - | A replacement for process.exit that ensures stdio are fully drained before exiting (npm e… | `ExitXContext`, `drainAndExit`, `exitDefaultStdio`, `exitWithHook`, `isAllDrained` |
| `express-bearer-token` | npm:express-bearer-token | `bearer-token` | Zero-allocation RFC 6750 HTTP Bearer token extractor, JWT structure precheck, constant-ti… | `isAuthSpace`, `isB64TokenCore`, `isValidTokenChars`, `extractBearer`, `formatBearer` |
| `express-rate-limit` | cp-native | - | Zero-heap fixed-window HTTP rate limiter with IETF draft-7 RateLimit header formatting | `RateLimitHit`, `RateLimitSlot`, `erlEmptySlot`, `erlHashKey`, `erlSlotMatches` |
| `fast-content-type-parse` | npm:fast-content-type-parse | - | Parse HTTP Content-Type header according to RFC 9110 | `buildCharClass`, `ContentType`, `getParam`, `paramCount`, `deinit` |
| `fast-decode-uri-component` | npm:fast-decode-uri-component | - | Fast and safe decodeURIComponent | `hexCodeToInt`, `findPercent`, `decodeURIComponent`, `fastDecodeURIComponent` |
| `fast-querystring` | npm:fast-querystring | - | A fast alternative to legacy querystring module | `appendHexByte`, `encodeString`, `hexVal`, `fastDecode`, `replacePlusWithSpace` |
| `fast-uri` | npm:fast-uri, npm:uri-js | `uri-js` | Zero-allocation RFC 3986 URI parser, serializer, relative resolver, and equivalence compa… | `UriComponents`, `invalid`, `empty`, `furiIsSchemeChar`, `furiPush` |
| `fault` | npm:fault | - | Create formatted errors with printf-like placeholders (pure CP 1:1 port of npm fault) | `FaultError`, `deinit`, `appendArg`, `formatMessage`, `FaultFactory` |
| `fax` | crates.io:fax | - | CCITT Group 3 and Group 4 fax encoder/decoder — 1:1 port of crates.io/fax | `Color`, `Bits`, `new`, `eql`, `masked` |
| `faye-websocket` | npm:faye-websocket | - | Standards-compliant WebSocket server, client, and Server-Sent Events (EventSource) built… | - |
| `fd-slicer` | npm:fd-slicer | - | Safely create multiple ReadStream or WriteStream objects from the same file descriptor.… | `SlicerOptions`, `StreamOptions`, `FdSlicer`, `init`, `read` |
| `figment` | crates.io:figment | - | A configuration library so con-free, it's unreal: hierarchical, provenance-tracked config… | `CaseOrder`, `uncasedEq`, `uncasedCmp`, `uncasedStartsWith`, `uncasedEndsWith` |
| `file-selector` | npm:file-selector | - | HTML5 drag-and-drop, clipboard, input, and File System Access API file selector with MIME… | `isIgnoredFile`, `HandleKind`, `FileSystemHandle`, `File`, `FileWithPath` |
| `file-uri-to-path` | npm:file-uri-to-path | - | Convert a file: URI to a file path (npm file-uri-to-path 1:1 port in pure CP) | `hexVal`, `isUriReserved`, `decodeUri`, `findLastOnFirstLine`, `hasWindowsDriveColon` |
| `finalhandler` | npm:finalhandler | - | Zero-heap HTTP final response & error handler with XSS-safe HTML formatting and security… | `FinalEnv`, `ResponseHeader`, `FinalError`, `FinalHandlerOptions`, `default` |
| `find-my-way` | npm:find-my-way | - | Fastify radix-tree HTTP router supporting static, parametric, optional, multi-parametric… | `RouterOptions`, `RouteOptions`, `ParamEntry`, `FindResult`, `deinit` |
| `findshlibs` | crates.io:findshlibs | - | Find the set of shared libraries currently loaded in this process with a cross-platform A… | `builtin`, `TargetSharedLibrary`, `TargetSegment` |
| `flagset` | crates.io:flagset | - | Type-safe, zero-dependency bit-flag sets (FlagSet, FlagSet8/16/32/64, FlagSchema, FlagSet… | `InvalidBits`, `init`, `description`, `equals`, `Flags` |
| `float-cmp` | crates.io:float-cmp | - | Zero-heap IEEE-754 floating-point approximate equality and ordering with dual epsilon/ULP… | `fcmpIsNanF64`, `fcmpIsNanF32`, `fcmpIsInfF64`, `fcmpIsInfF32`, `f64ToOrderedI64` |
| `float-next-after` | crates.io:float_next_after | `float_next_after` | IEEE 754 next_after for f32 and f64 — next representable floating-point value toward targ… | `isSignPositiveF64`, `isSignPositiveF32`, `copySignF64`, `copySignF32`, `shortCircuitF64` |
| `forwarded` | npm:forwarded, crates.io:forwarded-header-value | `forwarded-for`, `proxy-addr` | Zero-allocation RFC 7239 Forwarded & X-Forwarded-For proxy chain parser with anti-spoofin… | `ForwardedHop`, `empty`, `ForwardedChain`, `hopAt`, `clientIp` |
| `forwarded-parse` | npm:forwarded-parse | - | Parse the HTTP Forwarded header field (RFC 7239) | `isDelimiter`, `isTokenChar`, `isPrint`, `isExtended`, `ParseError` |
| `fresh` | npm:fresh | - | Zero-allocation RFC 9110 HTTP conditional request freshness testing (ETag, If-None-Match… | `RequestHeaders`, `ResponseHeaders`, `TrimRange`, `trimRange`, `hasNoCache` |
| `from-variant` | crates.io:from_variant | `from_variant` | Derive From<T> implementations for single-field tuple enum variants with #[from_variant(i… | `VariantSpec`, `init`, `EnumSpec`, `isIgnoredAttr`, `deriveFromVariant` |
| `fs4` | crates.io:fs4 | - | Cross-platform file locks, file allocation, and filesystem statistics — pure CP port of c… | `statvfs`, `freeSpace`, `availableSpace`, `totalSpace`, `allocationGranularity` |
| `fsevents` | npm:fsevents | - | macOS FSEvents flag decoder, event classifier, and watcher handle API in pure CP (1:1 por… | `FileChanges`, `EventInfo`, `getFileType`, `getEventType`, `getFileChanges` |
| `fslock` | crates.io:fslock | - | Cross-platform advisory file locking (LockFile open/lock/try_lock/unlock/owns_lock/lock_w… | `LockFile`, `open`, `openOsStr`, `openWithMode`, `rawFd` |
| `functional-red-black-tree` | npm:functional-red-black-tree | - | A fully persistent balanced binary search tree (npm functional-red-black-tree@1.0.1 1:1 p… | `defaultCompare`, `defaultCompareStrings`, `RBNode`, `create`, `cloneNode` |
| `futf` | crates.io:futf | - | Handling fragments of UTF-8: classify and decode complete, surrogate, prefix, and suffix… | `MeaningKind`, `Meaning`, `whole`, `leadSurrogate`, `trailSurrogate` |
| `futures-rustls` | crates.io:futures-rustls | - | Asynchronous TLS/SSL streams for futures using Rustls (Client/Server TlsStream, Connector… | `TlsStreamKind`, `TlsStream`, `fromClient`, `fromServer`, `deinit` |
| `generator` | crates.io:generator | - | Stackful generator and coroutine runtime library (Generator, LocalGenerator, Gn, Scope, C… | `unlikely`, `GeneratorState`, `Generator`, `newWithStack`, `uninitialized` |
| `geo-uri` | npm:geo-uri | `geo-url` | Zero-allocation RFC 5870 geo: URI parser, coordinate validator, and formatter | `GeoUri`, `guParseF64`, `guWriteRaw`, `guWriteU64`, `guWriteF64` |
| `get-port-please` | npm:get-port-please | - | Get an available TCP port to listen | `isUnsafePort`, `isSafePort`, `GetPortOptions`, `WaitForPortOptions`, `SocketAddressOptions` |
| `get-uri` | npm:get-uri | - | Returns a readable payload/stream from a URI string supporting data:, file:, ftp:, http… | `Protocol`, `isValidProtocol`, `parseProtocol`, `errorCodeName`, `percentDecode` |
| `get-value` | npm:get-value | - | Safely retrieve nested properties from JSON object/array trees using dot-notation paths i… | `GetOptions`, `isValidObject`, `isValidKey`, `lookupProp`, `joinTwo` |
| `giget` | npm:giget | - | Download templates and git repositories with pleasure (CP port of unjs/giget) | `ResolvedSource`, `deinit`, `DownloadOptions`, `DownloadResult`, `CliArgs` |
| `git-url-parse` | crates.io:git-url-parse | - | Zero-allocation Git repository URL parser and normalizer (SCP SSH, HTTPS, SSH+port, hoste… | `GitProtocol`, `GitHostKind`, `ParsedGitUrl`, `invalid`, `startsWithIgnoreCase` |
| `github-from-package` | npm:github-from-package | - | return the github url from a package.json file | `isWordChar`, `RepositoryField`, `PackageInfo`, `matchGithubUrl`, `githubFromPackage` |
| `gix` | crates.io:gix | - | High-level pure-CP Git implementation (Repository, Config, Open/Discover/Init, Objects, T… | `emptyU8Slice`, `GixList`, `empty`, `len`, `isEmpty` |
| `gix-actor` | crates.io:gix-actor | - | A way to identify git actors (Identity, IdentityRef, Signature, SignatureRef, decode) — 1… | `ActorErrorKind`, `ActorError`, `ok`, `make`, `isOk` |
| `gix-attributes` | crates.io:gix-attributes | - | A crate of the gitoxide project dealing with .gitattributes files (1:1 port of crates.io… | `isValidAttrName`, `NameRef`, `tryFrom`, `fromValidatedUnchecked`, `asStr` |
| `gix-command` | crates.io:gix-command | - | A crate of the gitoxide project dealing with launching commands with git-specific capabil… | `prepare` |
| `gix-features` | crates.io:gix-features | - | Foundational capabilities for gitoxide crates: cache debug, CRC32, LEB64, fs WalkDir, int… | `CacheStats`, `totalLookups`, `hitRatioPercent`, `hitToMissRatio`, `CacheEfficiencyTracker` |
| `gix-filter` | crates.io:gix-filter | - | Git filter pipelines: ident ($Id$), EOL/CRLF conversion with safecrlf, working-tree-encod… | `HashKind`, `computeGitBlobHashHex`, `identUndo`, `identApply`, `EolMode` |
| `gix-fs` | crates.io:gix-fs | - | Gitoxide filesystem utilities: capabilities, dir create/remove, read_dir, walkdir, snapsh… | `currentDir` |
| `gix-lock` | crates.io:gix-lock | - | Git-compatible atomic lockfiles: acquire with backoff, write, commit, rollback, and marke… | `FailKind`, `Fail`, `immediately`, `afterDurationWithBackoff`, `fromDuration` |
| `gix-negotiate` | crates.io:gix-negotiate | - | Git fetch pack negotiation algorithms: Consecutive, Skipping, Noop, Algorithm, Action, Ne… | `Flags`, `empty`, `fromBits`, `bits`, `isEmpty` |
| `gix-path` | crates.io:gix-path | - | Gitoxide git-compatible path conversion, normalization, realpath, relative_path, and env… | `windowsDrivePrefix`, `isAbsolute`, `isWindowsAbsolute`, `isNativeSeparator`, `isAnySeparator` |
| `gix-pathspec` | crates.io:gix-pathspec | - | Parse git path specifications and match paths — 1:1 port of crates.io/gix-pathspec | `Case`, `MagicSignature`, `empty`, `fromBits`, `contains` |
| `gix-protocol` | crates.io:gix-protocol | - | Git wire protocol V1/V2 implementation: handshake, ref advertisement parsing, ls-refs, fe… | `ProtocolErrorKind`, `ProtocolError`, `ok`, `isOk`, `validation` |
| `gix-ref` | crates.io:gix-ref | - | Handle Git references stored in loose and packed formats, reflogs, namespaces, and atomic… | `ByteBuf`, `new`, `fromSlice`, `deinit`, `clone` |
| `gix-revision` | crates.io:gix-revision | - | Interact with git revisions by parsing rev-specs, computing merge bases, ancestry, ahead… | `RevisionErrorKind`, `RevisionError`, `ok`, `validation`, `validationWithInput` |
| `gix-sec` | crates.io:gix-sec | - | Shared security and trust model for gitoxide (Trust, Permission, ReadWrite, Identity, Cre… | `Trust`, `TrustResult`, `success`, `err`, `unwrapOr` |
| `gix-submodule` | crates.io:gix-submodule | - | Primitives for describing git submodules (.gitmodules parsing, overrides, active state, v… | `SubmoduleFile`, `fromBytes`, `deinit`, `appendSubmoduleOverrides`, `configPtr` |
| `gix-trace` | crates.io:gix-trace | - | Lightweight tracing spans, coarse/detail levels, CPU/wall timing, and forest tree pretty… | `coarse`, `detail`, `errorEvent`, `warnEvent`, `infoEvent` |
| `gix-transport` | crates.io:gix-transport | - | Git transport layer implementation abstracting over protocol V0/V1/V2 across git daemon… | `Protocol`, `Service`, `WriteMode`, `MessageKindTag`, `flush` |
| `gix-traverse` | crates.io:gix-traverse | - | Commit graph (Simple, Topo) and tree (breadthfirst, depthfirst, Recorder) traversal algor… | `ObjectKind`, `FoundObject`, `ObjectFinder`, `find`, `ObjectIdContext` |
| `gix-url` | crates.io:gix-url | - | Parsing and serialization of Git URLs (standard URLs, SCP-like SSH, remote-helpers, file… | `SchemeKind`, `Scheme`, `file`, `git`, `ssh` |
| `gix-utils` | crates.io:gix-utils | - | Utilities shared by gitoxide crates: backoff, btoi, buffers, cache, decode, interrupt, io… | `FastRng`, `withSeed`, `new`, `nextU64`, `usizeRange` |
| `gix-worktree` | crates.io:gix-worktree | - | Git worktree utilities: lock, add/prepare, remove, sparse-checkout cone & pattern matchin… | `mkdirAll`, `isSymlinkPath`, `setLock`, `isLocked`, `lockReason` |
| `gix-worktree-state` | crates.io:gix-worktree-state | - | Git worktree checkout state machine: index-to-worktree checkout with delayed symlinks, ex… | `EntryMode`, `FsCapabilities`, `defaultCapabilities`, `ValidateOptions`, `defaultOptions` |
| `google-gax` | npm:google-gax | - | Google API Extensions for Node.js (gRPC/REST call settings, retries, PathTemplate, HTTP t… | `Status`, `statusName`, `parseStatus`, `statusFromHttpCode`, `httpCodeFromStatus` |
| `governor` | crates.io:governor, npm:express-rate-limit | `rate-limiter-flexible` | Zero-allocation IETF HTTP RateLimit headers (RateLimit-Policy / RateLimit / X-RateLimit-*… | `RateLimitPolicy`, `RateLimitState`, `rhToLower`, `rhIsOws`, `rhTrimOws` |
| `gpu-allocator` | crates.io:gpu-allocator | - | GPU memory allocator in pure CP with FreeList & Dedicated sub-allocators, Vulkan, Direct3… | `AllocationErrorKind`, `MemoryLocation`, `AllocationType`, `AllocatorDebugSettings`, `default` |
| `graphql` | npm:graphql | - | Zero-heap GraphQL Spec lexer, recursive-descent document parser/validator, and query mini… | `GqlToken`, `GqlParseResult`, `gqlIsNameStart`, `gqlIsNameContinue`, `gqlIsWordTok` |
| `graphql-client` | crates.io:graphql_client | `graphql_client` | Typed GraphQL query builder, response parser, error location/path types, and JSON wire co… | `Location`, `init`, `default`, `eql`, `format` |
| `graphql-introspection-query` | crates.io:graphql-introspection-query | - | GraphQL introspection response schema types and JSON parser (crates.io/graphql-introspect… | `DirectiveLocationKind`, `DirectiveLocation`, `asStr`, `fromStr`, `TypeKindTag` |
| `graphql-parser` | crates.io:graphql-parser | - | Complete GraphQL query and schema definition language (SDL) tokenizer, parser, AST, prett… | `Pos`, `init`, `start`, `eql`, `cmp` |
| `graphql-tag` | npm:graphql-tag | - | GraphQL query template tag with document caching, fragment deduplication, and loader quer… | `DefinitionNode`, `deinit`, `DocumentNode`, `isNormSep`, `normalize` |
| `graphql-ws` | npm:graphql-ws | - | Coherent, zero-dependency GraphQL over WebSocket Protocol (graphql-transport-ws) client… | - |
| `gzip-size` | npm:gzip-size | - | Get the gzipped size of a string, byte slice, or file (reusing cap:zlib and cap:fs) | `GzipSizeOptions`, `toZlibOptions`, `gzipSize`, `gzipSizeSync`, `gzipSizeFromFileSync` |
| `h2` | crates.io:h2 | `hpack` | Zero-allocation RFC 7541 HTTP/2 HPACK static table (61 entries), N-bit prefixed integer c… | `From`, `from`, `IntoWireU32`, `intoWireU32`, `Describe` |
| `h3` | npm:h3 | - | Minimal, high-performance HTTP framework: H3 app, RadixRouter, H3Event, cookies, body par… | `H3Error`, `init`, `initDetailed`, `clone`, `deinit` |
| `h3o` | crates.io:h3o | - | Zero-heap Uber H3 64-bit hexagonal hierarchical spatial index cell parser, constructor, h… | `h3AllLow63`, `h3DigitShift`, `h3IsPentagonBaseCell`, `h3HexDigitVal`, `h3HexChar` |
| `handle-thing` | npm:handle-thing | - | Wrap any duplex stream as a libuv-style socket handle with intrusive request queue, readS… | `HandleOptions`, `Handle`, `init`, `create`, `deinit` |
| `has-value` | npm:has-value | - | Returns true if a nested property value exists on an object, false if empty (1:1 port of… | `isObject`, `hasValue`, `hasValueSegments` |
| `has-values` | npm:has-values | - | Returns true if any values exist, false if empty | `has`, `hasValue` |
| `hickory-net` | crates.io:hickory-net | - | Hickory DNS networking library: UDP, TCP, DoT (TLS), DoH (HTTP/2 & HTTP/3), DoQ (QUIC), m… | `DnsClient`, `init`, `withTimeoutMs`, `enableEdns`, `enableDnssec` |
| `hosted-git-info` | npm:hosted-git-info | - | Zero-heap parser & URL formatter for GitHub, GitLab, and Bitbucket shorthands, SSH, and H… | `HostedGitInfo`, `invalid`, `formatHttps`, `formatSsh`, `formatBrowse` |
| `hostile` | npm:hostile | `etc-hosts`, `hostsfile` | Zero-allocation POSIX/Windows /etc/hosts parser, case-insensitive forward/family/reverse… | `HostEntry`, `empty`, `HostsTable`, `entryAt`, `isBlank` |
| `hot-shots` | npm:hot-shots | `cadence`, `node-statsd`, `statsd` | Zero-heap StatsD and DogStatsD UDP metric packet encoder/decoder supporting Counter, Timi… | `StatsdMetric`, `isValidMetricName`, `isValidTags`, `appendByte`, `appendSlice` |
| `hpack.js` | npm:hpack.js | - | RFC 7541 HTTP/2 HPACK header compression encoder, decoder, static & dynamic table, and Hu… | `stringify`, `toArray`, `bytesEqual`, `entrySize`, `StaticEntry` |
| `hstr` | crates.io:hstr | - | High-performance interned string Atom, Wtf8Atom, and AtomStore with inline SSO (up to 7 b… | `std` |
| `htmlescape` | crates.io:htmlescape | - | HTML entity encoding (minimal & attribute) and decoding (252 named + decimal/hex entities… | `encodeMinimalW`, `encodeMinimal`, `encodeAttributeW`, `encodeAttribute`, `DecodeErrKind` |
| `http` | crates.io:http | `httparse`, `hyper`, `reqwest` | Zero-allocation HTTP Method, StatusCode, Version, and HeaderName core types (crates.io ht… | `parseMethod`, `methodAsStr`, `isSafeMethod`, `isIdempotentMethod`, `parseHttpVersion` |
| `http-content-range` | crates.io:http-content-range | - | Zero-allocation RFC 9110 HTTP Content-Range header parser and formatter (clean-room MIT i… | `ContentRangeKind`, `ContentRange`, `isValid`, `rangeLen`, `hcrParseU64` |
| `http-deceiver` | npm:http-deceiver | - | HTTP/1.1 request & response header/chunk packet emitter and parser deceiver | `methodToCode`, `codeToMethod`, `HeaderPair`, `DeceiverOptions`, `RequestInfo` |
| `http-errors` | npm:http-errors | `problem-details`, `rfc9457` | Zero-allocation HTTP 4xx/5xx error constructors and RFC 9457 application/problem+json ser… | `HttpError`, `withInstance`, `withExpose`, `withCode`, `statusTitle` |
| `http-parser-js` | npm:http-parser-js | - | A pure JS HTTP parser for node (npm http-parser-js@0.5.10 1:1 port in pure CP) | `methodIndex`, `methodName`, `ParserType`, `ParserState`, `parseErrorCode` |
| `http-serde` | crates.io:http-serde | - | Serialize and deserialize types from the http package (HeaderMap, StatusCode, Method, Uri… | `SerdeErrorKind`, `SerResult`, `success`, `fail`, `DeResult` |
| `http-signature` | npm:http-signature | - | Joyent HTTP Signature header parser, signer, and HMAC/signature verifier | `HashAlgo`, `KeyAlgo`, `AlgorithmSpec`, `formatLower`, `formatUpper` |
| `http-types` | crates.io:http-types | - | Common types for HTTP operations: Request, Response, StatusCode, Method, Version, Headers… | `ErrorKind`, `HttpError`, `none`, `fromStr`, `init` |
| `http2-wrapper` | npm:http2-wrapper | - | HTTP2 requests using the familiar HTTP API with Agent session pooling, ALPN auto-negotiat… | `ErrorCode`, `ErrorInfo`, `codeName`, `deinit`, `formatInvalidProtocolError` |
| `httpdate` | crates.io:httpdate, npm:http-date | `http-date`, `retry-after` | Zero-allocation RFC 9110 Section 5.6.7 HTTP-date parser (IMF-fixdate, RFC 850, asctime) a… | `Ordering`, `Error`, `new`, `message`, `SystemTime` |
| `httpmock` | crates.io:httpmock | - | HTTP mocking library for testing HTTP-based services with expressive When/Then fluent API… | `NodeKind`, `regexIsMatch`, `escapeRegex`, `Method`, `HttpMockBytes` |
| `humanize-url` | npm:humanize-url | - | Zero-allocation URL humanizer stripping protocol, www., and trailing slash (npm humanize… | `isProtocolRelative`, `extractScheme`, `stripProtocol`, `stripWww`, `stripTrailingSlash` |
| `hyperlocal` | crates.io:hyperlocal | - | HTTP client and server bindings for Unix domain sockets — pure CP port of crates.io/hyper… | `HyperUri`, `parse`, `deinit`, `schemeStr`, `host` |
| `idempotency-key` | npm:idempotency-key | `express-idempotency` | Zero-allocation IETF Idempotency-Key HTTP header parser, validator, RFC 8941 formatter, a… | `idempIsOws`, `idempTrimOws`, `idempIsVisibleAscii`, `idempIsHex`, `isValidKey` |
| `ident_case` | crates.io:ident_case, npm:lodash.camelcase | `case-conv` | Zero-heap case conversion engine supporting camelCase, PascalCase, snake_case, kebab-case… | `RenameRule`, `toLowerCase`, `toUpperCase`, `toCamelCase`, `toPascalCase` |
| `idna` | crates.io:idna, npm:tr46 | `idna_adapter` | Zero-allocation UTS #46 Internationalized Domain Names (IDNA domainToAscii / domainToUnic… | `Errors`, `new`, `fromCode`, `ErrorDisplay`, `description` |
| `if-addrs` | crates.io:if-addrs | - | Return IP, netmask, prefix length, broadcast, MAC address, operational status, and change… | - |
| `impl-codec` | crates.io:impl-codec | - | Parity SCALE codec serialization support for fixed-width uint and fixed hash types in CP… | `UintCodec`, `FixedHashCodec` |
| `impl-more` | crates.io:impl-more | - | Concise, declarative trait implementation macros: AsRef, AsMut, Deref, DerefMut, From, Di… | `GenericParam`, `lifetime`, `typeParam`, `constParam`, `formatDecl` |
| `impl-serde` | crates.io:impl-serde | - | Hex serde serialization and deserialization for fixed-size uint and byte arrays in pure C… | `LengthSpec`, `exact`, `between`, `matches`, `HexDecodeErrorDetail` |
| `impl-trait-for-tuples` | cp-native | - | Attribute macro engine to implement traits for tuples in full-automatic and semi-automati… | `implForTuplesFull`, `implForTuplesSemi` |
| `inferno` | crates.io:inferno | - | Port of parts of the flamegraph toolkit to pure CP — stack collapsers, differential folde… | `CowStr`, `borrowed`, `fromOwned`, `deinit`, `LineReader` |
| `inflections` | crates.io:inflections | - | String case & inflection transformations (camelCase, PascalCase, snake_case, kebab-case… | `Inflect`, `of`, `toUpperCase`, `isUpperCase`, `toLowerCase` |
| `interpolate-name` | cp-native | - | Procedural macro expanders for #[interpolate_name] and #[interpolate_test] (CP port of cr… | `isIdentChar`, `ParsedFnHeader`, `parseFnAttrsAndName`, `fnName`, `PartitionedAttrs` |
| `interpolator` | crates.io:interpolator | - | Runtime format string interpolator supporting named/positional arguments, std::fmt format… | `Trait`, `ParseErrorKind`, `ParseError`, `formatSpecUnclosed`, `expectedToken` |
| `invariant` | npm:invariant | - | A way to provide descriptive errors in development but generic errors in production with… | `Violation`, `deinit`, `setProduction`, `isProduction`, `formatMessage` |
| `io-extras` | crates.io:io-extras | - | File/socket grip abstractions, RawReadable/RawWriteable, BorrowedReadable/BorrowedWriteab… | - |
| `io-uring` | crates.io:io-uring | - | Low-level Linux io_uring submission/completion ring interface, 65 typed opcode builders… | `IoUringSqe`, `zeroed`, `IoUringSqe128`, `IoUringCqe`, `new` |
| `ip-regex` | npm:ip-regex | - | Regular expression for matching IP addresses | `Options`, `bnd`, `ipPattern`, `v4Pattern`, `v6Pattern` |
| `ipaddr.js` | npm:ip-address, npm:ipaddr.js | - | Zero-allocation IPv4 & IPv6 parser, RFC 5952 formatter, CIDR matcher, IPv4-mapped IPv6 co… | `ipaHexVal`, `ipaMask32`, `ipaMask16`, `ipaWriteU8Dec`, `ipaWriteU16Hex` |
| `ipnet` | crates.io:ipnet, npm:ip-range-check | `ipnetwork` | Zero-heap pure-CP IPv4/CIDR subnet calculation engine (parse, format, masks, containment… | `Ipv4Addr`, `new`, `fromBits`, `unspecified`, `localhost` |
| `iri-string` | crates.io:iri-string | `fluent-uri` | Zero-allocation RFC 3986 / RFC 3987 URI/IRI parser, dot-segment remover, and relative ref… | `IriParts`, `invalidIri`, `isAsciiAlpha`, `isSchemeChar`, `parseIri` |
| `is-unicode-supported` | npm:is-unicode-supported | - | Zero-allocation pure-logic terminal Unicode support detector (npm is-unicode-supported v2… | `EnvInfo`, `posix`, `posixWithTerm`, `linuxConsole`, `windows` |
| `is-url` | npm:is-url | - | Check whether a string is a URL | `isWordByte`, `isAsciiWhitespace`, `isLocalhostPortOrQueryChar`, `extractAfterProtocol`, `isLocalhostDomain` |
| `is-windows` | npm:is-windows | - | Returns true if the platform is windows (npm is-windows@1.0.2 1:1 port in pure CP) | `hostPlatform`, `isWindowsPlatform`, `isMsysOrCygwin`, `isWindowsEnv`, `isWindows` |
| `is-wsl` | crates.io:is-wsl | - | Detect if the process is running inside Windows Subsystem for Linux (WSL) | `containsMicrosoft`, `getOsRelease`, `procVersionIncludesMicrosoft`, `isWslFrom`, `isWsl` |
| `istextorbinary` | npm:istextorbinary, crates.io:content_inspector | `isbinaryfile` | Zero-allocation WHATWG MIME Sniffing Standard binary/text detector and HTML/XML/JSON/SVG… | `msToLower`, `msIsSpace`, `msIsTagTerminator`, `msStartsWithIgnoreCase`, `msMatchTag` |
| `joycon` | npm:joycon | - | Load config files upward from a working directory with caching, custom loaders, and packa… | `Loader`, `matches`, `JoyConOptions`, `NormalizedOptions`, `deinit` |
| `js-cookie` | npm:js-cookie | - | RFC 6265 cookie parser, serializer, and jar with attributes & percent-encoding converter… | `CookieAttributes`, `defaultAttrs`, `empty`, `merge`, `CookieConverter` |
| `jsc-safe-url` | npm:jsc-safe-url | - | Convert between normal URLs and JavaScriptCore-safe query-free URLs in pure CP (1:1 port… | `ParsedUri`, `rfc3986Parse`, `isJscSafeUrl`, `toNormalUrl`, `toJscSafeUrl` |
| `jsep` | npm:jsep | - | Tiny JavaScript expression parser (pure CP 1:1 port of npm jsep) | `BiopInfo`, `Jsep`, `init`, `version`, `toString` |
| `kasuari` | crates.io:kasuari | - | Cassowary incremental linear constraint solving algorithm in pure CP (crates.io/kasuari 1… | `variable`, `term`, `constantExpr`, `varExpr`, `eqConst` |
| `kebabcase-keys` | npm:kebabcase-keys | - | Zero-heap object key converter to kebab-case with exclude list, batch conversion, and nes… | `kebabcaseString`, `isKebabCase`, `kebabcaseKeys`, `kebabcaseKeysAll`, `kebabcaseEntries` |
| `keyring` | crates.io:keyring | - | All-in-One Cross-Platform Keyring for CP (1:1 port of crates.io/keyring) | `KeyringError`, `ErrorDetail`, `StoreConfig`, `CredentialStore`, `Entry` |
| `konst` | crates.io:konst | - | Const equivalents of std functions: cmp, parsing, string, slice, array, range, iter, opti… | `ArrayBuilderU8`, `new`, `len`, `capacity`, `isEmpty` |
| `kstring` | crates.io:kstring | - | Key String: optimized for map keys (KString, KStringCow, KStringRef, StackString, backend… | `kstringRefToOwned`, `kstringToCow` |
| `kuler` | npm:kuler | - | Color your terminal using CSS/hex color codes — 1:1 port of npm/kuler | `Kuler`, `init`, `hex`, `rgb`, `ansi` |
| `kysely` | npm:kysely | - | Type-safe SQL query builder for CP (npm kysely@0.29.9 pure-CP port) | `SqlValueKind`, `SqlField`, `SqlValue`, `nil`, `fromBool` |
| `lab` | crates.io:lab | - | Tools for converting RGB colors to CIE L*a*b* and LCh color spaces with portable 8-lane S… | `Lab`, `init`, `fromRgb`, `fromRgbNormalized`, `fromRgba` |
| `light-my-request` | npm:light-my-request | - | Fake HTTP injection library for testing Node/Fastify-style HTTP dispatchers without openi… | `QueryParam`, `init`, `ParsedUrl`, `deinit`, `hostHeader` |
| `linkify-it` | npm:linkify-it | - | Links recognition library with full Unicode support (linkify-it 1:1 port in pure CP) | `LinkifyOptions`, `Match`, `deinit`, `SchemaKind`, `SchemaEntry` |
| `linkme` | crates.io:linkme | - | Safe cross-crate distributed slice registration (`DistributedSlice`) in pure CP (1:1 port… | `DistributedSlice`, `SliceIterator`, `StaticDistributedSlice`, `LinkedSectionView`, `SectionMeta` |
| `local-ip-address` | crates.io:local-ip-address | - | Retrieve local machine IPv4/IPv6 addresses, broadcast IP, and network interface tables vi… | `selectLocalIpv4`, `selectLocalIpv6`, `selectBroadcastIpv4`, `list_afinet_netifas_info`, `list_afinet_netifas` |
| `local-waker` | crates.io:local-waker | - | Thread-local task wakeup synchronization primitive — pure CP port of crates.io/local-waker | `Waker`, `init`, `noop`, `wake`, `wakeByRef` |
| `lodash.clonedeep` | npm:lodash.clonedeep | - | The lodash method _.cloneDeep exported as a module (deep structural cloning across primit… | `cloneDeep`, `cloneDeepWith`, `clone`, `cloneWithFlags`, `mapToArray` |
| `lodash.defaults` | npm:lodash.defaults | - | The lodash method _.defaults exported as a module (assigns own and inherited enumerable s… | `assignValue`, `assignInDefaults`, `copyObject`, `defaultsAssigner`, `findKeySlice` |
| `lodash.flatten` | npm:lodash.flatten | - | The lodash method _.flatten exported as a module (baseFlatten, isFlattenable, array-like… | `ArrayLikeObj`, `length`, `sliceEql`, `objectToString`, `isLength` |
| `lodash.get` | npm:lodash.get | - | The lodash method _.get exported as a module | `ValueKind`, `ObjectEntry`, `Value`, `undef`, `nullVal` |
| `lodash.groupby` | npm:lodash.groupby | - | The lodash method _.groupBy exported as a module (supports function, property path, match… | `GroupEntry`, `GroupResult`, `init`, `deinit`, `append` |
| `lodash.isequal` | npm:lodash.isequal | - | The lodash method _.isEqual exported as a module (deep structural equality across primiti… | `isEqual`, `isEqualWith`, `isMatch`, `isEqualUnordered`, `keys` |
| `lodash.isfunction` | npm:lodash.isfunction | - | The lodash method _.isFunction exported as a module | `JsValueKind`, `JsValue`, `undef`, `nullVal`, `boolean` |
| `lodash.isundefined` | npm:lodash.isundefined | - | The lodash method _.isUndefined exported as a module (npm/lodash.isundefined@3.0.1) | `JsValue`, `isUndefined`, `isUndefinedOpt`, `isDefined` |
| `lodash.memoize` | npm:lodash.memoize | - | The lodash method _.memoize exported as a module (Hash, ListCache, MapCache, pluggable Ca… | `MemoizeStats`, `total`, `hitRate`, `MemoizedFn`, `init` |
| `lodash.mergewith` | npm:lodash.mergewith | - | The Lodash method _.mergeWith exported as a module (deep recursive object/array/buffer/ty… | `JsTag`, `getTagString`, `isTypedArrayTag`, `JsRegExp`, `init` |
| `lodash.snakecase` | npm:lodash.snakecase | - | The lodash method _.snakeCase exported as a module | `CharClass`, `isComboMark`, `isApostrophe`, `isUnicodeSpace`, `isBreakCodepoint` |
| `lodash.sortby` | npm:lodash.sortby | - | The lodash method _.sortBy exported as a module (stable multi-criteria sorting with funct… | `JsTag`, `getTagString`, `isTypedArrayTag`, `JsRegExp`, `init` |
| `lodash.truncate` | npm:lodash.truncate | - | The lodash method _.truncate exported as a module | `SeparatorKind`, `Separator`, `none`, `fromString`, `fromRegex` |
| `lodash.union` | npm:lodash.union | - | The lodash method _.union exported as a module (SameValueZero ordered union with Hash, Li… | `unionValues`, `unionArrays`, `unionSlices`, `union2`, `union3` |
| `lodash.uniq` | npm:lodash.uniq | - | The lodash method _.uniq exported as a module (SameValueZero deduplication with Hash, Lis… | `baseFindIndex`, `strictIndexOf`, `baseIndexOf`, `arrayIncludes`, `arrayIncludesWith` |
| `lower-case` | npm:lower-case | - | Transform into a lower cased string with Unicode SpecialCasing locale support (npm lower… | `SupportedLocale`, `eqlIgnoreCaseAscii`, `resolveLocale`, `isSupportedLocale`, `toLowerCodepoint` |
| `lsp-types` | crates.io:lsp-types | - | Types for interaction with a language server, using VSCode's Language Server Protocol (1… | `Uri`, `parse`, `fromStr`, `fromUnchecked`, `validate` |
| `lz-string` | npm:lz-string | - | Zero-heap LZW byte/string compression with Base64 and URI-safe encoding for CP (clean-roo… | `lzsHash`, `lzsClearTable`, `lzsFind`, `lzsInsert`, `compressBytes` |
| `mac-address` | crates.io:mac_address | `mac_address` | Cross-platform MAC address retrieval, parsing, formatting, and interface iteration — pure… | `macAddressErrorMessage`, `macParseErrorMessage`, `MacFormat`, `hexVal`, `parseHexByte` |
| `macaddr` | crates.io:macaddr | - | Zero-heap pure-CP IEEE 802 MAC-48/EUI-48 (MacAddr6) and EUI-64 (MacAddr8) hardware addres… | `macParseHexByte`, `MacAddr6`, `new`, `fromArray`, `nil` |
| `magnet-url` | crates.io:magnet-url | `magnet-uri` | Zero-heap BitTorrent Magnet URI (BEP-9 / BEP-53 btih & btmh) parser, tracker extractor, a… | `MagnetLink`, `startsWithIgnoreCase`, `isHexStr`, `isBase32Str`, `parsePositiveI64` |
| `mailto-link` | npm:mailto-link, crates.io:mailto | `geo-uri`, `mailto` | Zero-allocation RFC 6068 mailto: URI parser, recipient counter, email checker, and percen… | `MailtoUri`, `invalidMailto`, `mailtoIsSpace`, `trimSlice`, `parseMailto` |
| `malloc-buf` | crates.io:malloc_buf | `malloc_buf` | Structs for handling malloc'd memory passed to CP — 1:1 port of crates.io/malloc_buf | `Utf8ErrorInfo`, `validUpTo`, `errorLen`, `validateUtf8`, `cStrLen` |
| `map-obj` | npm:map-obj | - | Zero-heap fixed-pool object key-value map/filter/transform utility with skip sentinel and… | `ObjEntry`, `MapObjResult`, `empty`, `push`, `get` |
| `match-token` | cp-native | - | HTML5 tree-builder match_token!() macro parser, validator, and Rust match expander (CP po… | `TagKind`, `Tag`, `eql`, `isWildcard`, `LhsKind` |
| `matchit` | crates.io:matchit | `axum-router`, `radix-router` | Zero-allocation URL router with static, named (:id / {id}), and catch-all (*rest / {*rest… | `writeByte`, `writeSlice`, `writeBytes`, `bytesEq`, `bytesEndsWith` |
| `mathjs` | npm:mathjs | `expr-eval` | Zero-allocation mathematical expression parser & evaluator (npm mathjs parity) composing… | `mjStrEq`, `mjCopyBuf`, `mjIsSpace`, `mjIsDigit`, `mjIsIdentStart` |
| `mdurl` | npm:mdurl | - | URL utilities for markdown-it: percent encode, decode, parse, and format (npm mdurl 1:1 p… | `isAsciiAlphaNum`, `isHexDigit`, `hexVal`, `toLowerAscii`, `isWhitespace` |
| `media-typer` | npm:media-typer | `mediatype`, `mime-type` | Zero-heap RFC 6838 HTTP media type parser, validator, and formatter (clean-room port of n… | `MediaType`, `validate`, `isValid`, `hasSuffix`, `formatTo` |
| `mediatype` | crates.io:mediatype | - | Zero-allocation RFC 9110 / RFC 6838 HTTP Media Type (MIME) parser, structured suffix extr… | `MediaType`, `mtToLower`, `mtIsOws`, `mtTrimOws`, `mtEqIgnoreCase` |
| `memfd` | crates.io:memfd | - | Linux memfd_create and file sealing library in pure CP (1:1 port of crates.io/memfd) | `MemfdError`, `ErrorKind`, `ErrorInfo`, `FileSeal`, `SealsHashSet` |
| `methods` | npm:methods | - | HTTP methods supported by RFC 9110 / WebDAV with safe/idempotent/cacheable predicates (cl… | `HTTP_METHOD_COUNT`, `METHODS`, `METHODS_UPPER`, `hmCmpLower`, `findMethodIndex` |
| `metro-transform-plugins` | npm:metro-transform-plugins | - | Metro bundler AST transform plugins: constant folding, inline platform/DEV, import/export… | `ValueKind`, `ConstValue`, `undefinedVal`, `nullVal`, `boolVal` |
| `metro-transform-worker` | npm:metro-transform-worker | - | Metro bundler JS/JSON/Asset transform worker with dependency collection, wrapping, minifi… | `DynamicDepsBehavior`, `LineCountInfo`, `countLines`, `TerminatedMapResult`, `countLinesAndTerminateMap` |
| `mimalloc` | crates.io:mimalloc | - | High-performance Mimalloc-style GlobalAlloc interface, aligned allocation, and heap stats… | `AllocStats`, `MiMalloc`, `init`, `default`, `recordAlloc` |
| `mime-types` | npm:mrmime, npm:mime-types | - | Zero-heap MIME type, file extension, charset, Content-Type, and compressibility resolver… | `MimeParts`, `mtypIsTokenChar`, `mtypEndsWithIgnoreCase`, `mtypIsValidToken`, `mtypExtractExt` |
| `mime_guess` | crates.io:mime_guess | `mime-guess` | Zero-allocation file path and extension MIME type guesser for CP (clean-room MIT, inspire… | `mgsStartsWith`, `mgsHasPathSep`, `mgsIsCompressibleMime`, `extractExt`, `getExtForMime` |
| `minipass-fetch` | npm:minipass-fetch | - | Minipass-based Fetch API implementation with Headers, Request, Response, Body, Blob, data… | `isRedirect`, `acceptsEncoding`, `hexVal`, `decodePercent`, `fetchDataUri` |
| `miow` | crates.io:miow | - | Zero-overhead I/O Completion Ports (IOCP), Overlapped I/O, Named Pipes, and async TCP/UDP… | `Guid`, `eql`, `MiowErrorKind`, `MiowError`, `ok` |
| `mlly` | npm:mlly | - | Missing ECMAScript module utilities: ESM/CJS syntax detection, static/dynamic import & ex… | - |
| `mongodb-connection-string-url` | npm:mongodb-connection-string-url, crates.io:mongodb | `mongodb` | Zero-allocation MongoDB connection string (mongodb:// & mongodb+srv://) parser, option ex… | `MongoHost`, `MongoUri`, `muStartsWithIgnoreCase`, `muParsePort`, `muWrite` |
| `monostate` | crates.io:monostate | - | Zero-sized singleton typed constant markers (MustBe, MustBeBool, MustBeChar, MustBeInt, M… | `utf8LeadByteLen`, `utf8CodepointCount`, `isPrintableAscii`, `isTagIdent`, `AlphabetByte` |
| `more-asserts` | crates.io:more-asserts | - | Comparison, range, float, slice, and debug assertions with detailed failure diagnostics… | `assertGt`, `assertGtMsg`, `assertGe`, `assertGeMsg`, `assertLt` |
| `morgan` | npm:morgan | - | Zero-heap HTTP access log template formatter supporting Morgan tiny/dev/short/common/comb… | `mrgIsTokenChar`, `mrgWriteByte`, `mrgWriteOrDash`, `mrgWriteResponseTime`, `HttpLogEvent` |
| `motion` | npm:motion | - | A simple and powerful animation library for DOM, React, Three.js, and WebGPU (1:1 port of… | `MotionEntry`, `MotionValue`, `init`, `get`, `set` |
| `mqttbytes` | crates.io:mqttbytes | `mqtt-packet`, `rumqttc` | Zero-heap OASIS MQTT v3.1.1 binary control packet encoder/decoder with 1..4-byte Remainin… | `MqttHeader`, `MqttPublish`, `makeHeaderStatus`, `makePublishStatus`, `encodeRemainingLen` |
| `muda` | crates.io:muda | - | Cross-platform native menu bar and context menu library with keyboard accelerators, prede… | `describeMudaError`, `MenuCounter`, `init`, `next`, `MenuId` |
| `multer` | npm:multer | - | Zero-heap pure CP multipart/form-data boundary extractor and upload policy validator (cle… | `MulterLimits`, `defaults`, `UploadedFile`, `extractMultipartBoundary`, `MulterValidator` |
| `multiaddr` | crates.io:multiaddr | - | libp2p/IPFS self-describing network Multiaddr binary & string codec (Protocol, Multiaddr… | `ProtocolIter`, `init`, `next`, `Multiaddr`, `empty` |
| `multimap` | crates.io:multimap | `multi-map` | Zero-allocation insertion-ordered one-to-many string multimap (capacity 128) for HTTP hea… | `strEq`, `hashStringWithSeed`, `hashI64WithSeed`, `MultiEntry`, `MultiEntryI64` |
| `multipart` | crates.io:multipart | `multer-rs` | Zero-heap RFC 7578 multipart/form-data streaming reader, writer, and boundary extractor b… | `MultipartPart`, `mpartIsSpace`, `mpartMatchAt`, `mpartIsBoundaryAt`, `mpartFindFirstBoundary` |
| `multiversion-no-op` | crates.io:multiversion_no_op | `multiversion_no_op` | No-op multiversion target dispatcher stub in pure CP (1:1 port of crates.io/multiversion_… | `TargetSpec`, `portable`, `dispatch`, `multiversion`, `selectedTarget` |
| `naga` | crates.io:naga | - | Shader translation and validation infrastructure (WGSL, GLSL, SPIR-V, HLSL, MSL) — 1:1 po… | `NonMaxU32`, `new`, `newUnchecked`, `fromUsize`, `get` |
| `napi-build-utils` | npm:napi-build-utils | - | Utilities for N-API native addon build version detection, package support checks, and bes… | `PrebuildTarget`, `LogCollector`, `init`, `deinit`, `warn` |
| `nb` | crates.io:nb | - | Minimal and reusable non-blocking I/O layer — 1:1 port of crates.io/nb | `Infallible`, `NbErrorKind`, `NbError`, `from`, `other` |
| `negotiator` | npm:negotiator | `accept-language`, `accepts` | Zero-heap RFC 7231 HTTP content negotiation for Accept, Accept-Encoding, Accept-Language… | `QualitySpec`, `negIsWs`, `negTrim`, `parseQValue`, `parseWeightedList` |
| `neli` | crates.io:neli | - | Type-safe Netlink library for Linux: Nlmsghdr, Genlmsghdr, RTNetlink (Ifinfomsg/Ifaddrmsg… | `nlmsgAlign`, `nlaAlign`, `alignPadding`, `Buffer`, `init` |
| `net2` | crates.io:net2 | - | Extensions to standard networking types with fine-grained TCP/UDP builders and POSIX sock… | `rcErr`, `errnoFromRc`, `mapErrno`, `int2bool`, `int2usize` |
| `netlink-packet-core` | crates.io:netlink-packet-core | - | Linux Netlink binary packet codec: NetlinkHeader, NetlinkBuffer, NetlinkMessage, NetlinkP… | `nlmsgAlign`, `nlaAlign`, `NetlinkFlags`, `empty`, `fromBits` |
| `netlink-packet-route` | crates.io:netlink-packet-route | - | Linux RTNetlink binary packet codec: RouteNetlinkMessage, LinkMessage (with Bridge/Bond/V… | `RouteWireBuf`, `init`, `deinit`, `len`, `asSlice` |
| `netlink-proto` | crates.io:netlink-proto | - | Asynchronous Netlink protocol state machine, framed datagram codec, connection handle, an… | `ConnectionBundle`, `fromSocket`, `newConnection` |
| `netmask` | npm:netmask | - | Parse and lookup IP network blocks | `long2ip`, `ParsedNum`, `parseNum`, `ip2long`, `parseHexGroup` |
| `no-case` | npm:no-case | - | Transform a string into a lower cased string with spaces between words (npm no-case 1:1 p… | `Options`, `isLowerCodepoint`, `isUpperCodepoint`, `isDigitCodepoint`, `isLetterCodepoint` |
| `no-std-compat` | crates.io:no-std-compat | - | no_std compatibility prelude and core/alloc module re-exports in pure CP (1:1 port of cra… | `Vec`, `String`, `init`, `from`, `deinit` |
| `no-std-io2` | crates.io:no_std_io2 | `no_std_io2` | no_std-compatible core::io primitives (Error, ErrorKind, Cursor, BufReader, BufWriter, Li… | - |
| `no-std-net` | crates.io:no-std-net | - | IPv4, IPv6, and SocketAddr types, RFC 5952 formatter, parser, and binary/text codec (1:1… | `Ipv4Addr`, `localhost`, `unspecified`, `broadcast`, `init` |
| `nodrop` | crates.io:nodrop | - | A wrapper type to inhibit drop (destructor) with Flagged and Union variants — 1:1 port of… | `FlagState`, `typeNeedsDrop`, `NoDrop`, `new`, `isAlive` |
| `normalize-url` | npm:normalize-url | - | Zero-allocation URL normalization utility (npm normalize-url parity) composing prepend-ht… | `NormalizeUrlOptions`, `NurlSegment`, `defaultNormalizeUrlOptions`, `nurlWriteByte`, `nurlWriteLower` |
| `npm` | npm:npm | - | A package manager for JavaScript (100% pure CP port of npm/npm@12.2.3) | `TinyStr`, `from`, `set`, `append`, `appendByte` |
| `nullthrows` | npm:nullthrows | - | Assert that an optional value is non-null, returning the unwrapped value or an error | `NullError`, `init`, `nullthrows`, `nullthrowsWithMessage`, `nullthrowsStr` |
| `num-modular` | crates.io:num-modular | - | Efficient integer division and modular arithmetic (Montgomery, Barrett, Mersenne, Proth… | `VanillaIntU8`, `VanillaIntU16`, `VanillaIntU32`, `VanillaIntU64`, `VanillaIntU128` |
| `num-traits` | crates.io:num-traits | - | Zero-heap overflow-safe numeric operations and bit manipulation primitives: checked/satur… | `FloatErrorKind`, `ParseFloatError`, `description`, `IntErrorKind`, `ParseIntError` |
| `oauth4webapi` | npm:oauth4webapi | - | OpenID Certified OAuth 2 / OpenID Connect client library | `OAuthErrorDetail`, `WwwAuthenticateParam`, `WwwAuthenticateChallenge`, `deinit`, `getParam` |
| `object-inspect` | npm:object-inspect, npm:loupe | - | Zero-heap debug value inspector and string/bytes/number pretty-formatter with escape and… | `InspectOptions`, `defaultInspectOptions`, `inspectString`, `inspectBool`, `inspectInt` |
| `object-is` | npm:object-is | - | ES2015-compliant shim for Object.is - differentiates between -0 and +0 (npm object-is 1:1… | `numberIsNaN`, `numberIsNaN32`, `isF64`, `isF32`, `isI64` |
| `ofetch` | npm:ofetch | - | A better fetch API with automatic JSON parsing, baseURL/query resolution, hooks, and retr… | `ResponseType`, `HeaderEntry`, `QueryEntry`, `HeadersMap`, `init` |
| `oneshot` | crates.io:oneshot | - | Single-use SPSC oneshot channel with lock-free atomic state machine, Futex parking, and t… | `ChannelPair`, `AsyncChannelPair`, `channel`, `channelWith`, `asyncChannel` |
| `onig` | crates.io:onig | - | Pure-CP Oniguruma-compatible regular expression engine (Regex, Region, Captures, Syntax… | `RegexOptions`, `empty`, `fromBits`, `contains`, `with` |
| `openid-client` | npm:openid-client | - | OpenID Certified Relying Party (RP, Client) implementation for CP built on oauth4webapi | `OAuthErrorDetail`, `AuthorizationServer`, `ProtectedResourceMetadata`, `Client`, `HttpHeader` |
| `os-info` | crates.io:os_info | `os_info` | Detect operating system type, version, edition, codename, bitness, and architecture in pu… | `get` |
| `ouroboros` | cp-native | - | Safe self-referencing struct runtime (AliasableBox, SelfCell) and #[self_referencing] bor… | `AliasableBox`, `SelfCell`, `BorrowEdge`, `shared`, `mutable` |
| `outvariant` | npm:outvariant | - | Type-safe implementation of invariant with positionals (npm outvariant 1:1 port in pure C… | `isObjectTagString`, `formatJsonString`, `positionalAsString`, `positionalAsNumber`, `positionalAsJson` |
| `p-cancelable` | npm:p-cancelable | - | Create a promise that can be canceled — pure CP port of sindresorhus/p-cancelable | `PromiseState`, `PCancelable` |
| `p-defer` | npm:p-defer | - | Create a deferred state container in pure CP (1:1 port of sindresorhus/p-defer) | `Deferred` |
| `p-event` | npm:p-event | - | Promisify an event by waiting for it to be emitted with filter, rejection events, multiAr… | `PEventError`, `TimeoutError`, `EventPayload`, `fromSingle`, `fromMulti` |
| `p-finally` | npm:p-finally | - | Cleanup combinator helper for result/error paths — pure CP port of sindresorhus/p-finally | `pFinally`, `pFinallyCtx` |
| `p-try` | npm:p-try | - | Zero-heap structured sync/async execution outcome wrapper preventing escaping errors, wit… | `TryOutcome`, `okInt`, `okStr`, `err`, `isOk` |
| `pac-resolver` | npm:pac-resolver | - | Generates a PAC (Proxy Auto-Config) resolver with all standard PAC helper functions | `isGMT`, `PacDateTime`, `fromUnixSeconds`, `now`, `valueInRange` |
| `packageurl-js` | npm:packageurl-js, crates.io:packageurl | `purl` | Zero-allocation Package URL (PURL) parser, validator, qualifier lookup, and canonical ser… | `Purl`, `invalidPurl`, `purlIsSpace`, `isValidType`, `trimSlashes` |
| `papergrid` | crates.io:papergrid | - | A library for generating text-based tables with full support for borders, spans, alignmen… | `ANSIStr`, `init`, `empty`, `default`, `withReset` |
| `parity-scale-codec` | crates.io:parity-scale-codec | - | SCALE - Simple Concatenating Aggregated Little Endians — 1:1 port of crates.io/parity-sca… | `ScaleError`, `fromStr`, `description`, `rootCause`, `chain` |
| `parse-srcset` | npm:parse-srcset | - | WHATWG HTML srcset attribute parser in pure CP (1:1 port of albell/parse-srcset) | `SrcsetCandidate`, `isSpace`, `isValidNonNegativeInteger`, `isValidFloatingPoint`, `stripTrailingCommas` |
| `parseley` | npm:parseley | - | CSS selectors parser, serializer, normalizer, and specificity comparator — 1:1 port of np… | `AttrMatcher`, `AttrModifier`, `CombinatorKind`, `UniversalSelector`, `TagSelector` |
| `parseurl` | npm:parseurl | - | Zero-allocation high-speed HTTP request URL pathname/query zero-copy splitter and path sa… | `purlIsAlpha`, `purlIsSchemeChar`, `purlHexVal`, `purlFindOriginEnd`, `ParsedRequestUrl` |
| `path-case` | npm:path-case | - | Transform into a lower case string with slashes between words (npm path-case 1:1 port in… | `pathCase`, `pathCaseWithOptions` |
| `path-to-regexp` | npm:path-to-regexp | `radix3`, `url-pattern` | Zero-heap Express/Router URL path template matching, parameter extraction, and reverse ro… | `ptrStrEq`, `ptrSegEq`, `ptrTrimSlashes`, `ptrFindSegEnd`, `ptrSkipSlashes` |
| `pear` | crates.io:pear | - | Fast, ergonomic parser combinator library with Cursor/Text/TextFile inputs, mark/rewind b… | - |
| `percent-encoding` | crates.io:percent-encoding | `form_urlencoded` | Pure CP zero-allocation WHATWG URL Standard percent-encoding and decoding (Rust percent-e… | `hasStdSupport`, `hasAllocSupport`, `peBuildHexLut`, `peFindByte`, `peFindPctOrPlus` |
| `pg-connection-string` | npm:pg-connection-string, crates.io:tokio-postgres | `postgres`, `postgres-uri` | Zero-heap PostgreSQL connection string parser and URI builder supporting both postgresql… | `PgConfig`, `makeInvalid`, `isWs`, `parsePortStrict`, `isValidSslMode` |
| `pollster` | crates.io:pollster | - | Synchronously block the thread until a future completes (1:1 port of crates.io/pollster) | `Poll`, `Signal`, `init`, `wakeByRef`, `wake` |
| `polycool` | crates.io:polycool | - | Numerical polynomial root-finding (Quadratic, Cubic, Quartic, Quintic..Degree-9 & PolyDyn… | `differentSigns`, `isFiniteF64`, `isNan`, `nanF64`, `absF64` |
| `portable-pty` | crates.io:portable-pty | - | Cross platform pty interface: PtySize, CommandBuilder, UnixPtySystem, ConPtySystem, and S… | `PtySize`, `defaultSize`, `init`, `withPixels`, `cellCount` |
| `pprof` | crates.io:pprof | - | CPU profiler with set-associative HashCounter/Collector, UnresolvedFrames/Frames, PerfMap… | - |
| `prepend-http` | npm:prepend-http | - | Zero-allocation utility to prepend https:// or http:// to humanized URLs (npm prepend-htt… | `phtIsSchemeChar`, `isProtocolRelative`, `hasScheme`, `prependHttp` |
| `presser` | crates.io:presser | - | Utilities to safely copy typed data and slices into raw, possibly-uninitialized aligned m… | `LayoutError`, `Layout`, `fromSizeAlign`, `ofType`, `forSlice` |
| `procfs` | crates.io:procfs | - | Linux /proc filesystem interface and parsers in pure CP — 1:1 port of crates.io/procfs | `bootTimeSecs`, `currentSystemInfo`, `version` |
| `protobuf-support` | crates.io:protobuf-support | - | Supporting code for protobuf (lexer, tokenizer, text format escaping, JSON field naming… | `jsonName`, `escapeBytesTo`, `quoteBytesTo`, `escapeBytes`, `quoteBytes` |
| `proxy-addr` | npm:proxy-addr | - | Pure CP zero-allocation reverse-proxy client IP resolver and trusted proxy chain validato… | `IpSpan`, `PaIpv4`, `PaIpv6Info`, `paTrimBounds`, `paStripV4Mapped` |
| `proxy-from-env` | npm:proxy-from-env | - | Zero-allocation HTTP_PROXY / HTTPS_PROXY / ALL_PROXY / NO_PROXY URL routing and wildcard… | `ProxyEnv`, `empty`, `pfeEndsWithIgnoreCase`, `PfeParsedUrl`, `pfeParseUrl` |
| `psl` | npm:psl | - | Domain name parser based on the Public Suffix List (psl 1:1 port in pure CP) | `PslErrorCode`, `errorMessage`, `PslRule`, `fromRaw`, `toAsciiLower` |
| `psl-types` | crates.io:psl-types | - | Common types for the public suffix implementation crates (List, Suffix, Domain, Type, Inf… | `Ordering`, `Type`, `typeOptEq`, `stripDot`, `endsWithDot` |
| `pumpify` | npm:pumpify | - | Combine an ordered pipeline of transform streams into a single duplex stream with cork/un… | `PumpifyOptions`, `Pumpify`, `init`, `obj`, `deinit` |
| `pvtsutils` | npm:pvtsutils | - | Typed-array, BufferSource, hex, base64, base64url, UTF-8 and UTF-16 converter utilities.… | `BufferSource`, `fromBuffer`, `fromView`, `BufferSourceConverter`, `isArrayBuffer` |
| `pvutils` | npm:pvutils | - | PKI/ASN.1 byte, hex, base64, UTC date, two's complement and buffer utilities. (npm pvutil… | `ParamEntry`, `BufferCheckState`, `getUTCDate`, `getParametersValue`, `bufferToHexCodes` |
| `qoi` | crates.io:qoi | - | Fast pure-CP encoder and decoder for the QOI (Quite Okay Image) format — 1:1 port of crat… | `QoiErrorKind`, `QoiError`, `ok`, `invalidMagic`, `invalidChannels` |
| `qs` | npm:qs | `query-string`, `serde_qs` | Zero-allocation query string parser and serializer with nested brackets, dot notation, ar… | `QsParseOptions`, `QsPathSegment`, `QsEntry`, `isUnreserved`, `needsDecode` |
| `querystring` | npm:querystring | - | Zero-allocation URL query string parser, stringifier & parameter extractor (Node.js query… | `QueryEntry`, `qstFindByte`, `qstNeedsDecode`, `qstHasSlashBefore`, `escapeQuery` |
| `querystringify` | npm:querystringify, crates.io:urlencoding | `percent-encode`, `url-search-params` | Zero-allocation WHATWG application/x-www-form-urlencoded parser, serializer, and percent… | `isFormSafe`, `encodedSize`, `percentEncode`, `decodedSize`, `percentDecode` |
| `quinn-proto` | crates.io:quinn-proto, crates.io:quinn | `quic-varint`, `quinn-udp` | Pure CP zero-allocation RFC 9000 QUIC variable-length integer codec and Long Header parse… | `QuicVarint`, `QuicLongHeader`, `encodedLen`, `encodeVarint`, `decodeVarint` |
| `quote-use` | crates.io:quote-use | - | Rewrite quoted Rust token streams with # use imports and core/std prelude qualification… | `PreludeMode`, `UseImport`, `init`, `parseUseDirective`, `expandQuoteUse` |
| `r2d2` | crates.io:r2d2 | - | A generic, thread-safe connection pool (Pool, Builder, PooledConnection, State, Config, E… | `PoolError`, `Error`, `timedOut`, `fromKind`, `description` |
| `rancor` | crates.io:rancor | - | Zero-cost scalable error handling for rkyv: Failure, Panic, BoxedError, Strategy, Source… | `Error` |
| `range-parser` | npm:range-parser | - | Zero-heap RFC 7233 HTTP Range header parser with suffix ranges and interval combining (cl… | `ByteRange`, `RangeResult`, `parseRange`, `rangeByteLength` |
| `rav1e` | crates.io:rav1e | - | The fastest and safest AV1 video encoder: EncoderConfig, Context, Frame/Plane, Intra Pred… | `ChromaSampling`, `ChromaSamplePosition`, `PixelRange`, `Tune`, `FrameType` |
| `raw-body` | npm:raw-body | - | Zero-allocation HTTP request body byte-limit enforcer, Content-Length verifier, streaming… | `rwbIsCont`, `rwbUnitMultiplier`, `isValidUtf8`, `parseByteLimit`, `RawBodyOptions` |
| `rayon-cond` | crates.io:rayon-cond | - | Experimental iterator wrapper that is conditionally parallel or serial with a unified Ray… | `ExecMode`, `Ordering`, `Either`, `EnumerateItem`, `Pair` |
| `rc9` | npm:rc9 | - | Read/Write config couldn't be easier! (npm rc9 1:1 port in pure CP) | `FlattenOptions`, `UnflattenOptions`, `RCOptions`, `ResolvedRCOptions`, `RcEntry` |
| `reborrow` | crates.io:reborrow | - | Emulate explicit reborrowing for generalized reference types (Ref, RefMut, OptRef, OptRef… | `Ref`, `RefMut`, `OptRef`, `OptRefMut`, `SliceRef` |
| `recharts-scale` | npm:recharts-scale | - | Wilkinson extended nice-number tick scale generator (getNiceTickValues, getTickValues, ge… | `Interval`, `StepResult`, `pow10`, `cleanDecimal`, `dAdd` |
| `rechoir` | npm:rechoir | - | Prepare a runtime environment to require files with different extensions. (npm rechoir 1… | `LoaderConfig`, `fromName`, `ExtensionMap`, `Attempt`, `PrepareStatus` |
| `recursive` | crates.io:recursive | - | Stack-safe recursive execution helpers and atomic stack-size thresholds in pure CP (1:1 p… | `setMinimumStackSize`, `getMinimumStackSize`, `setStackAllocationSize`, `getStackAllocationSize`, `resetDefaults` |
| `referencing` | crates.io:referencing | - | An implementation-agnostic JSON Schema reference resolution library — 1:1 port of crates.… | `UriErrorKind`, `UriError`, `parse`, `parseReference`, `resolve` |
| `registry-auth-token` | npm:registry-auth-token | - | Get the auth token set for an npm registry from .npmrc configuration (Basic/Bearer/legacy… | `AuthType`, `KvEntry`, `AuthToken`, `deinit`, `AuthOptions` |
| `registry-url` | npm:registry-url | - | Get the set npm registry URL for a package scope from .npmrc or environment variables (re… | `normalize`, `registryUrl` |
| `regress` | crates.io:regress | - | ECMAScript (JavaScript) regular expression engine in pure CP with full Unicode 16 propert… | - |
| `relateurl` | npm:relateurl | - | Minify URLs by converting them from absolute to relative (pure CP 1:1 port of npm relateu… | `RelateUrl`, `init`, `deinit`, `relate`, `relateFrom` |
| `relative-path` | crates.io:relative-path | - | Portable platform-independent relative path manipulation, normalization, joining, and res… | `rpIsSep`, `RelPath`, `empty`, `fromStr`, `len` |
| `remove-markdown` | npm:remove-markdown | `markdown-to-txt`, `strip-markdown` | Zero-allocation Markdown to plain-text stripper and excerpt generator (remove-markdown… | `StripOptions`, `defaults`, `isAsciiPunct`, `pushByte`, `pushTextByte` |
| `requires-port` | npm:requires-port | - | Zero-heap checker determining whether a port number is non-default for a given URL protoc… | `rptNormalizeProtocol`, `defaultPortForProtocol`, `requiresPort` |
| `resolve-pkg-maps` | npm:resolve-pkg-maps | - | Zero-heap package.json exports subpath wildcard and condition resolver | `ExportRule`, `rpmEq`, `rpmFindStar`, `rpmHasParentTraversal`, `rpmConditionRank` |
| `resolve.exports` | npm:resolve.exports | - | Correct, general-purpose, and configurable package.json exports, imports, and legacy reso… | `ResolveOptions`, `LegacyBrowserMode`, `LegacyOptions`, `LegacyKind`, `LegacyResult` |
| `responselike` | npm:responselike | - | A response-like object for mocking an HTTP response stream | `HeaderInput`, `HeaderEntry`, `ResponseOptions`, `Response`, `init` |
| `rfd` | crates.io:rfd | - | Rusty File Dialogs: cross-platform native file open/save/folder & message dialogs for Win… | `describeRfdError`, `RawWindowKind`, `RawWindowHandle`, `none`, `win32` |
| `rlp` | crates.io:rlp | - | Ethereum Recursive Length Prefix (RLP) binary encoder and decoder — pure CP port of crate… | `encodeBytes`, `encodeString`, `encodeBool`, `encodeUint`, `encodeU64` |
| `robust` | crates.io:robust | - | Jonathan Richard Shewchuk's adaptive-precision floating-point predicates for computationa… | `Coord`, `new`, `fromF32`, `Coord3D`, `F2` |
| `robust-predicates` | npm:robust-predicates | - | Fast robust adaptive-precision geometric predicates (orient2d, orient3d, incircle, insphe… | `fabs`, `FinPair`, `finadd`, `sum`, `sumThree` |
| `rou3` | npm:rou3 | - | Lightweight and fast radix-tree HTTP router (npm rou3 1:1 port in pure CP) | `RouteComparison`, `SegmentKind`, `FindOptions`, `ParamEntry`, `RouteParams` |
| `rustls-pki-types` | crates.io:rustls-pki-types | - | Zero-allocation TLS/PKI core types (DnsName, ServerName, UnixTime, PEM object detection &… | `pkiIsDnsChar`, `pkiEqIgnoreCase`, `pkiClassifyPemLabel`, `pkiParseIpv4Slice`, `pkiParseIpv6Slice` |
| `rustls-webpki` | crates.io:rustls-webpki | `webpki` | Pure CP zero-allocation WebPKI X.509 certificate verification engine (RFC 6125 DNS hostna… | `X509TimeResult`, `fail`, `wpkiAsciiLower`, `wpkiIsAsciiAlphaNum`, `wpkiIsValidDnsLabelBytes` |
| `rw` | npm:rw | - | Now stdin and stdout are files (sync/callback file & stream reader/writer with dash suppo… | `Encoding`, `Decoder`, `init`, `deinit`, `push` |
| `ryu-js` | crates.io:ryu-js | - | Fast ECMAScript-compliant floating-point to decimal string conversion (Ryū algorithm, Buf… | `isNonfiniteF32`, `formatNonfiniteF32`, `isNonfiniteF64`, `formatNonfiniteF64`, `Buffer` |
| `scratch` | crates.io:scratch | - | Compile-time / build-time temporary scratch directory shareable by multiple packages — 1… | `ScratchError`, `getEnvSlice`, `resolveBaseDir`, `createDirBestEffort`, `ensureDirTree` |
| `sea-bae` | cp-native | - | #[derive(FromAttributes)] attribute parser codegen and runtime key-value/switch parser (C… | `FieldSpec`, `named`, `StructSpec`, `toSnakeCase`, `extractOptionInnerType` |
| `seccompiler` | crates.io:seccompiler | - | Linux seccomp-BPF policy compiler supporting TargetArch (x86_64, aarch64, riscv64), full… | - |
| `select-hose` | npm:select-hose | - | Select protocol handler by inspecting initial bytes on a socket stream | `FilterDecision`, `pending`, `select`, `fail`, `HoseSocket` |
| `send` | npm:send | - | Zero-heap pure CP static file transfer planner with traversal protection, dotfiles policy… | `sndStrEq`, `sndIsWs`, `sndTrimWs`, `sndHasMaliciousPath`, `sndContainsDotfile` |
| `send-wrapper` | crates.io:send_wrapper | `send_wrapper` | Thread-ID checked SendWrapper(T) for moving non-Send types across threads safely — 1:1 po… | `currentThreadId`, `invalidDeref`, `invalidPoll`, `invalidDrop`, `invalidTaken` |
| `sentry` | crates.io:sentry | - | Sentry SDK for capturing events, transactions, sessions, envelopes, rate-limiting, and mu… | `Scheme`, `DsnError`, `Auth`, `toHeaderString`, `DsnParseResult` |
| `serde-aux` | crates.io:serde-aux | - | Serde field & container deserialization helpers (deserializeNumberFromString, deserialize… | `SerdeAuxErrorKind`, `SerdeAuxError`, `ok`, `invalidType`, `invalidNumber` |
| `serde-big-array` | crates.io:serde-big-array | - | Fixed-size big array [N]T serialization/deserialization & Array(N, T) wrapper for CP — pu… | `BigArrayError`, `PartiallyInitialized`, `writeJsonElement`, `decodeJsonElement`, `BigArray` |
| `serde-plain` | crates.io:serde_plain | `serde_plain` | Plain text serializer and deserializer for primitives, enums, optionals, and newtypes (to… | `ErrorKind`, `Serializer`, `new`, `serializeBool`, `serializeU8` |
| `serde_qs` | crates.io:serde_qs | - | Zero-allocation nested bracket query string parser & serializer (crates.io serde_qs v0.13… | `QsPair`, `QsPath`, `sqsKeyEncodeSet`, `parseKeyPath`, `parseQs` |
| `serdect` | crates.io:serdect | - | Constant-time hex/binary serialization helpers for arrays and slices (reusing base16ct) —… | `Ordering`, `zeroizeBytes`, `cmpByteSlices`, `hashByteSlice`, `BufferSerializer` |
| `seroval` | npm:seroval | - | Stringify and binary-serialize JS values with cycles, TypedArrays, Maps, Sets, Errors, St… | `isFeatureEnabled`, `SerovalConstant`, `constantToString`, `constantFromTag`, `SerovalNodeType` |
| `serve-static` | npm:serve-static | - | Zero-heap HTTP static file request resolver, dotfile policy evaluator, Cache-Control buil… | `ServeStaticOptions`, `defaultOpts`, `StaticResolution`, `sstPush`, `sstIsGetOrHead` |
| `server-only` | npm:server-only | - | Marker module to prevent importing server-only modules in client components (ported from… | `assertServerOnly`, `isServerOnlyGuard` |
| `set-cookie-parser` | npm:set-cookie-parser | - | Zero-allocation RFC 6265 Set-Cookie HTTP header parser and splitter | `ParsedCookie`, `scpStripQuotes`, `parseSetCookie`, `splitCookiesCount`, `splitCookiesGet` |
| `simd-cesu8` | crates.io:simd_cesu8 | `cesu8`, `simd_cesu8` | SIMD-accelerated CESU-8 and Java Modified UTF-8 (MUTF-8) encoder, decoder, and validator… | `DecodingError`, `message`, `toString`, `debugName`, `CowKind` |
| `similar-asserts` | crates.io:similar-asserts | - | Enhanced assertion diffing using similar and ANSI styling with structured Debug and Serde… | `DiffConfig`, `default`, `TruncateResult`, `truncateStr`, `trailingNewline` |
| `simple-concat` | npm:simple-concat | - | Super-minimalist version of concat-stream. Less than 15 lines! (npm simple-concat 1:1 por… | `ConcatOutcome`, `deinit`, `isOk`, `isErr`, `concatChunks` |
| `simple-get` | npm:simple-get | - | Lightweight HTTP request option normalizer, redirect policy engine, and method helpers (m… | `Header`, `RequestOptions`, `NormalizedRequest`, `deinit`, `getHeader` |
| `simple-swizzle` | npm:simple-swizzle | - | Simply swizzle your arguments (npm simple-swizzle 1:1 port in pure CP) | `isArrayish`, `swizzle`, `Wrapped`, `wrap` |
| `skrifa` | crates.io:skrifa | - | Metadata reader, glyph metrics, variation space, color glyph painter (COLRv0/COLRv1), bit… | `Tag`, `defaultTag`, `new`, `read`, `newChecked` |
| `smart-default` | cp-native | - | Custom derive for SmartDefault generating impl Default with #[default = ...] field and en… | `ConversionStrategy`, `DefaultAttrKind`, `DefaultAttr`, `marker`, `nameValue` |
| `snakecase-keys` | npm:snakecase-keys | - | Zero-heap object key converter to snake_case with exclude list and fixed key buffer pool… | `SnakecaseKeysResult`, `empty`, `len`, `get`, `pushRaw` |
| `socket.io` | npm:socket.io | - | Socket.IO v4 server: Server, Namespace, ParentNamespace, Socket, Client, BroadcastOperato… | `isSocketReservedEvent`, `isNamespaceReservedEvent`, `Handshake`, `init`, `deinit` |
| `socket.io-adapter` | npm:socket.io-adapter | - | Default Socket.IO in-memory Adapter, SessionAwareAdapter (connection state recovery), Clu… | `yeastCharValue`, `yeastEncode`, `yeastDecode`, `YeastGenerator`, `init` |
| `socket.io-parser` | npm:socket.io-parser | - | socket.io protocol parser (npm socket.io-parser 1:1 port in pure CP) | `isReservedEvent`, `PayloadEntry`, `writeJsonString`, `writeJsonValue`, `isBinary` |
| `soketto` | crates.io:soketto | - | RFC 6455 WebSocket handshake, framing codec, masking, permessage-deflate negotiation, and… | `ParsingStatus` |
| `spiffe` | crates.io:spiffe | - | Zero-allocation CNCF SPIFFE ID (spiffe://<trust-domain>/<path>) parser, strict security v… | `SpiffeId`, `sidEqBytes`, `sidIsTrustDomainChar`, `sidIsPathSegmentChar`, `isValidTrustDomain` |
| `split-on-first` | npm:split-on-first | - | Split a string on the first occurrence of a given separator (pure CP 1:1 port of npm spli… | `SplitPair`, `splitOnFirst`, `splitOnFirstRegex` |
| `spm-precompiled` | crates.io:spm_precompiled | `spm_precompiled` | SentencePiece precompiled double-array trie Unicode normalizer (Precompiled, DoubleArray… | `PrecompiledError`, `unitHasLeaf`, `unitValue`, `unitLabel`, `unitOffset` |
| `sprintf-js` | npm:sprintf-js | - | Zero-allocation C-style sprintf formatting engine supporting %s/%d/%i/%u/%x/%X/%o/%b/%f/%… | `FmtArgKind`, `FmtArg`, `int`, `uint`, `float` |
| `srvx` | npm:srvx | - | Universal Server with multi-runtime adapters (Node, Bun, Deno, Cloudflare, Bunny, AWS Lam… | `RuntimeKind`, `runtimeName`, `HeaderPair`, `ServerHeaders`, `deinit` |
| `sse-stream` | crates.io:sse-stream | - | WHATWG Server-Sent Events (SSE) streaming parser, encoder, and keep-alive body — 1:1 port… | `bodyErrorFromEncode`, `Sse`, `default`, `deinit`, `clone` |
| `ssh-key` | crates.io:ssh-key, npm:sshpk | `openssh-keys`, `ssh2-streams` | Zero-heap OpenSSH public key (ssh-ed25519, ssh-rsa, ecdsa-sha2-*, sk-ssh-*) authorized_ke… | `SshPublicKey`, `isHspace`, `identifyAlgorithm`, `isValidBase64`, `parsePublicKey` |
| `stack-trace` | npm:stack-trace | - | Get v8 stack traces as an array of CallSite objects (npm stack-trace 1:1 port in pure CP) | `ErrorLike`, `CallSiteProperties`, `CallSite`, `init`, `getThis` |
| `stackframe` | npm:stackframe | - | JS Object representation of a stack frame (npm stackframe 1:1 port in pure CP) | `isNumberString`, `capitalize`, `StackFrameOptions`, `ParsedStackFrame`, `deinit` |
| `standardwebhooks` | npm:standardwebhooks, crates.io:standardwebhooks | `svix` | Zero-allocation Stripe, GitHub (X-Hub-Signature-256), and Standard Webhooks signature par… | `StripeSig`, `parseNonNegI64`, `parseStripeHeader`, `parseGitHubSig256`, `parseStandardWebhookSig` |
| `statrs` | crates.io:statrs | - | Zero-heap descriptive statistics, probability distributions (Normal, Exponential, Poisson… | `LinearFit`, `statAbs`, `statSqrt`, `statExp`, `statGcdU64` |
| `stemmer` | npm:stemmer, crates.io:rust-stemmers | `porter-stemmer`, `stem` | Zero-allocation Martin Porter (1980) English Stemmer (Steps 1a-5b) in pure CP | `isConsonant`, `measurePrefix`, `measure`, `containsVowel`, `endsDoubleConsonant` |
| `stomp` | crates.io:stomp | `@stomp/stompjs`, `stompjs` | Zero-allocation STOMP 1.2 messaging protocol frame encoder, decoder, and header escaper i… | `StompHeader`, `StompFrame`, `empty`, `escapeHeader`, `unescapeHeader` |
| `str-stack` | crates.io:str_stack | `str_stack` | A string allocation library for allocating many small strings and destroying them together | `SizeHint`, `Iter`, `clone`, `next`, `nextBack` |
| `strict-num` | crates.io:strict-num | - | Collection of bounded finite numeric types (FiniteF32/64, PositiveF32/64, NonZeroPositive… | `Ordering`, `isFiniteF32`, `isFiniteF64`, `f32ToBits`, `f64ToBits` |
| `strict-uri-encode` | npm:strict-uri-encode | - | A stricter URI encode adhering to RFC 3986 (pure CP 1:1 port of npm strict-uri-encode) | `strictUriEncodeToBuf`, `strictUriEncode` |
| `string-enum` | cp-native | - | Derive as_str(), FromStr, Display, Debug, and serde Serialize/Deserialize for string-back… | `StringVariant`, `init`, `withAliases`, `matches`, `StringEnumSpec` |
| `string-interner` | crates.io:string-interner | - | High-performance string interner with StringBackend, BufferBackend, and BucketBackend — 1… | `BufferStringInterner`, `BucketStringInterner`, `BucketStringInternerU16`, `StringInternerU16` |
| `strip-ansi` | npm:strip-ansi, crates.io:strip-ansi-escapes | `ansi-regex`, `strip-ansi-escapes`, `visible-length` | Zero-heap ECMA-48 / ANSI terminal escape sequence stripper (CSI, OSC, 2-byte ESC) and vis… | `strippedLen`, `stripAnsi`, `visibleAsciiCount` |
| `strip-bom` | npm:strip-bom, npm:strip-bom-buf | `bom-strip`, `strip-bom-buf` | Pure CP zero-allocation UTF-8/UTF-16/UTF-32 BOM detection, zero-copy stripping and idempo… | `BomInfo`, `detectBom`, `hasUtf8Bom`, `stripUtf8Bom`, `stripAnyBomOffset` |
| `strip-bom-string` | npm:strip-bom-string | - | Strip a UTF-8 byte order mark (BOM) from a string | `stripBomString`, `stripBomOptional`, `hasBomString` |
| `strip-final-newline` | npm:strip-final-newline | `trim-newline` | Zero-copy final LF/CRLF newline stripper and normalizer matching npm strip-final-newline… | `stripFinalNewline`, `stripAllTrailingNewlines`, `hasFinalNewline`, `hasFinalCrlf`, `ensureFinalNewline` |
| `strip-indent` | npm:strip-indent, npm:min-indent | `min-indent` | Zero-allocation leading whitespace stripper (npm strip-indent + min-indent parity) | `siIsIndentChar`, `siCopyRange`, `minIndent`, `stripIndentBy`, `stripIndent` |
| `strip-json-comments` | npm:strip-json-comments | `comment-json` | Zero-allocation JSONC comment and trailing-comma stripper with line/column-preserving whi… | `StripOptions`, `isTrailingComma`, `stripComments`, `stripJsonc`, `stripCompact` |
| `strip-literal` | npm:strip-literal | - | Strip comments and string literals from JavaScript code | `TokenType`, `Token`, `StripLiteralOptions`, `StripLiteralDetailedResult`, `deinit` |
| `strum` | crates.io:strum | - | Zero-heap enum variant string registry, case-insensitive parser, discriminant lookup, and… | `EnumVariant`, `stmStrEq`, `EnumRegistry`, `new`, `variantCount` |
| `stubs` | npm:stubs | - | Stub methods on objects | `Stub`, `init`, `invoke`, `reset`, `recordedCalls` |
| `supports-color` | npm:supports-color | `colorette` | Zero-allocation terminal color capability detection (supports-color v9 parity) powered by… | `ColorSupport`, `TerminalEnv`, `empty`, `tty`, `scContainsIgnoreCase` |
| `supports-hyperlinks` | crates.io:supports-hyperlinks | - | Detects whether a terminal supports rendering hyperlinks — 1:1 port of crates.io/supports… | `Stream`, `HyperlinkEnv`, `fromProcess`, `getEnv`, `supportsHyperlinksWithEnv` |
| `supports-unicode` | crates.io:supports-unicode | - | Detects whether a terminal supports unicode | `Stream`, `getEnv`, `envEq`, `endsWithIgnoreCase`, `isATty` |
| `sval` | crates.io:sval | - | Structured, streaming values serialization framework with tags, labels, indexes, and defa… | `stream`, `streamComputed` |
| `sval-buffer` | crates.io:sval_buffer | `sval_buffer` | Value and fragment buffering support for sval with compact binary skip-list encoding (1:1… | `BufferErrorKind`, `BufferError`, `unsupported`, `invalidValue`, `outsideContainer` |
| `sval-dynamic` | crates.io:sval_dynamic | `sval_dynamic` | Object-safe type-erased wrappers for sval::Stream and sval::Value (1:1 port of crates.io… | `eraseValue`, `eraseStream`, `streamDynamic` |
| `sval-ref` | crates.io:sval_ref | `sval_ref` | A variant of sval::Value for types that store borrowed references internally (1:1 port of… | - |
| `sval-serde` | crates.io:sval_serde | `sval_serde` | Bidirectional bridge between sval::Value and serde::Serialize (1:1 port of crates.io/sval… | `toSerialize`, `toValue`, `serializeToLog`, `streamToTokenBuf`, `roundtripSerdeViaSval` |
| `swr` | npm:swr | - | Stale-While-Revalidate data fetching cache, deduping, optimistic mutation, infinite pagin… | `appendJsonQuoted`, `stableHashInto`, `stableHash`, `serializeKey`, `serializeStringPair` |
| `symbolic-common` | crates.io:symbolic-common | - | Common types, path utilities, instruction heuristics, ByteView, SelfCell, and SourceLink… | `Endianness`, `CpuFamily`, `Arch`, `Language`, `NameMangling` |
| `symbolic-demangle` | crates.io:symbolic-demangle | - | Demangling support for C++ (Itanium & MSVC), Rust (legacy & v0), Swift, and ObjC symbols… | `DemangleOptions`, `complete`, `nameOnly`, `withReturnType`, `withParameters` |
| `sys-info` | crates.io:sys-info | - | Cross-platform system information (OS, CPU, memory, load average, disk, hostname, boottim… | `LoadAvg`, `init`, `isOverloaded`, `formatAlloc`, `MemInfo` |
| `sys-locale` | crates.io:sys-locale | - | Obtain the current system or application BCP 47 locale(s) across Unix, Apple, Windows, An… | `getLocales`, `getLocale`, `getLocaleOr` |
| `system-deps` | crates.io:system-deps | - | Discover and configure system dependencies from Cargo.toml metadata using pkg-config, env… | `TomlKind`, `TomlError`, `create`, `deinit`, `formatAlloc` |
| `tabbable` | npm:tabbable | - | Find all tabbable and focusable DOM elements (CP port of focus-trap/tabbable) | `DisplayCheck`, `TabbableOptions`, `getTabIndex`, `getSortOrderTabIndex`, `isInput` |
| `textwrap` | npm:wrap-ansi, crates.io:textwrap | `strip-indent`, `word-wrap` | Zero-allocation text wrapping, ANSI-aware display width, CJK wide-char breaking, indent/d… | `WrapOptions`, `defaults`, `withWidth`, `DecodedChar`, `WrapCursor` |
| `thousands` | crates.io:thousands | - | Numeric thousands separator formatter (Separable, Policies, SeparatorPolicy, comma/dot/sp… | `DigitSpan`, `lenNotMatching`, `MatchResult`, `lenAndCountMatching`, `findSpan` |
| `thread-id` | crates.io:thread-id | - | Get a unique thread ID — 1:1 port of crates.io/thread-id | `ThreadIdBackend`, `activeBackend`, `get`, `getInternal`, `getAtomicFallback` |
| `tiny-http` | crates.io:tiny_http | `tiny_http` | Low-level HTTP/1.1 server library with keep-alive, chunked transfer encoding, request/res… | `HTTPVersion`, `init`, `http10`, `http11`, `parse` |
| `tiny-warning` | npm:tiny-warning | - | Lightweight warning helper for CP (port of alexreardon/tiny-warning) | `setProduction`, `isProduction`, `warningCount`, `lastWarning`, `resetWarnings` |
| `tls-codec` | crates.io:tls_codec | `tls_codec` | TLS and QUIC variable-length serialization and deserialization codec (RFC 8446 / RFC 9000… | `eql`, `formatTlsError`, `DecodedPair`, `TlsResult`, `TlsBytesResult` |
| `to-buffer` | npm:to-buffer | - | Convert a string, byte slice, numeric array, or view into an owned byte buffer with encod… | `Encoding`, `BufferView`, `hexVal`, `fromString`, `fromNumberArray` |
| `token-types` | npm:token-types | - | Typed binary token readers and writers (INT8..64, UINT8..64, Float16/32/64/80 LE/BE, Stri… | `decodeFloat80`, `encodeFloat80`, `IgnoreType`, `init`, `get` |
| `tonic` | crates.io:tonic, npm:@grpc/grpc-js | `grpc`, `grpc-codec` | Zero-allocation gRPC over HTTP/2 length-prefixed frame codec, 17 status codes, and grpc-t… | `statusName`, `isRetryableStatus`, `encodeFrame`, `decodeHeader`, `parseTimeoutMicros` |
| `touch` | npm:touch | - | POSIX touch(1) implementation in pure CP (touch, touchSync, ftouch, ftouchSync, force, no… | `TouchOptions`, `ResolvedTouchOptions`, `CliParseResult`, `deinit`, `currentTimeMs` |
| `tough-cookie` | npm:tough-cookie, crates.io:cookie_store | `cookiejar` | Zero-heap RFC 6265 HTTP Cookie, Set-Cookie parser, serializer, and domain/path matching j… | `Cookie`, `parseSetCookie`, `serializeSetCookie`, `getCookieHeaderValue`, `domainMatches` |
| `tower-http` | crates.io:tower-http | `tower-cors` | Zero-heap CORS origin matcher, wildcard subdomain check, and preflight method/header vali… | `findSchemeSep`, `isValidOrigin`, `matchOrigin`, `matchOriginList`, `isMethodAllowed` |
| `traverse` | npm:traverse | - | Traverse and transform objects by visiting every node on a recursive walk. (npm traverse… | `ValueTag`, `Entry`, `Value`, `makeNull`, `makeBool` |
| `tree-sitter-language` | crates.io:tree-sitter-language | - | The Tree-sitter LanguageFn type for grammar crates in pure CP (1:1 port of crates.io/tree… | `LanguageFn`, `fromRaw`, `intoRaw`, `call`, `eql` |
| `trough` | npm:trough | `unified`, `zwitch` | Zero-heap middleware pipeline engine and tag router in pure CP (covers unified & zwitch) | `StageOutcome`, `TagRoute`, `trghStrEq`, `trghIdentity`, `stageOk` |
| `trust-dns-proto` | crates.io:trust-dns-proto | - | Trust-DNS protocol library in pure CP: RFC 1035 wire & master-file codecs, full RR/DNSSEC… | `ProtoErrorKind`, `DecodeErrorKind`, `DnsSecErrorKind`, `LexerErrorKind`, `ParseErrorKind` |
| `trust-dns-resolver` | crates.io:trust-dns-resolver | - | Trust-DNS stub resolver in pure CP: /etc/hosts & /etc/resolv.conf parsing, positive/negat… | `ResolveErrorKind`, `NoRecordsFoundData`, `init`, `deinit`, `clone` |
| `trybuild` | crates.io:trybuild | - | Test harness for ui tests of compiler diagnostics with stderr normalization, diff renderi… | `TrybuildErrorKind`, `errorKindDefaultMessage`, `errorKindCode`, `TrybuildError`, `new` |
| `ts-morph` | npm:ts-morph | - | TypeScript compiler wrapper for static analysis and code manipulation (1:1 port of npm/ts… | `SyntaxKind`, `ModifierFlags`, `NodeFlags`, `TokenFlags`, `ScriptKind` |
| `type-is` | npm:type-is | `media-typer` | Zero-heap HTTP Content-Type matcher supporting shorthands, wildcards (text/*), and struct… | `RequestHeaders`, `normalizeTypePattern`, `normalize`, `extractEssence`, `isValidContentType` |
| `type-map` | crates.io:type-map | - | A typesafe store which can store one value of each type — 1:1 port of crates.io/type-map | `typeIdOf`, `FxTypeIdContext`, `hash`, `eql`, `BoxedAny` |
| `typed-path` | crates.io:typed-path | - | Typed cross-platform paths (UnixPath, WindowsPath, Utf8TypedPath): prefix & component par… | `Utf8UnixPath`, `Utf8UnixPathBuf`, `Utf8UnixComponent`, `Utf8UnixComponents`, `Utf8WindowsPath` |
| `typed-query-selector` | npm:typed-query-selector | - | Typed CSS querySelector / querySelectorAll selector parser and DOM element interface reso… | `ElementInterface`, `ParsedSelector`, `tagNameToInterface`, `isCombinatorByte`, `isTagChar` |
| `typedarray-to-buffer` | npm:typedarray-to-buffer | - | Convert a typed array to a Buffer without a copy (npm typedarray-to-buffer 1:1 port in pu… | `TypedArrayView`, `typedarrayToBuffer`, `sliceToBuffer`, `constSliceToBuffer` |
| `typetag` | crates.io:typetag | - | Polymorphic trait-object tagged serialization and deserialization (externally, internally… | `TagFormatKind`, `TagConfig`, `externallyTagged`, `internallyTagged`, `internallyTaggedWithDefault` |
| `typify` | crates.io:typify | - | Convert JSON Schema documents into strongly-typed definitions via TypeSpace and import_ty… | `UnknownPolicy`, `TypeSpaceImpl`, `TypifyErrorKind`, `TypifyError`, `init` |
| `uc.micro` | npm:uc.micro | - | Micro subset of Unicode character category matchers Any, Cc, Cf, P, S, Z (npm uc.micro 1… | `CodepointRange`, `Category`, `inRanges`, `isAny`, `isCc` |
| `uds-windows` | crates.io:uds_windows | `uds_windows` | Unix Domain Sockets (AF_UNIX) for Windows: SocketAddr, UnixStream, UnixListener, Incoming… | `SocketAddr`, `unnamed`, `fromPath`, `fromAbstract`, `fromSockaddrUn` |
| `uint8array-extras` | npm:uint8array-extras | - | Useful utilities for working with Uint8Array byte slices (npm uint8array-extras 1:1 port… | `Uint8ArrayError`, `Base64Options`, `ByteSourceKind`, `ByteSource`, `isUint8Array` |
| `uname` | crates.io:uname | - | POSIX uname(2) system information wrapper (sysname, nodename, release, version, machine)… | `Info`, `new`, `fromUnameInfo`, `deinit`, `uname` |
| `uncased` | crates.io:uncased | - | Case-preserving, ASCII case-insensitive string types (UncasedStr, Uncased, AsUncased) — 1… | `Ordering`, `Hasher`, `finish`, `write`, `writeU8` |
| `unic-common` | crates.io:unic-common | - | UNIC — Common Utilities (UnicodeVersion, package metadata) — 1:1 port of crates.io/unic-c… | `Ordering`, `UnicodeVersion`, `init`, `default`, `fromU8Tuple` |
| `unic-langid` | crates.io:unic-langid | - | Unicode Language Identifier (BCP 47 / UTS #35) parser, canonicalizer, matcher, and charac… | `SubtagIter`, `init`, `peek`, `next`, `sortAndDedupVariants` |
| `unic-ucd-version` | crates.io:unic-ucd-version | - | UNIC — UCD — Version (Unicode Character Database version constant) — 1:1 port of crates.i… | `unicodeVersion`, `isAtLeast`, `compareVersion`, `isValidUnicodeVersion`, `matchesTuple` |
| `unicase` | crates.io:unicase | `case-insensitive` | Zero-heap Unicode & ASCII case-insensitive comparison, ordering, matching, and hashing (c… | `ucDecodeUtf8`, `ucEncodeUtf8`, `foldAsciiByte`, `foldCodepoint`, `caseFold` |
| `unique-names-generator` | npm:unique-names-generator | `human-id`, `names`, `petname` | Zero-allocation deterministic human-readable name generator for containers, sandboxes & s… | `splitmix64Next`, `adjectiveAt`, `adverbAt`, `nounAt`, `appendStr` |
| `unit-prefix` | crates.io:unit-prefix | `number_prefix` | Format numbers with SI decimal and IEC binary unit prefixes (NumberPrefix::decimal, Numbe… | `Prefix`, `prefixUpper`, `prefixCaps`, `prefixLower`, `prefixSymbol` |
| `unreachable` | crates.io:unreachable | - | An unreachable code optimization hint and unchecked unwrap helpers for optionals and resu… | `unreachableHint`, `unreachableUnchecked`, `UncheckedOptionExt`, `from`, `uncheckedUnwrap` |
| `unty` | crates.io:unty | - | Explicitly type and downcast generic values at compile time in CP (1:1 port of crates.io… | `UntyResult`, `typeEqual`, `typeName`, `typeId`, `unty` |
| `upath` | npm:upath | - | A drop-in replacement / proxy to Node.js path, replacing \ with / for all results & addin… | `ParsedPath`, `deinit`, `FormatInputPathObject`, `toUnix`, `isAbsolute` |
| `uriparse` | crates.io:uriparse | - | Strict RFC 3986 URI, URIReference, RelativeReference, Authority, Path, Query, Fragment, a… | `std` |
| `url` | crates.io:url | `whatwg-url` | Pure CP zero-allocation WHATWG URL Standard parser, normalizer, and relative URL resolver… | `defaultPortForScheme`, `WhatwgUrl`, `invalid`, `schemeStr`, `usernameStr` |
| `url-join` | npm:url-join | `join-url`, `urljoin` | Zero-allocation smart URL joiner, slash/dot-segment path normalizer, query merger, and tr… | `pushByte`, `isSchemeChar`, `schemePrefixLen`, `PartSplit`, `splitPart` |
| `url-parse` | npm:url-parse | - | Small footprint URL parser that works seamlessly across Node.js and browser environments… | `UrlPart`, `trimLeft`, `stripCrHtLf`, `isSpecial`, `isAlpha` |
| `url-template` | npm:url-template | `uri-templates`, `uritemplate` | Zero-allocation RFC 6570 URI Template (Levels 1-4) expander and validator | `TemplateVar`, `utIsAlpha`, `utIsDigit`, `utIsHex`, `utHexUpper` |
| `urlencoding` | crates.io:urlencoding | - | Zero-heap RFC 3986 percent-encoding and decoding in pure CP (modeled after Rust urlencodi… | `urlencHexUpper`, `urlencHexVal`, `isUnreserved`, `encodedLen`, `encodeBinary` |
| `urlpattern` | crates.io:urlpattern | - | WHATWG URLPattern parser, compiler, test & exec matching across protocol/username/passwor… | `UrlPatternOptions`, `defaultOpts`, `GroupEntry`, `deinit`, `UrlPatternComponentResult` |
| `use-isomorphic-layout-effect` | npm:use-isomorphic-layout-effect | - | useLayoutEffect that does not warn during server-side rendering (ported from npm/use-isom… | `DomEnvironment`, `browser`, `server`, `isBrowser`, `EffectKind` |
| `utf-types` | crates.io:utf_types | `utf_types` | Types for UTF-8 and UTF-16 code units and code unit sequences — 1:1 port of crates.io/utf… | `utf16ErrorMessage`, `TypedSurrogatePair`, `Bmp`, `is`, `newUnchecked` |
| `utoipa` | crates.io:utoipa | - | Auto-generated OpenAPI 3.1/3.2 documentation models, builders, traits, and JSON serializa… | `JsonWriter`, `init`, `initPretty`, `deinit`, `toOwnedSlice` |
| `utoipa-gen` | crates.io:utoipa-gen | - | OpenAPI 3.0/3.1 schema, parameter, response, path, and document generator with serde rule… | `TextBuf`, `new`, `deinit`, `clear`, `len` |
| `uuencode` | npm:uuencode, crates.io:uuencode | - | Zero-heap POSIX/Unix uuencode and uudecode codec supporting 45-byte lines, backtick/space… | `uuEncChar`, `uuDecVal`, `encodeLine`, `decodeLine`, `encode` |
| `v-frame` | crates.io:v_frame | `v_frame` | Video frame, plane, geometry, SIMD-aligned pixel storage, and chroma subsampling abstract… | `ChromaDimensions`, `eql`, `pixelCount`, `SubsampleRatio`, `isSubsampled` |
| `value-bag-serde1` | crates.io:value-bag-serde1 | - | Implementation detail for value-bag re-exporting serde1 ecosystem modules (1:1 port of cr… | `FEATURE_OWNED`, `FEATURE_JSON`, `FEATURE_TEST` |
| `value-bag-sval2` | crates.io:value-bag-sval2 | - | Implementation detail for value-bag re-exporting sval2 ecosystem crates (1:1 port of crat… | - |
| `vary` | npm:vary | - | Zero-heap RFC 9110 HTTP Vary header manipulation, deduplication, case-insensitive lookup… | `isWs`, `isTchar`, `isValidFieldName`, `isWildcard`, `hasField` |
| `vergen` | crates.io:vergen | - | Generate build-time cargo:rustc-env instructions for Build, Cargo, Rustc, and Sysinfo met… | `VergenKey`, `EnvPair`, `EnvStore`, `init`, `initWithProcessEnv` |
| `vfile-location` | npm:vfile-location | - | Convert between byte offsets and 1-based line/column positions in a document (npm vfile-l… | `Point`, `Location`, `init`, `deinit`, `lastIndex` |
| `virtue` | crates.io:virtue | - | A sinless derive-macro token parser and code generator in pure CP — 1:1 port of crates.io… | `VirtueErrorKind`, `VirtueError`, `invalidSyntax`, `expectedIdent`, `expectedPunct` |
| `vscode-languageserver` | npm:vscode-languageserver | - | VS Code Language Server implementation for CP (npm vscode-languageserver@11.0.2 pure-CP p… | `TextDocumentEventKind`, `TextDocumentChangeEvent`, `StoredDocument`, `deinit`, `TextDocuments` |
| `vscode-languageserver-protocol` | npm:vscode-languageserver-protocol | - | VS Code Language Server Protocol 3.18 message definitions, types, and JSON-RPC framing (n… | `MessageDirection`, `ParameterStructures`, `ProtocolMessageKind`, `RegistrationType`, `init` |
| `vscode-languageserver-textdocument` | npm:vscode-languageserver-textdocument | - | A simple text document implementation for LSP servers (npm vscode-languageserver-textdocu… | `Position`, `init`, `Range`, `TextEdit`, `TextDocumentContentChangeEvent` |
| `vscode-uri` | npm:vscode-uri | - | The URI implementation used by VS Code and its extensions (npm vscode-uri 1:1 port in pur… | `UriError`, `UriComponents`, `UriChange`, `UriJson`, `isSchemeChar` |
| `vte-generate-state-changes` | crates.io:vte_generate_state_changes | `vte_generate_state_changes` | VT500 state transition table generator and DSL parser in pure CP (1:1 port of crates.io/v… | `pack`, `unpackState`, `unpackAction`, `StateChangeRule`, `single` |
| `vtparse` | crates.io:vtparse | - | DEC ANSI / ECMA-48 virtual terminal escape sequence parser state machine with UTF-8 suppo… | `LookupResult`, `lookup`, `lookupEntry`, `lookupExit`, `DcsHookData` |
| `w3c-keyname` | npm:w3c-keyname | - | Get a KeyboardEvent.key-style string from a key event (npm w3c-keyname 1:1 port in pure C… | `KeyEvent`, `PlatformFlags`, `buildBaseTable`, `buildShiftTable`, `strEq` |
| `wasmprinter` | crates.io:wasmprinter | - | WebAssembly binary (Core Module & Component Model) to WAT text format disassembler and pr… | `printBytes`, `printBytesWithConfig` |
| `wat` | crates.io:wat | - | WebAssembly Text Format (WAT) detector, lexer, parser, and binary encoder in pure CP (1:1… | `Token`, `Lexer`, `init`, `skipTrivia`, `next` |
| `web-namespaces` | npm:web-namespaces | - | Map of W3C HTML, SVG, MathML, XML, XMLNS, and XLink web namespaces (npm web-namespaces 1… | `WebNamespaces`, `lookup`, `prefixForUri`, `isWebNamespace` |
| `websocket-driver` | npm:websocket-driver | - | Complete RFC 6455 (HyBi-13) and Hixie-75/76 WebSocket protocol handler with pluggable I/O… | - |
| `websocket-extensions` | npm:websocket-extensions | - | Generic extension manager for WebSocket connections (npm websocket-extensions@0.3.0 1:1 p… | `RingBuffer`, `init`, `deinit`, `clear`, `push` |
| `webview2-com` | crates.io:webview2-com | - | Microsoft Edge WebView2 COM bindings, PWSTR UTF-16 wrappers, EnvironmentOptions1..8, Cust… | `HResult`, `ok`, `fromCode`, `isOk`, `isErr` |
| `whatwg-mimetype` | npm:whatwg-mimetype | - | Zero-allocation WHATWG MIME Sniffing Standard MIMEType parser, parameter map, essence, an… | `MimeParam`, `wmimeIsHttpWs`, `wmimeIsTokenChar`, `wmimeEndsWithIgnoreCase`, `wmimePushLower` |
| `wide-align` | npm:wide-align | - | Unicode display-width aware left/center/right string alignment in pure CP (port of iarna… | `isSpace`, `trimLeft`, `trimRight`, `trimBoth`, `createPadding` |
| `wildmatch` | crates.io:wildmatch | - | Zero-heap linear-time wildcard (*, ?, custom wildcards & case-insensitive) pattern matche… | `wmByteEq`, `wmMatchCore`, `WildMatch`, `new`, `newWithWildcards` |
| `winsafe` | crates.io:winsafe | - | Safe, strongly-typed Win32 API and native GUI library covering kernel, user, gdi, comctl… | `SysError`, `ok`, `fromRaw`, `isOk`, `toHResult` |
| `winston-transport` | npm:winston-transport | - | Base TransportStream and LegacyTransportStream for winston loggers (npm/winston-transport… | `LogInfo`, `WriteChunk`, `LevelMap`, `init`, `npmDefaults` |
| `wkt` | crates.io:wkt | - | Zero-heap GIS Well-Known Text (WKT) parser, formatter, and bounding-box calculator for PO… | `Coord2D`, `WktGeometry`, `WktBbox`, `wktZeroCoord`, `wktEmptyGeom` |
| `ws` | npm:ws | `tokio-tungstenite`, `tungstenite` | Zero-heap RFC 6455 WebSocket binary frame header encoder/decoder, XOR masking, and close… | `FrameHeader`, `isControlOpcode`, `isValidOpcode`, `applyMask`, `decodeHeader` |
| `xdg-portable` | npm:xdg-portable | - | Cross-platform XDG Base Directory Specification paths for Linux, macOS, and Windows | `Platform`, `EnvEntry`, `Xdg`, `default`, `withAdapter` |
| `xkeysym` | crates.io:xkeysym | - | X11 keyboard symbol (keysym) constants, name lookup, Unicode conversion, case folding and… | `KeyCode`, `init`, `fromU8`, `fromU16`, `raw` |
| `y4m` | crates.io:y4m | - | YUV4MPEG2 (.y4m) encoder and decoder — 1:1 port of crates.io/y4m | `ParseError`, `errorDescription`, `ByteReader`, `init`, `readUntil` |
| `yamux` | crates.io:yamux | - | Yamux stream multiplexer over reliable ordered connections with BDP auto-tuning flow cont… | `HeaderDecodeError`, `FrameDecodeError`, `GoAwayCode`, `ConnectionError`, `Chunk` |
| `yoga-layout` | npm:yoga-layout | - | Cross-platform Flexbox layout engine ported from Meta Yoga to pure CP | `Align`, `BoxSizing`, `Dimension`, `Direction`, `Display` |
| `youch` | npm:youch | - | Pretty error reporting for Node.js and CP (HTML, ANSI, JSON) built on youch-core | `StyleBucket`, `AssetTags`, `Templates`, `init`, `deinit` |
| `yup-oauth2` | crates.io:yup-oauth2 | - | OAuth 2.0 client library for Google and standard OAuth2 services (Installed, Device, Serv… | `AuthErrorCode`, `AuthError`, `init`, `fromJsonValue`, `fromJson` |

## 5. JSON, YAML, XML, TOML & Parsers

> JSON / YAML / XML / TOML / CSV / 语法解析（共 318 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/biome` | crates.io:biome_js_formatter | `@biomejs/biome`, `biome`, `prettier` | Biome native Rust JS/TS/JSX/TSX/JSON formatter C-ABI bindings & cap:task plugin | `version`, `formatJs`, `formatJson`, `isJsLikeExt`, `biomeFormatVinyl` |
| `@cap/cmark` | c:cmark | `cmark` | CommonMark 0.31.1 official C reference Markdown to HTML/XML/LaTeX renderer | `cmark_markdown_to_html`, `cmark_version`, `cmark_version_string`, `free`, `versionString` |
| `@cap/ffmpeg` | c:ffmpeg | `ffmpeg`, `libav` | FFmpeg 7.1.1 (LGPL-2.1-or-later) slimmed shared libraries (libavformat/libavcodec/libavut… | `MediaInfo`, `deinit`, `VideoFrameRgba`, `AudioPcmF32`, `frameCount` |
| `@cap/icu-locale` | crates.io:icu_locale | `icu-locale`, `icu_locale` | ICU4X icu_locale native Rust C-ABI bindings (BCP-47 canonicalization, maximize/minimize l… | `version`, `canonicalize`, `maximize`, `minimize` |
| `@cap/lightningcss` | crates.io:lightningcss | `lightningcss` | LightningCSS native Rust C-ABI bindings (CSS parser, transformer, bundler, minifier) & ca… | `CssOutput`, `deinit`, `version`, `transform`, `bundle` |
| `@cap/miniaudio` | c:miniaudio | `miniaudio` | Cross-platform audio playback, capture, decoding (WAV/FLAC/MP3) and PCM resampling (minia… | `cp_ma_version_string`, `cp_ma_decoder_from_memory`, `cp_ma_free`, `cp_ma_resampler_create`, `cp_ma_resampler_process` |
| `@cap/parquet` | crates.io:parquet | `parquet` | Apache Arrow Parquet native Rust C-ABI bindings for CP (inspect metadata, read JSON rows… | `version`, `inspectFile`, `readRowsJson`, `writeSampleFile` |
| `@cap/purgecss` | npm:purgecss | `@fullhuman/postcss-purgecss`, `purgecss` | Fast pure-CP CSS tree-shaker (PurgeCSS replacement) & cap:task plugin | `PurgeOptions`, `isIdentChar`, `isCssIdentChar`, `collectContentTokens`, `isSingleSelectorUsed` |
| `@cap/quickjs` | c:quickjs-ng | `qjs`, `quickjs`, `quickjs-ng` | QuickJS-NG 0.18.0 pure-C ES2023/ES2024 JS engine (743 KB .so, ESM loader, Promise/JSON, t… | `toCString`, `version`, `allocModuleBuffer`, `JsEngine`, `init` |
| `@cap/sass` | crates.io:undercoat | `dart-sass`, `sass`, `scss` | Sass/SCSS native Rust compiler (undercoat / Dart Sass 1.93.2 + SourceMap v3) C-ABI bindin… | `SassOutput`, `deinit`, `version`, `compile`, `compileFile` |
| `@cap/sculta` | github:sculta | `sculta`, `sculta-3d` | Strict-RAII CP isolated OS worker bindings for pure-Rust Sculta headless 3D/STEP/3MF/GLB… | - |
| `@cap/sqlparser` | crates.io:sqlparser | `sqlparser` | Apache DataFusion SQLParser native Rust C-ABI bindings for CP (multi-dialect SQL parser &… | `version`, `parseSql`, `formatSql`, `validateSql` |
| `@cap/tool-exec` | cp-native | - | Pure-CP guarded LLM tool execution dispatcher unifying @cap/json-schema validation, @cap… | `std`, `builtin`, `DEFAULT_MAX_OUTPUT_BYTES`, `DEFAULT_SCHEMA_ERROR_MAX_CHARS`, `ToolExecKind` |
| `@cap/xml5ever` | crates.io:xml5ever | `xml5ever` | xml5ever native Rust Servo XML5 streaming parser C-ABI bindings | `version`, `tokenize`, `extractText` |
| `@cap/yyjson` | c:yyjson | `yyjson` | High performance JSON library (yyjson v0.10.0) native C binding | `cp_yyjson_read`, `cp_yyjson_doc_free`, `cp_yyjson_doc_get_root`, `cp_yyjson_doc_get_read_size`, `cp_yyjson_doc_get_val_count` |
| `ab-glyph-rasterizer` | crates.io:ab_glyph_rasterizer | `ab_glyph_rasterizer` | Coverage rasterization for lines, quadratic & cubic beziers | `FloatExt`, `floor`, `ceil`, `sqrt`, `abs` |
| `acorn` | npm:acorn | `esprima` | Zero-allocation ES2024 JavaScript lexer and ES Module import/export scanner (npm acorn v8… | `JsToken`, `JsModuleSummary`, `acnIsBinDigit`, `acnIsOctDigit`, `acnIsIdentStart` |
| `anser` | npm:anser | - | A low level parser for ANSI sequences (HTML, JSON, text, 256-color palette, truecolor, li… | `AnsiColorEntry`, `AnserOptions`, `AnserJsonEntry`, `isEmpty`, `deinit` |
| `ansi-regex` | npm:ansi-regex | - | Zero-heap ANSI escape sequence matcher & locator reusing anstyle-parse, matching npm ansi… | `AnsiSpan`, `testAnsi`, `findFirstAnsi`, `findAllAnsi`, `countAnsiSequences` |
| `anymatch` | npm:anymatch | `match-any` | - | `startsWithDirPrefix`, `globMatchAt`, `matchPattern`, `anymatchIndex`, `anymatch` |
| `array-init` | crates.io:array-init | - | Safe wrapper for initializing fixed-size arrays — 1:1 port of crates.io/array-init | `InitDirection`, `needsDrop`, `DropSliceGuard`, `arrayInit`, `array_init` |
| `askama-parser` | crates.io:askama_parser | `askama_parser` | Full Askama Jinja-style template & Rust-expression AST parser (Syntax, Span, literals, pa… | - |
| `ast-node` | cp-native | - | SWC AST node derive and attribute macro expanders (Spanned, DeserializeEnum, Encode, Deco… | `AstNodeArgs`, `parse`, `EnumAstNodeOptions`, `expandAstNodeStructImpl`, `expandAstSerde` |
| `astar` | crates.io:astar | `a-star` | Zero-heap 2D grid A* shortest pathfinding engine with 4-way Manhattan & 8-way Octile diag… | `GridPos`, `AStarResult`, `absDiffUsize`, `heuristic`, `GridMap` |
| `astral-regex` | npm:astral-regex | - | Unicode astral plane (U+10000..U+10FFFF) and UTF-16 surrogate pair detector/extractor — 1… | `Options`, `AstralMatch`, `isAstralCodePoint`, `isHighSurrogate`, `isLowSurrogate` |
| `astral-tokio-tar` | crates.io:astral-tokio-tar | - | Async-capable streaming POSIX UStar / GNU / PAX TAR archive reader and writer (1:1 port o… | `describeTarErr`, `paxExtensions`, `parsePaxDecimal`, `parsePaxTimestampSecs`, `appendPaxRecord` |
| `astring` | npm:astring | - | Fast ESTree JavaScript AST code generator with indent, lineEnd, comments, operator preced… | `generate` |
| `asynchronous-codec` | crates.io:asynchronous-codec | - | Framing codecs (LinesCodec, BytesCodec, LengthCodec, JsonCodec, CborCodec) and Framed/Fra… | `BytesMut`, `init`, `withCapacity`, `fromSlice`, `deinit` |
| `at-least-node` | npm:at-least-node | - | Sniff the Node.js / runtime version against a minimum semver requirement in pure CP | `atLeastVersion`, `atLeastNode` |
| `atomic-polyfill` | crates.io:atomic-polyfill | - | Portable atomic polyfill types (AtomicBool, AtomicInt, AtomicPtr, Ordering, fence) in pur… | `CompareExchangeResult`, `fence`, `compilerFence`, `spinLoopHint`, `AtomicBool` |
| `atomically` | npm:atomically | - | Atomically write files with retries, temp file management, and per-path scheduling (migra… | `isString`, `isUndefined`, `isExceptionCode`, `readFileSync`, `readFile` |
| `balanced-match` | npm:balanced-match | - | Zero-allocation nested balanced delimiter matcher (npm balanced-match v3 parity) in pure… | `BalancedResult`, `bmMakeRange`, `bmEmptyResult`, `balancedRange`, `balanced` |
| `basic-toml` | crates.io:basic-toml | - | Minimal pure-CP TOML v0.5.0 parser and serializer (tables, arrays, inline tables, strings… | `Span`, `init`, `empty`, `len`, `isEmpty` |
| `bcp-47` | npm:bcp-47 | `bcp-47-match`, `unic-langid` | Zero-allocation RFC 5646 / BCP-47 language tag parser, canonicalizer, and fallback locale… | `Bcp47Tag`, `invalid`, `SubtagSpan`, `eqSubtagNormalized`, `isAllAlpha` |
| `bendy` | crates.io:bendy | `bencode`, `serde_bencode` | BitTorrent BEP-3 deterministic binary Bencode streaming encoder, zero-copy decoder, valid… | `BencodeIntResult`, `BencodeBytesResult`, `BencodeWriter`, `init`, `writeByte` |
| `bloom-filters` | npm:bloom-filters, crates.io:bloomfilter | `bloomfilter`, `fastbloom` | - | `fnv1a64`, `djb2Mix64`, `popcount`, `fillRatio`, `optimalNumHashes` |
| `bplist-parser` | npm:bplist-parser | - | Apple Binary Property List (bplist00) binary decoder — 1:1 port of npm/bplist-parser | `setMaxObjectSize`, `setMaxObjectCount`, `setMaxExpandedObjectCount`, `ParserConfig`, `init` |
| `braces` | npm:braces | `brace-expansion` | Zero-allocation Bash/Glob brace expansion and sequence range generator (braces + fill-ran… | `BraceResult`, `itemAt`, `BrExpander`, `brInitExpander`, `brToResult` |
| `byte-slice-cast` | crates.io:byte-slice-cast | - | Safely cast byte slices from/to slices of built-in fundamental numeric types with alignme… | `CastErrorKind`, `CastError`, `alignmentMismatch`, `lengthMismatch`, `description` |
| `c12` | npm:c12 | - | Smart Config Loader with layered extends, .env interpolation, rc files, env overrides, an… | `isGigetSource`, `emptyConfigObject`, `getJsonField`, `mergeConfigValues`, `parseConfigJsonc` |
| `camelcase-css` | npm:camelcase-css | - | Convert a kebab-cased CSS property into a camelCased DOM property (npm camelcase-css 1:1… | `isWordChar`, `toLowerAscii`, `toUpperAscii`, `eqlLowerAscii`, `startsWithLowerAscii` |
| `camelcase-keys` | npm:camelcase-keys | `decamelize-keys` | - | `ckIsSpace`, `ckWriteByte`, `ckWriteSlice`, `ckConvertJsonKeys`, `convertJsonKeysToCamel` |
| `cargo-toml` | crates.io:cargo_toml | `cargo_toml` | Cargo.toml manifest parser, auto-discovery, workspace inheritance, and feature resolver i… | `ErrorKind`, `Error`, `parse`, `parseOwned`, `io` |
| `caseless` | npm:caseless | - | Caseless object set/get/has, very useful when working with HTTP headers | `HeaderEntry`, `Caseless`, `init`, `fromEntries`, `deinit` |
| `cast` | crates.io:cast | - | Zero-allocation checked primitive numeric casts preventing silent overflow, underflow, an… | `CastError`, `Display`, `fmt`, `StdError`, `description` |
| `cexpr` | crates.io:cexpr | `c-expr` | Zero-allocation C constant expression parser and evaluator (full C operator precedence, h… | `EvalResult`, `Parser`, `skipWs`, `peek`, `peek2` |
| `chrome-trace-event` | npm:chrome-trace-event | - | Zero-heap Chrome DevTools / Perfetto Trace Event JSON serializer | `TracePhase`, `TraceEvent`, `phaseCode`, `ctevWriteByte`, `ctevWriteStr` |
| `chrono-tz-build` | crates.io:chrono-tz-build | - | IANA timezone database parser and static timezone table code generator in pure CP (1:1 po… | `FixedTimespan`, `init`, `totalOffset`, `isPercentZ`, `Transition` |
| `cjs-module-lexer` | npm:cjs-module-lexer | - | Zero-allocation CommonJS static named export and re-export lexer (npm cjs-module-lexer pa… | `CjsParseResult`, `CjslLexer`, `CjslStrRes`, `cjslIsWs`, `cjslIsIdentStart` |
| `clean-css` | npm:clean-css | - | Fast and efficient CSS optimizer — full CP port of npm clean-css@5.3.3 | `TokenKind`, `tokenKindName`, `SourceMeta`, `init`, `formatPosition` |
| `clone-deep` | npm:clone-deep | - | Recursively (deep) clone JSON and structured values | `cloneDeep`, `cloneDeepWith`, `cloneObjectDeep`, `cloneArrayDeep`, `freeDeepClone` |
| `color-name` | npm:color-name | `color-convert`, `color-string`, `css-color-names` | Zero-allocation 148 W3C CSS Color 4 named colors lookup and exact RGB/HSL/HSV/HEX color s… | `RgbColor`, `ColorEntry`, `cnToLower`, `cnCmpIgnoreCase`, `colorAt` |
| `combine` | crates.io:combine | - | Zero-copy streaming parser combinators with line/column cursor tracking and backtracking… | `CharPred`, `CursorMark`, `ParseCursor`, `new`, `remaining` |
| `comment-parser` | npm:comment-parser | - | Generic JSDoc-like block comment parser, stringifier, inspector, and transforms | `isEmptyComment`, `extractRawBlocks`, `splitBlockSections`, `parse`, `joinTokens` |
| `configstore` | npm:configstore | - | Easily load and persist JSON config without thinking about where and how (npm/configstore… | `ConfigstoreOptions`, `isSafeFilename`, `getConfigDirectory`, `emptyObject`, `lookupDot` |
| `conventional-commits-parser` | npm:conventional-commits-parser | `commitlint`, `git-conventional` | Zero-allocation Conventional Commits 1.0.0 parser, formatter, and Semver bump recommender | `SemverBump`, `CommitFooter`, `empty`, `ParsedCommit`, `invalid` |
| `core-affinity` | crates.io:core_affinity | `core_affinity` | Manages CPU core affinities for threads across Linux, macOS, Windows, FreeBSD, and NetBSD | `CoreId`, `new`, `eql`, `cmp`, `lessThan` |
| `cosmiconfig` | npm:cosmiconfig | - | Zero-heap pure CP configuration file search planner, candidate path builder, and loader d… | `cosmiEndsWithIgnoreCase`, `cosmiBasename`, `cosmiTrimTrailingSlash`, `ExplorerOptions`, `defaults` |
| `cranelift-frontend` | crates.io:cranelift-frontend | - | Cranelift IR frontend library: FunctionBuilder, Braun et al. SSA construction with block… | `variableNew`, `variableFromU32`, `variableIndex`, `variableAsU32`, `variableEql` |
| `cranelift-isle` | crates.io:cranelift-isle | - | ISLE: Instruction Selection and Lowering Expressions — full compiler pipeline (lexer, par… | `setLoggingEnabled`, `isLoggingEnabled`, `logTrace`, `logTraceId`, `Prefix` |
| `cron` | crates.io:cron | - | Zero-allocation 5-field POSIX Cron bitmask parser and next UTC trigger timestamp calculat… | `bit64`, `bit32`, `bit16`, `bit8`, `parseUint` |
| `cron-parser` | npm:cron-parser | - | Zero-heap 5-field standard Cron expression parser, bitmask scheduler, and time matcher (c… | `crnParseUint`, `crnDaysInMonth`, `crnParseField`, `CronSchedule`, `invalid` |
| `cross-env` | npm:cross-env | - | Run scripts that set and use environment variables across platforms (npm cross-env 1:1 po… | `EnvEntry`, `CrossEnvOptions`, `ParsedCommand`, `deinit`, `CrossEnvPlan` |
| `css-color-keywords` | npm:css-color-keywords | - | A dictionary of CSS color keywords and their hex values (pure CP 1:1 port of npm css-colo… | `CssColorKeyword`, `get`, `getIgnoreCase`, `has`, `count` |
| `css-declaration-sorter` | npm:css-declaration-sorter | - | Sort CSS declarations fast and automatically in a certain order (alphabetical, smacss, co… | `Order`, `NodeType`, `CssNode`, `decl`, `rule` |
| `css-in-js-utils` | npm:css-in-js-utils | - | Utility functions for CSS in JS solutions | `StyleEntry`, `containsStr`, `inList`, `hyphenateProperty`, `camelCaseInto` |
| `css-line-break` | npm:css-line-break | - | CSS Text Level 3 and UAX #14 Unicode Line Breaking Algorithm iterator | `BreakDecision`, `LineBreakStyle`, `WordBreakStyle`, `Options`, `CharacterClasses` |
| `csso` | npm:csso | - | CSS minifier with structural optimizations: CSS AST parser/generator, color/number/dimens… | `MinifyOptions`, `MinifyResult`, `syntaxParse`, `syntaxGenerate`, `compress` |
| `cssom` | npm:cssom | - | CSS Object Model implementation and CSS parser (cssom 1:1 port in pure CP) | - |
| `cssparser` | crates.io:cssparser | - | Zero-heap CSS Syntax Level 3 tokenizer and lexer in pure CP | `csspBuildCharLut`, `CssTokKind`, `CssToken`, `csspIsSpace`, `csspIsDigit` |
| `cssstyle` | npm:cssstyle, npm:style-to-object | `inline-style-parser` | Zero-allocation CSS inline style declaration parser, query, mutator, and serializer (npm… | `CssProp`, `cstSkipSpaceAndComments`, `cstStripTrailingComments`, `CstParsedValue`, `cstExtractImportant` |
| `csv-core` | crates.io:csv-core | - | Zero-allocation streaming RFC 4180 CSV reader/writer state machine (Rust csv-core v0.2 pa… | `CsvReadResult`, `csvcNeedsQuote`, `CsvReader`, `new`, `withDelimiter` |
| `csv-parse` | npm:csv-parse | `csv-stringify`, `papaparse` | Zero-heap RFC 4180 CSV/TSV record parser and serializer with quoted fields, escaped quote… | `CsvFieldSpan`, `CsvParseResult`, `parseRecord`, `formatField`, `formatFieldSafe` |
| `devalue` | npm:devalue | - | Gets the job done when JSON.stringify can't — cyclical references, Dates, RegExps, Maps… | - |
| `didyoumean` | npm:didyoumean | `didyoumean2`, `fastest-levenshtein`, `leven` | Zero-allocation spell-suggestion & edit-distance engine (didyoumean / fastest-levenshtein… | `min3`, `levenshtein`, `damerauLevenshtein`, `similarity`, `Suggestion` |
| `diff-sequences` | npm:diff-sequences, crates.io:lcs-diff | `fast-diff`, `lcs`, `similar-lcs` | Zero-heap Longest Common Subsequence (LCS) length, diff insert/delete stats, LCS similari… | `SubstringMatch`, `DiffStats`, `lcsLength`, `diffStats`, `lcsSimilarity` |
| `dom-serializer` | npm:dom-serializer | `domelementtype`, `w3c-xmlserializer` | Zero-heap HTML/XML DOM node serializer (covers domelementtype and w3c-xmlserializer) | `DomNodeKind`, `DomAttr`, `SerializeOptions`, `dsrlWriteByte`, `dsrlWriteAttrValue` |
| `dotenv` | crates.io:dotenv | - | A dotenv implementation for CP: .env parser, escape handling, variable substitution, and… | `VarResult`, `isOk`, `deinit`, `fromPath`, `fromPathIter` |
| `dotenv-expand` | npm:dotenv-expand | - | Zero-heap .env parser and POSIX variable expansion engine (${VAR}, ${VAR:-default}, $VAR… | `EnvEntry`, `EnvMap`, `new`, `len`, `set` |
| `duplexer` | npm:duplexer | - | Creates a duplex stream from separate writable and readable streams | `DuplexEventKind`, `DuplexEvent`, `DuplexStream`, `init`, `deinit` |
| `duplexer2` | npm:duplexer2 | - | Like duplexer but using streams3/ChunkQueue (wraps separate writable and readable streams… | `DuplexOptions`, `StreamEndpoint`, `init`, `deinit`, `write` |
| `ejs` | npm:ejs | `eta`, `hbs`, `liquidjs`, `nunjucks` | Zero-heap EJS template engine supporting <%= escaped %>, <%- raw %>, <%# comments %>, <%… | `EjsEntry`, `EjsContext`, `new`, `setStr`, `setBool` |
| `emoji-regex` | npm:emoji-regex | - | Zero-allocation Unicode RGI Emoji UTF-8 scanner and extractor (npm emoji-regex parity) in… | `EmojiSpan`, `EmjDecoded`, `emjDecodeUtf8`, `emjIsRegionalIndicator`, `emjIsSkinTone` |
| `engine.io-parser` | npm:engine.io-parser | - | Parser for the client for the realtime Engine. (npm engine.io-parser 1:1 port in pure CP) | `Packet`, `initEmpty`, `initText`, `initBinary`, `isError` |
| `env-home` | crates.io:env_home | `env_home` | Determine the current user home directory via environment variables — 1:1 port of crates.… | `Platform`, `readEnvNonEmpty`, `nonEmpty`, `envHomeDirWith`, `envHomeDir` |
| `env-paths` | npm:env-paths | - | Zero-allocation cross-platform application directory resolver (Linux XDG, macOS Library… | `EnvPlatform`, `EnvPathsInput`, `new`, `linux`, `macos` |
| `env_filter` | crates.io:env_filter | `env-filter` | Zero-allocation RUST_LOG-style hierarchical log filter parser and longest-prefix module m… | `Default`, `defaultVal`, `Display`, `fmtDisplay`, `DebugFmt` |
| `error-stack-parser` | npm:error-stack-parser | `clean-stack`, `stacktrace-parser` | Zero-allocation multi-language stack trace parser & cleaner supporting V8/Node/Bun, Spide… | `StackFrame`, `empty`, `ParsedStack`, `frameAt`, `isInternalLocation` |
| `es-module-lexer` | npm:es-module-lexer | - | Zero-allocation ES module static/dynamic import and export lexer | `ImportKind`, `ImportSpecifier`, `specifier`, `ExportSpecifier`, `name` |
| `escape-string-regexp` | npm:escape-string-regexp | `escape-regexp`, `lodash.escaperegexp` | Escape RegExp special characters in a string (clean-room CP implementation of npm escape… | `esrIsSpecial`, `isRegexpMeta`, `hasRegexpMeta`, `needsRegexEscape`, `escapedRegexpLen` |
| `esquery` | npm:esquery | - | Zero-allocation ESTree AST CSS-like selector parser and matcher (npm esquery parity) | `SelectorKind`, `AttrOp`, `AstNodeInfo`, `SelectorNode`, `ParsedSelector` |
| `expand-template` | npm:expand-template | - | Expand placeholders in a template string | `ExpandOptions`, `TemplateValue`, `isWhitespace`, `replacePlaceholder`, `TemplateExpander` |
| `expr-eval` | npm:expr-eval | `evalexpr`, `filtrex`, `jexl`, `meval` | Zero-allocation recursive-descent expression evaluation engine with variables, ternary/lo… | `ExprError`, `EvalResult`, `success`, `fail`, `EnvEntry` |
| `fast-copy` | npm:fast-copy | - | A blazing fast deep object copier supporting circular references, maxDepth, strict proper… | `ValueKind`, `PropertyDescriptor`, `MapEntry`, `RegExpData`, `BufferData` |
| `fast-csv` | npm:fast-csv | - | CSV parser and formatter facade backed by cap:csv and cap:fs | `format`, `write`, `writeToStream`, `writeToBuffer`, `writeToString` |
| `fast-deep-equal` | npm:fast-deep-equal, npm:deep-is | `deep-equal`, `dequal` | - | `ValueSpan`, `DecChar`, `isWs`, `skipWs`, `matchLit` |
| `fast-fifo` | npm:fast-fifo | - | Zero-heap O(1) ring-buffer FIFO queue for i64 and string items | `FifoI64`, `len`, `isEmpty`, `isFull`, `push` |
| `fast-float2` | crates.io:fast-float2 | - | Super-fast Eisel-Lemire decimal float parser from ASCII strings/bytes into f32 and f64 wi… | `ParseFloatError`, `invalid`, `description`, `ParseF32Result`, `success` |
| `fast-glob` | npm:fast-glob, npm:tinyglobby | - | Zero-heap pure CP fast-glob pattern set, dynamic pattern detector, and path escaper (clea… | `fglToLower`, `fglIsGlobMeta`, `fglNormalizeRelPath`, `fglPathDepth`, `fglHasDotSegment` |
| `fast-json-stable-stringify` | npm:fast-json-stable-stringify, npm:json-stable-stringify-without-jsonify | `canonicalize`, `json-stable-stringify`, `serde_jcs` | Zero-allocation RFC 8785 JSON Canonicalization Scheme (JCS) deterministic serializer & se… | `JcsResult`, `fail`, `ObjEntry`, `StepRes`, `SkipRes` |
| `fast-json-stringify` | npm:fast-json-stringify | - | JSON Schema Draft-07 compiled fast JSON serializer with coercion, ISO date-time formattin… | `ObjectMechanism`, `BuildOptions`, `CompiledStringifier`, `build`, `buildFromJson` |
| `fast-redact` | npm:fast-redact | `maskdata`, `redact-pii`, `secrecy` | Zero-allocation PII & secret redaction/masking engine (fast-redact / maskdata / secrecy p… | `RedactOptions`, `defaultAll`, `strict`, `isTokenChar`, `isEmailLocalChar` |
| `fastbloom` | crates.io:fastbloom | `bloom-filters`, `bloomfilter` | Zero-allocation Kirsch-Mitzenmacher double-hashing Bloom filters BloomFilter1024/BloomFil… | `makeU64`, `addWrap64`, `mulWrap64`, `splitMix64`, `HashPair` |
| `fastest-levenshtein` | npm:fastest-levenshtein, crates.io:levenshtein | `edit-distance`, `fast-levenshtein` | Zero-heap Levenshtein edit distance, OSA Damerau-Levenshtein transposition distance, norm… | `absDiff`, `min3`, `distance`, `damerauDistance`, `similarity` |
| `fastq` | npm:fastq | - | Zero-allocation fast in-memory fixed-concurrency work queue with push, unshift, pause, re… | `FastQueue`, `new`, `length`, `running`, `idle` |
| `fastrlp` | crates.io:fastrlp | - | Fast RLP serialization library | `Header`, `defaultValue`, `create`, `eq`, `BufMut` |
| `fd-package-json` | npm:fd-package-json | - | Walk up directories to find and read the nearest package.json reusing cap:fs, cap:path, a… | `fileExistsSync`, `fileExists`, `findPackagePathSync`, `findPackagePath`, `PackageJson` |
| `file-type` | npm:file-type, crates.io:infer | `mmmagic`, `tree_magic_mini` | Zero-allocation binary file magic bytes signature sniffer (25+ image, archive, document… | `FileType`, `mbMatch`, `mbEqAt`, `detect`, `isImage` |
| `filelist` | npm:filelist | - | Lazy-evaluated list of files based on glob include and exclude rules (npm/filelist@2.0.2) | `escapeRegExpChars`, `normalizeSlashes`, `basedir`, `readDirRec`, `readdirR` |
| `filename-reserved-regex` | npm:filename-reserved-regex | - | Regular expression and matchers for reserved filename characters and Windows device names… | `isReservedChar`, `hasFilenameReserved`, `replaceFilenameReserved`, `isWindowsReservedName` |
| `fill-range` | npm:fill-range | - | Zero-heap numeric, alphabetic, stepped, and zero-padded range expansion engine (npm fill… | `isAsciiAlpha`, `absStepU64`, `absDiffI64`, `countRange`, `expandNumbers` |
| `flat` | npm:flat | `dot-prop`, `flatten-json` | Zero-allocation JSON flattening (a.b.0.c), dot-prop path lookup & flat-to-JSON reconstruc… | `FlatResult`, `empty`, `pushEntry`, `keyAt`, `valAt` |
| `flatted` | npm:flatted | - | Zero-allocation circular-reference-safe flattened JSON serializer and parser with fixed 6… | `FlatNodeKind`, `FlatNode`, `FlatEdge`, `fltEmptyNode`, `fltEmptyEdge` |
| `flow-parser` | npm:flow-parser | - | JavaScript and Flow parser with ESTree AST, visitor keys, traverser, transforms, binary A… | `parse`, `Transforms`, `transformEnumSyntax`, `transformMatchSyntax`, `transformComponentSyntax` |
| `fontconfig-parser` | crates.io:fontconfig-parser | - | Fontconfig XML configuration file parser in pure CP (1:1 port of crates.io/fontconfig-par… | `ParseErrorKind`, `ParseError`, `ok`, `xml`, `noFontconfig` |
| `for-in` | npm:for-in | - | Iterate over the own enumerable properties of an object with early-stop callback | `forIn` |
| `fs-minipass` | npm:fs-minipass | - | Minipass-based ReadStream, ReadStreamSync, WriteStream, and WriteStreamSync filesystem st… | `toPathZ`, `mapLinuxErrno`, `ReadStreamOptions`, `ReadStream`, `init` |
| `geo` | crates.io:geo | `geolib`, `haversine` | Zero-allocation spherical geometry engine: Haversine distance, initial bearing, destinati… | `Coord`, `Bounds`, `toRad`, `toDeg`, `normalizeLon` |
| `geojson` | crates.io:geojson | - | Zero-heap RFC 7946 GeoJSON geometry & feature parser, formatter, and WKT interop built on… | `GeoJsonGeometry`, `fromWkt`, `toWkt`, `GeoJsonFeature`, `init` |
| `getenv` | npm:getenv | - | Get and typecast environment variables | `MultiSpec`, `MultiEntry`, `GetEnv`, `init`, `disableFallbacks` |
| `github-slugger` | npm:github-slugger | `markdown-toc`, `md-toc` | Zero-allocation Markdown heading outline extractor, GitHub-compatible anchor slugger & au… | `Heading`, `TocResult`, `empty`, `slugAt`, `levelAt` |
| `gix-config` | crates.io:gix-config | - | High-performance git-config file parser, reader, writer, formatter, and conditional inclu… | `Source`, `defaultProcessEnvVar`, `installationConfigIsSystem`, `SourceKind`, `KeyRef` |
| `gix-config-value` | crates.io:gix-config-value | - | Git-config value parsers for Boolean, Integer (with k/m/g suffixes), Color (names, ANSI… | `ErrorKind`, `ConfigValueError`, `none`, `validation`, `notFound` |
| `gix-glob` | crates.io:gix-glob | - | A crate of the gitoxide project dealing with glob pattern matching and search lists | `parse` |
| `gix-object` | crates.io:gix-object | - | Immutable and mutable git objects (Blob, Tree, Commit, Tag) with zero-copy parsers, trail… | `ObjList`, `new`, `deinit`, `clear`, `isEmpty` |
| `gix-packetline` | crates.io:gix-packetline | - | Git pkt-line wire protocol encoder, decoder, sideband demultiplexer, and streaming peekab… | `Channel`, `ErrorRef`, `init`, `asSlice`, `trimmed` |
| `glob-match` | crates.io:glob-match | `globset` | Zero-allocation, anti-backtracking path glob and brace alternation matching engine | `GlobSpan`, `gbmFindClassClose`, `gbmMatchCharClass`, `gbmMatchCore`, `gbmFindBracePair` |
| `glob-parent` | npm:glob-parent | - | Zero-allocation glob static parent directory extractor, glob detector, and escaper (glob… | `GlobSplit`, `findMatchingBracket`, `findMatchingBrace`, `findFirstGlobPos`, `stripLeadingNegation` |
| `glob-to-regex.js` | npm:glob-to-regex.js | - | Convert glob patterns to regular expression strings with brace expansion, character class… | `ToRegexOptions`, `RegexPattern`, `deinit`, `RegExpLiteral`, `appendLiteral` |
| `glob-to-regexp` | npm:glob-to-regexp | `glob-to-regex` | Zero-allocation POSIX/glob wildcard to ECMAScript/PCRE regular expression converter with… | `GlobOptions`, `pushByte`, `pushSlice`, `isEscapeMeta`, `globToRegex` |
| `global-directory` | npm:global-directory | - | Get the directory of globally installed packages and binaries for npm, yarn, and pnpm | `GlobalDirectoryEnv`, `fromProcess`, `DirSet`, `deinit`, `GlobalDirectory` |
| `global-dirs` | npm:global-dirs | - | Get the directory of globally installed packages and binaries for npm and yarn | `GlobalDirsEnv`, `fromProcess`, `DirSet`, `deinit`, `GlobalDirs` |
| `global-modules` | npm:global-modules | - | The directory used by npm for globally installed packages | `isWinPlatform`, `resolveModulesFromPrefix`, `getGlobalModules`, `getPath` |
| `global-prefix` | npm:global-prefix | - | Get the npm global path prefix from env, .npmrc config, npm binary, or platform defaults | `PrefixEnv`, `fromProcess`, `getEnv`, `parseNpmrcPrefix`, `tryConfigPath` |
| `globrex` | npm:globrex | - | Glob to regular expression with support for extended globs, globstar and path segments | `GlobrexOptions`, `defaultOptions`, `GlobrexPathResult`, `deinit`, `GlobrexResult` |
| `globset` | crates.io:globset | - | Zero-allocation multi-glob set matcher and override engine (Rust globset v0.4 parity) com… | `GlobSetOptions`, `defaults`, `gsToLower`, `gsByteEq`, `gsHasPrefix` |
| `globwalk` | crates.io:globwalk | - | Recursively find files in a directory using gitignore-style globs — 1:1 port of crates.io… | `getIo`, `FileType`, `empty`, `all`, `fromBits` |
| `hast-util-parse-selector` | npm:hast-util-parse-selector | - | hast utility to create an element from a simple CSS selector (#id.class1.class2) | `HastProperties`, `hasClass`, `classCount`, `HastElement`, `deinit` |
| `hastscript` | npm:hastscript | - | hast utility to create HTML and SVG virtual trees (hastscript 1:1 port in pure CP) | `SchemaSpace`, `Schema`, `StyleEntry`, `PropValueTag`, `PropValue` |
| `haversine` | npm:haversine, crates.io:haversine | `geo-distance`, `geolib` | Zero-allocation WGS-84 spherical Haversine great-circle distance, initial bearing, midpoi… | `LatLon`, `hgAbs`, `hgClamp`, `hgSqrt`, `hgWrapPi` |
| `highlight.js` | npm:highlight.js | `prismjs`, `shiki` | Zero-allocation multi-language lexer and syntax highlighter for Code, JSON, and SQL with… | `Token`, `isIdentStart`, `isIdentCont`, `sliceEq`, `sliceEqIgnoreCase` |
| `home` | crates.io:home, npm:untildify | `directories`, `dirs-sys`, `homedir-polyfill`, `tildify` | - | `isSlash`, `writeByte`, `trimTrailingSlashes`, `resolveHomeDir`, `expandTilde` |
| `ical-generator` | npm:ical-generator | `icalendar`, `ics`, `node-ical` | Zero-allocation RFC 5545 iCalendar (.ics) VCALENDAR/VEVENT generator and parser in pure CP | `IcalEvent`, `ParsedEvent`, `pushSlice`, `pushEscapedText`, `pushPropRaw` |
| `icss-utils` | npm:icss-utils | - | ICSS utils for postcss ast | `IcssMode`, `CssNodeKind`, `CssRaws`, `CssNode`, `decl` |
| `icu_locid` | crates.io:icu_locid | `icu_locale_core` | Zero-allocation BCP-47 / UTS #35 Unicode Language Identifier parser, canonicalizer, and l… | `locIsSep`, `locIsDigitByte`, `locEmptyVariants`, `locLangEqStr`, `locRegionEqStr` |
| `icu_normalizer` | crates.io:icu_normalizer | `icu_properties`, `unicode-normalization` | Zero-allocation UAX #15 Unicode NFC / NFD / NFKC / NFKD normalization, canonical combinin… | `fdfaNfkdTailAt`, `CanonicalCombiningClass`, `fromIcu4cValue`, `toIcu4cValue`, `isStarter` |
| `ignore` | npm:ignore | `gitignore-parser`, `ignore-rs` | Zero-heap .gitignore specification rule engine (clean-room CP implementation of npm ignor… | `IgnoreRule`, `igTrimRightSpaces`, `igHasInnerSlash`, `igRuleMatches`, `igMatchSingle` |
| `ini` | npm:rc, npm:ini | - | Zero-heap INI / .gitconfig / .npmrc / .editorconfig parser and writer with sections, comm… | `IniEntry`, `isWs`, `IniDoc`, `parse`, `len` |
| `ipconfig` | crates.io:ipconfig | - | Network adapter IP/DNS/gateway/prefix inspection and computer DNS settings (CP port of cr… | `getAdapters`, `freeAdapters` |
| `is-extglob` | npm:is-extglob | `extglob` | Zero-allocation Bash/Micromatch extglob pattern detector (@(...), !(...), *(...), +(...)… | `ExtglobKind`, `ExtglobSpan`, `isExtglobPrefix`, `extglobKindFromByte`, `extglobPrefixByte` |
| `is-glob` | npm:is-glob | `glob-detect` | Zero-allocation glob pattern detector reusing is-extglob | `hasClosedBracket`, `hasClosedBrace`, `hasUnescapedWildcard`, `isGlob`, `isGlobDefault` |
| `is-installed-globally` | npm:is-installed-globally | - | Check if a package directory is installed globally under npm, yarn, or nvm global paths | `realpathOrSelf`, `isInsideDir`, `matchSemverPrefix`, `isNvmGlobalPath`, `isInstalledGloballyForDir` |
| `is-regexp` | npm:is-regexp | - | Check if a value is a regular expression (npm is-regexp@3.1.0 1:1 port in pure CP) | `ValueKind`, `ValueTag`, `regexp`, `of`, `fromTag` |
| `jake` | npm:jake | - | JavaScript build tool (Make/Rake-style) in pure CP: tasks, file/directory tasks, pattern… | `LogLevel`, `LogRecord`, `Logger`, `init`, `deinit` |
| `jju` | npm:jju | - | a set of utilities to work with JSON / JSON5 documents | `ParseMode`, `ReservedKeys`, `TokenType`, `Token`, `TokenizeResult` |
| `jpeg-js` | npm:jpeg-js | - | Pure CP JPEG encoder and decoder (baseline JFIF, FDCT/IDCT, Annex K Huffman & quantizatio… | - |
| `js-yaml` | npm:js-yaml, crates.io:serde_yaml | `serde_yaml`, `serde_yml`, `yaml` | YAML 1.1 parser and emitter (libyaml 0.2.5) native C binding | `cp_yaml_parse_events`, `cp_yaml_parser_free`, `cp_yaml_next_event`, `cp_yaml_event_type`, `cp_yaml_event_scalar` |
| `jsdoc-type-pratt-parser` | npm:jsdoc-type-pratt-parser | - | Pratt parser for JSDoc, Closure, and TypeScript type expressions with AST traversal and s… | `ParseResult`, `deinit`, `toString`, `parse`, `tryParse` |
| `jsesc` | npm:jsesc | - | Zero-allocation JavaScript & JSON string escaper with ES6 code point, script-context, and… | `JsescOptions`, `default`, `jsonDefault`, `JescDecoded`, `jescHexChar` |
| `json-parse-better-errors` | npm:json-parse-better-errors | - | JSON.parse with context information on error | `ParseErrorInfo`, `deinit`, `formatNonStringError`, `asciiStartsWithIgnoreCase`, `extractErrorIndex` |
| `json-stringify-safe` | npm:json-stringify-safe | - | Like JSON.stringify, but doesn't blow up on circular references | `JsonKind`, `JsonField`, `JsonNode`, `createNull`, `createBool` |
| `json5` | crates.io:json5 | - | JSON5 parser, DOM, and serializer (comments, trailing commas, unquoted keys, single-quote… | `ErrorCode`, `errorCodeMessage`, `Position`, `fromOffset`, `eq` |
| `jsonify` | npm:jsonify | - | JSON parse and stringify with reviver, replacer, custom indent, and Crockford escaping | `SyntaxErrorInfo`, `ParseResult`, `isOk`, `StringifyOptions`, `isValid` |
| `jsonparse` | npm:jsonparse | - | This is a pure-js JSON streaming parser for node.js | `JsonField`, `StackFrame`, `Parser`, `init`, `deinit` |
| `jsonpath-plus` | npm:jsonpath-plus | - | Analyse, transform, and selectively extract data from JSON documents using JSONPath with… | `MatchEntry`, `JSONPathOptions`, `forPath`, `JSONPathResult`, `deinit` |
| `jsonpath-rust` | crates.io:jsonpath-rust | - | Zero-heap RFC 9535 JSONPath expression parser and canonical serializer in pure CP | `JpSegKind`, `JpSegment`, `jprIsWs`, `jprIsDigit`, `jprIsIdentStart` |
| `jsonpointer` | npm:jsonpointer | `fast-json-patch`, `json-pointer`, `jsonptr` | Zero-allocation RFC 6901 JSON Pointer validator, escaper, segment navigator, array index… | `isValid`, `escapeToken`, `unescapeToken`, `countSegments`, `hasSegment` |
| `jsonrpc-core` | crates.io:jsonrpc-core, npm:json-rpc-2.0 | `jayson`, `jsonrpsee` | Zero-heap JSON-RPC 2.0 request/notification/result/error encoder, envelope validator, bat… | `isServerError`, `errorMessage`, `isWs`, `appendByte`, `appendSlice` |
| `keep-a-changelog` | npm:keep-a-changelog | `changelog-parser`, `parse-changelog` | Zero-allocation Keep a Changelog 1.1.0 parser, release lookup, section counter, and heade… | `ChangeKind`, `ReleaseInfo`, `empty`, `ParsedChangelog`, `releaseAt` |
| `khroma` | npm:khroma | - | Color parser, converter, and transformer (Hex, RGB/RGBA, HSL/HSLA, CSS keywords, lighten… | `KeywordEntry`, `lookupKeywordHex`, `lookupHexKeyword`, `keywordCount`, `isKeyword` |
| `khronos-api` | crates.io:khronos_api | `khronos_api` | Khronos OpenGL/EGL/WGL/GLX/ANGLE/WebGL specification registry descriptors (CP port of cra… | `SpecDescriptor`, `findSpec`, `isWebGlSpec` |
| `khronos-egl` | crates.io:khronos-egl | - | EGL 1.0 - 1.5 bindings: constants, handles, config matching/sorting, Instance, extensions… | `errorCodeName`, `errorFromCode`, `errorToCode`, `describeError`, `Display` |
| `lalrpop` | crates.io:lalrpop | - | LALRPOP (lalrpop@0.23.2): LR(1)/LALR(1) & Lane-Table parser generator with .lalrpop lexer… | `ColorConfig`, `CodegenMode`, `AlgorithmMode`, `Configuration`, `init` |
| `language-tags` | npm:language-tags, npm:language-subtag-registry | - | Zero-heap BCP 47 / RFC 5646 language tag parser, canonical formatter, and RFC 4647 range… | `Bcp47Tag`, `ltgIsAlpha`, `ltgIsDigit`, `ltgIsAlnum`, `ltgIsSep` |
| `lazy-regex` | crates.io:lazy-regex | - | Lazy-compiled cached regular expression helpers (isMatch, find, replace, replaceAll, remo… | `LazyRegex`, `init`, `get`, `isMatch`, `find` |
| `ldapjs` | npm:ldapjs, crates.io:ldap3 | `ldap-dn` | Zero-heap RFC 4514 LDAP Distinguished Name parser, value escaper/unescaper, validator, an… | `RdnAttr`, `isWs`, `isValidAttrType`, `isEscapedAt`, `hasValidEscapes` |
| `levn` | npm:levn | - | Zero-heap Light Value Notation (levn) scalar, list, and object parser | `LevnKind`, `LevnValue`, `LevnPair`, `lvnMakeInvalid`, `lvnTryParseNumber` |
| `lexical` | crates.io:lexical | - | High-performance number-to-string and string-to-number conversion facade with configurabl… | `ErrorCode`, `Error`, `init`, `isOverflow`, `isUnderflow` |
| `lexical-parse-float` | crates.io:lexical-parse-float | `lexical-parse-integer`, `lexical-util` | Zero-allocation pure CP strict floating-point and radix integer string parser (rust-lexic… | `ParseFloatResult`, `ParseIntResult`, `lexpToLower`, `lexpEqIgnoreCase`, `lexpDecodeDigit` |
| `lexical-write-float` | crates.io:lexical-write-float, crates.io:dtoa-short | `lexical-write-integer` | Zero-allocation pure CP integer and floating-point formatter (rust-lexical lexical-write… | `validateAsciiOutput`, `lexwCopyStr`, `lexwWritePaddedU64`, `lexwWriteSpecialFloat`, `writeUintRadix` |
| `lilconfig` | npm:lilconfig | - | Zero-heap pure CP lightweight configuration explorer with JSON/JS defaults and custom loa… | `lilEndsWithIgnoreCase`, `lilBasename`, `lilIsNoExt`, `LilconfigOptions`, `defaults` |
| `link-cplusplus` | crates.io:link-cplusplus | - | Link libstdc++ or libc++ automatically or by explicit configuration on behalf of C++ libr… | `CppStdlib`, `resolveSelection`, `isConflictingRequest`, `defaultForHost` |
| `litrs` | crates.io:litrs | - | Zero-allocation Rust literal lexer, validator, and string unescaper (Rust litrs parity) | `LiteralKind`, `ParsedLiteral`, `ltrInvalid`, `ltrStrEq`, `ltrIsIdentStart` |
| `load-json-file` | npm:load-json-file | - | Read and parse a JSON file with UTF-8 BOM stripping | `LoadJsonOptions`, `parseJsonBuffer`, `loadJsonFileSync`, `loadJsonFile` |
| `load-tsconfig` | npm:load-tsconfig | - | Load tsconfig.json with JSONC stripping and extends resolution (npm load-tsconfig 1:1 por… | `TsConfigResult`, `emptyObject`, `jsoncParse`, `joinDup`, `checkFileOrJson` |
| `local-pkg` | npm:local-pkg | - | Resolve local installed package directories and package.json metadata | `Platform`, `PackageResolvingOptions`, `PackageInfo`, `deinit`, `parentDir` |
| `lunr` | npm:lunr | `flexsearch`, `minisearch` | Zero-allocation in-memory inverted index and BM25 full-text search engine with prefix mat… | `SearchHit`, `DocMeta`, `TermEntry`, `Posting`, `fnv1aLower` |
| `markdown-extensions` | npm:markdown-extensions | - | List of Markdown file extensions and lookup helpers | `isMarkdownExtension`, `isMarkdownPath` |
| `markdown-table` | npm:markdown-table | - | Zero-heap GFM Markdown table renderer with automatic column width calculation and alignme… | `TableAlign`, `mdtbWriteByte`, `mdtbWriteStr`, `mdtbWriteRepeat`, `mdtbGetAlign` |
| `marked` | npm:marked | `markdown-it`, `remark` | Zero-heap CommonMark/GFM Markdown to HTML compiler and plain-text stripper in pure CP wit… | `MarkedOptions`, `defaultMarkedOptions`, `mkdWriteByte`, `mkdWriteStr`, `mkdWriteEscaped` |
| `maybe-uninit` | crates.io:maybe-uninit | - | Explicitly uninitialized memory wrapper MaybeUninit(T) and slice/array helpers in pure CP… | `MaybeUninit`, `CheckedMaybeUninit`, `writeSlice`, `fillSlice`, `zeroSlice` |
| `memfs` | npm:memfs | - | In-memory POSIX filesystem in pure CP (Volume, Superblock, Node, Link, File, Stats, Diren… | `FsConstants`, `Encoding`, `flagsToNumber`, `flagsCanRead`, `flagsCanWrite` |
| `metaphone` | npm:metaphone | `double-metaphone` | Zero-allocation Lawrence Philips Metaphone English phonetic encoding algorithm in pure CP | `isVowel`, `metaphone`, `soundsLike` |
| `metro-config` | npm:metro-config | - | Metro bundler configuration loader, defaults, exclusion list, and config merger | `TlsConfig`, `KeyValueStr`, `ResolverConfig`, `SerializerConfig`, `ServerConfig` |
| `metro-minify-terser` | npm:metro-minify-terser | - | Metro bundler minifier adapter powered by terser with source map composition | `TerserOutputConfig`, `TerserMangleConfig`, `TerserSourceMapConfig`, `TerserConfig`, `MinifierOptions` |
| `micromatch` | npm:micromatch | - | Zero-allocation glob matching suite (npm micromatch v4 parity) with brace range expansion… | `mmHasBrace`, `mmCountLeadingNeg`, `mmMatchPositiveExpanded`, `mmWriteWrapped`, `mmContainsSinglePositive` |
| `minijinja` | crates.io:minijinja | - | A powerful but minimal dependency template engine for CP based on Jinja2 — 1:1 port of cr… | `render` |
| `minimatch` | npm:minimatch | `micromatch` | Minimal matching utility converting glob expressions (clean-room CP implementation of npm… | `MinimatchOptions`, `defaults`, `miniToPico`, `isCommentPattern`, `isNegatedPattern` |
| `minimist-options` | npm:minimist-options | - | Ergonomic option schema normalizer for minimist (string, boolean, number, array, alias, d… | `DefaultKind`, `DefaultValue`, `fromStr`, `fromBool`, `fromNum` |
| `minipass` | npm:minipass | - | Zero-allocation fixed-capacity ring-buffer byte stream with synchronous backpressure and… | `mpassMin`, `MinipassStream`, `new`, `bufferedBytes`, `freeSpace` |
| `minipass-collect` | npm:minipass-collect | - | A Minipass stream that collects all data into a single chunk | `Collect`, `init`, `deinit`, `write`, `end` |
| `minipass-flush` | npm:minipass-flush | - | A Minipass stream that calls a flush function before emitting end | `Flush`, `init`, `write`, `read`, `emitEnd` |
| `minipass-pipeline` | npm:minipass-pipeline | - | Create a pipeline of streams using Minipass | `Stage`, `init`, `write`, `read`, `end` |
| `minipass-sized` | npm:minipass-sized | - | A Minipass stream that raises an error if you get a different number of bytes than expect… | `SizeError`, `init`, `formatMessage`, `MinipassSized`, `write` |
| `module-details-from-path` | npm:module-details-from-path | - | Zero-heap node_modules and cap_modules path parser extracting package name, basedir, and… | `ModuleDetails`, `mdfpIsSep`, `mdfpMatchDir`, `mdfpSkipSeps`, `mdfpFindSep` |
| `mri` | npm:mri, crates.io:lexopt | `pico-args`, `yargs-parser` | Zero-allocation POSIX/GNU CLI argument parser (--flag, --key=val, --key val, -abc short c… | `ParsedArg`, `strEq`, `parseArgs`, `hasFlag`, `getOption` |
| `ndjson` | npm:ndjson | - | Zero-heap NDJSON / JSON Lines streaming incremental line splitter, scanner, and writer wi… | `NdjsonLine`, `isBlankSlice`, `nextLine`, `countLines`, `NdjsonSplitter` |
| `node-gyp` | npm:node-gyp | - | Node.js native addon build tool (configure, build, install, Python/VS toolchain discovery… | `GypCommand`, `resolveCommand`, `commandName`, `GypOpts`, `TodoItem` |
| `nom` | crates.io:nom | `nom-parser` | Zero-allocation streaming parser combinator primitives (tag, tagNoCase, take, takeUntil… | `ParseRes`, `IntRes`, `UintRes`, `nomFail`, `nomOk` |
| `nom-locate` | crates.io:nom_locate | `nom_locate` | Special input span type tracking byte offset, line number, column, and extra metadata for… | `Location`, `eql`, `ColumnInfo`, `ElementIter`, `init` |
| `num-rational` | crates.io:num-rational | - | Zero-allocation exact rational number (Ratio64) arithmetic library with canonical reducti… | `nratAbsU64`, `nratReduce`, `Ratio64`, `new`, `fromInt` |
| `object-hash` | npm:object-hash | - | Zero-allocation deterministic order-independent structured object hasher using FNV-1a 64… | `HashField`, `ohshFnvOffset`, `ohshFnvPrime`, `ohshFeedByte`, `ohshFeedBytes` |
| `oniguruma-parser` | npm:oniguruma-parser | - | Parser, tokenizer, AST generator, traverser, and optimizer for Oniguruma regular expressi… | `UnicodePropertyAlias`, `isPosixClass`, `slugifyUnicodeName`, `resolveUnicodePropertyAlias`, `shortenUnicodeProperty` |
| `oniguruma-to-es` | npm:oniguruma-to-es | - | Convert Oniguruma regular expressions to native JavaScript / ECMAScript RegExp patterns a… | `RegExpDetails`, `toRegExpDetails`, `toRegExp` |
| `owned-ttf-parser` | crates.io:owned_ttf_parser | `owned_ttf_parser` | Extends ttf_parser with an owned version of Face (OwnedFace) and PreParsedSubtables — 1:1… | `FaceParsingError`, `TableSlice`, `bytes`, `VariationCoord`, `FaceResult` |
| `page-size` | crates.io:page_size | `page_size` | - | `get`, `get_granularity`, `getGranularity`, `resetCache`, `isPageAligned` |
| `parse-display` | crates.io:parse-display | - | Format-template Display/FromStr parser and formatter with case-style conversion and FromS… | `ParseError`, `init`, `withMessage`, `eql`, `description` |
| `parse-json` | npm:parse-json, npm:json-parse-even-better-errors | - | Zero-allocation RFC 8259 JSON diagnostic validator with line/column locations and codeFra… | `JsonDiagKind`, `JsonDiagResult`, `PjsParser`, `PjsLoc`, `PjsLineSpan` |
| `parse-svg-path` | npm:parse-svg-path | `svg-path-parser`, `svgtypes` | Zero-allocation SVG path `d` attribute parser, bounding box calculator, and canonical for… | `PathCmd`, `empty`, `ParsedPath`, `invalid`, `cmdAt` |
| `parse-zoneinfo` | crates.io:parse-zoneinfo | - | - | `lineErrorMessage`, `isLeap`, `parse`, `eql`, `asNumber` |
| `path-clean` | crates.io:path-clean | - | Zero-heap lexical POSIX path cleaner following Go filepath.Clean / Rust path-clean semant… | `pclByteAt`, `pclCleanTwo`, `cleanPath`, `cleanJoin`, `isClean` |
| `path-key` | npm:path-key | `env-path-key` | Zero-heap cross-platform PATH environment variable key lookup and PATH list splitting mat… | `PathSpan`, `EnvPair`, `PathKeyOptions`, `isWindowsPlatform`, `isPathKeyName` |
| `path-root-regex` | npm:path-root-regex | - | Regular expression for getting the root of a posix or windows filepath | `PathRootMatch`, `isSlash`, `pathRootRegex`, `matchPathRoot`, `execPathRoot` |
| `peg` | crates.io:peg | - | Parsing Expression Grammar (PEG) parser engine and runtime re-exports in pure CP (1:1 por… | `Grammar`, `init`, `deinit`, `addExpr`, `literal` |
| `peg-runtime` | crates.io:peg-runtime | - | Support types for rust-peg parsers | `Matched`, `RuleResult`, `LineCol`, `init`, `eql` |
| `pep440_rs` | crates.io:pep440_rs | `pep440-rs` | Zero-heap PEP 440 Python version parser, total-order comparator, and specifier matcher in… | `PreKind`, `Pep440Version`, `pepInvalid`, `pepIsDigit`, `pepIsSpace` |
| `picomatch` | npm:picomatch | - | Zero-allocation glob matcher & static base scanner (npm picomatch v4 parity) with globsta… | `PicoOptions`, `defaults`, `pmCharEq`, `pmBasenameSlice`, `pmIsLeadingDot` |
| `pkg-dir` | npm:pkg-dir | - | Zero-heap Node.js/CP package root directory finder locating nearest ancestor package.json… | `pkdPush`, `packageDirectoryInList`, `capPackageDirectoryInList`, `packageDirectoryBounded` |
| `pkg-types` | npm:pkg-types | - | Zero-heap package.json and cap.json manifest parser and package name validator | `PkgManifest`, `PkgNameParts`, `pkgtIsSpace`, `pkgtSkipSpace`, `pkgtStrEq` |
| `pkg-up` | npm:pkg-up | - | Find the closest package.json file by walking up parent directories (reuses find-up) | `pkgUp`, `pkgUpSync` |
| `plist` | crates.io:plist | - | Zero-allocation Apple XML Property List (.plist) dictionary parser and serializer in pure… | `PlistValKind`, `PlistValue`, `plstInvalid`, `plstEq`, `plstStartsAt` |
| `postcss` | npm:postcss | `css-tree`, `lightningcss` | Zero-heap CSS AST parser, query/mutation engine, and serializer for CP (clean-room MIT im… | `pcCopyTrimmed`, `pcAppendSlice`, `pcAppendByte`, `pcIsDeclAtRule`, `PostCssDecl` |
| `postcss-value-parser` | npm:postcss-value-parser | `css-unit-converter`, `parse-css-dimension` | Zero-allocation CSS dimension, length, angle, time, and resolution parser and unit conver… | `CssUnitKind`, `CssDimension`, `CssContext`, `defaultCtx`, `invalidDim` |
| `prettier` | npm:prettier | - | Zero-heap JSON and CSS pretty-printer formatter (clean-room CP implementation inspired by… | `FormatOptions`, `defaults`, `pfIsSpace`, `pfPushByte`, `pfPushIndent` |
| `pretty-env-logger` | crates.io:pretty_env_logger | `pretty_env_logger` | A logger configured via an environment variable with colored log levels and aligned modul… | `Level`, `LevelFilter`, `LogRecord`, `StyledLevel`, `ModuleFilter` |
| `prodash` | crates.io:prodash | - | A dashboard for visualizing progress of asynchronous and possibly blocking tasks with hie… | `List`, `new`, `deinit`, `clear`, `isEmpty` |
| `prosemirror-model` | npm:prosemirror-model | - | ProseMirror's document model: Schema, Node, Fragment, Mark, ResolvedPos, Slice, ContentMa… | `AttrKind`, `AttrValue`, `initNull`, `initBool`, `initInt` |
| `proto3-json-serializer` | npm:proto3-json-serializer | - | Proto3 canonical JSON serializer and deserializer supporting Well-Known Types (Any, Times… | `JsonKind`, `JsonField`, `JsonValue`, `nullVal`, `boolVal` |
| `prr` | npm:prr | - | A better Object.defineProperty() descriptor configuration builder | `DescriptorOptions`, `PropertyDescriptor`, `parseFlags`, `makeOptions`, `makeOptionsStr` |
| `publicsuffix` | crates.io:publicsuffix, npm:tldts-core | - | Zero-heap pure-CP Public Suffix List (PSL) parser for eTLD and registrable domain extract… | `pslToLower`, `pslIsLabelChar`, `pslBufEqLowerStr`, `pslCountPatternLabels`, `pslMatchSuffixPattern` |
| `pulldown-cmark-escape` | crates.io:pulldown-cmark-escape | - | An escape library for HTML created in the pulldown-cmark project — 1:1 port of crates.io… | `createHtmlEscapeTable`, `StringWriter`, `init`, `initCapacity`, `deinit` |
| `ramda` | npm:ramda | - | Practical functional programming library for CP: Math, Logic, Relation, String, List, Obj… | `ValueKind`, `ObjEntry`, `PathSegKind`, `PathSegment`, `fromKey` |
| `read-pkg` | npm:read-pkg | - | Zero-allocation package.json / cap.json parser and normalizer for CP, reusing normalize-p… | `ReadPkgResult`, `rpkgIsSpace`, `rpkgStrEq`, `rpkgStartsWithAt`, `rpkgIsValueBoundary` |
| `read-pkg-up` | npm:read-pkg-up | - | Zero-allocation upward package.json finder, parser, and normalizer for CP, reusing find-u… | `PkgFileEntry`, `ReadPkgUpOptions`, `PkgQuickMeta`, `ReadPkgUpResult`, `parentDir` |
| `reading-time` | npm:reading-time | `text-statistics`, `word-count` | Zero-allocation bilingual EN/CJK document statistics, reading-time estimator, and LLM tok… | `TextStats`, `empty`, `DecodedChar`, `decodeUtf8`, `isCjkChar` |
| `redis-parser` | npm:redis-parser | - | The nodejs redis protocol parser. (npm redis-parser 1:1 port in pure CP) | `ReplyError`, `init`, `deinit`, `ParserError`, `ParserOptions` |
| `regex` | crates.io:regex | `regex-automata`, `regex-syntax` | PCRE2 10.44 Perl-compatible regular expression engine with SLJIT native JIT acceleration | `cp_pcre2_compile`, `cp_pcre2_match`, `cp_pcre2_free`, `cp_pcre2_is_jit`, `cp_pcre2_version` |
| `regex-escape` | crates.io:regex-escape | - | Zero-heap regular expression literal escaper, character-class escaper, unescaper, and met… | `isMetaChar`, `isEscapeTarget`, `needsEscape`, `escapedLen`, `escapeRegex` |
| `regex-lite` | crates.io:regex-lite | - | Zero-allocation linear-time Thompson NFA regex engine (Rust regex-lite v0.1 parity) compo… | `RegexMatch`, `len`, `RlInst`, `RlClass`, `RlCompileCtx` |
| `regex-recursion` | npm:regex-recursion | - | Support recursion in regular expressions via bounded-depth expansion (npm regex-recursion… | `RecursionMode`, `CaptureTransfer`, `RecursionOptions`, `RecursionResult`, `deinit` |
| `regex-syntax` | crates.io:regex-syntax | - | Zero-allocation regular expression syntax validator, metacharacter escaper, and literal p… | `parse`, `isWordCharacter`, `tryIsWordCharacter`, `isEscapeableCharacter` |
| `rehype` | npm:rehype | `hast` | Zero-allocation HAST (Hypertext Abstract Syntax Tree) builder & HTML5 serializer (npm reh… | `rhWriteByte`, `isVoidElement`, `HastAttr`, `HastNode`, `rhMakeNode` |
| `resolv-conf` | crates.io:resolv-conf | - | Zero-heap POSIX /etc/resolv.conf DNS resolver configuration parser | `ResolvConfig`, `defaultResolvConfig`, `parseResolvConf` |
| `resp` | crates.io:resp | `redis-parser`, `resp2` | Zero-heap Redis RESP2 wire protocol streaming frame parser and command encoder | `RespFrame`, `makeFrame`, `IntResult`, `parseI64`, `findCrlf` |
| `retain-mut` | crates.io:retain_mut | `retain_mut` | Provides retainMut operations for ArrayList, slices, RingDeque, and BoundedDeque passing… | `BackshiftGuard`, `processLoop`, `processLoopCtx`, `retainMutSlice`, `retainMutSliceCtx` |
| `rle-decode-fast` | crates.io:rle-decode-fast | `packbits`, `rle` | Zero-allocation Apple/TIFF PackBits byte run-length compression and Prometheus/Gorilla-st… | `encodePackBits`, `decodePackBits`, `encodeDeltaI64`, `decodeDeltaI64`, `encodeDeltaOfDeltaI64` |
| `romans` | npm:romans, crates.io:roman | `roman-numerals` | Zero-allocation strict Roman numeral (1..3999) bidirectional parser, validator, and forma… | `MIN_ROMAN`, `MAX_ROMAN`, `MAX_ROMAN_LEN`, `romanCharValue`, `romanLen` |
| `ron` | crates.io:ron | - | Zero-heap Rusty Object Notation (RON) lexer and top-level field extractor in pure CP | `RonTokenKind`, `RonToken`, `ronpIsWs`, `ronpIsDigit`, `ronpIsHexDigit` |
| `roughjs` | npm:roughjs | - | Sketchy hand-drawn graphics generator with deterministic PRNG, hachure/cross-hatch/zigzag… | `opsToPath`, `RoughGenerator`, `init`, `newSeed`, `resolveOptions` |
| `rs_merkle` | crates.io:rs_merkle | `merkle`, `merkletreejs` | Zero-allocation RFC 6962 domain-separated SHA-256 Merkle tree and inclusion proof verifie… | `Hash32`, `equals`, `toHex`, `hexLower`, `zeroHash` |
| `rss` | crates.io:rss | `feed-rs`, `rss-parser` | Zero-allocation RSS 2.0 XML feed generator and CDATA-aware tag extractor in pure CP | `RssChannel`, `RssItem`, `pushSlice`, `pushXmlEscaped`, `pushTag` |
| `s2` | crates.io:s2 | - | Zero-heap Google S2 spherical geometry: 64-bit S2CellId face/level/parent/child/contains… | `LatLng`, `fromDegrees`, `isValid`, `latRad`, `lngRad` |
| `safe-regex` | npm:safe-regex | - | Detect potentially catastrophic exponential-time regular expressions via star-height and… | `AnalyzerOptions`, `init`, `SafeRegexOptions`, `RegexMetrics`, `RegexParser` |
| `safe-regex2` | npm:safe-regex2 | - | Detect potentially catastrophic exponential-time regular expressions (reuses safe-regex s… | `SafeRegexOptions`, `withLimit`, `RegExpLike`, `init`, `WalkState` |
| `saxes` | npm:saxes, npm:sax | - | Zero-allocation streaming SAX XML 1.0 event parser with tag stack validation and entity d… | `XmlEventKind`, `XmlAttr`, `XmlEvent`, `saxEmptyAttrs`, `saxMakeEvent` |
| `sct` | crates.io:sct | - | Zero-allocation RFC 6962 Certificate Transparency Signed Certificate Timestamp (SCT) pars… | `SctVersion`, `HashAlgorithm`, `SignatureAlgorithm`, `SignedCertificateTimestamp`, `sctInvalid` |
| `semver` | npm:semver, crates.io:semver-range | `node-semver`, `semver-parser`, `semver-rs` | Unified zero-heap SemVer 2.0.0 parser, comparator, npm range evaluator, and Rust Cargo Ve… | `svrIsIdentChar`, `svrIsWildcardStr`, `svrParseU32Strict`, `svrIsAllDigits`, `svrValidatePre` |
| `semver-diff` | npm:semver-diff | - | Zero-allocation SemVer upgrade diff classifier (major, minor, patch, pre*, build) and bre… | `DIFF_NONE`, `DIFF_MAJOR`, `DIFF_MINOR`, `DIFF_PATCH`, `DIFF_PREMAJOR` |
| `serde-regex` | crates.io:serde_regex | `serde_regex` | A serde wrapper that (de)serializes regexes as strings (1:1 port of crates.io/serde_regex) | `Regex`, `new`, `asStr`, `isMatch`, `BytesRegex` |
| `simple-plist` | npm:simple-plist | - | Apple XML and binary (.plist) reader and writer in pure CP (npm/simple-plist 1:1 port) | `PlistFormat`, `detectFormat`, `skipWs`, `unescapeXml`, `appendEscapedXml` |
| `simple-statistics` | npm:simple-statistics | `stats`, `welford` | Zero-heap Welford online statistics, Chan parallel merge, descriptive slice stats, covari… | `absF64`, `sqrtF64`, `OnlineStats`, `new`, `push` |
| `simplecss` | crates.io:simplecss | - | A simple CSS 2 parser and selector (pure CP 1:1 port of crates.io/simplecss) | `Declaration`, `eql`, `Rule`, `deinit`, `clone` |
| `skiplist` | crates.io:skiplist | `crossbeam-skiplist` | Zero-allocation static-pool deterministic skip list (O(log N) ordered map, lowerBound, ra… | `SkipEntry`, `none`, `SkipNode`, `emptyNode`, `SkipList` |
| `space-separated-tokens` | npm:space-separated-tokens | `comma-separated-tokens` | Zero-allocation HTML/SVG space-separated and comma-separated token list parser and serial… | `parseSpaceTokens`, `parse`, `countTokens`, `tokenAt`, `hasSpaceToken` |
| `spinning-top` | crates.io:spinning_top | `spinning_top` | Simple atomic spinlocks (Mutex and RwLock with upgradable guards and exponential backoff)… | `Spin`, `init`, `relax`, `reset`, `spinCount` |
| `ssri` | npm:ssri | `subresource-integrity` | Zero-allocation W3C Subresource Integrity (SRI) parser, validator, constant-time matcher… | `SriAlgo`, `SriHash`, `SriIntegrity`, `get`, `isEmpty` |
| `stack-utils` | npm:stack-utils | - | Zero-heap V8 stack trace line parser extracting function name, file path, line, column, a… | `StackFrame`, `stkuInvalid`, `stkuParseLoc`, `parseStackLine` |
| `stream-json` | npm:stream-json | - | Incremental streaming JSON/JSONC/JSONL tokenizer, assembler, disassembler, stringer, path… | `parseTokens`, `parseJsoncTokens`, `assembleJson`, `disassembleValue`, `stringifyTokens` |
| `strnum` | npm:strnum | - | Zero-heap configurable string-to-number parser for CP (clean-room MIT implementation of n… | `StrNumOptions`, `StrNumResult`, `snumInvalid`, `snumIsSpace`, `snumHexDigit` |
| `structmeta` | crates.io:structmeta | - | Parse Rust attribute arguments into typed structs (Flag, NameValue, NameArgs, Name, ToTok… | `TokenField`, `plain`, `withOpen`, `withClose`, `wrapped` |
| `subtitle` | npm:subtitle | `srt-parser-2`, `webvtt-parser` | Zero-heap SRT & WebVTT subtitle parser, timecode formatter, cue time-shifter, and SRT<->V… | `SubtitleFormat`, `Cue`, `CueList`, `parseUint`, `parseTimestampMs` |
| `superjson` | npm:superjson | - | Safely serialize JavaScript expressions to a superset of JSON, which includes Dates, BigI… | `DoubleIndexedKV`, `deinit`, `set`, `getByKey`, `getByValue` |
| `sval-json` | crates.io:sval_json | `sval_json` | Serde-compatible JSON serialization for sval streaming values with JSON_VALUE, JSON_TEXT… | `OwnedJsonResult`, `deinit`, `asStr`, `streamToString`, `streamToVec` |
| `svg-parser` | npm:svg-parser | - | Create a JSON-friendly object from an SVG string | `Location`, `LocateOptions`, `CroppedLine`, `Property`, `Node` |
| `symbol-observable` | npm:symbol-observable | - | Symbol.observable ponyfill and canonical observable symbol descriptor | `ObservableSymbolKind`, `ObservableSymbol`, `toString`, `eql`, `SymbolHost` |
| `symlink` | crates.io:symlink | - | Small cross-platform library for creating and removing file and directory symlinks | `symlinkAuto`, `symlinkFile`, `symlinkDir`, `symlinkAt`, `removeSymlinkFile` |
| `taffy` | crates.io:taffy | `@cap/taffy`, `moli-layout`, `yoga-layout` | 1:1 pure CP CSS layout engine (Block, Flexbox, CSS Grid, Table, Float) with 68 CSS parser… | `AbstractAxis`, `MinMax`, `from`, `FloatInsets`, `zero` |
| `terser` | npm:terser | `uglify-js` | Zero-allocation lexer-safe JS/TS/CSS code minifier (npm terser parity) preserving strings… | `MinifyOptions`, `defaults`, `MinifyStats`, `tmIsSpace`, `tmIsWord` |
| `thunky` | npm:thunky | - | Delay the evaluation of a paramless function and cache the result with error-retry | `ThunkState`, `Thunk` |
| `timeago.js` | npm:timeago.js | `chrono-humanize`, `javascript-time-ago`, `timeago` | Zero-allocation deterministic relative time formatter (EN/ZH, Long/Short/Compact) | `TimeagoLocale`, `TimeagoStyle`, `TimeUnit`, `ScaledDelta`, `absU64` |
| `tinytemplate` | crates.io:tinytemplate | `handlebars-rs`, `tera` | Zero-allocation Mustache/Handlebars-compatible template engine with default HTML XSS esca… | `VarEntry`, `ListMeta`, `ListItemEntry`, `BlockKind`, `BlockFrame` |
| `to-fast-properties` | npm:to-fast-properties | - | Force fast-mode property layout normalization on objects and maps | `FastObjectState`, `init`, `toFastProperties`, `toFastMap` |
| `to-regex-range` | npm:to-regex-range | `regex-range` | Zero-allocation numeric range to compact regex pattern compiler and numeric range matcher | `TrrBufWriter`, `bwPush`, `countDigits`, `absI64ToU64`, `trrWriteU64` |
| `topological-sort` | crates.io:topological-sort | `toposort` | Zero-allocation deterministic Kahn topological sort, cycle detection, and parallel DAG le… | `TopoResult`, `empty`, `clampNodes`, `TopoGraph`, `init` |
| `tree-dump` | npm:tree-dump | - | Unicode box-drawing hierarchical tree, binary tree, and indented JSON formatter | `TreeNode`, `leaf`, `branch`, `toString`, `pushLine` |
| `tsconfck` | npm:tsconfck | - | Utility to find and parse tsconfig.json files with JSONC conversion, extends chains, ${co… | `getGlobalIo`, `CachedParseEntry`, `OptPath`, `TSConfckCache`, `init` |
| `tsconfig-paths` | npm:tsconfig-paths | - | Zero-allocation TypeScript tsconfig.json baseUrl + paths alias wildcard matcher and path… | `PathRule`, `empty`, `PatternMatch`, `none`, `CandidateList` |
| `unc-path-regex` | npm:unc-path-regex | - | Regular expression for testing if a file path is a windows UNC file path | `uncPathRegex`, `matchUncPath`, `testUncPath` |
| `unenv` | npm:unenv | - | Universal JavaScript/Node.js runtime polyfills, mocks, and environment presets (nodeless… | `isNodeBuiltin`, `isUnenvImplemented`, `Preset`, `init`, `deinit` |
| `unflatten` | npm:unflatten | `flat` | Zero-allocation nested JSON flatten & unflatten library (npm flat/unflatten parity) with… | `FlatOptions`, `defaults`, `FlatEntry`, `ufStrEq`, `ufCopyBuf` |
| `unic-ucd-ident` | crates.io:unic-ucd-ident | - | UNIC — UCD — Identifier Properties (XID_Start, XID_Continue, ID_Start, ID_Continue, Patte… | `PredicateBinaryProperty`, `xidStartPred`, `xidContinuePred`, `isXidStart`, `isXidContinue` |
| `unicode-width` | crates.io:unicode-width, npm:eastasianwidth | `char-width`, `east-asian-width`, `fullwidth`, `wcwidth` | Zero-allocation Unicode 15.1 East Asian Width & terminal display column width calculator… | `uwNextCodepoint`, `uwIsZeroWidth`, `uwIsWide`, `uwIsAmbiguous`, `charWidth` |
| `urn-lib` | npm:urn-lib, crates.io:urn | `urn-parser` | Zero-allocation RFC 8141 Uniform Resource Name (URN) parser, equivalence comparator, and… | `Urn`, `invalidUrn`, `urnIsSpace`, `isValidNid`, `parseUrn` |
| `vcard` | crates.io:vcard | `vcards-js`, `vcf` | Zero-allocation RFC 6350 vCard 4.0 (.vcf) contact generator and parser | `isSpaceOrTab`, `VCardData`, `ParsedVCard`, `writeRaw`, `writeEscaped` |
| `version-compare` | crates.io:version-compare | - | - | `VersionCmp`, `VcSeg`, `VcParsed`, `vcIsSep`, `vcTagRank` |
| `vte` | crates.io:vte | - | Zero-allocation ANSI/VT100 terminal escape sequence state machine parser (Paul Williams m… | `VteActionKind`, `VteState`, `VteEvent`, `vtepZeroParams`, `vtepZeroOsc` |
| `wast` | crates.io:wast | - | WebAssembly text format (WAT/WAST) lexer, parser, name resolver, and binary encoder for C… | `watToWasm`, `watToWasmWithOptions`, `parseModuleFromBuffer`, `parseComponentFromBuffer`, `parseWastFromBuffer` |
| `web-atoms` | cp-native | - | HTML5/SVG/MathML/XML namespace atoms, C1 replacements, and complete 2,231-entry named cha… | `c1Replacement`, `NamespaceEntry`, `namespaceUrl`, `namespacePrefix`, `CodepointPair` |
| `window-vibrancy` | crates.io:window-vibrancy | - | Cross-platform window vibrancy, blur, acrylic, Mica, Tabbed, and macOS Liquid Glass effec… | `WindowHandleKind`, `RawWindowHandle`, `win32`, `appKit`, `xlib` |
| `winnow` | crates.io:winnow | `winnow-parser` | Zero-allocation byte-level zero-copy parser combinators (winnow / nom parity) with rollba… | `Cursor`, `new`, `remaining`, `isEmpty`, `peek` |
| `xcursor` | crates.io:xcursor | - | X11 cursor binary file format parser (header, TOC, image chunks, comment chunks) and curs… | `CursorFormat`, `IconWithDepth`, `deinit`, `SearchPathsEnvironment`, `get` |
| `xdg-basedir` | npm:xdg-basedir | - | Get XDG Base Directory paths (xdgData, xdgConfig, xdgState, xdgCache, xdgRuntime, xdgData… | `XdgEnv`, `fromProcess`, `getEnvSlice`, `xdgData`, `xdgConfig` |
| `xml` | npm:xml | - | Fast declarative XML serializer and builder with attributes, CDATA, XML declaration, inde… | `Attr`, `new`, `DeclarationOptions`, `XmlOptions`, `resolveIndent` |
| `xmlwriter` | crates.io:xmlwriter | - | A simple, streaming, partially-validating XML writer with configurable indentation, quoti… | `Options`, `default`, `State`, `DepthData`, `XmlWriter` |
| `xpath` | npm:xpath | - | DOM 3 XPath 1.0 implementation and helper in pure CP with full lexer, AST parser, 13 axes… | `EvaluateOptions`, `XPathResult`, `deinit`, `singleNodeValue`, `snapshotLength` |
| `yargs-parser` | npm:yargs-parser | - | Zero-allocation CLI argument parser (npm yargs-parser parity) with long/short flags, --no… | `ParsedItem`, `ParsedEntry`, `ypIsNegativeNumber`, `ypFormatInt`, `ypIsFlagToken` |
| `yn` | npm:yn | - | Zero-allocation parser for yes/no boolean strings (y/yes/true/1/on/n/no/false/0/off) with… | `yn`, `ynLenient`, `ynDefault` |
| `youch-core` | npm:youch-core | - | Headless error parser that parses stack traces and reads source file chunks around error… | `FrameType`, `FileType`, `Chunk`, `SourceContent`, `SourceFile` |

## 6. Compression, Archive & Binary Encoding

> 压缩 / 归档 / 二进制编解码（共 106 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/lz4` | c:lz4 | `lz4` | Extremely fast lossless compression (LZ4 & LZ4-HC) native C binding | `LZ4_versionNumber`, `LZ4_compressBound`, `LZ4_compress_default`, `LZ4_compress_fast`, `LZ4_compress_HC` |
| `@cap/snappy` | c++:snappy | `snappy` | Google Snappy 1.2.1 fast compression/decompression library (Kafka/Parquet/LevelDB/RocksDB) | `snappy_compress`, `snappy_uncompress`, `snappy_max_compressed_length`, `snappy_uncompressed_length`, `snappy_validate_compressed_buffer` |
| `@cap/utf8proc` | c:utf8proc | `utf8proc` | Clean Unicode 16.0 normalization (NFC/NFD/NFKC/NFKD), case-folding & charwidth library | `utf8proc_version`, `utf8proc_unicode_version`, `utf8proc_charwidth`, `utf8proc_tolower`, `utf8proc_toupper` |
| `@cap/util-core` | cp-native | - | Pure-CP Strict-RAII core utility suite: path normalization, sampled checksums, base64/slu… | `std`, `MAX_LINE_NUMBER`, `DEFAULT_SAMPLED_CHECKSUM_LIMIT`, `SAMPLED_CHUNK_SIZE`, `DEFAULT_FLOCK_STALE_MS` |
| `@jridgewell/sourcemap-codec` | npm:@jridgewell/sourcemap-codec, crates.io:vlq | `source-map-js`, `vlq` | Zero-heap Source Map v3 Base64 VLQ (Variable-Length Quantity) signed integer sequence enc… | `DecodeResult`, `b64Char`, `b64Val`, `encodeOne`, `decodeOne` |
| `adm-zip` | npm:adm-zip | - | ZIP archive creation, manipulation, encryption, and extraction | `AdmZipOptions`, `AddFileOptions`, `EntryInfo`, `AdmZip`, `init` |
| `aligned` | crates.io:aligned | - | A newtype with static alignment of at least A bytes (A1, A2, A4, A8, A16, A32, A64 and Al… | `A1`, `A2`, `A4`, `A8`, `A16` |
| `ar-archive-writer` | crates.io:ar_archive_writer | `ar_archive_writer` | Write Unix/BSD/Darwin/COFF/AIX-Big ar archives and Windows COFF import libraries in pure… | `ArchiveKind`, `BigArMemHdrType`, `FixLenHdr`, `alignTo`, `offsetToAlignment` |
| `ascii85` | npm:ascii85, crates.io:ascii85 | - | Zero-allocation Adobe Ascii85 (PostScript / PDF base-85 with 'z' zero compression and <~.… | `buildA85DecLut`, `a85IsSpace`, `maxEncodedLen`, `encode`, `decode` |
| `asn1` | npm:asn1 | - | ASN.1 BER reader and writer in pure CP (clean-room MIT port of npm asn1) | `Ber`, `Reader`, `Writer`, `WriterOptions`, `Types` |
| `asn1.js` | npm:asn1.js | - | ASN.1 DER & PEM encoder, decoder, reporter, buffer, and declarative schema engine | `TagClass`, `tagClassToName`, `tagClassFromName`, `tagClassFromBits`, `DerTag` |
| `asn1js` | npm:asn1js | - | ASN.1 BER/DER encoder, decoder, and schema validator in pure CP | `EncodingRules`, `BlockKind`, `blockKindName`, `ViewWriter`, `init` |
| `atoi` | crates.io:atoi | `atoi_simd` | Zero-heap overflow-checked integer parsing directly from byte slices (base 10, 16, 2..36)… | `ParseU64Result`, `ParseI64Result`, `digitVal`, `fromRadixU64`, `fromRadix10U64` |
| `base64ct` | crates.io:base64ct, npm:base64-arraybuffer | `base64-ct`, `ct-base64` | Pure CP zero-allocation constant-time (table-free) Base64 encoder and strict canonical de… | `DecodeResult`, `b64ctInRange`, `b64ctEq`, `b64ctEncode6Std`, `b64ctEncode6Url` |
| `base64id` | npm:base64id | - | Generates a base64 id | `Base64Id`, `init`, `refillBuffer`, `getRandomBytesInto`, `getRandomBytes` |
| `bincode` | crates.io:bincode | `bincode-v2` | Zero-allocation bincode v2 compact binary serializer & zero-copy decoder (LE varint, ZigZ… | `OptStrResult`, `zigzagEncode`, `zigzagDecode`, `BincodeEncoder`, `init` |
| `bitflags` | crates.io:bitflags, npm:bitfield | `enumflags2` | Zero-heap 64-bit bitflags set algebra (contains, intersects, insert, remove, toggle, diff… | `Default`, `defaultVal`, `DebugFmt`, `fmtDebug`, `BinaryFmt` |
| `bitstream-io` | crates.io:bitstream-io | `bitstream` | Zero-allocation MSB-first & LSB-first BitReader and BitWriter supporting 0..64-bit reads… | `BitReadResult`, `BitReader`, `initMsb`, `initLsb`, `bitPosition` |
| `bitvec` | crates.io:bitvec | - | Zero-heap arbitrary-length bit vector with popcount, find-first-one, bitwise ops and shif… | `bvPopcountU64`, `BitVec512`, `new`, `withLen`, `len` |
| `bl` | npm:bl | - | Zero-heap segmented BufferList for streaming byte reads, big/little-endian integers, inde… | `blReadU16BE`, `blReadU16LE`, `blReadU32BE`, `blReadU32LE`, `BufferList` |
| `brotli` | npm:brotli | - | A pure CP port of devongovett/brotli.js — RFC 7932 Brotli compressor and decompressor wit… | `BrotliInput`, `init`, `remaining`, `read`, `reset` |
| `bs58` | crates.io:bs58 | - | Zero-allocation Base58 encoder/decoder supporting Bitcoin, Ripple, and Flickr alphabets w… | `Base58Alphabet`, `alphabetChars`, `charIndex`, `isValidBase58`, `encodeBase58With` |
| `bson` | npm:bson | - | A BSON parser and serializer with full MongoDB BSON 1.1 types, ObjectId, Long, Decimal128… | `BSON`, `calculateObjectSize`, `serialize`, `serializeWithBufferAndIndex`, `deserialize` |
| `bytemuck` | crates.io:bytemuck | - | Zero-heap safe POD byte reinterpretation, LE/BE integer/float byte casting, and alignment… | `CastSliceResult`, `isOk`, `checkCastLayout`, `isAligned`, `fillZeroed` |
| `bytes` | npm:bytes, crates.io:bytes | `bytes-rs`, `bytesize`, `humansize`, `pretty-bytes` | Unified zero-heap byte size parser/formatter (IEC KiB/MiB/GiB & SI KB/MB/GB) and zero-cop… | `bytUnitMultiplier`, `bytU64Len`, `parseBytes`, `parse`, `formatBytes` |
| `bytesize` | crates.io:bytesize | - | - | `bszWriteByte`, `bszUnitMultiplier`, `bszFormatScaled`, `formatSi`, `formatIec` |
| `bytestring` | crates.io:bytestring | - | UTF-8 encoded read-only string using Bytes as storage — 1:1 port of crates.io/bytestring | `Utf8Error`, `validUpTo`, `errorLen`, `eql`, `description` |
| `calver` | npm:calver | `calendar-version` | Zero-allocation Calendar Versioning (CalVer) parser, validator, comparator, bumper, and f… | `CalverFormat`, `Calver`, `invalid`, `cmpIgnoreCase`, `isLeapYear` |
| `camino` | crates.io:camino | `safe-path`, `utf8-path` | Zero-heap strictly validated UTF-8 path engine Utf8PathBuf (crates.io camino equivalent) | `CamSpan`, `CamCompStep`, `camTrimTrailingSlashes`, `camSliceEq`, `camIsDot` |
| `chardet` | npm:chardet | - | Zero-allocation character encoding detector (BOM, UTF-8, UTF-16/32, ASCII, Shift-JIS, GBK… | `DetectedCharset`, `CharsetMatch`, `charsetName`, `chdScoreShiftJis`, `chdScoreGbk` |
| `ciborium-ll` | crates.io:ciborium-ll | - | Zero-heap RFC 8949 low-level streaming CBOR encoder and decoder primitives in pure CP | `Simple`, `new`, `falseVal`, `trueVal`, `nullVal` |
| `crockford-base32` | npm:crockford-base32 | `base32-encode` | Zero-allocation Douglas Crockford Base32 encoder/decoder for 64-bit integers (with option… | `bcBuildDecode32Lut`, `bcBuildDecode37Lut`, `bcEncodeDigit32`, `bcEncodeCheck37`, `bcDecodeDigit32` |
| `data-encoding` | crates.io:data-encoding | `base32`, `crockford-base32` | Zero-allocation strict RFC 4648 Base16/Hex, Base32, and Base64/Base64URL codec with canon… | `DecodeResult`, `success`, `fail`, `dencHexDigit`, `dencHexVal` |
| `deflate` | crates.io:deflate | - | Pure-CP RFC 1951/1950/1952 DEFLATE, Zlib, and Gzip encoder with LZ77, RLE, Fixed/Dynamic… | `deflateBytesConf`, `deflateBytes`, `deflateBytesZlibConf`, `deflateBytesZlib`, `deflateBytesGzipConf` |
| `deflate64` | crates.io:deflate64 | - | Deflate64 implementation based on .NET's System.IO.Compression | `BlockType`, `blockTypeFromInt`, `blockTypeToU8`, `InflaterState`, `inflaterStateToU8` |
| `encoding` | npm:encoding | - | Character encoding converter wrapper with charset normalization backed by iconv-lite | `isDigits`, `stripOptSep`, `fmtPrefixed`, `checkEncoding`, `convertIconvLite` |
| `encoding-rs-io` | crates.io:encoding_rs_io | `encoding_rs_io` | Streaming transcoding to UTF-8 with BOM sniffing and replacement handling (1:1 port of cr… | `DecodeReaderBytesBuilder`, `new`, `encoding`, `utf8Passthru`, `stripBom` |
| `encoding-sniffer` | npm:encoding-sniffer | - | Implementation of the HTML encoding sniffer algorithm (WHATWG), with stream support | `isSpaceCharacter`, `isEndOfUnquotedAttributeValue`, `isAsciiAlpha`, `isQuote`, `toLowerAsciiByte` |
| `enumflags2` | crates.io:enumflags2 | - | Zero-allocation 64-bit type-safe enum bitflags set with valid-mask protection | `ef2Popcount64`, `ef2Ctz64`, `BitFlags64`, `empty`, `all` |
| `extract-zip` | npm:extract-zip | - | Unzip written in pure CP with safe path extraction and mode handling | `ExtractOptions`, `ExtractResult`, `CliArgs`, `parseCliArgs`, `isAbsoluteTarget` |
| `flate2` | crates.io:flate2 | - | Zero-heap RFC 1952 Gzip & RFC 1950 Zlib stored-deflate framing codec with strict CRC-32/I… | `GzipHeader`, `fl2EmptyGzipHeader`, `fl2StoredEncodedLen`, `fl2EncodeStoredBlocks`, `fl2DecodeStoredBlocks` |
| `geohash` | crates.io:geohash | `ngeohash` | Zero-allocation Base32 Geohash encoder, bounding-box decoder, and 8-direction neighbor fi… | `GeoPoint`, `GeoBBox`, `invalidBBox`, `base32Index`, `isValid` |
| `google-protobuf` | npm:google-protobuf, crates.io:prost | `prost-types`, `proto-wire`, `protobuf`, `protobuf-wire` | Zero-allocation Protocol Buffers Wire Format encoder/decoder reusing unsigned-varint (ULE… | `FieldTag`, `BytesField`, `Sint64Decode`, `legacyWireType`, `encodeTag` |
| `hi-base32` | npm:hi-base32 | `thirty-two` | Zero-allocation RFC 4648 Section 6/7 standard Base32 (A-Z2-7) and Base32hex (0-9A-V) enco… | `decodeStdChar`, `decodeHexChar`, `encodedLen`, `encodeWithAlphabet`, `decodeWithMode` |
| `huffman-compress` | crates.io:huffman-compress | `huffman` | Zero-allocation RFC 1951 Canonical Huffman prefix encoder & decoder with 256-symbol alpha… | `HuffmanCodec`, `empty`, `fromCodeLengths`, `fromFrequencies`, `codeLength` |
| `iconv-lite` | npm:iconv-lite, npm:whatwg-encoding | - | Zero-allocation character encoding converter supporting UTF-8, ASCII, Latin1, Windows-125… | `Charset`, `IcvUtf8Step`, `icvStrEq`, `parseCharset`, `encodingExists` |
| `ieee754` | npm:ieee754 | - | Zero-allocation IEEE-754 32-bit and 64-bit floating-point binary encoder/decoder (little… | `readF32Le`, `readF32Be`, `writeF32Le`, `writeF32Be`, `readF64Le` |
| `inlinable-string` | crates.io:inlinable_string | `inlinable_string` | Small-string optimization (SSO) UTF-8 string storing up to 30 bytes inline on 64-bit plat… | `StorageKind`, `InlinableString`, `new`, `default`, `withCapacity` |
| `js-base64` | npm:js-base64 | - | Yet another Base64 transcoder (RFC 4648 standard and URL-safe Base64) | `b64Index`, `isAsciiWhitespace`, `isStdB64Char`, `isUrlB64Char`, `mkUriSafe` |
| `leb128` | crates.io:leb128, npm:leb | `wasm-leb128` | Zero-heap ULEB128 (unsigned) and SLEB128 (signed) variable-length integer encoder/decoder… | `UlebResult`, `SlebResult`, `encodeUnsigned`, `decodeUnsigned`, `encodeSigned` |
| `lebe` | crates.io:lebe | - | Tiny, dead simple, high performance endianness conversions with a generic API — 1:1 port… | `Endianness`, `isLittleEndian`, `isBigEndian`, `nativeEndianness`, `Endian` |
| `libflate` | crates.io:libflate | - | Pure-CP implementation of DEFLATE, ZLIB, and GZIP compression/decompression with blocking… | `FlateErrorKind`, `FlateError`, `ok`, `invalidData`, `unexpectedEof` |
| `libflate-lz77` | crates.io:libflate_lz77 | `libflate_lz77` | LZ77 encoder and decoder for libflate — 1:1 port of crates.io/libflate_lz77 | `PointerCode`, `eql`, `CompressionLevel`, `CodeVecSink`, `init` |
| `lz4_flex` | crates.io:lz4_flex | `lz4`, `lz4-block` | Zero-allocation LZ4 Raw Block lossless compressor & decompressor with fixed 4096-entry ha… | `maxCompressedLen`, `compressBlock`, `decompressBlock`, `compressWithSize`, `decompressWithSize` |
| `lzma-rs` | crates.io:lzma-rs | - | Pure CP codecs for LZMA, LZMA2, and XZ — 1:1 port of crates.io/lzma-rs | `lzmaDecompress`, `lzmaDecompressWithOptions`, `lzmaCompress`, `lzmaCompressWithOptions`, `lzma2Decompress` |
| `lzma-rust2` | crates.io:lzma-rust2 | - | Pure-CP LZMA, LZMA2, MicroLZMA, XZ, LZIP, Delta, BCJ (8 architectures), and BCJ2 compress… | `LzmaErrorKind`, `LzmaError`, `ok`, `init`, `isOk` |
| `msgpackr` | npm:msgpackr | - | Ultra-fast MessagePack implementation with extensions for records, timestamps, streaming… | `Int64Mode`, `Options`, `withSequential`, `UnpackOptions`, `Timestamp` |
| `msgpackr-extract` | npm:msgpackr-extract | - | Fast native MessagePack string block extractor and UTF-8/ASCII scanner (ported from npm/m… | `ExtractedStrings`, `deinit`, `len`, `get`, `isAllAscii` |
| `ngeohash` | npm:ngeohash | `geohash` | Zero-allocation Geohash Base32 spatial coordinate encoder, decoder, and bounding box libr… | `GeoBounds`, `GeoPoint`, `ghEncodeChar`, `ghDecodeChar`, `isValidGeohash` |
| `normpath` | crates.io:normpath | - | - | `npIsAsciiAlpha`, `npToUpper`, `npIsWinSep`, `npWriteByte`, `npWriteSlice` |
| `numeral` | npm:numeral, npm:filesize | `millify`, `num-format`, `number-to-words`, `pretty-bytes` | Zero-allocation human-readable number formatting (grouped thousands, EN/ZH compact suffix… | `appendByte`, `absU64`, `formatGrouped`, `writeCompactScaled`, `formatCompactEn` |
| `pad` | npm:pad, crates.io:pad | `left-pad`, `pad-left` | Zero-allocation UTF-8 codepoint-aware string padding (padStart, padEnd, padCenter) and re… | `countChars`, `copyBytes`, `fillByte`, `padStart`, `padEnd` |
| `parley` | crates.io:parley | `@cap/parley`, `fontique` | 1:1 pure CP 7-crate rich-text layout workspace (parley, fontique, parley_engine, parlance… | `ResolveStyleRange`, `ClusterBreakReason`, `ClusterLineMetrics`, `AtomTextRange`, `ReshapeCharInfo` |
| `polyline` | crates.io:polyline | `@mapbox/polyline` | Zero-heap Google Encoded Polyline (precision 5/6) GPS coordinate encoder and decoder | `LatLng`, `precisionScale`, `roundToI64`, `encodeSigned`, `decodeSigned` |
| `postcard` | crates.io:postcard | - | Zero-heap compact binary wire protocol codecs (Varint, ZigZag, and COBS framing) | `VarintU64Res`, `VarintI64Res`, `pcrdU64Max`, `encodeVarintU64`, `decodeVarintU64` |
| `pretty-bytes` | npm:pretty-bytes | `filesize` | Pure CP zero-allocation human-readable byte and bit size formatter supporting SI/IEC, bit… | `PrettyBytesOpts`, `defaults`, `pbUnitStr`, `pbAppendStr`, `pbAppendByte` |
| `protobuf-parse` | crates.io:protobuf-parse | - | Pure CP parser and typechecker for Protocol Buffers (.proto) files (proto2/proto3) produc… | `camelCase`, `jsonName`, `snakeCase`, `isIdentStart`, `isIdentContinue` |
| `punycode` | npm:punycode, crates.io:punycode | `idna`, `uts46` | Zero-allocation RFC 3492 Punycode / IDNA (xn--...) encoder and decoder for internationali… | `pcToLower`, `pcIsXnPrefix`, `isAsciiOnly`, `pcAdapt`, `pcEncodeDigit` |
| `quick-protobuf` | crates.io:quick-protobuf | - | Fast, low-allocation Protocol Buffers reader/writer and size computation (1:1 port of cra… | `PbErrorKind`, `PbError`, `ok`, `io`, `utf8` |
| `rend` | crates.io:rend | - | Zero-allocation endian-aware primitive types (U16/U32/I32/U64/I64 Be/Le) and bounds-check… | `rndPackU16Be`, `rndPackU16Le`, `rndUnpackU16Be`, `rndUnpackU16Le`, `rndPackU32Be` |
| `ringbuf` | crates.io:ringbuf | `arraydeque`, `circular-buffer` | Zero-heap O(1) circular ring buffers (RingBufU8 & RingBufI64) with slice batching and ove… | `RingBufU8`, `new`, `len`, `capacity`, `freeLen` |
| `rmpv` | crates.io:rmpv | - | MessagePack dynamic Value and zero-copy ValueRef encoder/decoder with ext and timestamp s… | `MarkerTag`, `fromU8`, `toU8`, `isInt`, `isFloat` |
| `rstar` | crates.io:rstar | - | R*-tree spatial data structure in pure CP: Point2/3, AABB2/3, Line/Rectangle/GeomWithData… | - |
| `ruzstd` | crates.io:ruzstd | - | Zstandard (RFC 8878) compression and decompression — port of crates.io/ruzstd | `compress`, `decompress` |
| `scroll` | crates.io:scroll | `endian-type` | Zero-allocation endian-aware offset-advancing binary reader/writer cursors (PreadCursor &… | `Endian`, `PreadCursor`, `new`, `remaining`, `readU8` |
| `serde-cbor` | crates.io:serde_cbor | `serde_cbor` | - | `Category`, `ErrorCode`, `ErrorDetail`, `syntax`, `io` |
| `simdutf8` | crates.io:simdutf8 | - | Zero-heap strict RFC 3629 UTF-8 validator with ASCII fast-path, basic/compat validation… | `Utf8Error`, `Utf8CompatResult`, `sutfIsCont`, `isAscii`, `validateUtf8Compat` |
| `smart-buffer` | npm:smart-buffer | - | Zero-heap cursor-based binary reader/writer buffer with big/little-endian integer and str… | `sbufMin`, `sbufW16BE`, `sbufW16LE`, `sbufW32BE`, `sbufW32LE` |
| `snap` | crates.io:snap | `snappy`, `snappy-block` | Zero-allocation Google Snappy Raw Block lossless compressor & decompressor with varint32… | `maxCompressedLen`, `VarintRes`, `decodeVarint32`, `encodeVarint32`, `uncompressedLen` |
| `tar` | crates.io:tar | - | Zero-heap POSIX USTAR 512-byte tar archive header codec and streaming cursor (crates.io t… | `TarHeader`, `TarEntrySpan`, `tarEmptyHeader`, `tarWriteOctal`, `tarParseOctal` |
| `target-lexicon` | crates.io:target-lexicon | `target-triple` | Zero-heap LLVM/Rust/Zig target triple parser and platform metadata resolver (arch, vendor… | `ArchKind`, `OsKind`, `EnvKind`, `TargetTriple`, `parseArch` |
| `truncate-utf8-bytes` | npm:truncate-utf8-bytes | - | Truncate string to given length in bytes without splitting multi-byte UTF-8 sequences (np… | `truncate`, `truncateFast`, `truncateAlloc`, `truncatedByteLen`, `isTruncated` |
| `twoway` | crates.io:twoway | - | Fast O(n) time / O(1) space Two-Way substring & byte-slice search (find_bytes, rfind_byte… | `find_bytes`, `find_str`, `rfind_bytes`, `rfind_str`, `findBytes` |
| `unbzip2-stream` | npm:unbzip2-stream | - | Streaming BZip2 decompressor in pure CP (BitIterator, BWT inverse transform, Huffman tabl… | `Unbzip2Stream`, `init`, `deinit`, `decompressOne`, `write` |
| `unic-char-property` | crates.io:unic-char-property | - | UNIC — Unicode Character Tools — Character Property taxonomy, contracts, CharDataTable, a… | `toAsciiLower`, `eqIgnoreAsciiCase`, `PropertyKind`, `PropertyMeta`, `init` |
| `unic-char-range` | crates.io:unic-char-range | - | UNIC — Unicode Character Tools — Character Range (CharRange, CharIter, surrogate-skipping… | `isValidScalar`, `stepForward`, `stepBackward`, `Ordering`, `BoundKind` |
| `unicode-id-start` | crates.io:unicode-id-start | - | Determine whether characters have the ID_Start or ID_Continue properties according to Uni… | `isIdStartAscii`, `isIdContinueAscii`, `isIdStartUnicode`, `isIdStart`, `isIdContinueUnicode` |
| `unsigned-varint` | crates.io:unsigned-varint | `integer-encoding`, `leb128`, `varint` | Zero-allocation 3-in-1 variable-length integer codec (ULEB128, SLEB128, Protobuf ZigZag… | `U64Decode`, `fail`, `I64Decode`, `i64ToBits`, `bitsToI64` |
| `unzipper` | npm:unzipper | - | Streaming & random-access ZIP archive parser, ZipCrypto decryptor, and extractor (CP port… | `ParseOptions`, `ParsedEntry`, `deinit`, `ParseResult`, `parse` |
| `utf-8` | crates.io:utf-8, crates.io:encode_unicode | - | Zero-copy incremental streaming UTF-8 decoder and RFC 3629 validator with Unicode Maximal… | `Utf8DecodeStatus`, `Utf8ChunkResult`, `u8dExpectedLen`, `u8dIsValidSecond`, `u8dIsValidCont` |
| `utf16` | npm:utf16, crates.io:widestring | `ucs2` | Zero-heap UTF-8 <-> UTF-16 / UTF-16LE codec with full surrogate pair support, lone-surrog… | `detectBom`, `decodeUtf8Next`, `encodeUtf8Scalar`, `countUtf16Units`, `utf8ToUtf16` |
| `utf16_iter` | crates.io:utf16_iter | `utf16-iter` | Zero-allocation bidirectional UTF-16 code point iterator, Latin-1 to UTF-16 expander, and… | `u16iIsHighSurrogate`, `u16iIsLowSurrogate`, `u16iCombineSurrogates`, `u16iEncodeUtf8`, `Utf16Chars` |
| `utf8-byte-length` | npm:utf8-byte-length | - | Get utf8 byte length of string | `isHighSurrogate`, `isLowSurrogate`, `utf8ByteLength`, `utf8ByteLengthOpt`, `validatedByteLength` |
| `utf8-ranges` | crates.io:utf8-ranges | - | Convert ranges of Unicode scalar values to equivalent ranges of UTF-8 bytes (Utf8Range, U… | `Utf8Range`, `new`, `matches`, `eql`, `format` |
| `utf8-width` | crates.io:utf8-width | - | Determine the width of a UTF-8 character by providing its first byte (RFC 3629) — 1:1 por… | `isWidth1`, `isWidth2`, `isWidth3`, `isWidth4`, `isWidth0` |
| `utf8-zero` | crates.io:utf8-zero | `utf8` | Zero-copy, incremental UTF-8 decoding with error handling (decode, Incomplete, LossyDecod… | `Utf8Error`, `validUpTo`, `errorLen`, `validateUtf8`, `CompleteOffsetStatus` |
| `utf8parse` | crates.io:utf8parse, crates.io:utf8_iter | - | Zero-allocation RFC 3629 strict UTF-8 validator, WHATWG lossy repair (U+FFFD), ASCII fast… | `hasNightlyBenchSupport`, `Action`, `State`, `StateTransition`, `advanceState` |
| `weezl` | crates.io:weezl | `lzw` | Zero-allocation GIF/TIFF/PDF LZW dictionary lossless compressor & decompressor with 9..12… | `hashPair`, `encode`, `decode` |
| `words-count` | crates.io:words-count, npm:word-count | - | Zero-allocation multilingual (Latin + CJK) word/character/line counter and reading-time e… | `TextCounts`, `isCjkCodepoint`, `wcIsLatinWordChar`, `wcNextCodepoint`, `analyze` |
| `z85` | crates.io:z85 | `ascii85`, `base85` | Zero-allocation Base85 multi-standard encoder/decoder supporting ZeroMQ Z85 (RFC 32) and… | `encodeZ85`, `decodeZ85`, `encodeAscii85`, `decodeAscii85` |
| `zbase32` | npm:zbase32, crates.io:zbase32 | - | Zero-allocation Zooko human-oriented z-base-32 encoder, decoder, and validator in pure CP | `decodeChar`, `encodedLen`, `encode`, `decode`, `isValidZBase32` |
| `zerocopy` | crates.io:zerocopy | - | Zero-heap zero-copy prefix/suffix byte slice cursor readers & writers with layout validat… | `error`, `byteorder`, `pointer`, `wrappers`, `util` |
| `zigzag` | crates.io:zigzag | `integer-encoding` | Zero-allocation 32-bit/64-bit ZigZag bijection and ZigZag-Varint streaming codec (Protobu… | `VarintResult`, `encodeI8`, `decodeU8`, `decodeI8`, `encodeI16` |
| `zip` | crates.io:zip | - | Zero-heap PKZIP Stored archive writer, local header & EOCD parser, and CRC-32 verifier (c… | `ZipLocalHeader`, `ZipEocd`, `zipEmptyLocalHeader`, `zipEmptyEocd`, `zipCopyStr` |
| `zstd` | crates.io:zstd | `zstd-safe`, `zstd-sys` | - | `ZSTD_CCtx`, `ZSTD_DCtx`, `ZSTD_versionNumber`, `ZSTD_versionString`, `ZSTD_compressBound` |
| `zune-inflate` | crates.io:zune-inflate | - | A heavily optimized pure-CP Deflate, Zlib, and Gzip decompressor (DeflateDecoder, Deflate… | `inflateDeflate`, `inflateZlib`, `inflateGzip`, `inflateZlibWithOptions` |

## 7. CLI, Terminal, TUI & Logging

> 命令行 / 终端样式 / TUI / 日志（共 149 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/diesel` | crates.io:diesel | `diesel` | Diesel ORM native Rust C-ABI bindings (bundled SQLite connection, typed DSL query builder… | `version`, `debugKvSelectSql`, `SqliteConnection`, `openMemory`, `close` |
| `@cap/lsp-client` | cp-native | - | Pure-CP LSP 3.17 JSON-RPC client framing, document sync, and diagnostics engine for CapCo… | `std`, `LSP_JSONRPC_VERSION`, `DEFAULT_MAX_FRAME_SIZE`, `DEFAULT_MAX_HEADER_SIZE`, `MAX_JSON_DEPTH` |
| `@cap/openblas` | c:OpenBLAS | `OpenBLAS`, `openblas` | OpenBLAS (v0.3.29) high-performance BLAS matrix computation (SGEMM/DGEMM/SDOT/DDOT) for C… | `cblas_sgemm`, `cblas_dgemm`, `cblas_sdot`, `cblas_ddot`, `openblas_get_config` |
| `@cap/opencv` | c++:opencv | `opencv` | OpenCV (v4.10.0) core + imgproc computer vision library for CP via prebuilt dynamic libra… | `cp_cv_version`, `cp_cv_gaussian_blur_u8`, `cp_cv_canny_u8`, `cp_cv_resize_u8`, `version` |
| `@cap/opentui` | github:anomalyco/opentui | - | OpenTUI native terminal UI engine (Yoga layout, scene graph, text/editor buffers, increme… | - |
| `@cap/patch` | cp-native | - | Pure-CP Codex-style apply_patch engine with V4A patch parser, unified diff support, multi… | `std`, `PatchLineKind`, `PatchLine`, `PatchHunk`, `PatchOpKind` |
| `@cap/plugin-sdk` | cp-native | - | Pure-CP Strict-RAII Plugin SDK: definePlugin capability bitmasks, ToolSchemaBuilder Draft… | `std`, `CAP_TOOL`, `CAP_HOOK`, `CAP_AUTH`, `CAP_INTEGRATION` |
| `@cap/rustybuzz` | crates.io:rustybuzz | `rustybuzz` | rustybuzz native Rust HarfBuzz-compatible OpenType text shaping engine C-ABI bindings | `ShapeMetrics`, `version`, `shapeTsv`, `measure` |
| `@opentelemetry/core` | npm:@opentelemetry/core | `opentelemetry-baggage` | Zero-allocation W3C Baggage (OpenTelemetry) HTTP header parser, percent-codec, and serial… | `BaggageMember`, `isSpace`, `isTchar`, `isValidKey`, `trimSlice` |
| `abstract-logging` | npm:abstract-logging | - | No-op structured logger interface (fatal, error, warn, info, debug, trace, child, levels) | `LogLevel`, `noop`, `AbstractLogger`, `fatal`, `err` |
| `aho-corasick` | crates.io:aho-corasick | - | Zero-allocation Aho-Corasick multi-pattern O(N + Z) automaton with LCRS trie, BFS failure… | `AcMatch`, `noMatch`, `AhoCorasick`, `init`, `findChild` |
| `ansi-align` | npm:ansi-align | - | Zero-allocation ANSI-aware multiline text alignment (npm ansi-align parity) composing str… | `AlignMode`, `AlignOptions`, `default`, `ansiVisibleWidth`, `ansiMaxLineWidth` |
| `ansi-escapes` | npm:ansi-escapes, npm:sisteransi | `restore-cursor` | Zero-allocation ANSI/VT100 terminal cursor control, line/screen erasing, OSC-8 hyperlinks… | `pushByte`, `pushStr`, `pushUsize`, `cursorTo`, `cursorToXY` |
| `ansi-styles` | npm:ansi-styles | - | ANSI escape codes for styling strings in the terminal (clean-room CP implementation of np… | `StylePair`, `asPushStr`, `asPushU8`, `wrapStyle`, `formatAnsi256` |
| `anstyle` | crates.io:anstyle, crates.io:console | `anes`, `anstyle-style`, `term-style` | - | `writeByte`, `writeSlice`, `writeU8Dec`, `writeParam`, `writeParamStr` |
| `archy` | npm:archy | `asciitree`, `ptree`, `treeify` | Zero-allocation Unicode & ASCII dependency/directory tree renderer (archy / treeify / Rus… | `TreeStyle`, `TreeNode`, `TreeBuilder`, `init`, `addChild` |
| `argparse` | npm:argparse | - | Zero-allocation Python-style CLI argument parser supporting short/long flags, counts, bun… | `ArgAction`, `ArgDef`, `ArgSlot`, `argpStrEq`, `argpStripDashes` |
| `badge-maker` | npm:badge-maker | `gh-badges`, `shields-badge` | Zero-heap Shields.io-style SVG status badge generator (flat, flat-square, plastic) with X… | `BadgeStyle`, `BadgeOptions`, `defaultBadge`, `resolveBadgeColor`, `estimateTextWidth` |
| `boxen` | npm:boxen | `box-drawing`, `cli-boxes` | Zero-allocation CLI terminal box renderer with 6 Unicode/ASCII border styles, embedded ti… | `BorderStyle`, `TextAlign`, `BoxOptions`, `defaults`, `BorderChars` |
| `boyer-moore-magiclen` | crates.io:boyer-moore-magiclen | `bmh`, `boyer-moore` | Zero-heap Boyer-Moore-Horspool sublinear substring search with reusable 256-byte bad-char… | `BmhPattern`, `compilePattern`, `findWithCompiled`, `findFirst`, `findLast` |
| `bs-logger` | npm:bs-logger | - | Lightweight structured logger with LogLevels, LogContexts, targets, formatters, and testi… | `resetSequence`, `lastSequenceNumber`, `LoggerOptions`, `Logger`, `deinit` |
| `bvh` | crates.io:bvh | `aabb`, `parry` | Zero-allocation static 3D AABB Bounding Volume Hierarchy (BVH) with overlap queries and s… | `minF64`, `maxF64`, `Aabb`, `merge`, `overlaps` |
| `cargo-platform` | crates.io:cargo-platform | `cfg-expr` | Zero-allocation LLVM/Rust target triple parser and Cargo cfg(...) expression evaluator | `TargetTriple`, `TargetEnv`, `CfgEvalResult`, `invalidTriple`, `parseTargetTriple` |
| `chalk` | npm:chalk | `ansi-colors`, `colorette`, `kleur`, `picocolors` | Zero-allocation terminal string styling library (npm chalk v5 parity) with automatic colo… | `chkCopyPlain`, `chkWrapOpenClose`, `chkApplyPair`, `Chalk`, `new` |
| `citty` | npm:citty | - | Elegant CLI command/arg definition, parser, usage renderer, and runner in pure CP (UnJS c… | `ArgType`, `ArgDef`, `CommandMeta`, `ParsedEntry`, `ParsedArgs` |
| `cli-spinners` | npm:cli-spinners | `indicatif`, `log-symbols`, `ora` | Zero-allocation terminal spinner frame presets and Unicode/ASCII status symbols (cli-spin… | `SpinnerKind`, `SymbolKind`, `intervalMs`, `frameCount`, `frameAt` |
| `cli-table3` | npm:cli-table3 | `comfy-table`, `prettytable`, `table`, `tabled` | Zero-dependency CLI table renderer with 5 border styles (Unicode/Rounded/Ascii/Markdown/C… | `BorderStyle`, `Align`, `BorderChars`, `getBorderChars`, `DecodedChar` |
| `cli-truncate` | npm:cli-truncate, crates.io:unicode-truncate | `slice-ansi` | Zero-allocation ANSI-aware CLI string truncator (end/start/middle, CJK double-width, spac… | `TruncatePosition`, `TruncateOptions`, `defaults`, `ctWriteBytes`, `ctSkipAnsi` |
| `cli-width` | npm:cli-width, crates.io:terminal_size | - | Zero-allocation terminal column width resolver with TTY, COLUMNS env, default, and min/ma… | `CliWidthOptions`, `TtyStreamInfo`, `CliWidthConfig`, `defaultCliWidth`, `clampCliWidth` |
| `clipboard-win` | crates.io:clipboard-win | - | Windows clipboard interaction library: CF_UNICODETEXT, CF_HTML, CF_HDROP, CF_DIB/BMP, cus… | `ErrorCode`, `init`, `success`, `isZero`, `describe` |
| `cliui` | npm:cliui | - | Zero-allocation multi-column CLI layout engine with ANSI-aware wrapping, alignment, and p… | `Align`, `alignToU8`, `Column`, `plain`, `sized` |
| `color-convert` | npm:color-convert | `culori`, `palette` | Zero-allocation color space conversions (RGB, HSV, HWB, HSL, CMYK, ANSI256, ANSI16, Hex… | `Rgb`, `Hsv`, `Hwb`, `Hsl`, `Cmyk` |
| `color-eyre` | crates.io:color-eyre | - | Error report handler for panics and eyre errors with colorful backtraces, source snippets… | `eyre`, `defaultHooks` |
| `color-parse` | npm:color-parse, crates.io:csscolorparser | `color-convert` | Zero-allocation CSS Color Level 4 functional color parser (rgb/rgba/hsl/hsla with comma a… | `CssRgba`, `CssHsla`, `ccAbsF64`, `ccClampF64`, `ccClampU8` |
| `color-spantrace` | crates.io:color-spantrace | - | A library for colorizing SpanTrace objects in the style of color-backtrace — pure CP port… | `installThemeErrorMessage`, `fgCodeOf`, `Style`, `new`, `purple` |
| `color_quant` | crates.io:color_quant | `color-quant` | Zero-allocation pure CP 256-color palette quantizer and nearest-color mapper (image-rs co… | `Rgb8`, `ColorPalette`, `nearestIndex`, `clqtEmptyPalette`, `clqtBucketIndex` |
| `colorette` | npm:colorette | - | Zero-heap pure CP terminal ANSI color formatter with nested close-code recovery (clean-ro… | `clrFormatPair`, `isColorSupported`, `ColoretteOptions`, `enabled`, `disabled` |
| `colorjs.io` | npm:colorjs.io | - | Color.js — 50+ color spaces, chromatic adaptation, 9 deltaE metrics, 6 contrast algorithm… | `noneCoord`, `isNone`, `skipNone`, `isFiniteF64`, `vec3` |
| `colors` | npm:colors | - | ANSI terminal colors, styles, custom themes, and rainbow/zebra/america/trap/random/zalgo… | `Colors`, `init`, `deinit`, `enable`, `disable` |
| `concurrently` | npm:concurrently | - | Run commands concurrently with prefixing, coloring, wildcards, flow control, and timings | `KillOthersOn`, `ConcurrentlyOptions`, `escapeRegExp`, `stripJsonc`, `normalizeCliCommand` |
| `console-log` | crates.io:console_log | `console_log` | Logger adapter formatting records for web/console output with optional CSS styling (crate… | `LogLevel`, `LevelFilter`, `ConsoleMethod`, `Style`, `default` |
| `d3-hierarchy` | npm:d3-hierarchy | - | 2D layout algorithms for visualizing hierarchical data: hierarchy, stratify, cluster, tre… | - |
| `d3-interpolate` | npm:d3-interpolate | - | Zero-allocation numeric, integer, RGB/HSL color, gamma-corrected, and uniform B-spline in… | `RgbColor`, `HslColor`, `d3iClampU8`, `d3iClamp01`, `interpolateNumber` |
| `debug` | npm:debug | `debug-js` | Zero-allocation namespace debug log filter, glob exclusion engine, deterministic ANSI col… | `isSep`, `globMatch`, `appendByte`, `appendStr`, `appendU64` |
| `debugid` | crates.io:debugid | - | Zero-heap Sentry/Breakpad/PDB DebugId (128-bit UUID + appendix age) parser and formatter | `DebugId`, `isNil`, `parseDebugId`, `formatBreakpad`, `formatCanonical` |
| `deltae` | crates.io:deltae | - | CIE76, CIE94 (Graphics & Textiles), CIEDE2000, and CMC(l:c) perceptual color difference… | `Ordering`, `DeltaE`, `new`, `fromColors`, `fromLch` |
| `dialoguer` | crates.io:dialoguer | - | Interactive command line prompts and dialogs (Confirm, Input, Password, Select, MultiSele… | `DialoguerErrorKind`, `DialoguerError`, `io`, `notATerminal`, `emptyItems` |
| `diff` | npm:diff, npm:fast-diff | `diffy`, `jsdiff`, `similar` | Zero-allocation Myers O(ND) line & character diff engine with FNV-1a hash pre-filtering… | `DiffOp`, `DiffEdit`, `DiffStats`, `similarity`, `LineDiffResult` |
| `difference` | crates.io:difference | - | Text diffing and assertion library using LCS (Changeset, Difference, lcs, merge, ANSI dis… | `appendBytes`, `Changeset`, `new`, `formatDisplay`, `toDisplayString` |
| `dispatch` | crates.io:dispatch | - | Grand Central Dispatch (Queue, Group, Semaphore, Once, Priority, Barrier) runtime in pure… | `DispatchTime`, `now`, `forever`, `afterMillis`, `afterSecs` |
| `dlopen2` | crates.io:dlopen2 | - | Dynamic link library loading with raw, symbor, and wrapper APIs (CP port of crates.io/dlo… | `openLibrary`, `obtainAddressInfo`, `bindSelfSymbols` |
| `dlv-list` | crates.io:dlv-list | - | Zero-heap Vec-backed doubly linked list with stable u32 handles and O(1) slot reuse | `dlvlZeroI64`, `dlvlNoneU32`, `dlvlFalseBool`, `dlvlAllocSlot`, `DlvListI64` |
| `ecolor` | crates.io:ecolor | - | egui sRGB/Linear RGBA/HSVA/Hex color & gamma blending math (Color32, Rgba, Hsva, HsvaGamm… | `LinearRgb`, `fromRgba`, `toRgba`, `EncodedSrgb`, `fromColor32` |
| `engine.io-client` | npm:engine.io-client | - | Engine.IO v4 client: transport abstraction, HTTP long-polling (XHR/Fetch), WebSocket, Web… | `parseUri`, `encodeQueryString`, `decodeQueryString`, `appendPercentEncoded`, `percentDecodeAlloc` |
| `enquirer` | npm:enquirer | - | Zero-heap pure CP interactive CLI prompt state machines for Confirm, Select, and MultiSel… | `ConfirmPrompt`, `new`, `parseAnswer`, `render`, `SelectChoice` |
| `esutils` | npm:esutils | - | Zero-allocation ECMAScript keyword, reserved word, identifier, whitespace, and line termi… | `isDecimalDigit`, `isHexDigit`, `isOctalDigit`, `isWhiteSpace`, `isLineTerminator` |
| `execa` | npm:execa | - | Zero-heap subprocess command builder, POSIX/Windows argument escaper, preferLocal PATH re… | `ExecaOptions`, `defaults`, `ExecaResult`, `success`, `failure` |
| `exr` | crates.io:exr | - | Read and write OpenEXR files without any unsafe code | `ErrorKind`, `ErrorDetail`, `invalid`, `unsupported`, `io` |
| `fern` | crates.io:fern | - | Simple, efficient, composable logging with Dispatch, Output, level filtering, formatter c… | `Level`, `LevelFilter`, `Metadata`, `init`, `getLevel` |
| `figures` | npm:figures | - | Zero-allocation Unicode terminal symbols with automatic ASCII/Windows fallbacks composing… | `FigureKind`, `figStartsAt`, `figWriteStr`, `figureFor`, `figureForEnv` |
| `fixed` | crates.io:fixed | `fixed-point` | Zero-allocation signed 64-bit Q32.32 deterministic fixed-point arithmetic engine with ove… | `absU64`, `divShift32U64`, `Fixed32`, `fromInt`, `fromRaw` |
| `getopts` | crates.io:getopts | - | Zero-allocation POSIX/GNU command-line option parser (short flags, clustered flags, --opt… | `Display`, `fmt_display`, `Error`, `error_description`, `error_code` |
| `getset` | crates.io:getset | - | Code generator for struct getters, copy getters, clone getters, mutable getters, setters… | `GenMode`, `GenParams`, `init`, `skipped`, `parseValue` |
| `gix-diff` | crates.io:gix-diff | - | Git diffing algorithms: blob unified diff, tree-to-tree diff, index diff, and Git diffcor… | `Similarity`, `fromScore`, `zero`, `exact`, `score` |
| `gix-hashtable` | crates.io:gix-hashtable | - | Fast pre-hashed git ObjectId HashMap, HashSet, Hasher, and sharded sync ObjectIdMap — 1:1… | `Hasher`, `init`, `default`, `finish`, `write` |
| `has-ansi` | npm:has-ansi | - | Check if a string has ANSI escape codes (npm has-ansi 1:1 port in pure CP) | `hasAnsi` |
| `hashbrown` | crates.io:hashbrown | `swisstable` | Zero-heap SwissTable-style control-byte hash map and hash set (clean-room CP implementati… | `HbGetResult`, `HbInsertResult`, `HashMapU64`, `new`, `len` |
| `hookable` | npm:hookable | - | Awaitable hook system | `HookCallback`, `call`, `eql`, `HookSpyEvent`, `SpyCallback` |
| `humansize` | crates.io:humansize | - | Zero-heap human-readable byte size formatter (Decimal, Binary, Windows) in pure CP (model… | `BaseUnit`, `FormatSizeOptions`, `hszWriteSlice`, `hszWriteU64`, `hszWriteFixedFrac` |
| `hyperloglog` | crates.io:hyperloglog | `hll`, `hyperloglogplus` | Zero-allocation 256-byte HyperLogLog cardinality estimator with LinearCounting small-rang… | `hashBytes64`, `hashU64`, `clz56`, `HyperLogLog256`, `init` |
| `im` | crates.io:im | - | Immutable collection datatypes (the fast but not thread safe version) | `rrbLevelSize`, `rrbNodeMaxSpan`, `rrbDenseIndex`, `rrbDenseOffset`, `hamtMask` |
| `imara-diff` | crates.io:imara-diff | - | High-performance Myers and Histogram diff engine with interning, postprocessing, and unif… | `Algorithm`, `Counter`, `init`, `processChange`, `total` |
| `indicatif` | crates.io:indicatif | - | - | `ProgressState`, `indWriteByte`, `indWriteStr`, `indWriteU64`, `percent` |
| `is-arguments` | npm:is-arguments | - | Is this an arguments object? It's a harder question than you think | `ObjectValue`, `fromTag`, `nullValue`, `isStandardArguments`, `isLegacyArguments` |
| `is-executable` | crates.io:is_executable | `is_executable` | Check if a path is an executable file — 1:1 port of crates.io/is_executable | `is_executable`, `isExecutable`, `IsExecutable`, `PathRef`, `new` |
| `jest-diff` | npm:jest-diff | - | Zero-heap pure CP Jest-style unified diff engine with ANSI coloring (clean-room MIT imple… | `JdfLine`, `jdfSplitLines`, `jdfWriteBytes`, `jdfWriteStr`, `jdfWriteByte` |
| `kleur` | npm:kleur | - | Zero-allocation composable chainable ANSI terminal style builder with nested close/reset… | `KleurChain`, `new`, `on`, `off`, `depthCount` |
| `launch-editor` | npm:launch-editor | - | Open a file with line/column number in user's editor | `EditorMapping`, `getEnvSlice`, `ParsedFile`, `deinit`, `allDigits` |
| `lighthouse-logger` | npm:lighthouse-logger | - | Structured Lighthouse logger with level filtering, status/warning events, ANSI helpers, p… | `LogLevel`, `EventKind`, `LogEvent`, `TimeEntry`, `LogRecord` |
| `line-clipping` | crates.io:line-clipping | - | 2D line and polygon clipping algorithms (Cohen-Sutherland and Sutherland-Hodgman) | `Point`, `init`, `eql`, `approxEql`, `LineSegment` |
| `linebreak` | npm:linebreak | - | Unicode UAX #14 Line Breaking Algorithm with LineBreaker, pair table, and contextual rules | `isQuoteStart`, `isQuoteEnd`, `isCombiningException`, `isHyphenStart`, `isClosingClass` |
| `listr2` | npm:listr2 | - | Zero-heap CLI task list state machine with pending/running/completed/skipped/failed lifec… | `ListrOptions`, `defaults`, `TaskNode`, `lstrPush`, `ListrRunner` |
| `litemap` | crates.io:litemap | `flat-map` | Zero-allocation compact sorted flat-array map with O(log N) binary search and determinist… | `Ordering`, `StoreRange`, `init`, `len`, `isEmpty` |
| `lodash.difference` | npm:lodash.difference | - | The lodash method _.difference exported as a module (SameValueZero array difference with… | `differenceValues`, `difference`, `differenceMany`, `differenceBy`, `differenceWith` |
| `lodash.isarguments` | npm:lodash.isarguments | - | The lodash method _.isArguments exported as a module | `JsValueKind`, `JsValue`, `undef`, `nullVal`, `boolean` |
| `logfmt` | npm:logfmt | - | Zero-allocation logfmt structured key=value log parser and writer (Heroku/Grafana Loki/Ku… | `LogfmtField`, `LogfmtRecord`, `parse`, `len`, `has` |
| `logform` | npm:logform | - | An mutable object-based log format designed for chaining & objectMode streams (npm logfor… | `FormatKind`, `FormatStep`, `transform`, `Cascade`, `alignFormat` |
| `loglevel` | npm:loglevel | - | Minimal lightweight logging library with levels (trace/debug/info/warn/error/silent), nam… | `levelName`, `parseLevel`, `levelFromNum`, `normalizeLevel`, `noopLogFn` |
| `ms` | npm:ms | `humantime`, `pretty-ms` | Zero-heap millisecond conversion utility (clean-room CP implementation of npm ms) | `MsParseResult`, `msUnitMultiplier`, `parseMs`, `msRoundDiv`, `msFormatUnit` |
| `nopt` | npm:nopt | `arg`, `jackspeak` | Zero-allocation CLI option parser with shorthands, --no-flag negation, and -- terminator… | `NoptFlag`, `NoptShorthand`, `nptStrEq`, `nptHasPrefix`, `nptIndexOfByte` |
| `npm-package-arg` | npm:npm-package-arg | - | Zero-heap npm package name validator and package specifier (@scope/name@version) parser a… | `PackageSpec`, `isValidSegment`, `isValidPackageName`, `parsePackageSpec`, `appendSlice` |
| `object-treeify` | npm:object-treeify | - | Stringify Object as tree structure | `assertCondition`, `TreeEntry`, `undefinedVal`, `nullVal`, `fromBool` |
| `open` | crates.io:open | - | Open a path or URL using the system default or specified application across Unix, WSL, ma… | `commandsForPlatform`, `commands`, `withCommandForPlatform`, `withCommand`, `that` |
| `openapi3-ts` | npm:openapi3-ts | - | TypeScript/CP model and builder DSL for OpenAPI 3.0, 3.1, and 3.2 specifications | `OasVersion`, `Entry`, `SpecificationExtension`, `init`, `deinit` |
| `opener` | npm:opener | - | Cross-platform command builder to open files and URLs using the OS default application (m… | `OpenerOptions`, `OpenerCommand`, `deinit`, `detectPlatform`, `escapeWindowsArg` |
| `opentelemetry` | crates.io:opentelemetry | `@opentelemetry/core`, `traceparent`, `tracestate` | Zero-heap W3C Trace Context (traceparent & tracestate) distributed tracing header parser… | `TraceParent`, `isSampled`, `format`, `parseHexByteLower`, `invalidTraceParent` |
| `opentelemetry-api` | crates.io:opentelemetry_api | - | OpenTelemetry API in pure CP: Trace (TraceId, SpanId, TraceState, SpanContext, Span, Trac… | `Key`, `new`, `asStr`, `isEmpty`, `eq` |
| `ora` | npm:ora | - | Zero-heap CLI terminal spinner animation and status line renderer (clean-room port of ora… | `oraWriteSlice`, `oraFrameCount`, `oraFrameAt`, `oraRenderStatus`, `Spinner` |
| `palette` | crates.io:palette, npm:tinycolor2 | `colors-transform`, `hsl-to-rgb` | Zero-allocation RGB / HSL / HSV / CMYK color space conversions, hue rotation, lighten/dar… | `Rgb`, `Hsl`, `Hsv`, `Cmyk`, `chAbs` |
| `pathdiff` | crates.io:pathdiff | - | Zero-heap relative path difference calculator computing path relative to a base directory… | `PATHDIFF_MAX_SEGS`, `hasSameRoot`, `normalizePath`, `diffPaths`, `diffUtf8Paths` |
| `picocolors` | npm:picocolors, npm:tinyrainbow | - | Zero-allocation ultra-fast terminal ANSI color & style formatter with nested close-code r… | `picoMatchAt`, `picoFormatPair`, `detectColorSupport`, `ColorConfig`, `enabled` |
| `pid` | crates.io:pid | `pid-controller` | Zero-allocation industrial PID feedback controller with term limits, anti-windup, and der… | `PidOutput`, `clampRange`, `clampSymmetric`, `PidController`, `init` |
| `pino` | npm:pino | `morgan`, `winston` | Zero-heap structured NDJSON logger with numeric levels (10..60), safe JSON escaping, and… | `PinoField`, `pinoPush`, `pinoPushJsonStr`, `pinoPushU64`, `pinoPushI64` |
| `pino-pretty` | npm:pino-pretty | - | Prettifier for Pino NDJSON logs with ANSI colorization, timestamp formatting, custom leve… | `PrettyFactory`, `prettyFactory`, `prettyFactoryDeinit`, `extractNumericLevel`, `isScalarJson` |
| `pluralize` | npm:pluralize | `cruet`, `inflection`, `pluralizer` | Zero-allocation English pluralization, singularization, irregular/uncountable dictionary… | `isVowelLower`, `detectCaseStyle`, `copySlice`, `writeWithCase`, `writeStemAndSuffix` |
| `pretty-error` | npm:pretty-error | - | See node.js / stack-trace errors with less clutter, ANSI colors, skip/alias/filter rules | `AliasRule`, `PrettyErrorConfig`, `stripModuleExportsFilter`, `replaceFirst`, `PrettyError` |
| `pretty-format` | npm:pretty-format | - | Zero-heap pure CP structured value pretty-printer with indentation, compact mode, and max… | `pfmtWriteByte`, `pfmtWriteSpaces`, `pfmtWriteF64`, `pfmtWriteStringLiteral`, `PrettyOptions` |
| `pretty-ms` | npm:pretty-ms | `humanize-duration` | Zero-allocation millisecond decomposer and human-readable duration formatter composing pa… | `PrettyMsOptions`, `defaults`, `prettyAbsI64`, `pushByte`, `pushStr` |
| `profiling-procmacros` | crates.io:profiling-procmacros | - | Function and impl-block profiling instrumentation attribute expander (#[function], #[all_… | `ProfilerBackend`, `ImplMethod`, `init`, `withSkip`, `wrapBody` |
| `progress` | npm:progress | - | Zero-heap terminal progress bar renderer supporting :bar, :percent, :current, :total, :et… | `ProgressBar`, `ratio`, `percent`, `isComplete`, `tick` |
| `prosemirror-changeset` | npm:prosemirror-changeset | - | ProseMirror changeset computation, Myers token diffing, span merging, and word-boundary c… | `RangePair`, `TouchedRange`, `ChangeSet`, `createChangeSet`, `mergeAll` |
| `prosemirror-tables` | npm:prosemirror-tables | - | Table schema, TableMap, CellSelection, table repair (fixTables), column/row/cell editing… | `TableRole`, `TableNodesOptions`, `TableNodeTypes`, `tableRoleOf`, `tableNodeTypes` |
| `prosemirror-view` | npm:prosemirror-view | - | ProseMirror editor view, incremental ViewDesc DOM reconciliation, decorations, coordinate… | `parseLeadingUint`, `compareDecorations`, `diffDecorationSets`, `containsDecoration`, `buildDecoratedSpans` |
| `quoted-printable` | npm:quoted-printable, crates.io:quoted_printable | `libqp` | Zero-allocation RFC 2045 Section 6.7 MIME Quoted-Printable encoder and decoder with 76-co… | `isDirectPrintable`, `encode`, `decode` |
| `radsort` | crates.io:radsort | `radix-sort`, `voracious_radix_sort` | Zero-allocation O(N) 8-bit LSD radix sort for u32, i32, u64, i64, and IEEE-754 f64 with p… | `i32ToSortable`, `i64ToSortable`, `f64ToSortable`, `sortU32`, `sortI32` |
| `rangemap` | crates.io:rangemap | `merge-ranges`, `range-set` | Zero-allocation sorted disjoint half-open interval set [start, end) with automatic coales… | `Range`, `RangeSet`, `init`, `len`, `isEmpty` |
| `set-value` | npm:set-value | - | Create nested values and any intermediaries using dot notation ('a.b.c') paths | `Options`, `isUnsafeKey`, `validateKey`, `freeSegments`, `pushPart` |
| `simple-logger` | crates.io:simple_logger | `simple_logger` | A logger that prints all messages with a simple, readable output format (1:1 port of crat… | `Level`, `LevelFilter`, `UtcOffset`, `utc`, `fromHms` |
| `slice-ansi` | npm:slice-ansi | `cli-truncate` | Zero-allocation ANSI-preserving terminal column slicer and truncator with CJK double-widt… | `SaUtf8Char`, `SaStyleState`, `empty`, `reset`, `hasAttr` |
| `slog` | crates.io:slog | - | Structured, extensible, composable logging framework — pure CP port of crates.io/slog | `Level`, `FilterLevel`, `staticMaxLevel`, `FlushErrorKind`, `FlushError` |
| `sparkly` | npm:sparkly | `asciichart`, `sparklines` | Zero-heap Unicode sparkline (▁▂▃▄▅▆▇█), horizontal bar chart, and summary statistics rend… | `SeriesStats`, `SparkOptions`, `SparkResult`, `asSlice`, `defaultOptions` |
| `sqids` | npm:sqids | `harsh`, `hashids`, `sqids-rs` | Zero-allocation YouTube-style reversible short ID generator (Sqids specification) with de… | `SqidsError`, `SqidsOptions`, `hasDigit`, `isBlockedId`, `shuffleAlphabet` |
| `stable-hash` | npm:stable-hash | - | Deterministic stable hash for arbitrary JS/JSON values (SWR/Vercel) — 1:1 port of npm/sta… | `ObjectEntry`, `ArrayValue`, `ObjectValue`, `undef`, `nil` |
| `stable-hash-x` | npm:stable-hash-x | - | A fork of stable-hash with ESM and TypeScript support | `fieldKeyDesc`, `writeHash`, `stableHash`, `hash`, `stableHashJson` |
| `string-argv` | npm:string-argv | - | Parses a string into an argument array to mimic process.argv (bash-compatible quoting) | `ArgvResult`, `deinit`, `len`, `get`, `isWhitespaceByte` |
| `string-width` | npm:string-width | `unicode-width` | Zero-allocation visual terminal column width calculator (npm string-width v7 parity) comp… | `StringWidthOptions`, `defaults`, `SwDecoded`, `swDecodeUtf8`, `swIsRegionalIndicator` |
| `style-mod` | npm:style-mod | - | Scoped CSS rule generator with selector prefixing, & nesting expansion, @media/@keyframes… | `StyleEntryKind`, `StyleEntry`, `decl`, `block`, `atEmpty` |
| `syslog` | crates.io:syslog | `glossy`, `rfc5424` | Zero-heap RFC 5424 Syslog message parser and formatter with PRI facility/severity codec… | `SyslogMessage`, `encodePri`, `decodeFacility`, `decodeSeverity`, `TokenSpan` |
| `tabled` | crates.io:tabled | - | An easy to use library for pretty print tables of structs and slices with full support fo… | `ANSIStr`, `init`, `empty`, `default`, `withReset` |
| `take-mut` | crates.io:take_mut | `take_mut` | Take a T from a mutable pointer temporarily, transform or recover it, with scoped multi-h… | `take`, `takeWithCtx`, `takeOrRecover`, `takeOrRecoverWithCtx`, `replace` |
| `terminal-link` | npm:terminal-link | - | Create clickable links in the terminal — 1:1 port of npm/terminal-link | `Target`, `Options`, `TerminalEnv`, `parseMajorMinor`, `supportsHyperlinksEnv` |
| `terminfo` | crates.io:terminfo | - | Terminal information database, compiled/source parsers, and capability string expansion —… | `ExpandErrorKind`, `errorMessage`, `default`, `fromInt`, `fromBool` |
| `termios` | crates.io:termios | - | Safe bindings for the POSIX termios API across Unix operating systems | `TermiosErrorKind`, `TermiosError`, `ok`, `fromCode`, `isOk` |
| `termtree` | crates.io:termtree | - | Zero-allocation CLI tree structure renderer with Unicode/ASCII glyph palettes and fixed-c… | `GlyphPalette`, `unicode`, `ascii`, `TermTreeNode`, `ttrAppendBytes` |
| `test-log` | crates.io:test-log | - | Test runner logging & tracing initialization wrapper in pure CP (1:1 port of crates.io/te… | `TestLogConfig`, `default`, `initTestLogging`, `resetTestLogging`, `activeLevel` |
| `text-table` | npm:text-table | - | Generate borderless aligned ASCII text tables with left, right, center, and decimal-point… | `Options`, `defaultStringLength`, `dotindex`, `containsDot`, `measureLen` |
| `triple-beam` | npm:triple-beam | - | Definitions of levels and shared symbols for winston and logform | `BeamSymbol`, `forKey`, `eql`, `description`, `LevelEntry` |
| `util` | npm:util | - | Node.js util module (format, inspect, debuglog, deprecate, types) in pure CP | `valueToString`, `valueToJson`, `format`, `matchWildcardCI`, `debuglogEnabled` |
| `warning` | npm:warning | - | A mirror of Facebook's Warning (formatted development-mode warning logger) | `formatWarning`, `checkWarning`, `warning` |
| `wezterm-bidi` | crates.io:wezterm-bidi | - | Unicode Bidirectional Algorithm (UAX #9) with full DerivedBidiClass & BidiBrackets tables… | `BidiClass`, `BidiClassRange`, `bidiClassForChar`, `BracketType`, `BracketEntry` |
| `wezterm-blob-leases` | crates.io:wezterm-blob-leases | - | Content-addressed blob storage and lease management (1:1 port of crates.io/wezterm-blob-l… | `ContentId`, `forBytes`, `fromHashBytes`, `asHashBytes`, `eql` |
| `wezterm-color-types` | crates.io:wezterm-color-types | - | WezTerm color types (SrgbaPixel, SrgbaTuple, LinearRgba) with sRGB/linear/HSLA/Lab conver… | `RgbaU8`, `RgbaF32`, `SrgbaTriad`, `SrgbaSquare`, `SrgbaPixel` |
| `wezterm-dynamic` | crates.io:wezterm-dynamic | - | Dynamic Lua/JSON/TOML-compatible Value representation with FromDynamic/ToDynamic conversi… | `OrderedFloat`, `init`, `intoInner`, `isNan`, `cmp` |
| `wezterm-input-types` | crates.io:wezterm-input-types | - | WezTerm input types: KeyCode, PhysKeyCode, Modifiers, MouseEvent, RawKeyEvent, KeyEvent… | `PhysKeyCode`, `Point`, `init`, `PointF`, `ScreenPoint` |
| `which` | npm:which | `which-rs` | Zero-heap PATH executable candidate resolver for POSIX and Windows (clean-room CP impleme… | `whEqIgnoreCase`, `isExplicitPath`, `countPathDirs`, `pathDirAt`, `hasPathExt` |
| `wrap-ansi` | npm:wrap-ansi | - | Zero-allocation ANSI-preserving word/hard wrapper and visible-column slicer with CJK doub… | `Utf8Step`, `decodeUtf8At`, `codepointWidth`, `scanAnsiCsi`, `isResetSgr` |
| `y18n` | npm:y18n | - | Zero-allocation internationalization (i18n) catalog and printf-style formatter (y18n pari… | `Y18nEntry`, `y18WriteByte`, `formatPrintf`, `Y18nCatalog`, `new` |
| `yargs` | npm:yargs | - | Zero-allocation CLI application framework (npm yargs v17 parity) composing yargs-parser… | `ygStrEq`, `ygAppendBytes`, `ygAppendByte`, `ygCopyBuf`, `ygInsertEntry` |
| `yoctocolors-cjs` | npm:yoctocolors-cjs | - | The smallest and fastest command-line coloring package on the internet (CJS port) | `hasColors`, `setHasColors`, `formatWith`, `format`, `reset` |

## 8. Date, Time & Scheduling

> 日期时间 / 时区 / 定时与 Cron 调度（共 65 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/edge-tts` | npm:node-edge-tts | `edge-tts`, `msedge-tts` | Pure-CP Microsoft Edge Neural TTS WebSocket protocol library: XML escaping, SSML builder… | `EdgeTtsConfig`, `EdgeBinaryFrame`, `appendSlice`, `appendByte`, `hasCrlfOrControl` |
| `@cap/speexdsp` | c:speexdsp | `speexdsp` | Xiph SpeexDSP 1.2.1 real-time acoustic echo cancellation (AEC), noise suppression, AGC, a… | `speex_echo_state_init`, `speex_echo_state_destroy`, `speex_echo_cancellation`, `speex_echo_state_reset`, `speex_echo_ctl` |
| `@cap/telegram` | npm:grammy | `@grammyjs/transformer-throttler`, `node-telegram-bot-api`, `telegraf`, `telegram` | Pure-CP Telegram Bot API client, zero-copy webhook Update parser, constant-time secret ve… | `TelegramParseMode`, `TelegramUpdate`, `validateBotToken`, `verifyWebhookSecret`, `isJsonWs` |
| `@cap/treesitter` | c:tree-sitter | `tree-sitter`, `treesitter` | Tree-sitter incremental parsing library (v0.25.10) native C runtime | `TSNode`, `ts_parser_new`, `ts_parser_delete`, `ts_parser_set_language`, `ts_parser_parse_string` |
| `@cap/wamr` | c:wasm-micro-runtime | `iwasm`, `wamr`, `wasm-micro-runtime` | WAMR 2.4.3 pure-C WebAssembly runtime (584 KB .so, GC+SIMD+AOT+WASI+wasm_c_api) with safe… | `cstrLen`, `toCString`, `version`, `WasmModule`, `load` |
| `@cap/wasmtime` | crates.io:wasmtime | `wasmtime` | Wasmtime native Rust WebAssembly JIT runtime C-ABI bindings (Engine, Module, WAT/WASM com… | `version`, `WasmModule`, `deinit`, `exports`, `WasmEngine` |
| `array-timsort` | npm:array-timsort | - | Fast array sorting implementing Python's Timsort algorithm with original-index permutatio… | `log10`, `alphabeticalCompare`, `alphabeticalCompareStr`, `numericCompare`, `minRunLength` |
| `avvio` | npm:avvio | - | Asynchronous plugin loading with dependency ordering, encapsulation, lifecycle hooks, and… | `ExposeOptions`, `BootOptions`, `EventKind`, `ReadyEntry`, `CloseEntry` |
| `chumsky` | crates.io:chumsky | - | Ergonomic, zero-copy parser combinator library with rich error recovery, Pratt precedence… | `SpanOrder`, `SimpleSpan`, `init`, `new`, `splat` |
| `clean-stack` | npm:clean-stack | - | Zero-allocation stack trace cleaner removing internal runtime frames and normalizing base… | `CleanStackOptions`, `defaults`, `csContains`, `csStartsWith`, `csAppend` |
| `constant_time_eq` | crates.io:constant_time_eq, crates.io:ctutils | `ct-eq` | Zero-allocation constant-time cryptographic comparison, branchless selection/swap, and se… | `Choice`, `fromU8`, `fromBool`, `toBool`, `ctNot` |
| `convert-hrtime` | npm:convert-hrtime | - | Convert nanosecond hrtime duration into seconds, milliseconds, and nanoseconds (port of s… | `Hrtime`, `convertHrtime` |
| `count-min-sketch` | crates.io:count-min-sketch | `cms` | Zero-allocation Count-Min Sketch streaming frequency estimator and heavy-hitter detector… | `makeU64`, `addWrap64`, `mulWrap64`, `splitMix64`, `rowSeed` |
| `d3-time` | npm:d3-time | - | Zero-allocation UTC calendar time interval arithmetic (second, minute, hour, day, week, m… | `D3TmYmd`, `d3tmIsLeapYear`, `d3tmDaysInMonth`, `d3tmCivilFromDays`, `d3tmDaysFromCivil` |
| `d3-time-format` | npm:d3-time-format | - | Zero-heap UTC strftime/strptime date formatter and parser for CP (clean-room ISC implemen… | `D3tfDateTime`, `d3tfIsLeapYear`, `d3tfDaysInMonth`, `d3tfDayOfYear`, `d3tfFromUnixMs` |
| `date-fns-jalali` | npm:date-fns-jalali | - | Modern Jalali (Persian/Solar Hijri) date utility library (npm date-fns-jalali@4.4.0-2 pur… | `RoundingMethod`, `LocaleCode`, `DayOfWeek`, `JalaliMonth`, `JalaaliParts` |
| `embla-carousel` | npm:embla-carousel | - | Lightweight carousel library with fluid motion, spring physics, loop, drag-free momentum… | `mathAbs`, `mathSign`, `deltaAbs`, `factorAbs`, `roundToTwoDecimals` |
| `enumset` | crates.io:enumset | - | Compact bitset-backed EnumSet(T), MixedEnumSet(T), PrimitiveRepr, and ArrayRepr with doub… | - |
| `fecha` | npm:fecha | - | Lightweight date formatting and parsing (npm fecha 1:1 port in pure CP) | `FechaError`, `I18nSettings`, `I18nSettingsOptional`, `DateInfo`, `MaskEntry` |
| `find-up` | npm:find-up | - | Zero-heap upward ancestor directory file/directory search walker with stopAt boundary and… | `fupStrEq`, `fupTrimTrailingSlash`, `fupPush`, `joinDirAndName`, `FindUpOptions` |
| `flow-enums-runtime` | npm:flow-enums-runtime | - | Meta Flow Enums runtime: Mirrored, cast, isValid, members, getName | `EnumEntry`, `FlowEnum`, `init`, `mirroredInit`, `deinit` |
| `fs-set-times` | crates.io:fs-set-times | - | Cross-platform file and symlink timestamp setter: SystemTimeSpec, set_times, set_symlink_… | - |
| `gix-date` | crates.io:gix-date | - | A crate of the gitoxide project parsing dates the way git does — 1:1 port of crates.io/gi… | `parse` |
| `gix-validate` | crates.io:gix-validate | - | Validation for various kinds of git related items (reference names, tag names, submodule… | `ClassificationMarker`, `TagNameErrorKind`, `TagNameError`, `invalidByte`, `fromKind` |
| `humanize-ms` | npm:humanize-ms | - | Transform human-readable duration strings into milliseconds (npm humanize-ms 1:1 port in… | `ms`, `humanizeMs`, `msNumber`, `msValue` |
| `humantime` | crates.io:humantime | `humantime-serde` | Zero-heap human-readable duration parser/formatter and RFC 3339 timestamp codec (clean-ro… | `DurationParseResult`, `htIsSpace`, `htIsDigit`, `htIsAlpha`, `htEq` |
| `iban_validate` | crates.io:iban_validate | `iban`, `ibantools` | Zero-heap ISO 13616 IBAN validator, ISO 7064 Mod-97-10 checksum engine, check-digit gener… | `countryLength`, `electronicFormat`, `friendlyFormat`, `mod97`, `isValid` |
| `iso8601` | crates.io:iso8601 | - | Zero-heap ISO-8601 calendar/week/ordinal date, time, timezone offset, datetime, and durat… | `IsoDate`, `IsoTime`, `IsoDateTime`, `IsoDuration`, `isoIsDigit` |
| `iso8601-duration` | npm:iso8601-duration | - | Zero-allocation ISO 8601 duration parser, canonical formatter, and millisecond converter… | `IsoDuration`, `invalidDuration`, `parseIsoDuration`, `pushByte`, `pushU32` |
| `jiff-tzdb` | crates.io:jiff-tzdb | - | Bundled IANA Time Zone Database (TZif binary data and lookup index) — 1:1 port of crates.… | `Ordering`, `TimeZoneEntry`, `toAsciiLower`, `cmpIgnoreAsciiCase`, `findIndex` |
| `jiff-tzdb-platform` | cp-native | - | Platform-conditional bundled IANA Time Zone Database wrapper for Jiff (CP port of crates.… | `usesBundledTzdbByDefault`, `hostUsesBundledTzdb` |
| `jsprim` | npm:jsprim | - | Utilities for primitive types (deepCopy, deepEqual, isEmpty, hasKey, pluck, flattenObject… | `Entry`, `ValueKind`, `Value`, `makeNull`, `makeBool` |
| `linkifyjs` | npm:linkifyjs | - | Find URLs and email addresses in plain text with IANA TLD validation, balanced punctuatio… | `LinkifyContext`, `init`, `registerCustomProtocol`, `reset`, `tokenize` |
| `locate-path` | npm:locate-path | - | Zero-allocation path locator over candidate lists with entry-type, symlink, and ordering… | `LocateOptions`, `defaults`, `FsEntry`, `lcpStrEq`, `lcpTrimTrailingSlash` |
| `lodash.debounce` | npm:lodash.debounce | `debounce`, `lodash.throttle`, `throttle` | Zero-allocation deterministic clock-driven Debouncer and Throttler state machines with le… | `elapsedSince`, `Debouncer`, `init`, `trigger`, `poll` |
| `marky` | npm:marky | - | High-resolution JavaScript timer based on performance.mark() and measure() | `PerformanceEntry`, `Marky`, `init`, `initWithClock`, `deinit` |
| `metro-runtime` | npm:metro-runtime | - | Metro module loader runtime, segment registry, topological HMR updater, EventEmitter3, an… | `EmptyModule`, `nullModule` |
| `moment-timezone` | npm:moment-timezone | - | Parse and display moments in any timezone — pure CP port of moment-timezone with base60 p… | `charCodeToInt`, `unpackBase60`, `packBase60Fraction`, `packBase60`, `decodeBase60SpaceList` |
| `msw` | npm:msw | - | Seamless REST/GraphQL/WebSocket/SSE API mocking library for browser and Node (npm msw@3.0… | `HttpMethods`, `ResponseType`, `DelayModeKind`, `DelayMode`, `exact` |
| `node-abi` | npm:node-abi | - | Get the Node ABI for a given target and runtime, and vice versa (migrated from npm/node-a… | `TargetRegistry`, `load`, `fromJson`, `deinit`, `getAbi` |
| `nonzero-ext` | crates.io:nonzero_ext | `nonzero_ext` | Extensions, generic traits, and compile-time checked constructors for non-zero integer ty… | `NonZero`, `intoNonZero`, `asNonZero`, `intoNonZeroUnchecked`, `asNonZeroUnchecked` |
| `one-time` | npm:one-time | - | Run the supplied function exactly one time (once) — 1:1 port of npm/one-time | `extractFnName`, `OneTime`, `init`, `call`, `isCalled` |
| `onetime` | npm:onetime | `once` | Ensure an initialization or action runs only once with call-count tracking (clean-room CP… | `OnceCallResult`, `OnceGuard`, `new`, `newStrict`, `isCalled` |
| `p-timeout` | npm:p-timeout | - | Zero-allocation deadline tracker and timeout state machine guard (npm p-timeout v6 equiva… | `ptoMaxU64`, `ptoSaturatingAdd`, `TimeoutOptions`, `withMs`, `TimeoutGuard` |
| `parse-ms` | npm:parse-ms | `to-milliseconds` | - | `MS_PER_SECOND`, `MS_PER_MINUTE`, `MS_PER_HOUR`, `MS_PER_DAY`, `ParsedMs` |
| `parse_duration` | crates.io:parse_duration | `duration-str` | Zero-heap human-readable duration parser and formatter supporting compound expressions, f… | `pdurCheckedAddU64`, `pdurCheckedMulU64`, `pdurMatchUnit`, `pdurAppendPart`, `ParsedDuration` |
| `perfect-debounce` | npm:perfect-debounce | - | Promise-aware debounce and throttling state machine (perfect-debounce 1:1 port in pure CP) | `DebounceOptions`, `CallAction`, `TickResult`, `Debounced`, `init` |
| `platforms` | crates.io:platforms | - | Rust platform registry with target triples, architectures, OSes, environments, tiers, and… | `Error` |
| `postgres-date` | npm:postgres-date | - | Zero-allocation PostgreSQL TIMESTAMP / TIMESTAMPTZ / DATE / infinity parser with microsec… | `PgDateKind`, `PgDateTime`, `isValid`, `pgdParseDigits`, `pgdIsLeap` |
| `postgres-interval` | npm:postgres-interval | - | Zero-allocation PostgreSQL INTERVAL parser and ISO-8601 / PostgreSQL bidirectional format… | `PgInterval`, `PgivWriter`, `writeByte`, `putStr`, `putU64` |
| `raf` | npm:raf | - | requestAnimationFrame / cancelAnimationFrame 60fps scheduler reusing packages/performance… | `FrameEntry`, `RafScheduler`, `init`, `deinit`, `requestAnimationFrame` |
| `repeat-string` | npm:repeat-string | - | Repeat the given string n times. Fastest implementation for repeating a string | `RepeatCache`, `init`, `deinit`, `repeat` |
| `rettime` | npm:rettime | - | Typed EventEmitter with LensList ordering, wildcard listeners, earlyOn/earlyOnce, AbortSi… | `InsertMode`, `ListenerSlot`, `ListenerHandle`, `EmitIterator`, `deinit` |
| `rfc3339` | crates.io:rfc3339 | `humantime-rfc3339` | Zero-heap strict RFC 3339 timestamp parser, Unix epoch converter, and UTC formatter (reus… | `Rfc3339Timestamp`, `rfcIsDigit`, `daysFromCivil`, `civilFromDays`, `isValidRfc3339` |
| `rrule` | npm:rrule | `iso8601-duration`, `rrule-rs` | Zero-allocation RFC 5545 iCalendar RRULE parser, validator & formatter (npm rrule v2 pari… | `RRule`, `rrlInvalid`, `rrlParsePosU32`, `rrlParseFreq`, `rrlParseDayCode` |
| `serde-nanos` | crates.io:serde_nanos | `serde_nanos` | Wrapper to process duration and timestamps as nanoseconds | `Duration`, `zero`, `new`, `fromSecs`, `fromMillis` |
| `streamsearch` | npm:streamsearch | - | Streaming Boyer-Moore-Horspool searching (npm streamsearch 1:1 port in pure CP) | `memcmp`, `StreamSearch`, `init`, `deinit`, `reset` |
| `strftime` | npm:strftime | `dateformat` | Zero-heap POSIX strftime & ISO-8601 date/time formatter for Unix timestamps and broken-do… | `DateTime`, `isLeapYear`, `daysInMonth`, `dayOfYear`, `fromUnixSeconds` |
| `throat` | npm:throat | - | Concurrency limiter and bounded-slot FIFO semaphore scheduler | `Delayed`, `BlockQueue`, `init`, `deinit`, `push` |
| `throttleit` | npm:throttleit | - | Throttle a function with leading & trailing window scheduling (1:1 port of sindresorhus/t… | `ThrottleOutcome`, `Throttled`, `init`, `callAt`, `tick` |
| `time-span` | npm:time-span | - | Measure the time a process takes | `TimeSpan`, `start`, `fromStartNs`, `nanoseconds`, `milliseconds` |
| `type` | npm:type | - | Runtime value validation and coercion utilities in pure CP (migrated from npm/type@2.7.3) | `JsKind`, `JsEntry`, `JsValue`, `undefinedVal`, `nullVal` |
| `tzfile` | crates.io:tzfile | `iana-time-zone` | Zero-heap RFC 8536 TZif binary header parser, POSIX TZ string parser, and UTC offset tran… | `TzifHeader`, `PosixTz`, `TzTransition`, `tzReadU32Be`, `isTzifMagic` |
| `validate-npm-package-license` | npm:validate-npm-package-license | - | Zero-allocation npm package license field validator supporting SPDX, UNLICENSED, SEE LICE… | `LicenseValidation`, `vnlContainsWhitespace`, `vnlIsLegacyLicense`, `validateLicense`, `isValidNewLicense` |
| `validate-npm-package-name` | npm:validate-npm-package-name | - | Zero-heap npm/cap package name validator with scoped @org/pkg rules, reserved names, and… | `PackageNameValidation`, `vnpStrEq`, `vnpEqIgnoreCase`, `vnpIsUrlSafeChar`, `vnpIsSpecialWarnChar` |

## 9. Async, Concurrency & Data Structures

> 异步调度 / 并发原语 / 缓存与数据结构（共 178 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/deep-research` | cp-native | - | Pure-CP DeepResearch / Long-Horizon Synthesis & Citation Verifier bridging cap:harness (i… | `std`, `DEEP_RESEARCH_VERSION`, `FNV1A_OFFSET_BASIS`, `FNV1A_PRIME`, `DEFAULT_SUBTASK_TIMEOUT_MS` |
| `@cap/icu-segmenter` | crates.io:icu_segmenter | `icu-segmenter`, `icu_segmenter` | ICU4X icu_segmenter native Rust C-ABI bindings (UAX #29 grapheme/word/sentence & UAX #14… | `version`, `graphemeBreaks`, `wordBreaks`, `sentenceBreaks`, `lineBreaks` |
| `abbrev` | npm:abbrev | - | Zero-heap unique unambiguous prefix abbreviation generator and resolver for CP (clean-roo… | `AbbrevEntry`, `abvStrEq`, `abvStrLt`, `abvHasPrefix`, `abvLcp` |
| `arcstr` | crates.io:arcstr | - | A better reference-counted string type with zero-cost static literals and Substr slices | - |
| `arrayvec` | crates.io:arrayvec | `smallvec`, `tinyvec` | Zero-allocation stack-backed fixed-capacity containers: ArrayString64, ArrayString256, Ar… | `ArrayString64`, `init`, `fromStr`, `len`, `capacity` |
| `ascii` | crates.io:ascii, npm:lowercase-keys | - | Zero-heap ASCII validation, case conversion, case-insensitive comparison, and byte classi… | `isAsciiAlpha`, `isAsciiDigit`, `isAsciiAlphanumeric`, `isAsciiHexDigit`, `isAsciiOctDigit` |
| `async-attributes` | cp-native | - | Async Rust attribute polyfills (#[async_std::main], #[async_std::test], #[async_std::benc… | `AsyncFnDecl`, `init`, `withAttrs`, `expandMain`, `expandTest` |
| `async-fs` | crates.io:async-fs | - | Async-ergonomic filesystem primitives (File, OpenOptions, DirBuilder, ReadDir, Metadata… | `FileType`, `fromMode`, `fromDType`, `isDir`, `isFile` |
| `async-lock` | npm:async-lock | - | Lock on asynchronous code for keyed mutual exclusion with timeout, maxPending, maxExecuti… | `TaskOutcome`, `ok`, `fail`, `pending`, `AsyncLockOptions` |
| `async-mutex` | npm:async-mutex | - | Mutex, weighted priority Semaphore, tryAcquire, and timeout guard state machine in pure C… | `AcquireTicket`, `UnlockWaiter`, `Semaphore`, `init`, `initWithCancelError` |
| `async-nats` | crates.io:async-nats | - | Complete pure-CP NATS client, wire protocol, JetStream (Streams, Pull/Push Consumers, Key… | `StatusCode`, `fromU16`, `asU16`, `isInformational`, `isSuccess` |
| `async-net` | crates.io:async-net | - | Async networking primitives for TCP/UDP/Unix domain sockets and address resolution (1:1 p… | - |
| `async-object-pool` | crates.io:async-object-pool | - | Reusable generic thread-safe object pool (Pool, put, take, takeOrCreate, len) — 1:1 port… | `Pool` |
| `async-retry` | npm:async-retry | - | Zero-allocation industrial retry & backoff engine (Fixed/Linear/Exponential/Fibonacci + A… | `BackoffStrategy`, `JitterMode`, `FailureKind`, `StopReason`, `RetryPolicy` |
| `async-sema` | npm:async-sema | - | Counting Semaphore and RateLimit token-bucket concurrency controller with power-of-two ri… | `pow2AtLeast`, `getCapacity`, `Deque`, `init`, `deinit` |
| `async-tungstenite` | crates.io:async-tungstenite | - | Async WebSocket streams, handshakes, byte adapters, and runtime/TLS integrations (WebSock… | `IoErrorKind`, `IoError`, `fromKind`, `new`, `wouldBlock` |
| `b-spline` | npm:b-spline, crates.io:bspline | `catmull-rom`, `splines` | - | `BSPLINE_MAX_DEGREE`, `BSPLINE_MAX_KNOTS`, `Pt2`, `Pt3`, `hermite1D` |
| `backoff` | crates.io:backoff | `backo2`, `exponential-backoff` | Zero-allocation deterministic retry backoff engine with Exponential, Linear, and AWS Full… | `JitterKind`, `BackoffPolicy`, `defaultPolicy`, `makeU64`, `addWrap64` |
| `bare-stream` | npm:bare-stream | - | Streaming primitives for Bare: Readable, Writable, Duplex, duplexPair, Transform, PassThr… | - |
| `base36` | npm:base36, crates.io:radix_fmt | - | Zero-heap Base36 and arbitrary radix 2..36 unsigned 64-bit integer encoder, overflow-safe… | `ParseU64Result`, `digitChar`, `digitVal`, `encodeRadix`, `decodeRadix` |
| `base62` | crates.io:base62 | `radix62` | Zero-heap URL-safe Base62 (0-9A-Za-z) u64 and arbitrary byte-slice encoder/decoder in pur… | `DecodeU64Result`, `charToVal`, `isValidBase62`, `encodeU64`, `encodeU64Padded` |
| `batch` | npm:batch | - | Simple async/concurrent batch runner with configurable concurrency, progress tracking, an… | `monotonicNs`, `ProgressEvent`, `BatchTask`, `BatchResult`, `Batch` |
| `binary` | npm:binary | - | Unpack multibyte binary values from buffers and streams declaratively | `decodeLEu`, `decodeBEu`, `decodeLEs`, `decodeBEs`, `BinaryParser` |
| `bumpalo` | crates.io:bumpalo | `typed-arena` | Zero-allocation alignment-aware bump arena allocator (BumpArena, BumpSlice) with checkpoi… | `bmpIsValidAlign`, `bmpAlignUp`, `bmpHandleValid`, `BumpSlice`, `empty` |
| `bytecount` | crates.io:bytecount | - | Zero-heap fast byte frequency counting, SWAR 4-byte parallel counter, and UTF-8 char/line… | `bcSumVec`, `count`, `countFast`, `numChars`, `countLines` |
| `call-me-maybe` | npm:call-me-maybe | - | Let your JS API users either give you a callback or receive a promise | `SettledResult`, `fulfilled`, `rejected`, `next`, `maybe` |
| `cesu8` | crates.io:cesu8 | - | Zero-heap CESU-8 and Java Modified UTF-8 (MUTF-8) to/from standard UTF-8 transcoder | `toCesu8`, `fromCesu8`, `isValidCesu8AsciiOrBmp` |
| `class-variance-authority` | npm:class-variance-authority | - | Zero-heap CSS variant class composer for CP (clean-room Apache-2.0 implementation of npm… | `VariantRule`, `VariantSelection`, `CompoundRule`, `pair`, `triple` |
| `clru` | crates.io:clru | - | An LRU cache implementation with constant time operations and weighted semantic | `WeightScale`, `weightOf`, `zeroWeightFn`, `ZeroWeightScale`, `default` |
| `clsx` | npm:clsx | `classnames` | Zero-heap conditional CSS class name builder with whitespace normalization, deduplication… | `CondClass`, `ClassBuilder`, `init`, `reset`, `has` |
| `cobs` | crates.io:cobs | `corncobs` | Zero-allocation Consistent Overhead Byte Stuffing (COBS), custom-sentinel COBS/XOR, frame… | `max_encoded_len`, `encode`, `decode`, `encode_with_sentinel`, `decode_with_sentinel` |
| `code-block-writer` | npm:code-block-writer | - | A simple code writer that assists with formatting and visualizing blocks of code (npm cod… | `isCharToHandle`, `Options`, `IndentationState`, `SpacesAndTabsCount`, `ArrayIndexAndLocalIndex` |
| `collection-literals` | crates.io:collection_literals | `collection_literals` | Ergonomic collection literal constructors for HashMap, HashSet, StringHashMap, OrderedMap… | `Entry`, `entry`, `emptyHashMap`, `hashMap`, `emptyStringHashMap` |
| `commondir` | npm:commondir | - | Zero-heap computation of the deepest common parent directory across a list of file paths | `COMMONDIR_MAX_PATH`, `normalizePosixPath`, `resolvePosixPath`, `commonDirTwo`, `commonDir` |
| `component-emitter` | npm:component-emitter | - | Event emitter (npm component-emitter 1:1 port in pure CP) | `ListenerEntry`, `EventBucket`, `Emitter`, `init`, `mixin` |
| `concat-stream` | npm:concat-stream | - | Writable stream that concatenates strings, byte buffers, uint8arrays, arrays, or objects… | `Encoding`, `ChunkKind`, `parseEncoding`, `Chunk`, `fromBuffer` |
| `cranelift-bitset` | crates.io:cranelift-bitset | - | Scalar and dynamically-sized compound bitsets for Cranelift | `ScalarIterU8`, `next`, `nextBack`, `len`, `ScalarBitSetU8` |
| `crossbeam-queue` | crates.io:crossbeam-queue, npm:denque | `array-queue`, `concurrent-queue`, `ringbufferjs` | - | `RingQueueU64`, `new`, `len`, `isEmpty`, `isFull` |
| `cuckoofilter` | crates.io:cuckoofilter | `cuckoo-filter` | Zero-allocation CoNEXT'14 Cuckoo Filter (256x4 16-bit fingerprint slots) with O(1) insert… | `mulWrap64`, `avalanche64`, `hashBytes`, `fingerprintFromHash`, `altBucket` |
| `d` | npm:d | - | Property descriptor factory | `DescriptorFlags`, `DataDescriptor`, `AccessorDescriptor`, `containsChar`, `parseDataFlags` |
| `damerau-levenshtein` | npm:damerau-levenshtein | - | Zero-heap Damerau-Levenshtein (Optimal String Alignment) edit distance and similarity rat… | `DL_MAX_OSA_LEN`, `DL_MAX_TRUE_LEN`, `DamLevResult`, `damerauLevenshteinStepsBytes`, `damerauLevenshteinSteps` |
| `dedent` | npm:dedent | `outdent` | Zero-heap common leading indentation detector and dedent engine for multiline strings | `isHorizSpace`, `minIndent`, `stripIndent`, `indentLines` |
| `define-property` | npm:define-property | - | Define a non-enumerable property on an object. Uses Reflect.defineProperty / Object.defin… | `PropertyDescriptor`, `DefinedProp`, `TargetObject`, `init`, `get` |
| `degenerator` | npm:degenerator | - | Compiles sync JavaScript functions into async functions with automatic async/await inject… | `NameMatcherKind`, `NameMatcher`, `exact`, `prefix`, `contains` |
| `delegates` | npm:delegates | - | Property and method delegation builder (method, access, getter, setter, fluent) | `DelegationKind`, `DelegationEntry`, `Delegator`, `init`, `deinit` |
| `depd` | npm:depd | `deprecate` | Zero-heap deprecation notice formatter and deduplicated warning tracker matching npm depd… | `MAX_SEEN_HASHES`, `DepdOptions`, `defaults`, `depdHashKey`, `copySlice` |
| `dependency-graph` | npm:dependency-graph | - | Simple dependency graph with topological sort and cycle detection | `DepGraphOptions`, `DfsFrame`, `findIndex`, `removeFromList`, `formatCycleError` |
| `dezalgo` | npm:dezalgo | - | Contain async insanity so that the dark pony lord doesn't eat souls | `Dezalgo`, `wrap`, `invoke`, `flush` |
| `disjoint-sets` | crates.io:disjoint-sets | `dsu`, `union-find` | Zero-heap Disjoint Set Union (Union-Find) with path halving and union by size/rank for pu… | `DisjointSet`, `init`, `len`, `componentCount`, `find` |
| `dom-accessibility-api` | npm:dom-accessibility-api | `dom-accessibility-name` | Zero-heap W3C Accessible Name and Description computation (AccName) in pure CP | `A11yNodeInput`, `A11yNodeEx`, `ComputeNameOptions`, `NameResult`, `defaultComputeOptions` |
| `dunce` | crates.io:dunce | `unc-simplify` | - | `MAX_LEGACY_PATH`, `isIllegalWinChar`, `isWindowsReservedName`, `isSafeLegacyComponent`, `hasWindowsVerbatimPrefix` |
| `ee-first` | npm:ee-first | - | Zero-heap pure CP multi-emitter first-event race listener with automatic cleanup (clean-r… | `eefStrEq`, `EventWatch`, `FirstResult`, `empty`, `FirstRace` |
| `enum-iterator` | crates.io:enum-iterator | - | Bidirectional finite sequence and cardinality iterator over enums, structs, arrays, optio… | `All`, `ReverseAll`, `RangeIter`, `CycleIter`, `all` |
| `escalade` | npm:escalade | `find-up`, `pkg-dir` | Zero-heap ancestor directory path walker (clean-room CP implementation of npm escalade) | `AncestorWalker`, `new`, `isDone`, `next`, `remainingDepth` |
| `eventemitter2` | npm:eventemitter2 | - | Wildcard and delimiter-namespaced EventEmitter with TTL listeners, waitFor, emitAsync, an… | `createEmitter`, `onceEvent` |
| `failure` | crates.io:failure | - | Ergonomic error handling library with Fail trait, Error, SmallError, Context, Backtrace… | `setBacktraceEnabledOverride`, `resetBacktraceCache`, `isBacktraceEnabledWith`, `isBacktraceEnabled`, `BacktraceFrame` |
| `fd-lock` | crates.io:fd-lock | - | Cross-platform advisory reader-writer file locks (flock / fcntl / LockFileEx) | `LockMode`, `LockStatus`, `RwLock`, `RwLockReadGuard`, `RwLockWriteGuard` |
| `fenwick` | crates.io:fenwick | `binary-indexed-tree` | Zero-allocation Binary Indexed Tree (Fenwick Tree) with O(log N) prefix/range sums and bi… | `lowbit`, `FenwickTree`, `init`, `fromSlice`, `len` |
| `fft.js` | npm:fft.js, crates.io:microfft | `fft`, `fft-js` | Zero-allocation in-place iterative Cooley-Tukey Radix-2 FFT, IFFT, and magnitude spectrum | `absF64`, `sqrtF64`, `reduceAngle`, `sinF64`, `cosF64` |
| `fixedbitset` | crates.io:fixedbitset | `bit-set`, `bit-vec` | Zero-allocation fixed-size bitsets BitSet256/BitSet1024 with SWAR popcount, fast scanning… | `BitSet256`, `init`, `full`, `len`, `clear` |
| `flru` | npm:flru | - | A tiny (215B) and fast Least Recently Used (LRU) cache | `Flru` |
| `fraction.js` | npm:fraction.js, crates.io:fraction | `ratio`, `rational` | - | `Rational`, `absToU64`, `divTrunc64`, `gcd64`, `zero` |
| `fstream` | npm:fstream | - | Advanced filesystem streaming readers, writers, directory walkers, link handlers, and pro… | `getType`, `createReader`, `createWriter`, `collect` |
| `generate-function` | npm:generate-function | - | Module that helps you write generated JavaScript functions with indentation, unique symbo… | `isReserved`, `isProperty`, `isVariable`, `isIdentStart`, `isIdentPart` |
| `generic-pool` | npm:generic-pool | - | Generic resource pool with min/max capacity, acquire/release/destroy, priority queue, FIF… | `createPool` |
| `get-own-enumerable-property-symbols` | npm:get-own-enumerable-property-symbols | - | Return an object's own enumerable symbol properties (ported from npm/get-own-enumerable-p… | `SymbolProperty`, `getOwnEnumerablePropertySymbols` |
| `gix-commitgraph` | crates.io:gix-commitgraph | - | Read, verify, and traverse git commit graphs (1:1 port of crates.io/gix-commitgraph) | `at` |
| `gix-pack` | crates.io:gix-pack | - | Git packfile (.pack), pack index (.idx v1/v2), multi-pack-index (MIDX), delta codec, delt… | `PackList`, `init`, `initCapacity`, `deinit`, `len` |
| `glam` | crates.io:glam | `cgmath`, `nalgebra` | Zero-heap 3D math library with Vec3, unit Quat, and column-major Mat4 (Rust glam parity… | `absF64`, `sqrtF64`, `sinF64`, `cosF64`, `Vec3` |
| `has` | npm:has | - | Object.prototype.hasOwnProperty.call shortcut | `has` |
| `hash-base` | npm:hash-base | - | Abstract base class for hash-streams with block buffering and 128-bit bit-length tracking | `Encoding`, `toBuffer`, `encodeDigest`, `decodeHexNibble`, `HashBase` |
| `id-arena` | crates.io:id-arena | - | Zero-allocation typed handle arena allocator with arena_id cross-arena misuse protection… | `ArenaId`, `idaIsValid`, `IdArenaI64`, `new`, `alloc` |
| `indent-string` | npm:indent-string | `indent` | Zero-heap multi-line string indenter matching npm indent-string (180M+/wk) in pure CP | `writeRepeat`, `isLineBlank`, `indentStringWith`, `indentString` |
| `indexmap` | crates.io:indexmap | `linked-hash-map` | Pure CP zero-allocation insertion-order-preserving hash map (Rust indexmap v2 parity, reu… | `CmpOrdering`, `BoundKind`, `IndexBound`, `included`, `excluded` |
| `io-close` | crates.io:io-close | - | Explicit error-preserving handle close utilities for I/O writers | `mapErrno`, `closeRawFd`, `closeWriter`, `ClosableFile`, `fromRawFd` |
| `is-property` | npm:is-property | - | Tests if a JSON property can be accessed using . syntax | `CodeRange`, `inRanges`, `isIdentifierStart`, `isIdentifierPart`, `isProperty` |
| `is-retry-allowed` | npm:is-retry-allowed | - | Is retry allowed for Error? | `isRetryAllowed` |
| `isstream` | npm:isstream | - | Determine if an object is a Stream, Readable, Writable, or Duplex | `StreamObject`, `isStream`, `isReadable`, `isWritable`, `isDuplex` |
| `iterare` | npm:iterare | - | Lazy composable iterator adapters (map, filter, take, drop, takeWhile, dropWhile, slice… | `ZipPair`, `EnumEntry`, `SliceIter`, `init`, `next` |
| `itertools` | crates.io:itertools | `lodash` | Pure CP zero-allocation iterator combinators and sequence algorithms (Rust itertools pari… | `PartitionResult`, `CartesianPair`, `minmax`, `isSorted`, `isSortedDesc` |
| `itoa` | crates.io:itoa | `ryu` | Fast zero-heap two-digits-per-step integer-to-ASCII formatter (clean-room CP implementati… | `DivMod100`, `DivRem1e16`, `DecimalPairs`, `init`, `tens` |
| `kalmanjs` | npm:kalmanjs | `kalman-filter` | Zero-allocation 1D scalar Kalman filter for sensor denoising, smoothing, and linear state… | `Kalman1D`, `new`, `withModel`, `filter`, `filterOnly` |
| `kiddo` | crates.io:kiddo | `kd-tree`, `kdtree` | Zero-allocation static 2D KD-Tree spatial index with exact nearest-neighbor and radius ra… | `KdPoint2D`, `NearestResult`, `KdNode`, `BuildTask`, `SearchFrame` |
| `kqueue` | crates.io:kqueue | - | High-level kqueue(2) event notification watcher interface (1:1 port of crates.io/kqueue) | `durationToTimespec`, `timespecToDuration`, `handleProcEvent`, `handleVnodeEvent` |
| `limiter` | npm:limiter | - | A generic rate limiter for the web and node.js. Useful for API clients, web crawling, or… | `getMilliseconds`, `clampWaitMs`, `wait`, `RequestQueue`, `init` |
| `linked-hash-set` | crates.io:linked_hash_set | `linked_hash_set` | HashSet with insertion ordering (pure CP 1:1 port of crates.io/linked_hash_set) | `LinkedHashSetWithContext`, `LinkedHashSet` |
| `local-channel` | crates.io:local-channel | - | Non-thread-safe multi-producer, single-consumer (MPSC) FIFO channel with local waker supp… | `LocalWaker`, `init`, `register`, `wake`, `isRegistered` |
| `lowlight` | npm:lowlight | - | Virtual syntax highlighting for virtual DOMs and non-HTML things (HAST AST emitter over h… | `HighlightOptions`, `AutoOptions`, `GrammarKind`, `AliasEntry`, `DefaultAlias` |
| `lru-memoizer` | npm:lru-memoizer | - | Memoize sync and async functions with an LRU cache, per-item TTL, and in-flight coalescing | `MemoizerOptions`, `ListenerEntry`, `PendingLoad`, `computeKey`, `emitListeners` |
| `lru-slab` | crates.io:lru-slab | `slab-lru` | Zero-heap pre-allocated O(1) intrusive LRU slab cache matching crates.io #415 lru-slab (3… | `GetResult`, `EvictResult`, `SlabEntry`, `LruSlab`, `new` |
| `make-dir` | npm:make-dir | - | Zero-heap recursive directory creation planner with invalid-char validation, prefix chain… | `MakeDirOptions`, `defaults`, `isValidDirPath`, `mkdStrEq`, `mkdExists` |
| `maybe-async` | crates.io:maybe-async | - | Unify sync and async implementations by stripping async/await keywords, unwrapping AFIT F… | `BuildMode`, `asyncMode`, `syncMode`, `ItemTarget`, `detectItemTarget` |
| `maybe-rayon` | crates.io:maybe-rayon | - | Either acts as rayon or creates a single-threaded facade with ThreadPool, Scope, join, an… | `ThreadPoolBuilder`, `new`, `default`, `numThreads`, `build` |
| `metro-symbolicate` | npm:metro-symbolicate | - | Metro bundler stack trace, profiler map, attribution, Chrome trace, and heap snapshot sym… | `GoogleIgnoreListConsumer`, `init`, `deinit`, `ingestBasicMap`, `ensureBuilt` |
| `micromap` | crates.io:micromap | - | Fast, fixed-capacity, stack-allocated Map and Set with linear search, full Entry API, and… | `KeyValue`, `KeyValueRef`, `KeyValueMut`, `keyEql`, `valEql` |
| `mitt` | npm:mitt | - | Zero-allocation tiny functional event emitter with wildcard '*' support in pure CP (npm m… | `MittListener`, `empty`, `MittDispatch`, `mitStrEq`, `mitIsWildcard` |
| `mysql2` | npm:mysql2, crates.io:mysql | `mysql`, `mysql_async` | Zero-heap MySQL / MariaDB / TiDB connection string parser (mysql:// URI & Go-style user:p… | `MysqlConfig`, `eqBytes`, `startsWith`, `parsePort`, `indexOf` |
| `natord` | crates.io:natord | `alphanumeric-sort` | Zero-heap arbitrary-precision human natural sort comparator, case-insensitive comparator… | `compareImpl`, `compareNatural`, `compareNaturalIgnoreCase`, `isSortedNatural`, `sortNatural` |
| `netstring` | crates.io:netstring | `scgi-netstring` | Zero-heap D. J. Bernstein Netstring (len:payload,) framing encoder and streaming decoder… | `NetstringFrame`, `isOk`, `isIncomplete`, `isInvalid`, `payload` |
| `nice-try` | npm:nice-try | - | Tries to execute a function and discards any error that occurs | `niceTry`, `niceTryWith`, `niceTryOr`, `niceTryOrWith`, `niceTryVoid` |
| `node-abort-controller` | npm:node-abort-controller | - | WHATWG AbortController and AbortSignal implementation | `AbortEvent`, `AbortListenerEntry`, `AbortSignal`, `init`, `deinit` |
| `node-pid-controller` | npm:node-pid-controller, crates.io:pid_control | `pid`, `pid-controller` | Zero-heap industrial PID controller with anti-windup clamping and derivative filtering in… | `PidConfig`, `PidTerms`, `PidController`, `setTunings`, `setDt` |
| `noise` | crates.io:noise | `perlin`, `simplex-noise` | Zero-heap 2D/3D Improved Perlin Noise, Value Noise, and Fractal Brownian Motion (fBm) in… | `floorInt`, `fade`, `lerp`, `grad2`, `grad3` |
| `npm-run-path` | npm:npm-run-path | - | Zero-heap PATH builder that prepends ancestor node_modules/.bin (and cap_modules/.bin) di… | `RunPathOptions`, `defaults`, `forCap`, `nrpPushBytes`, `nrpPushChar` |
| `num-iter` | crates.io:num-iter | - | Zero-heap stepped numeric range iterators for signed and unsigned 64-bit integers with ov… | `nitrAbsI64`, `nitrCheckedAddI64`, `nitrDiffU64`, `nitrAdvanceSigned`, `RangeStep` |
| `number_prefix` | crates.io:number_prefix | `number-prefix` | Zero-heap SI decimal (k/M/G/T/P/E) and IEC binary (Ki/Mi/Gi/Ti/Pi/Ei) numeric prefix form… | `PrefixKind`, `PrefixedNumber`, `decimalPrefix`, `binaryPrefix`, `npfWriteStr` |
| `optionator` | npm:optionator | - | Zero-heap CLI option specification and auto-aligned --help documentation generator in pur… | `OptionSpec`, `optnLeftColLen`, `formatOptionRow`, `generateHelp`, `findOptionSpec` |
| `p-all` | npm:p-all | - | Zero-allocation bounded-concurrency batch task planner (npm p-all v5 parity) powered by p… | `pallFindSlot`, `PAllPlanner`, `new`, `addTask`, `dispatchNext` |
| `p-limit` | npm:p-limit | - | Zero-allocation concurrency limiter and FIFO task slot scheduler (p-limit parity) powered… | `SubmitResult`, `CompleteResult`, `plClampConcurrency`, `PLimit`, `new` |
| `p-locate` | npm:p-locate | - | Zero-allocation bounded-concurrency ordered/unordered locator planner (npm p-locate v7 eq… | `PLocateOptions`, `defaults`, `LocateCandidate`, `plocEmptyCandidate`, `PLocatePlanner` |
| `p-map` | npm:p-map | - | Zero-heap bounded-concurrency batch planner, chunk partitioner, and token-bucket rate lim… | `BatchSlice`, `PMapOptions`, `defaultPMapOptions`, `PMapSkip`, `pMapSkip` |
| `p-queue` | npm:p-queue | - | Zero-heap priority task queue with concurrency limit, pause/resume, and active/pending tr… | `QueueTask`, `QueueOptions`, `default`, `TaskQueue`, `new` |
| `p-retry` | npm:p-retry | `async-retry`, `backoff`, `backon` | Zero-heap exponential backoff & retry policy state machine with min/max caps, jitter, and… | `RetryPolicy`, `exponential`, `constant`, `rbkClampDelay`, `rbkMix64` |
| `p-settle` | npm:p-settle | - | Zero-allocation bounded-concurrency Promise.allSettled task planner (npm p-settle v5 pari… | `SettleStatus`, `SettledEntry`, `psetFindSlot`, `PSettlePlanner`, `new` |
| `parry2d` | crates.io:parry2d | `aabb2d` | Zero-allocation 2D axis-aligned bounding box (AABB) collision detection, union, intersect… | `minF64`, `maxF64`, `Pt2`, `new`, `Aabb2` |
| `parry3d` | crates.io:parry3d, npm:aabb-3d | `aabb-2d`, `aabb3d`, `box-intersect` | Zero-allocation 3D Axis-Aligned Bounding Box (AABB) collision detection, union/intersecti… | `Pt3`, `abAbs`, `abMin`, `abMax`, `Aabb3` |
| `path-exists` | npm:path-exists | - | Zero-heap path/file/directory existence checker with symlink awareness and batch filterin… | `pathExistsInEntries`, `fileExistsInEntries`, `dirExistsInEntries`, `realPathExistsInEntries`, `countExistingPaths` |
| `path-slash` | crates.io:path-slash | - | - | `pshIsAsciiAlpha`, `pshIsSep`, `pshWriteByte`, `pshValidUtf8Len`, `pshIsAbs` |
| `perlin-noise` | npm:perlin-noise | `simplex-noise` | - | `floorF64`, `permAt`, `lerpF64`, `grad1D`, `grad2D` |
| `petgraph` | crates.io:petgraph | `graphlib` | Zero-allocation directed/undirected graph and classic graph algorithms (BFS, iterative DF… | `pgcSatAdd`, `DiGraph`, `new`, `nodeCount`, `edgeCount` |
| `point-in-polygon` | npm:point-in-polygon, crates.io:geo-types | `polygon`, `robust-point-in-polygon` | - | `Pt2`, `absF64`, `sqrtF64`, `signedArea`, `area` |
| `predicates` | crates.io:predicates, crates.io:predicates-core | - | Zero-heap composable boolean predicates (IntPredicate, StrPredicate, FloatPredicate) for… | `prdEqIgnoreCase`, `prdIsFinite`, `IntPredKind`, `IntPredOp`, `empty` |
| `promise` | npm:promise | - | Promises/A+ core, ES6 combinators (all/allSettled/race/any/finally/done), synchronous ins… | - |
| `promise-retry` | npm:promise-retry | - | Retries a function that returns a result/error with exponential backoff — pure CP port of… | `AttemptOutcome`, `RetryResult`, `isRetryError`, `promiseRetry` |
| `proper-lockfile` | npm:proper-lockfile | - | Inter-process and inter-machine atomic lockfile using mkdir, mtime precision probing, sta… | `MtimePrecision`, `ProbeResult`, `nowMs`, `sleepMs`, `getMtimeMs` |
| `property-information` | npm:property-information | - | Zero-allocation HTML/SVG attribute and DOM property name mapping table | `PropInfo`, `pinfMake`, `pinfNotFound`, `pinfMatchPair`, `findHtmlProp` |
| `qified` | npm:qified | - | Lightweight message and task queue abstraction with hooks and in-memory providers (npm/qi… | `nowMs`, `QMessage`, `TopicHandler`, `MemoryMessageProviderOptions`, `MemoryMessageProvider` |
| `quadtree_rs` | crates.io:quadtree_rs, npm:d3-quadtree | `quadtree`, `quadtree-js` | Zero-allocation pooled 2D QuadTree spatial index supporting point insertion, automatic su… | `Rect2`, `new`, `contains`, `intersects`, `QuadItem` |
| `quansync` | npm:quansync | - | Write functions that work in both sync and async modes via dual-mode quansync generators… | `QuansyncValue`, `isThenable`, `StepResult`, `QuansyncGenerator`, `isQuansyncGenerator` |
| `quaternion` | npm:quaternion | `gl-quat` | - | `Quat`, `Point3`, `absF64`, `sqrtF64`, `wrapAngle` |
| `queue` | npm:queue | - | Asynchronous function queue with bounded concurrency, timeout, and array-like API | `QueueEvent`, `JobResult`, `ok`, `fail`, `pending` |
| `quick-lru` | npm:quick-lru | - | Zero-heap two-generation QuickLRU cache (QuickLruI64) with O(1) rotation eviction (clean… | `QlruSlot`, `qlruStrEq`, `QuickLruI64`, `new`, `maxSize` |
| `radix-ui` | npm:radix-ui | - | Unified Radix UI accessible headless primitive registry and state machines (1:1 port of n… | `Direction`, `CheckedState`, `Orientation`, `PrimitiveSpec`, `PrimitiveState` |
| `radix_trie` | crates.io:radix_trie | `qp-trie`, `trie-search` | Zero-allocation LCRS static-pool byte prefix tree (Trie) with exact lookup, deletion, pre… | `TrieNode`, `empty`, `LongestMatch`, `none`, `Trie` |
| `resolve-from` | npm:resolve-from | - | Zero-heap Node.js/CP module specifier resolver from a base directory with relative, scope… | `rfExists`, `isRelativeSpecifier`, `isScopedSpecifier`, `rfProbeBase`, `rfResolveRelativeBase` |
| `retry-after` | crates.io:retry-after | - | Zero-heap RFC 9110 HTTP Retry-After header parser and formatter (delay-seconds & HTTP-dat… | `RetryAfter`, `parseUint`, `parseMonth`, `isLeapYear`, `daysInMonth` |
| `retry-policies` | crates.io:retry-policies | - | A collection of plug-and-play retry policies | `Duration`, `zero`, `fromSecs`, `fromMillis`, `fromMicros` |
| `roaring` | crates.io:roaring | - | Zero-allocation Roaring Bitmap with 16-bit high-key containers, binary search, rank, and… | `highKey`, `lowVal`, `combineKeyVal`, `BinSearch`, `RoaringContainer` |
| `rope-sequence` | npm:rope-sequence | - | A persistent sequence data structure represented as a mostly-balanced tree (npm rope-sequ… | `RopeNodeKind`, `RopeNode`, `createLeaf`, `createLeafOwned`, `createAppend` |
| `run-async` | npm:run-async | - | Utility method to run a function either synchronously or asynchronously using a callback… | `OutcomeKind`, `WarningKind`, `Deferred`, `resolved`, `rejected` |
| `rust_decimal` | crates.io:rust_decimal | `bigdecimal` | - | `absToU64`, `clampScale`, `pow10F64`, `ParseDecResult`, `Decimal` |
| `rustfft` | crates.io:rustfft | `fft`, `microfft` | Zero-allocation in-place radix-2 Cooley-Tukey FFT, IFFT, magnitude spectrum, and Hann/Ham… | `Complex`, `sqrtF64`, `sinF64`, `cosF64`, `isPowerOfTwo` |
| `segment-tree` | crates.io:segment-tree | `rmq` | Zero-allocation iterative 2*N Segment Tree with O(log N) rangeSum, rangeMin, rangeMax, an… | `RangeStats`, `minI64`, `maxI64`, `SegmentTree`, `init` |
| `serde-tokenstream` | crates.io:serde_tokenstream | `serde_tokenstream` | A serde deserializer for proc_macro::TokenStreams: TokenDe, OrderedMap, TokenStreamWrappe… | `Span`, `callSite`, `init`, `join`, `len` |
| `seroval-plugins` | npm:seroval-plugins | - | Web API serialization plugins for seroval (AbortSignal, Blob, CustomEvent, DOMException… | `WebPluginKind`, `WebPluginDescriptor`, `findWebPluginByTag`, `findWebPluginByKind`, `registerWebPlugin` |
| `slab` | crates.io:slab | `generational-arena`, `slotmap` | Zero-heap pre-allocated O(1) slab allocator with intrusive free-list (clean-room port of… | `SlabEntryI64`, `SlabI64`, `new`, `len`, `capacity` |
| `slotmap` | crates.io:slotmap | - | Zero-allocation generational-index slot map (SlotKey, SlotMapI64, SecondaryMapI64) with O… | `slmIsOccupiedVersion`, `slmAllocVersion`, `slmFreeVersion`, `SlotKey`, `nullKey` |
| `smallvec` | crates.io:smallvec | `tinyvec` | Zero-heap inline stack vector with push/pop/insert/remove/swapRemove/dedup (clean-room CP… | `AllocLayout`, `fromSizeAlign`, `array`, `invalid`, `paddingNeededFor` |
| `smol_str` | crates.io:smol_str, crates.io:compact_str | `smol-str` | Zero-heap pure-CP O(1)-clone small string optimization (24-byte inline SSO + read-only sl… | `smolGetByte`, `smolMinUsize`, `SmolStr`, `empty`, `new` |
| `splines` | crates.io:splines | `cubic-spline`, `kurbo` | Zero-heap Natural Cubic Spline (Thomas O(N)), Catmull-Rom spline, quadratic/cubic Bezier… | `Vec2`, `CubicSpline`, `build`, `isValid`, `knotCount` |
| `split2` | npm:split2 | - | Zero-allocation streaming line splitter across arbitrary chunk boundaries (LF & CRLF) in… | `sp2Min`, `sp2CopyBytes`, `LineSplitter`, `new`, `withMaxLen` |
| `standard-as-callback` | npm:standard-as-callback | - | Bridge Result/Promise-style outcomes to Node-style (err, value) callbacks with spread and… | `Options`, `Outcome`, `normalizeReason`, `asCallback`, `asCallbackWithCtx` |
| `stream-buffers` | npm:stream-buffers | - | Buffer-backed Streams for reading and writing | `Encoding`, `decodeString`, `encodeBytes`, `calcNewCapacity`, `growBuffer` |
| `stream-events` | npm:stream-events | - | Attach one-shot reading and writing lifecycle events to a stream's _read and _write callt… | `StreamEvents`, `attach`, `read`, `write` |
| `stream-shift` | npm:stream-shift | - | Returns the next buffer/object in a stream's readable queue (npm stream-shift 1:1 port in… | `ReadableState`, `ReadableStream`, `read`, `getStateLength`, `shift` |
| `streaming-iterator` | crates.io:streaming-iterator | - | Streaming iterators, double-ended/mutable streaming iterators, sources, windows_mut, and… | `Ordering`, `SizeHint`, `exact`, `unbounded`, `new` |
| `strict-event-emitter` | npm:strict-event-emitter | - | Type-safe EventEmitter with listener management, maxListeners leak warning, prependListen… | `ListenerEntry`, `MemoryLeakError`, `formatMessage`, `Emitter`, `init` |
| `stringprep` | crates.io:stringprep | `saslprep` | Zero-heap RFC 3454 / RFC 4013 SASLprep & Nameprep string preparation for SCRAM-SHA-256, P… | `PrepResult`, `DecCp`, `decodeUtf8`, `encodeUtf8`, `isMappedToNothing` |
| `stylis` | npm:stylis | - | Zero-heap CSS minifier and nested selector preprocessor in pure CP | `stylIsWs`, `stylPushByte`, `stylIsStripAfter`, `stylIsStripBefore`, `minifyCss` |
| `suffix` | crates.io:suffix | `divsufsort`, `suffix-array` | Zero-heap static Suffix Array + Kasai O(N) LCP array with O(M log N) binary search, occur… | `LrsResult`, `compareSuffixes`, `SuffixArray`, `build`, `len` |
| `text-segmentation` | npm:text-segmentation | - | Unicode Text Segmentation (UAX #29) grapheme, word, and sentence breaker built on unicode… | `GraphemeClass`, `toCodePoints`, `fromCodePoint`, `codePointToClass`, `graphemeBreakAtIndex` |
| `thin-vec` | crates.io:thin-vec | - | Zero-heap compact ThinVec<i64> with push/pop/insert/remove/swapRemove/dedup/truncate and… | `ThinVecI64`, `new`, `fromSlice`, `len`, `capacity` |
| `thingies` | npm:thingies | - | Collection of caches, LRU/TTL maps, locks, reactive values, PRNG, hashing, and timing que… | `encode64`, `decode64`, `encodeUriComponent`, `dataUri`, `hash` |
| `through2` | npm:through2 | - | Tiny utilities for inserting transformation logic into Node.js stream and Web Streams pip… | `FnKind`, `TransformState`, `TransformOptions`, `effectiveWritableHwm`, `effectiveReadableHwm` |
| `tinyqueue` | npm:tinyqueue | - | The smallest and simplest priority queue (binary min-heap) | `defaultCompare`, `TinyQueue` |
| `tinyvec` | crates.io:tinyvec | - | Zero-heap 100%-safe inline stack vector (TinyVecI64 & TinyVecU32) with insert, swapRemove… | `TinyVecI64`, `new`, `len`, `capacity`, `isEmpty` |
| `title-case` | npm:title-case, crates.io:titlecase | `titlecase` | Zero-allocation AP/Chicago style English title-case, sentence-case, and capitalization en… | `isUpper`, `isLower`, `isSmallWord`, `isWordChar`, `isAllCapsAcronym` |
| `toposort` | npm:toposort | - | Topological sort of directed acyclic graphs (like dependency lists) | `Edge`, `toposort`, `array`, `visit`, `uniqueNodes` |
| `ucd-trie` | crates.io:ucd-trie | `unicode-trie` | Pure CP zero-allocation compressed two-level bitmap Trie for O(1) Unicode codepoint membe… | `utPopcount64`, `utAllOnes64`, `UcdTrie`, `new`, `init` |
| `ufo` | npm:ufo | - | Zero-heap URL protocol detection, slash normalization, and safe URL joining utilities | `ufoIsAlpha`, `ufoIsSchemeChar`, `ufoProtocolEnd`, `ufoCopyBytes`, `hasProtocol` |
| `uluru` | crates.io:uluru | - | Servo's fixed-capacity zero-allocation inline LRU cache | `LRUCache` |
| `unique-filename` | npm:unique-filename | - | Generate a unique filename for use in temporary directories or caches | `uniqueFilename`, `uniqueTempFile` |
| `unist-util-visit` | npm:unist-util-visit | `unist-util-is`, `unist-util-visit-parents` | Zero-heap unist AST tree pre-order/post-order visitor and node matcher (covers unist-util… | `UnistNode`, `uuvStrEq`, `UnistTree`, `addNode`, `isNode` |
| `utila` | npm:utila | - | Utility helpers for arrays, objects, strings, math, classic mixins, and event emitters | `repeat`, `pad`, `padInt`, `padZero`, `clamp` |
| `wordwrap` | npm:wordwrap | - | Zero-heap column-width text word wrapper with indentation, soft/hard modes, and newline p… | `wwrpIsInlineWs`, `wwrpPushByte`, `wwrpPushSpaces`, `wwrpPushSlice`, `WwrpEmitRes` |
| `yallist` | npm:yallist | - | Zero-allocation O(1) doubly linked list backed by a fixed 64-slot freelist pool (npm yall… | `yalValidHandle`, `YallistU64`, `new`, `len`, `capacity` |
| `yocto-queue` | npm:yocto-queue | - | Tiny O(1) FIFO queue data structure (clean-room zero-heap CP implementation of npm yocto… | `PopU64Result`, `PopI64Result`, `YoctoQueueU64`, `new`, `size` |
| `zerotrie` | crates.io:zerotrie, npm:trie-prefix-tree | `prefix-trie`, `trie-search` | Zero-allocation compact left-child right-sibling prefix trie (ZeroTrie) for fast static/p… | `TrieNode`, `empty`, `PrefixMatch`, `findChild`, `LegacyZeroTrie` |

## 10. Database, Storage & Media

> 数据库 / 文件存储 / 音视频与图像处理（共 135 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/dav1d` | c:dav1d | `dav1d` | VideoLAN dav1d (v1.5.4) high-performance royalty-free AV1 video decoder for CP via prebui… | `cp_dav1d_version`, `cp_dav1d_version_api`, `cp_dav1d_open`, `cp_dav1d_flush`, `cp_dav1d_close` |
| `@cap/dr_libs` | c:dr_libs | `dr_libs` | Single-header zero-dependency WAV, MP3, and FLAC audio decoders/encoders (dr_libs) | `cp_drwav_encode_pcm16_mem`, `cp_drwav_decode_pcm16_mem`, `cp_drflac_decode_pcm16_mem`, `cp_dr_free`, `WavBytes` |
| `@cap/duckdb` | c++:duckdb | `duckdb` | DuckDB (v1.2.1) in-process analytical SQL OLAP database for CP via prebuilt dynamic libra… | `duckdb_open`, `duckdb_close`, `duckdb_connect`, `duckdb_disconnect`, `duckdb_query` |
| `@cap/expat` | c:libexpat | `expat`, `libexpat` | Stream-oriented XML 1.0 SAX parser (libexpat 2.6.4) native C binding | `cp_expat_version`, `cp_expat_count_elements`, `versionString`, `countElements` |
| `@cap/flac` | c:flac | `flac` | Xiph libFLAC 1.4.3 lossless audio encoder and decoder engine | `cp_flac_version`, `cp_flac_vendor`, `cp_flac_encode_pcm16_test`, `version`, `vendor` |
| `@cap/freetype` | c:freetype | `freetype` | FreeType 2.13.3 industrial-standard TrueType/SFNT font rasterization engine | `cp_ft_init`, `cp_ft_done`, `cp_ft_version`, `cp_ft_new_memory_face`, `cp_ft_done_face` |
| `@cap/harfbuzz` | c++:harfbuzz | `harfbuzz` | HarfBuzz (v15.2.0) industrial-standard OpenType text shaping engine (CJK/Arabic/Latin/Ind… | `cp_hb_version_string`, `cp_hb_buffer_create`, `cp_hb_buffer_destroy`, `cp_hb_buffer_reset`, `cp_hb_buffer_add_utf8` |
| `@cap/libavif` | c:libavif | `libavif` | AOMediaCodec libavif (v1.2.1) AVIF/HEIF image container & pixel format library | `cp_avif_version`, `cp_avif_pixel_format_to_string`, `cp_avif_image_create`, `cp_avif_image_destroy`, `cp_avif_image_width` |
| `@cap/libvpx` | c:libvpx | `libvpx` | Google libvpx 1.15.0 royalty-free VP8/VP9 video codec for CP via prebuilt dynamic library | `cp_vpx_version_str`, `cp_vpx_vp8_enc_cfg_default`, `cp_vpx_vp9_dec_open_close`, `Vp8DefaultSize`, `versionStr` |
| `@cap/libyuv` | c++:libyuv | `libyuv` | Google libyuv high-performance YUV/RGB pixel conversion, scaling, and rotation | `I420ToARGB`, `ARGBToI420`, `ARGBScale`, `I420Rotate`, `absI32` |
| `@cap/lmdb` | c:lmdb | `lmdb` | Lightning Memory-Mapped Database (LMDB 0.9.33) zero-copy KV engine | `MDB_val`, `mdb_version`, `mdb_strerror`, `mdb_env_create`, `mdb_env_set_mapsize` |
| `@cap/ogg` | c:ogg | `ogg` | Xiph libogg 1.3.5 bitstream container framing and page muxing engine | `cp_ogg_stream_init`, `cp_ogg_stream_packetin`, `cp_ogg_stream_pageout`, `cp_ogg_stream_flush`, `cp_ogg_stream_clear` |
| `@cap/opus` | c:opus | `opus` | Xiph libopus 1.5.2 low-latency audio codec for voice AI agents and WebRTC in CP | `opus_get_version_string`, `opus_encoder_create`, `opus_encoder_destroy`, `opus_encode`, `opus_decoder_create` |
| `@cap/oxfmt` | crates.io:oxc_formatter | `oxc_formatter`, `oxfmt` | Official Oxc Formatter (oxfmt / oxc_formatter) native Rust C-ABI bindings & cap:task plug… | `version`, `format`, `check`, `oxfmtVinyl`, `oxfmtPlugin` |
| `@cap/oxipng` | crates.io:oxipng | `imagemin-pngquant`, `oxipng` | oxipng native Rust C-ABI bindings (lossless PNG optimizer) & cap:task plugin | `version`, `optimize`, `oxipngVinyl`, `oxipngPlugin` |
| `@cap/pdfium` | c++:pdfium | `pdfium` | Google PDFium PDF rendering & text extraction engine (prebuilt dynamic library) | `FPDF_InitLibrary`, `FPDF_DestroyLibrary`, `FPDF_LoadMemDocument`, `FPDF_CloseDocument`, `FPDF_GetPageCount` |
| `@cap/resvg` | crates.io:resvg | `@resvg/resvg-js`, `resvg` | resvg native Rust C-ABI bindings (SVG-to-PNG renderer) & cap:task plugin | `version`, `renderPng`, `svgToPngVinyl`, `svgToPngPlugin` |
| `@cap/sandbox-policy` | cp-native | - | Pure-CP Codex-style command & workspace sandbox/approval policy engine for multi-tenant c… | `std`, `ApprovalMode`, `SandboxMode`, `CommandRisk`, `PolicyAction` |
| `@cap/sdl3` | c:SDL | `SDL`, `sdl3` | SDL3 (v3.2.8) cross-platform window, audio, input & GPU abstraction for CP via prebuilt d… | `cp_sdl_version`, `cp_sdl_revision`, `cp_sdl_cpu_count`, `cp_sdl_system_ram`, `cp_sdl_init_headless` |
| `@cap/sea-query` | crates.io:sea-query | `sea-query` | sea-query native Rust dynamic SQL query builder (MySQL/Postgres/SQLite) C-ABI bindings | `Dialect`, `dialectCode`, `version`, `buildSelect`, `buildInsert` |
| `@cap/stb` | c:stb | `stb` | Single-header image decoding (PNG/JPG/BMP/TGA/GIF), PNG encoding and SIMD image resizing… | `cp_stbi_load_from_memory`, `cp_stbi_image_free`, `cp_stbi_write_png_to_mem`, `cp_stbiw_free`, `cp_stbir_resize_rgba8` |
| `@cap/symphonia` | crates.io:symphonia | `symphonia` | Lightweight native Rust Symphonia audio demuxer & decoder (MP3/AAC/FLAC/Vorbis/ALAC/WAV/O… | `AudioInfo`, `deinit`, `DecodedAudioF32`, `frameCount`, `durationMs` |
| `@cap/usvg` | crates.io:usvg | `usvg` | usvg native Rust SVG parser & simplifier C-ABI bindings | `SvgSize`, `version`, `simplify`, `getSize` |
| `@cap/vorbis` | c:vorbis | `vorbis` | Xiph libvorbis 1.3.7 royalty-free audio codec (self-contained with libogg) | `cp_vorbis_version_string`, `cp_vorbis_encoder_test_init`, `versionString`, `encoderTestInit` |
| `@cap/web-push` | npm:web-push | `vapid`, `webpush` | Pure-CP RFC 8291/8292 Web Push & VAPID protocol library: subscription JSON parsing, origi… | `PushUrgency`, `PushSubscription`, `VapidDetails`, `isJsonWs`, `isHexDigit` |
| `ajv-formats` | npm:ajv-formats | - | Zero-allocation JSON Schema Draft 2019-09/2020-12 string format validators: date, time, d… | `ajvfIsDigit`, `ajvfIsAlpha`, `ajvfIsAlphaNum`, `ajvfIsHex`, `ajvfParse2Digits` |
| `ascii-canvas` | crates.io:ascii-canvas | - | Simple canvas for drawing box-drawing lines and ANSI-styled text with shifted/styled view… | `TermColor`, `TermAttr`, `ansiFgCode`, `ansiBgCode`, `ansiAttrCode` |
| `avif-serialize` | crates.io:avif-serialize | - | Minimal writer for AVIF header structure (MPEG/HEIF/MIAF/ISO-BMFF) — 1:1 port of crates.i… | `AvifFileResult`, `AvifVecResult`, `Aviffy`, `new`, `deinit` |
| `bare-os` | npm:bare-os | - | Low-level operating system utilities for Bare / CP | `OSErrorInfo`, `unknownSignal`, `titleOverflow`, `platform`, `arch` |
| `character-entities` | npm:character-entities | `character-entities-html4`, `character-entities-legacy`, `character-reference-invalid`, `decode-named-character-reference` | Zero-allocation HTML5 named and numeric character reference decoder and encoder (covers d… | `mapInvalidCharRef`, `decodeNamedEntity`, `decodeNumericEntity`, `decodeEntities`, `encodeEntities` |
| `chokidar` | npm:chokidar | - | Zero-heap pure CP file watcher state machine, snapshot differ, debounce engine, and glob… | `chkStrEq`, `WatchEvent`, `ChokidarOptions`, `defaults`, `TrackedEntry` |
| `class-transformer` | npm:class-transformer | - | Decorator-driven plain-object <-> class-instance transformation, versioning, groups & ser… | `TransformationType`, `ExclusionStrategy`, `ClassTransformOptions`, `defaults`, `ExposeOptions` |
| `create-require` | npm:create-require | - | Normalized Node.js createRequire filename resolution and module lookup path builder (migr… | `RequireContext`, `deinit`, `isDir`, `joinAlloc`, `nodeModulePaths` |
| `cursor-icon` | crates.io:cursor-icon | - | Cross platform cursor icon type | `ParseError`, `message`, `display`, `eql`, `CursorIcon` |
| `d3-format` | npm:d3-format | - | Zero-heap D3/Python-style number format specifier parser and formatter for CP (clean-room… | `FormatSpec`, `d3fIsAlign`, `d3fIsType`, `parseFormatSpec`, `d3fPow10F64` |
| `d3-path` | npm:d3-path | - | Zero-allocation Canvas-to-SVG path string serializer (moveTo, lineTo, quadraticCurveTo, b… | `d3pPushStr`, `d3pPushU64`, `d3pPushNum`, `SvgPath`, `new` |
| `detect-newline` | npm:detect-newline | `normalize-newline` | Zero-allocation dominant newline detector and cross-platform LF/CRLF normalizer | `NewlineStats`, `analyzeNewlines`, `detectNewline`, `detectNewlineGraceful`, `normalizeToLf` |
| `drizzle-kit` | npm:drizzle-kit | - | Drizzle ORM schema migration, snapshot diffing, DDL generation, introspection, and studio… | `PushResult`, `init`, `deinit`, `statementCount`, `warningCount` |
| `enumn` | crates.io:enumn | - | Convert primitive integers into unit enum variants via safe discriminant lookup and #[der… | `fromInt`, `toI64`, `isValidDiscriminant`, `isValidReprType`, `VariantDecl` |
| `estree-walker` | npm:estree-walker, npm:acorn-walk | `estraverse` | Zero-allocation index-pooled ESTree AST arena and non-recursive DFS walker with skip, rem… | `EstreeNodeKind`, `WalkPhase`, `WalkEvent`, `EstreeNode`, `EstwFrame` |
| `find-root` | npm:find-root | - | Find the closest package directory by walking up parent directories | `defaultCheck`, `findRoot`, `findRootWithCheck` |
| `find-up-simple` | npm:find-up-simple | - | Find a file or directory by walking up parent directories | `EntryType`, `FindUpOptions`, `toPath`, `pathRoot`, `matchesEntry` |
| `finl-unicode` | crates.io:finl_unicode | `finl_unicode` | Fast O(1) multistage-table Unicode General Categories and UAX #29 Extended Grapheme Clust… | `lookupCatPage`, `lookupCatValue`, `lookupGpPage`, `lookupGpValue`, `MajorCategory` |
| `font-types` | crates.io:font-types | - | Common scalar data types used in OpenType/TrueType font files (Fixed, F2Dot14, Tag, Glyph… | `readBeU16`, `writeBeU16`, `readBeI16`, `writeBeI16`, `readBeU32` |
| `fontdb` | crates.io:fontdb | - | Simple, in-memory font database with CSS Fonts Level 4 query matching and embedded TrueTy… | `collectFamilies`, `parseFaceInfo`, `isFontFileName`, `Database`, `init` |
| `fontkit` | npm:fontkit | - | Advanced font engine for TrueType, OpenType, WOFF, WOFF2, TTC, and DFont with OpenType/AA… | `tagToU32`, `u32ToTag`, `tagEquals`, `binarySearchU32`, `binarySearchU16` |
| `format` | npm:format | - | printf-like string formatting (%s, %d, %i, %f, %j, %o, %b, %c, %x, %X, %%) with precision… | `argAsInt`, `argAsFloat`, `appendArgStr`, `appendArgJson`, `appendFixedFloat` |
| `formatly` | npm:formatly | - | Formats files with whatever formatter your project is already using (CP port of JoshuaKGo… | `FormatterId`, `RunnerKind`, `PackageAgent`, `CommandSpec`, `deinit` |
| `formdata-node` | npm:formdata-node | - | Spec-compliant FormData, Blob, File, and fileFromPath implementation | `FormDataValueKind`, `FormDataValue`, `fromText`, `fromFile`, `isString` |
| `formidable` | npm:formidable | - | Zero-heap pure CP multipart/form-data parser for fields and file uploads (clean-room MIT… | `frmIsOws`, `frmIsTokenChar`, `frmTrimOws`, `frmSkipOws`, `frmIsBoundaryTerminator` |
| `fs-monkey` | npm:fs-monkey | - | Monkey-patches for filesystem and module resolution | `isSeparator`, `removeTrailingSeparator`, `normalizePath`, `unixify`, `correctPath` |
| `gix-odb` | crates.io:gix-odb | - | Git object database implementation: loose object store, alternates resolver, in-memory ov… | `Ordering`, `HashKind`, `DecodeObjectIdResult`, `success`, `failure` |
| `gix-revwalk` | crates.io:gix-revwalk | - | Utility types for traversing the git commit-graph: PriorityQueue, Graph, LazyCommit, Comm… | `QueueItem`, `PriorityQueue`, `RevwalkError`, `Commit`, `GenerationAndTimestamp` |
| `gix-tempfile` | crates.io:gix-tempfile | - | Git-style registered temporary files removed on drop or termination signals — pure CP por… | `new`, `newWithPermissions`, `writableAt`, `writableAtWithPermissions`, `markAt` |
| `has-unicode` | npm:has-unicode | - | Try to guess if your terminal supports unicode | `getEnv`, `hasUnicodeWithEnv`, `hasUnicode` |
| `html2canvas` | npm:html2canvas | - | Screenshots with JavaScript - HTML/CSS parser, layout engine, stacking context and softwa… | `contains`, `hasFlag`, `setFlag`, `clearFlag`, `LogLevel` |
| `ico` | crates.io:ico | - | A library for encoding and decoding ICO and CUR image files (BMP and PNG entries) | `ByteReader`, `init`, `remaining`, `readU8`, `readU16Le` |
| `idb` | npm:idb | - | IndexedDB wrapper with typed transactions, object stores, indexes, cursors, shortcut meth… | `IDBTransactionMode`, `IDBCursorDirection`, `IDBProxyKind`, `IDBKeyRange`, `keyRangeOnly` |
| `ignore-walk` | npm:ignore-walk | - | Walk a directory tree respecting hierarchical .gitignore/.npmignore/.ignore rules (port o… | `WalkOptions`, `IgnoreRule`, `parse`, `matchPattern`, `matchesPrefixOfNegated` |
| `image-size` | npm:image-size | - | Zero-decode image dimension detector for PNG, JPEG, GIF, WebP, BMP, TIFF, BigTIFF, SVG, I… | `ImageSizeOptions`, `validateByName`, `calculateByName`, `detector`, `isDisabled` |
| `imagesize` | crates.io:imagesize | - | Quickly probe the dimensions and format of images without loading the entire file into me… | `CompressionFamily`, `AtcCompression`, `DdsCompression`, `Compression`, `PkmCompression` |
| `intl-messageformat` | npm:intl-messageformat | - | ICU MessageFormat compiler and formatter with number, date, time, plural, selectordinal… | `ErrorCode`, `PartType`, `PluralType`, `ElementKind`, `ValueKind` |
| `isbn` | crates.io:isbn | `isbn-utils`, `isbn3` | Zero-allocation ISO 2108 ISBN-10, ISBN-13, ISSN, and EAN-13 validator and converter | `isbnToUpper`, `isbnIsDigit`, `stripHyphens`, `isbnNormalizeExact`, `computeIsbn13CheckDigit` |
| `jspdf` | npm:jspdf | - | Pure CP PDF document generation library (1:1 port of npm/jspdf@4.2.1) | `PdfVersion`, `Unit`, `Orientation`, `PageFormat`, `PageSizeSpec` |
| `kdbush` | npm:kdbush | `kd-tree-javascript` | Pure CP zero-allocation static 2D K-D Tree with balanced median-split build, hyperplane-p… | `KdPt`, `KdNode`, `NearestResult`, `KdBuildFrame`, `KdSearchFrame` |
| `lodash.isnil` | npm:lodash.isnil | - | Checks if a value is null or undefined (migrated from npm/lodash.isnil@4.0.0) | `NilKind`, `Nullable`, `isNil`, `isNilTagged`, `isNilKind` |
| `loop9` | crates.io:loop9 | - | Tiny helper function to visit every pixel in an image together with its 8 neighboring pix… | `Triple`, `new`, `asArray`, `advance`, `eql` |
| `lopdf` | crates.io:lopdf | - | PDF document manipulation (Object/Dictionary/Stream, Parser, Writer, Xref, Flate/ASCII85… | `ObjectId`, `init`, `eql`, `pack`, `unpack` |
| `mac` | crates.io:mac | - | Collection of ubiquitous control-flow, pattern-matching, conditional-formatting, inspecti… | `unwrapOr`, `unwrapOrElse`, `doWhile`, `matchesAny`, `matchesRange` |
| `macro-rules-attribute` | crates.io:macro_rules_attribute | `macro_rules_attribute` | Use declarative macro_rules! macros as #[apply(...)] attributes and #[derive(...)] helper… | `InvocationKind`, `MacroTarget`, `parse`, `formatMacroCall`, `expandApply` |
| `maxminddb` | crates.io:maxminddb | - | MaxMind GeoIP2 (.mmdb) binary search tree reader, data section decoder, CIDR iterator, an… | - |
| `memmap` | crates.io:memmap | - | Cross-platform memory-mapped file and anonymous I/O buffers (1:1 port of crates.io/memmap) | `pageSize`, `pageOffset`, `alignDownToPage`, `alignUpToPage`, `validateRange` |
| `mkdirp-classic` | npm:mkdirp-classic | - | Mirror of mkdirp 0.5.x — recursively mkdir, like mkdir -p | `mapErrno`, `resolvePath`, `syncInternal`, `sync`, `mkdirP` |
| `mnemonist` | npm:mnemonist | - | Curated collection of data structures for CP (migrated from npm/mnemonist@0.40.8) | `Ordering`, `compareNumbers`, `compareI64`, `compareI32`, `compareUsize` |
| `munge` | crates.io:munge | - | Safe field destructuring and restructuring for MaybeUninit, Cell, UnsafeCell, ManuallyDro… | `DestructuringMode`, `Borrow`, `mode`, `Move`, `Cell` |
| `normalize-line-endings` | crates.io:normalize-line-endings | - | Zero-heap line ending detector and normalizer (CRLF/CR <-> LF) | `LineEnding`, `lineEndingStr`, `detectLineEnding`, `countLineBreaks`, `countLines` |
| `normalize-package-data` | npm:normalize-package-data | - | Zero-allocation package metadata normalizer and validator for CP, reusing validate-npm-pa… | `PackageMetadata`, `NormalizedPackageResult`, `npdIsOwnerRepoShorthand`, `npdWriteHostedUrl`, `expandRepoShorthand` |
| `normalize-path` | npm:normalize-path | `unixify` | - | `npIsSlash`, `npIsAsciiAlpha`, `hasBackslash`, `isUncPath`, `normalizePath` |
| `normalize-range` | npm:normalize-range | - | Wrap, limit, test, validate, and format numbers against bounded numeric ranges | `wrapRange`, `limitRange`, `testRange`, `validateRange`, `formatRange` |
| `npm-normalize-package-bin` | npm:npm-normalize-package-bin | - | Turn any flavor of allowable package.json bin into a normalized object | `BinEntry`, `BinFieldKind`, `PackageManifest`, `empty`, `withString` |
| `num-format` | crates.io:num-format | - | Locale-aware integer formatting in pure CP with all 542 CLDR locales (Locale, CustomForma… | `Grouping`, `ErrorKind`, `NumFormatError`, `none`, `capacity` |
| `oci-distribution` | crates.io:oci-distribution, npm:docker-image-parse | `docker-reference`, `parse-docker-image` | Zero-allocation OCI / Docker image reference parser, validator, and normalizer | `ImageRef`, `drIsLower`, `drIsUpper`, `drIsDigit`, `drIsLowerHex` |
| `os-paths` | npm:os-paths | - | Cross-platform OS standard directory paths (home and temp) | `Platform`, `EnvEntry`, `OsPaths`, `default`, `withAdapter` |
| `os-tmpdir` | npm:os-tmpdir | - | Node.js os.tmpdir() cross-platform temporary directory resolver (POSIX & Windows) | `TmpdirEnv`, `fromProcess`, `getEnvNonEmpty`, `stripTrailingSlash`, `osTmpdirWithEnv` |
| `performance-now` | npm:performance-now | - | Implements performance.now (based on cap:perf monotonic nanosecond clock) | `ensureInitialized`, `now`, `nowNs`, `nowWithClock` |
| `pixelmatch` | npm:pixelmatch | - | The smallest, simplest and fastest pixel-level image comparison library | `Options`, `ensureTables`, `pixelmatch`, `maxWindowDiff`, `readU32` |
| `plotters-svg` | crates.io:plotters-svg, crates.io:plotters | `plotters-backend` | Zero-heap pure CP SVG vector graphics drawing backend (plotters-svg parity) | `SvgColor`, `rgb`, `black`, `white`, `red` |
| `png-js` | npm:png-js | - | A PNG and APNG decoder in CP with chunk parsing, Adam7 interlacing, palette/transparency… | `ColorSpace`, `TextEntry`, `RgbKey`, `Transparency`, `deinit` |
| `postgres` | npm:postgres | - | Fastest full-featured PostgreSQL client (wire v3, SCRAM-SHA-256, SQL template builder, ty… | `TraceEvent`, `TransactionScope`, `init`, `beginSql`, `nextSavepointSql` |
| `postgres-protocol` | crates.io:postgres-protocol | - | Low-level PostgreSQL wire protocol, SCRAM-SHA-256/MD5 auth, escaping, and binary type cod… | `IsNull`, `fromUsizeI16`, `fromUsizeU16`, `fromUsizeI32`, `writeLowerHex` |
| `postgres-types` | crates.io:postgres-types | - | Conversions between CP/Rust and PostgreSQL types — 1:1 port of crates.io/postgres-types | `IsNull`, `ByteBuf`, `new`, `withCapacity`, `deinit` |
| `pprof-format` | npm:pprof-format | - | Zero-dependency protobuf encoder/decoder for Google pprof Profile and OpenTelemetry Profi… | `EncodeContext`, `init`, `deinit`, `pushLen`, `nextLen` |
| `procfs-core` | crates.io:procfs-core | - | Core data structures and parsers for Linux /proc filesystem — pure CP port of crates.io/p… | `readProcFile` |
| `prosemirror-transform` | npm:prosemirror-transform | - | ProseMirror document transformations: Transform, Step, StepMap, Mapping, ReplaceStep, Mar… | `MapResult`, `deleted`, `deletedBefore`, `deletedAfter`, `deletedAcross` |
| `ravif` | crates.io:ravif | - | High-level AVIF image encoder with dirty-alpha cleaning, YCbCr/GBR color conversion, and… | `EncodingErrorDetail`, `ErrorKind`, `RavifError`, `ok`, `tooFewPixels` |
| `read-fonts` | crates.io:read-fonts | - | Zero-copy OpenType/TrueType/PostScript/AAT font table reader, FontRef, TableProvider, Int… | `Tag`, `defaultTag`, `new`, `read`, `newChecked` |
| `redis` | crates.io:redis | - | Zero-allocation Redis / Valkey / Sentinel connection URL parser (redis://, rediss://, uni… | `RedisConfig`, `ruStartsWithIgnoreCase`, `ruParseStrictU16`, `ruWrite`, `ruWriteU16` |
| `redis-errors` | npm:redis-errors | - | Redis error classes for RedisError, ParserError, ReplyError, AbortError, and InterruptErr… | `RedisErrorKind`, `RedisError`, `init`, `initWithStack`, `getName` |
| `rimraf` | npm:rimraf | - | Zero-allocation recursive deletion safety guard, root-path validator, and bottom-up delet… | `RimrafOptions`, `defaults`, `RimrafPlan`, `rmfIsAsciiAlpha`, `rmfIsSep` |
| `rocksdb` | crates.io:rocksdb | - | Rust wrapper for Facebook's RocksDB embeddable persistent key-value store (LSM engine, Co… | `ErrorKind`, `errorKindName`, `errorKindCode`, `errorKindFromPrefix`, `RocksError` |
| `sealed` | crates.io:sealed | - | Sealed trait pattern attribute expander (#[sealed], #[sealed(erase)], #[sealed(pub(crate)… | `SealVisibility`, `TraitArguments`, `default`, `parse`, `sealModuleName` |
| `slugify` | npm:slugify | - | Zero-allocation URL slug generator with UTF-8 Latin-1 / Latin Extended-A diacritic foldin… | `slToLower`, `slIsAsciiAlnum`, `slFoldLatin`, `slugifyWithSep`, `slugify` |
| `sql-formatter` | npm:sql-formatter | `sql-format`, `sqlformat` | Zero-allocation SQL pretty-printer, keyword uppercasing normalizer, and minifier (sql-for… | `Token`, `SqlFormatOptions`, `defaults`, `isSqlIdentStart`, `isWordCont` |
| `sqlformat` | crates.io:sqlformat | - | Formats whitespace in a SQL string to make it easier to read (Generic, PostgreSql, SQLSer… | `format`, `formatDefault` |
| `sqlstring` | npm:sqlstring, npm:pg-format | `pg-format` | Zero-allocation ANSI SQL / PostgreSQL / MySQL string literal, identifier, and LIKE patter… | `escapeQuoted`, `escapeStringAnsi`, `escapeIdentifierAnsi`, `escapeIdentifierMysql`, `escapeLike` |
| `stackblur-canvas` | npm:stackblur-canvas | - | Fast and almost Gaussian blur by Mario Klingemann | `BlurStack`, `ImageData`, `init`, `deinit`, `ImageSource` |
| `standback` | crates.io:standback | - | Rust 1.37 - 1.60 standard library backports: memchr, pattern search, select_nth_unstable… | `memchr`, `memrchr`, `memchr2`, `memrchr2`, `memchr3` |
| `stringify-object` | npm:stringify-object | - | Stringify an object/array like JSON.stringify just without all the double-quotes. (npm st… | `StringifyOptions`, `isIdentifier`, `isRegexpTag`, `quoteJsString`, `replaceAllAlloc` |
| `stubborn-fs` | npm:stubborn-fs | - | Resilient filesystem wrappers with retriable error classification and change-error tolera… | `RetryPolicy`, `isChangeErrorOk`, `isRetriableError`, `onChangeError`, `attempt` |
| `svg-pathdata` | npm:svg-pathdata | - | Manipulate SVG path data (parse, encode, transform, bounds, shapes) | `commandArgCount`, `Point`, `Bounds`, `SVGCommand`, `closePath` |
| `svgo` | npm:svgo | - | SVG Optimizer in pure CP (XAST parser/stringifier, SVG path & transform optimizers, CSS s… | `OptimizeConfig`, `OptimizeResult`, `deinit`, `isBuiltinPlugin`, `getBuiltinPlugin` |
| `svgtypes` | crates.io:svgtypes | - | SVG types parser (color, length, angle, path, transform, viewBox, filter, paint, font) —… | `ParseErrorKind`, `ParseError`, `unexpectedEndOfStream`, `unexpectedData`, `invalidValue` |
| `systeminformation` | npm:systeminformation | - | System and OS information library (1:1 port of npm/systeminformation) | `Platform`, `currentPlatform`, `isLinux`, `isDarwin`, `isWindows` |
| `temp-dir` | npm:temp-dir | - | Get the real path of the system temp directory | `realpath`, `free`, `getEnvSlice`, `trimTrailingSlashes`, `osTmpdir` |
| `tempdir` | crates.io:tempdir | - | A library for managing a temporary directory and deleting all contents when it is dropped… | `getIo`, `nextSeed`, `fillRandSuffix`, `formatLeafName`, `removeDirAll` |
| `tempy` | npm:tempy | - | Get a random temporary file or directory path | `TempDirOptions`, `TempFileOptions`, `assertSafePathComponent`, `uniqueString`, `rootTemporaryDirectory` |
| `tikv-jemalloc-ctl` | crates.io:tikv-jemalloc-ctl | - | Safe wrapper over jemalloc's control and introspection APIs: mallctl, MIBs, epoch, stats… | `errorFromErrno`, `errorToErrno`, `describeError`, `isRetryable`, `MallctlErrorDetail` |
| `tiny-skia` | crates.io:tiny-skia | - | A tiny Skia subset ported to Rust | `BlendMode`, `premultiplyU8`, `ColorU8`, `fromRgba`, `red` |
| `tiny-skia-path` | crates.io:tiny-skia-path | - | A tiny-skia Bezier path implementation (Path, PathBuilder, Transform, Rect, Size, PathGeo… | `FiniteF32`, `NonZeroPositiveF32`, `NormalizedF32`, `FLOAT_PI`, `F32_EPSILON` |
| `tmpl` | npm:tmpl | - | JavaScript micro-templating function ({key} interpolation) (npm tmpl 1:1 port in pure CP) | `Entry`, `CompiledTmpl`, `render`, `compile`, `tmpl` |
| `tray-icon` | crates.io:tray-icon | - | Cross-platform desktop system tray icon library for Windows (Shell_NotifyIconW), macOS (N… | `describeTrayError`, `Counter`, `init`, `next`, `current` |
| `unicode-bidi` | crates.io:unicode-bidi, npm:bidi-js | `uax9` | Zero-allocation Unicode Bidirectional Algorithm (UAX #9) classifier, base direction resol… | `BidiRun`, `Utf8Step`, `decodeUtf8At`, `bidiClass`, `baseDirection` |
| `unicode-bidi-mirroring` | crates.io:unicode-bidi-mirroring | - | Unicode Bidi Mirroring property detection (Unicode 16.0.0) | `UnicodeVersion`, `MirrorPair`, `binarySearchFirst`, `binarySearchSecond`, `binarySearchOther` |
| `unicode-bom` | crates.io:unicode-bom | - | Unicode byte-order mark detection for files and byte arrays | `compareTailWithLen`, `compareTailFrom`, `compareTail`, `Bom`, `detectBom` |
| `unicode-ccc` | crates.io:unicode-ccc | - | Unicode Canonical Combining Class detection (Unicode 16.0.0) — 1:1 port of crates.io/unic… | `UnicodeVersion`, `CanonicalCombiningClass`, `to_u8`, `get_canonical_combining_class`, `getCanonicalCombiningClass` |
| `unicode-general-category` | crates.io:unicode-general-category | - | Fast lookup of the Unicode General Category property for Unicode scalar values (Unicode 1… | `binarySearchPart1`, `binarySearchPart2`, `getGeneralCategory`, `get_general_category`, `getGeneralCategoryAbbreviation` |
| `unicode-id` | crates.io:unicode-id | - | Determine whether characters have the ID_Start or ID_Continue properties according to Uni… | `isIdStart`, `isIdContinue`, `isAsciiIdStart`, `isAsciiIdContinue`, `isValidIdentifier` |
| `unicode-ident` | crates.io:unicode-ident | - | - | `Utf8Codepoint`, `uidInRange`, `decodeUtf8At`, `uidIsXidStartNonAscii`, `uidIsXidContinueExtra` |
| `unicode-linebreak` | crates.io:unicode-linebreak | - | Zero-allocation pure CP UAX #14 Unicode line break opportunity detector (unicode-linebrea… | `BreakKind`, `LineBreak`, `UlbrDecoded`, `ulbrDecodeUtf8`, `ulbrClassify` |
| `unicode-normalization-alignments` | crates.io:unicode-normalization-alignments | - | Unicode character composition and decomposition (NFC, NFD, NFKC, NFKD, Stream-Safe) with… | `appendUtf8`, `nfd`, `nfkd`, `nfc`, `nfkc` |
| `unicode-script` | crates.io:unicode-script | - | Zero-heap UAX #24 Unicode Script property classifier and dominant script detector in pure… | `Script`, `uscScriptIndex`, `uscIndexToScript`, `scriptOf`, `scriptName` |
| `unicode-vo` | crates.io:unicode-vo | - | Unicode UAX #50 Vertical_Orientation property lookup table and char_orientation | `Orientation`, `char_orientation`, `charOrientation` |
| `walk-up-path` | npm:walk-up-path | - | Walk up a path to the root directory (npm walk-up-path 1:1 port in pure CP) | `isPathSeparator`, `isAsciiAlpha`, `hasWindowsDrive`, `isAbsolutePath`, `dirnamePath` |
| `webpack-sources` | npm:webpack-sources | - | Zero-heap source concatenation and range replacement engine | `SourceEdit`, `wsrcWriteStr`, `wsrcEmptyEdit`, `ReplaceSource`, `init` |
| `webpki-roots` | crates.io:webpki-roots | - | Zero-allocation Mozilla NSS / WebPKI root CA trust anchor catalog and dynamic trust store… | `wrStrEq`, `wrBytesEqStr`, `wrIsDigit`, `wrParseCertNotAfterYear`, `TrustAnchorInfo` |

## 11. Testing, Validation & Diagnostics

> 测试 / 断言 / Schema 校验 / 诊断与错误处理（共 96 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/oxlint` | crates.io:oxc | `oxc`, `oxlint` | Oxlint (Oxc Rust parser + semantic + AST linter) native C-ABI bindings & cap:task plugin | `LintResult`, `deinit`, `version`, `lint`, `oxlintVinyl` |
| `@cap/vcs-snapshot` | cp-native | - | Pure-CP Strict-RAII VCS worktree lifecycle manager, FICLONE CoW reflink worktree cloner… | `std`, `PATCH_CONTEXT_LINES`, `MAX_PATCH_BYTES`, `MAX_TOTAL_PATCH_BYTES`, `SNAPSHOT_MAGIC` |
| `@faker-js/faker` | npm:@faker-js/faker | `chance`, `fake`, `fake-rs`, `faker` | Zero-allocation deterministic fake data generator (xoshiro256** PRNG, person/network/text… | `splitmixStep`, `rotl7`, `rotl45`, `appendByte`, `appendBytes` |
| `aggregate-error` | npm:aggregate-error | - | Create an error from multiple errors with cleaned, indented stack traces in pure CP | `ErrorItem`, `cleanInternalStack`, `AggregateError`, `init`, `errors` |
| `ajv-draft-04` | npm:ajv-draft-04 | - | Ajv JSON Schema Draft-04 validator with id schemaId and boolean exclusiveMinimum/exclusiv… | `AjvOptions`, `ValidationError`, `LimitCheckResult`, `checkMaximum`, `checkMinimum` |
| `aproba` | npm:aproba | - | A ridiculously light-weight argument validator | `ArgKind`, `ErrorCode`, `ValidationError`, `msgSlice`, `typeLabel` |
| `class-validator` | npm:class-validator | - | Decorator-based property validation for classes and objects in pure CP (migrated from npm… | `ValueKind`, `DateValue`, `invalid`, `fromMs`, `fromYmd` |
| `cmdk` | npm:cmdk | - | Fast, composable, unstyled command menu state machine with fuzzy command-score ranking, g… | `isGapChar`, `isSpaceChar`, `countGaps`, `countSpaces`, `formatInputAlloc` |
| `console-error-panic-hook` | crates.io:console_error_panic_hook | `console_error_panic_hook` | Panic hook that formats panic location, message, and stack trace to console/stderr with a… | `PanicInfo`, `init`, `withLocation`, `setSink`, `setStackTraceLimit` |
| `convert-source-map` | npm:convert-source-map | - | Zero-allocation inline sourceMappingURL comment extractor, Base64 decoder/encoder, and co… | `SourceMapCommentKind`, `SourceMapComment`, `csmStartsWith`, `csmPush`, `csmB64Val` |
| `cranelift-control` | crates.io:cranelift-control | - | White-box fuzz testing framework (chaos mode ControlPlane) for Cranelift | `FEATURE_CHAOS`, `ControlPlane` |
| `credit-card-type` | npm:credit-card-type | `card-validator`, `luhn-card` | Zero-allocation payment card BIN network detector, Luhn validator, formatter, and PCI-DSS… | `CardNetwork`, `CardInfo`, `ExtractResult`, `extractDigits`, `prefixNum` |
| `deprecation` | npm:deprecation | - | Error class for deprecations | `Deprecation`, `init`, `isDeprecation` |
| `dissimilar` | crates.io:dissimilar | - | Diff library with semantic cleanup, based on Google's diff-match-patch (1:1 port of crate… | `ChunkKind`, `Chunk`, `equal`, `delete`, `insert` |
| `domexception` | npm:domexception | - | An implementation of the WHATWG DOMException class with legacy error codes and WebIDL wra… | `LegacyErrorEntry`, `ModernErrorEntry`, `DOMExceptionName`, `codeForName`, `nameForCode` |
| `email_address` | crates.io:email_address | `email-address` | Zero-heap RFC 5321/5322 email address parser and validator | `EmailAddress`, `emIsAtext`, `emIsLabelChar`, `emTrim`, `emValidLocal` |
| `emojis-list` | npm:emojis-list | - | Complete list of 3075 standard Unicode emoji sequences with lookup utilities | `len`, `get`, `indexOf`, `isEmoji`, `countMatchingPrefix` |
| `error-chain` | crates.io:error-chain | - | Consistent, ergonomic chained error handling with backtraces, cause iteration, DisplayCha… | `BacktraceFrame`, `unresolved`, `fromResolved`, `clone`, `resolve` |
| `error-code` | crates.io:error-code | - | Generic errno/winapi error wrapper with extensible error categories in pure CP (ported 1… | `FmtCursor`, `new`, `len`, `remaining`, `writeStr` |
| `error-ex` | npm:error-ex, npm:serialize-error | `make-error`, `makeerror` | Zero-heap structured error and context formatter with template interpolation | `ErrorField`, `StructuredError`, `erexWriteByte`, `erexWriteStr`, `erexWriteI32` |
| `es6-error` | npm:es6-error | - | Easily extendable ES6 Error base class preserving name, message, and stack | `ExtendableError`, `init`, `initNamed`, `initWithStack`, `withCause` |
| `expect-test` | crates.io:expect-test | - | Minimalistic snapshot testing library (Expect, ExpectFile, assertEq, assertDebugEq, trimI… | `updateExpect`, `Position`, `new`, `formatAlloc`, `CheckResult` |
| `extract-stack` | npm:extract-stack | - | Zero-allocation Error.stack frame extractor (npm extract-stack v2 parity) | `exsIsHspace`, `exsIsFrameLine`, `exsFindFirstFrameOffset`, `exsTrimLine`, `extractStack` |
| `fake-simd` | crates.io:fake-simd | - | A crate that provides fake SIMD types (u32x4, u64x2) for RustCrypto (pure CP 1:1 port of… | `U32x4`, `init`, `add`, `sub`, `bitand` |
| `googleapis-common` | npm:googleapis-common | - | Shared core library for Google APIs Node.js clients: URI transcoding, Discovery, Endpoint… | `isBrowser`, `HeaderEntry`, `ParamEntry`, `UserAgentDirective`, `SchemaParameter` |
| `hamming` | crates.io:hamming | `hamming-weight`, `simhash` | Zero-allocation Hamming distance, byte popcount weight, 64-bit Charikar SimHash, and Hamm… | `Hamming74Decoded`, `popcountU32`, `popcountU8`, `popcountU64`, `hammingU64` |
| `if-chain` | crates.io:if_chain | `if_chain` | Structured conditional and optional-binding chain combinators mirroring Rust's if_chain!… | `ChainOutcome`, `Chain`, `some`, `none`, `fromOptional` |
| `instability` | crates.io:instability | - | API stability attribute expansion and documentation generator (#[unstable], #[stable]) fo… | `Visibility`, `ItemKind`, `ChildField`, `init`, `ItemDecl` |
| `is-absolute` | npm:is-absolute | - | POSIX and Windows absolute, relative, and UNC path checker in pure CP (port of jonschlink… | `posix`, `isUnc`, `isRelative`, `isRelativePosix`, `win32` |
| `is-binary-path` | npm:is-binary-path | `binary-path` | Zero-allocation check if a file path has a known binary file extension (covers binary-ext… | `BinaryCategory`, `extractExtension`, `classifyBinaryExtension`, `classifyBinaryPath`, `isBinaryExtension` |
| `is-bun-module` | npm:is-bun-module | - | Check whether a module name is a built-in Bun module or Bun-implemented Node.js module fo… | `ModuleSpec`, `toSemVerStringified`, `satisfiesVersionRange`, `checkModule`, `getModules` |
| `is-ci` | crates.io:is_ci | `is_ci` | Super lightweight CI environment checker. Just tells you if you're in CI or not without m… | `EnvEntry`, `is_ci`, `isCi`, `cached`, `resetCache` |
| `is-docker` | crates.io:is-docker | - | Check if the process is running inside a Docker container | `hasDockerEnvFile`, `hasDockerInCgroup`, `isDockerFrom`, `isDocker` |
| `is-fullwidth-code-point` | npm:get-east-asian-width, npm:is-fullwidth-code-point | - | Zero-allocation UAX #11 Unicode fullwidth code point checker (clean-room MIT implementati… | `isFullwidthCodePoint`, `isZeroWidthCodePoint`, `codePointWidth`, `countFullwidthChars`, `hasFullwidthChar` |
| `is-generator-fn` | npm:is-generator-fn | - | Check if something is a generator function | `FnValue`, `isGeneratorSource`, `isGeneratorFunction` |
| `is-module` | npm:is-module | - | Check if a JavaScript source string contains ES6 module import/export syntax | `isWs`, `isBoundaryChar`, `isIdentStart`, `isIdentContinue`, `skipSpaces` |
| `is-nan` | npm:is-nan | - | ES6-compliant shim for Number.isNaN - the global isNaN returns false positives | `isNaN`, `isNaNF32`, `isNaNValue`, `isNaNJson`, `implementation` |
| `is-network-error` | npm:is-network-error | - | Check if a value is a fetch network error across Chrome, Firefox, Safari, Node/Undici, Bu… | `ErrorInfo`, `typeError`, `isNetworkError` |
| `is-node-process` | npm:is-node-process | - | Reliably determines if the code is running in Node.js (npm is-node-process 1:1 port in pu… | `RuntimeEnv`, `isNodeProcessWith`, `isNodeProcess` |
| `is-number` | npm:is-number | `is-numeric` | Zero-heap strict numeric string validator (integers, decimals, scientific, hex) matching… | `isNumber`, `isIntegerStr`, `isFiniteF64` |
| `is-path-inside` | npm:is-path-inside | - | Zero-allocation path traversal guard checking whether child_path is strictly inside paren… | `ipiIsSep`, `ipiNormalize`, `isPathInside`, `isPathInsideOrEqual` |
| `is-plain-obj` | npm:is-plain-obj | - | Zero-heap plain object metadata checker, JSON object literal validator, and prototype-pol… | `ValueMeta`, `plain`, `nullProto`, `ipoIsSpace`, `ipoSliceEq` |
| `is-potential-custom-element-name` | npm:is-potential-custom-element-name | - | Zero-allocation WHATWG HTML Custom Elements PotentialCustomElementName validator (clean-r… | `RESERVED_CUSTOM_ELEMENT_NAMES_COUNT`, `PcenError`, `PcenValidationResult`, `isValidCustomElementStart`, `isPcenChar` |
| `is-reference` | npm:is-reference | - | Determine whether an AST node is a reference. (npm is-reference 1:1 port in pure CP) | `NodeType`, `Node`, `isReference` |
| `is-relative` | npm:is-relative | - | Returns true if the path appears to be relative (port of jonschlinkert/is-relative) | `isRelative`, `isRelativePosix` |
| `is-typedarray` | npm:is-typedarray | - | Detect whether or not an object is a Typed Array (npm is-typedarray@1.0.0 1:1 port in pur… | `TypedArrayKind`, `JsValue`, `ofKind`, `fromTag`, `other` |
| `is-unc-path` | npm:is-unc-path | - | Returns true if a filepath is a windows UNC file path | `isUncPath`, `isUncPathOpt` |
| `is-what` | npm:is-what | - | JS type check functions for runtime and JSON values (isString, isNumber, isPlainObject, i… | `JsTag`, `JsProp`, `JsValue`, `undef`, `nullVal` |
| `jaro-winkler` | npm:jaro-winkler, crates.io:jaro-winkler | - | Zero-allocation Jaro and Jaro-Winkler string similarity metrics and best-match finder in… | `jaro`, `jaroWinklerWithScale`, `jaroWinkler`, `bestMatchIndex` |
| `jest-docblock` | npm:jest-docblock | - | Zero-heap top-of-file docblock pragma extractor, parser, and formatter | `DocPragma`, `ParsedDocblock`, `jdblIsWs`, `jdblIsLineWs`, `jdblStrEq` |
| `jsbn` | npm:jsbn | - | Arbitrary-precision BigInteger arithmetic library (RSA, modular exponentiation, primality) | `DivRemResult`, `deinit`, `BigInteger`, `init`, `clone` |
| `kind-of` | npm:kind-of | `is-plain-object`, `is-primitive`, `isobject` | Fast zero-heap value & JSON/literal type classifier (clean-room CP implementation of npm… | `koIsSpace`, `koIsDigit`, `koEq`, `koStartsWith`, `koIsNumber` |
| `kmp` | crates.io:kmp | `knuth-morris-pratt` | Zero-allocation O(N+M) Knuth-Morris-Pratt (KMP) substring search and LPS failure function… | `computeLps`, `findFirst`, `findAll`, `countMatches`, `contains` |
| `libphonenumber-js` | npm:libphonenumber-js | `awesome-phonenumber`, `google-libphonenumber`, `phonenumber` | Zero-allocation international phone number parser, validator, and formatter (E.164, Inter… | `CountryMeta`, `findCountryIndexByIso2`, `findCountryIndexByCode`, `countryCodeDigitLen`, `pushByte` |
| `libtest-mimic` | crates.io:libtest-mimic | - | Write your own tests and benchmarks that look and behave like built-in libtest (1:1 port… | `Completion`, `TestRunResult`, `IgnorableRunResult`, `BenchRunResult`, `TrialRunner` |
| `line-column` | npm:line-column, crates.io:line-index | `lines-and-columns` | Zero-allocation byte offset <-> 1-based (line, col) locator, zero-copy line extractor, an… | `LineCol`, `offsetToLineCol`, `lineColToOffset`, `getLine`, `countLines` |
| `luhn` | crates.io:luhn | `damm`, `verhoeff` | Zero-heap ISO/IEC 7812 Luhn Mod-10, Damm, and Verhoeff check digit algorithms in pure CP | `luhnValidate`, `luhnCheckDigit`, `dammCheckDigit`, `dammValidate`, `verhoeffCheckDigit` |
| `maybe-owned` | crates.io:maybe-owned | - | provides a `MaybeOwned` (and `MaybeOwnedMut`) type similar to std's `Cow` but it implemen… | `OwnershipKind`, `Ordering`, `CowValue`, `owned`, `borrowed` |
| `metro-source-map` | npm:metro-source-map | - | Metro bundler SourceMap v3 generator, BundleBuilder, LineIndexedMappings, Mappings/Sectio… | `LookupBias`, `lookupBiasToString`, `GeneratedPosition`, `OriginalPosition`, `isEmpty` |
| `miette` | crates.io:miette | - | Fancy diagnostic reporting library and protocol in pure CP — 1:1 port of crates.io/miette | `renderGraphical`, `renderGraphicalAscii`, `renderNarratable`, `renderJson`, `renderDebug` |
| `mockito` | crates.io:mockito | - | HTTP mocking library for generating and delivering HTTP mocks with matchers, assertions… | `Error`, `new`, `newWithContext`, `newWithOwnedContext`, `deinit` |
| `monotone-chain-convex-hull` | npm:monotone-chain-convex-hull | `convex-hull`, `hull.js` | - | `Pt2`, `absF64`, `sqrtF64`, `ptLess`, `ptEqual` |
| `natural-compare` | npm:natural-compare | `alphanumeric-sort`, `natord`, `natsort` | Zero-allocation natural / alphanumeric string comparison and in-place sorting (natural-co… | `compareRawBytes`, `naturalCompareImpl`, `naturalCompare`, `naturalCompareIgnoreCase`, `naturalLess` |
| `nodemailer` | npm:nodemailer | - | Full-featured email library migrated from nodemailer@10.6.4: RFC 5322 address parser, MIM… | `detectExtension`, `detectMimeType`, `mimeTypeTableCount`, `lookupWellKnown`, `wellKnownCount` |
| `path-is-inside` | npm:path-is-inside | - | Tests whether one path is inside another path | `pathIsInside`, `pathIsInsideWithPlatform`, `stripTrailingSep` |
| `phonenumber` | crates.io:phonenumber | - | Zero-heap RFC 3966 tel: URI parser, E.164 international phone number normalizer/validator… | `TelUri`, `isVisualSep`, `isWs`, `isValidE164`, `normalizeE164` |
| `powerfmt` | crates.io:powerfmt, npm:format-number | `commas`, `smart-fmt` | - | `IntFmtSpec`, `defaultSpec`, `digitByte`, `writeByte`, `writeRepeat` |
| `prebuild-install` | npm:prebuild-install | - | Prebuilt native binary URL resolver, cache manager, proxy config, and installer planner… | `isUnsupportedElectron`, `isNodeAddonPath`, `planInstall` |
| `prosemirror-commands` | npm:prosemirror-commands | - | ProseMirror basic editing commands (delete, join, split, lift, wrap, setBlockType, toggle… | `backspaceCommand`, `delCommand`, `enterCommand`, `KeymapBinding`, `lookupKeymapCommand` |
| `proto-list` | npm:proto-list | - | A list of objects bound by prototype-chain lookup semantics | `emptyLayer`, `collectKeys`, `ProtoList`, `init`, `deinit` |
| `regalloc2` | crates.io:regalloc2 | - | Backtracking (Ion) and single-pass (Fastalloc) SSA register allocator with parallel move… | `Inst`, `new`, `fromRaw`, `invalid`, `index` |
| `serde-fmt` | crates.io:serde_fmt | `serde_fmt` | Lightweight Debug/Display formatter for structured and serializable values — 1:1 port of… | `FmtError`, `Error`, `init`, `custom`, `message` |
| `serde-test` | crates.io:serde_test | `serde_test` | Token-based serialization and deserialization testing framework (Token, Serializer, Deser… | - |
| `serialize-javascript` | npm:serialize-javascript | - | Zero-heap XSS-safe JSON/JavaScript literal serializer escaping HTML script breakouts and… | `sjsWriteStr`, `sjsHex`, `escapeUnsafeJson`, `serializeString`, `hasUnsafeScriptChars` |
| `serialize-to-javascript` | crates.io:serialize-to-javascript | - | XSS-safe JavaScript literal serializer and template renderer (Serialized, Options, RawVal… | `RawValue`, `fromRaw`, `fromValidated`, `get`, `Options` |
| `shortid` | npm:shortid | - | URL-friendly non-sequential short unique ID generator and validator (clean-room CP implem… | `sidU64`, `sidCharIndex`, `ShortIdGenerator`, `new`, `workerId` |
| `similar` | crates.io:similar | - | Zero-allocation line-level LCS diff, unified diff formatter, and similarity ratio engine… | `DiffOp`, `DiffStats`, `SmdLine`, `smdSplitLines`, `smdLineEq` |
| `soundex-code` | npm:soundex-code, crates.io:rphonetic | `rphonetic`, `soundex` | Zero-heap American Soundex phonetic algorithm encoder and phonetic match engine | `DEFAULT_SOUNDEX_LEN`, `soundexCharCode`, `soundex`, `soundexCode`, `soundexPadded` |
| `sourcemap` | crates.io:sourcemap | - | Sentry SourceMap v3 library: VLQ codec, token lookup, SourceMapBuilder, SourceMapIndex, H… | `errorMessage`, `DebugId`, `parse`, `slice`, `eql` |
| `string-similarity` | npm:string-similarity | `dice-coefficient` | Zero-allocation Sorensen-Dice bigram string similarity coefficient and best-match finder | `dcToLower`, `dcIsSpace`, `dcNormalize`, `dcEval`, `diceCoefficient` |
| `strsim` | crates.io:strsim | `jaro-winkler`, `string-similarity` | Zero-heap string similarity & edit-distance metrics: Hamming, Levenshtein, OSA Damerau-Le… | `strsimHasStd`, `ssmMin2`, `ssmMax2`, `ssmMin3`, `ssmMin4` |
| `supertest` | npm:supertest | - | SuperAgent-driven HTTP assertion and testing library for CP with fluent expect() chains… | - |
| `sval-fmt` | crates.io:sval_fmt | `sval_fmt` | Debug-style formatting and TokenWrite streaming for sval values (1:1 port of crates.io/sv… | `OwnedFmtResult`, `deinit`, `asStr`, `FmtBufResult`, `success` |
| `tapable` | npm:tapable | - | Zero-allocation plugin hook engine (SyncHook, SyncBailHook, SyncWaterfallHook, SyncLoopHo… | `TapEntry`, `tapEmptyEntry`, `tapStrEq`, `tapInsertSorted`, `tapInsertBefore` |
| `test-case` | crates.io:test-case | - | Parametrized test case and Cartesian test matrix runner & generator (migrated from crates… | `TestCase`, `CaseRunReport`, `allPassed`, `runCases`, `runMatrix2` |
| `test-case-core` | crates.io:test-case-core | - | Core parser, complex expectation DSL, test-matrix Cartesian product, and Rust test render… | `renderSingleTestCase`, `renderTestMatrix` |
| `test-exclude` | npm:test-exclude | - | Zero-heap test and coverage file path glob filter engine | `ExcludeConfig`, `texcHasPrefix`, `texcHasSuffix`, `texcContainsSegment`, `texcMatchAt` |
| `testcontainers` | crates.io:testcontainers | - | Docker container lifecycle, wait strategies, mounts, networks, tar copy, buildables, comp… | `ContainerMissingInfo`, `init`, `deinit`, `formatDisplay`, `ClientErrorKind` |
| `testcontainers-modules` | crates.io:testcontainers-modules | - | Community container modules for testcontainers (Postgres, MySQL, MariaDB, Redis, Valkey… | `Postgres`, `init`, `withTag`, `withDbName`, `withUser` |
| `tinybench` | npm:tinybench, crates.io:criterion | - | Zero-heap micro-benchmark statistics engine (mean, ops/sec, min/max, p50/p75/p95/p99, std… | `BenchStats`, `computeStats`, `speedupRatio` |
| `validator` | npm:validator | - | Zero-allocation schema & format validation engine (Zod / validator.js / Rust validator pa… | `ValidationError`, `parseUintDec`, `isAlphanumeric`, `isNumeric`, `isHex` |
| `verror` | npm:verror | - | Joyent structured and chained errors (VError, WError, SError, MultiError) with sprintf fo… | `s`, `d`, `u`, `f`, `b` |
| `vfile-message` | npm:vfile-message, npm:unist-util-stringify-position | `unist-util-position`, `vfile` | Zero-allocation structured lint/AST diagnostic message with unist Point/Position formatti… | `Point`, `Position`, `Severity`, `VFileMessage`, `isFatal` |
| `yup` | npm:yup | - | Dead simple Object schema validation in pure CP (migrated from npm/yup@1.7.1) | `YupType`, `YupDate`, `invalid`, `fromMs`, `isValid` |
| `zod` | npm:zod | `ajv`, `joi`, `valibot`, `validator` | Zero-heap type-safe schema validation framework for CP (clean-room MIT implementation of… | `zdIsEmailLocalChar`, `zdIsDomainLabelChar`, `zdParseNumber`, `zdDecodeJsonString`, `zdCountJsonArrayItems` |
| `zod-validation-error` | npm:zod-validation-error | - | Zero-heap human-readable validation error aggregator and formatter (npm zod-validation-er… | `ValidationIssue`, `FormatErrorOptions`, `MessageBuilderOptions`, `ValidationError`, `message` |

## 12. Text, Math & General Utilities

> 文本处理 / 数学计算 / 通用工具（共 136 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/blst` | crates.io:blst | `blst` | blst native Rust BLS12-381 signature & pairing library C-ABI bindings | `KeyPair`, `version`, `keyGen`, `sign`, `verify` |
| `@cap/datafusion` | crates.io:datafusion | `datafusion` | Apache DataFusion native Rust Arrow SQL query planner and execution engine C-ABI bindings | `version`, `SessionContext`, `init`, `deinit`, `explain` |
| `@cap/icu-locale-data` | crates.io:icu_locale_data | `icu-locale-data`, `icu_locale_data` | ICU4X icu_locale_data native Rust C-ABI bindings (compiled CLDR likely-subtags, aliases &… | `version`, `hasBakedProvider` |
| `@cap/icu-segmenter-data` | crates.io:icu_segmenter_data | `icu-segmenter-data`, `icu_segmenter_data` | ICU4X icu_segmenter_data native Rust C-ABI bindings (compiled UAX #29/#14 & LSTM/dictiona… | `version`, `hasBakedProvider` |
| `@cap/mdx` | crates.io:mdxjs | `@mdx-js/mdx`, `mdx`, `mdxjs` | mdxjs-rs native Rust C-ABI bindings (MDX to JSX/JS compiler) & cap:task plugin | `MdxOutput`, `deinit`, `version`, `compile`, `mdxVinyl` |
| `@cap/repomap` | cp-native | - | Pure-CP multi-language symbol & outline RepoMap indexer with query ranking and token-budg… | `std`, `SourceLang`, `toLowerAscii`, `eqlIgnoreCase`, `i` |
| `@cap/rolldown` | crates.io:rolldown | `rolldown`, `rollup` | Rolldown native Rust ES/CJS bundler C-ABI bindings for CP (zero Node.js required) | `AliasEntry`, `resolveAliasPath`, `AssetQueryKind`, `ParsedAssetQuery`, `parseAssetQuery` |
| `@cap/rspack` | crates.io:rspack | `@rspack/core`, `rspack` | Rspack native Rust bundler C-ABI bindings & cap:task integration for CP (zero Node.js req… | `version`, `build`, `bundleEntry` |
| `@cap/swc` | crates.io:swc | `@swc/core`, `swc` | SWC (Speedy Web Compiler) native Rust C-ABI bindings & cap:task plugins | `SwcOutput`, `deinit`, `version`, `transform`, `minify` |
| `@cap/syntect` | crates.io:syntect | `syntect` | syntect native Rust TextMate syntax highlighting engine C-ABI bindings | `version`, `highlightHtml`, `listThemes` |
| `@cap/whisper` | c++:whisper.cpp | `whisper`, `whisper.cpp` | whisper.cpp (v1.9.6) local speech-to-text (ASR) engine for CP via prebuilt dynamic library | `cp_whisper_version`, `cp_whisper_print_system_info`, `cp_whisper_lang_max_id`, `cp_whisper_lang_id`, `cp_whisper_lang_str` |
| `abab` | npm:abab | - | WHATWG spec-compliant implementations of window.atob and window.btoa | `atobLookup`, `btoaLookup`, `isAsciiWhitespace`, `isBase64Char`, `atob` |
| `ark-bn254` | crates.io:ark-bn254 | - | the BN254 (alt_bn128) pairing-friendly elliptic curve (Fq, Fr, Fq2, Fq6, Fq12, G1, G2, GL… | `bn254FqModulus`, `bn254FrModulus`, `initFqConfig`, `initFrConfig`, `initFq2Config` |
| `base-x` | crates.io:base-x | - | Encode/decode any base | `DecodeError`, `message`, `display`, `isAscii`, `validateUniqueBytes` |
| `bech32` | crates.io:bech32 | `bech32m` | Zero-allocation BIP-173 Bech32 and BIP-350 Bech32m encoder, decoder, 8-to-5 bit converter… | `Bech32Variant`, `Bech32Decoded`, `invalid`, `charsetIndex`, `polymodStep` |
| `beef` | crates.io:beef | - | - | `Cow`, `LeanCow`, `wideCowSize`, `leanCowSize`, `supportsLean` |
| `bezier-easing` | npm:bezier-easing, crates.io:kurbo | `bezier`, `bezier-js`, `cubic-bezier` | Zero-allocation quadratic/cubic Bezier curves, de Casteljau splitting, arc length, and CS… | `sqrtF64`, `absF64`, `lerpPt2`, `distPt2`, `Pt2` |
| `bindings` | npm:bindings | - | Helper module for loading a native module's .node addon file across standard node-gyp, no… | `BindingsOptions`, `fromName`, `BindingsResult`, `deinit`, `formatError` |
| `bit_field` | crates.io:bit_field | `bit-field` | Zero-allocation bit and bit-range manipulation utilities for u64, u32, and byte slices in… | `bitLengthU8`, `bitLengthU16`, `bitLengthU32`, `bitLengthU64`, `bitLengthUsize` |
| `boolean` | npm:boolean | - | boolean converts lots of things to boolean | `booleanStr`, `isBooleanableStr`, `boolean`, `isBooleanable` |
| `bstr` | crates.io:bstr | `byte-string` | Zero-allocation byte string utilities (Rust bstr v1 parity) powered by memchr SWAR search… | `SliceRange`, `len`, `isEmpty`, `bsIsContByte`, `bsUtf8ValidLen` |
| `buffer-indexof-polyfill` | npm:buffer-indexof-polyfill | - | Buffer.indexOf and Buffer.lastIndexOf byte/subslice search polyfill in pure CP | `normalizeForwardOffset`, `normalizeBackwardOffset`, `initBufferByte`, `initBuffer`, `indexOf` |
| `by-address` | crates.io:by_address | `by_address` | Wrapper types for comparing, ordering, and hashing pointers by address rather than value | `Order`, `isFatPointerType`, `rawAddr`, `rawFatLen`, `cmpUsize` |
| `cadence` | crates.io:cadence | - | Extensible StatsD / DogStatsD metrics client, wire protocol builder, and pluggable sink e… | `ErrorKind`, `MetricError`, `init`, `withCode`, `invalidInput` |
| `ccount` | npm:ccount | `longest-streak` | Zero-allocation character/substring occurrence counter and longest consecutive streak fin… | `ccountByte`, `ccount`, `longestStreakByte`, `longestStreak` |
| `classcat` | npm:classcat | - | Build a class attribute string quickly | `ClassEntry`, `nullVal`, `fromStr`, `fromInt`, `fromFloat` |
| `collapse-white-space` | npm:collapse-white-space | - | Replace multiple white-space characters with a single space | `Style`, `Options`, `fromStyle`, `isJsUnicodeSpace`, `matchWhitespaceAt` |
| `complex.js` | npm:complex.js | `complex` | Zero-allocation complex number arithmetic, polar form, exponential, integer powers, and p… | `absF64`, `sqrtF64`, `reduceAngle`, `sinF64`, `cosF64` |
| `constant-case` | npm:constant-case | - | Transform into a upper case string with an underscore between words | `constantCase` |
| `convert_case` | crates.io:convert_case | `inflector` | Zero-allocation 14-style string case converter (crates.io convert_case v0.6 parity) compo… | `ccvReplaceUnderscoreWithSpace`, `ccvStripUnderscores`, `toFlatCase`, `toUpperFlatCase`, `toLowerWords` |
| `copy-anything` | npm:copy-anything | - | Deep clone utility for structured values with circular reference handling, prop filtering… | `ObjectProp`, `CopyKind`, `CopyValue`, `CopyOptions`, `isPlainObject` |
| `crelt` | npm:crelt | - | Compact declarative DOM/HTML element node builder | `Attr`, `Element`, `deinit`, `getAttribute`, `Child` |
| `d3-array` | npm:d3-array | - | Zero-allocation array statistics, R-7 quantiles, median, variance, deviation, bisection s… | `ExtentF64`, `d3aIsNan`, `sumF64`, `meanF64`, `extentF64` |
| `d3-axis` | npm:d3-axis | - | Displays human-readable reference marks for scales (axisTop, axisRight, axisBottom, axisL… | `AxisScale`, `linear`, `band`, `apply`, `copy` |
| `d3-chord` | npm:d3-chord | - | Visualize relationships or network flow with circular chord diagrams and SVG ribbon paths | `ascending`, `descending`, `ChordSubgroup`, `Chord`, `ChordGroup` |
| `d3-ease` | npm:d3-ease | - | Zero-allocation D3 easing functions (linear, quad, cubic, poly, sin, exp, circle, bounce… | `deasTpmt`, `deasClampAmp`, `easeLinear`, `easeQuadIn`, `easeQuadOut` |
| `d3-scale` | npm:d3-scale | - | Zero-allocation D3 quantitative scales (LinearScale, PowScale, SqrtScale, LogScale, Quant… | `d3scClamp01`, `d3scLerp`, `d3scSignedPow`, `d3scTickIncrement`, `LinearScale` |
| `dashdash` | npm:dashdash | - | Light, featureful and explicit CLI option parsing library with help formatting and bash c… | `textwrap`, `appendSpaces`, `sortStringsLex`, `sortNamesByLen`, `renderTemplate` |
| `decamelize` | npm:decamelize | - | Convert a camelized string into a lowercased one with a custom separator (clean-room CP i… | `DecamelizeOptions`, `defaults`, `decamelizedLen`, `decamelizeWithOptions`, `decamelizeOpts` |
| `decimal.js` | npm:decimal.js | `big.js`, `bigdecimal`, `bignumber.js`, `rust_decimal` | Zero-allocation 128-bit exact decimal & financial arithmetic engine (decimal.js / bignumb… | `RoundingMode`, `pow10`, `absI128`, `divRoundI128`, `Decimal` |
| `detect-indent` | npm:detect-indent | - | Detect the indentation of code | `IndentType`, `indentTypeToString`, `Indent`, `deinit`, `DecodedIndentsKey` |
| `dom-converter` | npm:dom-converter | - | Converts bare objects and arrays into a DOM node tree and markup | `DomNodeType`, `DomAttribs`, `DomNode`, `ParsedTag`, `isNameStart` |
| `earcut` | npm:earcut | - | Fast polygon triangulation library with holes, z-order hashing, block-bbox hole bridging… | `Node`, `FlattenResult`, `deinit`, `EarcutCtx`, `init` |
| `ego-tree` | crates.io:ego-tree | - | Vec-backed ID-tree | `NodeId`, `fromIndex`, `toIndex`, `eql`, `order` |
| `emojilib` | npm:emojilib | - | Emoji keyword library mapping 1,914 Unicode emojis to English search keywords | `ShardRef`, `len`, `totalKeywords`, `get`, `keywords` |
| `escape-goat` | npm:escape-goat | - | Escape a string for use in HTML or the inverse | `htmlEscape`, `htmlUnescape`, `renderTemplate`, `htmlEscapeTemplate`, `htmlUnescapeTemplate` |
| `external-editor` | npm:external-editor | - | Edit a string with the users preferred text editor using $VISUAL or $EDITOR | `ErrorKind`, `ErrorDetail`, `createFile`, `launchEditor`, `readFile` |
| `extsprintf` | npm:extsprintf | - | extended POSIX-style sprintf | `ExceptionInfo`, `SpecMatch`, `isFlagChar`, `isLengthMod`, `isConversionChar` |
| `ezing` | crates.io:ezing | `cubic-bezier`, `eases`, `keyframe` | Zero-allocation Robert Penner animation easing functions and CSS cubic-bezier solver (Rus… | `clamp01`, `absF64`, `sqrtF64`, `sinF64`, `cosF64` |
| `field-offset` | crates.io:field-offset | - | Safe pointer-to-member implementation for type-safe struct field offsets and pointer/refe… | `AllowPin`, `NotPinned`, `isPinAllowed`, `CombinedPinFlag`, `Pin` |
| `filter-obj` | npm:filter-obj | - | Filter object keys and values into a new object | `Entry`, `findEnumerableEntry`, `includeKeys`, `includeKeysSet`, `includeKeysByPredicate` |
| `float-ord` | crates.io:float-ord | - | Order floating point numbers into a total ordering with equality, comparison, hashing, an… | `FloatOrd`, `sort` |
| `fn.name` | npm:fn.name | - | Extract names from functions | `ValueKind`, `FnMeta`, `fromFunction`, `anonymous`, `fromObject` |
| `fst` | crates.io:fst | - | Finite State Transducer Set & Map builder, compact binary FST v3 format with CRC32C check… | `std` |
| `gix-bitmap` | crates.io:gix-bitmap | - | A crate of the gitoxide project dedicated implementing the standard git bitmap format | `EwahError`, `DecodedU32`, `decodeU32`, `rlwRunningLen`, `rlwRunningLenBits` |
| `gix-chunk` | crates.io:gix-chunk | - | A crate of the gitoxide project dealing with git's chunk file format | `idEquals`, `OffsetRange`, `len`, `isEmpty`, `eql` |
| `gix-credentials` | crates.io:gix-credentials | - | Git credential helper protocol implementation: Context, Action, Outcome, Program, Cascade… | `deinit`, `isEncoded`, `clone`, `isAuthtype`, `eql` |
| `gix-discover` | crates.io:gix-discover | - | Find git repositories upwards from a starting directory, classify .git layouts, parse git… | `DiscoverError`, `trimAsciiEnd`, `parseGitdir`, `RepositoryKind`, `readRegularFileWithLimit` |
| `gix-ignore` | crates.io:gix-ignore | - | A crate of the gitoxide project dealing .gitignore files | `Kind`, `ParsedLine`, `bomLen`, `truncateNonEscapedTrailingSpaces`, `Lines` |
| `gix-index` | crates.io:gix-index | - | Git index (DIRC V2/V3/V4) binary decoder, encoder, in-memory State, File wrapper, stat me… | `Version`, `IndexErrorKind`, `IndexError`, `ok`, `fail` |
| `gix-quote` | crates.io:gix-quote | - | A crate of the gitoxide project dealing with various quotations used by git | `single`, `forDisplay`, `for_display`, `QuoteCow`, `fromBorrowed` |
| `gix-refspec` | crates.io:gix-refspec | - | A crate of the gitoxide project for parsing and representing refspecs | `Operation`, `Mode`, `PushKind`, `PushInstruction`, `allMatchingBranches` |
| `goblin` | crates.io:goblin | - | An impish, cross-platform, ELF, Mach-o, and PE binary parsing and loading crate | `ErrorKind`, `ErrorDetail`, `malformed`, `badMagic`, `badOffset` |
| `hachure-fill` | npm:hachure-fill | - | Fill a polygon with lines | `Point`, `init`, `Line`, `EdgeEntry`, `ActiveEdgeEntry` |
| `has-flag` | npm:has-flag | - | Check if CLI argv contains a specific flag (clean-room CP implementation of npm has-flag) | `hfEq`, `hfStartsWith`, `hfMatchesFlag`, `hfComputePrefixLen`, `findFlagIndex` |
| `hashring` | crates.io:hashring | `consistent-hashing` | Zero-allocation consistent hash ring with virtual nodes, O(log V) binary search routing… | `RingPoint`, `ReplicaList`, `empty`, `nodeAt`, `mulWrap64` |
| `hdrhistogram` | crates.io:hdrhistogram | - | - | `hdr_histogram`, `hdr_init`, `hdr_close`, `hdr_reset`, `hdr_get_memory_size` |
| `humanize-string` | npm:humanize-string | - | Zero-allocation camelCase/snake_case/kebab-case to humanized sentence converter (npm huma… | `HumanizeOptions`, `humanizeString`, `humanizeStringWithOptions`, `titleizeString`, `humanizeLength` |
| `imgref` | crates.io:imgref | - | A basic 2-dimensional slice for safe and convenient handling of pixel buffers with width… | `SizeHint`, `RowsIter`, `init`, `len`, `isEmpty` |
| `index-to-position` | npm:index-to-position | - | Convert a string index to its line and column position | `Options`, `Position`, `Offsets`, `getOffsets`, `getPosition` |
| `indoc` | crates.io:indoc | `dedent`, `unindent` | Zero-allocation multiline string dedent, indent, stripMargin, and newline normalization e… | `isHws`, `isLineBlank`, `appendByte`, `stripOuterSingleBlankLines`, `trimBlankLines` |
| `interpret` | npm:interpret | - | A dictionary of file extensions and associated module loaders | `endsInJsx`, `endsInTs`, `endsInTsx`, `endsInBabelJs`, `endsInBabelJsx` |
| `js-beautify` | npm:js-beautify | - | Beautifier for JavaScript, CSS, and HTML with unpackers in pure CP | `beautify`, `js`, `css`, `html`, `js_beautify` |
| `js-levenshtein` | npm:js-levenshtein | - | Fast Levenshtein distance calculation (4-column unrolled Myers/Wagner-Fischer) | `minStep`, `levenshtein` |
| `katex` | npm:katex | - | Fast math typesetting library for TeX to HTML and MathML rendering | `Mode`, `StyleStr`, `BreakToken`, `ArgType`, `AtomGroup` |
| `libm` | crates.io:libm | `micromath` | Pure CP zero-allocation IEEE 754 f64 math library (libm parity) | `lmNan`, `lmInf`, `lmScalePow2`, `fabs`, `trunc` |
| `magic-string` | npm:magic-string | - | Zero-allocation original-offset source string editor (npm magic-string parity) in pure CP | `MstrChunk`, `MstrInsert`, `mstrWriteStr`, `mstrWriteLeftInserts`, `mstrWriteRightInserts` |
| `memchr` | crates.io:memchr | - | Pure CP zero-allocation SWAR-accelerated byte and substring search engine (Rust memchr v2… | `memchrCount`, `countByte`, `memchrFindAll`, `memmemFind`, `memmemRfind` |
| `memmem` | crates.io:memmem | `kmp`, `memchr-memmem` | Zero-allocation byte-substring search engine with precompiled BMH + KMP Finder, rfind, an… | `Finder`, `init`, `needleLen`, `findKmpFrom`, `findFrom` |
| `merlin` | crates.io:merlin | - | Composable proof transcripts for public-coin arguments of knowledge | `encodeU64`, `encodeUsizeAsU32`, `Transcript`, `new`, `clone` |
| `metro` | npm:metro | - | The JavaScript bundler for React Native | `MetroConfig`, `clone`, `MetroConfigOverrides`, `getDefaultConfig`, `mergeConfig` |
| `muggle-string` | npm:muggle-string | - | High-performance source rewriting and v3 source map generation | `Source`, `RangePiece`, `PieceSink`, `emit`, `PieceProducer` |
| `multibase` | crates.io:multibase | - | IPFS/IPLD self-describing multibase encoder and decoder (Base2/8/10/16/32/36/45/58/64/Ide… | `Decoded`, `deinit`, `Base`, `encode`, `decode` |
| `node-gyp-build-optional-packages` | npm:node-gyp-build-optional-packages | - | Prebuild binary resolver with optional platform package fallback (npm/node-gyp-build-opti… | `PlatformTuple`, `deinit`, `PrebuildTags`, `ResolveEnv`, `parseTuple` |
| `nuid` | crates.io:nuid | - | A highly performant unique identifier generator | `NUIDStr`, `asStr`, `len`, `intoBytes`, `toString` |
| `num-complex` | crates.io:num-complex | `complex-js` | Zero-allocation Complex64 arithmetic, Smith overflow-safe division, polar coordinates, Eu… | `fabs`, `Complex64`, `new`, `zero`, `one` |
| `num-integer` | crates.io:num-integer | - | Zero-allocation integer number theory, overflow-safe GCD/LCM/extended-GCD, floor/ceil div… | `ExtGcdResult`, `nintAbsU64`, `nintDivTruncRem`, `gcdU64`, `lcmU64` |
| `nypm` | npm:nypm | - | Unified Package Manager for Node.js — auto-detect npm, yarn, pnpm, bun, deno, aube, nub… | `PackageManager`, `deinit`, `findPackageManager`, `isValidPmName`, `isValidPmSegment` |
| `ob1` | npm:ob1 | - | Type-safe zero-based and one-based integer offset arithmetic (Meta/Metro ob1) | `Number0`, `Number1`, `add`, `add10`, `sub` |
| `obuf` | npm:obuf | - | Offset buffer for fast multi-chunk binary parsing without eager concatenation | `readU16LEAt`, `readU32LEAt`, `signedInt8`, `signedInt16`, `signedInt24` |
| `param-case` | npm:param-case | - | Transform into a lower cased string with dashes between words | `Options`, `isLowerCodepoint`, `isUpperCodepoint`, `isDigitCodepoint`, `isLetterCodepoint` |
| `parse-passwd` | npm:parse-passwd | - | Parse a passwd file into a list of user objects | `PasswdEntry`, `parseUserLine`, `parsePasswd` |
| `pascal-case` | npm:pascal-case | - | Transform into a string of capitalized words without separators | `Options`, `isLowerCodepoint`, `isUpperCodepoint`, `isDigitCodepoint`, `isLetterCodepoint` |
| `path-parse` | npm:path-parse | - | Zero-allocation POSIX and Win32 path.parse() splitter into { root, dir, base, ext, name }… | `ParsedPath`, `pprIsWinSep`, `pprIsAlpha`, `PprNameExt`, `pprSplitBaseExt` |
| `path-root` | npm:path-root | - | Get the root of a posix or windows filepath | `pathRoot`, `pathRootOpt`, `pathRootParts`, `hasPathRoot` |
| `pidtree` | npm:pidtree | - | Get all children of a pid | `BackendKind`, `PidPair`, `PidEntry`, `PidTreeOptions`, `CommandResult` |
| `pnet-base` | crates.io:pnet_base | `pnet_base` | Fundamental types and MAC address utilities for libpnet | `parseMacAddrErrDescription`, `MacAddr`, `new`, `zero`, `default` |
| `points-on-curve` | npm:points-on-curve | - | Estimate points on a bezier curve or a set of connected bezier curves | `Point`, `init`, `clone`, `eql`, `approxEql` |
| `potential_utf` | crates.io:potential_utf | `potential-utf` | Zero-allocation potentially-ill-formed UTF-8, UTF-16, and Unicode scalar value wrappers… | `putfBuildLeadLut`, `putfSkipAscii`, `putfIsCont`, `putfValidSeqLen`, `putfMaximalSubpart` |
| `prosemirror-dropcursor` | npm:prosemirror-dropcursor | - | ProseMirror drop cursor plugin computing block/inline drop overlay geometry and drag life… | `DropCursorOptions`, `Rect`, `PosAtCoords`, `DragEvent`, `DropNodeInfo` |
| `prosemirror-gapcursor` | npm:prosemirror-gapcursor | - | ProseMirror gap cursor selection, validity/search algorithms, bookmarking, and key/click… | `GapCursorDecoration`, `GapCursorPlugin`, `gapCursor`, `createSelectionBetween`, `handleKeyDown` |
| `prosemirror-state` | npm:prosemirror-state | - | ProseMirror editor state, persistent transactions, text/node/all selections, bookmarks, a… | `Mark`, `MarkSet`, `markEq`, `markSetHas`, `markSetSame` |
| `quickselect` | npm:quickselect | - | A tiny and fast selection algorithm in JavaScript (Floyd-Rivest selection) | `quickselect`, `quickselectStep`, `swap`, `defaultCompare` |
| `redent` | npm:redent, crates.io:indenter | - | Zero-allocation strip-and-reindent multiline string utility (npm redent parity) composing… | `redentWithIndent`, `redent` |
| `reed-solomon-erasure` | crates.io:reed-solomon-erasure | `erasure-coding`, `reed-solomon` | Zero-allocation GF(2^8) Cauchy Reed-Solomon erasure coding and FEC reconstruction engine | `gfMul`, `gfPow`, `gfInv`, `RsCodec`, `init` |
| `remeda` | npm:remeda | - | Type-safe functional utility library for arrays, strings, numbers, sorting, binary search… | `ClampLimitsF64`, `ClampLimitsI64`, `add`, `addI64`, `subtract` |
| `remove-accents` | npm:remove-accents | - | Remove accents/diacritics from strings | `AccentEntry`, `findMatch`, `removeAccents`, `remove`, `hasAccents` |
| `remove-trailing-separator` | npm:remove-trailing-separator | - | Removes separators from the end of the string | `isSeparator`, `removeTrailingSeparatorWith`, `removeTrailingSeparator` |
| `ryu` | crates.io:ryu | `dtoa` | Pure CP zero-allocation fast float-to-string formatter (Rust ryu v1 parity, reuses itoa) | `RyuDecimal`, `ryuPow10U64`, `ryuScalePow10`, `ryuStripTrailingZeros`, `ryuRoundSig` |
| `safemem` | crates.io:safemem | - | Safe wrappers for memory-accessing functions, like std::ptr::copy() | `idxCheck`, `lenCheck`, `copyOver`, `tryCopyOver`, `writeBytes` |
| `sentence-case` | npm:sentence-case | - | Transform into a lower case with spaces between words, then capitalize the string | `sentenceCase` |
| `serde-ignored` | crates.io:serde_ignored | `serde_ignored` | Find out about keys that are ignored when deserializing data with path tracking | `DeserializeOptions`, `deserializeFromDeserializer`, `deserialize`, `deserializeCollecting`, `deserializeJson` |
| `simba` | crates.io:simba | - | SIMD algebra for Rust | `SinCosF32`, `SinCosF64`, `SinhCoshF32`, `SinhCoshF64`, `realFloorF32` |
| `sized-chunks` | crates.io:sized-chunks | - | Efficient sized chunk datatypes | `SizeHint`, `exact`, `eql`, `Ordering`, `RangeBounds` |
| `slash` | npm:slash | `to-posix-path` | Zero-allocation Windows backslash <-> POSIX forward-slash path normalizer preserving exte… | `isExtendedLengthPath`, `slash`, `toBackslash`, `countSeparators` |
| `smartstring` | crates.io:smartstring | - | Compact inline-optimized UTF-8 string with Small String Optimization (Compact and LazyCom… | `SmartString`, `Drain` |
| `snake-case` | npm:snake-case | - | Transform into a lower case string with underscores between words | `Options`, `isLowerCodepoint`, `isUpperCodepoint`, `isDigitCodepoint`, `isLetterCodepoint` |
| `sort-keys` | npm:sort-keys | - | Sort the keys of an object | `KeyContext`, `Options`, `shouldIgnoreKey`, `shouldProcessDeep`, `cloneValue` |
| `sparse-bitfield` | npm:sparse-bitfield | - | Bitfield implementation that allocates a series of 1kb buffers instead of one big buffer | `Options`, `Page`, `Bitfield`, `init`, `deinit` |
| `spki` | crates.io:spki | - | Pure CP zero-allocation RFC 5280 SubjectPublicKeyInfo (SPKI) & AlgorithmIdentifier DER/PE… | `SpkiLenDecode`, `spkiZeroKeyBytes`, `spkiDerLenSize`, `spkiWriteDerLen`, `spkiReadDerLen` |
| `ssf` | npm:ssf | - | Format data using Excel/Spreadsheet Number Format (SSF) rules | `FormatTable`, `init`, `initDefaults`, `load`, `resolve` |
| `strength-reduce` | crates.io:strength_reduce | `strength_reduce` | Strength-reduced integer division and modulo via multiplication and shifts | `multiply256By128Upperbits`, `longMultiply`, `U256Pair`, `divide128`, `divide128By64Helper` |
| `swap-case` | npm:swap-case | - | Transform a string by swapping every character from upper to lower case, or lower to uppe… | `swapCaseCodepoint`, `swapCase` |
| `tinystr` | crates.io:tinystr | `tiny-ascii-str` | Zero-allocation stack-inline fixed-capacity ASCII strings (TinyAsciiStr4, TinyAsciiStr8… | `TinyStrDisplay`, `displayInto`, `ParseErrorKind`, `ParseError`, `tooLong` |
| `titleize` | npm:titleize | `upper-case-first` | Zero-allocation string title-case formatter (npm titleize v3 parity) | `titIsWordChar`, `upperCaseFirst`, `titleize` |
| `transpose` | crates.io:transpose | - | Utility for transposing multi-dimensional data stored as a flat row-major slice, both out… | `transposeChecked`, `transpose`, `multiplicativeInverse`, `transposeInplaceChecked`, `transposeInplace` |
| `trim-newlines` | npm:trim-newlines | - | Zero-allocation trimming of leading and trailing CR/LF newlines from strings (clean-room… | `tnlIsNewline`, `trimNewlinesStart`, `trimNewlinesEnd`, `trimNewlines`, `countLeadingNewlines` |
| `typedarray` | npm:typedarray | - | TypedArray (ArrayBuffer, Int8..Float64Array, Uint8ClampedArray, DataView) polyfill in pur… | - |
| `unist-util-position-from-estree` | npm:unist-util-position-from-estree | - | unist utility to get a unist position from an estree node | `UnistPoint`, `UnistPosition`, `RangeLike`, `PointLike`, `LocLike` |
| `unist-util-remove-position` | npm:unist-util-remove-position | - | unist utility to remove positional info from a syntax tree | `Point`, `Position`, `Options`, `UnistNode`, `UnistTree` |
| `upper-case` | npm:upper-case | - | Transform into upper case string | `startsWithAt`, `upperCodepoint`, `upperCase`, `localeUpperCase` |
| `vec_map` | crates.io:vec_map | `vec-map` | Zero-allocation O(1) direct-indexed sparse integer-key map (0..127) with 128-bit presence… | `vmapMask`, `vmapHasBit`, `VecMapI64`, `new`, `len` |
| `wbuf` | npm:wbuf | - | Write buffer | `WBuf`, `init`, `deinit`, `reserve`, `ensure` |
| `wildcard` | npm:wildcard | - | Very simple wildcard matching for strings, arrays, and key-value maps | `PartKind`, `WildcardPart`, `WildcardEntry`, `matchHere`, `matchWildPart` |
| `xdg-home` | crates.io:xdg-home | - | Get the user's home directory as per XDG Specification (HOME env with POSIX getpwuid_r… | `CPasswd`, `geteuid`, `getpwuid_r`, `HomeEnv`, `fromProcess` |
| `xorf` | crates.io:xorf | `xor-filter`, `xor8` | Zero-allocation Xor8 static fingerprint filter (Graf & Lemire ACM JEA 2020 / Rust xorf pa… | `makeU64`, `hashKey64`, `Slots3`, `deriveSlots`, `Xor8Filter` |
