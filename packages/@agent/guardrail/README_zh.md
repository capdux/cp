# `@agent/guardrail`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户 LLM 输入/输出安全护栏套件，内置 Prompt Injection 风险评分引擎、可逆 PII 脱敏/还原令牌库、输出侧 DLP 与 System Prompt Canary 守卫，以及 RFC 8878 Zstd（`"GRD1"`）租户策略与遥测归档。

## 核心能力

1. **多租户输入侧风险检测引擎（`GuardrailHub` / `inspectInput`）**
   - 按 `tenant_id` 独立配置 `TenantGuardPolicy`（`block_score_threshold`、`flag_score_threshold`、`block_injections`、`mask_pii`、`custom_blocked_terms`、`system_prompt_canary`）。
   - 零 FFI 大小写无关识别指令覆写、边界控制标签（`<|im_start|>`、`</system>`、`[INST]`）、系统提示词探测、越权角色扮演特征、高危关键词与租户自定义禁用词。
   - 累加 `risk_score_bps`（0..10000 bps），返回 `GuardDecision`（`Allow` / `Flag` / `Block`）及完整命中规则明细 `RuleHit`。
2. **可逆 PII 脱敏与输出还原令牌库（`PiiMaskSession`）**
   - 发往大模型前自动识别并替换邮箱、手机号、通过 Luhn 校验的信用卡号、IPv4 地址与 API Key（`sk-*` / `ghp_*` / `gho_*` / `ghs_*` / `AKIA*`）为会话内确定性占位符（如 `[[PII_EMAIL_1]]`、`[[PII_CARD_2]]`），相同 PII 自动复用同一占位符。
   - 收到大模型回复后通过 `unmaskText` 精准还原占位符，默认对 API Key 执行单向脱敏保护（不还原），并在 `~init()` / `deinit()` 中调用 `std.crypto.secureZero` 安全清零所有明文缓存。
3. **输出侧 DLP 防泄露与 System Prompt Canary 守卫（`inspectOutput`）**
   - 自动检测模型输出中泄露的 `system_prompt_canary`、未授权密钥模式或租户禁用词，返回 `OutputDecision`（`Allow` / `Redact` / `Block`）与安全净化后的文本。
4. **RFC 8878 Zstd（`"GRD1"`）租户策略与统计归档（`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader`）**
   - 基于 `cap:pack` 封装 36 字节 `"GRD1"` 双 FNV-1a 自校验帧，跨实例无损恢复策略配置与累计拦截统计，严格拒绝篡改帧（`ChecksumMismatch`）与跨租户恢复（`TenantMismatch`）。
5. **零分配 JSON 嵌套深度与轻量规则护栏（`src/jsonGuard.cp`）**
   - `inspectJsonPayloadDepth`（`JsonDepthReport`）：单遍零堆分配 JSON 嵌套深度与括号平衡校验。
   - `findControlCharAnomaly` 与 `evaluateGuardrails`：控制字符异常检测、密钥泄露拦截与加权 `GuardRule` 风险判定（`GuardConfig`、`GuardAction`、`GuardReason`、`GuardVerdict`）。

## 验证命令

```bash
cap test -m cap/test/testCapAgentGuardrailKit.cp
```
