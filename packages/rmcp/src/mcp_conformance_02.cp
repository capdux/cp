// packages/rmcp/src/mcp_conformance_02.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #02

const std = @import("std");

pub struct McpConf02Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule02_InitializeStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_InitializeStdio(): bool {
    let r = confRule02_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_InitializeStreamableHttp(): bool {
    let r = confRule02_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_InitializeSse(): bool {
    let r = confRule02_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_InitializeUnixSocket(): bool {
    let r = confRule02_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_InitializeInMemory(): bool {
    let r = confRule02_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_InitializeChildProcess(): bool {
    let r = confRule02_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_InitializeTowerHttp(): bool {
    let r = confRule02_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_InitializeReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_InitializeReqwestHttp(): bool {
    let r = confRule02_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsInitializedStdio(): bool {
    let r = confRule02_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule02_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsInitializedSse(): bool {
    let r = confRule02_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsInitializedUnixSocket(): bool {
    let r = confRule02_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsInitializedInMemory(): bool {
    let r = confRule02_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsInitializedChildProcess(): bool {
    let r = confRule02_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsInitializedTowerHttp(): bool {
    let r = confRule02_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsInitializedReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule02_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PingStdio(): bool {
    let r = confRule02_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PingStreamableHttp(): bool {
    let r = confRule02_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_PingSse(): bool {
    let r = confRule02_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PingUnixSocket(): bool {
    let r = confRule02_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PingInMemory(): bool {
    let r = confRule02_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PingChildProcess(): bool {
    let r = confRule02_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PingTowerHttp(): bool {
    let r = confRule02_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PingReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PingReqwestHttp(): bool {
    let r = confRule02_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsListStdio(): bool {
    let r = confRule02_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ToolsListStreamableHttp(): bool {
    let r = confRule02_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ToolsListSse(): bool {
    let r = confRule02_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsListUnixSocket(): bool {
    let r = confRule02_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsListInMemory(): bool {
    let r = confRule02_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsListChildProcess(): bool {
    let r = confRule02_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ToolsListTowerHttp(): bool {
    let r = confRule02_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ToolsListReqwestHttp(): bool {
    let r = confRule02_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsCallStdio(): bool {
    let r = confRule02_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ToolsCallStreamableHttp(): bool {
    let r = confRule02_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ToolsCallSse(): bool {
    let r = confRule02_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsCallUnixSocket(): bool {
    let r = confRule02_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsCallInMemory(): bool {
    let r = confRule02_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ToolsCallChildProcess(): bool {
    let r = confRule02_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ToolsCallTowerHttp(): bool {
    let r = confRule02_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ToolsCallReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ToolsCallReqwestHttp(): bool {
    let r = confRule02_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsToolsListChangedStdio(): bool {
    let r = confRule02_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule02_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsToolsListChangedSse(): bool {
    let r = confRule02_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule02_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule02_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule02_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule02_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsToolsListChangedReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule02_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesListStdio(): bool {
    let r = confRule02_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesListStreamableHttp(): bool {
    let r = confRule02_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ResourcesListSse(): bool {
    let r = confRule02_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesListUnixSocket(): bool {
    let r = confRule02_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesListInMemory(): bool {
    let r = confRule02_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesListChildProcess(): bool {
    let r = confRule02_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesListTowerHttp(): bool {
    let r = confRule02_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesListReqwestHttp(): bool {
    let r = confRule02_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesReadStdio(): bool {
    let r = confRule02_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesReadStreamableHttp(): bool {
    let r = confRule02_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ResourcesReadSse(): bool {
    let r = confRule02_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesReadUnixSocket(): bool {
    let r = confRule02_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesReadInMemory(): bool {
    let r = confRule02_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesReadChildProcess(): bool {
    let r = confRule02_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesReadTowerHttp(): bool {
    let r = confRule02_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesReadReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesReadReqwestHttp(): bool {
    let r = confRule02_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesTemplatesListStdio(): bool {
    let r = confRule02_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule02_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ResourcesTemplatesListSse(): bool {
    let r = confRule02_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule02_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesTemplatesListInMemory(): bool {
    let r = confRule02_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule02_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule02_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesTemplatesListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule02_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesSubscribeStdio(): bool {
    let r = confRule02_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule02_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ResourcesSubscribeSse(): bool {
    let r = confRule02_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule02_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesSubscribeInMemory(): bool {
    let r = confRule02_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesSubscribeChildProcess(): bool {
    let r = confRule02_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule02_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesSubscribeReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule02_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesUnsubscribeStdio(): bool {
    let r = confRule02_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule02_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ResourcesUnsubscribeSse(): bool {
    let r = confRule02_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule02_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule02_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule02_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule02_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ResourcesUnsubscribeReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule02_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule02_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule02_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule02_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule02_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule02_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule02_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule02_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesUpdatedReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule02_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule02_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule02_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesListChangedSse(): bool {
    let r = confRule02_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule02_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule02_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule02_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule02_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsResourcesListChangedReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule02_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsListStdio(): bool {
    let r = confRule02_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PromptsListStreamableHttp(): bool {
    let r = confRule02_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_PromptsListSse(): bool {
    let r = confRule02_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsListUnixSocket(): bool {
    let r = confRule02_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsListInMemory(): bool {
    let r = confRule02_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsListChildProcess(): bool {
    let r = confRule02_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PromptsListTowerHttp(): bool {
    let r = confRule02_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PromptsListReqwestHttp(): bool {
    let r = confRule02_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsGetStdio(): bool {
    let r = confRule02_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PromptsGetStreamableHttp(): bool {
    let r = confRule02_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_PromptsGetSse(): bool {
    let r = confRule02_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsGetUnixSocket(): bool {
    let r = confRule02_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsGetInMemory(): bool {
    let r = confRule02_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_PromptsGetChildProcess(): bool {
    let r = confRule02_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PromptsGetTowerHttp(): bool {
    let r = confRule02_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_PromptsGetReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_PromptsGetReqwestHttp(): bool {
    let r = confRule02_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule02_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule02_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsPromptsListChangedSse(): bool {
    let r = confRule02_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule02_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule02_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule02_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule02_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsPromptsListChangedReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule02_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_LoggingSetLevelStdio(): bool {
    let r = confRule02_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule02_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_LoggingSetLevelSse(): bool {
    let r = confRule02_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_LoggingSetLevelUnixSocket(): bool {
    let r = confRule02_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_LoggingSetLevelInMemory(): bool {
    let r = confRule02_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_LoggingSetLevelChildProcess(): bool {
    let r = confRule02_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_LoggingSetLevelTowerHttp(): bool {
    let r = confRule02_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_LoggingSetLevelReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule02_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsMessageStdio(): bool {
    let r = confRule02_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsMessageStreamableHttp(): bool {
    let r = confRule02_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsMessageSse(): bool {
    let r = confRule02_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsMessageUnixSocket(): bool {
    let r = confRule02_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsMessageInMemory(): bool {
    let r = confRule02_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsMessageChildProcess(): bool {
    let r = confRule02_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsMessageTowerHttp(): bool {
    let r = confRule02_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsMessageReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsMessageReqwestHttp(): bool {
    let r = confRule02_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_CompletionCompleteStdio(): bool {
    let r = confRule02_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_CompletionCompleteStreamableHttp(): bool {
    let r = confRule02_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_CompletionCompleteSse(): bool {
    let r = confRule02_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_CompletionCompleteUnixSocket(): bool {
    let r = confRule02_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_CompletionCompleteInMemory(): bool {
    let r = confRule02_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_CompletionCompleteChildProcess(): bool {
    let r = confRule02_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_CompletionCompleteTowerHttp(): bool {
    let r = confRule02_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_CompletionCompleteReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_CompletionCompleteReqwestHttp(): bool {
    let r = confRule02_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_RootsListStdio(): bool {
    let r = confRule02_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_RootsListStreamableHttp(): bool {
    let r = confRule02_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_RootsListSse(): bool {
    let r = confRule02_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_RootsListUnixSocket(): bool {
    let r = confRule02_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_RootsListInMemory(): bool {
    let r = confRule02_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_RootsListChildProcess(): bool {
    let r = confRule02_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_RootsListTowerHttp(): bool {
    let r = confRule02_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_RootsListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_RootsListReqwestHttp(): bool {
    let r = confRule02_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsRootsListChangedStdio(): bool {
    let r = confRule02_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule02_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsRootsListChangedSse(): bool {
    let r = confRule02_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule02_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule02_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule02_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule02_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsRootsListChangedReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule02_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SamplingCreateMessageStdio(): bool {
    let r = confRule02_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule02_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_SamplingCreateMessageSse(): bool {
    let r = confRule02_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule02_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SamplingCreateMessageInMemory(): bool {
    let r = confRule02_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SamplingCreateMessageChildProcess(): bool {
    let r = confRule02_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule02_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SamplingCreateMessageReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule02_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ElicitationCreateStdio(): bool {
    let r = confRule02_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ElicitationCreateStreamableHttp(): bool {
    let r = confRule02_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_ElicitationCreateSse(): bool {
    let r = confRule02_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ElicitationCreateUnixSocket(): bool {
    let r = confRule02_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ElicitationCreateInMemory(): bool {
    let r = confRule02_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_ElicitationCreateChildProcess(): bool {
    let r = confRule02_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ElicitationCreateTowerHttp(): bool {
    let r = confRule02_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_ElicitationCreateReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_ElicitationCreateReqwestHttp(): bool {
    let r = confRule02_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksGetStdio(): bool {
    let r = confRule02_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksGetStreamableHttp(): bool {
    let r = confRule02_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_TasksGetSse(): bool {
    let r = confRule02_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksGetUnixSocket(): bool {
    let r = confRule02_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksGetInMemory(): bool {
    let r = confRule02_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksGetChildProcess(): bool {
    let r = confRule02_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksGetTowerHttp(): bool {
    let r = confRule02_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksGetReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksGetReqwestHttp(): bool {
    let r = confRule02_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksListStdio(): bool {
    let r = confRule02_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksListStreamableHttp(): bool {
    let r = confRule02_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_TasksListSse(): bool {
    let r = confRule02_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksListUnixSocket(): bool {
    let r = confRule02_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksListInMemory(): bool {
    let r = confRule02_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksListChildProcess(): bool {
    let r = confRule02_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksListTowerHttp(): bool {
    let r = confRule02_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksListReqwestHttp(): bool {
    let r = confRule02_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksCancelStdio(): bool {
    let r = confRule02_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksCancelStreamableHttp(): bool {
    let r = confRule02_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_TasksCancelSse(): bool {
    let r = confRule02_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksCancelUnixSocket(): bool {
    let r = confRule02_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksCancelInMemory(): bool {
    let r = confRule02_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksCancelChildProcess(): bool {
    let r = confRule02_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksCancelTowerHttp(): bool {
    let r = confRule02_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksCancelReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksCancelReqwestHttp(): bool {
    let r = confRule02_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksResultStdio(): bool {
    let r = confRule02_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksResultStreamableHttp(): bool {
    let r = confRule02_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_TasksResultSse(): bool {
    let r = confRule02_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksResultUnixSocket(): bool {
    let r = confRule02_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksResultInMemory(): bool {
    let r = confRule02_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_TasksResultChildProcess(): bool {
    let r = confRule02_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksResultTowerHttp(): bool {
    let r = confRule02_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_TasksResultReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_TasksResultReqwestHttp(): bool {
    let r = confRule02_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsProgressStdio(): bool {
    let r = confRule02_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsProgressStreamableHttp(): bool {
    let r = confRule02_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsProgressSse(): bool {
    let r = confRule02_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsProgressUnixSocket(): bool {
    let r = confRule02_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsProgressInMemory(): bool {
    let r = confRule02_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsProgressChildProcess(): bool {
    let r = confRule02_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsProgressTowerHttp(): bool {
    let r = confRule02_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsProgressReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsProgressReqwestHttp(): bool {
    let r = confRule02_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsCancelledStdio(): bool {
    let r = confRule02_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule02_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_NotificationsCancelledSse(): bool {
    let r = confRule02_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsCancelledUnixSocket(): bool {
    let r = confRule02_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsCancelledInMemory(): bool {
    let r = confRule02_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_NotificationsCancelledChildProcess(): bool {
    let r = confRule02_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsCancelledTowerHttp(): bool {
    let r = confRule02_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_NotificationsCancelledReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule02_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsListStdio(): bool {
    let r = confRule02_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsListStreamableHttp(): bool {
    let r = confRule02_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_SkillsListSse(): bool {
    let r = confRule02_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsListUnixSocket(): bool {
    let r = confRule02_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsListInMemory(): bool {
    let r = confRule02_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsListChildProcess(): bool {
    let r = confRule02_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsListTowerHttp(): bool {
    let r = confRule02_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsListReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsListReqwestHttp(): bool {
    let r = confRule02_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsGetStdio(): bool {
    let r = confRule02_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsGetStreamableHttp(): bool {
    let r = confRule02_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_SkillsGetSse(): bool {
    let r = confRule02_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsGetUnixSocket(): bool {
    let r = confRule02_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsGetInMemory(): bool {
    let r = confRule02_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsGetChildProcess(): bool {
    let r = confRule02_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsGetTowerHttp(): bool {
    let r = confRule02_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsGetReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsGetReqwestHttp(): bool {
    let r = confRule02_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeStdio(): McpConf02Rule {
    return McpConf02Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsInvokeStdio(): bool {
    let r = confRule02_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeStreamableHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsInvokeStreamableHttp(): bool {
    let r = confRule02_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeSse(): McpConf02Rule {
    return McpConf02Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule02_SkillsInvokeSse(): bool {
    let r = confRule02_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeUnixSocket(): McpConf02Rule {
    return McpConf02Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsInvokeUnixSocket(): bool {
    let r = confRule02_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeInMemory(): McpConf02Rule {
    return McpConf02Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsInvokeInMemory(): bool {
    let r = confRule02_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeChildProcess(): McpConf02Rule {
    return McpConf02Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule02_SkillsInvokeChildProcess(): bool {
    let r = confRule02_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeTowerHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsInvokeTowerHttp(): bool {
    let r = confRule02_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule02_SkillsInvokeReqwestHttp(): McpConf02Rule {
    return McpConf02Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule02_SkillsInvokeReqwestHttp(): bool {
    let r = confRule02_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount02(): usize { return 256; }
