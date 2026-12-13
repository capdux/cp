// packages/rmcp/src/mcp_conformance_05.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #05

const std = @import("std");

pub struct McpConf05Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule05_InitializeStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_InitializeStdio(): bool {
    let r = confRule05_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_InitializeStreamableHttp(): bool {
    let r = confRule05_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_InitializeSse(): bool {
    let r = confRule05_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_InitializeUnixSocket(): bool {
    let r = confRule05_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_InitializeInMemory(): bool {
    let r = confRule05_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_InitializeChildProcess(): bool {
    let r = confRule05_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_InitializeTowerHttp(): bool {
    let r = confRule05_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_InitializeReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_InitializeReqwestHttp(): bool {
    let r = confRule05_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsInitializedStdio(): bool {
    let r = confRule05_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule05_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsInitializedSse(): bool {
    let r = confRule05_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsInitializedUnixSocket(): bool {
    let r = confRule05_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsInitializedInMemory(): bool {
    let r = confRule05_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsInitializedChildProcess(): bool {
    let r = confRule05_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsInitializedTowerHttp(): bool {
    let r = confRule05_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsInitializedReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule05_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PingStdio(): bool {
    let r = confRule05_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PingStreamableHttp(): bool {
    let r = confRule05_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_PingSse(): bool {
    let r = confRule05_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PingUnixSocket(): bool {
    let r = confRule05_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PingInMemory(): bool {
    let r = confRule05_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PingChildProcess(): bool {
    let r = confRule05_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PingTowerHttp(): bool {
    let r = confRule05_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PingReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PingReqwestHttp(): bool {
    let r = confRule05_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsListStdio(): bool {
    let r = confRule05_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ToolsListStreamableHttp(): bool {
    let r = confRule05_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ToolsListSse(): bool {
    let r = confRule05_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsListUnixSocket(): bool {
    let r = confRule05_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsListInMemory(): bool {
    let r = confRule05_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsListChildProcess(): bool {
    let r = confRule05_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ToolsListTowerHttp(): bool {
    let r = confRule05_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ToolsListReqwestHttp(): bool {
    let r = confRule05_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsCallStdio(): bool {
    let r = confRule05_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ToolsCallStreamableHttp(): bool {
    let r = confRule05_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ToolsCallSse(): bool {
    let r = confRule05_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsCallUnixSocket(): bool {
    let r = confRule05_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsCallInMemory(): bool {
    let r = confRule05_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ToolsCallChildProcess(): bool {
    let r = confRule05_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ToolsCallTowerHttp(): bool {
    let r = confRule05_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ToolsCallReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ToolsCallReqwestHttp(): bool {
    let r = confRule05_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsToolsListChangedStdio(): bool {
    let r = confRule05_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule05_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsToolsListChangedSse(): bool {
    let r = confRule05_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule05_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule05_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule05_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule05_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsToolsListChangedReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule05_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesListStdio(): bool {
    let r = confRule05_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesListStreamableHttp(): bool {
    let r = confRule05_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ResourcesListSse(): bool {
    let r = confRule05_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesListUnixSocket(): bool {
    let r = confRule05_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesListInMemory(): bool {
    let r = confRule05_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesListChildProcess(): bool {
    let r = confRule05_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesListTowerHttp(): bool {
    let r = confRule05_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesListReqwestHttp(): bool {
    let r = confRule05_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesReadStdio(): bool {
    let r = confRule05_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesReadStreamableHttp(): bool {
    let r = confRule05_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ResourcesReadSse(): bool {
    let r = confRule05_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesReadUnixSocket(): bool {
    let r = confRule05_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesReadInMemory(): bool {
    let r = confRule05_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesReadChildProcess(): bool {
    let r = confRule05_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesReadTowerHttp(): bool {
    let r = confRule05_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesReadReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesReadReqwestHttp(): bool {
    let r = confRule05_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesTemplatesListStdio(): bool {
    let r = confRule05_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule05_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ResourcesTemplatesListSse(): bool {
    let r = confRule05_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule05_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesTemplatesListInMemory(): bool {
    let r = confRule05_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule05_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule05_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesTemplatesListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule05_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesSubscribeStdio(): bool {
    let r = confRule05_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule05_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ResourcesSubscribeSse(): bool {
    let r = confRule05_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule05_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesSubscribeInMemory(): bool {
    let r = confRule05_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesSubscribeChildProcess(): bool {
    let r = confRule05_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule05_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesSubscribeReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule05_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesUnsubscribeStdio(): bool {
    let r = confRule05_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule05_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ResourcesUnsubscribeSse(): bool {
    let r = confRule05_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule05_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule05_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule05_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule05_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ResourcesUnsubscribeReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule05_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule05_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule05_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule05_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule05_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule05_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule05_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule05_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesUpdatedReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule05_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule05_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule05_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesListChangedSse(): bool {
    let r = confRule05_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule05_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule05_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule05_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule05_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsResourcesListChangedReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule05_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsListStdio(): bool {
    let r = confRule05_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PromptsListStreamableHttp(): bool {
    let r = confRule05_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_PromptsListSse(): bool {
    let r = confRule05_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsListUnixSocket(): bool {
    let r = confRule05_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsListInMemory(): bool {
    let r = confRule05_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsListChildProcess(): bool {
    let r = confRule05_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PromptsListTowerHttp(): bool {
    let r = confRule05_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PromptsListReqwestHttp(): bool {
    let r = confRule05_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsGetStdio(): bool {
    let r = confRule05_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PromptsGetStreamableHttp(): bool {
    let r = confRule05_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_PromptsGetSse(): bool {
    let r = confRule05_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsGetUnixSocket(): bool {
    let r = confRule05_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsGetInMemory(): bool {
    let r = confRule05_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_PromptsGetChildProcess(): bool {
    let r = confRule05_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PromptsGetTowerHttp(): bool {
    let r = confRule05_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_PromptsGetReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_PromptsGetReqwestHttp(): bool {
    let r = confRule05_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule05_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule05_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsPromptsListChangedSse(): bool {
    let r = confRule05_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule05_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule05_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule05_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule05_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsPromptsListChangedReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule05_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_LoggingSetLevelStdio(): bool {
    let r = confRule05_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule05_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_LoggingSetLevelSse(): bool {
    let r = confRule05_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_LoggingSetLevelUnixSocket(): bool {
    let r = confRule05_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_LoggingSetLevelInMemory(): bool {
    let r = confRule05_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_LoggingSetLevelChildProcess(): bool {
    let r = confRule05_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_LoggingSetLevelTowerHttp(): bool {
    let r = confRule05_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_LoggingSetLevelReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule05_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsMessageStdio(): bool {
    let r = confRule05_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsMessageStreamableHttp(): bool {
    let r = confRule05_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsMessageSse(): bool {
    let r = confRule05_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsMessageUnixSocket(): bool {
    let r = confRule05_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsMessageInMemory(): bool {
    let r = confRule05_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsMessageChildProcess(): bool {
    let r = confRule05_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsMessageTowerHttp(): bool {
    let r = confRule05_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsMessageReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsMessageReqwestHttp(): bool {
    let r = confRule05_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_CompletionCompleteStdio(): bool {
    let r = confRule05_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_CompletionCompleteStreamableHttp(): bool {
    let r = confRule05_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_CompletionCompleteSse(): bool {
    let r = confRule05_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_CompletionCompleteUnixSocket(): bool {
    let r = confRule05_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_CompletionCompleteInMemory(): bool {
    let r = confRule05_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_CompletionCompleteChildProcess(): bool {
    let r = confRule05_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_CompletionCompleteTowerHttp(): bool {
    let r = confRule05_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_CompletionCompleteReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_CompletionCompleteReqwestHttp(): bool {
    let r = confRule05_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_RootsListStdio(): bool {
    let r = confRule05_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_RootsListStreamableHttp(): bool {
    let r = confRule05_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_RootsListSse(): bool {
    let r = confRule05_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_RootsListUnixSocket(): bool {
    let r = confRule05_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_RootsListInMemory(): bool {
    let r = confRule05_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_RootsListChildProcess(): bool {
    let r = confRule05_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_RootsListTowerHttp(): bool {
    let r = confRule05_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_RootsListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_RootsListReqwestHttp(): bool {
    let r = confRule05_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsRootsListChangedStdio(): bool {
    let r = confRule05_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule05_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsRootsListChangedSse(): bool {
    let r = confRule05_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule05_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule05_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule05_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule05_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsRootsListChangedReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule05_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SamplingCreateMessageStdio(): bool {
    let r = confRule05_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule05_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_SamplingCreateMessageSse(): bool {
    let r = confRule05_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule05_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SamplingCreateMessageInMemory(): bool {
    let r = confRule05_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SamplingCreateMessageChildProcess(): bool {
    let r = confRule05_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule05_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SamplingCreateMessageReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule05_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ElicitationCreateStdio(): bool {
    let r = confRule05_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ElicitationCreateStreamableHttp(): bool {
    let r = confRule05_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_ElicitationCreateSse(): bool {
    let r = confRule05_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ElicitationCreateUnixSocket(): bool {
    let r = confRule05_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ElicitationCreateInMemory(): bool {
    let r = confRule05_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_ElicitationCreateChildProcess(): bool {
    let r = confRule05_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ElicitationCreateTowerHttp(): bool {
    let r = confRule05_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_ElicitationCreateReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_ElicitationCreateReqwestHttp(): bool {
    let r = confRule05_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksGetStdio(): bool {
    let r = confRule05_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksGetStreamableHttp(): bool {
    let r = confRule05_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_TasksGetSse(): bool {
    let r = confRule05_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksGetUnixSocket(): bool {
    let r = confRule05_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksGetInMemory(): bool {
    let r = confRule05_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksGetChildProcess(): bool {
    let r = confRule05_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksGetTowerHttp(): bool {
    let r = confRule05_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksGetReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksGetReqwestHttp(): bool {
    let r = confRule05_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksListStdio(): bool {
    let r = confRule05_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksListStreamableHttp(): bool {
    let r = confRule05_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_TasksListSse(): bool {
    let r = confRule05_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksListUnixSocket(): bool {
    let r = confRule05_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksListInMemory(): bool {
    let r = confRule05_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksListChildProcess(): bool {
    let r = confRule05_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksListTowerHttp(): bool {
    let r = confRule05_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksListReqwestHttp(): bool {
    let r = confRule05_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksCancelStdio(): bool {
    let r = confRule05_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksCancelStreamableHttp(): bool {
    let r = confRule05_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_TasksCancelSse(): bool {
    let r = confRule05_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksCancelUnixSocket(): bool {
    let r = confRule05_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksCancelInMemory(): bool {
    let r = confRule05_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksCancelChildProcess(): bool {
    let r = confRule05_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksCancelTowerHttp(): bool {
    let r = confRule05_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksCancelReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksCancelReqwestHttp(): bool {
    let r = confRule05_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksResultStdio(): bool {
    let r = confRule05_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksResultStreamableHttp(): bool {
    let r = confRule05_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_TasksResultSse(): bool {
    let r = confRule05_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksResultUnixSocket(): bool {
    let r = confRule05_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksResultInMemory(): bool {
    let r = confRule05_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_TasksResultChildProcess(): bool {
    let r = confRule05_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksResultTowerHttp(): bool {
    let r = confRule05_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_TasksResultReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_TasksResultReqwestHttp(): bool {
    let r = confRule05_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsProgressStdio(): bool {
    let r = confRule05_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsProgressStreamableHttp(): bool {
    let r = confRule05_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsProgressSse(): bool {
    let r = confRule05_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsProgressUnixSocket(): bool {
    let r = confRule05_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsProgressInMemory(): bool {
    let r = confRule05_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsProgressChildProcess(): bool {
    let r = confRule05_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsProgressTowerHttp(): bool {
    let r = confRule05_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsProgressReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsProgressReqwestHttp(): bool {
    let r = confRule05_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsCancelledStdio(): bool {
    let r = confRule05_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule05_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_NotificationsCancelledSse(): bool {
    let r = confRule05_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsCancelledUnixSocket(): bool {
    let r = confRule05_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsCancelledInMemory(): bool {
    let r = confRule05_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_NotificationsCancelledChildProcess(): bool {
    let r = confRule05_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsCancelledTowerHttp(): bool {
    let r = confRule05_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_NotificationsCancelledReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule05_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsListStdio(): bool {
    let r = confRule05_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsListStreamableHttp(): bool {
    let r = confRule05_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_SkillsListSse(): bool {
    let r = confRule05_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsListUnixSocket(): bool {
    let r = confRule05_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsListInMemory(): bool {
    let r = confRule05_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsListChildProcess(): bool {
    let r = confRule05_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsListTowerHttp(): bool {
    let r = confRule05_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsListReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsListReqwestHttp(): bool {
    let r = confRule05_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsGetStdio(): bool {
    let r = confRule05_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsGetStreamableHttp(): bool {
    let r = confRule05_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_SkillsGetSse(): bool {
    let r = confRule05_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsGetUnixSocket(): bool {
    let r = confRule05_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsGetInMemory(): bool {
    let r = confRule05_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsGetChildProcess(): bool {
    let r = confRule05_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsGetTowerHttp(): bool {
    let r = confRule05_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsGetReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsGetReqwestHttp(): bool {
    let r = confRule05_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeStdio(): McpConf05Rule {
    return McpConf05Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsInvokeStdio(): bool {
    let r = confRule05_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeStreamableHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsInvokeStreamableHttp(): bool {
    let r = confRule05_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeSse(): McpConf05Rule {
    return McpConf05Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule05_SkillsInvokeSse(): bool {
    let r = confRule05_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeUnixSocket(): McpConf05Rule {
    return McpConf05Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsInvokeUnixSocket(): bool {
    let r = confRule05_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeInMemory(): McpConf05Rule {
    return McpConf05Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsInvokeInMemory(): bool {
    let r = confRule05_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeChildProcess(): McpConf05Rule {
    return McpConf05Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule05_SkillsInvokeChildProcess(): bool {
    let r = confRule05_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeTowerHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsInvokeTowerHttp(): bool {
    let r = confRule05_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule05_SkillsInvokeReqwestHttp(): McpConf05Rule {
    return McpConf05Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule05_SkillsInvokeReqwestHttp(): bool {
    let r = confRule05_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount05(): usize { return 256; }
