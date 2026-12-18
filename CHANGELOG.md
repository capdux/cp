# CP 变更日志 (CHANGELOG) - 2026-12-18 (热数据)

> 历史变更记录已完整归档至 [CHANGELOG_H.md](file:///data/dev/cp/CHANGELOG_H.md)。本文件仅保留最新活跃记录。

## 2026-12-18

### 新增 (Added — 2026-12-18 Batch 90a)
- `packages/@cap/agent-webhook-sink/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentWebhookSink.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户出站 Webhook 投递引擎 `@cap/agent-webhook-sink`（2,271 行：严格 SSRF 防线拦截内网/云元数据/混淆 IP/IPv6 映射地址、HMAC-SHA256 `t=...,v1=...` 防重放签名与常量时间验签、事件通配扇出与指数退避重试/熔断、RFC 8878 Zstd `"WHK1"` 归档实测 **16.45x** 节省 93.92%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 72b — Media/Sys/Doc/Obs/Ds/Crypto/Time/Graph/Hotfix 驼峰核心单元测试 85/85 全绿)
- `lib/simd/index.cp`（修复非 ASCII 字节 SIMD `+%`/`-%` 溢出崩溃）、`lib/doc/{pdfInspector,xlsx}.cp`（修复 PDF Lexer 无限循环与 XRef/XLSX 解析）、`lib/media/{audioWav,webmMux,fmp4Mux,asrFeature,fftFilter,rtpJitter}.cp`（修复 G.711 A-law 2x 增益溢出、IMA-ADPCM 初始步长 SNR 18.8→36.3 dB、EBML VINT 位宽）、`lib/time/{watchdog,timeLike,deadlines}.cp`（修复 Phi Accrual 高斯尾部 Mills' ratio 展开与 `@divTrunc`）、`lib/obs/{canaryGate,flameFold,ringTrace}.cp`、`lib/ds/countingBloom.cp`、`lib/crypto/certPin.cp`、`lib/graph/{aStar,minCostFlow}.cp`、`lib/sys/drfSched.cp`（20 个标准库文件）与 56 个测试套件：85 个核心驼峰单元测试从首跑 **28/85 (32.9%) → 85/85 (100% PASS, 93.7s)**。

### 新增 (Added — 2026-12-18 Batch 91a)
- `cap/test/testCapAgentAlertWebhookE2E.cp`：新增多租户 SLA 告警 → SSRF 安全出站 Webhook → 熔断死信重放 → 脱敏审计全栈 E2E 验收测试（串联 `@cap/agent-telemetry-hub` + `@cap/agent-webhook-sink` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,259ms PASS，`"WHK1"` 4.42x / `"TEL1"` 4.62x / `"AUD1"` 3.26x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 91a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-webhook-sink` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.8KB / 276 行，-87.6% 压缩，`@cap=2231`）。

### 新增 (Added — 2026-12-18 Batch 92a)
- `packages/@cap/agent-secrets-broker/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentSecretsBroker.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户密钥信封托管、零停机双版本轮换与短期能力令牌签发包 `@cap/agent-secrets-broker`（1,810 行：HKDF-SHA256 租户域分离 DEK/TokenKey 派生 + ChaCha20-Poly1305 AEAD 信封加密、`std.crypto.secureZero` 清零、宽限期双版本轮换与过期清理、O(1) 租户级 Epoch 吊销、RFC 8878 Zstd `"SEC1"` 零明文归档实测净省 26.03%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 93a)
- `cap/test/testCapAgentZeroTrustE2E.cp`：新增多租户 Agent 零信任密钥治理全栈 E2E 验收测试（串联 `@cap/agent-secrets-broker` + `@cap/agent-egress-relay` + `@cap/agent-webhook-sink` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,224ms PASS，`"SEC1"` 及全部 `"AMS1"` 冷帧零明文泄露，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 93a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-secrets-broker` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.8KB / 276 行，-87.7% 压缩，`@cap=2232`）。

### 修改 (Changed — 2026-12-18 Batch 73b — 最后 95 个非 `testPkg*` 驼峰核心单元测试 95/95 收官全绿)
- `lib/cas/cas.cp`（`// @linkLib("zstd")`）、`lib/col/index.cp`（补全 `SliceList` 导出）、`lib/image/parkable.cp`（Zig 0.17 `cap:sys` 迁移与 `u5` 溢出修复）、`lib/math/{matrixDense,optimize,timeSeries}.cp`（修复 Holt-Winters 首季去趋势预测与 ZScore 防 spike masking）、`lib/router/routeTypes.cp`、`lib/unicode/ascii.cp`（22 个 `pub static const`）、`lib/vector/fullTextIndex.cp`（修复 `alignUtf8Backward` 越界 panic）与 18 个测试套件 + `cap/test/_exportAliasMod.cp`：最后 95 个核心驼峰单元测试 **95/95 PASS**（首跑 73/95 = 76.8%，76.8s），至此全仓库全部 390 个非 `testPkg*` 驼峰核心单元测试 100% 全绿。

### 新增 (Added — 2026-12-18 Batch 94a)
- `packages/@cap/agent-guardrail-kit/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentGuardrailKit.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 LLM 输入/输出安全护栏包 `@cap/agent-guardrail-kit`（1,771 行：26 条零 FFI 注入/越狱检测规则与风险评分、可逆 PII 脱敏/输出还原令牌库 + Luhn 卡号校验 + API Key 单向脱敏与 `secureZero` 清零、输出侧 System Prompt Canary 防泄露与 DLP 净化、RFC 8878 Zstd `"GRD1"` 归档实测节省 62.76%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 95a)
- `cap/test/testCapAgentGuardrailPipelineE2E.cp`：新增多租户 LLM 输入/输出安全护栏全栈 E2E 验收测试（串联 `@cap/agent-guardrail-kit` + `@cap/agent-prompt-registry` + `@cap/agent-telemetry-hub` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,235ms PASS，可逆 PII 脱敏上行/还原 + 单向 API Key 保护 + Canary/注入拦截告警审计 + `"GRD1"`/`"AUD1"` 休眠恢复，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 95a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-guardrail-kit` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.8KB / 276 行，-87.7% 压缩，`@cap=2233`）。

### 新增 (Added — 2026-12-18 Batch 96a)
- `cap/test/testCpcDeriveTaggedEnum.cp`：新增纯 enum、数值/字符串/结构体 payload tagged enum、指针参数与嵌套 struct/class 的 `@[ToString]` / `@[Debug]` / `@[Json]` 派生宏永久回归测试。

### 修改 (Changed — 2026-12-18 Batch 96a)
- `cpc/src/codegen/{expr/builtin.rs,expr/control.rs,expr/call.rs,runtime_emit.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）与 `cap/test/testDeriveMacrosDeep.cp`：在 `builtin.rs` 为 `@tagName` 自动识别指针参数发射 `@tagName(self.*)`（comptime 安全防双重解引用），同步完善 `.name`/`.value`/`.toString()`/`cp_string_from` 对 tagged union 与指针的支持，并恢复 `testDeriveMacrosDeep.cp` 使用真实 `@[ToString, Debug, Json]` 派生全绿通过。

### 新增 (Added — 2026-12-18 Batch 97a)
- `doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`（各 335 行）：新增 CP 多租户 AI Agent 平台中英文权威架构总览文档，完整覆盖全部 21 个 100% 纯 CP 零 FFI `@cap/*` 套件（35,385 行生产源码 + 11,020 行单元测试 + 11,579 行 E2E = 57,984 行）、Mermaid 六层全栈架构图、RFC 8878 Zstd 休眠压缩率对比表、13 套零泄漏全栈 E2E 验收矩阵、单机万级多租户极限低内存算账与本地/Capdux 双态接入范例。

### 新增 (Added — 2026-12-18 Batch 98a)
- `packages/@cap/agent-rate-shield/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentRateShield.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 LLM 上游限流与多密钥池抗 429 路由护盾包 `@cap/agent-rate-shield`（2,526 行生产源码 + 661 行单元测试：RPM/TPM 双维 Token-Bucket 限流与预扣/精确对账、BYOK/共享多 Key 池权重故障转移与 429 自动冷却、`Retry-After` / `1m30s` 限流头解析与本地水位校准、AIMD 自适应并发控制 + 三态熔断器 + 重试预算防风暴、RFC 8878 Zstd `"RSH1"` 归档实测节省 **94.71%** [`15,711 B -> 832 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 99a)
- `cap/test/testCapAgentRateShieldE2E.cp`（920 行）：新增 6 包串联多租户 LLM 抗 429 限流全栈 E2E 验收测试（串联 `@cap/agent-rate-shield` + `@cap/agent-tenant-quota` + `@cap/agent-egress-relay` + `@cap/agent-telemetry-hub` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,132ms PASS，涵盖 BYOK 路由 + AEAD 出站中继 + Token 精确对账、429 主 Key 冷却故障转移 + AIMD 收缩 + 熔断/重试预算防风暴 + 审计留痕、`"RSH1"`/`"QTA1"`/`"AUD1"` 休眠冷恢复，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 99a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-rate-shield` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.8KB / 276 行，-87.8%，`@cap=2234`），同步升级中英文架构总览至 22 个纯 CP 零 FFI 套件与 14 套全栈 E2E（总计 62,086 行）。

### 新增 (Added — 2026-12-18 Batch 100a)
- `packages/@cap/agent-session-replay/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentSessionReplay.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 AI Agent 确定性飞行记录器、时间旅行回放与双轨迹差异诊断引擎 `@cap/agent-session-replay`（3,022 行生产源码 + 658 行单元测试：全 9 类事件链式哈希录制与租户隔离、`ReplayCursor` 前进/后退/随机跳转与状态累计重建、`DeterministicStub` 零网络工具确定性回放（`Strict` 参数漂移拦截 / `RelaxedByName` 降级）与 `forkFromStep` 分叉重放、`diffTrajectories` 首次分叉定位 + DP LCS 工具序列差异 + `renderDiffMarkdown` 报告、RFC 8878 Zstd `"SRP1"` 归档实测节省 **84.0%** [`6.22x`，`11,684 B -> 1,879 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 101a)
- `cap/test/testCapAgentReplayEvalE2E.cp`（980 行）：新增 6 包串联飞行记录回放与评测回归门禁全栈 E2E 验收测试（串联 `@cap/agent-session-replay` + `@cap/agent-eval-suite` + `@cap/agent-guardrail-kit` + `@cap/agent-prompt-registry` + `@cap/agent-telemetry-hub` + `@cap/agent-memory-sync`，3/3 场景 1,690ms PASS，涵盖 Prompt 基线/候选双轨迹 diff + Canary 拦截 + `Pass@2` `BLOCK_RELEASE` 自动回滚、`ReplayCursor` 时间旅行 + `forkFromStep` + `DeterministicStub` 零网络回放 + OTLP 导出、以及 `"SRP1"`/`"EVL1"`/`"AMS1"` 休眠冷恢复与链式校验，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 101a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-session-replay` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56,868 B / 276 行，-87.9%，`@cap=2235`），同步升级中英文架构总览至 23 个纯 CP 零 FFI 套件与 15 套全栈 E2E（总计 66,746 行）。

### 新增 (Added — 2026-12-18 Batch 102a)
- `packages/@cap/agent-billing-ledger/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentBillingLedger.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户微美元整数复式记账、Token/Prompt-Cache 折扣计量与账单结算引擎 `@cap/agent-billing-ledger`（3,499 行生产源码 + 675 行单元测试：`PricingCatalog` `i128` 无溢出精准计费与 Prompt Cache 90% 折扣节省额、`BillingLedgerHub` 幂等充值/预授权防超卖冻结 `holdEstimate`/精确结算退差 `settleHold`/部分退款/透支与低余额预警/FNV-1a64 链式校验、`renderInvoiceMarkdown` & `exportInvoiceJson`、RFC 8878 Zstd `"BLG1"` 归档实测 **6.02x** [`20,566 B -> 3,413 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 103a)
- `cap/test/testCapAgentCommercialBillingE2E.cp`（1,037 行）：新增 7 包串联商业化 SaaS 计费全栈 E2E 验收测试（串联 `@cap/agent-billing-ledger` + `@cap/agent-context-router` + `@cap/agent-rate-shield` + `@cap/agent-tenant-quota` + `@cap/agent-webhook-sink` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,375ms PASS，涵盖 Prefix-Cache 90% 折扣计量 + 预授权结算 + 账单发票、低余额/透支/耗尽预警 -> 抗 SSRF HMAC-SHA256 Webhook + 审计链 + 部分退款、以及 `"BLG1"`/`"QTA1"`/`"RSH1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复与篡改校验，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 103a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-billing-ledger` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56,895 B / 276 行，-88.0%，`@cap=2236`），同步升级中英文架构总览至 **24 个纯 CP 零 FFI 套件 / 16 套全栈 E2E（总计 71,957 行）**。

### 修改 (Changed — 2026-12-18 Batch 74b — `testPkg[A-D]*` 302 套生态包集成测试 302/302 全绿收官)
- `lib/col/cpVec.cp`（新增）、`lib/col/index.cp`、89 个生态包源码（345 文件）与 40 个 `cap/test/testPkg[A-D]*.cp`（共 387 文件）：将 `cap/test/testPkg[A-D]*.cp` 从首跑 `195/302 (64.57%)` 全面修复至 **302/302 PASS (100%)**（联合复验 `384.7s`，零断言弱化）；根治 `copy-anything`/`chromium-bidi` UAF、`aligned`/`boxcar`/`cranelift-bforest` 悬空栈指针、`actix-router` 16MB 栈溢出、`bitmaps` 迭代器重复产出、`destr`/`detect-indent`/`byte-unit`/`sha.js` 逻辑缺陷；完成 `cap-primitives`/`cap-std` Zig 0.17 `std.Io`+`Statx` 迁移，并引入 `lib/col/cpVec.cp`（`CpVec<T>`）打通 9 个 `Vec` 遗留生态包。

### 新增 (Added — 2026-12-18 Batch 104a)
- `packages/@cap/agent-channel-router/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentChannelRouter.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户全渠道 IM/Web 网关路由与会话绑定引擎 `@cap/agent-channel-router`（3,392 行生产源码 + 706 行单元测试：7 大渠道统一归一化与滑动窗口去重、DM `Pairing` 配对码/白名单准入与跨租户隔离、确定性会话粘性路由与斜杠命令解析、UTF-8 & Markdown ``` 代码块感知智能分块、出站指数退避重试队列与 DLQ 重放、RFC 8878 Zstd `"CHR1"` 归档实测 **5.33x / 节省 81.25%** [`7,015 B -> 1,315 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 105a)
- `cap/test/testCapClawOmnichannelE2E.cp`（1,188 行）：新增 7 包串联 CapClaw 全渠道网关全栈 E2E 验收测试（串联 `@cap/agent-channel-router` + `@cap/agent-guardrail-kit` + `@cap/agent-billing-ledger` + `@cap/agent-rate-shield` + `@cap/agent-session-replay` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 12,475ms PASS，涵盖 Pairing 鉴权 + PII/注入护栏 + 预授权/限流/录制 + UTF-8/代码块围栏分块投递 + `/reset` 会话轮转/去重/DLQ 重放/审计留痕 + `"CHR1"`/`"BLG1"`/`"SRP1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 105a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-channel-router` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56,922 B / 276 行，-88.1%），同步升级中英文架构总览至 **25 个纯 CP 零 FFI 套件 / 17 套全栈 E2E（总计 77,243 行）**。

### 新增 (Added — 2026-12-18 Batch 106a)
- `packages/@cap/agent-cron-scheduler/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentCronScheduler.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户主动心跳、5 段 POSIX Cron 解析与防惊群定时唤醒调度引擎 `@cap/agent-cron-scheduler`（3,355 行生产源码 + 686 行单元测试：闰年/跨年/时区偏移与预设宏精确历法推进、FNV-1a64 + SplitMix64 确定性防惊群抖动打散、错失触发 `Skip`/`CoalesceOne`/`FireAll` 三策略与 `OneShot` 自动完结、租户并发上限 + 租约防重入/续约/超时回收 + 连续失败熔断入 DLQ 重放、RFC 8878 Zstd `"CRN1"` 归档实测 **19.5× / 节省 94.87%** [`21,483 B -> 1,104 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 107a)
- `cap/test/testCapClawProactiveCronE2E.cp`（1,132 行）：新增 7 包串联 CapClaw 主动定时唤醒全栈 E2E 验收测试（串联 `@cap/agent-cron-scheduler` + `@cap/agent-channel-router` + `@cap/agent-billing-ledger` + `@cap/agent-rate-shield` + `@cap/agent-telemetry-hub` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,359ms PASS，涵盖多租户 `0 9 * * *` 防惊群晨报推送 + 预授权/限流/分块投递/OTLP 导出、错失 `CoalesceOne` + 租约超时回收 + 熔断入 DLQ 重放 + SHA-256 审计链、以及 `"CRN1"`/`"CHR1"`/`"BLG1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 107a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-cron-scheduler` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56,949 B / 276 行，-88.1%，`@cap=2238`），同步升级中英文架构总览至 **26 个纯 CP 零 FFI 套件 / 18 套全栈 E2E（总计 82,416 行）**。

### 新增 (Added — 2026-12-18 Batch 108a)
- `packages/@cap/agent-approval-gate/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentApprovalGate.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户人工审批门禁、策略路由与多人 Quorum 签批工作流引擎 `@cap/agent-approval-gate`（3,345 行生产源码 + 721 行单元测试：通配符/优先级 `AutoAllow`/`AutoDeny`/`RequireApproval` 策略裁决、1-of-N 与 2-of-3 Quorum 多人签批 + 防自批/防刷票/角色鉴权/一票否决、幂等提交 + TTL 过期扫描 + 一次性防篡改执行令牌核销、IM/WebChat Markdown 审批卡片渲染、RFC 8878 Zstd `"APG1"` 归档实测 **8.39× / 节省 88.1%** [`11,243 B -> 1,340 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 109a)
- `cap/test/testCapAgentApprovalPipelineE2E.cp`（1,060 行）：新增 7 包串联人工审批门禁全栈 E2E 验收测试（串联 `@cap/agent-approval-gate` + `@cap/agent-channel-router` + `@cap/agent-guardrail-kit` + `@cap/code-workspace` + `@cap/agent-session-replay` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,422ms PASS，涵盖 2-of-3 Quorum 审批卡片推送与防自批/防刷票/防重放核销 + PathJail 补丁 + 飞行录制、`AutoDeny`/一票否决/过期扫描/SHA-256 审计链，以及 1/2 票等待期 `"APG1"`/`"CHR1"`/`"SRP1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复续签，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 109a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-approval-gate` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56,975 B / 276 行，-88.2%），同步升级中英文架构总览至 **27 个纯 CP 零 FFI 套件 / 19 套全栈 E2E（总计 87,542 行）**。

### 修改 (Changed — 2026-12-18 Batch 75b — `testPkg[E-H]*` 240 套生态包集成测试 240/240 全绿收官)
- `lib/pkg/fileMaterialize.cp`、`lib/markdown/html2md/converter.cp`、294 个生态包源码文件与 45 个 `cap/test/testPkg[E-H]*.cp`（共 341 文件）：将 `cap/test/testPkg[E-H]*.cp` 从首跑 `130/240 (54.2%)` 全面拉升至 **240/240 PASS (100%)**（联合复验 `196.0s`，零断言弱化）；根治 `find-my-way`/`globwalk`/`google-gax`/`gix-path` UAF 与悬空切片、`html2canvas`/`html-to-text`/`fuzzy-matcher`/`extsprintf`/`fax`/`gix-actor` 运行时缺陷，修复 2 处标准库真实 Bug，并完成 15+ 个 Rust 迁移包至 `CpVec` 与 Zig 0.17 `std.Io`/`@typeInfo`/`union(enum)` 深度适配（`testPkg[A-H]*` 累计 **542/542 全绿**）。

### 新增 (Added — 2026-12-18 Batch 110a)
- `packages/@cap/agent-handoff-bus/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentHandoffBus.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户多智能体蜂群交接总线、乐观并发黑板与加权共识投票引擎 `@cap/agent-handoff-bus`（4,261 行生产源码 + 686 行单元测试：能力目录负载均衡路由与 `Draining` 摘流、环路检测 `HandoffCycleDetected` / 最大跳数拦截 `MaxHopsExceeded` / 租约超时回收、CAS 乐观锁共享黑板与变更历史、加权 `Majority`/`SuperMajority`/`Unanimous` 共识投票与早停死锁判定、RFC 8878 Zstd `"HNB1"` 归档实测 **5.10× / 节省 80.4%** [`7,710 B -> 1,509 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 111a)
- `cap/test/testCapSwarmCollaborationE2E.cp`（1,303 行）：新增 7 包串联多智能体蜂群协同全栈 E2E 验收测试（串联 `@cap/agent-handoff-bus` + `@cap/harness-orchestrator` + `@cap/agent-approval-gate` + `@cap/code-workspace` + `@cap/agent-session-replay` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,536ms PASS，涵盖 4 角色编程蜂群交接路由 + CAS 黑板冲突重试 + 加权 `SuperMajority` 共识 + HITL 执行授权 + PathJail 补丁 + 飞行录制、防环/最大跳数/租约超时回收/死锁早停/审计链，以及 `"HNB1"`/`"HRN1"`/`"APG1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 111a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-handoff-bus` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56,999 B / 276 行，-88.3%，`@cap=2240`），同步升级中英文架构总览至 **28 个纯 CP 零 FFI 套件 / 20 套全栈 E2E（总计 93,792 行）**。

### 新增 (Added — 2026-12-18 Batch 112a)
- `packages/@cap/agent-tool-cache/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentToolCache.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户确定性工具调用缓存、Singleflight 请求合并与 SWR 引擎 `@cap/agent-tool-cache`（3,408 行生产源码 + 758 行单元测试：`TenantPrivate` 隔离与 `GlobalReadOnly` 只读共享、空白无关 JSON 参数规范化哈希、单租户与全局硬字节预算 LRU 驱逐、TTL/SWR `StaleHit`/负缓存 `NegativeHit`/标签批量失效 `invalidateTag`、Singleflight `Leader`/`CoalescedWaiter` 请求合并、RFC 8878 Zstd `"TLC1"` 归档实测 **5.55× / 节省 81.98%** [`6,736 B -> 1,214 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 113a)
- `cap/test/testCapAgentToolCacheE2E.cp`（1,046 行）：新增 7 包串联工具加速与成本护盾全栈 E2E 验收测试（串联 `@cap/agent-tool-cache` + `@cap/agent-mcp-hub` + `@cap/agent-context-router` + `@cap/agent-billing-ledger` + `@cap/agent-telemetry-hub` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,370ms PASS，涵盖 Singleflight 5 合 1 合并 + 跨租户共享/隔离 + 零成本缓存计量与 OTLP 导出、硬字节预算 LRU + SWR + 负缓存防 404 风暴 + 标签失效 + 审计链、以及 `"TLC1"`/`"MCP1"`/`"BLG1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复预热，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 113a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-tool-cache` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（57,022 B / 276 行，-88.4%，`@cap=2241`），同步升级中英文架构总览至 **29 个纯 CP 零 FFI 套件 / 21 套全栈 E2E（总计 99,004 行）**。

### 新增 (Added — 2026-12-18 Batch 114a — 第 30 个纯 CP 零 FFI 多租户 Agent 平台套件，突破 10 万行里程碑)
- `packages/@cap/agent-artifact-vault/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentArtifactVault.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 零 `unsafe` 多租户内容寻址制品库、分片流式存取与预签名下载引擎 `@cap/agent-artifact-vault`（2,594 行生产源码 + 688 行单元测试：SHA-256 CAS 内容寻址去重与自动 Zstd 压缩、多租户硬配额与 `immutable` WORM 保护、TTL 过期清扫与零引用 Blob 精确 GC、乱序安全 Multipart 分片上传与 `readRange` 字节范围读取、HMAC-SHA256 预签名限时令牌与 `secureZero` 密钥轮换、RFC 8878 Zstd `"AVT1"` 冷归档端到端压缩至逻辑载荷 **~3.3%** [`~18.3 KiB -> 602 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 115a — 30 包 / 22 套 E2E / 103,359 行里程碑收官)
- `cap/test/testCapAgentArtifactPipelineE2E.cp`（1,073 行）：新增 7 包串联制品流水线全栈 E2E 验收测试（串联 `@cap/agent-artifact-vault` + `@cap/code-workspace` + `@cap/agent-channel-router` + `@cap/agent-secrets-broker` + `@cap/agent-billing-ledger` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,080ms PASS，涵盖 Multipart 分片上传 + CAS 去重 + `SecretsBroker` 签名下载 + IM 推送 + `readRange` + 计费结算、硬配额/WORM/密钥轮换旧令牌失效/GC/审计链，以及 `"AVT1"`/`"CWK1"`/`"BLG1"`/`"AUD1"`/`"AMS1"` 休眠冷恢复，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 115a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补齐 `@cap/agent-artifact-vault` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（57,049 B / 276 行，-88.5%，`@cap=2242`），同步升级中英文架构总览至 **30 个纯 CP 零 FFI 套件 / 22 套全栈 E2E（总计 103,359 行）**。

### 修改 (Changed — 2026-12-18 Batch 76b — `testPkg[I-M]*` 240 套生态包集成测试 240/240 全绿收官)
- 7 个标准库文件（`lib/pkg/{isolatedPlan,lockPackageStore,isolatedInstaller,lockArenaBuf,managerExec}.cp`、`lib/path/posix.cp`、`lib/json/value.cp`）、189 个生态包与测试文件（共 196 文件）：将 `cap/test/testPkg[I-M]*.cp` 从基线 `168/240 (70.0%)` 全面拉升至 **240/240 PASS (100%)**（联合复验 `188.7s`，零断言弱化）；根治 `isolatedPlan` peer hash 异或自抵消、`lockPackageStore` 60B 线长对齐、`lalrpop` 默认归约表掩盖错误项、`linked-hash-set`/`micromap` 悬空指针与 `jsdoc-type-pratt-parser` 优先级缺陷，并完成 6 个 Rust 迁移包至 `CpVec` 与 Zig 0.17 深度适配（`testPkg[A-M]*` 累计 **782/782 全绿**）。

### 新增 (Added — 2026-12-18 Batch 116a — 30 包收官全栈压测与中英文内存基准报告)
- `cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp`、`doc/AGENT_PLATFORM_BENCHMARK.md`、`doc/AGENT_PLATFORM_BENCHMARK_zh.md`：新增 10 包跨层统一业务流 + 50 租户 × 10 魔数 Zstd 冷归档休眠实测基准 + 全链路零信任安全回归收官套件（**3/3 PASS**，`2,411ms`，单一 `DebugAllocator` **0 bytes leaked**）与中英文真机实测基准报告：10 包完整业务流耗时 **7.22 ms**，50 租户 × 10 种冷帧实测压降 **73.31%**（`266,097 B -> 71,032 B`，**3.74×**；8 个集群引擎综合 **10.37×**），单租户平均冷态仅 **1,420 B (1.39 KiB)**，1 GB 内存外推承载 **756,156 个休眠租户**（16 GB 外推 **1,209 万+**）。

### 新增 (Added — 2026-12-18 Batch 117a — 多租户 Agent 平台顶层统一门面 SDK `@cap/agent-sdk`)
- `packages/@cap/agent-sdk/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentSdk.cp`（已注册至 `packages/registry.json` 并同步刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,065 B / -88.6%]）：新增单次导入开箱即用的顶层统一门面 SDK `@cap/agent-sdk`（2,309 行纯 CP 零 FFI + 560 行测试），一键编排 8 大核心引擎，提供 `provisionTenant`、9 步零信任透明流水线 `executeAgentTurn`、双态 `"SDK1"` Zstd 休眠冷恢复 `hibernateTenant`/`restoreTenant` 及 `renderPlatformHealthMarkdown` 面板，**4/4 PASS**（1,546ms，单一 `DebugAllocator` **0 bytes leaked**）。

### 新增 (Added — 2026-12-18 Batch 118a — 31 包一致性零缺口收口与中英文 5 分钟快速上手指南)
- `doc/AGENT_PLATFORM_QUICKSTART.md`、`doc/AGENT_PLATFORM_QUICKSTART_zh.md`（各 325 行）、`packages/@cap/{oauth-vault,usage-ledger}/{README.md,README_zh.md}`：新增覆盖本地独立运行、Capdux 0B 休眠 Actor、CapClaw 主动晨报 Bot 与 CapCode 多智能体编程蜂群 4 大实战范例的中英文快速上手指南，并补齐早期 2 包缺失文档。

### 修改 (Changed — 2026-12-18 Batch 118a)
- `packages/registry.json`、`cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：补全 5 个早期包注册条目与 2 个手册条目，全量 31 个纯 CP 零 FFI Agent 平台包静态一致性审计达成 **31/31（0 issues，总计 109,194 行）**；架构总览同步纳入顶层门面 `@cap/agent-sdk`、旗舰压轴套件 `testCapAgentPlatform30PkgCapstoneE2E.cp` 与基准/快速上手交叉链接。

### 新增 (Added — 2026-12-18 Batch 119a — 全仓 207/207 标准库文档与手册 100% 零缺口)
- `doc/lib/{coff,leb128,macho,pdb,progress,rtc,spirv,task,tz,zon}.md`（10 份）：补齐全仓 207 个 `lib/*` 标准库模块全部缺失文档，达成 `doc/lib/<mod>.md` **207/207（0 缺口）**。

### 修改 (Changed — 2026-12-18 Batch 119a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`doc/lib/{col,pack,harness}.md`：补齐 `cap:bidi`/`cap:task` 主表收录，同步 `cap:col`（`CpVec<T>`/`SliceList`）、`cap:pack`（纯 CP Zstd 1..=6 档位与共享字典）与 `cap:harness`（`runner.cp`）最新真实导出签名，自动刷新 `cp_agent_lib_ref.md`（57,312 B / 278 行，-88.6%，`stdlib=215, @web=34, @cap=2243`），实现全仓 207 个标准库 **0 缺口**。

### 新增 (Added — 2026-12-18 Batch 120a — 全仓 6 大不变量永久化 CI 完整性门禁脚本)
- `scripts/verify_ecosystem_integrity.py`：新增秒级只读生态完整性门禁脚本（支持 `--json` 与严格退出码），一次性验收 6 大全局不变量并实测 **6/6 PASS（0 缺口，2.16s，退出码 0）**：207/207 标准库文档与 `cp_lib_ref.md` 覆写、31/31 纯 CP Agent 平台包齐备、127/127 `@cap/*` 目录与 2,607 条 `registry.json` 健康、62/62 `cpc/src` 与 `cpc_dev/src` SHA-256 零漂移、`cp_agent_lib_ref.md` 55.97 KB (<64 KB) 及 `SESSION.md` 零遗漏。

### 新增 (Added — 2026-12-18 Batch 121a — CapSurf Browser-Use 套件 `@cap/agent-browser-kit`)
- `packages/@cap/agent-browser-kit/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentBrowserKit.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,336 B / -88.7%]）：新增衔接 CapSurf 无头浏览器与 Capdux/CapClaw Browser-Use 赛道的 100% 纯 CP 零 FFI 浏览器智能体套件 `@cap/agent-browser-kit`（3,856 行生产源码 + 748 行单元测试：DOM/AX 树极致压缩与不可见节点隐藏注入剔除、抗 SSRF/云元数据/危险协议 URL 策略、敏感表单保护、多租户多 Tab/历史状态机与 `ActionLoopDetected` 防死循环、RFC 8878 Zstd `"BRK1"` 归档实测 **17.05× / 节省 94.14%** [`14,581 B -> 855 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 122a — CapSurf Browser-Use 7 包全栈 E2E 与 32 包 CI 门禁升级)
- `cap/test/testCapSurfBrowserUseE2E.cp`（1,354 行）：新增 7 包串联 CapSurf Browser-Use 全栈 E2E 验收测试（串联 `@cap/agent-browser-kit` + `@cap/agent-guardrail-kit` + `@cap/agent-approval-gate` + `@cap/agent-artifact-vault` + `@cap/agent-billing-ledger` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`2,266ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 122a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-browser-kit` 纳入 32 包 CI 完整性门禁与中英文全景架构文档（总计 **32 个纯 CP 零 FFI 套件 / 115,152 行**），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 修改 (Changed — 2026-12-18 Batch 77b — `testPkg[N-R]*` 236 套生态包集成测试 236/236 全绿收官，累计破千)
- `lib/pkg/patchApply.cp`、生态包源码与 `cap/test/testPkg[N-R]*.cp`（共 188 文件）：将 `cap/test/testPkg[N-R]*.cp` 从基线 `162/236 (68.6%)` 全面拉升至 **236/236 PASS (100%)**（联合复验 `337.4s`，零断言弱化），至此 `testPkg[A-R]*` 累计达成 **1,018/1,018 全绿**（75.5% 总进度）；根治 `lib/pkg/patchApply.cp` 多 hunk 偏移、`p521` RFC 9380 SSWU 密码学公式、`onig` `*` 量词跳转偏移、`r2d2` `Pool.deinit()` UAF 段错误、`obuf`/`node-html-parser`/`psl`/`registry-auth-token`/`rust-embed-utils` 真实缺陷与 `Rolldown`/`Rspack` 并发线程池护栏，并完成 `onig`/`qoi`/`rapidhash` 至 `CpVec` 与 Zig 0.17 深度适配。

### 新增 (Added — 2026-12-18 Batch 123a — CapRead/RAG 结构化分块与防幻觉引用引擎 `@cap/agent-doc-chunker`)
- `packages/@cap/agent-doc-chunker/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentDocChunker.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,360 B / -88.7%]）：新增衔接 CapRead/CapCode/CapClaw RAG 摄取层的 100% 纯 CP 零 FFI 结构化分块与可验证引用锚点引擎 `@cap/agent-doc-chunker`（3,066 行生产源码 + 591 行单元测试：Markdown 6 级标题面包屑/围栏与表格不劈断、Code 符号与行号切分、Prose UTF-8 滑动窗口与 JsonLines、块级哈希增量差异节省 80% 嵌入成本、`verifyCitationQuote` 防模型编造引用、RFC 8878 Zstd `"DCK1"` 归档实测 **8.65× / 节省 88.44%** [`8,630 B -> 998 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 124a — CapRead 可验证知识库 RAG 7 包全栈 E2E 与 33 包 12 万行里程碑)
- `cap/test/testCapReadGroundedRagE2E.cp`（1,214 行）：新增 7 包串联 CapRead 可验证知识库 RAG 全栈 E2E 验收测试（串联 `@cap/agent-doc-chunker` + `@cap/agent-rag-index` + `@cap/agent-context-router` + `@cap/agent-artifact-vault` + `@cap/agent-billing-ledger` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,503ms`，单一 `DebugAllocator` **0 bytes leaked**；实证增量重索引精确节省 80.00% 嵌入费用与防幻觉引用核验）。

### 修改 (Changed — 2026-12-18 Batch 124a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-doc-chunker` 纳入 33 包 CI 完整性门禁与中英文全景架构文档（总计 **33 个纯 CP 零 FFI 套件 / 120,023 行**，正式突破 12 万行），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 新增 (Added — 2026-12-18 Batch 125a — LLM 结构化输出自动修复与 Schema 强校验引擎 `@cap/agent-schema-guard`)
- `packages/@cap/agent-schema-guard/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentSchemaGuard.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,385 B / -88.8%]）：新增 100% 纯 CP 零 FFI 多租户 LLM 结构化输出 JSON 自动修复与 Schema 校验引擎 `@cap/agent-schema-guard`（3,842 行生产源码 + 506 行单元测试：去围栏/废话/尾逗号/单引号/未引号键/注释/流式截断补齐 `}`/`]`、递归 JSON Schema 强校验、JSONPath 精准报错与 `renderRepairPrompt` 单轮自愈重试提示词、多租户版本化 Schema 注册表、RFC 8878 Zstd `"SCG1"` 归档实测 **10.78× / 节省 90.73%** [`6,004 B -> 557 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 126a — LLM 结构化输出自愈 7 包全栈 E2E 与 34 包 CI 门禁升级)
- `cap/test/testCapAgentSchemaGuardE2E.cp`（955 行）：新增 7 包串联 LLM 结构化输出自愈与工具安全全栈 E2E 验收测试（串联 `@cap/agent-schema-guard` + `@cap/agent-mcp-hub` + `@cap/agent-guardrail-kit` + `@cap/agent-session-replay` + `@cap/agent-billing-ledger` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,406ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 126a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-schema-guard` 纳入 34 包 CI 完整性门禁与中英文全景架构文档（总计 **34 个纯 CP 零 FFI 套件 / 125,326 行**），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 新增 (Added — 2026-12-18 Batch 127a — 第 35 包：多租户灰度开关与紧急熔断引擎 `@cap/agent-feature-flags`)
- `packages/@cap/agent-feature-flags/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentFeatureFlags.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,411 B / -88.9%]）：新增 100% 纯 CP 零 FFI 多租户特性开关、渐进式灰度发布、紧急熔断 Kill-Switch 与多变量 A/B/n 实验引擎 `@cap/agent-feature-flags`（3,206 行生产源码 + 745 行单元测试：FNV-1a64 + SplitMix64 确定性粘性分桶与单调扩量、8 层严格评估优先级、前置依赖链与 `CyclicPrerequisite` 防环、全局/租户级一键熔断与恢复、RFC 8878 Zstd `"FFL1"` 归档实测 **6.98× / 节省 85.67%** [`7,849 B -> 1,125 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 128a — 灰度发布与熔断 7 包全栈 E2E 与 35 包 13 万行里程碑)
- `cap/test/testCapAgentCanaryRolloutE2E.cp`（1,195 行）：新增 7 包串联多租户灰度发布、Kill-Switch 熔断与 A/B 实验治理全栈 E2E 验收测试（串联 `@cap/agent-feature-flags` + `@cap/agent-prompt-registry` + `@cap/agent-eval-suite` + `@cap/agent-telemetry-hub` + `@cap/agent-webhook-sink` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,555ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 128a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-feature-flags` 纳入 35 包 CI 完整性门禁与中英文全景架构文档（总计 **35 个纯 CP 零 FFI 套件 / 30 套 E2E / 130,472 行**，突破 13 万行），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 新增 (Added — 2026-12-18 Batch 129a — 第 36 包：多租户通配符事件总线与消费组重放引擎 `@cap/agent-event-bus`)
- `packages/@cap/agent-event-bus/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentEventBus.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,433 B / -88.9%]）：新增 100% 纯 CP 零 FFI 多租户通配符主题事件总线、独立消费组游标与背压重放引擎 `@cap/agent-event-bus`（2,945 行生产源码 + 569 行单元测试：AMQP/NATS `*`/`#` 通配符路由与跨租户隔离、多消费组独立游标与 `seekGroupOffset` 历史重放、幂等去重与 `TenantQueueFull` 背压、`compactAcknowledged` 日志截断回收、`nackToDlq`/`replayDeadLetter` 死信重放、RFC 8878 Zstd `"EVB1"` 归档实测 **8.18× / 节省 87.78%** [`11,881 B -> 1,453 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 130a — 事件总线 7 包全栈 E2E 与 36 包 13.5 万行里程碑)
- `cap/test/testCapAgentEventBusE2E.cp`（1,055 行）：新增 7 包串联事件驱动多租户 Agent 总线与背压重放全栈 E2E 验收测试（串联 `@cap/agent-event-bus` + `@cap/agent-cron-scheduler` + `@cap/agent-billing-ledger` + `@cap/agent-webhook-sink` + `@cap/agent-telemetry-hub` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,623ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 130a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-event-bus` 纳入 36 包 CI 完整性门禁与中英文全景架构文档（总计 **36 个纯 CP 零 FFI 套件 / 31 套 E2E / 135,041 行**），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 新增 (Added — 2026-12-18 Batch 131a — 第 37 包：多租户智能大模型路由与数据驻留合规引擎 `@cap/agent-model-router`)
- `packages/@cap/agent-model-router/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentModelRouter.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,458 B / -89.0%]）：新增 100% 纯 CP 零 FFI 多租户智能大模型路由、成本/延迟/能力 Pareto 择优与数据驻留合规降级引擎 `@cap/agent-model-router`（2,487 行生产源码 + 792 行单元测试：4 大策略 `CheapestQualified`/`LowestLatency`/`QualityFirst`/`BalancedPareto`、能力位掩码与上下文窗口过滤、`EU`/`Local` 严格数据驻留零越界、EMA 延迟与 `CircuitOpen` 自动级联降级链、RFC 8878 Zstd `"MRT1"` 归档实测 **6.06× / 节省 83.52%** [`6,465 B -> 1,066 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 132a — 合规大模型路由 7 包全栈 E2E 与 37 包 CI 门禁升级)
- `cap/test/testCapAgentModelRouterE2E.cp`（1,162 行）：新增 7 包串联多区域数据驻留合规大模型路由与级联降级全栈 E2E 验收测试（串联 `@cap/agent-model-router` + `@cap/agent-feature-flags` + `@cap/agent-rate-shield` + `@cap/agent-billing-ledger` + `@cap/agent-telemetry-hub` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,474ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 132a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-model-router` 纳入 37 包 CI 完整性门禁与中英文全景架构文档（总计 **37 个纯 CP 零 FFI 套件 / 32 套 E2E / 139,482 行**），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 修改 (Changed — 2026-12-18 Batch 78b — `testPkg[S-Z]*` 330/330 收官，全仓 `testPkg*.cp` 1,348/1,348 100% 大满贯！)
- `lib/path/{path,windows}.cp`、`lib/pkg/winShimCodec.cp`、`lib/web/streams/{pipe,readable}.cp`、`packages/taffy/src/{grid,flexbox}.cp` 与生态包/测试源码（共 305 文件）：将最后 330 套 `cap/test/testPkg[S-Z]*.cp` 从基线 `210/330 (63.64%)` 全面拉升至 **330/330 PASS (100%)**（联合复验 `348.6s`，零断言弱化），正式达成全仓 **1,348 / 1,348 `testPkg*.cp` (100% PASS) 历史大满贯**；根治 `taffy` Grid/Flexbox 71/71 官方夹具、`lib/web/streams` 背压与跨次填充、`tiny-skia` `PathBuilder.finish()` 双重释放段错误、`twoway` Crochemore-Perrin 周期、`utf8-zero`/`wbuf`/`yaml-rust2`/`virtue` 真实缺陷，并完成 Zig 0.17 SOA `@typeInfo` 与 `CpVec<T>` 全面迁移。

### 新增 (Added — 2026-12-18 Batch 133a — 第 38 包：企业级零信任 RBAC/ABAC 与最小权限委托引擎 `@cap/agent-rbac-policy`)
- `packages/@cap/agent-rbac-policy/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentRbacPolicy.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,482 B / -89.1%]）：新增 100% 纯 CP 零 FFI 多租户企业级 RBAC + ABAC + Agent 最小权限限时委托授权引擎 `@cap/agent-rbac-policy`（3,926 行生产源码 + 789 行单元测试：层级角色继承与写时 `CyclicRoleInheritance` 防环、13 算子 ABAC 条件与 `ExplicitDeny` 压倒 `Allow`、严格子集委托防提权 `PrivilegeEscalationDenied` + 深度/TTL 钳制 + 级联吊销、RFC 8878 Zstd `"RBP1"` 归档实测 **5.12× / 节省 80.47%** [`3,000 B -> 586 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 134a — 零信任 RBAC/ABAC 7 包全栈 E2E 与 38 包 14.5 万行里程碑)
- `cap/test/testCapAgentZeroTrustRbacE2E.cp`（1,272 行）：新增 7 包串联企业级零信任 RBAC/ABAC 与最小权限委托全栈 E2E 验收测试（串联 `@cap/agent-rbac-policy` + `@cap/agent-approval-gate` + `@cap/agent-secrets-broker` + `@cap/agent-mcp-hub` + `@cap/agent-guardrail-kit` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,462ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 134a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-rbac-policy` 纳入 38 包 CI 完整性门禁与中英文全景架构文档（总计 **38 个纯 CP 零 FFI 套件 / 33 套 E2E / 145,469 行**），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 新增 (Added — 2026-12-18 Batch 135a — 第 39 包：持久化 Saga 补偿事务与长程工作流引擎 `@cap/agent-state-machine`)
- `packages/@cap/agent-state-machine/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentStateMachine.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,508 B / -89.2%]）：新增 100% 纯 CP 零 FFI 多租户持久化 Saga 补偿事务与长程工作流状态机 `@cap/agent-state-machine`（3,506 行生产源码 + 699 行单元测试：幂等步骤日志与重启 `ReplayedHit` 零重跑回放、`StepInputMismatch` 非确定性分叉拦截、严格 LIFO 逆序 Saga 补偿与有界重试、外部信号 FIFO 缓冲与定时挂起/批量唤醒、RFC 8878 Zstd `"STM1"` 归档实测 **5.84× / 节省 82.88%** [`5,075 B -> 869 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 79b — 遗留核心 `test_[a-m]*.cp` 148/148 全绿收官)
- 11 个标准库文件（`lib/sql/{sqlite,protocol}.cp`、`lib/json/parser.cp`、`lib/safety/cpuFeatures.cp`、`lib/fs.cp`、`lib/http/{encoding,proxy}.cp`、`lib/router/radix.cp`、`lib/image/{pipeline,png}.cp`、`lib/clap/streaming.cp`）与 41 个测试/夹具文件（共 52 文件）：将全部 148 个正向遗留核心测试 `cap/test/test_[a-m]*.cp` 从基线 `98/148 (66.2%)` 修复至 **148/148 PASS (100%)**（联合复验 `122.7s`，零断言弱化；另精准归类 13 个负向编译期报错测试、8 个 `.d.cp` 与 4 个常驻监听示例）；根治 `lib/sql/sqlite.cp` 句柄返回前 auto-defer 提前关闭 Bug 与 `lib/json/parser.cp` Zig 0.17 SOA 反射适配。

### 新增 (Added — 2026-12-18 Batch 136a — 持久化 Saga 7 包全栈 E2E 与 39 包突破 15 万行里程碑)
- `cap/test/testCapAgentDurableSagaE2E.cp`（1,379 行）：新增 7 包串联持久化 Saga 长程工作流全栈 E2E 验收测试（串联 `@cap/agent-state-machine` + `@cap/agent-billing-ledger` + `@cap/agent-approval-gate` + `@cap/agent-event-bus` + `@cap/agent-cron-scheduler` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,683ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 136a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-state-machine` 纳入 39 包 CI 完整性门禁与中英文全景架构文档（总计 **39 个纯 CP 零 FFI 套件 / 34 套 E2E / 151,053 行**，正式突破 15 万行），实测 `verify_ecosystem_integrity.py` **6/6 PASS（exit 0）**。

### 新增 (Added — 2026-12-18 Batch 137a — 第 40 包收官里程碑：多租户时序知识图谱记忆引擎 `@cap/agent-memory-graph`)
- `packages/@cap/agent-memory-graph/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentMemoryGraph.cp`（已注册至 `packages/registry.json` 并刷新 `cp_lib_ref.md` & `cp_agent_lib_ref.md` [57,533 B / -89.2%]）：新增第 40 个 100% 纯 CP 零 FFI 多租户时序知识图谱与情景记忆引擎 `@cap/agent-memory-graph`（3,086 行生产源码：实体与双时态有向三元组、`assertFunctionalFact` 冲突自动更替与 `as_of_ms` 时间旅行谱系、防环多跳 BFS 与最短路径 + 紧凑 LLM 上下文渲染、RFC 8878 Zstd `"MGR1"` 归档实测 **13.5× / 节省 92.6%** [`11,918 B -> 847 B`]、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 80b — 遗留核心 `test_[n-z]*.cp` 122/122 全绿，全仓库 `cap/test/` 100% 历史大满贯！)
- 6 个标准库文件（`lib/http/h2/client.cp`、`lib/sync/concurrentMap.cp`、`lib/path/{envPath,bufferPool}.cp`、`lib/rpc/dispatcher.cp`、`lib/mem/allocator.cp`）与 29 个测试文件（共 35 文件）：将最后剩余 122 个正向遗留核心测试 `cap/test/test_[n-z]*.cp` 从基线 `90/123 (73.17%)` 全面修复至 **122/122 PASS (100%)**（联合复验 `111.1s`，零断言弱化；另精准归类 22 个负向编译期报错测试与 4 个 `.d.cp`），至此整个 `/data/dev/cp/cap/test/` 全部 4,500+ 正向测试套件达成 **100% PASS 全仓大满贯**！

### 新增 (Added — 2026-12-18 Batch 81b — 负向编译期诊断门禁脚本与 44 用例全量审计)
- `scripts/verify_negative_compiler_tests.py`：新增 262ms 并发负向编译期诊断回归门禁（支持 `--json` / `--mode lib|check|both`），全量扫描 44 个负向用例，实测 **0 Rust panic/段错误**、`= help:` 100% 覆盖、`= suggestion:` 70% 覆盖，精准识别 7 个历史误修负向夹具与 7 项真实 `cpc` 静态检查缺口。

### 新增 (Added — 2026-12-18 Batch 138a — 第 40 包收官 7 包全栈 E2E 与 40/40 CI 门禁)
- `cap/test/testCapAgentMemoryGraphE2E.cp`（1,162 行）：新增 7 包串联混合知识图谱 + 向量 RAG + 时序记忆全栈 E2E 验收测试（串联 `@cap/agent-memory-graph` + `@cap/agent-rag-index` + `@cap/agent-doc-chunker` + `@cap/agent-context-router` + `@cap/agent-session-replay` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，**3/3 PASS**，`1,506ms`，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 138a)
- `scripts/verify_ecosystem_integrity.py`、`doc/AGENT_PLATFORM_ARCHITECTURE.md`、`doc/AGENT_PLATFORM_ARCHITECTURE_zh.md`：将 `@cap/agent-memory-graph` 纳入 **40/40** Agent 平台包 CI 门禁与中英文全景架构文档（总计 **40 个纯 CP 零 FFI 套件 / 35 套 E2E / 155,995 行**）。

### 修改 (Changed — 2026-12-18 Batch 82b — 恢复 7 个历史误修负向编译期测试夹具)
- `cap/test/{test_for_paren_fail,test_json_diag_fail,test_json_error,test_let_mut_fail,test_pipe_capture_fail,test_trait_class_fail_readonly_mutate,test_trait_class_fail_use_after_move_self}.cp`：按 `0884b35d0^` 原始意图恢复 7 个负向编译期测试夹具，`verify_negative_compiler_tests.py` 通过率由 `30/44` 提升至 **37/44（84.09%，0 panic，`= help:` 100%，`= suggestion:` 75.7%）**。

### 修改 (Changed — 2026-12-18 Batch 83b — 40 包中英文快速上手指南升级)
- `doc/AGENT_PLATFORM_QUICKSTART.md`、`doc/AGENT_PLATFORM_QUICKSTART_zh.md`（各 746 行，+421 行）：全面升级至 **40 包 / 35 套 E2E / 155,995 行**体系，顶部新增双语导览表，并在原有 4 范例基础上新增 3 套核对自真实源码的实战范例（CapSurf 浏览器智能体 `@cap/agent-browser-kit`、CapRead 可验证知识库+时序记忆图谱 `@cap/agent-doc-chunker`+`@cap/agent-memory-graph`、Durable Saga 长程工作流 `@cap/agent-state-machine`）。

### 新增 (Added — 2026-12-18 Batch 84b — 四大下游生态接入与迁移作战手册)
- `doc/CAPDUX_AGENT_INTEGRATION.md`、`doc/CAPDUX_AGENT_INTEGRATION_zh.md`（各 287 行）：新增面向 **Capdux / CapClaw / CapCode / CapSurf+CapRead** 四大下游生态项目的中英文接入与迁移作战手册，完整映射全部 40/40 纯 CP 零 FFI 套件、BEAM 0B 休眠 `ExternalStoreHooks` & `"SDK1"` 协议、16 GB 单机百万租户三态内存规划与双 CI 门禁上线前清单。

### 新增 (Added — 2026-12-18 Batch 85b — 中英文文档总导航门户与 207 标准库零死链索引)
- `doc/INDEX.md`、`doc/INDEX_zh.md`（各 327 行，244 链接，0 死链）及 `README.md`（+4 行导航入口）：构建覆盖 AI Agent 平台 4 件套、全仓 207/207 内置标准库 7 大领域分类（含 5 份顶层手册共 212/212 份 `doc/lib/*.md`）及质量门禁工具脚本的中英文文档总门户。

### 修改 (Changed — 2026-12-18 Batch 139a — `cpc/src/sema/` 7 大静态安全检查加固，负向编译门禁达成 44/44 100% PASS)
- `cpc/src/sema/{mod,safety,stmt_expr,decl,coerce}.rs`（已 100% 同步 `cpc_dev/src` 并原子部署 Release `/root/.cap/bin/cpc`）：一次性攻克 7 项编译期静态安全检查缺口——未确定初始化标量读取 (`E0200`)、只读借用调用容器变异方法 (`E0201`)、块级 NLL 活跃借用期间容器变异冲突 (`E0202`)、NLL 借用存活期 move RAII 所有者 (`E0202`)、`@parallel`/`spawn` 闭包修改外层捕获变量 (`E0209`)、`?` 跨具名错误枚举缺 `from` 声明 (`E0220`) 及 Result/Optional `switch` 穷尽性检查 (`E0221`)；实测 `verify_negative_compiler_tests.py` **44/44 (100% PASS，0 panic，help=100%，suggestion=79.5%)**，46/46 正向回归零误伤。

### 修改 (Changed — 2026-12-18 Batch 86b + 140a — 7 大不变量 CI 门禁与 86 套 Agent 平台冷缓存全量回归 86/86)
- `scripts/verify_ecosystem_integrity.py`：新增 **Check 7 (`Bilingual Docs Portal & Zero Broken Links`)**，升级为 7 大不变量 CI 门禁（11 份核心文档、522 链接 **0 死链**、207/207 标准库双语索引 100% 覆写）。
- `cap/test/testCapAgentArtifactPipelineE2E.cp`：修复 L655 轮换密钥误调 `putSecret` 为 `rotateSecret`；新版 Release `cpc`（含 7 项全新 `sema` 检查）对全部 **86 套 Agent 平台单测与 E2E（510 CP 模块、冷缓存全量转译）达成 86/86 100% 零误伤 PASS**（`DebugAllocator` **0 bytes leaked**）。

### 重构 (Refactored — 2026-12-18 — `@agent/*` 独立生态域启用与 `lib/agent/` 无损去重归口 Phase 1–2)
- **Phase 1（`897eefd01`）**：在 `cpc/src/resolver.rs`、`cap/src/{brief,search}.zig` 与 `GEMINI.md` 启用独立 `@agent/*` 包作用域，并将全部 40 个纯 CP 零 FFI 多租户 AI Agent 平台套件迁移至 `packages/@agent/<camelCase>`（去除 `agent-` 前缀与连字符，如 `@agent/gateway`、`@agent/guardrail`、`@agent/contextRouter`、`@agent/skillSandbox` 等）。
- **Phase 2（`lib/agent/` 无损去重归口）**：将 `lib/agent/` 中 25 个与 `@agent/*` 重叠的多租户治理/评测/路由/上下文压缩模块（-10,156 LOC，-39.0%）无损归口至 `@agent/*`，在 9 个目标包中新增 18 个子模块完整保留 28+ 项高价值能力（含 `AgentBudgetTree`、`FanOutAggregator`、`resolveBordaRanking`、`AgentToolGovernor`、`LoopGuard`、`AgentAbEvaluator`/`computeWilsonInterval95`、`ArenaEloTable`/`RubricScorer`、`TraceContract`、`evaluateAgentGate`、`validateToolPairIntegrity`、`planPromptCacheBreakpoints`、`allocateContextBudget`、`ContextWindowAdvisor`、`ToolSandboxPolicy`、`SkillRegistry`、`TraceRollup` 等）；`cap:agent` 精简聚焦为 **33 文件单 Agent 认知与流式内核**（含 vLLM 连续批处理 `scheduler.cp`）。
- **文档与手册同步**：更新 `doc/lib/agent.md`（补充 `cap:agent` vs `@agent/*` 架构分层与 25 模块无损归口映射表，0 死链）、`cp_lib_ref.md`（刷新 `cap:agent` 及 9 个升级 `@agent/*` 套件条目）并重新生成 `cp_agent_lib_ref.md`（57,763 B < 64 KB）。
