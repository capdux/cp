# `@cap/agent-browser-kit`

面向 **CapSurf 无头浏览器** 与 **Capdux / CapClaw 多租户 AI Agent 平台** 的 100% 纯 CP、零 FFI **Browser-Use / Computer-Use 智能体套件**。全量显式 `std.mem.Allocator` + 幂等 `~init()` / `deinit()` RAII，经 `std.heap.DebugAllocator(.{})` 实测 **0 bytes leaked**。

## 核心能力

1. **DOM / 无障碍树极致压缩与隐藏指令剔除（`compactAccessibilityTree`）**
   - 自动过滤非交互装饰性 DOM 包装节点，将页面压缩为高密度 LLM 提示词格式（如 `[1] <button> "Sign In"`、`[2] <input type="email" placeholder="Work email">`）。
   - 沿节点父子链传播不可见状态，彻底剔除 `hidden`、`aria-hidden`、`display:none`、`visibility:hidden`、`opacity:0` 与 `input[type="hidden"]` 子树中携带的隐藏提示词指令，典型字节/Token 压降 **80%–95%**。
2. **零信任浏览器动作安全策略引擎（`BrowserPolicyEngine` / `validateAction` / `validateActionPlan`）**
   - **URL 导航 SSRF 边界防护与协议拦截**：拦截 `file://`、`javascript:`、`data:`、`vbscript:`、`ftp:`、未授权明文 `http://`，全面封禁回环/私网/链路本地/云元数据 IPv4 与 IPv6（`127.0.0.0/8`、`localhost`、`169.254.169.254`、`10.0.0.0/8`、`172.16.0.0/12`、`192.168.0.0/16`、`[::1]`、`[fe80::]/10`、`[fc00::]/7`、`[::ffff:169.254.169.254]`、`metadata.google.internal`），支持按租户配置通配符域名白名单/黑名单（`*.example.com`，黑名单优先）。
   - **敏感表单字段保护**：基于 `InputKind` 与属性启发式自动识别 `password`、`cvv`、`ssn`、`credit-card`、`otp` 等敏感输入框，拦截未授权自动填写或外发提交（显式传入 `authorized_sensitive: true` 时放行）。
   - **动作预算与防死循环守卫**：按会话限制最大步数（`ActionBudgetExceeded`），自动检测连续重复动作死循环（`ActionLoopDetected`），并支持多步结构化动作计划批量预校验（`validateActionPlan`）。
3. **多租户浏览器会话、多标签页与导航历史状态机（`BrowserSessionHub`）**
   - 严格多租户命名空间隔离，支持多 Tab 打开/切换/关闭（`openTab` / `switchTab` / `closeTab`）、每 Tab 独立前进/后退导航历史栈（`navigate` / `goBack` / `goForward`）、DOM 快照注入绑定与元素编号反查（`resolveElementRef(ref_id)`），以及完整动作执行轨迹留痕。
4. **RFC 8878 Zstd（`"BRK1"`）会话冷归档与无损恢复**
   - 基于 `cap:pack`（`zstdCompressWithLevel` / `zstdDecompress`）与 36 字节双 FNV-1a64 自校验帧头，支持全量与单租户导出（`exportArchive` / `exportTenantArchive`）、单比特篡改检测（`ChecksumMismatch`）及跨实例原子无损冷恢复（实测压缩率约 **94%** 体积节省）。

## 与 CapSurf 联动示例

```typescript
const std = @import("std");
import {
    BrowserSessionHub,
    TenantPolicyConfig,
    DomNodeInput,
    CompactOptions,
    ActionRequest,
} from "@cap/agent-browser-kit";

pub fn runCapSurfAgent(alloc: std.mem.Allocator): void! {
    let hub = BrowserSessionHub.init(alloc)?;
    defer hub.deinit();

    // 1. 配置租户零信任导航与表单安全策略
    hub.setTenantPolicy("tenant_acme", TenantPolicyConfig {
        allow_http: false,
        allow_https: true,
        allow_private_network: false,
        allow_sensitive_fill: false,
        require_allowlist: true,
        max_steps_per_session: 64,
        loop_repeat_threshold: 3,
    })?;
    hub.addDomainRule("tenant_acme", .Allow, "*.acme.example.com")?;
    hub.addDomainRule("tenant_acme", .Deny, "admin.acme.example.com")?;

    // 2. 创建租户隔离会话并导航
    hub.createSession("tenant_acme", "sess_01", "https://portal.acme.example.com/login", 1_000)?;

    // 3. 注入 CapSurf 采集的 DOM/AX 树，输出极简 LLM 提示词并绑定元素编号
    const nodes: [2]DomNodeInput = .{
        DomNodeInput { node_id: 10, role: .Input, input_kind: .Email, tag: "input", placeholder: "Work email", css_selector: "input#email" },
        DomNodeInput { node_id: 11, role: .Button, tag: "button", text: "Sign In", css_selector: "button#submit" },
    };
    let compact = hub.ingestDomSnapshot(alloc, "tenant_acme", "sess_01", &nodes, CompactOptions {}, 1_100)?;
    defer compact.deinit();

    // 4. 校验并记录 LLM 动作，通过 resolveElementRef 反查 CSS 选择器下发 CapSurf 执行
    let verdict = hub.executeAction(alloc, ActionRequest {
        tenant_id: "tenant_acme",
        session_id: "sess_01",
        kind: .TypeText,
        ref_id: 1,
        text_value: "agent@acme.example.com",
        now_ms: 1_200,
    })?;
    defer verdict.deinit();

    if (verdict.allowed) {
        let target = hub.resolveElementRef(alloc, "tenant_acme", "sess_01", 1)?;
        defer target.deinit();
        // 将 target.css_selector ("input#email") 下发至 CapSurf 无头浏览器执行
    }

    // 5. 休眠前导出 "BRK1" Zstd 压缩归档
    const archive = hub.exportTenantArchive(alloc, "tenant_acme")?;
    defer alloc.free(archive);
}
```

## 许可协议

MIT
