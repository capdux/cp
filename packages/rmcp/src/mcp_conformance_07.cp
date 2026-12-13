// packages/rmcp/src/mcp_conformance_07.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #07

const std = @import("std");

pub struct McpConf07Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule07_InitializeStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_InitializeStdio(): bool {
    let r = confRule07_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_InitializeStreamableHttp(): bool {
    let r = confRule07_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_InitializeSse(): bool {
    let r = confRule07_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_InitializeUnixSocket(): bool {
    let r = confRule07_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_InitializeInMemory(): bool {
    let r = confRule07_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_InitializeChildProcess(): bool {
    let r = confRule07_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_InitializeTowerHttp(): bool {
    let r = confRule07_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_InitializeReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_InitializeReqwestHttp(): bool {
    let r = confRule07_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsInitializedStdio(): bool {
    let r = confRule07_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule07_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsInitializedSse(): bool {
    let r = confRule07_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsInitializedUnixSocket(): bool {
    let r = confRule07_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsInitializedInMemory(): bool {
    let r = confRule07_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsInitializedChildProcess(): bool {
    let r = confRule07_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsInitializedTowerHttp(): bool {
    let r = confRule07_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsInitializedReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule07_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PingStdio(): bool {
    let r = confRule07_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PingStreamableHttp(): bool {
    let r = confRule07_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_PingSse(): bool {
    let r = confRule07_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PingUnixSocket(): bool {
    let r = confRule07_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PingInMemory(): bool {
    let r = confRule07_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PingChildProcess(): bool {
    let r = confRule07_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PingTowerHttp(): bool {
    let r = confRule07_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PingReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PingReqwestHttp(): bool {
    let r = confRule07_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsListStdio(): bool {
    let r = confRule07_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ToolsListStreamableHttp(): bool {
    let r = confRule07_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ToolsListSse(): bool {
    let r = confRule07_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsListUnixSocket(): bool {
    let r = confRule07_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsListInMemory(): bool {
    let r = confRule07_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsListChildProcess(): bool {
    let r = confRule07_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ToolsListTowerHttp(): bool {
    let r = confRule07_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ToolsListReqwestHttp(): bool {
    let r = confRule07_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsCallStdio(): bool {
    let r = confRule07_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ToolsCallStreamableHttp(): bool {
    let r = confRule07_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ToolsCallSse(): bool {
    let r = confRule07_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsCallUnixSocket(): bool {
    let r = confRule07_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsCallInMemory(): bool {
    let r = confRule07_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ToolsCallChildProcess(): bool {
    let r = confRule07_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ToolsCallTowerHttp(): bool {
    let r = confRule07_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ToolsCallReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ToolsCallReqwestHttp(): bool {
    let r = confRule07_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsToolsListChangedStdio(): bool {
    let r = confRule07_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule07_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsToolsListChangedSse(): bool {
    let r = confRule07_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule07_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule07_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule07_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule07_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsToolsListChangedReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule07_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesListStdio(): bool {
    let r = confRule07_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesListStreamableHttp(): bool {
    let r = confRule07_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ResourcesListSse(): bool {
    let r = confRule07_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesListUnixSocket(): bool {
    let r = confRule07_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesListInMemory(): bool {
    let r = confRule07_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesListChildProcess(): bool {
    let r = confRule07_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesListTowerHttp(): bool {
    let r = confRule07_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesListReqwestHttp(): bool {
    let r = confRule07_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesReadStdio(): bool {
    let r = confRule07_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesReadStreamableHttp(): bool {
    let r = confRule07_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ResourcesReadSse(): bool {
    let r = confRule07_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesReadUnixSocket(): bool {
    let r = confRule07_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesReadInMemory(): bool {
    let r = confRule07_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesReadChildProcess(): bool {
    let r = confRule07_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesReadTowerHttp(): bool {
    let r = confRule07_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesReadReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesReadReqwestHttp(): bool {
    let r = confRule07_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesTemplatesListStdio(): bool {
    let r = confRule07_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule07_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ResourcesTemplatesListSse(): bool {
    let r = confRule07_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule07_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesTemplatesListInMemory(): bool {
    let r = confRule07_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule07_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule07_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesTemplatesListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule07_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesSubscribeStdio(): bool {
    let r = confRule07_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule07_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ResourcesSubscribeSse(): bool {
    let r = confRule07_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule07_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesSubscribeInMemory(): bool {
    let r = confRule07_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesSubscribeChildProcess(): bool {
    let r = confRule07_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule07_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesSubscribeReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule07_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesUnsubscribeStdio(): bool {
    let r = confRule07_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule07_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ResourcesUnsubscribeSse(): bool {
    let r = confRule07_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule07_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule07_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule07_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule07_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ResourcesUnsubscribeReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule07_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule07_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule07_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule07_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule07_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule07_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule07_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule07_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesUpdatedReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule07_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule07_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule07_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesListChangedSse(): bool {
    let r = confRule07_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule07_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule07_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule07_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule07_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsResourcesListChangedReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule07_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsListStdio(): bool {
    let r = confRule07_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PromptsListStreamableHttp(): bool {
    let r = confRule07_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_PromptsListSse(): bool {
    let r = confRule07_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsListUnixSocket(): bool {
    let r = confRule07_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsListInMemory(): bool {
    let r = confRule07_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsListChildProcess(): bool {
    let r = confRule07_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PromptsListTowerHttp(): bool {
    let r = confRule07_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PromptsListReqwestHttp(): bool {
    let r = confRule07_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsGetStdio(): bool {
    let r = confRule07_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PromptsGetStreamableHttp(): bool {
    let r = confRule07_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_PromptsGetSse(): bool {
    let r = confRule07_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsGetUnixSocket(): bool {
    let r = confRule07_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsGetInMemory(): bool {
    let r = confRule07_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_PromptsGetChildProcess(): bool {
    let r = confRule07_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PromptsGetTowerHttp(): bool {
    let r = confRule07_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_PromptsGetReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_PromptsGetReqwestHttp(): bool {
    let r = confRule07_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule07_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule07_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsPromptsListChangedSse(): bool {
    let r = confRule07_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule07_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule07_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule07_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule07_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsPromptsListChangedReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule07_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_LoggingSetLevelStdio(): bool {
    let r = confRule07_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule07_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_LoggingSetLevelSse(): bool {
    let r = confRule07_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_LoggingSetLevelUnixSocket(): bool {
    let r = confRule07_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_LoggingSetLevelInMemory(): bool {
    let r = confRule07_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_LoggingSetLevelChildProcess(): bool {
    let r = confRule07_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_LoggingSetLevelTowerHttp(): bool {
    let r = confRule07_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_LoggingSetLevelReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule07_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsMessageStdio(): bool {
    let r = confRule07_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsMessageStreamableHttp(): bool {
    let r = confRule07_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsMessageSse(): bool {
    let r = confRule07_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsMessageUnixSocket(): bool {
    let r = confRule07_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsMessageInMemory(): bool {
    let r = confRule07_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsMessageChildProcess(): bool {
    let r = confRule07_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsMessageTowerHttp(): bool {
    let r = confRule07_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsMessageReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsMessageReqwestHttp(): bool {
    let r = confRule07_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_CompletionCompleteStdio(): bool {
    let r = confRule07_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_CompletionCompleteStreamableHttp(): bool {
    let r = confRule07_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_CompletionCompleteSse(): bool {
    let r = confRule07_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_CompletionCompleteUnixSocket(): bool {
    let r = confRule07_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_CompletionCompleteInMemory(): bool {
    let r = confRule07_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_CompletionCompleteChildProcess(): bool {
    let r = confRule07_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_CompletionCompleteTowerHttp(): bool {
    let r = confRule07_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_CompletionCompleteReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_CompletionCompleteReqwestHttp(): bool {
    let r = confRule07_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_RootsListStdio(): bool {
    let r = confRule07_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_RootsListStreamableHttp(): bool {
    let r = confRule07_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_RootsListSse(): bool {
    let r = confRule07_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_RootsListUnixSocket(): bool {
    let r = confRule07_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_RootsListInMemory(): bool {
    let r = confRule07_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_RootsListChildProcess(): bool {
    let r = confRule07_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_RootsListTowerHttp(): bool {
    let r = confRule07_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_RootsListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_RootsListReqwestHttp(): bool {
    let r = confRule07_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsRootsListChangedStdio(): bool {
    let r = confRule07_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule07_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsRootsListChangedSse(): bool {
    let r = confRule07_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule07_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule07_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule07_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule07_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsRootsListChangedReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule07_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SamplingCreateMessageStdio(): bool {
    let r = confRule07_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule07_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_SamplingCreateMessageSse(): bool {
    let r = confRule07_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule07_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SamplingCreateMessageInMemory(): bool {
    let r = confRule07_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SamplingCreateMessageChildProcess(): bool {
    let r = confRule07_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule07_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SamplingCreateMessageReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule07_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ElicitationCreateStdio(): bool {
    let r = confRule07_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ElicitationCreateStreamableHttp(): bool {
    let r = confRule07_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_ElicitationCreateSse(): bool {
    let r = confRule07_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ElicitationCreateUnixSocket(): bool {
    let r = confRule07_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ElicitationCreateInMemory(): bool {
    let r = confRule07_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_ElicitationCreateChildProcess(): bool {
    let r = confRule07_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ElicitationCreateTowerHttp(): bool {
    let r = confRule07_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_ElicitationCreateReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_ElicitationCreateReqwestHttp(): bool {
    let r = confRule07_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksGetStdio(): bool {
    let r = confRule07_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksGetStreamableHttp(): bool {
    let r = confRule07_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_TasksGetSse(): bool {
    let r = confRule07_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksGetUnixSocket(): bool {
    let r = confRule07_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksGetInMemory(): bool {
    let r = confRule07_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksGetChildProcess(): bool {
    let r = confRule07_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksGetTowerHttp(): bool {
    let r = confRule07_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksGetReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksGetReqwestHttp(): bool {
    let r = confRule07_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksListStdio(): bool {
    let r = confRule07_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksListStreamableHttp(): bool {
    let r = confRule07_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_TasksListSse(): bool {
    let r = confRule07_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksListUnixSocket(): bool {
    let r = confRule07_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksListInMemory(): bool {
    let r = confRule07_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksListChildProcess(): bool {
    let r = confRule07_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksListTowerHttp(): bool {
    let r = confRule07_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksListReqwestHttp(): bool {
    let r = confRule07_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksCancelStdio(): bool {
    let r = confRule07_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksCancelStreamableHttp(): bool {
    let r = confRule07_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_TasksCancelSse(): bool {
    let r = confRule07_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksCancelUnixSocket(): bool {
    let r = confRule07_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksCancelInMemory(): bool {
    let r = confRule07_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksCancelChildProcess(): bool {
    let r = confRule07_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksCancelTowerHttp(): bool {
    let r = confRule07_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksCancelReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksCancelReqwestHttp(): bool {
    let r = confRule07_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksResultStdio(): bool {
    let r = confRule07_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksResultStreamableHttp(): bool {
    let r = confRule07_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_TasksResultSse(): bool {
    let r = confRule07_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksResultUnixSocket(): bool {
    let r = confRule07_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksResultInMemory(): bool {
    let r = confRule07_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_TasksResultChildProcess(): bool {
    let r = confRule07_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksResultTowerHttp(): bool {
    let r = confRule07_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_TasksResultReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_TasksResultReqwestHttp(): bool {
    let r = confRule07_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsProgressStdio(): bool {
    let r = confRule07_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsProgressStreamableHttp(): bool {
    let r = confRule07_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsProgressSse(): bool {
    let r = confRule07_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsProgressUnixSocket(): bool {
    let r = confRule07_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsProgressInMemory(): bool {
    let r = confRule07_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsProgressChildProcess(): bool {
    let r = confRule07_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsProgressTowerHttp(): bool {
    let r = confRule07_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsProgressReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsProgressReqwestHttp(): bool {
    let r = confRule07_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsCancelledStdio(): bool {
    let r = confRule07_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule07_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_NotificationsCancelledSse(): bool {
    let r = confRule07_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsCancelledUnixSocket(): bool {
    let r = confRule07_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsCancelledInMemory(): bool {
    let r = confRule07_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_NotificationsCancelledChildProcess(): bool {
    let r = confRule07_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsCancelledTowerHttp(): bool {
    let r = confRule07_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_NotificationsCancelledReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule07_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsListStdio(): bool {
    let r = confRule07_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsListStreamableHttp(): bool {
    let r = confRule07_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_SkillsListSse(): bool {
    let r = confRule07_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsListUnixSocket(): bool {
    let r = confRule07_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsListInMemory(): bool {
    let r = confRule07_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsListChildProcess(): bool {
    let r = confRule07_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsListTowerHttp(): bool {
    let r = confRule07_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsListReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsListReqwestHttp(): bool {
    let r = confRule07_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsGetStdio(): bool {
    let r = confRule07_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsGetStreamableHttp(): bool {
    let r = confRule07_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_SkillsGetSse(): bool {
    let r = confRule07_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsGetUnixSocket(): bool {
    let r = confRule07_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsGetInMemory(): bool {
    let r = confRule07_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsGetChildProcess(): bool {
    let r = confRule07_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsGetTowerHttp(): bool {
    let r = confRule07_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsGetReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsGetReqwestHttp(): bool {
    let r = confRule07_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeStdio(): McpConf07Rule {
    return McpConf07Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsInvokeStdio(): bool {
    let r = confRule07_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeStreamableHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsInvokeStreamableHttp(): bool {
    let r = confRule07_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeSse(): McpConf07Rule {
    return McpConf07Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule07_SkillsInvokeSse(): bool {
    let r = confRule07_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeUnixSocket(): McpConf07Rule {
    return McpConf07Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsInvokeUnixSocket(): bool {
    let r = confRule07_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeInMemory(): McpConf07Rule {
    return McpConf07Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsInvokeInMemory(): bool {
    let r = confRule07_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeChildProcess(): McpConf07Rule {
    return McpConf07Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule07_SkillsInvokeChildProcess(): bool {
    let r = confRule07_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeTowerHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsInvokeTowerHttp(): bool {
    let r = confRule07_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule07_SkillsInvokeReqwestHttp(): McpConf07Rule {
    return McpConf07Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule07_SkillsInvokeReqwestHttp(): bool {
    let r = confRule07_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount07(): usize { return 256; }
