# `@cap/agent-webhook-sink`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户出站 Webhook 投递引擎：内置严格 SSRF 内网/云元数据阻断防线、HMAC-SHA256 防重放签名与常量时间验签、事件通配符扇出、指数退避重试、端点熔断以及 RFC 8878 Zstd (`"WHK1"`) 死信归档与重放。

## 核心能力

1. **严格 SSRF 出站 URL 安全防线（`validateWebhookUrl` / `UrlValidationOptions`）**
   - 默认仅允许 `https://`（可选 `allow_insecure_http_for_test` 供本地测试放行 `http://`）；
   - 纯 CP 解析 host 与 IPv4/IPv6 字面量，拦截凭证嵌入（`user:pass@host`）、控制字符、整数/十六进制/八进制混淆 IP、`localhost` / `*.localhost` / `*.local` / `*.internal`、私网及保留 IPv4 网段（`0.0.0.0/8`、`10.0.0.0/8`、`100.64.0.0/10`、`127.0.0.0/8`、`169.254.0.0/16` 含 AWS/GCP 云元数据 `169.254.169.254`、`172.16.0.0/12`、`192.168.0.0/16`、`224.0.0.0/4`）以及 IPv6 回环/链路本地/ULA/IPv4 映射地址（`[::]`、`[::1]`、`[fe80::/10]`、`[fc00::/7]`、`[ff00::/8]`、`[::ffff:127.0.0.1]`）。
2. **HMAC-SHA256 防重放签名与常量时间验签（`signWebhookPayload` / `verifyWebhookSignature`）**
   - 基于 `std.crypto.auth.hmac.sha2.HmacSha256` 生成标准 `t=<epoch_sec>,v1=<hex_sig>` 签名头（对 `"<epoch_sec>.<payload>"` 签名）；
   - 提供时间窗防重放校验（`max_skew_sec`）与无分支常量时间摘要比对。
3. **多租户订阅路由、指数退避重试与端点熔断（`WebhookSinkHub`）**
   - 按 `tenant_id` 严格隔离端点、投递队列与死信队列，支持精确匹配与前缀通配（如 `"agent.*"`、`"*"`）；
   - `enqueueEvent` 自动扇出至该租户全部匹配且健康的端点；`claimDueDeliveries` 派发到期投递并自动签发 HMAC-SHA256 签名头；
   - `recordDeliverySuccess` 重置连续失败计数；`recordDeliveryFailure` 计算封顶指数退避（`base_delay_ms * 2^(attempt-1)` + FNV-1a 确定性抖动），耗尽重试自动转入死信队列，连续失败达 `circuit_breaker_threshold` 自动触发端点熔断（`EndpointStatus.CircuitOpen`）。
4. **RFC 8878 Zstd (`"WHK1"`) 死信与端点配置归档（`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` / `replayDeadLetters`）**
   - 基于 `cap:pack` 封装 36 字节 `"WHK1"` 双 FNV-1a 自校验帧，支持跨实例无损恢复租户端点与死信队列，并一键重放死信重新入队投递。

## 运行测试

```bash
cap test -m cap/test/testCapAgentWebhookSink.cp
```
