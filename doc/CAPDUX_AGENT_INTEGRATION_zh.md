# Capdux、CapClaw、CapCode 与 CapSurf/CapRead — 纯 CP Agent 生态接入与迁移作战手册

> **适用范围**：面向 **Capdux** 多租户容器、**CapClaw** 全渠道智能体、**CapCode** 编程蜂群与 **CapSurf / CapRead** 浏览器与知识库智能体的架构映射、BEAM 0B 休眠接入、容量规划与上线前 CI 门禁指南  
> **技术底座**：40 个 100% 纯 CP 零 FFI `@cap/*` 套件 + `cap:agent` 双模运行时 + RFC 8878 Zstd (`cap:pack`)  
> **实测基线**：[`AGENT_PLATFORM_BENCHMARK_zh.md`](./AGENT_PLATFORM_BENCHMARK_zh.md)（**3 / 3 PASS**、`std.heap.DebugAllocator(.{})` **0 bytes leaked**、单租户冷态 **1,420 B**）

---

## 1. 架构总览与双模运行契约

CP AI Agent 平台通过确定性 `~init()` / `deinit()` RAII 内存回收，将**执行运行时**、**多租户控制面**与**垂直业务能力**解耦为三层零 FFI 架构：

1. **内核运行时（`cap:agent`）**：提供 `AgentRuntime` 与三种存储模式（`SessionStorageMode`）：
   - **Mode A（`LocalSqlite`）**：`LocalSqliteSessionStore` + `ZstdWarmPool`，适用于 CLI、桌面端与单机独立部署。
   - **Mode B（`CapduxActorCallback`）**：零 `anyopaque` 的 `ExternalStoreHooks`（`userdata: usize` 回调桥），直接挂接 Capdux Actor KV/休眠通道（`_.kv.put` / `{sleep, state}` / 三节点 `ha_repl`），实现**休眠期 0 B 常驻堆内存**。
   - **Mode C（`InMemoryZstdWarm`）**：纯用户态 RFC 8878 Zstd 温内存池（`ZstdWarmPool`），零磁盘 I/O。
2. **统一门面 SDK（`@cap/agent-sdk`）**：将 8 大核心引擎（`channel-router`、`guardrail-kit`、`tenant-quota`、`billing-ledger`、`rate-shield`、`tool-cache`、`audit-trail`、`memory-sync`）预装配于 `AgentPlatformRuntime` 之下，一键提供 `provisionTenant`、`executeAgentTurn`、`hibernateTenant`（`SDK1`）与 `restoreTenant`。
3. **40 个可组合垂直引擎（`packages/@cap/*`）**：每个包均为独立纯 CP 模块，内置自校验 Zstd 冷归档帧（4 字节魔数 + 双 FNV-1a64 校验和），支持四大下游项目按需增量接入。

```mermaid
flowchart TB
    subgraph Downstream["四大下游生态应用"]
        Capdux["Capdux 多租户容器"]
        CapClaw["CapClaw 全渠道智能体"]
        CapCode["CapCode 编程蜂群"]
        CapSurf["CapSurf 与 CapRead 知识库"]
    end

    subgraph Facade["统一门面与双模运行时"]
        SDK["@cap/agent-sdk (SDK1 聚合帧)"]
        RT["cap:agent AgentRuntime (Mode A / B / C)"]
        Hooks["ExternalStoreHooks (putFn / getFn / delFn)"]
    end

    subgraph Storage["冷态休眠与持久化层"]
        Zstd["RFC 8878 Zstd 冷归档帧 (cap:pack)"]
        KV["SQLite / NVMe / S3 / Capdux ha_repl"]
    end

    Capdux --> SDK
    CapClaw --> SDK
    CapCode --> SDK
    CapSurf --> SDK
    SDK --> RT
    RT --> Hooks
    Hooks --> Zstd
    Zstd --> KV
```

---

## 2. 四大下游项目 → 40 个纯 CP 零 FFI 套件精准映射矩阵

以下矩阵 100% 覆盖 `scripts/verify_ecosystem_integrity.py` 校验的全部 **40** 个官方纯 CP 零 FFI 套件，无任何遗漏或外部 FFI 依赖。

### 2.1 Capdux — 多租户容器与控制面层（14 个包）

**10 个必选核心包**：

| 标准包 | 冷帧魔数 | 在 Capdux 中的核心职责 |
| --- | :---: | --- |
| `@cap/agent-sdk` | `SDK1` | 8 引擎统一门面（`AgentPlatformRuntime`）、一键租户初始化与 `SDK1` 聚合休眠/唤醒 |
| `@cap/agent-memory-sync` | `AMS1` | Hot/Warm/Cold 三级 `TieredMemoryPool`、优先级 LRU、空闲 TTL Zstd 降冷与跨租户隔离唤醒 |
| `@cap/agent-tenant-quota` | `QTA1` | 5 维硬配额（带 TTL 回收的并发租约、RPM、内存、存储、UTC 日成本）与过载分级准入（`Enterprise > Pro > Free`） |
| `@cap/agent-billing-ledger` | `BLG1` | 64 位微美元整数复式记账、预授权 Hold/Settle、Prompt Cache 节流统计与 SHA-256 账本防篡改链 |
| `@cap/agent-rbac-policy` | `RBP1` | 企业级 RBAC + ABAC + Agent 限时最小权限委托、循环继承检测、显式拒绝优先与可解释 `DecisionTrace` |
| `@cap/agent-secrets-broker` | `SEC1` | HKDF-SHA256 按租户派生 DEK、ChaCha20-Poly1305 信封加密、双版本零停机轮换与短期 HMAC 能力令牌 |
| `@cap/agent-audit-trail` | `AUD1` | SHA-256 防篡改合规审计哈希链、敏感凭据自动脱敏、多维检索与 NDJSON 导出 |
| `@cap/agent-telemetry-hub` | `TEL1` | 分布式 Trace/Span 树、有界环形缓冲区、精确 P50/P95/P99 分位、SLA 告警规则与 OTLP JSON 导出 |
| `@cap/agent-feature-flags` | `FFL1` | 确定性 FNV-1a64 渐进灰度、A/B/n 实验、前置依赖 DAG 环检测与毫秒级全局/租户熔断开关 |
| `@cap/agent-event-bus` | `EVB1` | 通配符主题事件总线、独立消费者组游标、幂等去重、租户背压、安全日志压缩与 DLQ 重放 |

**4 个配套多租户底座包**：

| 标准包 | 冷帧魔数 | 核心职责 |
| --- | :---: | --- |
| `@cap/oauth-vault` | — | 多租户 OAuth 2.0 + PKCE（RFC 7636 S256）+ Device Code Flow（RFC 8628）+ ChaCha20-Poly1305 订阅令牌金库 |
| `@cap/usage-ledger` | Zstd | 128 位微美元用量计量、滑动窗口与月度配额汇总、RFC 4180 CSV/JSON 账单导出 |
| `@cap/agent-mcp-hub` | `MCP1` | 多租户 MCP 工具目录、共享只读 Schema 池、3 级风险与 HITL 授权门禁、JSON-RPC 2.0 编解码 |
| `@cap/agent-skill-sandbox` | `SKL1` | 技能插件清单目录、最小权限能力沙箱与确定性依赖 DAG 环检测解析器 |

### 2.2 CapClaw — 全渠道与主动式智能体层（9 个包）

**7 个核心全渠道包**：

| 标准包 | 冷帧魔数 | 在 CapClaw 中的核心职责 |
| --- | :---: | --- |
| `@cap/agent-channel-router` | `CHR1` | Telegram/Discord/WebChat 统一路由、滑动窗口去重、Pairing/Allowlist 准入、UTF-8 与 Markdown 代码块分块、出站重试/DLQ |
| `@cap/agent-cron-scheduler` | `CRN1` | 主动心跳、5 字段 POSIX Cron、确定性 FNV-1a64 防惊群抖动、错窗策略、租约并发控制与重试/DLQ 熔断 |
| `@cap/agent-egress-relay` | Zstd | BYO-Edge LLM 出口中继、ChaCha20-Poly1305 AEAD 二进制隧道帧、EWMA 健康评分与 3-strike 自动故障转移（`EdgeNode -> ByoProxy -> Direct`） |
| `@cap/agent-rate-shield` | `RSH1` | 抗 429 多 Key 路由池、RPM/TPM 预留对账、`Retry-After` 校准、AIMD 并发控制与重试风暴预算 |
| `@cap/agent-guardrail-kit` | `GRD1` | 异常指令边界评分、可逆 PII 脱敏/还原令牌库（Luhn 银行卡、邮箱、手机号、IPv4、API Key）、输出 DLP 与 Canary 防泄露 |
| `@cap/agent-webhook-sink` | `WHK1` | 出站 Webhook 投递、SSRF 内网/云元数据防火墙、HMAC-SHA256 防重放签名、通配符扇出与 DLQ 重放 |
| `@cap/agent-memory-graph` | `MGR1` | 双时态知识图谱与情景记忆、事实冲突替代、时间旅行多跳 BFS 子图检索与紧凑 LLM 上下文渲染 |

**2 个配套网关与调度包**：`@cap/agent-gateway`（粘性 Actor 路由、常量时间 HMAC-SHA256/Slack Webhook 验签与 Zstd 离线死信队列）与 `@cap/agent-scheduler`（16 字节位掩码 5 字段 Cron 评估、闰年 UTC 日历算术与错窗合并）。

### 2.3 CapCode — 编程蜂群与持久化执行层（11 个包）

**9 个核心编程蜂群包**：

| 标准包 | 冷帧魔数 | 在 CapCode 中的核心职责 |
| --- | :---: | --- |
| `@cap/code-workspace` | `CWK1` | 严格路径沙箱囚笼、原子 Unified Diff 与 SEARCH/REPLACE 补丁引擎、多语言 RepoMap 符号骨架构建 |
| `@cap/code-session` | `CSN1` | 支持分支与回滚的会话树、Token 预算线性历史、内容哈希 LSP 诊断缓存与多模型 3-strike 故障转移 |
| `@cap/agent-handoff-bus` | `HNB1` | 防环蜂群能力交接总线、乐观 CAS 共享黑板与加权共识投票引擎 |
| `@cap/agent-approval-gate` | `APG1` | 通配符 HITL 审批策略路由、多人 Quorum 会签（防自批）、一次性执行凭证核销与 IM Markdown 审批卡片 |
| `@cap/agent-state-machine` | `STM1` | 确定性步骤重放持久化执行引擎、严格 LIFO Saga 补偿事务、外部信号/定时器挂起唤醒与 Markdown 诊断 |
| `@cap/agent-session-replay` | `SRP1` | 确定性飞行记录仪、时间旅行回放游标、离线工具桩注入、Fork 分支回放与结构化轨迹 Diff |
| `@cap/agent-schema-guard` | `SCG1` | LLM 结构化输出 JSON 提取与自动修复、递归 JSON Schema 校验、JSONPath 精准诊断与自愈重试提示 |
| `@cap/agent-model-router` | `MRT1` | 能力/上下文过滤、`CheapestQualified`/`LowestLatency`/`QualityFirst`/`BalancedPareto` 路由、数据驻留合规与 EMA 降级链 |
| `@cap/agent-tool-cache` | `TLC1` | 确定性工具调用缓存、硬字节预算 LRU、TTL/SWR/负缓存、标签失效与 Singleflight 并发请求合并 |

**2 个配套编排与提示词治理包**：`@cap/harness-orchestrator`（`HRN1`：长程 DAG 规划、并行 Fan-Out、Critique & Verify 循环、硬步数/Token/成本熔断）与 `@cap/agent-prompt-registry`（`PRM1`：版本化 Prompt 注册表、共享只读池、防注入变量插值与 FNV-1a A/B 灰度路由）。

### 2.4 CapSurf / CapRead — 感知、文档摄取、RAG 与评测层（6 个包）

| 标准包 | 冷帧魔数 | 在 CapSurf / CapRead 中的核心职责 |
| --- | :---: | --- |
| `@cap/agent-browser-kit` | `BRK1` | DOM/AX 树极限压缩、隐藏指令剥离、零信任 URL/SSRF 与敏感字段策略、元素 Ref 查找与死循环检测 |
| `@cap/agent-doc-chunker` | `DCK1` | 结构化文档分块、内容哈希增量去重与可验证防幻觉引用锚点 |
| `@cap/agent-rag-index` | `RAG1` | 混合检索（Okapi BM25 + Int8 对称向量量化 4x 内存压缩 + RRF 融合）与共享只读知识库 |
| `@cap/agent-context-router` | `CTX1` | Prompt 前缀缓存规划、精确 + 3-gram Jaccard 语义响应缓存（TTL/LRU）与自适应 Token 预算压缩器 |
| `@cap/agent-artifact-vault` | `AVT1` | SHA-256 CAS 去重存储、自动 Zstd 压缩、硬租户配额、TTL/引用计数 GC、分片上传、Range 读取与 HMAC-SHA256 预签名令牌 |
| `@cap/agent-eval-suite` | `EVL1` | 离线/在线评测基准、无偏 Pass@k 估计、工具轨迹断言、发布回归门禁与 Markdown 记分卡导出 |

---

## 3. BEAM 0B 休眠接入协议（`ExternalStoreHooks` 与 `SDK1`）

### 3.1 Mode B：零 `anyopaque` `ExternalStoreHooks`（`cap:agent`）

Capdux Actor 通过 `ExternalStoreHooks`（定义于 `lib/agent/compressedStore.cp`）将 `userdata: usize` 上下文句柄直连至 Actor KV / 复制层（`_.kv.put` / `_.kv.get` / `{sleep, state}` / 三节点 `ha_repl`），实现**休眠态 0 B 常驻堆内存**：

```cp
const std = @import("std");
import {
    AgentRuntime,
    ExternalStoreHooks,
} from "cap:agent";

fn capduxPut(
    userdata: usize,
    session_id: []const u8,
    blob: []const u8,
    raw_len: usize,
    updated_at: i64,
): bool {
    // 通过 userdata 恢复 Actor 上下文，将 Zstd 冷帧写入 Capdux KV / ha_repl
    _ = userdata; _ = session_id; _ = blob; _ = raw_len; _ = updated_at;
    return true;
}

fn capduxGet(
    userdata: usize,
    alloc: std.mem.Allocator,
    session_id: []const u8,
): ([]u8)? {
    _ = userdata; _ = alloc; _ = session_id;
    return null; // 唤醒时返回由 alloc 分配的 Zstd 切片（由调用方释放）
}

fn capduxDel(userdata: usize, session_id: []const u8): bool {
    _ = userdata; _ = session_id;
    return true;
}

pub fn attachCapduxRuntime(actor_ctx_addr: usize): AgentRuntime! {
    const hooks = ExternalStoreHooks {
        userdata: actor_ctx_addr,
        putFn: &capduxPut,
        getFn: &capduxGet,
        delFn: &capduxDel,
    };
    return AgentRuntime.initCapduxActor(hooks, "system-prompt", "tool-schema");
}
```

### 3.2 `@cap/agent-sdk` 全栈租户 `SDK1` 休眠与跨实例唤醒

对于使用 `AgentPlatformRuntime` 的多引擎租户，在 BEAM 进程休眠前将 8 大引擎打包为单一自校验 `"SDK1"` Zstd 归档帧并释放堆对象，唤醒时在任意新节点无损恢复：

```cp
// 1. BEAM Actor 休眠前：导出自校验 "SDK1" Zstd 聚合包
let bundle = rt.hibernateTenant(alloc, "acme-prod", now_ms)?;
defer bundle.deinit();
// 将 `bundle.bytes` 落盘至 Capdux KV / SQLite / S3，随后调用 `rt.deinit()` -> 0 B 常驻 RAM。

// 2. Actor 唤醒时（新节点或新实例）：无损恢复并立即继续服务
let rt2 = AgentPlatformRuntime.init(alloc)?;
defer rt2.deinit();
let summary = rt2.restoreTenant(alloc, bundle.bytes, now_ms + 60_000)?;
defer summary.deinit();
```

### 3.3 推荐三阶段迁移路径

1. **第一阶段 — 统一门面落地（`@cap/agent-sdk`）**：以 `AgentPlatformRuntime`（`provisionTenant` + `executeAgentTurn`）替代分散中间件，并在集成测试中强制开启 `DebugAllocator` 泄漏审计。
2. **第二阶段 — 垂直能力挂接**：按第 2 节矩阵按需引入专属引擎（例如 CapCode 引入 `code-workspace` + `code-session` + `approval-gate`；CapSurf/CapRead 引入 `browser-kit` + `doc-chunker` + `rag-index`）。
3. **第三阶段 — 0B 休眠外置落盘**：接入 `ExternalStoreHooks`（`Mode B`）与 `TieredMemoryPool.exportAllColdFrames` / `hibernateTenant`，将空闲租户完整迁出常驻堆内存。

---

## 4. 冷态 Zstd 休眠落盘与单机百万租户内存规划指南

以下全部容量数据均 100% 源自 [`AGENT_PLATFORM_BENCHMARK_zh.md`](./AGENT_PLATFORM_BENCHMARK_zh.md) 的真机实测结果（`cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp`，Debug 模式，50 个活跃租户 × 10 个核心有状态引擎）：

| 基准测试指标 | 真机实测数值 | 工程规划含义 |
| --- | ---: | --- |
| **50 租户 10 魔数原始状态** | **266,097 B**（`5,321 B / 租户`） | 覆盖 `AMS1`/`RSH1`/`BLG1`/`CHR1`/`CRN1`/`APG1`/`HNB1`/`TLC1`/`AVT1`/`AUD1` 全栈状态 |
| **50 租户 10 魔数冷态总大小** | **71,032 B**（`1,420 B / 租户`） | 综合压缩比 **3.74x（-73.31%）**，已含全部帧头与双 FNV-1a64 校验和 |
| **8 个集群聚合引擎冷态** | **21,150 B**（`423 B / 租户`） | `RSH1`–`AVT1` 压缩比达 **4.29x – 24.09x**（合计 **10.37x**），跨租户冗余压降超 90% |
| **全量冷导出耗时** | **1.42 ms / 租户**（50 租户 `70.76 ms`） | Debug 模式实测；Release 优化版可进入亚毫秒级 |
| **跨实例无损冷恢复耗时** | **1.61 ms / 租户**（50 租户 `80.49 ms`） | 含全帧 FNV-1a64 校验与 50 条独立 SHA-256 审计链重算 |
| **1 GB 内存休眠承载容量** | **756,156 个租户** | 按 `floor(1,073,741,824 B / 1,420 B)` 精确外推 |
| **16 GB 内存休眠承载容量** | **12,098,496 个租户** | 内存驻留冷帧可达 1,210 万；落盘 SQLite/NVMe/S3 后常驻内存趋近 **0 B / 租户** |

### 4.1 三级内存预算规划公式（16 GB 单机参考）

单机内存按三层显式池化规划：

$$\text{RAM}_{\text{total}} = (N_{\text{hot}} \times S_{\text{hot}}) + \text{warm\_budget\_bytes} + (N_{\text{cold\_ram}} \times 1{,}420\text{ B}) + \text{OS/BEAM 预留}$$

| 内存层级 | 16 GB 单机推荐配额 | 典型承载规模 | 推荐 `PoolConfig` 参数 |
| --- | ---: | ---: | --- |
| **Hot 层（活跃推理回合）** | 4 GB | ~4,000 – 8,000 并发活跃回合 | `hot_budget_bytes = 4 GiB`，`hot_idle_ttl_ms = 30_000` |
| **Warm 层（`TieredMemoryPool`）** | 6 GB | ~150,000 – 400,000 温态 Zstd 上下文 | `warm_budget_bytes = 6 GiB`，`warm_idle_ttl_ms = 300_000`，`zstd_level = 3` |
| **Cold 层（内存索引 / 落盘）** | 2 GB 内存 + NVMe/S3 | **140 万+** 内存冷帧或 **1,000 万+** 落盘租户 | `cold_zstd_level = 6`，通过 `exportAllColdFrames` / `hibernateTenant` 落盘 |
| **OS / BEAM / 峰值冗余** | 4 GB | 调度器、I/O 缓冲与突发流量缓冲 | 至少预留 25% 安全水位 |

### 4.2 各魔数压缩特征运维建议

- **合并小帧降低帧头占比（`AMS1`）**：单条 ~180 B 的极小 `AMS1` 帧会承担约 96 B 的自校验头开销（实测 `0.65x`），而 4 KB–64 KB 真实对话上下文压缩比可达 **4x–10x**。建议将同一租户的零散 KV 元数据聚合为单条会话快照后再触发降冷。
- **合规链按周期归档（`AUD1`）**：32 字节 SHA-256 摘要（`prev_hash`/`event_hash`）天然高熵，实测压缩比为 **1.28x**（3 条事件 `444 B / 租户`）；建议按日/按合规周期将历史 `AUD1` 帧归档至 `AVT1` / 对象存储，避免无限常驻内存。

---

## 5. CI 质量门禁与上线前检查清单

所有下游集成 PR 与平台发版前必须通过以下三大自动化质量门禁：

### 5.1 门禁一：生态完整性 6 大不变量（`scripts/verify_ecosystem_integrity.py`）

极速（< 2.5 秒）、纯只读全仓库不变量审计（支持 `--json` 输出对接 CI 看板）：

1. **标准库文档与手册 100% 覆盖**：所有非私有 `lib/*` 模块均已录入 `cp_lib_ref.md` 第二节（`cap:<mod>`）且存在非空 `doc/lib/<mod>.md`。
2. **40 个纯 CP 零 FFI Agent 套件 100% 完整**：`AGENT_PLATFORM_40_PACKAGES` 中每个包均具备合法 `cap.json`、`src/index.cp`、`README.md`、`README_zh.md`、`packages/registry.json` 注册、`cp_lib_ref.md` 索引与匹配的 `cap/test/testCap*.cp` 单测。
3. **`packages/registry.json` 结构健康**：合法 JSON、0 重复键、0 重复条目、`packages/@cap/*` 物理目录 100% 已注册。
4. **`cpc/src` 与 `cpc_dev/src` 双轨零漂移**：双轨源码逐字节 SHA-256 严格一致。
5. **`cp_agent_lib_ref.md` 体积与同步健康**：严格 `< 64 KB`（65,536 字节）且与 `cp_lib_ref.md` 保持同步。
6. **`SESSION.md` 零遗漏审计**：执行 `scripts/sync_session_audit.py --check`，强制 `missing_tickets=0` 且 `missing_user_turns=0`。

### 5.2 门禁二：编译器负向诊断回归（`scripts/verify_negative_compiler_tests.py`）

高并发只读负向测试门禁，面向 `cap/test/` 全部编译期负向用例校验 Release 版 `cpc`：
- **非零退出码强制（`rc > 0`）**：防止所有权、借用检查、生命周期、装饰器、`unsafe` 与语法门禁出现静默放行退化。
- **零崩溃强制**：严禁任何 Rust `panicked at`、`SIGSEGV`、`SIGABRT` 或信号终止（`rc < 0`）。
- **AI-First 诊断质量审计**：统计 `error[E####]` 错误码与 `= help:` / `= suggestion:` 覆盖率，支持 `--mode both` 比对 `cpc --lib` 与 `cpc check` 一致性，以及 `--strict-debug-panic` 拦截代码生成期兜底分支。

### 5.3 门禁三：确定性 RAII 与零信任运行时准则

- **`DebugAllocator` 0 字节泄漏铁律**：所有集成测试与核心流水线必须在单一 `std.heap.DebugAllocator(.{})` 下执行，并严格断言 `gpa.deinit() == .ok`（**0 bytes leaked**）。
- **6 大零信任安全边界回归**（对标 `testCapAgentPlatform30PkgCapstoneE2E.cp` Scenario 3）：
  - 跨租户隔离（拦截跨租户 `AVT1`/`AUD1`/`AMS1` 的 `TokenTenantMismatch` 与 `TenantMismatch`）；
  - 异常指令注入与输出 Canary 防泄露（`canary_leaked == true` 触发 `.Block`）；
  - 单比特冷归档篡改校验（任意翻转 1 bit 精准触发 `ChecksumMismatch`）；
  - 审批防自批（`SelfApprovalForbidden`）与一次性执行凭证防重放；
  - HMAC-SHA256 令牌防伪造（`InvalidTokenSignature`）、过期校验（`TokenExpired`）与密钥轮换即时失效（`rotateSigningSecret`）。

### 5.4 上线前验收检查清单

```bash
# 1. 校验 6 大生态不变量（< 2.5s，纯只读）
python3 scripts/verify_ecosystem_integrity.py

# 2. 校验编译器负向诊断与零崩溃一致性
python3 scripts/verify_negative_compiler_tests.py --mode both

# 3. 执行 3 场景全链路 E2E + 50 租户 Zstd 基准 + 0B 堆泄漏验收
cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp
```

- [ ] `verify_ecosystem_integrity.py` 全部 6 项不变量均返回 `PASS (6/6)`。
- [ ] `verify_negative_compiler_tests.py` 返回 `0` 崩溃/Panic 且 `0` 预期外 `exit 0` 回归。
- [ ] 下游 `cap test -m` 测试套件全部通过且 `std.heap.DebugAllocator(.{}).deinit() == .ok`（**0 bytes leaked**）。
- [ ] 已在全新运行时实例完成冷归档导出/无损恢复闭环测试，并验证单比特篡改精确拦截。
- [ ] `ExternalStoreHooks`（`putFn` / `getFn` / `delFn`）已对接 Capdux KV / `ha_repl`，并通过模拟 Actor 休眠/唤醒压测。
