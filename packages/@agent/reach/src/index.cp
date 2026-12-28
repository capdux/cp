// Origin: Promoted from /data/dev/capflow/src/reach/reachEngine.cp (MIT, Agent-Reach pure CP Strict-RAII)
// @agent/reach v0.1.0 — Unified Pure-CP Strict-RAII Agent-Reach 15-Channel Intelligence Suite.
// Exports:
//   - Core engine, SSRF guardrails, proxy config, SHA-256 hex digest, 24h bounded cache & 4 public channels
//     (github, v2ex, hackernews, web) + 15-channel catalog telemetry (`reachEngine.cp`)
//   - 4 media & finance channels (bilibili, youtube, xiaoyuzhou, xueqiu) (`channelsMedia.cp`)
//   - 7 compliance-first social & job channels (xiaohongshu, boss, reddit, twitter, linkedin, instagram, facebook)
//     with canonical URL normalization & zero-bypass `requires_human_login` gating (`channelsSocial.cp`)

export * from "./reachEngine.cp";
export * from "./channelsMedia.cp";
export * from "./channelsSocial.cp";
