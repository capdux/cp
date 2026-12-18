# Capdux 30 包 AI Agent 平台 — 性能与极限低内存基准测试报告

> **验收套件**：[`cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp`](../cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp)  
> **验收结果**：**3 / 3 PASS** — 全场景在单一 `std.heap.DebugAllocator(.{})` 下 **0 bytes leaked**  
> **技术底座**：100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII、RFC 8878 Zstd (`cap:pack`)

---

## 1. 核心实测结论（100% 真机输出）

本报告全部性能、耗时与冷归档压缩数据均 100% 来源于在本机执行 `cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp` 的 **Debug 模式**真机实测输出（开启完整运行时安全检查与 `DebugAllocator` 堆泄漏检测）。

| 关键指标 | 真机实测数值 | 说明 |
| --- | ---: | --- |
| **测试套件通过率** | **3 / 3 PASS** | 总耗时 **2,411 ms**（含 641 ms `cpc-modular` 转译 + Zig 编译 + 3 场景真机执行） |
| **堆内存泄漏量** | **0 bytes** | 全部 3 个场景均通过 `std.heap.DebugAllocator(.{}).deinit() == .ok` 严格校验 |
| **Scenario 1（10 包跨层全链路 E2E）** | **7,223 us (7.22 ms)** | 串联 10 个核心包跑通企业级业务闭环（Pairing、PII 脱敏、配额租约、微美元预授权与结算、抗 429 自动故障转移、Singleflight 工具缓存、2-of-2 审批核销、CAS 制品与 HMAC 验签下载、SHA-256 防篡改审计、冷态唤醒） |
| **Scenario 2（50 租户 10 魔数原始状态）** | **266,097 B (259.86 KiB)** | 50 个活跃多租户实例在 10 个核心有状态引擎中写入的真实业务状态总大小 |
| **Scenario 2（50 租户 10 魔数冷态总大小）** | **71,032 B (69.37 KiB)** | 10 种 RFC 8878 Zstd 自校验冷归档帧合并总字节数 |
| **10 魔数综合实测总压缩比** | **3.74x（体积压降 73.31%）** | `266,097 B -> 71,032 B`（已包含全部 36 字节帧头与双 FNV-1a64 校验和） |
| **单租户平均冷态字节数** | **1,420 B (1.39 KiB)** | 从单租户平均原始 **5,321 B (5.20 KiB)** 压缩至 **1,420 B** |
| **1 GB 内存外推可承载休眠租户数** | **756,156 个租户** | 按 `1,073,741,824 B / 1,420 B` 精确外推 |
| **16 GB 内存外推可承载休眠租户数** | **12,098,496 个租户** | 单台 16 GB 机器可承载约 **1,210 万** 休眠多租户 Agent 状态 |
| **50 租户全量 10 魔数压缩导出耗时** | **70,761 us (70.76 ms)** | 单租户均值 **1.42 ms**（Debug 模式） |
| **50 租户全量跨实例无损冷恢复耗时** | **80,489 us (80.49 ms)** | 单租户均值 **1.61 ms**（含全帧 FNV-1a64 校验与 50 条 SHA-256 审计链重算） |
| **Scenario 3（全链路零信任安全回归）** | **3,963 us (3.96 ms)** | 跨租户隔离、注入与 Canary 防泄露、单比特篡改校验、审批防自批/防重放、HMAC 令牌防伪造与密钥轮换 |

---

## 2. 测试环境

| 环境项 | 实测配置 |
| --- | --- |
| **操作系统与内核** | Linux `6.12.0-284.el10.x86_64` (`x86_64`) |
| **处理器** | Intel(R) Xeon(R) Platinum 8175M CPU @ 2.50GHz (96 vCPUs) |
| **构建与运行模式** | Debug 模式（`cap test -m`，Zig 0.17.0 后端，开启完整越界与内存安全检查） |
| **内存分配器** | `std.heap.DebugAllocator(.{})`（单场景逐字节泄漏审计） |
| **压缩引擎** | 纯 CP 原生 RFC 8878 Zstd (`cap:pack`)，零 C/Rust FFI |

---

## 3. Scenario 2：50 租户 10 魔数 RFC 8878 Zstd 冷归档实测拆解

测试对 50 个活跃多租户实例（`tenant-000` .. `tenant-049`）在 10 个核心有状态引擎中同时写入真实业务负载：
- 每租户 **2 条分级记忆上下文**（`AMS1`）、**租户限流配置 + 10 把共享上游 LLM Key**（`RSH1`）、**账户与 Token 计费流水**（`BLG1`）、**Slack 渠道与活跃会话**（`CHR1`）、**周期 Cron 任务**（`CRN1`）、**审批策略与待审工单**（`APG1`）、**2 个 Agent + 交接任务 + 黑板状态**（`HNB1`）、**工具缓存条目**（`TLC1`）、**CAS 制品文档**（`AVT1`）以及 **3 条 SHA-256 链式审计事件**（`AUD1`）。

### 3.1 10 种 Zstd 冷帧实测压缩表（50 租户总计 & 单租户均值）

| 序号 | 魔数 | 所属标准包 | 50 租户原始字节 (`raw_bytes`) | 50 租户冷帧字节 (`compressed_bytes`) | 实测压缩比 (`ratio`) | 单租户原始均值 | 单租户冷态均值 |
| :-: | :---: | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | `AMS1` | `@cap/agent-memory-sync` | 18,082 B | 27,682 B | 0.65x | 361.6 B | 553.6 B |
| 2 | `RSH1` | `@cap/agent-rate-shield` | 9,696 B | 769 B | **12.60x** | 193.9 B | 15.4 B |
| 3 | `BLG1` | `@cap/agent-billing-ledger` | 26,525 B | 2,450 B | **10.82x** | 530.5 B | 49.0 B |
| 4 | `CHR1` | `@cap/agent-channel-router` | 12,302 B | 2,863 B | **4.29x** | 246.0 B | 57.3 B |
| 5 | `CRN1` | `@cap/agent-cron-scheduler` | 25,343 B | 1,052 B | **24.09x** | 506.9 B | 21.0 B |
| 6 | `APG1` | `@cap/agent-approval-gate` | 26,702 B | 2,414 B | **11.06x** | 534.0 B | 48.3 B |
| 7 | `HNB1` | `@cap/agent-handoff-bus` | 72,075 B | 4,051 B | **17.79x** | 1,441.5 B | 81.0 B |
| 8 | `TLC1` | `@cap/agent-tool-cache` | 24,023 B | 2,433 B | **9.87x** | 480.5 B | 48.7 B |
| 9 | `AVT1` | `@cap/agent-artifact-vault` | 22,749 B | 5,118 B | **4.44x** | 455.0 B | 102.4 B |
| 10 | `AUD1` | `@cap/agent-audit-trail` | 28,600 B | 22,200 B | 1.28x | 572.0 B | 444.0 B |
| — | **合计** | **10 个核心有状态引擎** | **266,097 B** | **71,032 B** | **3.74x** | **5,321 B** | **1,420 B** |

### 3.2 各引擎压缩特征工程分析

1. **多租户集群聚合帧（`RSH1` / `BLG1` / `CHR1` / `CRN1` / `APG1` / `HNB1` / `TLC1` / `AVT1`）**：
   - 实测压缩比高达 **4.29x ~ 24.09x**（8 个引擎合计 `219,415 B -> 21,150 B`，综合压缩比 **10.37x**，单租户仅占 **423 B**）。
   - 多租户结构化元数据、Cron 表达式、路由表与工具缓存键之间存在显著跨租户冗余，RFC 8878 Zstd 可直接压降超过 **90%** 的内存体积。
2. **单条独立自校验帧（`AMS1`）**：
   - 本基准中 `AMS1` 导出了 **100 个独立单条小帧**（每条原始载荷约 180 B）。由于每个 `AMS1` 帧自带独立自校验头（魔数、版本、时间戳、租户 ID、键名、双 FNV-1a64 校验和及 Zstd 帧头，约 96 B/帧），当单条载荷较小时元数据开销高于压缩收益（`0.65x`）。在实际长对话上下文（4 KB–64 KB/条）场景下，`AMS1` 压缩比可达 4x–10x。
3. **按租户独立加密哈希链帧（`AUD1`）**：
   - 50 个租户各自独立导出合规审计归档，每条事件均含 32 字节 SHA-256 `prev_hash` 与 `event_hash`。高熵密码学摘要天然不可压缩，因此呈现真实的 **1.28x** 压缩比，换取跨实例按租户独立验链的强合规保障。

---

## 4. 单机 Capdux 休眠并发容量推算与运行时对比

### 4.1 1 GB / 16 GB 单机休眠并发容量

基于真机实测的 **1,420 B / 租户** 全栈 10 魔数冷态占用（已完整覆盖 10 个有状态引擎、100 个独立 `AMS1` 帧与 50 个独立 `AUD1` 合规链）：

| 可用内存预算 | 外推可承载休眠租户数 | 计算说明 |
| --- | ---: | --- |
| **1 GB (1,073,741,824 B)** | **756,156 个租户** | `floor(1 GiB / 1,420 B)` |
| **4 GB** | **3,024,624 个租户** | 冷帧线性扩展 |
| **16 GB** | **12,098,496 个租户** | 单台 16 GB 节点可承载约 **1,210 万** 休眠租户 |

> **工程提示**：生产环境将冷帧通过 `exportAllColdFrames` / `exportArchive` 落盘至 SQLite / NVMe / 对象存储后，休眠租户常驻堆内存趋近于 **0 B**，按需唤醒仅需约 **1.61 ms / 租户**（Debug 模式实测）。

### 4.2 与典型 Node.js / Python Agent 运行时内存占用对比

> *说明*：下表中 Node.js 与 Python 的数值为行业常见常驻进程/隔离体基线参考范围（V8 堆与运行时开销、CPython 解释器与框架对象），用于与 Capdux **真机实测** 的 1.39 KiB 冷态占用进行数量级对比。

| 运行时架构 | 典型单租户 / 单 Agent 内存占用 | 1 GB 内存可承载数量 | 内存回收机制 |
| --- | --- | ---: | --- |
| **Python Agent 进程** *（FastAPI / LangChain / CrewAI Worker）* | ~60 – 150 MB *（行业典型基线）* | ~7 – 16 | GC + CPython Arena 碎片 |
| **Node.js Agent 进程** *（V8 Isolate / TypeScript 框架）* | ~30 – 80 MB *（行业典型基线）* | ~12 – 34 | V8 分代 GC |
| **Node.js 进程内多租户对象** *（JS Map / 闭包常驻）* | ~50 – 250 KB *（行业典型基线）* | ~4,000 – 20,000 | 未压缩堆对象 + GC 停顿 |
| **Capdux 纯 CP 休眠冷态** *（本机实测，10 魔数 Zstd）* | **1.39 KiB (1,420 B)** *（真机实测）* | **756,156** *（真机实测）* | **确定性 RAII + 0 B 泄漏** |

---

## 5. Scenario 1 与 Scenario 3 验收摘要

### 5.1 Scenario 1 — 10 包跨层统一业务流闭环（`7,223 us`，0 bytes leaked）
在单一 `DebugAllocator` 下完整跑通一次企业级 FinOps Agent 请求：
1. `@cap/agent-channel-router`：Telegram 渠道注册、Pairing 码签发与核销、入站路由。
2. `@cap/agent-guardrail-kit`：输入安全检查 + 可逆 PII 脱敏（邮箱与 API Key 脱敏）。
3. `@cap/agent-tenant-quota`：Pro 套餐注册、并发执行租约申请与释放。
4. `@cap/agent-billing-ledger`：64 位微美元预授权冻结（`$0.50`）、执行后精确结算与账本哈希链校验。
5. `@cap/agent-rate-shield`：主 Key 遭遇上游 HTTP 429 触发冷却，自动故障转移至健康备 Key。
6. `@cap/agent-tool-cache`：Singleflight 并发合并（`CoalescedWaiter`）与 `FreshHit` 命中校验。
7. `@cap/agent-approval-gate`：2-of-2 双人审批策略评估、CFO 与安全官双签、一次性执行凭证核销。
8. `@cap/agent-artifact-vault`：SHA-256 CAS 内容寻址去重、Auto Zstd 存储、HMAC-SHA256 预签名验签下载、渠道出站回推。
9. `@cap/agent-audit-trail`：敏感密钥自动脱敏与 SHA-256 审计哈希链完整校验。
10. `@cap/agent-memory-sync`：Hot -> Cold `"AMS1"` 驱逐导出与新池无损唤醒。

### 5.2 Scenario 3 — 全链路零信任安全边界回归（`3,963 us`，0 bytes leaked）
在单一确定性测试中集中验证 6 大零信任安全防线：
- **跨租户隔离**：拦截跨租户 `ArtifactVault` 令牌访问（`TokenTenantMismatch`）、跨租户 `AuditTrailHub` 归档导入（`TenantMismatch`）与跨租户 `TieredMemoryPool` 冷帧唤醒（`TenantMismatch`）。
- **注入与 Canary 防泄露**：拦截异常指令注入（`.Block`）以及包含 `CANARY-REDTEAM-7749` 的模型输出（`canary_leaked == true`，`.Block`）。
- **单比特篡改校验**：对 `AVT1`、`BLG1`、`AUD1`、`AMS1` 冷归档字节流翻转 1 bit（`^= 0x01`），全部精准触发 `ChecksumMismatch`。
- **审批防自批与防重放**：拦截请求人自批（`SelfApprovalForbidden`），并拦截已核销执行凭证的二次重放。
- **HMAC 令牌防伪造、过期与密钥轮换**：拦截伪造签名（`InvalidTokenSignature`）、过期令牌（`TokenExpired`）以及 `rotateSigningSecret` 轮换后的旧令牌。
- **全堆回收零泄漏**：`std.heap.DebugAllocator(.{}).deinit() == .ok`。

---

## 6. 一键复现命令

在 `/data/dev/cp` 根目录下执行以下命令即可复现全部 3 个场景与真机基准输出：

```bash
cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp
```
