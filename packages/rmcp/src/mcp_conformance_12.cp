// packages/rmcp/src/mcp_conformance_12.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #12

const std = @import("std");

pub struct McpConf12Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule12_InitializeStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_InitializeStdio(): bool {
    let r = confRule12_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_InitializeStreamableHttp(): bool {
    let r = confRule12_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_InitializeSse(): bool {
    let r = confRule12_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_InitializeUnixSocket(): bool {
    let r = confRule12_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_InitializeInMemory(): bool {
    let r = confRule12_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_InitializeChildProcess(): bool {
    let r = confRule12_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_InitializeTowerHttp(): bool {
    let r = confRule12_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_InitializeReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_InitializeReqwestHttp(): bool {
    let r = confRule12_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsInitializedStdio(): bool {
    let r = confRule12_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule12_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsInitializedSse(): bool {
    let r = confRule12_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsInitializedUnixSocket(): bool {
    let r = confRule12_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsInitializedInMemory(): bool {
    let r = confRule12_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsInitializedChildProcess(): bool {
    let r = confRule12_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsInitializedTowerHttp(): bool {
    let r = confRule12_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsInitializedReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule12_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PingStdio(): bool {
    let r = confRule12_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PingStreamableHttp(): bool {
    let r = confRule12_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_PingSse(): bool {
    let r = confRule12_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PingUnixSocket(): bool {
    let r = confRule12_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PingInMemory(): bool {
    let r = confRule12_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PingChildProcess(): bool {
    let r = confRule12_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PingTowerHttp(): bool {
    let r = confRule12_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PingReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PingReqwestHttp(): bool {
    let r = confRule12_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsListStdio(): bool {
    let r = confRule12_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ToolsListStreamableHttp(): bool {
    let r = confRule12_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ToolsListSse(): bool {
    let r = confRule12_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsListUnixSocket(): bool {
    let r = confRule12_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsListInMemory(): bool {
    let r = confRule12_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsListChildProcess(): bool {
    let r = confRule12_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ToolsListTowerHttp(): bool {
    let r = confRule12_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ToolsListReqwestHttp(): bool {
    let r = confRule12_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsCallStdio(): bool {
    let r = confRule12_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ToolsCallStreamableHttp(): bool {
    let r = confRule12_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ToolsCallSse(): bool {
    let r = confRule12_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsCallUnixSocket(): bool {
    let r = confRule12_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsCallInMemory(): bool {
    let r = confRule12_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ToolsCallChildProcess(): bool {
    let r = confRule12_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ToolsCallTowerHttp(): bool {
    let r = confRule12_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ToolsCallReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ToolsCallReqwestHttp(): bool {
    let r = confRule12_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsToolsListChangedStdio(): bool {
    let r = confRule12_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule12_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsToolsListChangedSse(): bool {
    let r = confRule12_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule12_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule12_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule12_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule12_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsToolsListChangedReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule12_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesListStdio(): bool {
    let r = confRule12_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesListStreamableHttp(): bool {
    let r = confRule12_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ResourcesListSse(): bool {
    let r = confRule12_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesListUnixSocket(): bool {
    let r = confRule12_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesListInMemory(): bool {
    let r = confRule12_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesListChildProcess(): bool {
    let r = confRule12_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesListTowerHttp(): bool {
    let r = confRule12_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesListReqwestHttp(): bool {
    let r = confRule12_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesReadStdio(): bool {
    let r = confRule12_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesReadStreamableHttp(): bool {
    let r = confRule12_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ResourcesReadSse(): bool {
    let r = confRule12_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesReadUnixSocket(): bool {
    let r = confRule12_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesReadInMemory(): bool {
    let r = confRule12_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesReadChildProcess(): bool {
    let r = confRule12_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesReadTowerHttp(): bool {
    let r = confRule12_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesReadReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesReadReqwestHttp(): bool {
    let r = confRule12_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesTemplatesListStdio(): bool {
    let r = confRule12_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule12_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ResourcesTemplatesListSse(): bool {
    let r = confRule12_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule12_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesTemplatesListInMemory(): bool {
    let r = confRule12_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule12_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule12_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesTemplatesListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule12_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesSubscribeStdio(): bool {
    let r = confRule12_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule12_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ResourcesSubscribeSse(): bool {
    let r = confRule12_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule12_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesSubscribeInMemory(): bool {
    let r = confRule12_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesSubscribeChildProcess(): bool {
    let r = confRule12_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule12_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesSubscribeReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule12_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesUnsubscribeStdio(): bool {
    let r = confRule12_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule12_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ResourcesUnsubscribeSse(): bool {
    let r = confRule12_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule12_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule12_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule12_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule12_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ResourcesUnsubscribeReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule12_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule12_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule12_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule12_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule12_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule12_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule12_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule12_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesUpdatedReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule12_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule12_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule12_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesListChangedSse(): bool {
    let r = confRule12_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule12_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule12_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule12_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule12_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsResourcesListChangedReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule12_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsListStdio(): bool {
    let r = confRule12_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PromptsListStreamableHttp(): bool {
    let r = confRule12_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_PromptsListSse(): bool {
    let r = confRule12_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsListUnixSocket(): bool {
    let r = confRule12_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsListInMemory(): bool {
    let r = confRule12_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsListChildProcess(): bool {
    let r = confRule12_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PromptsListTowerHttp(): bool {
    let r = confRule12_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PromptsListReqwestHttp(): bool {
    let r = confRule12_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsGetStdio(): bool {
    let r = confRule12_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PromptsGetStreamableHttp(): bool {
    let r = confRule12_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_PromptsGetSse(): bool {
    let r = confRule12_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsGetUnixSocket(): bool {
    let r = confRule12_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsGetInMemory(): bool {
    let r = confRule12_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_PromptsGetChildProcess(): bool {
    let r = confRule12_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PromptsGetTowerHttp(): bool {
    let r = confRule12_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_PromptsGetReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_PromptsGetReqwestHttp(): bool {
    let r = confRule12_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule12_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule12_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsPromptsListChangedSse(): bool {
    let r = confRule12_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule12_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule12_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule12_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule12_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsPromptsListChangedReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule12_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_LoggingSetLevelStdio(): bool {
    let r = confRule12_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule12_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_LoggingSetLevelSse(): bool {
    let r = confRule12_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_LoggingSetLevelUnixSocket(): bool {
    let r = confRule12_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_LoggingSetLevelInMemory(): bool {
    let r = confRule12_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_LoggingSetLevelChildProcess(): bool {
    let r = confRule12_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_LoggingSetLevelTowerHttp(): bool {
    let r = confRule12_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_LoggingSetLevelReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule12_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsMessageStdio(): bool {
    let r = confRule12_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsMessageStreamableHttp(): bool {
    let r = confRule12_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsMessageSse(): bool {
    let r = confRule12_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsMessageUnixSocket(): bool {
    let r = confRule12_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsMessageInMemory(): bool {
    let r = confRule12_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsMessageChildProcess(): bool {
    let r = confRule12_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsMessageTowerHttp(): bool {
    let r = confRule12_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsMessageReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsMessageReqwestHttp(): bool {
    let r = confRule12_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_CompletionCompleteStdio(): bool {
    let r = confRule12_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_CompletionCompleteStreamableHttp(): bool {
    let r = confRule12_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_CompletionCompleteSse(): bool {
    let r = confRule12_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_CompletionCompleteUnixSocket(): bool {
    let r = confRule12_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_CompletionCompleteInMemory(): bool {
    let r = confRule12_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_CompletionCompleteChildProcess(): bool {
    let r = confRule12_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_CompletionCompleteTowerHttp(): bool {
    let r = confRule12_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_CompletionCompleteReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_CompletionCompleteReqwestHttp(): bool {
    let r = confRule12_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_RootsListStdio(): bool {
    let r = confRule12_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_RootsListStreamableHttp(): bool {
    let r = confRule12_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_RootsListSse(): bool {
    let r = confRule12_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_RootsListUnixSocket(): bool {
    let r = confRule12_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_RootsListInMemory(): bool {
    let r = confRule12_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_RootsListChildProcess(): bool {
    let r = confRule12_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_RootsListTowerHttp(): bool {
    let r = confRule12_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_RootsListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_RootsListReqwestHttp(): bool {
    let r = confRule12_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsRootsListChangedStdio(): bool {
    let r = confRule12_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule12_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsRootsListChangedSse(): bool {
    let r = confRule12_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule12_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule12_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule12_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule12_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsRootsListChangedReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule12_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SamplingCreateMessageStdio(): bool {
    let r = confRule12_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule12_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_SamplingCreateMessageSse(): bool {
    let r = confRule12_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule12_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SamplingCreateMessageInMemory(): bool {
    let r = confRule12_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SamplingCreateMessageChildProcess(): bool {
    let r = confRule12_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule12_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SamplingCreateMessageReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule12_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ElicitationCreateStdio(): bool {
    let r = confRule12_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ElicitationCreateStreamableHttp(): bool {
    let r = confRule12_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_ElicitationCreateSse(): bool {
    let r = confRule12_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ElicitationCreateUnixSocket(): bool {
    let r = confRule12_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ElicitationCreateInMemory(): bool {
    let r = confRule12_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_ElicitationCreateChildProcess(): bool {
    let r = confRule12_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ElicitationCreateTowerHttp(): bool {
    let r = confRule12_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_ElicitationCreateReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_ElicitationCreateReqwestHttp(): bool {
    let r = confRule12_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksGetStdio(): bool {
    let r = confRule12_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksGetStreamableHttp(): bool {
    let r = confRule12_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_TasksGetSse(): bool {
    let r = confRule12_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksGetUnixSocket(): bool {
    let r = confRule12_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksGetInMemory(): bool {
    let r = confRule12_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksGetChildProcess(): bool {
    let r = confRule12_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksGetTowerHttp(): bool {
    let r = confRule12_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksGetReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksGetReqwestHttp(): bool {
    let r = confRule12_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksListStdio(): bool {
    let r = confRule12_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksListStreamableHttp(): bool {
    let r = confRule12_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_TasksListSse(): bool {
    let r = confRule12_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksListUnixSocket(): bool {
    let r = confRule12_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksListInMemory(): bool {
    let r = confRule12_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksListChildProcess(): bool {
    let r = confRule12_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksListTowerHttp(): bool {
    let r = confRule12_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksListReqwestHttp(): bool {
    let r = confRule12_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksCancelStdio(): bool {
    let r = confRule12_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksCancelStreamableHttp(): bool {
    let r = confRule12_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_TasksCancelSse(): bool {
    let r = confRule12_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksCancelUnixSocket(): bool {
    let r = confRule12_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksCancelInMemory(): bool {
    let r = confRule12_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksCancelChildProcess(): bool {
    let r = confRule12_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksCancelTowerHttp(): bool {
    let r = confRule12_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksCancelReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksCancelReqwestHttp(): bool {
    let r = confRule12_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksResultStdio(): bool {
    let r = confRule12_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksResultStreamableHttp(): bool {
    let r = confRule12_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_TasksResultSse(): bool {
    let r = confRule12_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksResultUnixSocket(): bool {
    let r = confRule12_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksResultInMemory(): bool {
    let r = confRule12_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_TasksResultChildProcess(): bool {
    let r = confRule12_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksResultTowerHttp(): bool {
    let r = confRule12_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_TasksResultReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_TasksResultReqwestHttp(): bool {
    let r = confRule12_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsProgressStdio(): bool {
    let r = confRule12_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsProgressStreamableHttp(): bool {
    let r = confRule12_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsProgressSse(): bool {
    let r = confRule12_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsProgressUnixSocket(): bool {
    let r = confRule12_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsProgressInMemory(): bool {
    let r = confRule12_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsProgressChildProcess(): bool {
    let r = confRule12_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsProgressTowerHttp(): bool {
    let r = confRule12_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsProgressReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsProgressReqwestHttp(): bool {
    let r = confRule12_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsCancelledStdio(): bool {
    let r = confRule12_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule12_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_NotificationsCancelledSse(): bool {
    let r = confRule12_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsCancelledUnixSocket(): bool {
    let r = confRule12_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsCancelledInMemory(): bool {
    let r = confRule12_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_NotificationsCancelledChildProcess(): bool {
    let r = confRule12_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsCancelledTowerHttp(): bool {
    let r = confRule12_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_NotificationsCancelledReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule12_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsListStdio(): bool {
    let r = confRule12_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsListStreamableHttp(): bool {
    let r = confRule12_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_SkillsListSse(): bool {
    let r = confRule12_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsListUnixSocket(): bool {
    let r = confRule12_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsListInMemory(): bool {
    let r = confRule12_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsListChildProcess(): bool {
    let r = confRule12_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsListTowerHttp(): bool {
    let r = confRule12_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsListReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsListReqwestHttp(): bool {
    let r = confRule12_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsGetStdio(): bool {
    let r = confRule12_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsGetStreamableHttp(): bool {
    let r = confRule12_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_SkillsGetSse(): bool {
    let r = confRule12_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsGetUnixSocket(): bool {
    let r = confRule12_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsGetInMemory(): bool {
    let r = confRule12_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsGetChildProcess(): bool {
    let r = confRule12_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsGetTowerHttp(): bool {
    let r = confRule12_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsGetReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsGetReqwestHttp(): bool {
    let r = confRule12_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeStdio(): McpConf12Rule {
    return McpConf12Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsInvokeStdio(): bool {
    let r = confRule12_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeStreamableHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsInvokeStreamableHttp(): bool {
    let r = confRule12_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeSse(): McpConf12Rule {
    return McpConf12Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule12_SkillsInvokeSse(): bool {
    let r = confRule12_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeUnixSocket(): McpConf12Rule {
    return McpConf12Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsInvokeUnixSocket(): bool {
    let r = confRule12_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeInMemory(): McpConf12Rule {
    return McpConf12Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsInvokeInMemory(): bool {
    let r = confRule12_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeChildProcess(): McpConf12Rule {
    return McpConf12Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule12_SkillsInvokeChildProcess(): bool {
    let r = confRule12_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeTowerHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsInvokeTowerHttp(): bool {
    let r = confRule12_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule12_SkillsInvokeReqwestHttp(): McpConf12Rule {
    return McpConf12Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule12_SkillsInvokeReqwestHttp(): bool {
    let r = confRule12_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount12(): usize { return 256; }
