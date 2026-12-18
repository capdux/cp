# @cap/agent-prompt-registry

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户版本化 **提示词模板库（Prompt Registry）**、安全变量插值引擎、确定性 FNV-1a A/B 灰度发布与 RFC 8878 Zstd (`"PRM1"`) 归档恢复引擎。

## 核心能力

1. **全局只读公共模板池 + 租户不可变版本链（`PromptRegistry` / `PromptVersionView`）**
   - 全局注册公共基座提示词（如 `coding-system`、`critique-reviewer`），上万租户零拷贝共享继承。
   - 租户可独立发布不可变版本（`version = 1, 2, ...`，自动计算原生 SHA-256 哈希）、绑定可变标签（`prod` / `canary` / `draft`）并通过历史栈一键执行 `rollbackTag` 回滚。
2. **零 FFI 安全变量插值引擎（`renderTemplate`）**
   - 支持必填占位符 `{{var}}`（缺失即返回 `MissingVariable`）与默认值回退 `{{var|default_val}}`。
   - 开启 `escape_delimiters: true` 时自动转义用户变量中的 `</system>`、`<system>`、`<|im_end|>`、`<|im_start|>`、`` ``` `` 等高危边界符，防范提示词边界注入。
3. **确定性 FNV-1a A/B 灰度分流与实验观测（`setExperiment` / `resolvePrompt` / `recordExperimentOutcome`）**
   - 按 `FNV-1a(tenant_id + ":" + session_id) % 10000 < canary_bps` 确定性路由至 `prod` 或 `canary`。
   - 实时统计两组调用次数、成功率、平均延迟（ms）与平均 Token 消耗。
4. **RFC 8878 Zstd (`"PRM1"`) 租户归档与跨实例无损恢复**
   - 基于 `cap:pack` 将租户全部版本链、标签及回滚历史、实验配置与统计指标压缩为 36 字节头部的 `"PRM1"` 双重 FNV-1a 自校验帧，恢复时逐版本复核 SHA-256 内容完整性。

## 许可证

MIT
