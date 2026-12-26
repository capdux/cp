// Origin: _ref/orca/src/main/acp/ & src/main/native-chat/ & src/main/agent-hooks/ & src/main/antigravity/accounts/ (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp — Unified Pure-CP Strict-RAII Agent Client Protocol (ACP) core,
// Chat<->Terminal session state machine, OpenCode/Antigravity/ClaudeCode dialect adapters,
// Agent Hooks "Needs You" tracker, multi-account quota pool, and AG-UI SSE streaming bridge.
// 100% Pure Safe CP (zero FFI, zero unsafe, zero manual heap allocations).

export * from "./protocol.cp";
export * from "./session.cp";
export * from "./dialects.cp";
export * from "./hooksQuota.cp";
export * from "./aguiBridge.cp";
