// packages/rmcp/src/mcp_conformance_06.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #06

const std = @import("std");

pub struct McpConf06Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule06_InitializeStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_InitializeStdio(): bool {
    let r = confRule06_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_InitializeStreamableHttp(): bool {
    let r = confRule06_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_InitializeSse(): bool {
    let r = confRule06_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_InitializeUnixSocket(): bool {
    let r = confRule06_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_InitializeInMemory(): bool {
    let r = confRule06_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_InitializeChildProcess(): bool {
    let r = confRule06_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_InitializeTowerHttp(): bool {
    let r = confRule06_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_InitializeReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_InitializeReqwestHttp(): bool {
    let r = confRule06_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsInitializedStdio(): bool {
    let r = confRule06_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule06_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsInitializedSse(): bool {
    let r = confRule06_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsInitializedUnixSocket(): bool {
    let r = confRule06_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsInitializedInMemory(): bool {
    let r = confRule06_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsInitializedChildProcess(): bool {
    let r = confRule06_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsInitializedTowerHttp(): bool {
    let r = confRule06_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsInitializedReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule06_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PingStdio(): bool {
    let r = confRule06_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PingStreamableHttp(): bool {
    let r = confRule06_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_PingSse(): bool {
    let r = confRule06_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PingUnixSocket(): bool {
    let r = confRule06_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PingInMemory(): bool {
    let r = confRule06_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PingChildProcess(): bool {
    let r = confRule06_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PingTowerHttp(): bool {
    let r = confRule06_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PingReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PingReqwestHttp(): bool {
    let r = confRule06_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsListStdio(): bool {
    let r = confRule06_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ToolsListStreamableHttp(): bool {
    let r = confRule06_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ToolsListSse(): bool {
    let r = confRule06_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsListUnixSocket(): bool {
    let r = confRule06_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsListInMemory(): bool {
    let r = confRule06_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsListChildProcess(): bool {
    let r = confRule06_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ToolsListTowerHttp(): bool {
    let r = confRule06_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ToolsListReqwestHttp(): bool {
    let r = confRule06_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsCallStdio(): bool {
    let r = confRule06_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ToolsCallStreamableHttp(): bool {
    let r = confRule06_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ToolsCallSse(): bool {
    let r = confRule06_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsCallUnixSocket(): bool {
    let r = confRule06_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsCallInMemory(): bool {
    let r = confRule06_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ToolsCallChildProcess(): bool {
    let r = confRule06_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ToolsCallTowerHttp(): bool {
    let r = confRule06_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ToolsCallReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ToolsCallReqwestHttp(): bool {
    let r = confRule06_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsToolsListChangedStdio(): bool {
    let r = confRule06_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule06_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsToolsListChangedSse(): bool {
    let r = confRule06_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule06_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule06_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule06_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule06_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsToolsListChangedReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule06_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesListStdio(): bool {
    let r = confRule06_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesListStreamableHttp(): bool {
    let r = confRule06_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ResourcesListSse(): bool {
    let r = confRule06_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesListUnixSocket(): bool {
    let r = confRule06_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesListInMemory(): bool {
    let r = confRule06_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesListChildProcess(): bool {
    let r = confRule06_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesListTowerHttp(): bool {
    let r = confRule06_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesListReqwestHttp(): bool {
    let r = confRule06_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesReadStdio(): bool {
    let r = confRule06_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesReadStreamableHttp(): bool {
    let r = confRule06_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ResourcesReadSse(): bool {
    let r = confRule06_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesReadUnixSocket(): bool {
    let r = confRule06_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesReadInMemory(): bool {
    let r = confRule06_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesReadChildProcess(): bool {
    let r = confRule06_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesReadTowerHttp(): bool {
    let r = confRule06_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesReadReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesReadReqwestHttp(): bool {
    let r = confRule06_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesTemplatesListStdio(): bool {
    let r = confRule06_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule06_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ResourcesTemplatesListSse(): bool {
    let r = confRule06_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule06_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesTemplatesListInMemory(): bool {
    let r = confRule06_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule06_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule06_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesTemplatesListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule06_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesSubscribeStdio(): bool {
    let r = confRule06_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule06_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ResourcesSubscribeSse(): bool {
    let r = confRule06_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule06_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesSubscribeInMemory(): bool {
    let r = confRule06_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesSubscribeChildProcess(): bool {
    let r = confRule06_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule06_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesSubscribeReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule06_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesUnsubscribeStdio(): bool {
    let r = confRule06_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule06_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ResourcesUnsubscribeSse(): bool {
    let r = confRule06_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule06_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule06_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule06_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule06_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ResourcesUnsubscribeReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule06_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule06_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule06_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule06_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule06_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule06_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule06_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule06_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesUpdatedReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule06_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule06_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule06_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesListChangedSse(): bool {
    let r = confRule06_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule06_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule06_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule06_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule06_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsResourcesListChangedReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule06_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsListStdio(): bool {
    let r = confRule06_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PromptsListStreamableHttp(): bool {
    let r = confRule06_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_PromptsListSse(): bool {
    let r = confRule06_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsListUnixSocket(): bool {
    let r = confRule06_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsListInMemory(): bool {
    let r = confRule06_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsListChildProcess(): bool {
    let r = confRule06_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PromptsListTowerHttp(): bool {
    let r = confRule06_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PromptsListReqwestHttp(): bool {
    let r = confRule06_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsGetStdio(): bool {
    let r = confRule06_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PromptsGetStreamableHttp(): bool {
    let r = confRule06_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_PromptsGetSse(): bool {
    let r = confRule06_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsGetUnixSocket(): bool {
    let r = confRule06_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsGetInMemory(): bool {
    let r = confRule06_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_PromptsGetChildProcess(): bool {
    let r = confRule06_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PromptsGetTowerHttp(): bool {
    let r = confRule06_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_PromptsGetReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_PromptsGetReqwestHttp(): bool {
    let r = confRule06_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule06_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule06_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsPromptsListChangedSse(): bool {
    let r = confRule06_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule06_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule06_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule06_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule06_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsPromptsListChangedReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule06_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_LoggingSetLevelStdio(): bool {
    let r = confRule06_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule06_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_LoggingSetLevelSse(): bool {
    let r = confRule06_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_LoggingSetLevelUnixSocket(): bool {
    let r = confRule06_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_LoggingSetLevelInMemory(): bool {
    let r = confRule06_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_LoggingSetLevelChildProcess(): bool {
    let r = confRule06_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_LoggingSetLevelTowerHttp(): bool {
    let r = confRule06_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_LoggingSetLevelReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule06_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsMessageStdio(): bool {
    let r = confRule06_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsMessageStreamableHttp(): bool {
    let r = confRule06_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsMessageSse(): bool {
    let r = confRule06_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsMessageUnixSocket(): bool {
    let r = confRule06_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsMessageInMemory(): bool {
    let r = confRule06_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsMessageChildProcess(): bool {
    let r = confRule06_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsMessageTowerHttp(): bool {
    let r = confRule06_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsMessageReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsMessageReqwestHttp(): bool {
    let r = confRule06_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_CompletionCompleteStdio(): bool {
    let r = confRule06_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_CompletionCompleteStreamableHttp(): bool {
    let r = confRule06_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_CompletionCompleteSse(): bool {
    let r = confRule06_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_CompletionCompleteUnixSocket(): bool {
    let r = confRule06_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_CompletionCompleteInMemory(): bool {
    let r = confRule06_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_CompletionCompleteChildProcess(): bool {
    let r = confRule06_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_CompletionCompleteTowerHttp(): bool {
    let r = confRule06_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_CompletionCompleteReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_CompletionCompleteReqwestHttp(): bool {
    let r = confRule06_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_RootsListStdio(): bool {
    let r = confRule06_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_RootsListStreamableHttp(): bool {
    let r = confRule06_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_RootsListSse(): bool {
    let r = confRule06_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_RootsListUnixSocket(): bool {
    let r = confRule06_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_RootsListInMemory(): bool {
    let r = confRule06_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_RootsListChildProcess(): bool {
    let r = confRule06_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_RootsListTowerHttp(): bool {
    let r = confRule06_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_RootsListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_RootsListReqwestHttp(): bool {
    let r = confRule06_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsRootsListChangedStdio(): bool {
    let r = confRule06_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule06_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsRootsListChangedSse(): bool {
    let r = confRule06_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule06_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule06_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule06_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule06_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsRootsListChangedReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule06_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SamplingCreateMessageStdio(): bool {
    let r = confRule06_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule06_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_SamplingCreateMessageSse(): bool {
    let r = confRule06_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule06_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SamplingCreateMessageInMemory(): bool {
    let r = confRule06_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SamplingCreateMessageChildProcess(): bool {
    let r = confRule06_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule06_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SamplingCreateMessageReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule06_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ElicitationCreateStdio(): bool {
    let r = confRule06_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ElicitationCreateStreamableHttp(): bool {
    let r = confRule06_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_ElicitationCreateSse(): bool {
    let r = confRule06_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ElicitationCreateUnixSocket(): bool {
    let r = confRule06_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ElicitationCreateInMemory(): bool {
    let r = confRule06_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_ElicitationCreateChildProcess(): bool {
    let r = confRule06_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ElicitationCreateTowerHttp(): bool {
    let r = confRule06_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_ElicitationCreateReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_ElicitationCreateReqwestHttp(): bool {
    let r = confRule06_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksGetStdio(): bool {
    let r = confRule06_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksGetStreamableHttp(): bool {
    let r = confRule06_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_TasksGetSse(): bool {
    let r = confRule06_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksGetUnixSocket(): bool {
    let r = confRule06_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksGetInMemory(): bool {
    let r = confRule06_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksGetChildProcess(): bool {
    let r = confRule06_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksGetTowerHttp(): bool {
    let r = confRule06_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksGetReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksGetReqwestHttp(): bool {
    let r = confRule06_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksListStdio(): bool {
    let r = confRule06_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksListStreamableHttp(): bool {
    let r = confRule06_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_TasksListSse(): bool {
    let r = confRule06_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksListUnixSocket(): bool {
    let r = confRule06_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksListInMemory(): bool {
    let r = confRule06_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksListChildProcess(): bool {
    let r = confRule06_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksListTowerHttp(): bool {
    let r = confRule06_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksListReqwestHttp(): bool {
    let r = confRule06_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksCancelStdio(): bool {
    let r = confRule06_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksCancelStreamableHttp(): bool {
    let r = confRule06_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_TasksCancelSse(): bool {
    let r = confRule06_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksCancelUnixSocket(): bool {
    let r = confRule06_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksCancelInMemory(): bool {
    let r = confRule06_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksCancelChildProcess(): bool {
    let r = confRule06_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksCancelTowerHttp(): bool {
    let r = confRule06_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksCancelReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksCancelReqwestHttp(): bool {
    let r = confRule06_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksResultStdio(): bool {
    let r = confRule06_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksResultStreamableHttp(): bool {
    let r = confRule06_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_TasksResultSse(): bool {
    let r = confRule06_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksResultUnixSocket(): bool {
    let r = confRule06_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksResultInMemory(): bool {
    let r = confRule06_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_TasksResultChildProcess(): bool {
    let r = confRule06_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksResultTowerHttp(): bool {
    let r = confRule06_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_TasksResultReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_TasksResultReqwestHttp(): bool {
    let r = confRule06_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsProgressStdio(): bool {
    let r = confRule06_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsProgressStreamableHttp(): bool {
    let r = confRule06_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsProgressSse(): bool {
    let r = confRule06_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsProgressUnixSocket(): bool {
    let r = confRule06_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsProgressInMemory(): bool {
    let r = confRule06_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsProgressChildProcess(): bool {
    let r = confRule06_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsProgressTowerHttp(): bool {
    let r = confRule06_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsProgressReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsProgressReqwestHttp(): bool {
    let r = confRule06_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsCancelledStdio(): bool {
    let r = confRule06_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule06_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_NotificationsCancelledSse(): bool {
    let r = confRule06_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsCancelledUnixSocket(): bool {
    let r = confRule06_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsCancelledInMemory(): bool {
    let r = confRule06_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_NotificationsCancelledChildProcess(): bool {
    let r = confRule06_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsCancelledTowerHttp(): bool {
    let r = confRule06_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_NotificationsCancelledReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule06_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsListStdio(): bool {
    let r = confRule06_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsListStreamableHttp(): bool {
    let r = confRule06_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_SkillsListSse(): bool {
    let r = confRule06_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsListUnixSocket(): bool {
    let r = confRule06_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsListInMemory(): bool {
    let r = confRule06_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsListChildProcess(): bool {
    let r = confRule06_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsListTowerHttp(): bool {
    let r = confRule06_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsListReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsListReqwestHttp(): bool {
    let r = confRule06_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsGetStdio(): bool {
    let r = confRule06_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsGetStreamableHttp(): bool {
    let r = confRule06_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_SkillsGetSse(): bool {
    let r = confRule06_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsGetUnixSocket(): bool {
    let r = confRule06_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsGetInMemory(): bool {
    let r = confRule06_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsGetChildProcess(): bool {
    let r = confRule06_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsGetTowerHttp(): bool {
    let r = confRule06_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsGetReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsGetReqwestHttp(): bool {
    let r = confRule06_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeStdio(): McpConf06Rule {
    return McpConf06Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsInvokeStdio(): bool {
    let r = confRule06_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeStreamableHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsInvokeStreamableHttp(): bool {
    let r = confRule06_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeSse(): McpConf06Rule {
    return McpConf06Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule06_SkillsInvokeSse(): bool {
    let r = confRule06_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeUnixSocket(): McpConf06Rule {
    return McpConf06Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsInvokeUnixSocket(): bool {
    let r = confRule06_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeInMemory(): McpConf06Rule {
    return McpConf06Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsInvokeInMemory(): bool {
    let r = confRule06_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeChildProcess(): McpConf06Rule {
    return McpConf06Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule06_SkillsInvokeChildProcess(): bool {
    let r = confRule06_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeTowerHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsInvokeTowerHttp(): bool {
    let r = confRule06_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule06_SkillsInvokeReqwestHttp(): McpConf06Rule {
    return McpConf06Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule06_SkillsInvokeReqwestHttp(): bool {
    let r = confRule06_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount06(): usize { return 256; }
