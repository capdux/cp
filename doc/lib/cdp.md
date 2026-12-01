# `cap:cdp` — Chrome DevTools Protocol & Browser Automation Core

> **模块路径**: `lib/cdp/` (`cap:cdp`)  
> **定位**: `puppeteer` 与 `playwright` 共享的零拷贝原生 CDP 协议栈与浏览器生命周期核心底座。

## 模块结构

| 文件 | 核心导出 | 职责 |
| --- | --- | --- |
| `protocol.cp` | `CdpError`, `CdpMessageKind`, `CdpRequest`, `CdpResponse`, `CdpEvent`, `CdpMessage`, `CdpFrameScanner` | 零分配 CDP JSON-RPC 帧扫描与请求/响应/事件解析 |
| `session.cp` | `CdpConnectionState`, `CdpSessionInfo`, `CdpPendingCall`, `CdpEventListener`, `CdpSession`, `CdpEndpoint` | 多 Target / SessionId 复用、请求回调挂起匹配与事件订阅 |
| `launcher.cp` | `CdpBrowserLaunchOptions`, `CdpWsEndpoint`, `CdpBrowserLauncher` | 跨平台 Chromium/Chrome/Edge/Capsurf 二进制自动探测与启动参数构造 |
| `domains.cp` | `PageDomain`, `RuntimeDomain`, `DomDomain`, `InputDomain`, `NetworkDomain`, `AccessibilityDomain` | 常用 CDP 域（Page/Runtime/DOM/Input/Network/Accessibility）参数与指令构造 |
| `devtools_types.cp` | `TargetDomain`, `EmulationDomain`, `FetchDomain`, `StorageDomain`, `BrowserDomain`, `LogDomain`, `TracingDomain`, `OverlayDomain`, `AuditsDomain`, `ProfilerDomain`, `HeapProfilerDomain`, `IndexedDBDomain`, `CacheStorageDomain`, `SecurityDomain`, `PerformanceDomain`, `ServiceWorkerDomain`, `CSSDomain`, `AnimationDomain`, `MediaDomain` | 扩展 19 个强类型 CDP 协议域（合计 25 个强类型域） |
| `transport.cp` | `CdpNativeWsTransport` | 内置 POSIX TCP + RFC 6455 WebSocket 客户端与 Chromium 进程拉起闭环 |
| `aria.cp` | `AriaRoleNode`, `AriaSnapshot` | AI Agent 网页无障碍语义树（AXNode → 紧凑 YAML）解析与压缩引擎 |
| `index.cp` | `cdp` 命名空间及全量导出 | 统一对外入口 |

## 快速用法

```typescript
import { CdpBrowserLauncher, CdpEndpoint, PageDomain, RuntimeDomain } from "cap:cdp";

let found = CdpBrowserLauncher.detectBrowserBinary();
let ep = CdpEndpoint.connect("ws://127.0.0.1:9222/devtools/browser/1");
let page = ep.createSession("target-1", "session-1");
```


## AI 网页无障碍语义树压缩（`cap:cdp/aria`）

> 溯源：吸收自 Playwright `ariaSnapshot.ts` 与 Puppeteer `Accessibility.ts`，可将数十 KB DOM 压缩为紧凑 YAML 无障碍树，直接供 LLM / AI Agent 消费。

```typescript
import { AriaSnapshot, AriaRoleNode } from "cap:cdp/aria";

let snap = AriaSnapshot.init(alloc);
defer snap.deinit();
snap.addFromCdpAxNodeJson("{\"nodeId\":\"1\",\"ignored\":false,\"backendDOMNodeId\":42,\"role\":{\"value\":\"heading\"},\"name\":{\"value\":\"Dashboard\"}}")?;
snap.addNode(AriaRoleNode{ role: "button", name: "Deploy", level: 1, backend_dom_node_id: 43 })?;
const yaml = snap.toYamlString(alloc)?;
defer alloc.free(yaml);
// 输出:
// - heading "Dashboard"
//   - button "Deploy"
```
