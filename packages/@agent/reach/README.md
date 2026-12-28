# `@agent/reach`

Pure-CP, Strict-RAII **Agent-Reach 15-Channel Intelligence Engine** promoted from CapFlow — built for autonomous agents that need structured, SSRF-safe, compliance-first web, media, finance, and social channel intelligence with deterministic zero-leak memory management.

## Features

- **15 Supported Channels (Unified JSON Envelope)**:
  - **4 Cloud Public Channels (`reachEngine.cp`)**: `github` (repo metadata + top open issues), `v2ex` (hot topics & topic detail), `hackernews` (Firebase top stories), `web` (SSRF-guarded HTTPS HTML title & readable text extraction).
  - **4 Media & Finance Channels (`channelsMedia.cp`)**: `bilibili` (popular feed & BV video view), `youtube` (official public oEmbed), `xiaoyuzhou` (podcast episode metadata & Whisper/Groq-ready audio URL extraction), `xueqiu` (polite public quote fetch with automatic zero-bypass login gate detection).
  - **7 Social & Job Channels (`channelsSocial.cp`)**: `reddit` (public subreddit hot JSON + authenticated fallback), `xiaohongshu`, `boss` (BOSS Zhipin), `twitter` (X), `linkedin`, `instagram`, `facebook` — supporting canonical URL normalization (`@handles`, `r/subreddits`, percent-encoded UTF-8 queries) and compliant user-supplied cookie sessions.
- **Mandatory SSRF Guardrails (`isSafePublicHttpsUrl`)**:
  - Enforces `https://` only; rejects `http://`, `file://`, `localhost`, `.localhost`/`.local`/`.internal`, RFC 1918 (`10/8`, `172.16/12`, `192.168/16`), CGNAT (`100.64/10`), loopback (`127/8`), link-local / cloud metadata (`169.254/16`), unspecified (`0.0.0.0`), octal IPv4 obfuscation, IPv6 literals, `@` userinfo, control characters, and backslashes.
- **Zero-Shell Subprocess Fetching & Proxy Support**:
  - Uses direct POSIX `pipe` + `fork` + `execv("/usr/bin/curl", ...)` + `waitpid` with `--` argument termination, 256 KB hard response cap, 6s timeout, and 3-redirect cap (never invokes `/bin/sh`).
  - Supports outbound HTTP/SOCKS proxy via `CAP_REACH_PROXY_URL` (preferred) or `CAPFLOW_PROXY_URL` (`readProxyEnv` / `isProxyConfigured`).
- **24-Hour Bounded Shared Cache (`ReachEngine`)**:
  - 64-entry bounded cache with 86,400s (`CACHE_TTL_SEC`) TTL, oldest-entry eviction, per-domain polite fetch tracking, SHA-256 response digests (`sha256Hex`), and 15-channel catalog telemetry (`channelsJson()`).
- **Compliance-First Zero-Bypass Human Login Gate**:
  - Never attempts anti-bot or authentication bypass. When lawful user cookies are absent or a login wall / HTTP 401 / 403 / 429 is encountered, emits structured `{"ok":false,"requires_human_login":true,"error":"requires_human_login",...}` without ever echoing cookie values.

## Quick Example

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

// 1. Validate URLs against SSRF guardrails
const safe = isSafePublicHttpsUrl("https://api.github.com/repos/google-research/harness2");

// 2. Query public channels with automatic 24h caching
let gh = engine.queryJson(alloc, "auto", "google-research/harness2", 1770000000)?;
defer gh.deinit();

// 3. Dispatch media & social channels
let yt = dispatchMediaChannelJson(alloc, "youtube", "dQw4w9WgXcQ")?;
defer yt.deinit();

let social = dispatchSocialChannelJson(alloc, "twitter", "@deepseek_ai", "")?;
defer social.deinit();

// 4. Inspect 15-channel catalog & cache telemetry
let catalog = engine.channelsJson(alloc)?;
defer catalog.deinit();
```

## License

MIT
