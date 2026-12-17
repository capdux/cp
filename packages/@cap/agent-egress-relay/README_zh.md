# `@cap/agent-egress-relay`

100% 纯 CP 实现（零 C/FFI、确定性 `~init()` / `deinit()` RAII、`std.heap.DebugAllocator` 零内存泄漏）的多租户 **BYO-Edge LLM 出口中继与防封控控制面**。

## 设计背景

当单台 Capdux 服务器承载上万名多租户 CapClaw/CapCode Agent 时，全部 LLM API 请求共用单一机房 IP 极易触发上游限流、封禁 IP 或风控封号。`@cap/agent-egress-relay` 提供纯 CP 反向隧道控制面，让每个租户通过自有边缘出口节点（家庭路由器、桌面守护进程、浏览器扩展、移动端伴侣或自建代理）以端到端加密方式完成 LLM 出口转发。

## 核心能力

- **端到端认证二进制隧道帧（`encodeEncryptedFrame` / `decodeEncryptedFrame`）**：
  - 紧凑 `"CRLY"`（`0x43524C59`）二进制线缆协议：34 字节大端帧头（`magic`、`version`、`kind`、`stream_id`、`seq`、`nonce`、`payload_len`）+ 密文载荷 + 16 字节 Poly1305 认证标签。
  - 基于 `std.crypto.aead.chacha_poly.ChaCha20Poly1305` 对载荷加密并将完整 34 字节帧头绑定为 AAD，确保用户 OAuth Bearer Token 与 LLM Prompt 在中间中继节点全程不可见，任何帧头或密文篡改均以 `RelayError.AuthFailed` 拒绝。
  - 原生支持 `HttpRequest`、`SseChunk`、`SseDone`、`Heartbeat`、`Error`、`Cancel` 六种隧道帧类型。
- **多租户出口控制面（`EgressRelayHub`）**：
  - 严格租户隔离：租户 A 绝不可见、亦绝不可能路由至租户 B 的边缘节点。
  - EWMA 延迟与健康度评分（`0.3 * sample + 0.7 * prev`），结合 `region` 亲和优先、并发流容量门控（`active_streams < max_streams`）与确定性打平排序。
  - 三级自动故障转移：健康 `EdgeNode` -> `TenantByoProxy` -> `DirectFallback`（严格仅边缘模式下返回 `RelayError.NoAvailableRoute`）。
  - 3 次连续失败触发单节点熔断器与冷却期自动恢复（`recordFailure` / `recordSuccess`）、过期心跳清理（`evictStaleNodes`）、节点吊销并 `secureZero` 清零密钥（`revokeNode`）以及整租户清理（`evictTenant`）。
- **Zstd 压缩中继审计日志（`exportAuditZstd` / `importAuditZstd`）**：
  - 将路由决策（`tenant_id`、`node_id`、`decision`、`latency_ms`、`timestamp_ms`）编码为紧凑 `"CRA1"` 二进制帧，并通过 `cap:pack`（`zstdCompressWithLevel` / `zstdDecompress`）高倍压缩归档。

## 快速上手

```cp
const std = @import("std");
import {
    EgressRelayHub,
    EdgeKind,
    RelayFrameKind,
    encodeEncryptedFrame,
    decodeEncryptedFrame,
} from "@cap/agent-egress-relay";

const alloc = std.heap.page_allocator;
let hub = EgressRelayHub.init(alloc);
defer hub.deinit();

const key: [32]u8 = @splat(0x42);
hub.registerNode("tenant-acme", "home-gw-1", .HomeRouter, "us-west", key, 8, 1_000)?;
hub.heartbeat("tenant-acme", "home-gw-1", 18.5, 1_500)?;

const route = hub.selectRoute("tenant-acme", "us-west", 2_000, false)?;
const nonce: [12]u8 = @splat(0x01);
const frame = encodeEncryptedFrame(alloc, key, .HttpRequest, 1, 0, nonce, "{\"model\":\"claude-sonnet-4\"}")?;
defer alloc.free(frame);

let decoded = decodeEncryptedFrame(alloc, key, frame)?;
defer decoded.deinit(alloc);
hub.recordSuccess("tenant-acme", route.node_id, 21.0, 2_021)?;
```

## 许可证

MIT
