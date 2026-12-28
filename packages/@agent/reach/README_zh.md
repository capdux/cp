# `@agent/reach`

纯 CP、Strict-RAII（零手动堆分配、零泄露）的 **Agent-Reach 15 渠道全网情报获取引擎**，由 CapFlow 核心模块晋升为 CP 官方 `@agent/*` 生态包，提供 SSRF 安全防护、无 Shell 直调 `execv` 抓取、代理支持、24 小时有界共享缓存与合规优先的人工登录门控。

## 核心特性

- **15 大渠道统一 JSON 协议**：
  - **4 个云端公开渠道（`reachEngine.cp`）**：`github`（仓库元信息与 Top 开放 Issue）、`v2ex`（热门与帖子详情）、`hackernews`（Firebase Top Stories）、`web`（SSRF 守卫的公开 HTTPS 网页标题与正文提取）。
  - **4 个音视频与财经渠道（`channelsMedia.cp`）**：`bilibili`（热门榜与 BV 视频详情）、`youtube`（官方公开 oEmbed）、`xiaoyuzhou`（播客单集元数据与可直接对接 Whisper/Groq 的音频直链提取）、`xueqiu`（礼貌公开抓取 + 自动识别登录/验证门控）。
  - **7 个社交与招聘渠道（`channelsSocial.cp`）**：`reddit`（公开版块 JSON + 登录态回退）、`xiaohongshu`（小红书）、`boss`（BOSS 直聘）、`twitter`（X）、`linkedin`、`instagram`、`facebook`，支持 `@handle`、`r/subreddit` 与 UTF-8 中文搜索词规范化 URL 构建及用户合法 Cookie 会话透传。
- **强制 SSRF 安全守卫（`isSafePublicHttpsUrl`）**：
  - 仅放行公网 `https://`；拦截 `http://`、`file://`、`localhost`/`.localhost`/`.local`/`.internal`、私有网段（`10/8`、`172.16/12`、`192.168/16`）、CGNAT（`100.64/10`）、回环（`127/8`）、云元数据（`169.254/16`）、`0.0.0.0`、八进制混淆 IPv4、IPv6 字面量、`@` 用户信息、控制字符与反斜杠。
- **零 Shell 子进程抓取与代理支持**：
  - 采用 POSIX `pipe` + `fork` + `execv("/usr/bin/curl", ...)` + `waitpid` 直调，绝不经由 `/bin/sh`，强制 `--` 参数终结、256 KB 响应体上限、6 秒超时与最多 3 次重定向。
  - 原生支持通过 `CAP_REACH_PROXY_URL`（优先）或 `CAPFLOW_PROXY_URL`（兼容）环境变量配置出口代理（`readProxyEnv` / `isProxyConfigured`）。
- **24 小时有界共享缓存（`ReachEngine`）**：
  - 64 条有界容量、86,400 秒（`CACHE_TTL_SEC`）TTL、最旧条目自动淘汰、按域名抓取计数、SHA-256 摘要（`sha256Hex`）与 15 渠道实时遥测目录（`channelsJson()`）。
- **合规优先、零绕过人工登录门控**：
  - 严禁绕过登录墙或反爬验证；未提供用户合法 Cookie 或触发登录墙 / HTTP 401 / 403 / 429 时，统一返回结构化 `{"ok":false,"requires_human_login":true,"error":"requires_human_login",...}`，且绝不在任何输出中回显 Cookie 内容。

## 快速上手

```cp
const std = @import("std");
import {
    ReachEngine,
    isSafePublicHttpsUrl,
    detectChannel,
    dispatchMediaChannelJson,
    dispatchSocialChannelJson,
} from "@agent/reach";

const alloc = std.heap.page_allocator;
let engine = ReachEngine.init(alloc);
defer engine.deinit();

// 1. SSRF URL 安全校验
const safe = isSafePublicHttpsUrl("https://api.github.com/repos/google-research/harness2");

// 2. 查询公开渠道（自动命中 24h 共享缓存）
let gh = engine.queryJson(alloc, "auto", "google-research/harness2", 1770000000)?;
defer gh.deinit();

// 3. 分发音视频与社交渠道
let yt = dispatchMediaChannelJson(alloc, "youtube", "dQw4w9WgXcQ")?;
defer yt.deinit();

let social = dispatchSocialChannelJson(alloc, "twitter", "@deepseek_ai", "")?;
defer social.deinit();

// 4. 导出 15 渠道目录与缓存遥测
let catalog = engine.channelsJson(alloc)?;
defer catalog.deinit();
```

## 许可证

MIT
