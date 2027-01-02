# CapDux 4 节点全球集群与边缘中继架构规格书

> **日期**：2027-01-02  
> **适用仓库**：`capdux`（主实施）、`capgate`（443 TLS/ACME/WSS 入口）、`caphostd`（内网出站守护进程）  
> **架构决策**：用户已确认 **「硅谷热主库（220G）+ 悉尼冷库/大盘/灾备/重算力（2T）+ 新加坡/国内无盘边缘」** 四节点分工（私网号段避开 `.4`）。

---

## 一、4 节点物理拓扑与网络约定

| 节点 | 角色 | 公网 IPv4 | WireGuard 私网 IP | 硬件定位 | 核心职责 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **硅谷 (`core-us`)** | `--role=core` | `170.106.66.108` | `10.10.0.5` | 4C / 16G / 220G | 权威热主库（控制 ≤ 100G）、账号 OIDC/Ed25519 JWT 签发、SaaS 中心控制面、北美 `wss://` Relay + STUN |
| **悉尼 (`compute-syd`)** | `--role=compute` | 无公网 IP | `10.10.0.2` | 96C / 2 TB | `caphostd`、重算力 Agent 宿主机、硅谷主库 WAL 异地热备、>90 天冷历史与大对象归档仓 |
| **新加坡 (`edge-sg`)** | `--role=edge` | `43.156.209.252` | `10.10.0.1` | 小内存 / 小硬盘 | 亚太无盘边缘（内存 ≤ 128M、盘 ≤ 200M）、`CapGate` + `wss://` Relay + STUN、国内↔海外 WireGuard 唯一 Hub |
| **国内 (`edge-cn`)** | `--role=edge` | `42.194.224.29` | `10.10.0.3` | 小内存 / 小硬盘 | 国内无盘边缘（内存 ≤ 128M、盘 ≤ 200M）、`CapGate` + 境内手机↔境内 `caphostd` 20–40ms 闭环 Relay + STUN |

> **路由约束**：国内（`10.10.0.3`）仅直连新加坡（`10.10.0.1`），绝不直连悉尼（`10.10.0.2`）；悉尼双上行直连新加坡与硅谷（`10.10.0.5`），去国内经新加坡转发。若晚高峰国内↔新加坡裸 UDP 受 QoS 限速，国内 Edge 回源硅谷的业务长连接支持无缝切到新加坡 `CapGate` 的 TCP/443 `wss://`。

---

## 二、4 项核心交付任务（供 `capdux_agy` 分阶段落地）

### P0-1：补齐 `src/edge/orca_relay.cp` 真实全双工 `wss://` 字节流拼接泵
- **现状**：`src/edge/orca_relay.cp`（923 LOC）已具备 X25519 + HMAC Host Proof、`CallerPolicyRegistry`（含 `account_wide_refused`）、`DisconnectRingBuffer` 与 `ws_hibernate.cp` 0B 休眠，但当前仍为 HTTP `/v1/relay/op` 状态机驱动且固定容量 `MAX_HOSTS=128` / `MAX_SPLICES=128`。
- **要求**：
  1. 落地真实双向长连接 `wss://` 接入端点：`/v1/relay/host`（供内网 `caphostd` 主动出站保活）与 `/v1/relay/connect/:host_id`（供手机 PWA/浏览器零安装接入），支持 25s Ping/Pong 心跳；
  2. 内存双工零拷贝帧拼接，保留 `DisconnectRingBuffer`（单会话封顶 `64 KB`，审批/状态帧优先保活）与 `ws_hibernate` 空闲 30s 0B 休眠；
  3. 动态扩容突破 `128` 上限（或可配置槽位上限），通过 `DebugAllocator` 零泄漏验证。

### P0-2：新增轻量无盘边缘模式 `--role=edge` 与 `ReleaseSmall` 构建档位
- **目标**：专供新加坡（`10.10.0.1`）与国内（`10.10.0.3`）小内存/小硬盘 VPS，部署在 `CapGate` 443 反代之后（UDS/LAN 回源）。
- **硬指标**：
  1. 边缘构建档位（`ReleaseSmall -fstrip`，剔除 `src/compiler/` 与重型本地主 DB）：二进制体积 **≤ 8 MB**；
  2. 运行期 **0 业务主库落盘**，凭硅谷 Ed25519 公钥离线验签 JWT；
  3. 有界热响应微缓存（硬上限 `16 MB`），空载 RSS **≤ 32 MB**，稳定运行 **≤ 128 MB**。

### P0-3：跨边缘主机路由表 + 硅谷热库 / 悉尼 2T 冷库分层接口
- **在线主机路由表**：各 `edge` 节点每 5–10s 将在线 `{host_id, edge_id, epoch}` 极简摘要上报给硅谷 `core`（`10.10.0.5`），手机端先获取目标 `host_id` 所在 `edge_endpoint` 与短期 JWT，实现 **1 跳直达目标边缘**；
- **热冷存储分层**：
  - 硅谷 `core`（220G）负责权威热库（账号、近期 30–90 天聊天文本、活跃审批），设磁盘水位线保护（默认 70%）；
  - 悉尼 `compute`（`10.10.0.2`，2T）通过 `ha_repl.cp` 实时接收硅谷 WAL 异地热备，并承接 >90 天冷归档与大对象（附件/PDF/快照）落盘，硅谷仅留轻量元数据指针；悉尼离线时核心登录/聊天/审批 0 中断。

### P1-4（Phase 2 预留）：零安装浏览器 UDP P2P 打洞协助
- 在 `edge` 节点集成轻量 UDP/3478 STUN 应答器（~150 行纯 CP，近 0 内存），并复用现有 `wss://` 通道透传 ICE/SDP 信令；
- 重度终端/大文件场景下，手机浏览器通过 **WebRTC DataChannel** 与内网 `caphostd` 尝试 UDP P2P 直连（0 VPS 中继带宽）；对称 NAT/防火墙失败时无缝留在 P0-1 的 `wss://` 中继上。
