# Orca → Capdux & CapCode 远程主机控制集成蓝图 (Integration Blueprint)

> **适用版本**：`@cap/machine-link` v1.1 · `@agent/acp` v0.1 · `@agent/gateway` AG-UI v0.1  
> **目标受众**：`capdux_agy`（边缘中继与鉴权层）· `capcode_agy`（WUI / TUI / Mobile 控制面）  
> **安全基线**：100% Pure Safe Strict-RAII CP · Default-Deny ACL · X25519 主机证明 · 零明文密钥落盘/日志

---

## 0. 三层总体拓扑 (3-Layer Architecture)

```text
+--------------------------------------+
|  Layer 1: CapCode WUI / TUI / Mobile |  <- @agent/acp (aguiBridge.cp + AG-UI SSE)
|  - Remote Host Panel & Quota Badge   |  <- Chat <-> Terminal Toggle (pty-bridge-v1)
|  - "Needs You" HITL Approval Queue   |  <- STATE_SNAPSHOT / STATE_DELTA (RFC 6902)
+------------------+-------------------+
                   | HTTPS / SSE (AG-UI) + WSS (pty-bridge-v1)
                   v
+--------------------------------------+
|  Layer 2: Capdux Relay + Auth        |  <- @cap/machine-link v1.1 (EdgeWebDux)
|  - X25519 Pairing & Host Proof       |  <- relay.cp: RelaySpliceSession + DisconnectRingBuffer
|  - CallerPolicyRegistry (Deny-All)   |  <- callers.cp: Caller ACL & Capability Scoping
|  - Idle 0B Connection Hibernation    |  <- Zero active frame buffers when idle
+------------------+-------------------+
                   | Single Outbound WSS Tunnel (NAT/Firewall friendly)
                   v
+--------------------------------------+
|  Layer 3: Home / Office `cap-hostd`  |  <- @agent/acp v0.1 + @cap/machine-link/ptyHandover
|  - ACP Multiplexer & Dialect Drivers |  <- Claude Code / Antigravity `agy` / Codex / OpenCode
|  - PtyHandoverController             |  <- Atomic `.p<hex>` + `link` + `rename` UDS Socket
|  - Hooks & Multi-Account Quota Watch |  <- hooksQuota.cp -> ACP -> AG-UI Bridge
+--------------------------------------+
```

---

## 1. `capdux_agy` 集成指南 (`@cap/machine-link` v1.1)

`capdux` 在 `EdgeWebDux` 与中继网关层直接复用 `@cap/machine-link` v1.1，无须自建隧道状态机或终端中继缓冲：

### 1.1 核心模块与精确 API 映射

| 模块 | 核心类型 / 函数 | 职责与集成要点 |
| :--- | :--- | :--- |
| `src/index.cp` | `MachineLinkManager`, `MachineFileTicketService`, `BrowserTunnelRouter` | 既有 v1.0 机器注册、短时签名文件票据（`capdux-machine-file-v1`）与只读回环路由。 |
| `src/relay.cp` | X25519 Pairing API, `RelaySpliceSession`, `DisconnectRingBuffer` | 端到端 X25519 配对协商、双向零拷贝帧拼接（Client WS ↔ Host Outbound WS）以及断线重连期间的有限环形回放缓存。 |
| `src/callers.cp` | `CallerPolicyRegistry` | **Default-Deny** 调用者策略注册表，按 `caller_id` / `tenant_id` / `host_id` / capability bitmask 强校验每一条控制指令与 PTY 接管请求。 |
| `src/ptyHandover.cp` | `PtyHandoverController`, `pty-bridge-v1` 协议帧 | 管理 Chat 态与原始 PTY 态之间的无缝控制权移交（含终端尺寸 `resize`、流控暂停/恢复、会话归属锁），不杀后端 Agent 进程。 |

### 1.2 `EdgeWebDux` / Relay 挂载与 Idle 0B 休眠流程

1. **Host 出站挂载**：家/办公室 `cap-hostd` 主动向 Capdux Relay 发起单一出站 `WSS` 长连接，携带 X25519 公钥与签名配对证明（`PairingChallenge` + host proof）。
2. **调用方鉴权**：当 CapCode 客户端连接 Relay 请求访问某 `host_id` 时，Relay 先查 `CallerPolicyRegistry`；未显式放行的调用方或越权动作（如无 PTY 权限却请求 `pty-bridge-v1`）立即 fail-closed 拒绝。
3. **双向拼接与断线续传**：鉴权通过后创建 `RelaySpliceSession` 拼接双端 WebSocket；若移动/浏览器端短暂断网，主机下行事件写入有界 `DisconnectRingBuffer`（防内存膨胀），重连后按游标补发。
4. **Idle 0B 休眠**：当某 `RelaySpliceSession` 连续无活跃客户端且超过空闲窗口时，释放会话级收发缓冲与环形队列，仅保留轻量只读元信息（0B 活跃流缓存），下次客户端唤醒时按需重新分配。

---

## 2. `capcode_agy` WUI 集成指南 (`@agent/acp` v0.1)

`capcode` 前端（WUI / TUI / Mobile）统一消费标准 **AG-UI SSE 事件流**，屏蔽底层 Claude Code / Antigravity `agy` / Codex / OpenCode CLI 协议差异：

### 2.1 `@agent/acp` 模块与精确 API 清单

| 模块 | 核心导出 | 职责 |
| :--- | :--- | :--- |
| `src/protocol.cp` | ACP JSON-RPC 2.0 请求/通知/响应编解码器 | 规范化 ACP 传输帧、ID 关联与标准错误码。 |
| `src/session.cp` | ACP Session 状态机 | 维护 `thread_id` / `run_id`、当前 `goal`、活跃工具调用、挂起审批计数与重连游标。 |
| `src/dialects.cp` | 多 CLI 方言适配器 | 将 Claude Code、`agy`、Codex、OpenCode、CapCode 的异构事件归一化为统一 ACP 语义事件。 |
| `src/hooksQuota.cp` | Hook 拦截器 & 多账号配额监测 | 捕获工具审批 Hook 与各账号剩余额度/重置倒计时，触发 `ApprovalNeeded` 与 `QuotaAlert`。 |
| `src/aguiBridge.cp` | `AcpBridgeEventKind`, `AcpBridgePayload`, `AcpAgUiBridge` | 纯 Safe Strict-RAII 桥接器：将 ACP 事件直译为 `@agent/gateway` 的 `AgUiEvent` / RFC 6902 `STATE_DELTA` / `STATE_SNAPSHOT` / SSE 线缆帧。 |

### 2.2 四大 WUI 场景落地接入

1. **Remote Host Panel（秒级首屏水合）**
   - 用户打开远端主机 Tab 时，后端调用 `AcpAgUiBridge.buildRemoteHostSnapshotSse(alloc, thread_id, host_id, dialect_name, view_mode, needs_you, online, pending_approvals, ts_ms)`，立即推送一帧 `STATE_SNAPSHOT`：
     `{"hostId":"...","dialect":"agy","viewMode":"chat","needsYou":false,"online":true,"hostStatus":"online","pendingApprovals":0,"goal":"","quotaAlert":""}`。
   - 后续增量变化全部通过 `AcpAgUiBridge.encodeToAgUiSse(alloc, payload)` 以标准 SSE 流推送；`HostStatusChanged` / `GoalChanged` 自动发射 RFC 6902 `STATE_DELTA`（如 `replace /hostStatus "online"`、`replace /online true`、`replace /goal "..."`）。

2. **Chat ↔ Terminal 零上下文丢失切换**
   - 用户点击 WUI 顶部「Terminal / Chat」切换按钮：
     - 控制面通过 `PtyHandoverController`（`pty-bridge-v1`）将同一后台 Agent PTY 从结构化流切为直通终端（或切回 Chat），**保持原进程 PID、工作目录与上下文记忆完全不丢**。
     - 桥接层发送 `AcpBridgeEventKind.ViewModeSwitch`（`view_mode: "terminal"` 或 `"chat"`），`aguiBridge.cp` 输出 `STATE_DELTA`：`replace /viewMode "terminal"`（附 `/hostId`、`/dialect`），前端平滑挂载/隐藏 xterm 视图。

3. **"Needs You" HITL 审批队列（复用 CapChat 审批卡片）**
   - 当 `hooksQuota.cp` 或 `dialects.cp` 拦截到高危工具/写文件/Shell 确认时，发出 `AcpBridgeEventKind.ApprovalNeeded`（含 `tool_call_id`、`tool_name`、`text`）。
   - `AcpAgUiBridge.toAgUiEvent` 将其映射为 `AgUiEventType.HitlApprovalRequest`（SSE `event: HITL_APPROVAL_REQUEST`），并在 `"patch"` 中附带 `replace /needsYou true`，直接点亮主机列表 **"Needs You"** 红点并复用 CapChat 审批卡片。用户点击 Approve / Deny 后，控制面通过 ACP JSON-RPC 响应回传主机继续执行。

4. **Multi-Account Quota Status Badge（多账号配额徽章）**
   - `hooksQuota.cp` 检测到当前账号接近限额或进入冷却窗口时，触发 `AcpBridgeEventKind.QuotaAlert`。
   - `aguiBridge.cp` 发出 `STATE_DELTA`：`replace /quotaAlert "<告警文案>"` + `replace /dialect "<dialect>"`，WUI 顶栏配额徽章实时高亮并提示一键切换备用账号。

### 2.3 `aguiBridge.cp` 最小接入示例 (CP)

```cp
import { AcpBridgeEventKind, AcpBridgePayload, AcpAgUiBridge } from "@agent/acp";

let snap = AcpAgUiBridge.buildRemoteHostSnapshotSse(
    alloc, "thr-1", "home-mac", "agy", "chat", false, true, 0, now_ms,
)?;
defer snap.deinit();

let delta = AcpAgUiBridge.encodeToAgUiSse(alloc, AcpBridgePayload {
    kind: .ViewModeSwitch,
    thread_id: "thr-1",
    host_id: "home-mac",
    dialect_name: "agy",
    view_mode: "terminal",
    timestamp_ms: now_ms,
})?;
defer delta.deinit();
```

---

## 3. 安全不变量 (Security Invariants)

1. **Default-Deny `CallerPolicyRegistry`**：未注册或未显式授权的 `caller_id` 一律拒绝；Chat 只读观察、HITL 审批决策、文件读取票据与 `pty-bridge-v1` 终端接管四类权限严格分离，禁止隐式提权。
2. **X25519 主机证明与短时配对**：`cap-hostd` 身份由持久公钥锚定，每次隧道握手执行 X25519 临时密钥协商与双向主机证明；配对挑战具备严格 TTL 与一次性防重放校验，杜绝中间人冒充主机。
3. **原子 UDS 套接字归属协议（`.p<hex>` + `link` + `rename`）**：`cap-hostd` 创建本地 Unix Domain Socket 时，先在受限目录（`0700`）绑定随机临时路径 `.p<hex>`，校验 `uid`/权限后通过原子 `link` + `rename` 切换至目标套接字路径，彻底阻断符号链接替换、TOCTOU 抢注与残留僵尸套接字劫持。
4. **日志与事件流零明文凭据**：API Key、OAuth Refresh Token、X25519 私钥与配对口令严禁进入 `AcpBridgePayload.text`、`STATE_SNAPSHOT`、`STATE_DELTA`、`DisconnectRingBuffer` 或任何诊断日志；所有上游输出在进入 `aguiBridge.cp` 与中继缓冲前必须经脱敏过滤器清洗，且 `aguiBridge.cp` 对全部字符串严格执行 RFC 8259 JSON 转义防注入。
