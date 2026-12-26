// Type declarations for @agent/acp v0.1.0 (Pure-CP Strict-RAII)
// Modules:
//   - protocol.cp   : AcpError, AcpDialectKind, AcpMethod, AcpStopReason, AcpUpdateKind,
//                     AcpContextUsage, AcpUsageLimit, AcpRpcFrame, encodeAcpRequest,
//                     encodeAcpNotification, encodeAcpPermissionReply, parseAcpRpcFrame
//   - session.cp    : AcpViewMode, AcpApprovalStatus, AcpPendingApproval, AcpActiveToolCall,
//                     AcpChildSession, AcpSessionState (Chat<->Terminal view switch + approvals)
//   - dialects.cp   : DialectSource, NormalizedEventKind, NormalizedDialectEvent,
//                     parseQuotaResetDurationMs, normalizeOpenCodeLine,
//                     normalizeAntigravityLine, normalizeClaudeCodeLine, normalizeDialectLine
//   - hooksQuota.cp : AgentHookKind, NeedsYouReason, NeedsYouTracker,
//                     classifyAgyQuotaGroup, AccountQuotaEntry, AccountQuotaPool
//   - aguiBridge.cp : AcpBridgeError, AcpBridgeEventKind, AcpBridgePayload, AcpAgUiBridge
export * from "./index.cp";
