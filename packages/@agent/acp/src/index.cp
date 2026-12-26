// Origin: _ref/orca/src/main/acp/ & src/main/native-chat/ & src/main/agent-hooks/ & src/main/ai-vault/ & src/main/antigravity/accounts/ (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp v0.2.0 — Unified Pure-CP Strict-RAII Agent Client Protocol (ACP) core,
// Chat<->Terminal session state machine, OpenCode/Antigravity/ClaudeCode dialect adapters,
// Agent Hooks "Needs You" tracker + idempotent auto-installer, multi-account quota pool,
// cross-agent AI Vault scanner + Session Handoff snapshots, and AG-UI SSE streaming bridge.
// 100% Pure Safe CP (zero FFI, zero unsafe, zero manual heap allocations).

export * from "./protocol.cp";
export * from "./session.cp";
export * from "./dialects.cp";
export * from "./hooksQuota.cp";
export * from "./aguiBridge.cp";
export * from "./hookInstaller.cp";
export * from "./vaultHandoff.cp";
export * from "./diffReview.cp";
