# `cap:bidi` — W3C WebDriver BiDi 协议栈与浏览器自动化引擎

> **模块路径**: `lib/bidi/` (`cap:bidi`)  
> **定位**: 跨浏览器（Chrome / Firefox / Edge / Capsurf）通用的零拷贝原生 W3C WebDriver BiDi 双向协议栈与自动化控制核心，内置 16-lane `@Vector(16, u8)` SIMD 帧扫描器与 `cap:cdp` 传输底座集成。

## 模块结构

| 文件 | 核心导出 | 职责 |
| --- | --- | --- |
| `protocol.cp` | `BidiError`, `BidiMessageType`, `BidiCommand`, `BidiSuccessResponse`, `BidiErrorResponse`, `BidiEvent`, `BidiMessage`, `SessionCapabilitiesRequest`, `CreateUserContextParams`, `CaptureScreenshotParams`, `PrintParams`, `SetViewportParams`, `BidiLocator`, `EvaluateResult`, `InterceptPhase`, `UrlPattern`, `BidiHeader`, `BidiCookie`, `BidiMouseButton`, `bidiWriteJsonEscaped`, `bidiWriteStr` | W3C WebDriver BiDi 全域强类型协议定义（Session / Browser / BrowsingContext / Script / Network / Input / Storage / Log / Emulation）与零堆 JSON 转义辅助函数 |
| `connection.cp` | `BidiFrameScanner`, `BidiConnection`, `BidiConnectionState`, `BidiPendingCall`, `BidiEventListener`, `BidiPipeTarget`, `BidiSendTransportFn`, `BidiEventCallback`, `BidiPipeEmitterFn` | 16-lane SIMD BiDi 帧扫描与零分配 JSON-RPC 编解码、挂起请求 ID 关联、通配符/域前缀事件派发与 `CdpNativeWsTransport` 绑定 |
| `session.cp` | `BidiSession`, `BidiUserContext`, `BidiBrowser` | 会话生命周期（`session.new/status/subscribe/unsubscribe/end`）、隔离用户上下文（`browser.createUserContext/removeUserContext/getUserContexts`）、下载策略、Cookie 与权限控制 |
| `context.cp` | `BidiBrowsingContext`, `BidiNavigation`, `BidiNavigationState`, `BidiFrame`, `BidiRealm`, `BidiDialog` | 标签页/窗口与子帧控制（`browsingContext.create/navigate/reload/activate/traverseHistory/captureScreenshot/print/setViewport/locateNodes/handleUserPrompt/close`）及脚本域执行（`script.evaluate/callFunction/addPreloadScript/disown`） |
| `network.cp` | `BidiNetworkIntercept`, `BidiRequest`, `BidiResponse` | 网络拦截规则管理（`network.addIntercept/removeIntercept`）及请求/响应改写、Mock 响应、中止与 HTTP 认证（`continueRequest/provideResponse/failRequest/continueResponse/continueWithAuth`） |
| `input.cp` | `BidiKeyboard`, `BidiMouse`, `BidiInput`, `getBidiKeyJsonValue` | W3C Unicode PUA 键位映射、键盘/鼠标/滚轮动作序列（`input.performActions`）、状态释放（`input.releaseActions`）及文件选择注入（`input.setFiles`） |
| `index.cp` | 全量符号统一出口 | 标准库统一导入入口 `import { ... } from "cap:bidi"` |

## 快速用法

### 1. 帧编解码与连接事件订阅

```typescript
const std = @import("std");
import {
    BidiCommand,
    BidiConnection,
    BidiFrameScanner,
    BidiSession,
    SessionCapabilitiesRequest,
} from "cap:bidi";

let buf: [512]u8 = undefined;
const n = BidiFrameScanner.encodeCommand(BidiCommand{
    id: 1,
    method: "session.status",
    params_json: "{}",
}, &buf)?;

const msg = BidiFrameScanner.decodeMessage(
    "{\"type\":\"success\",\"id\":1,\"result\":{\"ready\":true,\"message\":\"ok\"}}"
)?;
```

### 2. 会话、上下文导航与脚本执行

```typescript
import {
    BidiConnection,
    BidiSession,
    BidiBrowser,
    BidiBrowsingContext,
    CreateContextType,
    ReadinessState,
    SessionCapabilitiesRequest,
} from "cap:bidi";

let conn = BidiConnection.init(alloc, "ws://127.0.0.1:9222/session");
// 绑定底层传输回调或 CdpNativeWsTransport
// conn.setTransport(sendFn, ctx);

let session = BidiSession.init(&conn);
session.start(SessionCapabilitiesRequest{ accept_insecure_certs: true })?;

let ctx = BidiBrowsingContext.create(&session, CreateContextType.Tab, "default", false)?;
let nav = ctx.navigate("https://example.com", ReadinessState.Complete)?;
const res = ctx.evaluate("document.title", true)?;

ctx.close(false)?;
session.end()?;
conn.deinit();
```

### 3. 网络拦截与输入控制

```typescript
import {
    BidiNetworkIntercept,
    BidiRequest,
    BidiInput,
    BidiMouseButton,
    InterceptPhase,
    UrlPattern,
    UrlPatternType,
    ProvideResponseParams,
} from "cap:bidi";

let intercept = BidiNetworkIntercept.init(alloc, &session);
const phases = [_]InterceptPhase{ InterceptPhase.BeforeRequestSent };
const patterns = [_]UrlPattern{
    UrlPattern{ pattern_type: UrlPatternType.String, pattern: "https://api.example.com/*" },
};
const rule_id = intercept.addIntercept(&phases, &.{}, &patterns)?;

let req = BidiRequest.init(&session, "req-1", ctx.id(), "https://api.example.com/v1", "GET", true);
req.provideResponse(ProvideResponseParams{
    status_code: 200,
    reason_phrase: "OK",
    body: "{\"ok\":true}",
})?;

let input = BidiInput.init(&session, ctx.id());
input.mouse.click(120.0, 80.0, BidiMouseButton.Left, 1)?;
input.keyboard.typeText("hello", 0)?;
input.releaseActions()?;

intercept.removeIntercept(rule_id)?;
intercept.deinit();
```

## 内存与资源管理约束

- `BidiConnection`、`BidiBrowser` 与 `BidiNetworkIntercept` 内部持有动态容器（`std.AutoHashMapUnmanaged` / `std.ArrayList`），使用完毕后须调用 `.deinit()`（或依赖作用域 RAII `~init()` 析构）以确保 `DebugAllocator` 零泄漏。
- `BidiSession`、`BidiUserContext`、`BidiBrowsingContext`、`BidiNavigation`、`BidiFrame`、`BidiRealm`、`BidiDialog`、`BidiRequest`、`BidiResponse` 与 `BidiInput` 全部采用定长栈缓冲区设计，零堆分配。
