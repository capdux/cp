# CP 多租户 AI Agent 平台全景架构指南

> **状态**：生产验收全绿（全部 40 个纯 CP 包已注册至 `packages/registry.json`、收录至 `cp_lib_ref.md`，并经 `DebugAllocator` 0 Bytes Leaked 严格验收）
> **规模**：40 个纯 CP、零 FFI `@cap/*` 基础设施与门面 SDK 包（**97,016 行**生产源码 + **23,947 行**独立单元测试 + **35,032 行** 35 套 E2E 集成套件 = **155,995 行**总计，迈向 **~156,000 行**里程碑）
> **关联文档**：[英文版 (English)](./AGENT_PLATFORM_ARCHITECTURE.md) | [5 分钟开发者快速上手指南](./AGENT_PLATFORM_QUICKSTART_zh.md) | [性能与超低内存基准测试报告](./AGENT_PLATFORM_BENCHMARK_zh.md)

---

## 1. 架构总览与核心设计铁律

CP 多租户 AI Agent 平台以同一套纯 CP 原生代码底座，同时支撑 **本地单机智能体**（CapClaw / CapCode 桌面与 CLI 工作流）与 **单机万级多租户云端托管平台**（Capdux）。

平台内全部 40 个基础设施与门面 SDK 包均严格遵守四项底层系统工程铁律：

1. **100% 纯 CP、零 FFI、零 GC**：不依赖任何 C/C++ 运行时绑定、Python/Node.js 边车或外部 Redis/Postgres/向量数据库即可独立运行核心状态。所有密码学原语（`HKDF-SHA256`、`HMAC-SHA256`、`ChaCha20-Poly1305`）、RFC 8878 Zstd 压缩（`cap:pack`）、Okapi BM25、Int8 量化向量检索与 JSON-RPC 编解码均由原生编译的 CP/Zig 代码执行。
2. **确定性 RAII（`~init()` / `deinit()`）与零泄漏验收**：所有有状态 Hub、会话、归档与密钥金库均具备确定性析构，且全部单元测试与端到端 E2E 套件均在 `std.heap.DebugAllocator(.{})` 下强制断言 `deinit() == .ok`（**0 bytes leaked**）。
3. **统一自校验 Zstd 休眠归档帧**：平台内 36 个有状态包均内置跨实例可移植的 RFC 8878 Zstd 归档协议，携带 4 字节 ASCII 魔数头（`"AMS1"`、`"APG1"`、`"AUD1"`、`"AVT1"`、`"BLG1"`、`"BRK1"`、`"CHR1"`、`"CPS1"`、`"CRA1"`、`"CRN1"`、`"CSN1"`、`"CTX1"`、`"CWK1"`、`"DCK1"`、`"EVB1"`、`"EVL1"`、`"FFL1"`、`"GRD1"`、`"HNB1"`、`"HRN1"`、`"MCP1"`、`"MGR1"`、`"MRT1"`、`"PRM1"`、`"QTA1"`、`"RAG1"`、`"RBP1"`、`"RSH1"`、`"SCG1"`、`"SDK1"`、`"SEC1"`、`"SKL1"`、`"SRP1"`、`"STM1"`、`"TEL1"`、`"TLC1"`、`"WHK1"`）与双 FNV-1a 校验和，支持闲置租户 **0B 常驻内存休眠** 与跨节点无损秒级唤醒。
4. **原生多租户强隔离**：每一条缓存键、HKDF-SHA256 域分离派生密钥（DEK）、SHA-256 审计哈希链、文件路径沙箱、出口中继路由与 5 维配额租约均在数据结构与密码学层面硬绑定 `tenant_id`，杜绝跨租户串台与越权读取。

---

## 2. 分层全景架构图

```mermaid
flowchart TD
    subgraph L0["顶层门面层：统一 SDK 与启动套件 (2,309 行)"]
        SDK["@cap/agent-sdk (2,309 行 — SDK1 统一休眠复核包)"]
    end

    subgraph L1["接入、全渠道路由、事件总线与调度层 (14,042 行)"]
        GW["@cap/agent-gateway (919 行)"]
        CHR["@cap/agent-channel-router (3,392 行)"]
        EVB["@cap/agent-event-bus (2,945 行)"]
        CRN["@cap/agent-cron-scheduler (3,355 行)"]
        SCH["@cap/agent-scheduler (1,160 行)"]
        WHK["@cap/agent-webhook-sink (2,271 行)"]
    end

    subgraph L2["安全、零信任、合规与大模型路由层 (23,725 行)"]
        RBP["@cap/agent-rbac-policy (3,926 行)"]
        MRT["@cap/agent-model-router (2,487 行)"]
        SCG["@cap/agent-schema-guard (3,842 行)"]
        APG["@cap/agent-approval-gate (3,345 行)"]
        GRD["@cap/agent-guardrail-kit (1,771 行)"]
        RSH["@cap/agent-rate-shield (2,526 行)"]
        SEC["@cap/agent-secrets-broker (1,810 行)"]
        OAU["@cap/oauth-vault (1,355 行)"]
        EGR["@cap/agent-egress-relay (983 行)"]
        AUD["@cap/agent-audit-trail (1,680 行)"]
    end

    subgraph L3["成本、计费、制品库、工具缓存、记忆、知识图谱、分块与检索层 (22,605 行)"]
        MGR["@cap/agent-memory-graph (3,086 行)"]
        MEM["@cap/agent-memory-sync (1,907 行)"]
        CTX["@cap/agent-context-router (1,736 行)"]
        TLC["@cap/agent-tool-cache (3,408 行)"]
        AVT["@cap/agent-artifact-vault (2,594 行)"]
        DCK["@cap/agent-doc-chunker (3,066 行)"]
        RAG["@cap/agent-rag-index (1,941 行)"]
        USG["@cap/usage-ledger (1,368 行)"]
        BLG["@cap/agent-billing-ledger (3,499 行)"]
    end

    subgraph L4["编排、持久化工作流、编程、浏览器自动化与治理层 (34,335 行)"]
        STM["@cap/agent-state-machine (3,506 行)"]
        FFL["@cap/agent-feature-flags (3,206 行)"]
        BRK["@cap/agent-browser-kit (3,856 行)"]
        HNB["@cap/agent-handoff-bus (4,261 行)"]
        HRN["@cap/harness-orchestrator (1,972 行)"]
        CWK["@cap/code-workspace (1,784 行)"]
        CSN["@cap/code-session (1,745 行)"]
        MCP["@cap/agent-mcp-hub (2,235 行)"]
        PRM["@cap/agent-prompt-registry (1,748 行)"]
        SKL["@cap/agent-skill-sandbox (1,530 行)"]
        EVL["@cap/agent-eval-suite (2,158 行)"]
        SRP["@cap/agent-session-replay (3,022 行)"]
        TEL["@cap/agent-telemetry-hub (1,809 行)"]
        QTA["@cap/agent-tenant-quota (1,503 行)"]
    end

    SDK --> CHR
    SDK --> GRD
    SDK --> QTA
    SDK --> BLG
    SDK --> RSH
    SDK --> TLC
    SDK --> AUD
    SDK --> MEM
    GW --> QTA
    CHR --> QTA
    CHR --> GRD
    CHR --> SRP
    CHR --> BLG
    CHR --> AUD
    CHR --> MEM
    CRN --> CHR
    CRN --> BLG
    CRN --> RSH
    CRN --> TEL
    CRN --> AUD
    CRN --> MEM
    SCH --> QTA
    QTA --> GRD
    GRD --> APG
    APG --> CHR
    APG --> CWK
    APG --> SRP
    APG --> AUD
    APG --> MEM
    GRD --> HRN
    HNB --> HRN
    HNB --> APG
    HNB --> CWK
    HNB --> SRP
    HNB --> AUD
    HNB --> MEM
    HRN --> CWK
    HRN --> CSN
    HRN --> MCP
    HRN --> PRM
    HRN --> SKL
    PRM --> EVL
    HRN --> SRP
    SRP --> EVL
    SRP --> TEL
    SRP --> MEM
    HRN --> RAG
    RAG --> CTX
    CTX --> RSH
    RSH --> EGR
    SEC --> EGR
    OAU --> EGR
    RSH --> AUD
    RSH --> TEL
    SEC --> WHK
    CTX --> USG
    CTX --> BLG
    QTA --> BLG
    BLG --> WHK
    BLG --> AUD
    BLG --> MEM
    HRN --> MEM
    MEM --> QTA
    TEL --> WHK
    GRD --> AUD
    MCP --> TLC
    TLC --> CTX
    TLC --> BLG
    TLC --> TEL
    TLC --> AUD
    TLC --> MEM
    CWK --> AVT
    SEC --> AVT
    AVT --> CHR
    AVT --> BLG
    AVT --> AUD
    AVT --> MEM
    MCP --> AUD
    SEC --> AUD
    BRK --> GRD
    BRK --> APG
    BRK --> AVT
    BRK --> BLG
    BRK --> AUD
    BRK --> MEM
    AVT --> DCK
    DCK --> RAG
    DCK --> BLG
    DCK --> AUD
    DCK --> MEM
    SCG --> GRD
    SCG --> MCP
    SCG --> SRP
    SCG --> BLG
    SCG --> AUD
    SCG --> MEM
    FFL --> PRM
    FFL --> EVL
    FFL --> TEL
    FFL --> WHK
    FFL --> AUD
    FFL --> MEM
    CRN --> EVB
    EVB --> BLG
    EVB --> WHK
    EVB --> TEL
    EVB --> AUD
    EVB --> MEM
    FFL --> MRT
    MRT --> RSH
    MRT --> BLG
    MRT --> TEL
    MRT --> AUD
    MRT --> MEM
    RBP --> APG
    RBP --> SEC
    RBP --> MCP
    RBP --> GRD
    RBP --> AUD
    RBP --> MEM
    STM --> BLG
    STM --> APG
    STM --> EVB
    STM --> CRN
    STM --> AUD
    STM --> MEM
    QTA --> TEL
```

### 核心数据面与控制面链路
- **顶层统一门面（`@cap/agent-sdk`）**：单次导入 `AgentPlatformRuntime` 即可一键编排核心 8 大引擎（`@cap/agent-channel-router`、`@cap/agent-guardrail-kit`、`@cap/agent-tenant-quota`、`@cap/agent-billing-ledger`、`@cap/agent-rate-shield`、`@cap/agent-tool-cache`、`@cap/agent-audit-trail`、`@cap/agent-memory-sync`），开箱执行 9 步零信任 `executeAgentTurn` 流水线，并提供 `"SDK1"` 统一 Zstd 休眠复核包（`hibernateTenant` / `restoreTenant`）支撑 Capdux 0B 常驻内存 Actor 休眠唤醒（详见 [AGENT_PLATFORM_QUICKSTART_zh.md](./AGENT_PLATFORM_QUICKSTART_zh.md)）。
- **入站准入、主动唤醒、人工审批与护栏链路**：外部渠道消息（Telegram/Discord/Slack/WhatsApp/WebChat/Email/Webhook）经 `@cap/agent-gateway`（常量时间 HMAC-SHA256 验签、令牌桶限流、幂等去重）与 `@cap/agent-channel-router`（多租户 DM 配对/黑白名单隔离、零分配斜杠命令与 `/reset` 会话轮转、滑动窗口去重、UTF-8 + Markdown ``` 代码块智能分块、指数退避出站队列与死信重放）进入，同时 `@cap/agent-cron-scheduler` 驱动多租户 5 字段 POSIX Cron（`0 9 * * *`）、Interval 心跳与 OneShot 定时唤醒（确定性防惊群抖动打散、`CoalesceOne`/`FireAll` 错失补发、排他执行租约与超时回收、`CircuitOpen` 熔断与 DLQ 重放）-> `@cap/agent-tenant-quota` 5 维硬配额总控闸门 -> `@cap/agent-guardrail-kit` 提示词注入打分与可逆 PII 脱敏 -> 高危代码补丁/资金/Shell 动作经 `@cap/agent-approval-gate`（通配符策略路由、2-of-3 Quorum 多人签批、反自批/角色白名单/单票否决、一次性 `apg_grant_*` 载荷绑定授权核销、Markdown 审批卡片推送及 `"APG1"` 0B 等待期休眠恢复）把关放行。
- **蜂群协同、编排、工具缓存、检索与上下文优化链路**：`@cap/agent-handoff-bus` 负责多智能体编程蜂群（`Planner -> Coder -> Reviewer -> SecurityAuditor`）的负载感知能力交接路由、防环跳数校验（`HandoffCycleDetected`/`MaxHopsExceeded`）、租约超时回收、乐观锁 CAS 共享黑板（`VersionConflict`）、加权 `SuperMajority`/`Unanimous` 共识投票与死锁早停及 `"HNB1"` 0B 休眠归档；`@cap/harness-orchestrator` 驱动多步 DAG 并发扇出与 Critique/HITL 评审闭环，通过 `@cap/agent-rag-index`（BM25 + Int8 向量 RRF）召回全局只读与租户私有知识，经 `@cap/agent-context-router` 完成 Prefix Cache 对齐、语义缓存命中与工具输出自适应裁剪，经 `@cap/agent-tool-cache` 对确定性 MCP/外部工具调用执行 Singleflight N-to-1 并发合并、`GlobalReadOnly`/`TenantPrivate` 双域隔离、硬字节预算 LRU 驱逐、SWR `StaleHit`、短 TTL `NegativeHit` 404 防风暴、标签批量失效与 `"TLC1"` 热启动归档，并通过 `@cap/agent-mcp-hub` 与 `@cap/agent-skill-sandbox` 实施最小权限工具/技能管控。
- **零信任凭据、防 429 限流与防封号出口链路**：`@cap/agent-rate-shield` 提供双维定点 RPM/TPM 限流、BYOK/共享多 Key 加权故障转移、`Retry-After`/`x-ratelimit-*` 冷却校准、AIMD 并发收缩与重试预算防风暴；`@cap/agent-secrets-broker` 签发短期最小权限 HMAC-SHA256 能力令牌；`@cap/oauth-vault` 隔离各租户 OAuth 凭证；`@cap/agent-egress-relay` 使用 `"CRLY"` ChaCha20-Poly1305 AEAD 加密隧道经由租户 BYO-Edge 节点路由至上游大模型。
- **CapSurf 浏览器自动化链路**：`@cap/agent-browser-kit` 为无头 Browser-Use Agent 提供 DOM/无障碍树极致压缩（≥85% Token 缩减，可见性传播剔除 `display:none`/`aria-hidden`/`hidden` 隐藏间接提示词载荷）、零信任 SSRF 与危险协议拦截（`169.254.169.254`、`[::ffff:169.254.169.254]`、`file://`、`javascript:`）、敏感表单（`password`/`cvv`）经 `@cap/agent-approval-gate` HITL 签批核销、多 Tab 与前进/后退导航历史状态机、`ActionLoopDetected`/`ActionBudgetExceeded` 防死循环与步数预算保护，以及 `"BRK1"` Zstd 冷归档（**17.05× / -94.14%**）。
- **CapRead 可验证知识库 RAG 链路**：`@cap/agent-doc-chunker` 支持 4 种格式感知结构化分块（Markdown 6 级 ATX 标题面包屑继承 + 原子代码块/表格保护、Code 函数/类/结构体符号与精确 `line_start..line_end` 行号、Prose UTF-8 中日韩/Emoji 安全滑动重叠、JsonLines 严格记录边界），内置 FNV-1a64 + SHA-256 `diffDocumentChunks` 增量去重引擎（复用 80–95% 未变块，在 `@cap/agent-billing-ledger` 中实证节省 80% 嵌入费用）与防幻觉引用核验器（`verifyCitationQuoteWithHeading` 精准拦截 `QuoteNotFound`/`HeadingPathMismatch`/`HashMismatch`），直连 `@cap/agent-rag-index`（BM25 + Int8 向量 RRF）与 `@cap/agent-context-router`，并支持 `"DCK1"` Zstd 冷归档（**8.65× / -88.44%**）。
- **LLM 结构化输出自愈与 Schema 强校验链路**：`@cap/agent-schema-guard` 拦截并确定性修复脏 LLM 输出（Markdown 围栏、前后自然语言废话、尾逗号、单引号、未转义控制符、注释、Python 布尔/None 与流式截断缺 `}`/`]`）为严格 RFC 8259 JSON，执行递归 JSON Schema 强校验（`type`/`required`/`properties`/`additionalProperties`/`enum`/UTF-8 `minLength`/`minimum`/`minItems`）并输出精确 JSONPath 违例诊断（如 `$.steps[1].action`），调用 `renderRepairPrompt` 生成单轮 LLM 自愈重试提示词，串联 `@cap/agent-guardrail-kit`、`@cap/agent-mcp-hub`、`@cap/agent-session-replay`、`@cap/agent-billing-ledger`、`@cap/agent-audit-trail`，并支持 `"SCG1"` Zstd 冷归档（**10.78× / -90.73%**）。
- **多租户灰度发布、Kill-Switch 熔断与 A/B 实验治理链路**：`@cap/agent-feature-flags` 通过确定性 FNV-1a64 + SplitMix64 粘性分桶驱动 1% -> 10% -> 50% -> 100% 单调零漂移渐进式灰度，提供严格优先级求值链、前置特性 DAG 与 DFS 环路检测（`CyclicPrerequisite`）、毫秒级全局/租户/Hub 级紧急熔断（`emergencyKillFlag`/`emergencyKillAll`）、曝光审计与 Markdown 运维报表，以及 `"FFL1"` Zstd 冷归档（**6.98× / -85.67%**），无缝联动 `@cap/agent-prompt-registry`、`@cap/agent-eval-suite`（`Pass@k`）、`@cap/agent-telemetry-hub`、抗 SSRF `@cap/agent-webhook-sink` 与 `@cap/agent-audit-trail`。
- **事件驱动多租户发布订阅总线与背压重放链路**：`@cap/agent-event-bus` 提供零 FFI 进程内 AMQP/NATS 通配符主题路由总线（`*` 单段 / `#` 多段），内置按租户强隔离追加日志、独立消费组游标（`billing_sink`/`webhook_sink`/`telemetry_sink`）、滑动窗口 `idempotency_key` 幂等去重、硬背压上限保护（`TenantQueueFull`/`TenantMemoryExceeded`）、安全最小确认日志截断（`compactAcknowledged`）、毒丸死信隔离与重放（`nackToDlq`/`replayDeadLetter`）、`seekGroupOffset` 历史重放及 `"EVB1"` Zstd 冷归档（**8.18× / -87.78%**），高效解耦 `@cap/agent-cron-scheduler`、`@cap/agent-billing-ledger`、抗 SSRF `@cap/agent-webhook-sink`、`@cap/agent-telemetry-hub` 与 `@cap/agent-audit-trail`。
- **多区域数据驻留合规大模型路由与级联降级链路**：`@cap/agent-model-router` 强制执行按租户 `DataResidency` 位掩码合规约束（`EU` GDPR / `US` / `CN` / `APAC` / `Local`，即便合规区域全部故障也严格 fail-closed 返回 `NoQualifiedModel` 绝不跨境泄露）、8 位能力掩码筛选（`CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_REASONING | CAP_VISION | CAP_PROMPT_CACHE`）、多目标路由策略（`BalancedPareto`/`CheapestQualified`/`LowestLatency`/`HighestQuality`）、有序级联降级链、EMA 延迟追踪、三态熔断器（`Healthy`/`Degraded`/`CircuitOpen` 含冷却自动恢复）及 `"MRT1"` Zstd 冷归档（**6.06× / -83.52%**），无缝联动 `@cap/agent-feature-flags`、`@cap/agent-rate-shield`、`@cap/agent-billing-ledger`、`@cap/agent-telemetry-hub` 与 `@cap/agent-audit-trail`。
- **企业级零信任 RBAC/ABAC 与最小权限委托链路**：`@cap/agent-rbac-policy` 提供多租户层级 RBAC（`Owner > Admin > Dev > Viewer`，内置 DFS `CyclicRoleInheritance` 环检测与严格跨租户隔离 `DeniedCrossTenant`）、ABAC `PolicyCondition` 属性条件求值（`ExplicitDeny` 压倒 `Allow` 如 `off_hours == "true"`，附带可解释 `DecisionTrace`）、Agent 最小权限限时委托（`issueDelegatedGrant`/`verifyDelegatedAction` 拦截越权 `PrivilegeEscalationDenied`、子委托深度/TTL 自动截断与 `revokeDelegatedGrant` 级联吊销 `DeniedGrantRevoked`）及 `"RBP1"` Zstd 冷归档（**5.12× / -80.47%**），无缝联动 `@cap/agent-approval-gate`、`@cap/agent-secrets-broker`、`@cap/agent-mcp-hub`、`@cap/agent-guardrail-kit`、`@cap/agent-audit-trail` 与 `@cap/agent-memory-sync`。
- **持久化执行状态机与严格 LIFO Saga 长程工作流链路**：`@cap/agent-state-machine` 支撑可跨节点崩溃续跑的多租户长程 Agent 工作流，提供确定性步骤记忆化（重启重跑 `beginStep` 命中 `ReplayedHit` 实现 0ms 零重复副作用，并由 `StepInputMismatch` 守护确定性）、严格 LIFO 逆序 Saga 补偿事务（`registerCompensation` -> `beginSagaRollback` -> `completeCompensation`，拦截乱序 `CompensationOrderViolation` 并支持有界重试收敛至 `Compensated`/`CompensationFailed`）、外部信号挂起与提前到达 FIFO 缓冲（`awaitSignal`/`deliverSignal`）、持久化定时器批量唤醒（`awaitTimer`/`wakeDueTimers`）、`max_steps` 防失控保护、Markdown 运维诊断及 `"STM1"` Zstd 冷归档（**5.84× / -82.88%**），无缝编排 `@cap/agent-billing-ledger`、`@cap/agent-approval-gate`、`@cap/agent-event-bus`、`@cap/agent-cron-scheduler`、`@cap/agent-audit-trail` 与 `@cap/agent-memory-sync`。
- **双时态知识图谱与混合 GraphRAG 推理链路**：`@cap/agent-memory-graph` 提供多租户双时态实体/关系情景记忆（`valid_from_ms`/`valid_until_ms` 与 `recorded_at_ms`）、功能性事实冲突自动覆盖（`assertFunctionalFact` 自动关闭旧边 `valid_until_ms` 并写入 `superseded_by_edge_id` 谱系链，支持 `as_of_ms` 时间旅行切片查询）、防环多跳 BFS 邻域遍历（`traverseNeighborhood`）、最短路径推理（`findShortestPath`）、Token 预算受控的 `renderSubgraphContext` LLM 上下文渲染及 `"MGR1"` Zstd 冷归档（**13.5× / -92.6%**），无缝串联 `@cap/agent-doc-chunker`、`@cap/agent-rag-index`、`@cap/agent-context-router`、`@cap/agent-session-replay`、`@cap/agent-audit-trail` 与 `@cap/agent-memory-sync`。
- **可观测、回放、计费、制品、审计与休眠链路**：`@cap/agent-artifact-vault` 承载 Agent 二进制交付产物（代码补丁、HTML/PDF 报告、截图、音频、IM 附件）的 SHA-256 CAS 跨对象去重、Auto RFC 8878 Zstd 智能压缩、乱序分片上传、Byte-Range 读取、WORM 防删保护、HMAC-SHA256 预签名限时访问令牌与 `"AVT1"` 冷归档（压缩至 ~3.3%）；`@cap/usage-ledger` 以 128 位 micro-USD 精确计量 Token 费用，`@cap/agent-billing-ledger` 提供商业化 SaaS 复式预付费账本、Prompt Cache 90% 折扣定价目录、防超卖预授权冻结/精准结算、`LowBalance`/`OverdraftActive`/`CreditExhausted` 账单预警、Markdown/JSON 发票与 `"BLG1"` Zstd 归档；`@cap/agent-session-replay` 录制确定性飞行轨迹、提供时间旅行游标、分叉演化、零网络工具桩与 DP LCS 轨迹 Diff（`"SRP1"` Zstd 归档），并与 `@cap/agent-eval-suite` `Pass@k` 回归门禁直连；`@cap/agent-telemetry-hub` 采集 OTLP Span 与精确 P50/P95/P99 SLA，并通过抗 SSRF 的 `@cap/agent-webhook-sink` 推送 `Critical` 告警；`@cap/agent-audit-trail` 将安全事件封入防篡改 SHA-256 哈希链；`@cap/agent-memory-sync` 负责将闲置租户状态从 Hot RAM 压缩至 Warm Zstd 与 Cold `"AMS1"` 归档。

---

## 3. 全量包清单与代码规模表（40 个包）

以下全部源码与单测行数均经 `wc -l` 实测核对（源码位于 `packages/@cap/*/src/index.cp`，单测位于 `cap/test/testCap*.cp`）。

### 3.0 顶层门面层：统一 SDK 与启动套件（2,309 行）

| 包名 | 源码行数 | 核心定位 | 核心能力 | Zstd 归档魔数与实测压缩比 | 单元测试文件 |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-sdk` | 2,309 | 多租户 AI Agent 平台统一门面 SDK 与启动套件 | 单次导入 `AgentPlatformRuntime` 一键编排 8 大核心引擎（`channel-router`/`guardrail-kit`/`tenant-quota`/`billing-ledger`/`rate-shield`/`tool-cache`/`audit-trail`/`memory-sync`），提供 `provisionTenant` 联合初始化、9 步零信任 `executeAgentTurn`（PII 可逆脱敏/还原、Singleflight 工具缓存、精确微美元结算、SHA-256 审计链）、`hibernateTenant`/`restoreTenant` 统一冷休眠唤醒与 `renderPlatformHealthMarkdown` 健康面板 | `"SDK1"`（40B 双 FNV-1a64 自校验统一休眠复核包，封装 `"CHR1"`+`"BLG1"`+`"RSH1"`+`"TLC1"`+`"AUD1"`+`"GRD1"`+`"QTA1"`+`SdkMeta`，单比特篡改精确拦截） | `cap/test/testCapAgentSdk.cp`（560 行，**4/4 PASS**，0B leaked） |

### 3.1 接入、全渠道路由、事件总线与调度层（14,042 行）

| 包名 | 源码行数 | 核心定位 | 核心能力 | Zstd 归档魔数与实测压缩比 | 单元测试文件 |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-event-bus` | 2,945 | 多租户事件驱动发布订阅总线、消费组游标与背压重放引擎 | AMQP/NATS 通配符主题匹配（`*` 单段 / `#` 多段）与严格主题校验、租户强隔离追加日志、多消费组独立游标（`subscribeGroup`/`pollGroup`/`ackGroup`/`seekGroupOffset`）、滑动窗口 `idempotency_key` 幂等去重、每租户硬背压上限保护（`TenantQueueFull`/`TenantMemoryExceeded`）、安全最小确认日志截断（`compactAcknowledged`）、毒丸死信队列（`nackToDlq`/`listDeadLetters`/`replayDeadLetter`）与 Markdown 运维报告 | `"EVB1"`：**8.18×**（体积节省 **-87.78%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户冷恢复） | `cap/test/testCapAgentEventBus.cp`（569 行，5/5 PASS） |
| `@cap/agent-gateway` | 919 | 多租户通道网关与粘性会话路由 | Slack/Discord/Telegram UTF-8 安全分块、常量时间 HMAC-SHA256 / Slack v0 验签、每租户令牌桶限流、幂等环、粘性 Actor 路由、Zstd 离线死信队列 | Zstd DLQ（`cap:pack`）：单测 **12.44x**（11,888B -> 956B），E2E **20.22x** | `cap/test/testCapAgentGateway.cp`（506 行，5/5 PASS） |
| `@cap/agent-channel-router` | 3,392 | 多租户全渠道 IM/Web 统一网关路由与会话绑定引擎 | 7 渠道归一化（Telegram/Discord/Slack/WhatsApp/WebChat/Email/Webhook）、零分配斜杠命令（`/new`/`/reset`/`/model`/`/stop`/`/status`/`@bot`）、DM 配对码与黑白名单隔离、滑动窗口去重、粘性会话路由与轮转、UTF-8 中文 + Markdown ``` 围栏感知智能分块（Discord 2000B / Telegram 4096B）、分块出站队列、指数退避重试与死信重放 | `"CHR1"`：**5.33x**（体积节省 **81.25%**，双 FNV-1a64 单比特篡改检测） | `cap/test/testCapAgentChannelRouter.cp`（706 行，5/5 PASS） |
| `@cap/agent-cron-scheduler` | 3,355 | 多租户主动心跳、5 字段 POSIX Cron 唤醒与防惊群调度引擎 | Howard Hinnant O(1) 格里高利历法（精确闰年 2/29 与每任务 `tz_offset_minutes`）、全 5 字段 POSIX Cron 与 `@hourly`/`@daily`/`@weekly`/`@monthly`/`@yearly` 宏、FNV-1a64 + SplitMix64 确定性防惊群抖动、`Cron`/`Interval`/`OneShot` 作业、`Skip`/`CoalesceOne`/`FireAll` 错失补发策略、排他执行租约与 `reclaimExpiredLeases` 自动回收、指数退避、`CircuitOpen` 熔断与 DLQ 重放 | `"CRN1"`：**19.5x**（体积节省 **94.87%**，双 FNV-1a64 单比特篡改检测） | `cap/test/testCapAgentCronScheduler.cp`（686 行，5/5 PASS） |
| `@cap/agent-scheduler` | 1,160 | 多租户 Cron 与心跳调度器 | 16B 位掩码 Cron 表达式、FNV-1a 确定性防惊群抖动、错失窗口合并、Interval/OneShot 作业、0B 休眠检查点 | `"CPS1"`：单测 **15.86x**（60 作业：13,928B -> 878B），E2E **8.32x** | `cap/test/testCapAgentScheduler.cp`（356 行，5/5 PASS） |
| `@cap/agent-webhook-sink` | 2,271 | SSRF 安全出站 Webhook 引擎 | 纯 CP SSRF URL 校验（拦截私有网段、`169.254.169.254` 云元数据、混淆 IP 及 IPv6 映射地址）、HMAC-SHA256 防重放签名、事件通配扇出、指数退避/熔断/死信重放 | `"WHK1"`：**16.45x**（40 条死信，节省 **93.92%**） | `cap/test/testCapAgentWebhookSink.cp`（540 行，5/5 PASS） |

### 3.2 安全、零信任、合规与大模型路由层（23,725 行）

| 包名 | 源码行数 | 核心定位 | 核心能力 | Zstd 归档魔数与实测压缩比 | 单元测试文件 |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-rbac-policy` | 3,926 | 多租户层级 RBAC/ABAC 零信任策略与 Agent 最小权限限时委托引擎 | 多租户层级 RBAC（`Owner > Admin > Dev > Viewer`）通配权限匹配、DFS `CyclicRoleInheritance` 环检测与严格跨租户隔离（`DeniedCrossTenant`）、ABAC `PolicyCondition`（`Subject`/`Resource`/`Environment` 域、`ExplicitDeny` 压倒 `Allow`）与可解释 `DecisionTrace`、Agent 最小权限限时委托（`issueDelegatedGrant`/`verifyDelegatedAction` 拦截提权 `PrivilegeEscalationDenied`、子委托深度/TTL 自动截断与 `revokeDelegatedGrant` 级联即时吊销 `DeniedGrantRevoked`）、有效权限解析与 Markdown 运维报告 | `"RBP1"`：**5.12×**（体积节省 **-80.47%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户隐私隔离冷恢复） | `cap/test/testCapAgentRbacPolicy.cp`（789 行，5/5 PASS） |
| `@cap/agent-model-router` | 2,487 | 多租户多区域数据驻留合规大模型路由与级联降级引擎 | 多区域 `DataResidency` 位掩码合规门禁（`US`/`EU`/`CN`/`APAC`/`Local`，全熔断严格 fail-closed 返回 `NoQualifiedModel` 零跨境泄露）、8 位能力掩码筛选（`CAP_TOOL_CALL`/`CAP_JSON_SCHEMA`/`CAP_REASONING`/`CAP_VISION`/`CAP_PROMPT_CACHE`）、4 大路由策略（`BalancedPareto`/`CheapestQualified`/`LowestLatency`/`HighestQuality` 与可定制 `ParetoWeights`）、有序级联降级规划（`routeAndPlanFallback` 含完整 `ExclusionReason` 可审计排除清单）、EMA 延迟追踪（`recordOutcome`）、三态熔断器（`Healthy`/`Degraded`/`CircuitOpen` 含冷却恢复）、租户黑白名单与 Markdown 运维报告 | `"MRT1"`：**6.06×**（体积节省 **-83.52%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户冷恢复） | `cap/test/testCapAgentModelRouter.cp`（792 行，5/5 PASS） |
| `@cap/agent-schema-guard` | 3,842 | 多租户 LLM 结构化输出自愈、递归 JSON Schema 校验与自愈重试引擎 | 确定性脏 LLM 输出提取与自动修复（Markdown 围栏、前后废话、尾逗号、单引号、未引号键、注释、Python 字面量、流式截断自动补齐 `}`/`]` 并经严格 RFC 8259 复验）、递归 JSON Schema 校验（`type`/联合类型、`required`/`properties`/`additionalProperties: false`、`enum`、UTF-8 码点 `minLength`/`maxLength`、`minimum`/`maximum`、`minItems`/`maxItems`）、精确 JSONPath 违例诊断（如 `$.steps[1].action`）与 `renderRepairPrompt` 单轮自愈提示词生成、多租户版本化 `SchemaGuardHub`（`Strict` vs `AutoRepair`）与 Markdown 遥测报表 | `"SCG1"`：**10.78×**（体积节省 **-90.73%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户冷恢复） | `cap/test/testCapAgentSchemaGuard.cp`（506 行，5/5 PASS） |
| `@cap/agent-approval-gate` | 3,345 | 多租户高危动作人工审批门禁与 Quorum 签批工作流引擎 | 线性时间 O(N+M) 通配符策略路由（`AutoAllow`/`AutoDeny`/`RequireApproval` 与安全优先级确定性裁决）、M-of-N Quorum 多人签批（反自批 `SelfApprovalForbidden`/角色鉴权 `ApproverNotAuthorized`/防重投 `DuplicateVote`/单票否决）、一次性常量时间执行授权核销（`apg_grant_<32hex>` 防篡改 `PayloadHashMismatch` 与防重放 `GrantAlreadyConsumed`）、超时扫描与 IM/WebChat Markdown 审批卡片渲染 | `"APG1"`：**8.39x**（体积节省 **88.1%**，双 FNV-1a64 单比特篡改检测，支持审批等待期 0B 休眠恢复） | `cap/test/testCapAgentApprovalGate.cp`（721 行，5/5 PASS） |
| `@cap/agent-guardrail-kit` | 1,771 | 多租户 LLM 输入/输出安全护栏 | 26 条零 FFI 注入/越狱打分规则、支持 Luhn 银行卡校验与 API Key 单向脱敏的可逆 `PiiMaskSession`（`secureZero` 清零）、输出 DLP 与 System Prompt Canary 防泄露 | `"GRD1"`：租户策略与统计归档节省 **62.76%** | `cap/test/testCapAgentGuardrailKit.cp`（424 行，5/5 PASS） |
| `@cap/agent-rate-shield` | 2,526 | 多租户 LLM 上游限流护盾与多 Key 防 429 路由 | u128 定点双维 RPM/TPM 令牌桶（预扣与精确对账退还/超额记账）、BYOK/共享多 Key 池加权故障转移、零 FFI `Retry-After` / `x-ratelimit-*` 复合时长解析与水位校准、AIMD 并发控制、三态熔断器与滑动窗口重试预算 | `"RSH1"`：全量状态归档体积节省 **94.71%**（单测） | `cap/test/testCapAgentRateShield.cp`（656 行，5/5 PASS） |
| `@cap/agent-secrets-broker` | 1,810 | 零信任密钥信封与短期能力令牌 | HKDF-SHA256 按租户域分离派生 DEK、ChaCha20-Poly1305 AEAD 信封加密（`AAD = tenant:name:vN`）、宽限期零停机双版本轮换、短期 HMAC-SHA256 能力令牌与 O(1) 租户级吊销 | `"SEC1"`：36B 双 FNV-1a 自校验零明文密文金库归档 | `cap/test/testCapAgentSecretsBroker.cp`（532 行，5/5 PASS） |
| `@cap/oauth-vault` | 1,355 | 多租户 OAuth2 PKCE 与密文金库 | 严格 RFC 3986 百分号编码、S256 PKCE 生成、主流 Provider 预设、按租户 HKDF-SHA256 + ChaCha20-Poly1305 加密令牌隔离存储 | 内存密文存储（配合 `"AMS1"` 实现冷态休眠） | `cap/test/testCapOAuthVault.cp`（420 行，PASS） |
| `@cap/agent-egress-relay` | 983 | 多租户 BYO-Edge 防封号出口中继 | ChaCha20-Poly1305 AEAD `"CRLY"` 隧道帧加密与防重放、严格租户出口隔离、EWMA 延迟打分、3-strike 熔断与故障切换链 | `"CRLY"` 隧道帧 + `"CRA1"` 审计 Zstd：单测 **3.85x**，E2E **4.35x** | `cap/test/testCapAgentEgressRelay.cp`（375 行，5/5 PASS） |
| `@cap/agent-audit-trail` | 1,680 | 不可篡改 SHA-256 审计链与自动脱敏 | 按租户独立 SHA-256 哈希链与 `TamperDetected` 验签、自动脱敏 `sk-`/`Bearer`/`ghp_`/`AKIA` 凭证防二次泄露、多维查询与 NDJSON 导出 | `"AUD1"`：**4.65x**（100 事件，节省 **78.5%**） | `cap/test/testCapAgentAuditTrail.cp`（521 行，5/5 PASS） |

### 3.3 成本、计费、制品库、工具缓存、记忆、知识图谱、分块与检索层（22,605 行）

| 包名 | 源码行数 | 核心定位 | 核心能力 | Zstd 归档魔数与实测压缩比 | 单元测试文件 |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-memory-graph` | 3,086 | 多租户双时态知识图谱、情景记忆与 GraphRAG 推理引擎 | 严格多租户实体/关系 CRUD 与级联删除、`assertFunctionalFact` 功能性事实冲突自动覆盖（关闭旧边 `valid_until_ms` + 写入 `superseded_by_edge_id` 谱系）与 `as_of_ms` 时间旅行切片查询（`listEntityEdges`/`getFactHistory`）、防环多跳 BFS `traverseNeighborhood`、跨时间片 `findShortestPath` 最短路径推理、Token 预算受控 `renderSubgraphContext` LLM 上下文渲染与 Markdown 运维报告 | `"MGR1"`：**13.5×**（体积节省 **-92.6%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户隐私隔离冷恢复） | `cap/test/testCapAgentMemoryGraph.cp`（694 行，5/5 PASS） |
| `@cap/agent-doc-chunker` | 3,066 | 多租户 CapRead 结构化文档分块、增量去重与防幻觉引用锚点引擎 | 4 种格式感知分块器（`Markdown` 6 级 ATX 标题面包屑+原子围栏代码/表格、`Code` 符号与精确 `line_start..line_end` 行号、`Prose` UTF-8 中文/Emoji 安全滑动重叠、`JsonLines` 严格记录边界）、FNV-1a64 + SHA-256 `diffDocumentChunks` 增量去重（节省 80–95% 嵌入算力）、`verifyCitationQuote` / `verifyCitationQuoteWithHeading` 防幻觉引用核验（`QuoteNotFound`/`HeadingPathMismatch`/`HashMismatch`）与 Markdown 运维报告 | `"DCK1"`：**8.65×**（体积节省 **88.44%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户冷恢复） | `cap/test/testCapAgentDocChunker.cp`（591 行，5/5 PASS） |
| `@cap/agent-artifact-vault` | 2,594 | 多租户 SHA-256 CAS 制品库、流式分片上传、分段读取与预签名令牌引擎 | 64 字符 SHA-256 CAS 跨对象/跨租户去重与引用计数精确记账、Auto RFC 8878 Zstd 智能压缩（不可压缩媒体保持 `Raw`）、多租户硬配额拦截（`TenantQuotaExceeded`）、`immutable` WORM 防删防覆写（`ArtifactImmutable`）、TTL 过期扫描与零引用 `gcUnreferencedBlobs`、乱序安全分片上传（`beginMultipart`/`uploadPart`/`completeMultipart`/`abortMultipart`）、无全量分配 `Raw` 与 `Zstd` `readRange`、常量时间 HMAC-SHA256 预签名令牌与 `secureZero` 密钥轮换及 Markdown 诊断报告 | `"AVT1"`：**~30x**（端到端压缩至 **~3.3%**，节省 **~96.7%**，双 FNV-1a64 单比特篡改检测） | `cap/test/testCapAgentArtifactVault.cp`（688 行，5/5 PASS） |
| `@cap/agent-tool-cache` | 3,408 | 多租户确定性工具调用缓存、Singleflight 合并与硬字节预算 LRU 引擎 | 空白无关 JSON 规范化缓存键（`TenantPrivate` 租户隔离 vs `GlobalReadOnly` 跨租户只读共享）、精确逐条字节记账与硬预算 LRU 驱逐（`EntryTooLarge`/租户+全局双限）、TTL + SWR `StaleHit`（`needs_background_refresh`）、短 TTL `NegativeHit` 拦截 404 风暴、按标签/工具/租户批量失效、Singleflight `beginInFlight`/`completeInFlight`/`failInFlight` N-to-1 并发合并与 Markdown 诊断报表 | `"TLC1"`：**5.55x**（体积节省 **81.98%**，双 FNV-1a64 单比特篡改检测，冷恢复自动跳过过期条目） | `cap/test/testCapAgentToolCache.cp`（758 行，5/5 PASS） |
| `@cap/agent-memory-sync` | 1,907 | 跨平台 Hot/Warm/Cold Zstd 分层内存池 | 跨 Linux/macOS/Windows 应用层 RFC 8878 Zstd 三态分层内存池、优先级 LRU 水位线驱逐、读透明水合、双校验冷归档帧 | `"AMS1"`：综合 **5.75x**（1,000 会话 2.61 MiB -> 470.25 KiB，节省 **82.43%–95.67%** RAM） | `cap/test/testCapAgentMemorySync.cp`（475 行，5/5 PASS） |
| `@cap/agent-context-router` | 1,736 | Prefix/语义缓存与自适应上下文裁剪 | SHA-256 Prefix Cache 复用规划与漂移检测、按 `(tenant_id, model_id)` 隔离的精确+3-gram Jaccard 语义缓存与 TTL/LRU、工具输出头尾截断裁剪 | `"CTX1"`：**11.1x**（20 条缓存，缩减 **91.01%**） | `cap/test/testCapAgentContextRouter.cp`（611 行，5/5 PASS） |
| `@cap/agent-rag-index` | 1,941 | 零外部向量库多租户混合检索 RAG 引擎 | UTF-8 安全分块、Okapi BM25 词法索引、Int8 对称量化向量（**4x** 内存压缩，余弦误差 `< 0.02`）、RRF 混合融合、锁定全局共享只读知识库 | `"RAG1"`：**6.37x**（24 份文档+64维向量，节省 **84.29%**） | `cap/test/testCapAgentRagIndex.cp`（554 行，5/5 PASS） |
| `@cap/usage-ledger` | 1,368 | 128 位 micro-USD Token 计量与预算熔断 | 防溢出 128 位 micro-USD 计费、按租户/模型聚合、滑动窗口与月度配额熔断、RFC 4180 CSV & JSON 账单导出 | Zstd `exportZstdSnapshot`（XXH64）：实测 **>= 5.00x** 结构化账单压缩 | `cap/test/testCapUsageLedger.cp`（393 行，PASS） |
| `@cap/agent-billing-ledger` | 3,499 | 商业化 SaaS 复式微美元计费账本与发票引擎 | 64 位整数微美元计量（`i128` 零漂移四舍五入）、Prompt Cache 90% 折扣 `PricingCatalog`、幂等 `topUp`/`holdEstimate`/`settleHold`/`releaseHold`/`refund`、`LowBalance`/`OverdraftActive`/`CreditExhausted` 预警、FNV-1a64 防篡改流水链、周期 `BillingStatement` 与 Markdown/RFC 8259 JSON 发票 | `"BLG1"`：**6.02x**（体积节省 **83.4%**，双 FNV-1a64 单比特篡改检测） | `cap/test/testCapAgentBillingLedger.cp`（675 行，5/5 PASS） |

### 3.4 编排、持久化工作流、编程、浏览器自动化与治理层（34,335 行）

| 包名 | 源码行数 | 核心定位 | 核心能力 | Zstd 归档魔数与实测压缩比 | 单元测试文件 |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-state-machine` | 3,506 | 多租户持久化执行状态机、Saga 补偿事务与信号/定时器工作流引擎 | 多租户幂等工作流生命周期（`startWorkflow`/`completeWorkflow`/`cancelWorkflow`）、确定性步骤记忆化（`beginStep`/`completeStep`/`failStep` 崩溃重启命中 `ReplayedHit` 零重复执行并拦截 `StepInputMismatch`）、严格 LIFO Saga 补偿事务（`registerCompensation`/`beginSagaRollback`/`completeCompensation`/`failCompensation` 强制 `CompensationOrderViolation` 校验与有界重试）、外部信号挂起与提前到达 FIFO 缓冲（`awaitSignal`/`deliverSignal`）、持久化定时器挂起与批量唤醒（`awaitTimer`/`wakeDueTimers`）、`max_steps` 防死循环上限与 Markdown 运维诊断报表 | `"STM1"`：**5.84×**（体积节省 **-82.88%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户隐私隔离冷恢复） | `cap/test/testCapAgentStateMachine.cp`（699 行，5/5 PASS） |
| `@cap/agent-feature-flags` | 3,206 | 多租户特性开关、渐进式灰度、A/B 实验分桶与毫秒级 Kill-Switch 熔断引擎 | 确定性 FNV-1a64 + SplitMix64 粘性分桶（50/30/20 多变体与 1%->10%->50%->100% 单调零漂移扩量）、严格优先级求值链（`KillSwitchGlobal > KillSwitchTenant > FlagDisabled > Denylist > TenantOverride > TargetingRule > PercentageRollout > DefaultFallback`）、前置特性 DAG 与 DFS `CyclicPrerequisite` 环检测、毫秒级全局/租户/Hub 级紧急熔断（`emergencyKillFlag`/`restoreFlag`/`emergencyKillAll`）、曝光审计与 Markdown 运维报告 | `"FFL1"`：**6.98×**（体积节省 **-85.67%**，36B 双 FNV-1a64 单比特篡改检测，支持全量与单租户冷恢复） | `cap/test/testCapAgentFeatureFlags.cp`（745 行，5/5 PASS） |
| `@cap/agent-browser-kit` | 3,856 | 多租户 CapSurf Browser-Use DOM/AX 压缩、零信任动作策略与会话编排套件 | DOM/无障碍树极致压缩（`[1] <button>`，≥85% Token 缩减，可见性传播剔除 `display:none`/`aria-hidden`/`hidden` 隐藏间接提示词载荷）、零信任 URL SSRF/协议拦截（`169.254.169.254`、`[::ffff:169.254.169.254]`、`file://`、`javascript:`、通配域名黑白名单）、敏感表单字段（`password`/`cvv`/`ssn`/`credit-card`）防越权填充、`ActionLoopDetected` 与 `ActionBudgetExceeded` 防死循环预算保护、多 Tab 与前进/后退导航历史状态机、`resolveElementRef(ref_id)` 反查与 Markdown 运维报告 | `"BRK1"`：**17.05×**（体积节省 **94.14%**，36B 双 FNV-1a64 单比特篡改检测，支持浏览器会话 0B 冷休眠恢复） | `cap/test/testCapAgentBrowserKit.cp`（748 行，5/5 PASS） |
| `@cap/agent-handoff-bus` | 4,261 | 多租户 AI Agent 蜂群交接总线、CAS 共享黑板与加权共识投票引擎 | 能力目录与负载/权重感知交接路由、防环 `hop_chain` 校验（`HandoffCycleDetected`/`MaxHopsExceeded`）、租约生命周期与超时回收（`reclaimExpiredHandoffs`）、`(tenant_id, namespace, key)` 乐观锁 CAS 共享黑板（`VersionConflict`/TTL 清扫/FNV-1a64 历史日志）、`Majority`/`SuperMajority`/`Unanimous`/`WeightedQuorum` 加权共识投票与死锁早停、蜂群摘要 Markdown 渲染 | `"HNB1"`：**5.10x**（体积节省 **80.4%**，双 FNV-1a64 单比特篡改检测，支持蜂群 0B 休眠恢复） | `cap/test/testCapAgentHandoffBus.cp`（686 行，5/5 PASS） |
| `@cap/harness-orchestrator` | 1,972 | 多租户 DAG/Critique/Verify 编排引擎 | DAG 拓扑与实时环检测、并行 Fan-Out 派发、Critique 评审闭环与超限 HITL 自动升级、步数/Token/成本硬预算熔断、断点续跑检查点 | `"HRN1"`：**4.90x**（体积节省 **79.6%**） | `cap/test/testCapHarnessOrchestrator.cp`（780 行，5/5 PASS） |
| `@cap/code-workspace` | 1,784 | 多租户编程沙箱与 RepoMap 引擎 | `TenantPathJail` 路径穿越与敏感文件防线、租户文件/字节配额隔离、Unified Diff / `SEARCH-REPLACE` 原子回滚补丁、零 FFI 多语言 RepoMap 符号提取 | `"CWK1"`：单测 **6.56x**，E2E **6.12x** | `cap/test/testCapCodeWorkspace.cp`（492 行，5/5 PASS） |
| `@cap/code-session` | 1,745 | 多租户会话树、LSP 缓存与多模型路由 | 树状会话 `fork`/`rewind` 与预算上下文裁剪、按内容 hash 自动失效的 LSP 诊断缓存、多 Provider 统一路由与 3-strike 熔断降级 | `"CSN1"`：单测 **5.43x**，E2E **4.29x** | `cap/test/testCapCodeSession.cp`（593 行，5/5 PASS） |
| `@cap/agent-mcp-hub` | 2,235 | 多租户 MCP 工具治理与 Schema 中心 | 全局共享只读 MCP Schema 池（供 1,000+ 租户零拷贝引用）、三级风险/HITL/限流门禁、标准 JSON-RPC 2.0 `tools/list`/`tools/call` 编解码 | `"MCP1"`：**14.59x**（节省 **93.15%**） | `cap/test/testCapAgentMcpHub.cp`（591 行，5/5 PASS） |
| `@cap/agent-prompt-registry` | 1,748 | 提示词版本库与确定性 A/B 灰度引擎 | 全局只读基座共享池、租户不可变 SHA-256 版本链与回滚、带边界符防注入安全变量插值、FNV-1a 确定性 A/B 灰度分流与实验统计 | `"PRM1"`：**3.13x** | `cap/test/testCapAgentPromptRegistry.cp`（378 行，5/5 PASS） |
| `@cap/agent-skill-sandbox` | 1,530 | 多租户技能插件能力沙箱 | 全局只读技能目录、最小权限交集与通配域名白名单校验、Kahn 确定性拓扑依赖与环检测 | `"SKL1"`：**6.34x**（节省 **84.2%**） | `cap/test/testCapAgentSkillSandbox.cp`（532 行，5/5 PASS） |
| `@cap/agent-eval-suite` | 2,158 | 多租户 Agent 评测与 Pass@k 发布门禁 | 全局/租户基准集、6 类确定性断言与工具序列匹配、对数空间无偏 `Pass@k` 估计器、`Pass`/`Warn`/`BlockRelease` 回归门禁、Markdown Scorecard | `"EVL1"`：**8.30x**（90 条 trial，节省 **87.95%**） | `cap/test/testCapAgentEvalSuite.cp`（800 行，5/5 PASS） |
| `@cap/agent-session-replay` | 3,022 | 多租户确定性飞行黑匣子、时间旅行排障与轨迹 Diff 引擎 | 9 类事件录制与链式 FNV-1a64 防篡改校验、`ReplayCursor` 时间旅行（`seekTo`/`stepBackward`/`snapshotState`）、`forkFromStep` 分叉演化、`DeterministicStub`（`Strict`/`RelaxedByName`）零网络工具回放、DP LCS `diffTrajectories` 与 Markdown 报告渲染 | `"SRP1"`：飞行归档体积压缩率 **84.0%**（E2E 实测 **84.1%**：6,213B -> 987B） | `cap/test/testCapAgentSessionReplay.cp`（658 行，5/5 PASS） |
| `@cap/agent-telemetry-hub` | 1,809 | 多租户 OTLP Trace/SLA 告警引擎 | 有界环形分布式 Trace/Span 树、纯 CP 原地堆排序精确 P50/P95/P99 分位数、全局/租户 SLA 告警规则、OTLP/JSON 导出 | `"TEL1"`：100 Span 实测节省 **82.24%** | `cap/test/testCapAgentTelemetryHub.cp`（653 行，5/5 PASS） |
| `@cap/agent-tenant-quota` | 1,503 | 多租户 5 维硬配额总控闸门 | 并发槽位租约（带僵尸回收）、60s RPM、热/温内存与存储配额、UTC 跨天日预算、集群过载 `Enterprise > Pro > Free` 分级保护 | `"QTA1"`：**7.03x**（50 租户，缩减 **85.78%**） | `cap/test/testCapAgentTenantQuota.cp`（494 行，5/5 PASS） |

**总计**：**40 个基础设施与门面 SDK 包** | **97,016 行**生产源码 | **23,947 行**独立单元测试 | **100% 纯 CP、零 FFI、零 GC**。

---

## 4. 28 大端到端零泄漏 E2E 集成验收矩阵

以下每一个 E2E 套件均在**单一 `std.heap.DebugAllocator(.{})`** 实例下串联 4–10 个核心 `@cap/*` 包，完整验证业务逻辑与跨实例 Zstd 休眠唤醒闭环，并在退出前严格断言 `gpa.deinit() == .ok`（**0 bytes leaked**）。

### 4.1 28 大平台核心与旗舰压轴 E2E 闭环验收矩阵

| 序号 | E2E 套件与行数 | 串联核心包 | 实弹验收端到端闭环 | 实测结果与 `DebugAllocator` 验证命令 |
| :-: | :--- | :--- | :--- | :--- |
| **1** | `testCapMultiTenantAgentE2E.cp`（911 行） | `agent-gateway`, `oauth-vault`, `agent-egress-relay`, `agent-scheduler`, `usage-ledger` | 入站 HMAC 验签/限流/DLQ -> OAuth 租户凭证隔离 -> BYO-Edge `"CRLY"` 加密隧道与 3-strike 故障切换 -> Cron 心跳与 Zstd 休眠 -> Token 计费与预算拦截（DLQ **20.22x**、Audit **4.35x**、Scheduler **8.32x**） | **4/4 PASS**（1,030ms，**0B leaked**） `cap test -m cap/test/testCapMultiTenantAgentE2E.cp` |
| **2** | `testCapAgentGovernanceE2E.cp`（783 行） | `agent-mcp-hub`, `agent-audit-trail`, `harness-orchestrator`, `agent-memory-sync`, `usage-ledger` | MCP 三级风险/HITL 门禁 -> 自动脱敏 SHA-256 审计链 -> 预算/HITL 联动 -> `"MCP1"`/`"AUD1"`/`"AMS1"` 跨实例休眠唤醒验签 | **3/3 PASS**（1,116ms，**0B leaked**） `cap test -m cap/test/testCapAgentGovernanceE2E.cp` |
| **3** | `testCapAgentPlatformReleaseGateE2E.cp`（1,024 行） | `agent-eval-suite`, `agent-prompt-registry`, `agent-audit-trail`, `agent-memory-sync` | Canary 在线 `Pass@k` 评测 -> `BlockRelease` 判定自动触发 Prompt 回滚 -> 脱敏 SHA-256 审计落盘 -> `"EVL1"`/`"PRM1"`/`"AUD1"` 跨实例恢复 | **3/3 PASS**（1,326ms，**0B leaked**） `cap test -m cap/test/testCapAgentPlatformReleaseGateE2E.cp` |
| **4** | `testCapAgentCostOptimizationE2E.cp`（696 行） | `agent-context-router`, `usage-ledger`, `agent-memory-sync`, `agent-audit-trail` | 长上下文工具输出裁剪 -> Prefix Cache 对齐 -> 精确/3-gram 语义缓存省钱 -> 跨租户隔离 -> `"CTX1"`/`"AUD1"` 三态休眠跨实例续命中 | **3/3 PASS**（1,282ms，**0B leaked**） `cap test -m cap/test/testCapAgentCostOptimizationE2E.cp` |
| **5** | `testCapAgentRagContextE2E.cp`（1,023 行） | `agent-rag-index`, `agent-context-router`, `agent-memory-sync`, `agent-audit-trail` | 全局只读+租户私有库 BM25/Int8 RRF 混合召回 -> 自适应上下文裁剪 -> Prefix/语义缓存命中 -> 双隔离脱敏审计 -> `"RAG1"`/`"CTX1"`/`"AUD1"` 无损恢复 | **3/3 PASS**（2,580ms，**0B leaked**） `cap test -m cap/test/testCapAgentRagContextE2E.cp` |
| **6** | `testCapAgentPlatformTelemetryE2E.cp`（920 行） | `agent-telemetry-hub`, `agent-gateway`, `agent-rag-index`, `agent-context-router`, `agent-memory-sync`, `usage-ledger` | Gateway -> RAG -> ContextRouter -> LLM 分布式 Trace 树重建与 OTLP/JSON 导出 -> 精确 P50/P95/P99 与 `Warning`/`Critical` 告警对账 -> `"TEL1"`/`"AMS1"` 恢复 | **3/3 PASS**（1,206ms，**0B leaked**） `cap test -m cap/test/testCapAgentPlatformTelemetryE2E.cp` |
| **7** | `testCapAgentQuotaMemoryTelemetryE2E.cp`（781 行） | `agent-tenant-quota`, `agent-memory-sync`, `agent-telemetry-hub`, `agent-audit-trail` | 内存满载拦截 -> Zstd Hot->Warm 压缩释放 **95.67% RAM** -> 重新准入 -> 集群过载 `Enterprise > Pro > Free` 分级泄流 + 僵尸租约回收 -> `"QTA1"`/`"TEL1"`/`"AUD1"` 恢复 | **3/3 PASS**（1,397ms，**0B leaked**） `cap test -m cap/test/testCapAgentQuotaMemoryTelemetryE2E.cp` |
| **8** | `testCapAgentAlertWebhookE2E.cp`（972 行） | `agent-telemetry-hub`, `agent-webhook-sink`, `agent-audit-trail`, `agent-memory-sync` | SLA `Critical` 告警通配扇出 -> HMAC-SHA256 签名与验签 -> 云元数据（`169.254.169.254`）与 IPv6 SSRF 拦截审计 -> 指数退避/熔断/死信重放 -> `"WHK1"`/`"AUD1"` 恢复 | **3/3 PASS**（1,259ms，**0B leaked**） `cap test -m cap/test/testCapAgentAlertWebhookE2E.cp` |
| **9** | `testCapAgentZeroTrustE2E.cp`（901 行）+ `testCapAgentGuardrailPipelineE2E.cp`（809 行） | `agent-secrets-broker`, `agent-guardrail-kit`, `agent-egress-relay`, `agent-webhook-sink`, `agent-prompt-registry`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | **零信任密钥与安全护栏双闭环**：(a) 短期能力令牌持证解封 -> `"CRLY"` 隧道 + 零停机双版本轮换 + O(1) 吊销 + 零明文 `"SEC1"` 恢复；(b) 可逆 PII 脱敏/还原 + API Key 单向保护 + 注入/Canary 拦截告警 -> `"GRD1"`/`"AUD1"` 恢复 | **3/3 PASS**（1,224ms）与 **3/3 PASS**（1,235ms，**0B leaked**） `cap test -m cap/test/testCapAgentZeroTrustE2E.cp` 与 `cap test -m cap/test/testCapAgentGuardrailPipelineE2E.cp` |
| **10** | `testCapAgentRateShieldE2E.cp`（920 行） | `agent-rate-shield`, `agent-tenant-quota`, `agent-egress-relay`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | 配额准入 -> BYOK/共享多 Key 池 TPM 预扣 -> `"CRLY"` AEAD 出站中继 -> 精确 Token 对账与 OTLP 导出；HTTP 429 突发（`Retry-After` + `1m30s`）-> 自动冷却故障转移 + AIMD 并发收缩 + 熔断/重试预算防风暴 + 脱敏 SHA-256 审计链；`"RSH1"`/`"QTA1"`/`"AUD1"` 冷休眠与跨实例零损续跑 | **3/3 PASS**（1,132ms，**0B leaked**） `cap test -m cap/test/testCapAgentRateShieldE2E.cp` |
| **11** | `testCapAgentReplayEvalE2E.cp`（980 行） | `agent-session-replay`, `agent-eval-suite`, `agent-guardrail-kit`, `agent-prompt-registry`, `agent-telemetry-hub`, `agent-memory-sync` | `PromptRegistry` v1 基线 vs v2 候选 + `GuardrailHub` Canary 拦截 + `FlightRecorder` -> `diffTrajectories` 与 `renderDiffMarkdown` 定位首次分叉与成本/延迟漂移 -> `EvalSuiteHub` `Pass@k` `BlockRelease` 门禁与自动回滚；`ReplayCursor`（`seekTo`/`stepBackward`）+ `forkFromStep` + `DeterministicStub`（`Strict`/`RelaxedByName`）+ `TelemetryHub` OTLP/JSON；`"SRP1"`（压缩率 **84.1%**）+ `"EVL1"` 经 `"AMS1"` 冷休眠、跨租户隔离与 `verifySessionChain` 无损恢复 | **3/3 PASS**（1,690ms，**0B leaked**） `cap test -m cap/test/testCapAgentReplayEvalE2E.cp` |
| **12** | `testCapAgentCommercialBillingE2E.cp`（1,037 行） | `agent-billing-ledger`, `agent-context-router`, `agent-rate-shield`, `agent-tenant-quota`, `agent-webhook-sink`, `agent-audit-trail`, `agent-memory-sync` | 多租户幂等 `topUp` -> `TenantQuotaHub` 准入 -> `PrefixCachePlanner` 90% 缓存输入折扣 -> `holdEstimate` + `RateShieldHub.acquire` -> `settleHold` 精确微美元结算与缓存节省统计 -> `generateStatement` + Markdown/JSON 发票；`LowBalance`/`OverdraftActive`/`CreditExhausted` 预警 -> 抗 SSRF HMAC-SHA256 `WebhookSinkHub` + SHA-256 `AuditTrailHub` + 部分退款 `refund` 与流水链校验；`"BLG1"` + `"QTA1"` + `"RSH1"` + `"AUD1"` 经 `"AMS1"` 冷休眠、跨租户隔离与单比特 `ChecksumMismatch` 篡改检测 | **3/3 PASS**（1,375ms，**0B leaked**） `cap test -m cap/test/testCapAgentCommercialBillingE2E.cp` |
| **13** | `testCapClawOmnichannelE2E.cp`（1,188 行） | `agent-channel-router`, `agent-guardrail-kit`, `agent-billing-ledger`, `agent-rate-shield`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | 多租户 Telegram/Discord 入站 -> `Pairing` 配对码签发核销与跨租户隔离 -> `GuardrailHub` 可逆 PII 脱敏与注入防护 -> `holdEstimate` + `RateShieldHub.acquire` -> `FlightRecorder` 飞行录制 -> UTF-8 中文 + Markdown ``` 围栏感知智能分块（Discord 2000B / Telegram 4096B）-> `enqueueChunkedOutbound` + `pollDueDeliveries` + `ackDelivery` + 精确微美元 `settleHold`；`/reset` 会话轮转 + 滑动窗口 `DuplicateMessage` 拦截 + 指数退避入死信箱 -> `listDeadLetters` + `replayDeadLetter` 恢复 + SHA-256 `AuditTrailHub` 自动脱敏留痕；`"CHR1"` + `"BLG1"` + `"SRP1"` + `"AUD1"` 经 `"AMS1"` 冷休眠、跨租户拦截与单比特 `ChecksumMismatch` 篡改检测 | **3/3 PASS**（12,475ms，**0B leaked**） `cap test -m cap/test/testCapClawOmnichannelE2E.cp` |
| **14** | `testCapClawProactiveCronE2E.cp`（1,132 行） | `agent-cron-scheduler`, `agent-channel-router`, `agent-billing-ledger`, `agent-rate-shield`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | 多租户 `0 9 * * *` 晨报定时任务注册（确定性防惊群抖动打散）-> `pollDueRuns` 获取排他执行租约 -> `BillingLedgerHub.holdEstimate` + `RateShieldHub.acquire` -> `ChannelRouterHub.enqueueChunkedOutbound`（Telegram/Discord 主动推送）+ `pollDueDeliveries`/`ackDelivery` -> `completeRun` + `settleHold` + `TelemetryHub` 延迟 Span 与 OTLP/JSON 导出；节点离线恢复 `CoalesceOne` 合并补发 + `reclaimExpiredLeases` 租约超时自动回收 + 连续失败触发 `CircuitOpen` 熔断入 DLQ -> `listDeadLetters` + `replayDeadLetter` 恢复执行成功 + SHA-256 `AuditTrailHub` 自动脱敏留痕；`"CRN1"` + `"CHR1"` + `"BLG1"` + `"AUD1"` 经 `"AMS1"` 冷休眠、跨租户拦截与单比特 `ChecksumMismatch` 篡改检测 | **3/3 PASS**（1,359ms，**0B leaked**） `cap test -m cap/test/testCapClawProactiveCronE2E.cp` |
| **15** | `testCapAgentApprovalPipelineE2E.cp`（1,060 行） | `agent-approval-gate`, `agent-channel-router`, `agent-guardrail-kit`, `code-workspace`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | CapCode 高危补丁/发布 -> `GuardrailHub` 注入拦截与放行 -> `ApprovalGateHub.evaluateAction` 命中 `RequireApproval`（2-of-3 Quorum）-> `submitApproval` + `renderTicketCardMarkdown` -> `ChannelRouterHub.enqueueChunkedOutbound` 推送 Slack/Telegram -> 拦截 `SelfApprovalForbidden`/`ApproverNotAuthorized`/`DuplicateVote` 后由 2 位授权审批人签批 -> `consumeExecutionGrant`（拦截 `PayloadHashMismatch` 与 `GrantAlreadyConsumed` 重放）-> `CodeWorkspaceHub` PathJail 应用补丁 + `FlightRecorder` 轨迹链；`rm -rf /` `AutoDeny` + 高危资金操作单票否决 + `expireDueTickets` 超时清理 + `AuditTrailHub` SHA-256 自动脱敏审计链；1/2 票等待期 `"APG1"` + `"CHR1"` + `"SRP1"` + `"AUD1"` 经 `"AMS1"` 0B 冷休眠、跨租户隔离与单比特 `ChecksumMismatch` 篡改检测 -> 冷恢复后第 2 位审批人投出终票并成功核销执行授权 | **3/3 PASS**（1,422ms，**0B leaked**） `cap test -m cap/test/testCapAgentApprovalPipelineE2E.cp` |
| **16** | `testCapSwarmCollaborationE2E.cp`（1,303 行） | `agent-handoff-bus`, `harness-orchestrator`, `agent-approval-gate`, `code-workspace`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | 4 角色编程蜂群（`Planner -> Coder -> Reviewer -> SecurityAuditor`）经 `HandoffBusHub` 按能力交接路由 + `HarnessOrchestrator` DAG + `Blackboard` CAS 共享设计稿与补丁（`VersionConflict` 冲突拦截与重试写入）+ 加权 `SuperMajority` 共识投票（`SecurityAuditor` 权重=2 投出决定票）-> `ApprovalGateHub` 签发执行令牌 -> `CodeWorkspaceHub` PathJail 应用补丁 + `FlightRecorder` 轨迹链；蜂群安全护栏：`A -> B -> A` `HandoffCycleDetected` + `MaxHopsExceeded` 拦截 + `reclaimExpiredHandoffs` 租约超时回收释放并发槽位 + `Unanimous` `Deadlocked` 死锁早停 + `AuditTrailHub` SHA-256 自动脱敏审计链；多租户 `"HNB1"` + `"HRN1"` + `"APG1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷休眠 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 篡改检测 -> 冷恢复至全新实例验证能力目录/在途交接/黑板版本/共识票数/审计链 100% 无损一致 | **3/3 PASS**（1,536ms，**0B leaked**） `cap test -m cap/test/testCapSwarmCollaborationE2E.cp` |
| **17** | `testCapAgentToolCacheE2E.cp`（1,046 行） | `agent-tool-cache`, `agent-mcp-hub`, `agent-context-router`, `agent-billing-ledger`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | 多租户 `McpHub` Schema 校验与授权 + `PrefixCachePlanner` 前缀复用 -> `ToolCacheEngine` Singleflight 5 合 1 合并（1 位 `Leader` + 4 位 `CoalescedWaiter`，节省 4 倍上游延迟与调用费用）-> `GlobalReadOnly` 跨租户共享命中与 `TenantPrivate` 严格隔离 -> `BillingLedgerHub` 实耗 vs 缓存零成本计量 + `TelemetryHub` 延迟 Span 与 OTLP/JSON 导出；硬字节预算 LRU 精准驱逐 + SWR 窗口 `StaleHit`（`needs_background_refresh = true`）+ 短 TTL `NegativeHit` 拦截 404 风暴 + `invalidateTag("repo:cp")` 批量失效 + `AuditTrailHub` SHA-256 防篡改留痕；多租户 `"TLC1"` + `"MCP1"` + `"BLG1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷休眠 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 篡改检测 -> 冷恢复至全新实例验证热缓存预热命中与账本/审计链 100% 无损一致 | **3/3 PASS**（1,370ms，**0B leaked**） `cap test -m cap/test/testCapAgentToolCacheE2E.cp` |
| **18** | `testCapAgentArtifactPipelineE2E.cp`（1,073 行） | `agent-artifact-vault`, `code-workspace`, `agent-channel-router`, `agent-secrets-broker`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | CapCode 补丁产物（`CodeWorkspaceHub`）与 CapSurf 乱序分片报告（`beginMultipart`/`uploadPart`/`completeMultipart`）-> SHA-256 CAS 跨对象去重与 Auto Zstd 压缩 -> 经 `SecretsBroker` 信封派生签名密钥 -> `signAccessToken` + `ChannelRouterHub.enqueueChunkedOutbound` 推送下载链接至 Telegram/Slack -> `getArtifactWithToken` + `readRange` 分段读取校验 + `BillingLedgerHub` 精确计量；安全与生命周期治理：`TenantQuotaExceeded` 硬配额拦截 + `ArtifactImmutable` WORM 防删保护 + `InvalidTokenSignature`/`TokenExpired`/`TokenTenantMismatch` 拒签 + `rotateSigningSecret` 旧令牌失效 + `sweepExpired` & `gcUnreferencedBlobs` 精确回收 + `AuditTrailHub` 自动脱敏 SHA-256 留痕；多租户 `"AVT1"` + `"CWK1"` + `"BLG1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷休眠 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 篡改检测 -> 冷恢复至全新实例验证 `getArtifact`/`readRange`、CAS 引用计数与账本/审计链 100% 无损一致 | **3/3 PASS**（1,080ms，**0B leaked**） `cap test -m cap/test/testCapAgentArtifactPipelineE2E.cp` |
| **19** | `testCapAgentPlatform30PkgCapstoneE2E.cp`（1,402 行） | 10 包旗舰压轴联合（`agent-channel-router`, `agent-guardrail-kit`, `agent-tenant-quota`, `agent-billing-ledger`, `agent-rate-shield`, `agent-tool-cache`, `agent-approval-gate`, `agent-artifact-vault`, `agent-audit-trail`, `agent-memory-sync` + `agent-cron-scheduler`, `agent-handoff-bus`） | **旗舰压轴验收与实机性能压测套件**（完整基准报告见 [AGENT_PLATFORM_BENCHMARK_zh.md](./AGENT_PLATFORM_BENCHMARK_zh.md)）：(1) 10 包统一企业级 FinOps 请求全链路耗时 **7.22ms**；(2) 50 租户 10-Magic RFC 8878 Zstd 冷归档（**266,097 B -> 71,032 B**，**3.74x**，**1,420 B/租户** -> **每 1 GB 内存可休眠 756,156 个租户**，冷导出 **1.42ms/租户**，跨实例无损冷恢复 **1.61ms/租户**）；(3) 6 重零信任安全边界回归（`TokenTenantMismatch`/`TenantMismatch` 跨租户拦截、提示词注入与 Canary 防泄露、4 引擎单比特 `ChecksumMismatch` 篡改检测、反自批/防重放、HMAC 伪造与密钥轮换）耗时 **3.96ms** | **3/3 PASS**（2,411ms，**0B leaked**） `cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp` |
| **20** | `testCapSurfBrowserUseE2E.cp`（1,354 行） | `agent-browser-kit`, `agent-guardrail-kit`, `agent-approval-gate`, `agent-artifact-vault`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | CapSurf Browser-Use 全栈闭环：`BrowserSessionHub` 导航 `https://docs.capdux.org` -> `ingestDomSnapshot` 压缩 AX 树（验证 ≥85% 压缩并剔除 `display:none` 隐藏指令载荷）-> `GuardrailHub` 二次核验 -> `resolveElementRef` & `executeAction` -> `ArtifactVault` 存证与 `signAccessToken` 下载 -> `BillingLedgerHub` 精确计量 -> `AuditTrailHub` 自动脱敏 SHA-256 审计链；零信任安全校验：SSRF/危险协议拦截（`169.254.169.254`、`[::ffff:169.254.169.254]`、`file:///etc/passwd`、`javascript:alert(1)`）+ 敏感表单（`password`/`cvv`）触发 `ApprovalGateHub` 2-of-2 HITL 签批核销 + `ActionLoopDetected` 与 `ActionBudgetExceeded` 防死循环预算保护；多租户 `"BRK1"` + `"AVT1"` + `"APG1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户 `TenantMismatch` 隔离与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证 Tab/导航历史/元素编号/制品/审批/审计链 100% 无损续跑 | **3/3 PASS**（2,266ms，**0B leaked**） `cap test -m cap/test/testCapSurfBrowserUseE2E.cp` |
| **21** | `testCapReadGroundedRagE2E.cp`（1,214 行） | `agent-doc-chunker`, `agent-rag-index`, `agent-context-router`, `agent-artifact-vault`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | CapRead 可验证知识库 RAG 全栈闭环：Markdown/Code 存入 `ArtifactVault` -> `DocChunkerHub.ingestDocument`（保留多级标题面包屑与精确源码行号）-> `RagIndexHub` BM25 + Int8 向量 RRF 混合检索 -> `ContextRouter` 前缀缓存复用与精确命中 -> `verifyCitationQuoteWithHeading` 核验真实引用通过并拦截伪造/错位引用（`QuoteNotFound`/`HeadingPathMismatch`）-> `BillingLedgerHub` 精确计量；5 节文档仅改 1 节 -> `diffDocumentChunks` 复用 80% 未变块并在 `BillingLedgerHub` 实证节省 **80.00%**（`8000 bps`）嵌入费用 -> 同步刷新 `RagIndexHub` 与 `AuditTrailHub` SHA-256 知识审计链；多租户 `"DCK1"` + `"RAG1"` + `"AVT1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证分块检索、防幻觉引用核验与审计链 100% 无损续跑 | **3/3 PASS**（1,503ms，**0B leaked**） `cap test -m cap/test/testCapReadGroundedRagE2E.cp` |
| **22** | `testCapAgentSchemaGuardE2E.cp`（955 行） | `agent-schema-guard`, `agent-mcp-hub`, `agent-guardrail-kit`, `agent-session-replay`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | LLM 结构化输出自愈与工具安全全栈闭环：脏 LLM 输出（Markdown 围栏 + 前后废话 + 尾逗号 + 单引号 + 截断缺 `}`）-> `SchemaGuardHub.guardOutput`（`AutoRepair`）修复为严格 RFC 8259 JSON 并通过 v1 工具 Schema 强校验 -> `GuardrailHub` 输出安全与 Canary 拦截扫描 -> `McpHub` 路由授权 -> `FlightRecorder` 飞行录制 + `BillingLedgerHub` 精确微美元计量；语义违例（`$.steps[1].action` 枚举越界 + 缺少必填字段 `$.plan_id`）-> `Strict` 拦截 + `renderRepairPrompt` 自愈重试提示词 -> 单轮 LLM 自愈重试通过 + `AuditTrailHub` SHA-256 防篡改审计留痕；多租户 `"SCG1"` + `"MCP1"` + `"SRP1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户 `TenantMismatch` 隔离与单比特 `ChecksumMismatch` 篡改检测 -> 冷恢复至全新实例验证版本化 Schema、飞行记录链与审计链 100% 无损续跑 | **3/3 PASS**（1,406ms，**0B leaked**） `cap test -m cap/test/testCapAgentSchemaGuardE2E.cp` |
| **23** | `testCapAgentCanaryRolloutE2E.cp`（1,195 行） | `agent-feature-flags`, `agent-prompt-registry`, `agent-eval-suite`, `agent-telemetry-hub`, `agent-webhook-sink`, `agent-audit-trail`, `agent-memory-sync` | 多租户灰度发布、Kill-Switch 熔断与 A/B 实验治理全栈闭环：`PromptRegistry` v1 vs v2 经 `FeatureFlagEngine` 1% -> 50% 单调零漂移粘性分桶分发 -> `TelemetryHub` 按变体采集延迟与错误率 SLA -> `EvalSuiteHub` `Pass@k` 回归门禁（`BlockRelease`）；候选变体劣化触发 `emergencyKillFlag` 毫秒级全量熔断回退至安全默认变体 `v1_control` + `PromptRegistry` 回滚 + 抗 SSRF HMAC-SHA256 `WebhookSinkHub` 事故告警（拦截 `169.254.169.254` 与 `[::ffff:127.0.0.1]`）+ `AuditTrailHub` SHA-256 自动脱敏治理留痕；多租户 `"FFL1"` + `"PRM1"` + `"EVL1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户 `TenantMismatch` 隔离与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证熔断状态、租户覆写、Prompt 版本、评测与审计链 100% 无损续跑 | **3/3 PASS**（1,555ms，**0B leaked**） `cap test -m cap/test/testCapAgentCanaryRolloutE2E.cp` |
| **24** | `testCapAgentEventBusE2E.cp`（1,055 行） | `agent-event-bus`, `agent-cron-scheduler`, `agent-billing-ledger`, `agent-webhook-sink`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | 事件驱动多租户 Agent 总线与背压重放全栈闭环：`CronSchedulerHub` 触发定时任务 -> 向 `EventBusHub` 发布 `cron.job.fired` 与 `billing.usage.settled` -> 3 个独立消费组（`billing_sink` `billing.#`、`webhook_sink` `*.job.*`、`telemetry_sink` `#`）按各自游标独立消费 -> 驱动 `BillingLedgerHub` + 抗 SSRF HMAC-SHA256 `WebhookSinkHub` + `TelemetryHub` OTLP/JSON 导出 -> `compactAcknowledged` 安全截断释放已确认日志；`TenantQueueFull` 背压上限保护 + `idempotency_key` 幂等去重 + `nackToDlq`/`replayDeadLetter` 死信恢复 + `seekGroupOffset` 历史重放 + `AuditTrailHub` SHA-256 自动脱敏留痕；多租户 `"EVB1"` + `"CRN1"` + `"BLG1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证消费组游标、DLQ、定时任务、账本与审计链 100% 无损续跑 | **3/3 PASS**（1,623ms，**0B leaked**） `cap test -m cap/test/testCapAgentEventBusE2E.cp` |
| **25** | `testCapAgentModelRouterE2E.cp`（1,162 行） | `agent-model-router`, `agent-feature-flags`, `agent-rate-shield`, `agent-billing-ledger`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | 多区域数据驻留合规大模型路由与级联降级全栈闭环：`FeatureFlagEngine` 灰度选择路由策略（`BalancedPareto` vs `CheapestQualified`）-> `ModelRouter.routeAndPlanFallback` 按 `CAP_TOOL_CALL \| CAP_JSON_SCHEMA` 与 `EU` GDPR 驻留约束择优并产出有序降级链 -> `BillingLedgerHub.holdEstimate` + `RateShieldHub.acquire` -> `recordOutcome` 更新 EMA 延迟 + `TelemetryHub` OTLP/JSON 导出 + `settleHold` 精确微美元结算；主 EU 模型连续失败触发 `CircuitOpen` -> 自动级联切换至次选 EU 模型（验证非 EU 美国模型即使在故障期间仍严格 `ResidencyViolation` 排除，且全部合规模型熔断时精准 fail-closed 返回 `NoQualifiedModel` 零越界）+ `AuditTrailHub` SHA-256 自动脱敏合规审计留痕；多租户 `"MRT1"` + `"RSH1"` + `"BLG1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证模型健康态/EMA/驻留策略/限流/账本/审计链 100% 无损续跑 | **3/3 PASS**（1,474ms，**0B leaked**） `cap test -m cap/test/testCapAgentModelRouterE2E.cp` |
| **26** | `testCapAgentZeroTrustRbacE2E.cp`（1,272 行） | `agent-rbac-policy`, `agent-approval-gate`, `agent-secrets-broker`, `agent-mcp-hub`, `agent-guardrail-kit`, `agent-audit-trail`, `agent-memory-sync` | 企业级零信任 RBAC/ABAC 与最小权限委托全栈闭环：人类 `Dev` 主体向编程 Agent 签发严格子集 5 分钟限时委托（`workspace:read` + `tool:run_tests`）-> `verifyDelegatedAction` 放行 -> `SecretsBroker` 签发受限作用域令牌并拦截 `InsufficientScope` -> `McpHub` 工具调用授权 -> `GuardrailHub` 输出安全与 Canary 防泄露核验 -> `AuditTrailHub` SHA-256 自动脱敏防篡改留痕；零信任边界防线：拦截 `prod:deploy` 提权委托（`PrivilegeEscalationDenied`）+ ABAC `ExplicitDeny`（`off_hours == "true"`）压倒角色 `Allow` + `revokeDelegatedGrant` 级联吊销子委托（`DeniedGrantRevoked`）+ 高危动作升级至 `ApprovalGateHub` 2-of-2 Quorum 签批与一次性授权核销；多租户 `"RBP1"` + `"APG1"` + `"MCP1"` + `"AUD1"` 经 `TieredMemoryPool`（`"AMS1"`）冷归档 -> 跨租户隔离拦截与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证 4 级角色继承、ABAC 规则、委托/吊销态、待审单续批与审计链 100% 无损续跑 | **3/3 PASS**（1,462ms，**0B leaked**） `cap test -m cap/test/testCapAgentZeroTrustRbacE2E.cp` |
| **27** | `testCapAgentDurableSagaE2E.cp`（1,379 行） | `agent-state-machine`, `agent-billing-ledger`, `agent-approval-gate`, `agent-event-bus`, `agent-cron-scheduler`, `agent-audit-trail`, `agent-memory-sync` | 多租户持久化 Saga 长程工作流、人工审批、预授权计费与冷休眠全栈闭环：`CronSchedulerHub` 发布窗口触发 `startWorkflow` -> Step 1 `BillingLedgerHub.holdEstimate` + `registerCompensation` -> Step 2 `awaitSignal("human_approval")` 经 `ApprovalGateHub` 2-of-2 Quorum 审批后由 `deliverSignal` 唤醒 -> 模拟节点重启重跑 `beginStep` 命中 `ReplayedHit`（0ms 零重复扣费并拦截 `StepInputMismatch`）-> `settleHold` 结算并经 `EventBusHub` 发布 `workflow.completed`；Step 3 部署失败 -> `beginSagaRollback` 严格 LIFO 逆序执行补偿（`comp-2` -> `comp-1`，拦截 `CompensationOrderViolation`、瞬态重试与 `releaseHold` 释放预授权）收敛至 `Compensated` + 发布 `saga.compensated` + `AuditTrailHub` SHA-256 自动脱敏留痕；`SuspendedSignal` 与 `SuspendedTimer` 挂起态 `"STM1"` + `"BLG1"` + `"APG1"` + `"AUD1"` 经 `TieredMemoryPool` 导出 `"AMS1"` 冷帧 -> 跨租户 `TenantMismatch` 拦截与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例后通过 `wakeDueTimers` 与终票 `deliverSignal` 唤醒无损结算完结 | **3/3 PASS**（1,683ms，**0B leaked**） `cap test -m cap/test/testCapAgentDurableSagaE2E.cp` |
| **28** | `testCapAgentMemoryGraphE2E.cp`（1,162 行） | `agent-memory-graph`, `agent-rag-index`, `agent-doc-chunker`, `agent-context-router`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | 7 包串联混合知识图谱 + 向量 RAG + 双时态记忆收官全栈闭环：`DocChunkerHub` Markdown 分块 -> `RagIndexHub` BM25+Int8 RRF 混合索引与 `MemoryGraphHub` 实体/关系图谱 -> `traverseNeighborhood` + `findShortestPath` + `renderSubgraphContext` 产出结构化关系上下文 -> `ContextRouter` 上下文裁剪、前缀缓存与精确命中 -> `FlightRecorder` 飞行轨迹录制；`assertFunctionalFact` 服务归属与模型偏好演化（自动关闭旧边 `valid_until_ms` 并写入 `superseded_by_edge_id` 谱系，验证 `as_of_ms = T1` vs `T2` vs `T3` 时间旅行）+ `AuditTrailHub` SHA-256 自动脱敏审计留痕；多租户 `"MGR1"` + `"RAG1"` + `"DCK1"` + `"AUD1"` 经 `TieredMemoryPool` 导出 `"AMS1"` 冷帧 -> 跨租户 `TenantMismatch` 隔离拦截与单比特 `ChecksumMismatch` 检测 -> 冷恢复至全新实例验证时间旅行谱系、最短路径、RAG RRF 排序、引用核验与审计链 100% 无损续跑 | **3/3 PASS**（1,506ms，**0B leaked**） `cap test -m cap/test/testCapAgentMemoryGraphE2E.cp` |

### 4.2 扩展支柱 E2E 套件（CapCode / Harness / CapClaw 技能）

除上述 28 大核心与压轴闭环外，仓库还包含 3 套面向垂直支柱的全栈 E2E 套件，使核心全栈 E2E 验收规模达到 **32 个套件（33,468 行，100% PASS，0 bytes leaked）**；计入早期 3 套基础 E2E 套件（`testCapAgentPlatformE2E.cp`、`testCapCodeStackE2E.cp`、`testCapHarnessE2E.cp`）后全仓共 **35 套 E2E（35,032 行）**：

| 支柱套件与行数 | 串联核心包 | 验收闭环 | 验证结果与命令 |
| :--- | :--- | :--- | :--- |
| `testCapCodeE2E.cp`（945 行） | `code-workspace`, `code-session`, `oauth-vault`, `agent-egress-relay`, `usage-ledger` | 路径沙箱 + RepoMap -> 多模型 3-strike 熔断与 `"CRLY"` 隧道 -> 会话 `fork` + Unified Diff 原子回滚 + LSP 缓存失效 -> `"CWK1"`（**6.12x**）+ `"CSN1"`（**4.29x**）休眠 | **4/4 PASS**（1,324ms，0B leaked） `cap test -m cap/test/testCapCodeE2E.cp` |
| `testCapHarnessFullStackE2E.cp`（1,006 行） | `harness-orchestrator`, `code-workspace`, `code-session`, `agent-memory-sync`, `usage-ledger` | 三支柱联合闭环：DAG Fan-Out + 代码补丁 + Critique 重写 + Hot/Warm/Cold 休眠唤醒 + 硬预算/HITL 跨租户零串台 | **3/3 PASS**（1,133ms，0B leaked） `cap test -m cap/test/testCapHarnessFullStackE2E.cp` |
| `testCapClawSkillsPromptsE2E.cp`（808 行） | `agent-skill-sandbox`, `agent-prompt-registry`, `agent-audit-trail`, `agent-memory-sync` | Kahn 拓扑技能加载 + 权限/域名拦截 + A/B 安全插值 + SHA-256 脱敏审计 + `"SKL1"`/`"PRM1"`/`"AUD1"` 唤醒 | **3/3 PASS**（1,079ms，0B leaked） `cap test -m cap/test/testCapClawSkillsPromptsE2E.cp` |

### 4.3 一键全量零泄漏 E2E 复验命令

```bash
cap test -m \
  cap/test/testCapMultiTenantAgentE2E.cp \
  cap/test/testCapCodeE2E.cp \
  cap/test/testCapHarnessFullStackE2E.cp \
  cap/test/testCapAgentGovernanceE2E.cp \
  cap/test/testCapClawSkillsPromptsE2E.cp \
  cap/test/testCapAgentPlatformReleaseGateE2E.cp \
  cap/test/testCapAgentCostOptimizationE2E.cp \
  cap/test/testCapAgentRagContextE2E.cp \
  cap/test/testCapAgentPlatformTelemetryE2E.cp \
  cap/test/testCapAgentQuotaMemoryTelemetryE2E.cp \
  cap/test/testCapAgentAlertWebhookE2E.cp \
  cap/test/testCapAgentZeroTrustE2E.cp \
  cap/test/testCapAgentGuardrailPipelineE2E.cp \
  cap/test/testCapAgentRateShieldE2E.cp \
  cap/test/testCapAgentReplayEvalE2E.cp \
  cap/test/testCapAgentCommercialBillingE2E.cp \
  cap/test/testCapClawOmnichannelE2E.cp \
  cap/test/testCapClawProactiveCronE2E.cp \
  cap/test/testCapAgentApprovalPipelineE2E.cp \
  cap/test/testCapSwarmCollaborationE2E.cp \
  cap/test/testCapAgentToolCacheE2E.cp \
  cap/test/testCapAgentArtifactPipelineE2E.cp \
  cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp \
  cap/test/testCapSurfBrowserUseE2E.cp \
  cap/test/testCapReadGroundedRagE2E.cp \
  cap/test/testCapAgentSchemaGuardE2E.cp \
  cap/test/testCapAgentCanaryRolloutE2E.cp \
  cap/test/testCapAgentEventBusE2E.cp \
  cap/test/testCapAgentModelRouterE2E.cp \
  cap/test/testCapAgentZeroTrustRbacE2E.cp \
  cap/test/testCapAgentDurableSagaE2E.cp \
  cap/test/testCapAgentMemoryGraphE2E.cp \
  cap/test/testCapAgentSdk.cp
```

---

## 5. 单机万级多租户极致低内存架构解析

为了在单台 Linux/macOS/Windows 服务器上稳定承载 **10,000+ 并发多租户 AI Agent**（既不触发 OOM，也不因共享出口 IP 被大模型厂商封号），平台叠加了四项核心底层架构优化：

### 5.1 应用层 Hot / Warm / Cold 三态分层内存池（`TieredMemoryPool`）
摒弃高尾延迟的 OS Swap 与重型外部 Redis 集群，`@cap/agent-memory-sync` 在应用层以纯 CP 实现确定性三态内存管理：
- **Hot 态**：仅保存当前正在执行 Turn 推理的活跃租户上下文（未压缩直读）。
- **Warm 态**：对短时闲置会话原地执行 RFC 8878 Zstd 压缩（`cap:pack`）。在 `testCapAgentMemorySync.cp` 1,000 租户真实多轮会话压测中，常驻堆内存由 **2.61 MiB 压降至 470.25 KiB**（**82.43% 内存节省**，综合压缩比 **5.75x**）；在 `testCapAgentQuotaMemoryTelemetryE2E.cp` 配额反压实测中，Hot->Warm 压缩最高释放 **95.67% RAM**，瞬间解除 `TenantQuotaHub` 内存满载拦截。
- **Cold 态（`"AMS1"`）**：长时闲置租户直接序列化为带双 FNV-1a 校验和的 `"AMS1"` 冷归档帧落盘/入对象存储，实现 **0B 常驻内存**，并在下一次消息到达时透明无损水合唤醒。

### 5.2 Int8 对称量化向量（4x 内存压缩）
`@cap/agent-rag-index` 将 `f32` 向量按逐向量缩放因子对称量化为 `i8`（`QuantizedVec`），彻底摆脱外部向量库依赖：
- 相比原始 `f32` 向量实现精确 **4x 内存压缩**，且余弦相似度误差严格控制在 **`< 0.02`**。
- 配合 Okapi BM25 倒排索引与 RRF 混合融合，整个租户知识库导出为 `"RAG1"` Zstd 归档时可获得 **6.37x** 压缩率（体积减少 **84.29%**）。

### 5.3 全局只读共享池零拷贝引用
若为 10,000 个租户各自拷贝一份通用 MCP 工具 Schema、基础系统提示词、官方技能清单或公共知识库，将白白消耗数 GB 内存。平台四大核心包均内置**不可变全局只读共享池**，供全量租户零拷贝共享：
- `@cap/agent-mcp-hub`：全局共享只读 MCP Schema 池，租户侧仅存极轻量的风险策略与限流覆写（`"MCP1"` **14.59x**）。
- `@cap/agent-prompt-registry`：全局共享只读基座提示词池，租户仅存不可变 SHA-256 版本增量（`"PRM1"` **3.13x**）。
- `@cap/agent-skill-sandbox`：全局共享只读技能目录，租户仅存最小权限交集与域名白名单（`"SKL1"` **6.34x**）。
- `@cap/agent-rag-index`：锁定全局共享只读知识库，查询时与租户私有库零拷贝联合 RRF 召回。

### 5.4 BYO-Edge 防封号大模型出口中继（`@cap/agent-egress-relay`）
上万租户共享单台 Capdux 宿主服务器直连上游 LLM API 时，单一机房 IP 极易触发大模型供应商限流或连坐封号：
- `@cap/agent-egress-relay` 通过 `"CRLY"` ChaCha20-Poly1305 AEAD 加密隧道（含防重放保护）将每个租户的大模型请求精准路由至该租户自备的 **BYO-Edge 边缘节点**（用户本地桌面/办公网边缘守护进程或租户专属代理）。
- 内置 **EWMA 延迟打分** 与 **3-strike 熔断/故障切换链**，在单个边缘节点异常时自动切换至该租户的备用节点，且严格保证跨租户出口零串流。

---

## 6. 快速接入示例：本地单机模式 vs Capdux 多租户托管模式

> **想要 5 分钟开箱复制即跑的完整范例？** 请直接查阅 [5 分钟开发者快速上手指南](./AGENT_PLATFORM_QUICKSTART_zh.md)（包含 `@cap/agent-sdk` 本地多租户运行时、Capdux `"SDK1"` 0B 休眠 Actor、CapClaw 主动晨报 Cron Bot 与 CapCode 多智能体编程蜂群 4 大实战代码），以及 [性能与超低内存基准测试报告](./AGENT_PLATFORM_BENCHMARK_zh.md)。

### 6.1 本地单机模式（CapClaw / CapCode 单用户 CLI 与桌面端）

本地单机模式下固定 `tenant_id = "local"`，跳过集群分级泄流，保留确定性 RAII、PII 可逆护栏、本地混合 RAG 与零泄漏自动回收：

```cp
const std = @import("std");
import { GuardrailConfig, GuardrailHub, PiiMaskSession } from "@cap/agent-guardrail-kit";
import { RagHubConfig, RagIndexHub } from "@cap/agent-rag-index";
import { HubConfig, ContextRouterHub } from "@cap/agent-context-router";
import { UsageLedger } from "@cap/usage-ledger";

pub fn runLocalAgentTurn(alloc: std.mem.Allocator, user_prompt: []const u8): void! {
    let guard = GuardrailHub.init(alloc, GuardrailConfig{})?;
    defer guard.deinit();

    let rag = RagIndexHub.init(alloc, RagHubConfig{})?;
    defer rag.deinit();

    let ctx_router = ContextRouterHub.init(alloc, HubConfig{})?;
    defer ctx_router.deinit();

    let ledger = UsageLedger.init(alloc);
    defer ledger.deinit();

    // 1. 入站注入检测 + 可逆 PII 脱敏（退出作用域自动 secureZero 清零金库）
    let session = PiiMaskSession.init(alloc);
    defer session.deinit();

    let verdict = guard.inspectInput("local", user_prompt, 1_700_000_000_000)?;
    if (verdict.decision == .Block) return;

    let masked = session.maskText(user_prompt, .{})?;
    defer masked.deinit(alloc);

    // 2. 执行本地混合 RAG 检索与 Prefix/语义缓存路由
    // 3. 收到 LLM 响应后调用 session.unmaskText(...) 还原 PII 并记入 UsageLedger
}
```

### 6.2 Capdux 多租户托管模式（单机万级租户控制面）

在 Capdux 云端托管模式下，组合完整控制面，使每次请求依次穿过 5 维配额准入、三态内存反压、零信任密钥/出口中继、分布式可观测与防篡改审计：

```cp
const std = @import("std");
import { GatewayRouter } from "@cap/agent-gateway";
import { TenantQuotaHubConfig, TenantQuotaHub } from "@cap/agent-tenant-quota";
import { PoolConfig, TieredMemoryPool } from "@cap/agent-memory-sync";
import { SecretsBrokerConfig, SecretsBroker } from "@cap/agent-secrets-broker";
import { RelayConfig, EgressRelayHub } from "@cap/agent-egress-relay";
import { TelemetryHub } from "@cap/agent-telemetry-hub";
import { AuditTrailHub } from "@cap/agent-audit-trail";

pub class CapduxControlPlane {
    alloc: std.mem.Allocator,
    gateway: GatewayRouter,
    quota: TenantQuotaHub,
    memory: TieredMemoryPool,
    secrets: SecretsBroker,
    egress: EgressRelayHub,
    telemetry: TelemetryHub,
    audit: AuditTrailHub,

    pub static fn init(alloc: std.mem.Allocator, master_key: [32]u8): CapduxControlPlane! {
        let gateway = GatewayRouter.init(alloc);
        errdefer gateway.deinit();

        let quota = TenantQuotaHub.init(alloc, TenantQuotaHubConfig{})?;
        errdefer quota.deinit();

        let memory = TieredMemoryPool.init(alloc, PoolConfig{})?;
        errdefer memory.deinit();

        let secrets = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig{})?;
        errdefer secrets.deinit();

        let egress = EgressRelayHub.init(alloc, RelayConfig{});
        errdefer egress.deinit();

        let telemetry = TelemetryHub.init(alloc, .{})?;
        errdefer telemetry.deinit();

        let audit = AuditTrailHub.init(alloc, .{})?;
        errdefer audit.deinit();

        return CapduxControlPlane{
            alloc: alloc,
            gateway: gateway,
            quota: quota,
            memory: memory,
            secrets: secrets,
            egress: egress,
            telemetry: telemetry,
            audit: audit,
        };
    }

    pub fn deinit(): void {
        _.audit.deinit();
        _.telemetry.deinit();
        _.egress.deinit();
        _.secrets.deinit();
        _.memory.deinit();
        _.quota.deinit();
        _.gateway.deinit();
    }
}
```

### 6.3 Capdux 生产运维上线清单
1. **配置租户分级与 5 维配额**：在 `TenantQuotaHub` 中为租户分配 `Enterprise` / `Pro` / `Free` 等级，集群高负载时优先对 `Free` 级优雅泄流，死守 `Enterprise` SLA。
2. **开启定时内存分层压缩**：在后台心跳定时调用 `TieredMemoryPool.tick(now_ms)`，自动将闲置 Hot 会话降级为 Warm Zstd，并将长时闲置租户刷出为 Cold `"AMS1"` 归档。
3. **绑定 BYO-Edge 租户隧道密钥**：通过 `SecretsBroker` + `EgressRelayHub` 为各租户下发独立 `"CRLY"` AEAD 密钥，彻底隔离不同租户的上游大模型 IP 声誉。
4. **打通 SLA 告警与安全审计归档**：将 `TelemetryHub` 的 `Critical` 告警接入默认开启 SSRF 防护的 `WebhookSinkHub`，并定期导出 `"AUD1"` 不可篡改审计归档。
