# `@agent/telemetry`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户 AI Agent 可观测性、SLA 告警引擎与 RFC 8878 Zstd（`"TEL1"`）遥测归档包。

## 核心能力

1. **多租户分布式 Trace/Span 树（`TelemetryHub` / `SpanRecord` / `SpanKind` / `SpanStatus`）**
   - 严格按 `tenant_id` 隔离，内置每租户有界环形缓冲区（`max_spans_per_tenant`），防止长稳运行内存无限增长。
   - 完整记录 `trace_id`、`span_id`、`parent_span_id`、`kind`（`GatewayIngress` / `LlmCall` / `ToolExec` / `RagRetrieve` / `HarnessNode` / `CacheLookup`）、`name`、`start_ms`、`duration_ms`、`ttft_ms`、`input_tokens`、`output_tokens`、`cost_micros`、`status`（`Ok` / `Error` / `Timeout`）与 `error_msg`。
   - 通过 `getTraceSpans` 按父子拓扑与起始时间重建确定性前序调用树。
2. **精确分位数（P50/P95/P99）与时间窗 SLA 统计（`computeTenantSla` / `TenantSlaReport`）**
   - 支持按 `tenant_id`、可选 `SpanKind` 以及时间窗 `[from_ms, to_ms]` 过滤统计。
   - 精确计算 `total_spans`、`ok_spans`、`error_spans`、`timeout_spans`、`error_rate_bps`、`p50_ms`、`p95_ms`、`p99_ms`、`min_ms`、`max_ms`、`avg_ttft_ms`、`total_tokens` 与 `total_cost_micros`。
3. **多维 SLA 告警规则引擎（`AlertRule` / `AlertSeverity` / `evaluateAlerts`）**
   - 支持全局（`tenant_id == ""`）与租户级阈值规则（`max_error_rate_bps`、`max_p99_ms`、`max_window_cost_micros`、`min_sample_count`、`enabled`）。
   - 样本量不足或指标正常时自动静默，超阈值时输出结构化 `AlertEvent`（`Warning` / `Critical` + 触发指标、阈值与实际值）。
4. **OTLP 兼容 JSON 导出（`exportTraceOtlpJson`）**
   - 输出标准 OTLP/JSON（`resourceSpans -> scopeSpans -> spans`），可直接对接 Grafana Tempo、Jaeger 与 OpenTelemetry Collector。
5. **RFC 8878 Zstd（`"TEL1"`）遥测归档与跨实例无损恢复**
   - 基于 `cap:pack` 封装 36 字节 `"TEL1"` 双 FNV-1a 自校验帧（压缩前后双校验）。
   - 支持跨实例无损恢复 Span 与告警规则，并自动拒绝篡改帧与跨租户恢复攻击。
6. **轻量流式 Trace 汇总子模块（`src/rollup.cp`）**
   - `TraceRollup` 与 `TraceRollupBuilder`：零分配流式链路指标汇总器，实时聚合 Span 计数、Token 总量、耗时与成本摘要。

## 运行测试

```bash
cap test -m cap/test/testCapAgentTelemetryHub.cp
```
