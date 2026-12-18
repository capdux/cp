# CP 变更日志 (CHANGELOG) - 2026-12-17 (热数据)

> 历史变更记录已完整归档至 [CHANGELOG_H.md](file:///data/dev/cp/CHANGELOG_H.md)。本文件仅保留最新活跃记录。


## 2026-12-18

### 新增 (Added)
- `lib/harness/index.cp`、`doc/lib/harness.md`、`cap/test/testCapHarness.cp`：新增纯 CP L1 通用智能体编排标准库 `cap:harness`（Plan-Execute-Critique-Verify 状态机、0B 休眠 JSON Checkpoint、Sub-Agent Fan-Out/Handoff、Loop/Budget 熔断护栏与 DeepResearch/CodingLoop/BrowserUse 三预设，6/6 PASS）。
- `cap/test/testCapZstdLevelDict.cp`：新增 `cap:pack` Zstd 可配档位与共享字典编码回归套件（3/3 PASS）。
- `doc/lib/mdns.md`：新增 `cap:mdns` 标准库文档。

### 修改 (Changed)
- `lib/pack/zstd.cp`、`lib/pack/zstdDecode.cp`、`lib/pack/index.cp`：升级为完整纯 CP RFC 8878 Zstd 编码器，新增 `zstdCompressWithLevel(1..=6)`、`zstdCompressWithDict`（支持 Raw 与 Formatted `0xEC30A437` 字典）、`zstdDecompressWithDict` / `zstdParseFormattedDict`。
- `lib/agent/compressedStore.cp`：`ZstdWarmPool` 接入 `compression_level(1..=6)` 与共享只读字典（`initWithDict` / `setSharedDict`），1,000 并发 Agent 温态内存池从 686 KB 降至 501 KB，64 会话共享字典压缩率达 28.4x（省 96.6%）。
- `cap/src/main.zig`：`cap test` / `cap fuzz` 支持多位置文件/目录参数与去重，已原子部署至 `/root/.cap/bin/cap`。
- `packages/registry.json`、`doc/lib/agent.md`、`cp_lib_ref.md`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册并刷新 `cap:mdns`、`cap:harness`、`cap:agent`（Dual-Mode Phase 1）及 `@cap/{telegram,proxyline,acp,web-push,edge-tts}` 文档与索引。

### 新增 (Added — 2026-12-18 Batch 2)
- `lib/harness/runner.cp`、`cap/test/testCapHarnessE2E.cp`：`cap:harness` Phase 2 可执行 `HarnessRunner`（集成 `BudgetGuard` / `LoopGuard` / `ZstdWarmPool` 自动 0B 休眠检查点与 `ToolRegistryBridge`，5/5 PASS，Zstd 检查点 3.34x，零泄漏 RAII）。
- `packages/@cap/repomap/{cap.json,src/index.cp}`、`cap/test/testCapRepomap.cp`：新增纯 CP 多语言零拷贝符号索引与 Token 预算裁剪渲染包 `@cap/repomap`（支持 CP/Zig/Rust/TS/JS/Python/Go/C/C++、跨文件引用计数、查询相关性排序与严格 `max_chars` 截断，6/6 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 2)
- `lib/harness/index.cp`、`doc/lib/harness.md`：重导出并文档化 Phase 2 `HarnessRunner` 与 `ToolRegistryBridge`。
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/repomap` 与 `cap:harness` 并刷新全量索引（2,586 条映射，2,229 可安装包）。

### 新增 (Added — 2026-12-18 Batch 3)
- `packages/@cap/patch/{cap.json,src/index.cp}`、`cap/test/testCapPatch.cp`：新增纯 CP Codex 风格 V4A `apply_patch` 与 Unified Diff 引擎 `@cap/patch`（1,364 行，3 级模糊上下文匹配、路径越界拦截、原子事务预检与零泄漏 RAII，7/7 PASS）。
- `packages/@cap/sandbox-policy/{cap.json,src/index.cp}`、`cap/test/testCapSandboxPolicy.cp`：新增纯 CP 多租户命令与工作区沙箱审批策略引擎 `@cap/sandbox-policy`（1,686 行，`SandboxMode` × `ApprovalMode` 矩阵、Shell 词法风险分类、租户级白/黑名单与零泄漏 RAII，5/5 PASS）。

### 修改 (Changed — 2026-12-18 Batch 3)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/patch` 与 `@cap/sandbox-policy` 并刷新索引（2,588 条映射，2,231 可安装包）。

### 新增 (Added — 2026-12-18 Batch 4)
- `cap/test/testAgentResponsesApi.cp`：新增 `cap:agent` OpenAI Responses API (`/v1/responses`) 请求构建、全量 SSE 流式事件解析、异常容错与零泄漏 RAII 回归套件（4/4 PASS）。
- `packages/@cap/lsp-client/{cap.json,src/index.cp}`、`cap/test/testCapLspClient.cp`：新增纯 CP LSP 3.17 客户端协议包 `@cap/lsp-client`（1,527 行，`Content-Length` 增量帧扫描、生命周期/定位请求构造、`LspDiagnosticStore` 多文件诊断存储与 Token 预算裁剪 LLM 修复提示格式化，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 4)
- `lib/agent/httpLlm.cp`、`lib/agent/index.cp`、`doc/lib/agent.md`：新增 `LlmProviderKind.OpenAIResponses`、`/v1/responses` 请求构建与全量 SSE 解析（支持 `instructions`、`reasoning.effort`、`previous_response_id` 与 ChatGPT OAuth Bearer Token）。
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/lsp-client` 并刷新索引（2,589 条映射，2,232 可安装包）。

### 新增 (Added — 2026-12-18 Batch 5)
- `packages/@cap/session-tree/{cap.json,src/index.cp}`、`cap/test/testCapSessionTree.cp`：新增纯 CP OpenCode 风格分支会话 DAG、Token 预算上下文折叠压缩与 Zstd 0B 休眠快照包 `@cap/session-tree`（1,270 行，Zstd 快照 12.85x，5/5 PASS，零泄漏 RAII）。
- `packages/@cap/mcp-client/{cap.json,src/index.cp}`、`cap/test/testCapMcpClient.cp`：新增纯 CP MCP `2025-03-26` JSON-RPC 2.0 客户端与多服务器工具目录包 `@cap/mcp-client`（1,520 行，Stdio + Streamable HTTP/SSE 帧解析与 OpenAI 扁平工具 Schema 导出，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 5)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/session-tree` 与 `@cap/mcp-client` 并刷新索引（2,591 条映射，2,234 可安装包）。

### 新增 (Added — 2026-12-18 Batch 6)
- `cap/test/testCapCodeStackE2E.cp`：新增 7 大编程智能体核心模块 + `cap:agent` Responses API 全栈联合 E2E 集成套件与单 `DebugAllocator` 零泄漏审计（3/3 PASS）。
- `packages/@cap/browser-use/{cap.json,src/index.cp}`、`cap/test/testCapBrowserUse.cp`：新增纯 CP Browser-Use 观测/动作循环适配包 `@cap/browser-use`（1,348 行，交互式 DOM 索引、严格 RFC 8259 动作编解码、FNV-1a 页面状态指纹防死循环与 `cap:harness` `initBrowserUse` 联动，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 6)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/browser-use` 并刷新索引（2,592 条映射，2,235 可安装包）。

### 新增 (Added — 2026-12-18 Batch 7)
- `packages/@cap/deep-research/{cap.json,src/index.cp}`、`cap/test/testCapDeepResearch.cp`：新增纯 CP 深度研究与引用核验包 `@cap/deep-research`（1,182 行，子查询分解与 `cap:harness` `FanOutBatch` 桥接、URL 规范化去重、可信度排序、幻觉引用拦截与参考文献生成，5/5 PASS，零泄漏 RAII）。
- `packages/@cap/oauth-vault/{cap.json,src/index.cp}`、`cap/test/testCapOAuthVault.cp`：新增纯 CP 多租户 OAuth 2.0 + PKCE (RFC 7636 S256) + Device Code (RFC 8628) + `HKDF-SHA256` / `ChaCha20Poly1305` 加密 Token 金库 `@cap/oauth-vault`（1,355 行，租户密钥/AAD 隔离、4 大主流 LLM OAuth 预设与 `secureZero` 析构清零，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 7)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/deep-research` 与 `@cap/oauth-vault` 并刷新索引（2,594 条映射，2,237 可安装包）。

### 新增 (Added — 2026-12-18 Batch 8)
- `packages/@cap/agent-memory/{cap.json,src/index.cp}`、`cap/test/testCapAgentMemory.cp`：新增纯 CP 多租户混合记忆检索库 `@cap/agent-memory`（1,477 行，BM25 + 稠密向量余弦相似度 RRF 融合、TTL 衰减、严格租户隔离与 Zstd 0B 休眠快照 12.21x，5/5 PASS，零泄漏 RAII）。
- `packages/@cap/agent-sse/{cap.json,src/index.cp}`、`cap/test/testCapAgentSse.cp`：新增纯 CP OpenCode 风格 Client/Server SSE 编解码器与租户事件总线 `@cap/agent-sse`（1,095 行，WHATWG SSE 增量流解析、心跳帧、`Last-Event-ID` 断线重连环形回放与类型化 Agent 事件，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 8)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/agent-memory` 与 `@cap/agent-sse` 并刷新索引（2,596 条映射，2,239 可安装包）。

### 新增 (Added — 2026-12-18 Batch 9)
- `packages/@cap/llm-router/{cap.json,src/index.cp}`、`cap/test/testCapLlmRouter.cp`：新增纯 CP 多 Provider 容灾路由、熔断器（`Closed`/`Open`/`HalfOpen`）、`429 Retry-After` 指数退避与租户 RPM/费用配额护栏包 `@cap/llm-router`（867 行，5/5 PASS，零泄漏 RAII）。
- `packages/@cap/json-schema/{cap.json,src/index.cp}`、`cap/test/testCapJsonSchema.cp`：新增纯 CP JSON Schema Draft 2020-12 校验器与 LLM 工具参数自愈诊断包 `@cap/json-schema`（1,002 行，深度限制防栈溢出、`$.path` 紧凑诊断输出，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 9)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/llm-router` 与 `@cap/json-schema` 并刷新索引（2,598 条映射，2,241 可安装包）。

### 新增 (Added — 2026-12-18 Batch 10)
- `cap/test/testCapAgentPlatformE2E.cp`：新增多租户智能体平台 7 包联合 E2E 集成测试（`@cap/oauth-vault` + `@cap/llm-router` + `@cap/json-schema` + `@cap/agent-memory` + `@cap/agent-sse` + `@cap/deep-research` + `@cap/browser-use`，单 `DebugAllocator` 0 泄漏，3/3 PASS）。
- `packages/@cap/tiktoken-lite/{cap.json,src/index.cp}`、`cap/test/testCapTiktokenLite.cp`：新增纯 CP 多语言（英文/CJK/代码/JSON 校准）O(N) Token 估算器与优先级 `PromptBudgetPacker`（`KeepFullOrDrop`/`TailTrim`/`HeadTrim`/`MiddleOut` + UTF-8 边界安全裁剪，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 10)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/tiktoken-lite` 并刷新索引（2,599 条映射，2,242 可安装包）。

### 新增 (Added — 2026-12-18 Batch 11)
- `packages/@cap/tool-exec/{cap.json,src/index.cp}`、`cap/test/testCapToolExec.cp`：新增纯 CP 受保护 LLM 工具调度器 `@cap/tool-exec`（753 行，串联 `@cap/json-schema` 参数校验、`@cap/sandbox-policy` 安全审批/路径守卫、UTF-8 中间截断输出上限与 `ToolCallTrace` 追踪，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 11)
- `cpc/src/codegen/expr/{control.rs,ops.rs}`（已同步 `cpc_dev` 并发布 Release `cpc`）：将 `std.testing.allocator` 编译期自动兼容为 `(if (@import("builtin").is_test) std.testing.allocator else std.heap.page_allocator)`，一次性解封 `cap/test/` 下 **714 个**测试文件。
- `lib/test_runner/expect.cp`：补齐 `Expectation.toBeTrue()` / `toBeFalse()` 断言（解封 25 个深度测试，`test_pg_extended_query_production_deep.cp` 2/2 PASS）。
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/tool-exec` 并刷新索引（突破 **2,600 条**映射，2,243 可安装包）。

### 新增 (Added — 2026-12-18 Batch 12)
- `packages/@cap/prompt-kit/{cap.json,src/index.cp}`、`cap/test/testCapPromptKit.cp`：新增纯 CP Prompt 模板引擎、YAML-frontmatter `SKILL.md`/`AGENTS.md` 解析注册表与防注入 XML 上下文组装包 `@cap/prompt-kit`（1,276 行，5/5 PASS，零泄漏 RAII）。
- `packages/@cap/agent-eval/{cap.json,src/index.cp}`、`cap/test/testCapAgentEval.cp`：新增纯 CP 离线 Agent 轨迹评测、声明式断言评分、无偏 `pass@k`、P50/P95 延迟与 CI Markdown/JSON 评分卡包 `@cap/agent-eval`（987 行，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 12)
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/prompt-kit` 与 `@cap/agent-eval` 并刷新索引（2,602 条映射，2,245 可安装包）。

### 新增 (Added — 2026-12-18 Batch 13)
- `packages/@cap/agent-trace/{cap.json,src/index.cp}`、`cap/test/testCapAgentTrace.cp`：新增纯 CP OpenTelemetry GenAI Semantic Conventions (`gen_ai.*`) 链路追踪与 OTLP/JSON 导出包 `@cap/agent-trace`（929 行，W3C `traceparent`、敏感密钥自动脱敏与零泄漏 RAII，5/5 PASS）。

### 修改 (Changed — 2026-12-18 Batch 13)
- `cap/test/{test_sri,test_css_primitives,test_h2_frame,test_route_params}_production_deep.cp`：消除 Zig 原生类型与变量名冲突（`test_sri_production_deep.cp` 已 3/3 PASS），并精准定位 12/15 深度测试共性根因（`cpc` 模块化代码生成误将 CP ES-module `export` 发为 Zig C-ABI `pub export`）。
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/agent-trace` 并刷新索引（2,603 条映射，2,246 可安装包）。

### 新增 (Added — 2026-12-18 Batch 14)
- `packages/@cap/usage-ledger/{cap.json,src/index.cp}`、`cap/test/testCapUsageLedger.cp`：新增纯 CP 128 位整数高精度多租户 LLM 用量计费账本 `@cap/usage-ledger`（1,368 行，缓存 Token 折扣、按模型/窗口汇总、月度配额门禁、RFC 4180 CSV/JSON 账单与 Zstd 休眠快照 6.53x，5/5 PASS，零泄漏 RAII）。

### 修改 (Changed — 2026-12-18 Batch 14)
- `cpc/src/codegen/{actor.rs,mod.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：修复 ES 模块 `export fn`/`export const` 误发 Zig C-ABI `pub export` 的共性缺陷（仅显式 `@c export` 保留 C-ABI），12/12 深度测试全部清除 `pub export` 阻断，其中 7 套件立即全绿（25 深度测试推进至 17/25 PASS）。
- `packages/registry.json`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`：注册 `@cap/usage-ledger` 并刷新索引（2,604 条映射，2,247 可安装包）。

### 修改 (Changed — 2026-12-18 Batch 15)
- `lib/css/{animation.cp,borderradius.cp}`、`lib/mem/fallbackAlloc.cp`、`lib/meta/pointerTraits.cp`、`lib/thumbhash/thumbhash.cp`、`lib/mysql/{handshake.cp,packet.cp}`、`lib/autolink/autolink.cp`：修复 Zig 0.17 `Type.Pointer` 字段变更、定长数组字面量返回、双取址 `*buf`、`&[]` 默认空切片及 GFM 括号 URL 自动链接边界缺陷，25 个 `toBeTrue` 深度标准库套件全量 **25/25 PASS**（19.65s）。

### 修改 (Changed — 2026-12-18 Batch 16)
- `lib/a2a/quorum.cp`、`lib/agent/{abEval,beam,budget,cachePlan,dag,eval,governor,modelRouter,react,sampler,scheduler,speculative,sse,toolCall,toolSchema}.cp` 与 38 个 `test_{a2a,agent}_*_production_deep.cp`：修复 Beam Search 候选截断 Bug、13 处 `*[]T` 双重借用、Zig 0.17 有符号除法与定长数组返回，A2A + Agent 深度套件 **58/58 PASS**（原 23/58）。
- `lib/http/{allow,cache/evaluator,cachekey,cookiejar,digest,earlyhints,permissions,proxyurl,retryafter,router,security,siginput,streamBuf,types,via}.cp`、`lib/pg/sqlstate.cp`、`lib/sql/pgWriter.cp` 与 25 个 `test_{pg,sql_pg,http,ws}_*_production_deep.cp`：修复 CRLF 校验顺序、RFC 8941/9421 列表拆分、SIMD 向量比较、Zig 0.17 `ArrayListUnmanaged`/`trimStart`/`@divTrunc` 与 `writeI16`，PG + HTTP + WS 深度套件 **85/85 PASS**（原 48/85）。

### 修改 (Changed — 2026-12-18 Batch 17)
- `lib/sync/onceCell.cp`、`lib/auth/x509.cp`、`lib/crypto/{shamir.cp,x25519_.cp}` 与 10 个加密/认证深度测试：修复 `const boxed` 赋值、`x509`/`shamir`/`x25519` 缺陷，Crypto/Auth/X.509/Sync 深度套件 **13/13 PASS**（原 3/13）。
- `lib/json/jsonPatch.cp`、`lib/yaml/codec.cp` 与 9 个 JSON/YAML/TOML 深度测试：修复 YAML 嵌套块映射/序列游标 Bug 与 Zig 0.17 `std.json.ObjectMap` API，JSON/YAML/TOML/Path 深度套件 **16/20 PASS**（原 8/20），并定位 `cpc` 误将结构体 `.match(arg)` 重写为正则 `arg.exec(receiver)` 的编译器缺陷。

### 修改 (Changed — 2026-12-18 Batch 18)
- `cpc/src/codegen/expr/call.rs`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：收窄 `.match(arg)` → `arg.exec(receiver)` 重写守卫（仅对 `string` 接收者 + `RegExp` 参数触发，不再误伤结构体/类 `.match()` 方法），`test_fs_router_production_deep.cp` 5/5 PASS，`test_regex.cp` 无退化。
- `lib/conf/{jsonl.cp,jsonpatch.cp}`、`lib/jsonpath/{ast.cp,eval.cp,jsonVal.cp}`、`cap/test/test_jsonpatch_production_deep.cp`：修复 JSONL 字面量严格校验、Zig 0.17 `std.json.ObjectMap` 与 `@floatFromInt`、以及 `jsonpath` 原生错误联合与引号属性解析，`test_{jsonl,jsonpatch,jsonpath}_production_deep.cp` **3/3（15/15 子测）PASS**（JSON/YAML/TOML/FS/Path 矩阵 20/20 全绿）。

### 修改 (Changed — 2026-12-18 Batch 19)
- `lib/css/`（16 文件：`border,borderimage,container,counter,effects,geometry,gradient,index,liststyle,media,sizing,supports,svg,tailwind,transform,units`）与 26 个 `test_css_*_production_deep.cp`：修复值传递 `_.*`、`@intFromFloat`、`@divTrunc`/`@rem`、`liststyle` 导出遮蔽、`media.cp` 无效媒体类型与 `transform.cp` 单位错误分类，CSS 深度套件 **59/59 PASS**（原 27/59）。
- `lib/dns/{caa,srv}.cp`、`lib/net/{quic,retry,streamMux}.cp`、`lib/pack/{tar_,zip_,zstdDecode}.cp` 与 20 个 `test_{dns,net,grpc,quic,pack,lz4,tar,zstd}_*_production_deep.cp`：修复 `zstdDecode.cp` 多帧拼接解压缓冲重试、`net/retry.cp` IEEE-754 精度容差、`dns/caa.cp` SIMD 向量比较、`quic`/`zip_` 值类型 `struct`，DNS/Net/gRPC/QUIC/Pack 深度套件 **31/31 PASS**（原 8/31）。

### 新增 (Added — 2026-12-18 Batch 20)
- `cap/test/testCpcVectorAndParentShadow.cp`：新增 `cpc` 3 项共性代码生成修复永久回归测试（4/4 PASS）。

### 修改 (Changed — 2026-12-18 Batch 20)
- `cpc/src/codegen/{actor.rs,expr/control.rs,expr/ops.rs,types/infer_cp.rs,runtime_emit.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：CPS 尾声捕获 `|p|` 改 `|__cp_parent|` 消除变量遮蔽、`@Vector` `!=` 走原生向量比较、`cp_cast_int` 支持浮点操作数 `@intFromFloat`。
- `lib/ds/{augInterval,ringhash,trie_radix_}.cp`、`lib/text/codeOutline.cp`、`lib/db/{index,bloomCuckoo,roaring}.cp` 与 15 个 `test_{obs,text,ds,bloom,ring,lru,trie}_*_production_deep.cp`：修复 `lib/db` 原始 `@import("./*.cp")`、`bloomCuckoo`/`roaring` Zig 0.17 适配与 4 个 DS/Text 缺陷，Obs/Text/DS 深度套件 **27/27 PASS**（原 12/27）。

### 新增 (Added — 2026-12-18 Batch 21)
- `cap/test/testCpcSyncTestFnAndPtrEq.cp`：新增 `cpc` 同步 `test("...", syncFn)` 与 `[*]const u8` 指针 `cp_eq` 永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 21)
- `cpc/src/codegen/{expr/call.rs,runtime_emit.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：修复同步 `test("...", syncFn)` 误生成 `syncFn_Context` 与 `cp_eq`/`cp_neq` 多指针 `[*]u8` 比较报错。
- `lib/db/{lsm,lsmSstable,wal,index}.cp`、`lib/ds/roaring.cp` 与 16 个 `test_{db,bptree,lsm,roaring,wal,redis,mysql}_*_production_deep.cp`：修复 `lsm.cp` 悬空栈指针 Bug、`lsmSstable.cp` Zig 0.17 CRC32 迁移、`wal.cp` comptime 分支配额与 `roaring.cp` 局部变量遮蔽，DB/KV/Redis/MySQL/Storage 深度套件 **22/22 PASS**（原 5/22）。

### 新增 (Added — 2026-12-18 Batch 22)
- `cap/test/testCpcLocalShadowField.cp`：新增 `cpc` 方法内局部变量遮蔽结构体字段永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 22)
- `cpc/src/codegen/{types/mod.rs,stmt.rs,actor.rs,pattern.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：完善方法内块级词法作用域保存/恢复，`is_class_field` 尊重参数与块内局部变量，根治同名局部变量被误改写为 `self.<field>` 的缺陷。
- `lib/time/{chronoOffset,chronoFormat,gcra,recurring,rrule}.cp`、`lib/geo/geom2d.cp` 与 11 个 `test_{time,cron,geo,image,gif,mediaquery}_*_production_deep.cp`：修复借用生命周期冲突、Zig 0.17 有符号整除与 `usize` 循环，Time/Date/Cron/Math/Geo/Image/Media 深度套件 **21/25 PASS**（原 8/25）。

### 修改 (Changed — 2026-12-18 Batch 23)
- `lib/geohash/geohash.cp`、`lib/lzw/lzw.cp`、`lib/mediaquery/mediaquery.cp`、`lib/png/png.cp`、`cap/test/test_{gif,png}_production_deep.cp`：修复 Geohash 极点夹紧传播算法 Bug、`lzw` 双取址、`mediaquery` 切片解引用与 `png` 错误联合返回，4/4（21/21 子测）全绿（Time/Math/Geo/Image/Media 深度矩阵 **25/25 PASS**）。
- `cap/test/test_{base32,base64,base64url,cors_policy,csrf,html_asset_scanner,web_sse_broker}_production_deep.cp`：Encoding/HTML/XML/MD/Web 深度套件 **14/17 PASS**（原 9/17），剩余 3 项 Zig 0.17 适配与 `cp_eq` `.error_union == .error_set` 支持转入 Batch 24。

### 修改 (Changed — 2026-12-18 Batch 24)
- `cpc/src/codegen/runtime_emit.rs`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`cp_eq` 新增编译期 `.error_union == .error_set` 双向解包比较支持。
- `lib/codec/base64url.cp`、`lib/csrf/token.cp`、`lib/text/hexDump.cp`、`cap/test/test_csrf_production_deep.cp`：完成 Zig 0.17 `trimEnd`/`Io.Clock`/`Io.random`/`u5` 移位迁移，3/3（15/15 子测）全绿（Encoding/HTML/XML/MD/Web 深度矩阵 **17/17 PASS**）。
- `lib/finance/ledger.cp`、`lib/semver/sort.cp`、`lib/time/uuidV7.cp` 与 7 个 `test_{glob,ledger,semver,ulid,uuid}_*_production_deep.cp`：修复 `Ledger.createAccount` 错误联合返回、`Uuid` 5 个静态构造函数缺失 `static` 与 `semver/sort` 导出签名，Finance/Science/Semver/UUID/Regex 深度矩阵 **15/15 PASS**（原 7/15）。

### 修改 (Changed — 2026-12-18 Batch 25)
- `lib/ansi/sgr.cp`、`lib/cli/{color,tableRender}.cp`、`lib/sys/{route,flightLog}.cp` 与 16 个 `test_{ansi,cli,os,proc,sys}_*_production_deep.cp`：修复 `sgr.cp` `first` 指针、`cli/color.cp` 非 C-ABI 导出、`tableRender.cp` `comptime_int`、`route.cp` 定长数组返回与 `flightLog.cp` 切片双取址，CLI/OS/Proc/Sys/ANSI 深度矩阵 **43/43 PASS**（原 23/43）。
- `lib/cbor/tag.cp` 与 6 个 `test_{bencode,cbor,msgpack,pem}_*_production_deep.cp`：Codec/Proto/CBOR/GraphQL/CSV 深度矩阵 **13/15 PASS**（原 8/15），剩余 2 项（`der` & `msgpack_rpc`）转入 Batch 26 清零。

### 修改 (Changed — 2026-12-18 Batch 26)
- `cpc/src/parser/types.rs`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`parse_base_type` 支持 `[@sizeOf(T)]u8` 等以内置表达式开头的定长数组类型。
- `lib/crypto/der.cp`、`lib/web/msgpackRpc.cp`、`cap/test/test_{der,msgpack_rpc}_production_deep.cp`：2/2（10/10 子测）全绿（Codec/Proto/CBOR/GraphQL/CSV 深度矩阵 **15/15 PASS**）。
- `lib/bundler/`（11 文件：`changedFilt,chunkPlan,chunkRename,crossChunk,cssOrder,exportScan,graph,htmlScan,jsPostprocess,lazyExport,writePlan`）与 16 个 `test_{bundler,astar}_*_production_deep.cp`：修复 Zig 0.17 `ArrayListUnmanaged.empty`、指针解引用与错误联合签名，JS/Bundler/SourceMap/A* 深度矩阵 **35/35 PASS**（原 13/35）。

### 新增 (Added — 2026-12-18 Batch 27)
- `cap/test/testCpcIndexOfAndVecAliasEq.cp`：新增 `cpc` 结构体 `.indexOf()` 免拦截与 `@Vector` 类型别名 `==`/`!=` 原生比较永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 27)
- `cpc/src/codegen/{expr/call.rs,expr/ops.rs,mod.rs,types/infer_cp.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：收窄 `.indexOf()` → `cp_index_of()` 重写守卫不拦截用户结构体方法，并完善顶层/局部 `@Vector` 类型别名的原生向量 `==`/`!=` 降级。
- `cap/test/test_slab_pool_production_deep.cp`：修复过时测试语法与静态回调签名，`pool`/`queue`/`slab_pool` **3/3 PASS**。

### 修改 (Changed — 2026-12-18 Batch 28)
- `cap/test/test_{lockfree_queue,lock,object_pool,pqueue}_production_deep.cp`：并发/锁/对象池/优先队列深度矩阵 **6/6（36/36 子测）PASS**（原 2/6）。
- `lib/which/which.cp`、`lib/shell/{seq,cdPath,rmOpts,posixast,condExpr,echo,mkdirOpts}.cp` 与 21 个 `test_{shell,wasm,ttf}_*_production_deep.cp`：修复 `Which` 5 个静态方法、Zig 0.17 `ArrayListUnmanaged.empty` 与 `rmOpts` 根目录保护顺序，Shell/WASM/PDF/Font 深度矩阵 **30/30 PASS**（原 7/30）。
- `lib/crypto/siphash.cp`、`lib/mqtt/{types,codec,topic,stream}.cp`、`lib/net/{amqp,ntp,rtp,sdp,sip,snmp,socks5_,stun}.cp`、`lib/syslog/{types,parser}.cp` 与 20 个 `test_{amqp,imap,irc,ldap,mqtt,rtp,rtsp,sdp,sip,siphash,smtp,socks5,snmp,ssh*,stun,syslog}_production_deep.cp`：修复 **SipHash-128 规范初始化 Bug**（`v1 ^= 0xee`）、MQTT 原生错误联合、Zig 0.17 `trimStart`/`trimEnd`/`@divTrunc`/`ArrayListUnmanaged.empty` 与 5 处测试向量，Wire Protocol 深度矩阵 **23/23 PASS**（原 3/23）。

### 修改 (Changed — 2026-12-18 Batch 29a)
- `lib/finance/audit.cp`、`lib/oauth2/token.cp` 与 `cap/test/test_{audit,circuit,oauth2,ratelimit,rate_token_bucket}_production_deep.cp`：修复 `audit.cp` 6 处错误联合返回签名（`: !AuditError` → `: void ! AuditError`）与 `code as u21` 转型、`oauth2/token.cp` `!?[]u8` 可选解包保留及 5 个测试语法/API 对齐，Auth/OAuth/RBAC/Audit/RateLimit 深度矩阵 **9/9 PASS**（原 4/9）。

### 新增 (Added — 2026-12-18 Batch 29b)
- `cap/test/testCpcConstArrayAndLambdaCtx.cp`：新增 `cpc` 无类型数组常量 `[]const T` 与同步 Lambda 内 `const/let ctx` 变量无遮蔽永久回归测试（4/4 PASS）。

### 修改 (Changed — 2026-12-18 Batch 29b)
- `cpc/src/codegen/{stmt.rs,expr/control.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：无类型 `const a = [...]` 发射 `: []const <Elem>` 消除 Zig const-discard 报错，同步块 Lambda 包装器内部 `ctx` 更名为 `__cp_lambda_ctx` 消除用户代码 `ctx` 重定义冲突。

### 修改 (Changed — 2026-12-18 Batch 30a)
- `lib/text/diff3.cp`、`lib/diff/{linediff,patch}.cp`、`lib/git/url.cp`、`lib/db/searchEng.cp`、`lib/unicode/{lut,utf,props,width}.cp` 与 14 个 `test_{diff*,git*,grapheme_cluster,graph*,search,unicode*}_production_deep.cp`：修复 Myers Diff `k == -d` 边界 `@intCast(-1)` 运行时崩溃（`diff3.cp`/`linediff.cp`）、`searchEng.cp` 静态调用与浮点转型、`unicode/{utf,props,width,lut}.cp` Zig 0.17 错误联合与数组类型对齐，Diff/Git/Graph/Unicode/Tar/Zip/Color/FFT/i18n/Search 深度矩阵 **27/27 PASS**（原 13/27）。

### 新增 (Added — 2026-12-18 Batch 30b)
- `cap/test/testCpcErrOptTryAndFallibleLambda.cp`：新增 `cpc` 错误联合内嵌可选 `(T?) ! E` 的 `?` 运算符保形解包与可失败 Lambda（`fn()!` / `() : !void =>`）返回类型上下文永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 30b)
- `cpc/src/{ast.rs,parser/primary.rs,parser/expr.rs,sema/type_infer.rs,codegen/runtime_emit.rs,codegen/expr/error_flow.rs,codegen/expr/control.rs,codegen/types/infer_cp.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增 `cp_is_result_ok`/`cp_unwrap_result_ok` 使 `?` 对 `E!?T` 仅传播错误并保留 `?T` 不双重解包；为 `ArrowExpr` 增加 `return_type` 字段并在代码生成时注入 `lambda_gen.current_fn_ret_ty`。

### 新增 (Added — 2026-12-18 Batch 31a)
- `cap/test/testCpcTupleReturnAndPrimCast.cp`：新增 `cpc` 元组/可选元组 `[a, b]` 返回降级与 `f64(int)`/`u21(x)` 任意位宽原语转型永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 31a)
- `cpc/src/codegen/{stmt.rs,prelude.rs,runtime_emit.rs,expr/error_flow.rs,expr/ops.rs,expr/call.rs,types/infer_cp.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增 `unwrap_target_tuple` 使 `[a, b]` 在元组/可选/错误联合目标类型下发射 Zig 元组 `.{ a, b }`；新增 `cp_cast_float` 与 `u<N>`/`i<N>`（`1<=N<=128`）函数式原语转型支持。

### 修改 (Changed — 2026-12-18 Batch 31b)
- `lib/logger/{kv,index}.cp`、`lib/ml/logreg.cp`、`lib/raft/types.cp`、`lib/sys/pipeline.cp`、`lib/time/{prometheus,promql}.cp` 与 8 个 `test_{logreg,prompt_guardrail_scanner,pipeline,prometheus,promql,raft,raft_log,skiplist}_production_deep.cp`：修复 `logger` trait 命名冲突、`logreg` 多余解引用、`raft/types` 值接收者、`pipeline` 错误联合签名、`prometheus` struct 值返回与 `promql` tagged union，Cache/Raft/Metrics/PromQL & Prompt AI 深度矩阵 **31/31 PASS**（原 22/31）。

### 新增 (Added — 2026-12-18 Batch 32a)
- `cap/test/testCpcUnaryBangQuestionAndTestTry.cp`：新增 `cpc` 前缀一元运算符 `!expr?`/`-expr?` 优先级与 `test("...", () => { ... })` 内直接 `?`/`try` 永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 32a)
- `cpc/src/{parser/expr.rs,codegen/expr/call.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：在 `parse_postfix_expr` 中优先解析后缀 `?`（同时保护 `&x?!` 与 `expr ? fallback`）使 `!expr?` 正确绑定为 `!(expr?)`；在 `test("...", () => { ... })` 降级时自动为无显式返回类型的箭头回调注入 `ErrorUnion(Void)`，支持测试体内直接使用 `?`/`try`。

### 修改 (Changed — 2026-12-18 Batch 32b)
- `lib/bpe/types.cp`、`lib/iot/llmnr.cp`、`lib/mcp/server.cp`、`lib/vector/{filtHnsw,raptor}.cp` 与 10 个 `test_{bpe,eval,llmnr,mcp*,vector*}_production_deep.cp`：修复 `BpeError` 错误集声明、`llmnr` `[4]u8` 返回、`mcp/server.cp` 模块导入与 `filtHnsw`/`raptor` 可变切片传参，MCP/BPE/Eval/FSM & Vector-RAG 深度矩阵 **41/41 PASS**（原 31/41）。

### 新增 (Added — 2026-12-18 Batch 33a)
- `cap/test/testCpcFixedArrayReturnAndImportedErr.cp`：新增 `cpc` 定长数组/可选定长数组 `[e0, e1, ...]` 返回降级与跨模块导入 `pub error` 原生错误联合（`E!T` / `T ! E`）永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 33a)
- `cpc/src/{modular.rs,codegen/mod.rs,codegen/stmt.rs,codegen/actor.rs,codegen/expr/error_flow.rs,codegen/types/mod.rs,codegen/types/map_type.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增 `unwrap_target_fixed_array` 使 `[e0, ...]` 与 `[v; N]` 在 `[N]T` / `([N]T)?` / `[N]T ! E` 下发射原生 `[N]T{ ... }`；统一 `is_error_set_name` / `is_native_error_union_err` 并传播跨模块别名导入的错误集元数据，根治导入 `E!T` 误降级为 `CpResult`。

### 修改 (Changed — 2026-12-18 Batch 33b)
- `lib/ds/staticHashMap.cp`、`lib/math/svd.cp`、`lib/ml/{kmeans,linalg,optimize}.cp` 与 9 个 `test_{ais,kmeans,linalg,line_offset_table,optimize,pca,pcap,static_hashmap,svd}_production_deep.cp`：修复 `StaticHashMap` 泛型槽位初始化、`svd`/`kmeans` 可变切片签名、`linalg`/`optimize` `usize` 循环索引与 OLS/SVD 数值测试向量，ML/Math/Tensor/Signal/Pcap 深度矩阵 **21/21 PASS**（原 12/21）。

### 修改 (Changed — 2026-12-18 Batch 34b)
- `lib/geo/{gpx,wkt}.cp`、`lib/graph/delaunay.cp`、`lib/ds/quadtree.cp` 与 8 个 `test_{can,dnp3,nmea,coap,delaunay,kdtree,quadtree,rtree}_production_deep.cp`：修复 `gpx` 空切片类型、`wkt` 嵌套结构体提升、`delaunay` 可变切片签名、`quadtree` `[4]usize` 赋值与 DNP3 IEEE 1815 CRC-16 向量，IoT/工业协议/地理空间深度矩阵 **15/15 PASS**（原 5/15）。

### 新增 (Added — 2026-12-18 Batch 34a)
- `cap/test/testCpcReExportAliasAndArrayElemType.cp`：新增 `cpc` 重导出别名隔离（`export { local as alias }`）与无类型数组字面量 `@TypeOf(...)` 元素推断永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 34a)
- `cpc/src/{modular.rs,codegen/expr/mod.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`collect_exported_env_from_module` 为带别名的重导出隔离收集并按导出别名重映射全部符号，避免覆盖同名未别名导出；无类型 `Expr::Array` 无法静态推断非字面量元素类型时发射 `@TypeOf(elem0)` 替代硬编码 `i32`。

### 修改 (Changed — 2026-12-18 Batch 35b)
- `lib/binfmt/lzh.cp`、`lib/crypto/{argon2_,blake3_}.cp`、`lib/pack/{brotli_,bwt,index,lzo}.cp`、`lib/paseto/types.cp`、`lib/zlib/codec.cp` 与 14 个 `test_{argon2,blake3,bwt,chacha20,crc,deflate,lzo,lzss,lzw,paseto,scrypt,snappy,totp_hotp,zlib}_production_deep.cp`：完成 Argon2 Zig 0.17 `pwhash.argon2` 迁移与 `fromPhcId` `static` 补齐、Blake3 指针传参、Brotli/PASETO `comptime_int` 显式类型、`zlib` `cap:deflate` 模块导入及 BWT/Deflate 测试向量修正，Compression & Cryptography 深度矩阵 **27/27 PASS**（原 11/27）。

### 新增 (Added — 2026-12-18 Batch 35a)
- `cap/test/testCpcRangeLoopUsizeAndFixedArrayAssign.cp`：新增 `cpc` 区间循环 `for (i of start..end)` 边界类型推断（`usize` 等）与定长数组 `[N]T` 字段/变量赋值 `[e0, ...]` 永久回归测试（5/5 PASS）。

### 修改 (Changed — 2026-12-18 Batch 35a)
- `cpc/src/codegen/{stmt.rs,expr/ops.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`for (i of start..end)` / `..=` 自动按边界推断整数类型（`usize`/`u64`/`i64`/`u32` 等）替代硬编码 `i32`；在语句级与表达式级赋值中引入 `generate_expr_with_expected_fixed_array`/`tuple`，使 `node.children = [a, b, c, d]` 发射原生定长数组。

### 新增 (Added — 2026-12-18 Batch 36a)
- `cap/test/testCpcCatchDiscardAndComptimeShift.cp`：新增 `cpc` `catch |_|` / 通配符捕获免发 `_ = &_;` 与 `comptime_int << runtime_shift` 移位永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 36a)
- `cpc/src/codegen/{expr/error_flow.rs,stmt.rs,runtime_emit.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`catch |_|`、`while`/`for` 通配符 `_` 捕获跳过 `_ = &_;` 发射；`cp_shl`/`cp_shr` 对未类型化 `comptime_int` 左操作数 + 运行时移位量自动提升为 `i64` 运行时求值，同时保留纯编译期移位的 `comptime_int` 语义。

### 修改 (Changed — 2026-12-18 Batch 36b)
- `lib/ml/isotonic.cp`、`lib/image/dicom.cp`、`lib/dwarf/{info,line}.cp`、`lib/parquet/{types,thrift,codec,rle}.cp` 与 12 个 `test_{arrow_ipc,avro,dex,dicom,dwarf,fat,isotonic,macho,ntfs,parquet,pe_format,perf}_production_deep.cp`：修复 **Parquet RLE/Bit-Packing 混合编码非 8 对齐缓冲刷新零填充算法 Bug**、`parquet/{types,thrift}` 缺失 `static`、`dwarf` 模块导入与 FAT/NTFS 校验向量，Binfmt/Data/FS/3D Formats 深度矩阵 **29/29 PASS**（原 17/29）。

### 修改 (Changed — 2026-12-18 Batch 37b)
- `lib/image/{avif,heif}.cp` 与 `cap/test/test_{bmp,ogg,opus,tiff}_production_deep.cp`：修复 `avif`/`heif` `readFourcc` `[4]u8` 返回与 `ogg`/`opus` 可变切片传参、`bmp`/`tiff` 测试语法对齐，Image/Audio/Video Codec 深度矩阵 **19/19 PASS**（原 13/19）。

### 新增 (Added — 2026-12-18 Batch 37a)
- `cap/test/testCpcMatchWildcardTryParenAndAsSlice.cp`：新增 `cpc` `match` 通配符 `ok(_)`/`err(_)`、`(try expr).method()` 括号保留与 `@as([]const u8, "")` 切片转型永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 37a)
- `cpc/src/{parser/pattern.rs,codegen/pattern.rs,codegen/expr/mod.rs,codegen/expr/control.rs,codegen/expr/call.rs,codegen/expr/ops.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`match` 通配符 `err(_)`/`ok(_)`/`some(_)` 跳过无效 `const _ = ...; _ = &_;`；新增 `wrap_receiver_if_needed` 为 `Member`/`Index`/`Call` 的 `try`/`catch`/`await`/二元接收者保留 `(...)`；`Expr::Cast` 将切片目标移出 `is_target_ptr` 修复 `@as([]const u8, "")` 误发 `.ptr`。

### 修改 (Changed — 2026-12-18 Batch 38b)
- `lib/net/proxyv2.cp`、`lib/mime/type.cp`、`lib/web/multipart.cp`、`lib/http/h2/{encode,stream}.cp`、`lib/http/h3/qpack.cp`、`lib/hpack/{table,codec}.cp`、`lib/cose/{types,cbor}.cp` 与 14 个 `test_{h2*,qpack,hpack,mime*,multipart*,proxy_protocol*,sse*,webauthn,websocket_frame}_production_deep.cp`：修复 `multipart.cp` 非闭合边界 EOF 误报 `MalformedPartHeader`（应为 `MissingEndBoundary`）、`proxyv2` `encodeLocal` 缺失 `static`、`mime/type.cp` Zig 0.17 `trimEnd`、`h2`/`qpack`/`hpack`/`cose` 错误联合与切片签名，Web/H2/QPACK/MIME/SSE/Proxy/WebAuthn 深度矩阵 **28/28 PASS**（原 14/28）。

### 新增 (Added — 2026-12-18 Batch 38a)
- `cap/test/testCpcOwnIdentAndGenericStructLit.cp`：新增 `cpc` 上下文关键字 `own.field` 与泛型结构体内异名泛型结构体字面量 `Inner<K, V>{}` 不误替 `@This(){}` 永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 38a)
- `cpc/src/{parser/primary.rs,codegen/actor.rs,codegen/decl_class.rs,codegen/expr/error_flow.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`Token::Own` 仅在后接合法所有权操作数时按 `Expr::Move` 解析（放行 `own.field`/`own[i]`/`own(x)`）；`generate_function_decorated` 与 `generate_class_inner` 严格保存/恢复 `current_class_name`，并仅在同名且泛型实参匹配时才将泛型结构体字面量替换为 `@This()`。

### 修改 (Changed — 2026-12-18 Batch 39b)
- `lib/net/nats.cp`、`lib/sql/{ast,lexer,mysqlAuth,mysqlExec,mysqlQuery,mysqlStmt}.cp` 与 10 个 `test_{bson,kafka_wire,nats,sql_ast,sql_escape,sql_params,sql_splitter,sql_mysql*}_production_deep.cp`：修复 `nats` Zig 0.17 `ArrayListUnmanaged.empty`、`sql/ast` `deinit` 指针接收者、`SqlError` 错误集、`mysqlAuth/Exec/Query/Stmt` 线协议读写方法与参数，SQL/MySQL/Kafka/NATS/BSON 深度矩阵 **19/19 PASS**（原 8/19）。

### 修改 (Changed — 2026-12-18 Batch 40b)
- `lib/ds/fuzzy.cp`、`lib/textdecode/textdecode.cp`、`lib/textstream/textstream.cp` 与 7 个 `test_{dotenv_escape,dotenv_parse,fuzzy,kdl,structured_headers,textdecode,textstream}_production_deep.cp`：修复 `fuzzy.cp` 可选错误联合解包、`textdecode`/`textstream` 可变切片解引用与 7 个测试套件，Text/Config/Template/Tokenizer/RAG-Chunker 深度矩阵 **31/31 PASS**（原 24/31）。

### 新增 (Added — 2026-12-18 Batch 39a)
- `cap/test/testCpcExhaustiveSwitchAndNestedStruct.cp`：新增 `cpc` 小位宽无符号整型（`u1`..`u8`）/`bool` 完备 `switch` 免发 `else => unreachable,` 与嵌套 `struct` 正常字段生成永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 39a)
- `cpc/src/{parser/container.rs,codegen/pattern.rs,codegen/decl_class.rs,codegen/mod.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`generate_switch` 检测 `u1`..`u8`/`bool` 完备覆盖后省略 `else => unreachable,`；移除 `parser/container.rs` 嵌套 `struct` 强制 `is_static = true` 覆盖并在 `decl_class.rs`/`mod.rs` 完整发射与注册嵌套容器。

### 修改 (Changed — 2026-12-18 Batch 41b)
- `lib/codec/{ksuid,nanoid,snowflake}.cp`、`lib/db/sketch.cp`、`lib/ds/bitset_.cp`、`lib/gossip/{node,types,wire}.cp`、`lib/time/hlc.cp` 与 18 个 `test_{crdt_pn,cuid2,gossip,hlc,ksuid,nanoid,snowflake,bitset*,disjoint_set,dsu,fenwick,histogram,hll,hyperloglog,segtree,sketch,tdigest}_production_deep.cp`：完成 `snowflake` Zig 0.17 `std.atomic.Mutex`/`clock_gettime` 迁移、`ksuid`/`gossip` `static` 补齐、`nanoid` `pub` 常量、`bitset_`/`sketch` 类型对齐与 `hlc` 切片签名，Distributed/ID/Probabilistic/DS 深度矩阵 **28/28 PASS**（原 10/28）。

### 新增 (Added — 2026-12-18 Batch 40a)
- `cap/test/testCpcCallArgFixedArrayAndMemberGeneric.cp`：新增 `cpc` 函数/静态/实例方法实参 `[a, b, ...]` 对 `[N]T` 定长数组降级与链式成员泛型 `cap.ds.SkipList<i64>.initWithSeed(...)` 尖括号解析永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 40a)
- `cpc/src/{codegen/expr/call.rs,parser/expr.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`call.rs` 全部实参降级统一经由 `generate_expr_for_param` 支持 `[N]T`/`([N]T)?`/元组字面量直接传参；`parser/expr.rs` 新增可回溯 `try_parse_member_generic_args` 支持 `mod.Type<T>.method(...)` / `mod.Type<T>{...}` 且零影响常规 `<` 比较。

### 修改 (Changed — 2026-12-18 Batch 42b)
- `lib/net/{cidr_,mac,ospf}.cp`、`lib/crypto/pgp.cp` 与 15 个 `test_{cidr,crl,dhcp,diameter,ipsec,ocsp,pkcs12,pkcs7,tacacs,bgp,icmp,ospf,pgp,gopher,whois}_production_deep.cp`：修复 `cidr_` `Ctx.lessThan` 缺失 `static`、`mac`/`ospf` `[N]u8` 返回与 `pgp` 可变切片签名，Network/PKI/Enterprise-Auth/Routing 深度矩阵 **27/27 PASS**（原 11/27）。

### 修改 (Changed — 2026-12-18 Batch 43b)
- `cap/test/test_{node_builtins,npm_package_name,vcard}_production_deep.cp`：迁移过时测试语法，NetCore/Shader/NPM/PIM/Markup-Escape 深度矩阵 **27/27 PASS**（原 24/27，零标准库/编译器回归）。

### 新增 (Added — 2026-12-18 Batch 41a)
- `cap/test/testCpcStructFieldFixedArrayAndZigKeywords.cp`：新增 `cpc` 结构体字段默认值/字面量 `[0; N]`/`[a, b]` 定长数组元素类型推断与 Zig 0.17 保留关键字（`packed`/`align`/`opaque`/`linksection` 等）自动转义永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 41a)
- `cpc/src/codegen/{mod.rs,stmt.rs,decl_class.rs,expr/error_flow.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`escape_zig_ident` 补全 `addrspace`/`allowzero`/`anyframe`/`callconv`/`packed`；新增 `generate_expr_with_expected_field_type` + `subst_type_simple` 接入结构体默认值与字面量字段降级。

### 新增 (Added — 2026-12-18 Batch 42a)
- `cap/test/testCpcGenericStructLitArgAndIfCaptureTry.cp`：新增 `cpc` 实参内 Zig 风格泛型结构体字面量 `Node(i32){ ... }` 与 `if (m := fallibleOptFn()?)` 保形解包永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 42a)
- `cpc/src/parser/expr.rs`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增 `is_type_like_call_callee`/`looks_like_call_struct_lit_brace`/`parse_call_struct_lit`，使实参中的 `Type(Args){ field: val }` / `Type(Args){}` 正确解析为单一 `Expr::EnumInit` 而非拆分为双实参，同时零影响小写函数调用与控制流块。

### 修改 (Changed — 2026-12-18 Batch 44b)
- `lib/crypto/merkle.cp`、`lib/ds/exactMatcher.cp`、`lib/editorconfig/editorconfig.cp`、`lib/math/ekf.cp`、`lib/net/{wgNoise,wgReplay}.cp`、`lib/sys/{edid,errnoMap}.cp` 与 12 个 `test_{eap,ebml,edf,ekf,eot,errno_map,exe_format,expr,merkle,merkle_tree,noise,wireguard}_production_deep.cp`：完成 `exactMatcher` Zig 0.17 `@Int`、`wgNoise` `X25519.KeyPair.generate(io)`、`errnoMap` `@typeInfo` 迁移，`merkle` struct 值语义、`wgReplay` `pub error WgError` 与 `ekf` Merwe UKF 数值稳定性加固，Crypto/Noise/WireGuard & E/F 深度矩阵 **30/30 PASS**（原 15/30）。

### 新增 (Added — 2026-12-18 Batch 43a)
- `cap/test/testCpcSimdVecEqAndFnPtrNoalias.cp`：新增 `cpc` SIMD `@Vector` 表达式/`@splat`/位运算 `==`/`!=` 原生降级与切片参数函数指针 `*const fn ([]const T, []T) void` 无隐式 `noalias` 冲突永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 43a)
- `cpc/src/codegen/{types/mod.rs,types/infer_cp.rs,expr/ops.rs,actor.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增递归 `is_vector_type`/`is_vector_expr` 覆盖 `@Vector`/`@splat`/`@select`/`@shuffle` 与向量运算使 `==`/`!=` 原生发射并修复 `@as(@Vector, @splat)`；移除函数定义对切片参数的自动 `noalias` 注入（保留显式 `@[noalias]`/参数 `noalias`），恢复回调指针兼容性。

### 修改 (Changed — 2026-12-18 Batch 45b)
- `lib/web/feed.cp`、`lib/ml/gmm.cp`、`lib/text/gedcom.cp`、`lib/{frontmatter,conf}/frontmatter.cp`、`lib/finance/money.cp`、`lib/math/ga.cp`、`lib/gguf/{quant,parser,builder}.cp` 与 13 个 `test_{fbx,feature_flags,flatbuf,flexbuf,fnv,frontmatter,fx,ga,gamma,gcode,gf256,gguf,gmm}_production_deep.cp`：修复 `frontmatter` YAML `#ff00ff` 行内注释误截断 Bug、`gguf` 模块导入、`gmm` `GmmConfig.default` 缺失 `static` 与 `feed`/`ga`/`gedcom`/`money` 签名，F/G 领域深度矩阵 **32/32 PASS**（原 17/32）。

### 新增 (Added — 2026-12-18 Batch 44a)
- `cap/test/testCpcForPtrArgAndComptimeEq.cp`：新增 `cpc` `for (*item of slice)` 指针捕获直传 `*const T`/`*T` 参数与编译期标量 `==`/`!=` 死分支 `@compileError` 裁剪永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 44a)
- `cpc/src/codegen/{expr/call.rs,expr/ops.rs,runtime_emit.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`generate_expr_for_param` 对 `mut_borrow_loop_vars` 传入指针/借用形参跳过自动解引用；双已知原始标量 `==`/`!=` 原生发射 `(l == r)` 并将 `cp_eq`/`cp_neq` 拆分为 `inline fn` 标量快路径 + `cp_eq_impl`，全面打通 Zig 编译期死分支裁剪。

### 修改 (Changed — 2026-12-18 Batch 46b)
- `lib/codec/{hamming,iban}.cp`、`lib/db/{hnswGraph,hnswMetric}.cp`、`lib/graph/hungarian.cp`、`lib/interchange/{value,toml/{de_parser,edit_ops,edit_parser,macros}}.cp`、`lib/math/{hmm,holt,iir}.cp`、`lib/ml/huber.cp`、`lib/net/igmp.cp`、`lib/text/highlight.cp` 与 21 个 `test_{hamming,header_value_iter,highlight,highway,hive_array,hmm,hnsw,holt,huber,human_fmt,hungarian,iban,icc,id3,idl,igmp,iir,interchange,intern,interval,interval_tree}_production_deep.cp`：修复 `hnswGraph` Zig 0.17 `@log`、`interchange/toml` 借用检查与 `value.getPath` 解引用、`highlight` 顶层切片数组与 16 个标准库文件，H/I 领域深度矩阵 **35/35 PASS**（原 14/35）。

### 新增 (Added — 2026-12-18 Batch 45a)
- `cap/test/testCpcLocalPrimitiveShadowing.cp`：新增 `cpc` 局部变量/形参/循环/捕获遮蔽 Zig 原语类型名（`u0`..`u65535`/`i0`..`i65535`/`f16`/`f32`/`c_short`）词法作用域自动重命名永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 45a)
- `cpc/src/codegen/{mod.rs,actor.rs,stmt.rs,pattern.rs,expr/{control.rs,error_flow.rs,iter_chain.rs,ops.rs,builtin.rs,call.rs}}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增词法作用域感知的 `local_renames`、`is_zig_primitive_ident`、`bind_local_zig_name` 与 `resolve_local_zig_name`，自动将遮蔽 Zig 原语的局部绑定重命名为 `__cp_v_<name>`，同时在 `in_type_expr_ctx`（含 `@as`/`@sizeOf`）零影响类型表达式。

### 新增 (Added — 2026-12-18 Batch 46a)
- `cap/test/testCpcTopLevelSliceConstAndOrelseStr.cp`：新增 `cpc` 顶层/容器/局部 `const X: []const T = [...]` 切片字面量 `&.{...}` 与 `(opt_slice ?? "")` 字符串 `orelse` 转型永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 46a)
- `cpc/src/codegen/{mod.rs,decl_class.rs,stmt.rs,expr/error_flow.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：显式切片类型声明的数组字面量初始化统一发射 `&.{ ... }`（定长 `[N]T` 保持 `.{ ... }`）；`NullCoalesce` / `QuestionFallback` 非哨兵左值配字符串字面量右值自动包裹 `@as([]const u8, ...)`。

### 修改 (Changed — 2026-12-18 Batch 47b)
- `lib/css/keyframes.cp`、`lib/image/jxl.cp`、`lib/iot/lacp.cp`、`lib/jmespath/{eval,parser}.cp`、`lib/jq/{eval,value}.cp`、`lib/libarchive/{ar,cpio,tar}.cp`、`lib/ml/{knn,lasso,louvain,lsh}.cp`、`lib/net/ldif.cp`、`lib/obs/{junit,leef}.cp` 与 17 个 `test_{jmespath,jq,keyframes,kmp_z_algo,knn,knx,l2tp,lacp,lasso,lcov_report,ldif,leef,libarchive,lldp,louvain,lsh,lu}_production_deep.cp`：修复 **JMESPath `.Flatten` 投影规范 Bug**、**Louvain Phase 2 社区聚合缺失 Bug**、`libarchive` Zig 0.17 `trimEnd` 迁移与 17 个标准库文件，J/K/L 领域深度矩阵 **30/30 PASS**（原 11/30）。

### 新增 (Added — 2026-12-18 Batch 47a)
- `cap/test/testCpcGenericPtrTypeArgAndVoidMap.cp`：新增 `cpc` Zig 泛型容器指针类型实参（`std.ArrayListUnmanaged(*Node).empty`）与 `void`-value HashMap `put(..., {})` 字面量永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 47a)
- `cpc/src/codegen/{mod.rs,decl_class.rs,actor.rs,stmt.rs,expr/{ops.rs,call.rs}}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：识别 Zig 泛型类型构造器调用并置位 `in_type_expr_ctx` 使 `*T`/`*const T` 发射为指针类型而非 `(&T)`；追踪 `void_value_zig_maps` 使 `put(..., {})` 与 `void` 形参发射 `{}` 而非 `.{}`。

### 修改 (Changed — 2026-12-18 Batch 48b)
- `lib/crypto/{minisign,murmur3}.cp`、`lib/db/mvccStore.cp`、`lib/devops/migrate.cp`、`lib/graph/{maxflow,mst}.cp`、`lib/iot/mdns.cp`、`lib/mail/{address,index}.cp`、`lib/math/{markov,nelder,newton}.cp`、`lib/ml/{mds,naivebayes}.cp`、`lib/net/nbns.cp`、`lib/science/mol2.cp`、`lib/text/mermaid.cp` 与 18 个 `test_{mail_address,makefile_parse,marc,maxflow,md_links,mds,migrate,minisign,mpeg,mseed,mst,murmur3,mvcc,naivebayes,ndjson,nelder,newton,nfa_regex}_production_deep.cp`：修复 **Minisign 二进制算法头 `"Ed"` 规范 Bug**、**Mermaid `stateDiagram-v2` 引号规范**、`ndjson` Zig 0.17 `ObjectMap` 迁移与 17 个标准库文件，M/N 领域深度矩阵 **35/35 PASS**（原 12/35）。

### 新增 (Added — 2026-12-18 Batch 48a)
- `cap/test/testCpcLambdaPtrHygieneAndMailboxImport.cp`：新增 `cpc` 同步/异步 Lambda 包装器参数 `__cp_raw_ptr` 防遮蔽与模块化 `import { Mailbox } from "cap:mail"` 直通导入永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 48a)
- `cpc/src/codegen/{expr/control.rs,runtime_emit.rs,mod.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：将 Lambda 包装器内部形参 `ptr: *anyopaque` 更名为 `__cp_raw_ptr: *anyopaque`；`emit_modular_runtime_aliases` 返回实际发射的运行时别名集合并改用 `emitted_top_decls` 去重，根治 `Mailbox` 等用户符号在模块化重导出/导入时被静默丢弃。

### 修改 (Changed — 2026-12-18 Batch 49b)
- `lib/mem/paddingChecker.cp`、`lib/pkg/cacheDir.cp`、`lib/graph/octree.cp`、`lib/geo/olc.cp`、`lib/math/{ode,particle}.cp`、`lib/otlp/model.cp`、`lib/pgwire/{codec,stream,types}.cp` 与 9 个 `test_{octree,ode,olc,particle,openmetrics,otlp,pcf,pgwire,pkg_config_version}_production_deep.cp`：完成 `paddingChecker` Zig 0.17 `field_names`/`@FieldType` 迁移、`pgwire` 模块导入与 `PgTxStatus.fromByte` `static` 补齐、`pkg/cacheDir`/`octree`/`olc`/`ode`/`particle` 签名对齐，O/P 领域（Obs/OTLP/ONNX/OpenAPI/PGWire/PicoHTTP/Pkg）深度矩阵 **35/35 PASS**（原 24/35）。

### 新增 (Added — 2026-12-18 Batch 49a)
- `cap/test/testCpcErrdeferBorrowAndRuntimeIfLit.cp`：新增 `cpc` `defer`/`errdefer` 与 `if`/`else` 借用检查隔离（根治冷缓存 `lib/ds/radix.cp` `E0203`）及运行时 `if (cond) lit1 else lit2` 数值字面量自动定型永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 49a)
- `cpc/src/{sema/stmt_expr.rs,codegen/stmt.rs,codegen/expr/control.rs,codegen/expr/ops.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：在 `defer`/`errdefer` 与 `if`/`else` 隔离 `moved_vars`/`var_borrow_sources`；新增 `generate_runtime_if_with_numeric_type` 为二元运算/复合赋值/变量声明中的运行时数值字面量 `if` 自动注入 `@as(T, ...)`。

### 修改 (Changed — 2026-12-18 Batch 50b)
- `lib/pkg/{filter,yarnLock,wsMap}.cp`、`lib/codec/punycode.cp`、`lib/ml/polyfit.cp` 与 13 个 `test_{pkg_*,polyfit,porter}_production_deep.cp`：修复 **Workspace 路径 `"./"` 规范化 Bug**（`wsMap.cp`）、**IDNA A-label 大写 `XN--` 解码 Bug**（`punycode.cp`）、`pkg/filter` Zig 0.17 `.empty` 迁移与 `yarnLock`/`polyfit` 签名，Pkg-Manager (22) & P/Q 领域 (13) 深度矩阵 **35/35 PASS**（原 18/35）。

### 新增 (Added — 2026-12-18 Batch 50a)
- `cap/test/testCpcVoidUnionLitAndEmptySliceBorrow.cp`：新增 `cpc` `void`-payload 标签联合/枚举字面量 `Msg{ .ping = {} }` 与空切片借用 `&[]` 永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 50a)
- `cpc/src/codegen/{expr/error_flow.rs,stmt.rs,expr/ops.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：识别 `union(enum)` / `enum` 无载荷或 `void` 变体字段将 `{}` 发射为 `{}` 而非 `.{}`；`Expr::Borrow` 对空 `Expr::Array` 直接返回 `&.{}` 消除 `(&&.{})` 双取址。

### 修改 (Changed — 2026-12-18 Batch 51b)
- `lib/http/router.cp`、`lib/ds/rope_.cp`、`lib/net/rip.cp`、`lib/graph/rrt.cp`、`lib/codec/roman.cp` 与 18 个 `test_{radix,reed_solomon,resolver_path_name,rfc3339_time,rip,robots_txt,roman,rope,rope_text,rrt,rtcp,rtf,rule,s3_*,safetensors,sat}_production_deep.cp`：修复 `http/router.cp` `addRoute` 所有权移动解封冷缓存、`RopeError` 错误集、`rip`/`rrt` 切片签名与 Reed-Solomon/Roman/S3/RTF 测试向量，R/S 领域深度矩阵 **35/35 PASS**（原 16/35）。

### 新增 (Added — 2026-12-18 Batch 51a)
- `cap/test/testCpcScalarMutPtrAndRepeatOp.cp`：新增 `cpc` 标量可变借用形参（`pos: *usize` / `x: *i32`）不误退化为值拷贝及 `**` 字符串/数组重复运算符（`"0" ** 8`）永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 51a)
- `cpc/src/{ast.rs,parser/{decl.rs,expr.rs},sema/type_infer.rs,codegen/{actor.rs,types/infer_cp.rs,expr/ops.rs}}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：补全 `stmt_derefs_ident`/`expr_derefs_ident` 覆盖全部 AST 变体并在 `actor.rs` 将 `RawPtr` 移出 `needs_mut_copy`；新增 `BinaryOp::Repeat`（不改动 `lexer.rs`，零影响 `**T` 指针类型）并降级为兼容 Zig 0.17 的 `comptime blk` 重复表达式。

### 新增 (Added — 2026-12-18 Batch 52a)
- `cap/test/testCpcMutSliceFieldAndQualifiedUnionCtor.cp`：新增 `cpc` 可变切片形参 `nodes: []Node` 索引字段赋值 `nodes[i].cost = v` 放行（保留 `[]const Node` `E0201` 拦截）与命名空间限定标签联合变体构造 `cap.finance.FactValue.Str("prod")` 永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 52a)
- `cpc/src/{codegen/borrow.rs,codegen/expr/call.rs,modular.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`check_mutation_allowed` 将可变切片 `Type::Array(_)` 加入可写目标白名单；`Expr::Call` 支持 `ns.Enum.Variant(arg)` 发射 `ns.Enum{ .Variant = arg }`，并在 `modular.rs` 为 `cap` 动态枢纽补齐枚举/联合定义注册。

### 修改 (Changed — 2026-12-18 Batch 52b)
- `lib/science/sdf.cp`、`lib/net/sockaddr.cp`、`lib/math/{savitzky,simplex}.cp`、`lib/graph/scc.cp`、`lib/web/sitemap.cp`、`lib/ds/skip_list_.cp`、`lib/finance/{formula,sheet}.cp` 与 15 个 `test_{sam,savitzky,scc,segment_tree,segy,sflow,sheet,shp,simhash,simplex,sitemap,skip_list,small_string,smol_str,soundex}_production_deep.cp`：修复 **Savitzky-Golay Gram 矩阵与 LOESS 零中位残差数学 Bug**（`savitzky.cp`）、`sockaddr`/`sheet` 缺失 `static`、`formula` 错误联合与 `skip_list_` Zig 0.17 编译期分支，S 领域深度矩阵 **35/35 PASS**（原 18/35）。

### 新增 (Added — 2026-12-18 Batch 53a)
- `cap/test/testCpcExpectFalseAndDiag.cp`：新增 `cap:test` `expect_false` 导出与 `cpc` `E0203` 精准 AST Span 回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 53a)
- `cpc/src/{diagnostic.rs,codegen/{mod.rs,actor.rs,stmt.rs,borrow.rs,expr/{ops.rs,error_flow.rs,call.rs}}}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：全部 11 处 `E0203` use-after-move 报错切换为 `panic_compile_error_at` 携带精确 AST `[@span:start..end]`，并在 `diagnostic.rs` 优先解析，彻底根治误报到文件首个同名变量行。
- `lib/test_runner/sdk.cp`、`lib/test.cp`：新增并重导出 `expect_false(cond: bool)` 补齐 `cap:test` 断言集。

### 修改 (Changed — 2026-12-18 Batch 53b)
- `lib/test_runner/{aggregate,coordinator}.cp`、`lib/threading/{barrier,countdownLatch,onceFlag,resetEvent,semaphore,waitGroup}.cp`、`lib/ds/suffix.cp`、`lib/math/spline.cp`、`lib/ml/{spectral,svm}.cp`、`lib/text/suffixarray.cp`、`lib/tlv/{types,oid,encoder}.cp` 与 21 个 `test_{spell,systemd_unit,threading,thrift,suffix*,stomp,tagged_ptr,spc,srec,topojson,turn,spectral,spline,svm,ts,tlv,test_runner*}_production_deep.cp`：完成 6 个 `lib/threading/*` 原语从 Zig 0.17 移除的 `std.Thread.Futex` 迁移至 `lib/sync/futex`、修复 `test_runner/aggregate` `.empty` 与 `coordinator` `totalRemaining()`、修复 `suffixarray` struct 语义与 `tlv` 错误联合，S/T 领域深度矩阵 **35/35 PASS**（原 14/35）。

### 新增 (Added — 2026-12-18 Batch 54a)
- `cap/test/testCpcImportAliasAndComptimeTypeEq.cp`：新增 `cpc` 命名导入别名隔离（`import { csrTarjanScc as tarjanScc } from "cap:graph"`）与编译期 `type == type`（`ptr.child == u8` / `T == U` / `@TypeOf(x) == u8`）死分支裁剪永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 54a)
- `cpc/src/{modular.rs,codegen/expr/ops.rs,codegen/runtime_emit.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`modular.rs` 显式命名导入别名先清理同名批量导出再绑定原符号签名，根治 `import { a as b }` 被源模块未导入的 `b` 覆盖；`ops.rs` 与 `inline fn cp_eq` 对类型比较原生发射 `==`/`!=`，打通 Zig 编译期 `@compileError` 分支裁剪。

### 新增 (Added — 2026-12-18 Batch 55a)
- `cap/test/testCpcPtrAsUsizeAndSwitchDiscard.cp`：新增 `cpc` 指针转整型 `(&x) as usize` / `ptr as usize` / `(&x) as u64` 与 `switch`/`match` 语句后紧接丢弃赋值 `* = expr;` 永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 55a)
- `cpc/src/{codegen/expr/ops.rs,parser/expr.rs,parser/stmt.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`Expr::Cast` 对 `Expr::Borrow` 及指针转整型发射 `@intFromPtr`（非 `usize` 自动走 `cp_cast_int`）；`peek_op` 禁止将 `* =` 识别为二元乘法并在 `parse_stmt_inner` 将语句级 `switch`/`match` 于 `}` 后立即收束。

### 修改 (Changed — 2026-12-18 Batch 54b)
- `lib/doc/xlsx.cp`、`lib/time/tween.cp`、`lib/db/valkey.cp`、`lib/codec/{uuencode,verhoeff}.cp`、`lib/wyhash/core.cp`、`lib/xxhash/{xxh3,xxh32,xxh64}.cp` 与 18 个 `test_{tween,uf2,union_interval,usd,uuencode,valkey,varint_leb128,vcd,verhoeff,vlq,vrrp,warc,wat,wyhash,xcf,xlsx,xorfilter,xxhash}_production_deep.cp`：修复 `xlsx` `Simd.indexOfByte`、`wyhash` 升级对齐 Zig 0.17 `std.hash.Wyhash`（final4）、`valkey` `([]const u8)?` 与 Zig 0.17 格式化元组、`xxhash` 移位定型与 `tween`/`uuencode`/`verhoeff`，T/U/V/W/X 领域深度矩阵 **40/40 PASS**（原 22/40）。

### 修改 (Changed — 2026-12-18 Batch 55b)
- `lib/attention/{kvCache,cacheAware}.cp` 与 4 个 `test_attention{,_prefix_radix_cache,_token_healing,_radix_kv_tree}_production_deep.cp`：补齐 `KvCache.init` / `CacheAwareRouter.initWithConfig` `static` 修饰与 4 个测试对齐，Attention / LLM 推理引擎深度矩阵 **35/35 PASS**（首跑 31/35，零编译器缺陷）。

### 新增 (Added — 2026-12-18 Batch 56a)
- `packages/@cap/agent-gateway/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentGateway.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 Agent 通道网关与会话路由包 `@cap/agent-gateway`（919 行：Slack/Discord/Telegram/WebChat UTF-8 安全分块、常量时间 HMAC-SHA256 & Slack `v0=` 验签与重放窗校验、每租户令牌桶限流 + 幂等去重 + 粘性 Actor 路由、Zstd 离线死信队列实测 **12.44x** 压缩率、`DebugAllocator` 零泄漏 **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 57a)
- `packages/@cap/agent-scheduler/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentScheduler.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 Agent Cron/心跳/延迟作业调度器 `@cap/agent-scheduler`（1,160 行：16B 位掩码 5 段 Cron 引擎与闰年 UTC 日历计算、FNV-1a 确定性防惊群抖动、错失窗口合并、Zstd 休眠检查点实测 60 作业 `13,928B -> 878B` **15.86x** 压缩率、`DebugAllocator` 零泄漏 **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 56b)
- `lib/binfmt/binarySchema.cp`、`lib/bloburl/bloburl.cp`、`lib/db/bplus.cp`、`lib/ds/bimap.cp`、`lib/gfx/bezier.cp`、`lib/graph/bipartite.cp`、`lib/math/{anneal,bfgs,biquad}.cp`、`lib/text/bm25Tokenizer.cp` 与 17 个 `test_{aho*,anneal,base58_check,base85,bdf,bech32,bezier,bfd,bfgs,bimap,bipartite,biquad,bitstream,bloburl,bm25,bplus}_production_deep.cp`：完成 `binarySchema` Zig 0.17 `@typeInfo`/`field_names` 迁移、`bezier` 16 段 Gauss-Legendre 弧长精度升级（`< 1e-9`）、`bimap`/`bplus`/`bm25Tokenizer` 与 10 个标准库加固，A/B 领域深度矩阵 **40/40 PASS**（原 22/40）。

### 新增 (Added — 2026-12-18 Batch 58a)
- `packages/@cap/agent-egress-relay/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentEgressRelay.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 BYO-Edge 防封号大模型出口中继与路由包 `@cap/agent-egress-relay`（983 行：ChaCha20-Poly1305 AEAD `"CRLY"` 隧道帧封解包、严格租户路由隔离、EWMA 延迟观测与 3 次连续失败熔断器、边缘节点故障切换链、Zstd `"CRA1"` 审计日志实测 **3.85x** 压缩率、`DebugAllocator` 零泄漏 **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 59a)
- `cap/test/testCpcConstRefAndCatchFallback.cp`：新增 `cpc` 表达式位置 `&ALL_CAPS_CONST` 取地址（同时保护 `&HTTP`/`&Point` 类型上下文）与 `catch` fallback 零 `cp_val` 强转永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 59a)
- `cpc/src/codegen/{mod.rs,expr/ops.rs,expr/error_flow.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增 `is_all_caps_const_ident` 并在顶层 `const` 收集、`Expr::Borrow` 与 `is_type_expr` 中区分显式类型表与全大写值常量，根治 `&DEFAULT_STOPWORDS`/`&MAX_LEN` 被误转译为 `*const CONST`；移除 `Expr::Catch` 三处多余 `cp_val(...)` 包装并对齐解包后 `payload_cp_ty`，让 Zig Peer Type Resolution 自然统一 `comptime_int`/`comptime_float`/可变切片 fallback。

### 修改 (Changed — 2026-12-18 Batch 57b)
- `lib/shell/brace.cp`、`lib/text/charsetLabel.cp`、`lib/obs/clf.cp`、`lib/ds/bplusSlottedPage.cp`、`lib/pkg/catalog.cp`、`lib/codec/code128.cp`、`lib/cel/eval.cp`、`lib/cli/compileTarget.cp`、`lib/hash/maglev.cp`、`lib/cose/{mac0,sign1}.cp`、`lib/col/index.cp` 与 17 个 `test_{bplus_tree,capnp,catalog,cef,cel,cif,circ_buf,code128,codeowners,collections,command_tag,compile_target,consistent_hash,consistent_jump,consistent_maglev,cose,coverage_options}_production_deep.cp`：修复 `lib/cel/eval.cp` 悬空指针与错误分支、`lib/cose/{mac0,sign1}.cp` 可选切片优先级、`lib/ds/bplusSlottedPage.cp` Zig 0.17 `CRC-32/ISCSI`、`lib/hash/maglev.cp` struct 导出与 `lib/col/index.cp` 缺失 re-export，B-tail/C 领域深度矩阵 **40/40 PASS**（原 20/40，31.9s）。

### 新增 (Added — 2026-12-18 Batch 60a)
- `cap/test/testCapMultiTenantAgentE2E.cp`：新增多租户 Agent 平台 5 大纯 CP 零 FFI 核心包全链路端到端集成验收测试（串联 `@cap/agent-gateway` + `@cap/oauth-vault` + `@cap/agent-egress-relay` + `@cap/agent-scheduler` + `@cap/usage-ledger`，4/4 场景 1030ms PASS，DLQ Zstd **20.22x** / Relay Audit **4.35x** / Scheduler 休眠 **8.32x**，`DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 58b)
- `lib/obs/crashRing.cp`、`lib/crypto/crc.cp`、`lib/math/cusum.cp` 与 `cap/test/test_{csr,cuckoo,cusum}_production_deep.cp`：修复 `BreadcrumbRing.iterFromOldest` 指针接收者、`crc.cp` 查找表命名、`cusum.cp` 可变切片参数 `[]ChangePoint` 与 3 个测试套件对齐，C 域非 CSS 剩余深度矩阵 **42/42 PASS**（首跑 37/42 = 88.1%，33.3s）。

### 修改 (Changed — 2026-12-18 Batch 59b)
- `lib/css/cssModules.cp`、`lib/cssmodules/cssmodules.cp` 与 `cap/test/test_cssmodules_production_deep.cp`：将输出可变切片参数统一为 `[]u8`/`[]CssModuleRef` 并移除多余解引用与切片取址，CSS 引擎深度测试矩阵 **60/60 PASS**（首跑 59/60 = 98.3%，47.0s）。

### 新增 (Added — 2026-12-18 Batch 61a)
- `cap/test/testCpcErrorSwitchElseAndTestingAlias.cp`：新增 `cpc` 合并错误集 `switch (e)` `else =>` 分支保留与 `std.testing.allocator` 链式别名自动替换永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 61a)
- `cpc/src/{codegen/{mod.rs,pattern.rs,stmt.rs,actor.rs,decl_class.rs,expr/{builtin.rs,control.rs,ops.rs}},modular.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：新增 `open_error_sets` 追踪带 `||` 合并/空变体/`@zig` 错误集并在 `is_exhaustive_enum` 排除守卫分支，根治 `switch (e) { ..., else => e }` 吞掉 `else` 分支；新增 `std_aliases`/`testing_aliases` 统一支持 `testing.allocator`/`zstd.testing.allocator` 链式别名自动替换并自动抑制 Zig `unused local constant`。

### 修改 (Changed — 2026-12-18 Batch 60b)
- `lib/codec/dct.cp`、`lib/math/dtw.cp`、`lib/ml/{dedup,dtree}.cp` 与 10 个 `test_{dct,deb,decimal_fp,dedup,dijkstra,dls,dockerfile_parse,dtree,dtw,duration_parse}_production_deep.cp`：修复 `dct`/`dtw`/`dtree` 可变切片多余 `.*` 解引用、`dedup.cp` `for (*bucket of buckets)` 双重解引用与 10 个测试套件对齐，D 域全套深度矩阵 **57/57 PASS**（首跑 47/57 = 82.5%，50.7s）。

### 新增 (Added — 2026-12-18 Batch 62a)
- `cap/test/testCpcSwitchBlockValAndMutIfPtr.cp`：新增 `cpc` `switch` 多语句块分支尾部表达式返回值与 `if (*p := opt)` 可变指针捕获传参/字段初始化/赋值/返回永久回归测试（3/3 PASS）。

### 修改 (Changed — 2026-12-18 Batch 62a)
- `cpc/src/codegen/{pattern.rs,expr/call.rs,stmt.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`pattern.rs` 新增 `generate_switch_expr_arm_body` 为值位置 `switch` 多语句块自动发射 `blk_sw_arm_N: { ... break :blk_sw_arm_N <tail>; }`；`stmt.rs` 与 `call.rs` 统一 `if/while (*cap := ...)` 的 `var_cp_types` 记录并在参数/字段/声明/赋值/返回五处免误解引用及防误标 moved。

### 修改 (Changed — 2026-12-18 Batch 61b)
- `lib/ds/zset.cp`、`lib/sys/xfs.cp`、`lib/pack/xz.cp` 与 `cap/test/test_{xdr,xfs,xz,zfs,zset}_production_deep.cp`：修复 `SortedSet.unlinkNode` 尾节点删除 `span == 0` 无符号下溢 bug、`xfs`/`xz` 可变切片参数 `[]u8` 与 5 个测试对齐，X/Y/Z 域全套深度矩阵 **24/24 PASS**（首跑 19/24 = 79.2%，16.7s）。

### 新增 (Added — 2026-12-18 Batch 63a)
- `cap/test/testCpcShiftIntCastAndExportEnumFn.cp`：新增 `cpc` 移位运算 RHS 裸 `@intCast(s)` 推导（`<<`/`>>`/`<<=`/`>>=`）与 `export fn` 非 C-ABI 普通枚举参数/返回值自动回退 `pub fn`（同时保留 C-ABI 标量/整数枚举 `pub export fn`）永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 63a)
- `cpc/src/codegen/{expr/ops.rs,actor.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：`ops.rs` 在移位运算 RHS 剥离单参数 `@intCast(inner)` 交由 `cp_shl`/`cp_shr` 内部统一推导移位宽度；`actor.rs` 新增 `is_c_abi_type` 检查全部形参与返回类型，对普通无整数 backing type 枚举、payload 枚举及非 extern 结构体自动回退 `pub fn`，避免触发 Zig `x86_64_sysv` C ABI 报错。

### 修改 (Changed — 2026-12-18 Batch 62b)
- `lib/agentmem/consolidation.cp`、`lib/a2a/{protocol,server,index}.cp` 与 `cap/test/test_{a2a,agentmem_consolidation_engine,agentmem_episode_index}_production_deep.cp`：修复 `computeRetentionScore` 饱和截断数学 bug、`lib/a2a` `std.mem.trimEnd` 迁移与 `A2aMessage` 避开运行时 `Message` 符号冲突、模块化导入与 3 个测试对齐，A2A / Agent / AgentMem 核心标准库深度矩阵 **71/71 PASS**（首跑 67/71 = 94.4%，50.8s）。

### 修改 (Changed — 2026-12-18 Batch 63b)
- `lib/binfmt/avro.cp`：将 3 处 `&OCF_MAGIC` 修正为 `OCF_MAGIC[0..]`，A 域剩余全部 33 套件 **33/33 PASS**（首跑 32/33 = 97.0%，23.6s），达成整个 A 域 140/140 全绿。

### 新增 (Added — 2026-12-18 Batch 64a)
- `packages/@cap/code-workspace/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapCodeWorkspace.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户编程智能体工作区、精准补丁与 RepoMap 引擎 `@cap/code-workspace`（1,784 行：严格租户路径沙箱与敏感文件拦截、多租户内存 VFS 与配额、多 hunk Unified Diff / SEARCH-REPLACE 原子回滚补丁、零 FFI 多语言 RepoMap 骨架与预算裁剪、Zstd `"CWK1"` 检查点快照实测 **6.56x** 压缩率、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 65a)
- `packages/@cap/code-session/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapCodeSession.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户编程智能体会话树、LSP 诊断缓存与多模型 Provider 路由器 `@cap/code-session`（1,745 行：多租户树状会话 `fork`/`rewind`/Token 预算裁剪、按 `tenant+file+hash` 失效的 LSP 诊断缓存与优先级摘要、OpenAI/Anthropic/DeepSeek/Ollama 统一路由与 3-strike 熔断降级、Zstd `"CSN1"` 休眠快照实测 **5.43x** 压缩率、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 66a)
- `cap/test/testCapCodeE2E.cp`：新增 CapCode 云端多租户编程智能体 5 大纯 CP 零 FFI 核心包全链路端到端集成验收测试（串联 `@cap/code-workspace` + `@cap/code-session` + `@cap/oauth-vault` + `@cap/agent-egress-relay` + `@cap/usage-ledger`，4/4 场景 1,324ms PASS，Workspace `"CWK1"` **6.12x** / SessionTree `"CSN1"` **4.29x**，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 67a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 5 个纯 CP 零 FFI 多租户 Agent / CapCode 核心包（`@cap/agent-gateway`、`@cap/agent-scheduler`、`@cap/agent-egress-relay`、`@cap/code-workspace`、`@cap/code-session`）完整高密度 API 契约，并通过 `scripts/gen_agent_lib_ref.py` 刷新 `cp_agent_lib_ref.md`（56.5KB / 276 行，-87.0% 压缩，`stdlib=213, @web=34, @cap=2219`）。

### 修改 (Changed — 2026-12-18 Batch 64b)
- `lib/ml/{pii,policy}.cp`、`lib/http/h2/frameTypes.cp`、`lib/web/http3.cp`、`lib/ds/merkle.cp`、`lib/sqlite.cp` 与 7 个 `test_{gre,guardrail,hjson,http2,http2_frame,http3,iscsi}_production_deep.cp`：修复 `pii.cp` IPv4 句末标点漏检与卡号后段误报电话号、`policy.cp`/`http3.cp` 值语义 `struct`、`frameTypes.cp` `static fn`、`merkle.cp`/`sqlite.cp` 全大写常量取址与 7 个测试对齐，**E–M 全段深度矩阵 385/385 终极真机验收 100% PASS**（首跑 376/385 = 97.7%，293.6s）。

### 新增 (Added — 2026-12-18 Batch 68a)
- `packages/@cap/agent-memory-sync/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentMemorySync.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 跨平台（Linux/macOS/Windows 通用）多租户热/温/冷三态内存压缩与归档同步池 `@cap/agent-memory-sync`（1,907 行：Hot 明文 / Warm `cap:pack` RFC 8878 Zstd 原地压缩驻留 / Cold `"AMS1"` 双校验归档帧、优先级 LRU 与水位线自动降级、1,000 多租户会话压测实测 `2,740,000B -> 481,537B` **82.43% 内存节省率** & **5.75x 综合压缩比**、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 69a / Hotfix CapClaw P0)
- `cpc/src/codegen/{mod.rs,decl_class.rs,pattern.rs,expr/{control.rs,builtin.rs,error_flow.rs},types/infer_cp.rs}`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：解决 `task-capclaw-20261218-cpc-switch-exhaustiveness` 与 `task-capclaw-20261218-cpc-err-import`——在合并模式（monolithic）下新增 `enum_def_variants_all`、`fn_sigs_all` 与 `ambiguous_class_names`，消除跨模块同名枚举（`SameSite`/`SystemErrno`）误报 `Non-exhaustive switch`、同名私有辅助函数（`dupeOwned` 等）误报 `Error type 'RateLimitError' cannot be automatically converted to 'DeliveryError'` 及同名类（`EntityTag`）`?` 传播误判，并补齐 `ErrorUnion(Optional)` `?` 冒泡支持。

### 新增 (Added — 2026-12-18 Batch 70a)
- `cap/test/testCpcMonolithicCollisionFix.cp`：新增 `cpc` 合并模式跨模块冲突与 `ErrorUnion(Optional)` `?` 冒泡永久回归测试（默认合并模式 `cpc` 退出码 0 + 模块化 `cap test -m` **2/2 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 70a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-memory-sync` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.5KB / 276 行，-87.1% 压缩，`@cap=2220`）。

### 新增 (Added — 2026-12-18 Batch 71a)
- `packages/@cap/harness-orchestrator/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapHarnessOrchestrator.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户长程规划 / Fan-Out / Critique-Verify / HITL 通用 Agent Harness 编排引擎 `@cap/harness-orchestrator`（1,972 行：DAG 实时环检测与并行 Fan-Out 派发、Critique `Approve`/`Revise`/`Reject` 闭环与超限自动 HITL 升级、步数/Token/成本硬预算熔断与断点保留、RFC 8878 Zstd `"HRN1"` 双校验检查点实测 **4.90x** 压缩率、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 72a)
- `cap/test/testCapHarnessFullStackE2E.cp`：新增三支柱联合全栈 E2E 集成验收测试（串联 `@cap/harness-orchestrator` + `@cap/agent-memory-sync` + `@cap/code-workspace` + `@cap/usage-ledger`，3/3 场景 1,133ms PASS，DAG Fan-Out + Critique 重写 + Hot/Warm/Cold `"HRN1"`/`"CWK1"`/`"AMS1"` 休眠唤醒 + 硬预算/HITL，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 72a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/harness-orchestrator` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.5KB / 276 行，-87.1% 压缩，`@cap=2221`）。

### 修改 (Changed — 2026-12-18 Batch 65b — A–Z 1,403 深度矩阵收官大满贯)
- `lib/paths/security.cp`、`lib/ini/properties.cp`、`lib/gfx/quat.cp`、`lib/math/{quadrature,pso,qr}.cp`、`lib/pkg/editor.cp`、`lib/sys/procstat.cp`、`lib/ws/permessageDeflate.cp`、`lib/binfmt/wasmCodec.cp`、`lib/db/{roaring,sstable}.cp`、`lib/net/{quic,sip}.cp`、`lib/ml/nmf.cp`、`lib/time/ptp.cp` 与 14 个 `test_{nfs,ssdp,nmf,pso,qr,ptp,quadrature,sstable,psf,properties_parse,pathfinding,paths,pkg_workspace_pkg_cache,quant}_production_deep.cp`：修复 `paths/security.cp` 越界拒绝分支真实 Double-Free Segfault、`properties.cp` `'\f'` 换页符解析 bug、`quat.cp` 极小夹角数值相消 bug、`quadrature.cp` 弱奇异性收敛 bug、`pkg/editor.cp` 游标更新 bug 等 16 个标准库文件与 14 个测试对齐，**N–W 全段深度矩阵 555/555 终极真机验收 100% PASS**（首跑 533/555 = 96.0%，7m30s），正式达成全仓库 **1,403/1,403 深度生产矩阵 A–Z 全绿大满贯**。

### 新增 (Added — 2026-12-18 Batch 73a)
- `packages/@cap/agent-audit-trail/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentAuditTrail.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 企业级多租户不可篡改 SHA-256 哈希链审计日志与自动凭证脱敏包 `@cap/agent-audit-trail`（1,680 行：按租户独立 SHA-256 哈希链与全链篡改检测、自动 `sk-`/`Bearer`/`ghp_`/`AKIA` 凭证脱敏管线、多维过滤查询与 NDJSON 导出、RFC 8878 Zstd `"AUD1"` 100 事件归档实测 **4.65x** 压缩比、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 74a)
- `packages/@cap/agent-mcp-hub/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentMcpHub.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 MCP 工具注册中心、三级风险门禁与 JSON-RPC 2.0 路由池 `@cap/agent-mcp-hub`（2,235 行：全局共享只读 Schema 池支持 1,000+ 租户零拷贝引用、`ReadOnly`/`Mutating`/`Destructive` 三级风险与 HITL/限流门禁、标准 MCP `tools/list` & `tools/call` 编解码、RFC 8878 Zstd `"MCP1"` 快照实测 **14.59x** 压缩比节省 93.15% 空间、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 74a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-audit-trail` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.5KB / 276 行，-87.2% 压缩）。

### 新增 (Added — 2026-12-18 Batch 75a)
- `cap/test/testCapAgentGovernanceE2E.cp`：新增企业级多租户 Agent 安全治理全链路集成测试（串联 `@cap/agent-mcp-hub` + `@cap/agent-audit-trail` + `@cap/harness-orchestrator` + `@cap/agent-memory-sync` + `@cap/usage-ledger`，3/3 场景 1,116ms PASS，`"AUD1"` 3.76x / 端到端 `"AMS1"` 2.62x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 75a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-mcp-hub` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.6KB / 276 行，-87.2% 压缩，`@cap=2223`）。

### 新增 (Added — 2026-12-18 Batch 76a)
- `packages/@cap/agent-prompt-registry/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentPromptRegistry.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户版本化提示词模板库、安全变量插值与确定性 A/B 灰度发布包 `@cap/agent-prompt-registry`（1,748 行：全局只读公共池 + 租户不可变 SHA-256 版本链与多级标签回滚、`{{var}}`/`{{var|default}}` 安全插值与高危边界符防注入转义、FNV-1a 确定性 A/B 灰度分流与实验指标、RFC 8878 Zstd `"PRM1"` 归档实测 **3.13x**、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 77a)
- `packages/@cap/agent-skill-sandbox/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentSkillSandbox.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户技能插件最小权限能力沙箱包 `@cap/agent-skill-sandbox`（1,530 行：全局只读技能目录支持 1,000+ 租户零拷贝共享、权限位掩码交集与精确/通配域名白名单校验、Kahn 确定性拓扑依赖 DAG 与环检测、RFC 8878 Zstd `"SKL1"` 归档实测 **6.34x** 节省 84.2%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 77a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-prompt-registry` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.6KB / 276 行，-87.3% 压缩）。

### 新增 (Added — 2026-12-18 Batch 78a)
- `cap/test/testCapClawSkillsPromptsE2E.cp`：新增 CapClaw 技能沙箱 + 提示词灰度 + 安全审计全链路端到端验收测试（串联 `@cap/agent-skill-sandbox` + `@cap/agent-prompt-registry` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,079ms PASS，端到端 `"AMS1"` 2.15x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 78a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-skill-sandbox` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.6KB / 276 行，-87.3% 压缩，`@cap=2225`）。

### 修改 (Changed — 2026-12-18 Batch 66b — 全仓库核心生态 1,051 套件回归全绿)
- `packages/url/src/{parser,quirks}.cp`、`packages/bstr/src/index.cp`、`packages/@cap/mcp-client/src/index.cp`、`packages/{crypto-bigint,curve25519-dalek,didyoumean,shlex,validator}/src/index.cp`、`packages/playwright/src/dispatchers.cp`、`lib/test_runner/{expect,sdk}.cp`、`lib/http/byterange.cp`、`lib/task/vfs.cp`（`globFiles` 基目录收窄提速 **91x**：`100.2s -> 1.09s`）与 8 个测试套件：全仓库 `testCpc*` (**36/36**)、`testCap*` (**927/927**)、B 域深度矩阵 (**88/88**) 联合真机验收 **1,051/1,051 (100% PASS)**。

### 新增 (Added — 2026-12-18 Batch 79a)
- `packages/@cap/agent-eval-suite/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentEvalSuite.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 AI Agent 离线/在线评测基准、对数空间精确无偏 `Pass@k` 与版本回归门禁包 `@cap/agent-eval-suite`（2,158 行：6 类确定性断言与工具序列匹配、`Pass`/`Warn`/`BlockRelease` 回归阻断与逐用例明细、Markdown Scorecard 导出、RFC 8878 Zstd `"EVL1"` 归档实测 **8.30x** 节省 87.95%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 67b — AI Agent/A2A/Attention 驼峰核心单元测试 32/32 全绿)
- `lib/a2a/{gossipHealth,handoffGate,routePolicy}.cp`、`lib/agent/evalJudge.cp`、`lib/agentmem/{goalTree,loopGuard,playbook,reflexion,scratchpad,toolHistory}.cp`、`lib/attention/{beamSearch,cacheAware,flashDecode,kvCompactor,quantAwq,quantKivi,rmsNorm}.cp`（17 个标准库文件）与 29 个 `test{A2a,Agent,Attention}*.cp`：补齐 5 处 `static` 方法修饰、修复 4 处 `*usize` 游标回写解引用 `pos.*`、清理 10 处切片实参多余 `*` 并对齐全部测试语法，核心 AI 驼峰测试矩阵从首跑 **3/32 (9.4%) → 32/32 (100% PASS, 29.3s)**。

### 新增 (Added — 2026-12-18 Batch 80a)
- `cap/test/testCapAgentPlatformReleaseGateE2E.cp`：新增多租户 Agent 提示词发布质量门禁 + 自动回滚 + 不可篡改审计全链路 E2E 验收测试（串联 `@cap/agent-eval-suite` + `@cap/agent-prompt-registry` + `@cap/agent-audit-trail` + `@cap/agent-memory-sync`，3/3 场景 1,326ms PASS，`"EVL1"` 3.98x / `"AUD1"` 3.59x / 端到端 `"AMS1"` 2.97x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 80a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-eval-suite` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.6KB / 276 行，-87.4% 压缩，`@cap=2226`）。

### 修改 (Changed — 2026-12-18 Batch 68b — 101 个 RustRefSuite 黄金对标套件 100% PASS)
- `lib/conf/value.cp`、`lib/jwt/claims.cp`、`lib/pack/gzip.cp` 与 `cap/test/test{DnsWire,TextDiff}RustRefSuite.cp`：修复 `ConfValue.getPath`/`clone` 值拷贝 `_.*`、`JwtHeader`/`JwtClaims.parseJson` 静态调用、`gzip.cp` 默认参数字面量消除跨模块隐式常量依赖，全仓库 **101/101 `test*RustRefSuite.cp` 黄金对标套件 100% PASS**（首跑 95/101 = 94.1%，132.0s）。

### 新增 (Added — 2026-12-18 Batch 81a)
- `packages/@cap/agent-context-router/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentContextRouter.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 Prompt Prefix Cache 命中规划、精确+3-gram Jaccard 语义响应缓存与自适应上下文裁剪包 `@cap/agent-context-router`（1,736 行：SHA-256 前缀指纹稳定/漂移检测、租户+模型物理隔离语义缓存与 TTL/LRU 驱逐、工具输出头尾保留自适应裁剪、RFC 8878 Zstd `"CTX1"` 归档实测 **11.1x** 体积缩减 91.01%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 82a)
- `cap/test/testCapAgentCostOptimizationE2E.cp`：新增多租户大模型成本与上下文优化全链路 E2E 验收测试（串联 `@cap/agent-context-router` + `@cap/usage-ledger` + `@cap/agent-memory-sync` + `@cap/agent-audit-trail`，3/3 场景 1,282ms PASS，`"CTX1"` 4.05x / `"AUD1"` 3.54x / 端到端 `"AMS1"` 3.31x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 82a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-context-router` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.7KB / 276 行，-87.4% 压缩，`@cap=2227`）。

### 修改 (Changed — 2026-12-18 Batch 69b — Bundler & CLI 驼峰核心单元测试 30/30 全绿)
- `lib/bundler/{chunkCodeEmit,chunkEmitPool,cssChunkEmit,diskCache,jsChunkResult,workerPoolPlan}.cp`、`lib/cli/{interactiveUpdate,pkgUnlink,securityScan,shellCompletions,projectScaffold}.cp`（11 个标准库文件）与 5 个 `test{Bundler*,Cli*}.cp`：修复 10 个模块共 54 处辅助函数 Zig 0.17 错误集收敛、修复 `projectScaffold.cp` 保留名（`node_modules`/`cap_modules`/`favicon.ico`）归一化绕过真实 bug 及 5 个测试对齐，Bundler & CLI 驼峰套件 **30/30 PASS**（首跑 16/30 = 53.3%，23.0s）。

### 新增 (Added — 2026-12-18 Batch 83a)
- `packages/@cap/agent-rag-index/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentRagIndex.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户混合检索 RAG 引擎 `@cap/agent-rag-index`（1,941 行：UTF-8 安全滑动分块 + Okapi BM25 词法索引、Int8 对称量化向量 4x 内存压缩节省 75.00% 且余弦误差 `< 0.02`、RRF 混合融合重排、多租户隔离与锁定全局共享只读库、RFC 8878 Zstd `"RAG1"` 归档实测 **6.37x** 节省 84.29%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 修改 (Changed — 2026-12-18 Batch 70b — Web/CSS/JS/Net 驼峰核心单元测试 63/63 全绿)
- `lib/test_runner/sdk.cp`、`lib/test.cp`（新增并导出 `expectError`）、`lib/css/{fallback,supports}.cp`（修复 `lch(` 误匹配 `oklch(` 与自定义属性空白裁切）、`lib/js/{tsMetadata,useDirective}.cp`（修复 TS `m_none` 归约与 `"use client" + x;` 词法边界）与 24 个 `test{Css*,Web*,Js*,Net*}.cp`：Web / CSS / JS / Net 核心引擎驼峰套件 **63/63 PASS**（首跑 32/63 = 50.8%，74.9s）。

### 新增 (Added — 2026-12-18 Batch 84a)
- `cap/test/testCapAgentRagContextE2E.cp`：新增多租户混合 RAG + 上下文缓存优化 + 三态休眠全栈 E2E 验收测试（串联 `@cap/agent-rag-index` + `@cap/agent-context-router` + `@cap/agent-memory-sync` + `@cap/agent-audit-trail`，3/3 场景 2,580ms PASS，`"RAG1"` 3.73x / `"CTX1"` 4.03x / `"AUD1"` 3.40x / 端到端 `"AMS1"` 3.21x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 84a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-rag-index` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.7KB / 276 行，-87.5% 压缩，`@cap=2228`）。

### 新增 (Added — 2026-12-18 Batch 85a)
- `packages/@cap/agent-telemetry-hub/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentTelemetryHub.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户分布式 Trace/Span 树、原地堆排序精确 P50/P95/P99 分位数、SLA 告警规则引擎与 OTLP JSON 导出包 `@cap/agent-telemetry-hub`（1,809 行：有界环形 Span 缓冲与前序调用树重建、全局/租户级 SLA 告警、OTLP/JSON 导出、RFC 8878 Zstd `"TEL1"` 100 Span 归档实测节省 82.24% / 5.54x、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 86a)
- `cap/test/testCapAgentPlatformTelemetryE2E.cp`：新增多租户 AI Agent 平台全链路可观测性与告警闭环 E2E 验收测试（串联 `@cap/agent-telemetry-hub` + `@cap/agent-gateway` + `@cap/agent-rag-index` + `@cap/agent-context-router` + `@cap/usage-ledger` + `@cap/agent-memory-sync`，3/3 场景 1,206ms PASS，`"TEL1"` 4.65x 节省 79.26%，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 86a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-telemetry-hub` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.7KB / 276 行，-87.5% 压缩，`@cap=2229`）。

### 修改 (Changed — 2026-12-18 Batch 71b — DB/PG/MySQL/MCP/Prompt/Shell/Vector 驼峰核心单元测试 85/85 全绿)
- `lib/vector/{sq8Quant,lateChunk,multiVec,semanticDedup}.cp`（修复 `sq8Quant` 64-bin 分箱 Off-by-One 截断 bug）、`lib/prompt/{toolCallParser,cotParser,toolGraph,toolRouter}.cp`（修复 `toolCallParser` 非 JSON 代码块闭合误识别状态机 bug）、`lib/pgwire/pgDate.cp`（`@divFloor`）、`lib/shell/ioChannels.cp`（`findHandle` 可选解包）、`lib/mcp/{authScope,rateQuota,progress,promptCatalog,resourceCache,rootsSync}.cp`（16 个标准库文件）与 41 个 `test{Db*,Mcp*,Mysql*,Pgwire*,Prompt*,Vector*}.cp`：核心数据库/MCP/Prompt/Vector 驼峰测试矩阵 **85/85 PASS**（首跑 41/85 = 48.2%，64.9s）。

### 新增 (Added — 2026-12-18 Batch 87a)
- `packages/@cap/agent-tenant-quota/{cap.json,src/index.cp,README.md,README_zh.md}`、`cap/test/testCapAgentTenantQuota.cp`（已注册至 `packages/registry.json`）：新增 100% 纯 CP 零 FFI 多租户 5 维硬配额总控闸门 `@cap/agent-tenant-quota`（1,503 行：并发槽位租约与僵尸超时回收、60s RPM、热/温内存与存储配额、UTC 跨天日预算自动重置、集群过载 `Enterprise > Pro > Free` 分级泄流保护、RFC 8878 Zstd `"QTA1"` 50 租户归档实测 **7.03x** 缩减 85.78%、`DebugAllocator` **0 bytes leaked** **5/5 PASS**）。

### 新增 (Added — 2026-12-18 Batch 88a)
- `cap/test/testCapAgentQuotaMemoryTelemetryE2E.cp`：新增配额反压 + `TieredMemoryPool` Zstd 压缩释放水位（实测 `34,632B -> 1,500B` **95.67% RAM 节省 / 23.09x**）+ 集群过载优先级保护 + 遥测审计联动 E2E 验收测试（3/3 场景 1,397ms PASS，`"QTA1"` 5.80x / `"TEL1"` 4.30x / `"AUD1"` 2.90x，单一 `DebugAllocator` **0 bytes leaked**）。

### 修改 (Changed — 2026-12-18 Batch 88a)
- `cp_lib_ref.md`、`cp_agent_lib_ref.md`：补齐 `@cap/agent-tenant-quota` 全部真实导出 API 契约并自动刷新 `cp_agent_lib_ref.md`（56.7KB / 276 行，-87.5% 压缩，`@cap=2230`）。

### 新增 (Added — 2026-12-18 Batch 89a)
- `cap/test/testCpcDiscardForLoopAndSelfValueReturn.cp`：新增 `cpc` 匿名丢弃循环 `for (_ of 0..N)`/`for (_ of slice)` 与值语义 `struct` 方法 `return _;` 自动解引用 `self.*` 永久回归测试（2/2 PASS）。

### 修改 (Changed — 2026-12-18 Batch 89a)
- `cpc/src/codegen/stmt.rs`（已同步 `cpc_dev` 并原子部署 Release `cpc`）：范围循环遇到 `_` 绑定自动分配唯一隐藏索引 `__cp_unused_idx_N` 且不遮蔽方法接收者 `_`，切片/迭代器循环发射 `|_|` 并跳过 `_ = &_`；新增 `try_emit_self_value_return` 使值语义 `struct` 方法在返回 `Self`/`Self?`/`Self!E` 时对 `return _;` 自动发射 `self.*`（不影响指针返回与引用类）。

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
