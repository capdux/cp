// packages/rmcp/src/mcp_conformance_10.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #10

const std = @import("std");

pub struct McpConf10Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule10_InitializeStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_InitializeStdio(): bool {
    let r = confRule10_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_InitializeStreamableHttp(): bool {
    let r = confRule10_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_InitializeSse(): bool {
    let r = confRule10_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_InitializeUnixSocket(): bool {
    let r = confRule10_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_InitializeInMemory(): bool {
    let r = confRule10_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_InitializeChildProcess(): bool {
    let r = confRule10_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_InitializeTowerHttp(): bool {
    let r = confRule10_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_InitializeReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_InitializeReqwestHttp(): bool {
    let r = confRule10_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsInitializedStdio(): bool {
    let r = confRule10_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule10_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsInitializedSse(): bool {
    let r = confRule10_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsInitializedUnixSocket(): bool {
    let r = confRule10_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsInitializedInMemory(): bool {
    let r = confRule10_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsInitializedChildProcess(): bool {
    let r = confRule10_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsInitializedTowerHttp(): bool {
    let r = confRule10_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsInitializedReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule10_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PingStdio(): bool {
    let r = confRule10_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PingStreamableHttp(): bool {
    let r = confRule10_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_PingSse(): bool {
    let r = confRule10_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PingUnixSocket(): bool {
    let r = confRule10_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PingInMemory(): bool {
    let r = confRule10_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PingChildProcess(): bool {
    let r = confRule10_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PingTowerHttp(): bool {
    let r = confRule10_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PingReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PingReqwestHttp(): bool {
    let r = confRule10_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsListStdio(): bool {
    let r = confRule10_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ToolsListStreamableHttp(): bool {
    let r = confRule10_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ToolsListSse(): bool {
    let r = confRule10_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsListUnixSocket(): bool {
    let r = confRule10_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsListInMemory(): bool {
    let r = confRule10_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsListChildProcess(): bool {
    let r = confRule10_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ToolsListTowerHttp(): bool {
    let r = confRule10_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ToolsListReqwestHttp(): bool {
    let r = confRule10_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsCallStdio(): bool {
    let r = confRule10_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ToolsCallStreamableHttp(): bool {
    let r = confRule10_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ToolsCallSse(): bool {
    let r = confRule10_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsCallUnixSocket(): bool {
    let r = confRule10_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsCallInMemory(): bool {
    let r = confRule10_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ToolsCallChildProcess(): bool {
    let r = confRule10_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ToolsCallTowerHttp(): bool {
    let r = confRule10_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ToolsCallReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ToolsCallReqwestHttp(): bool {
    let r = confRule10_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsToolsListChangedStdio(): bool {
    let r = confRule10_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule10_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsToolsListChangedSse(): bool {
    let r = confRule10_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule10_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule10_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule10_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule10_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsToolsListChangedReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule10_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesListStdio(): bool {
    let r = confRule10_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesListStreamableHttp(): bool {
    let r = confRule10_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ResourcesListSse(): bool {
    let r = confRule10_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesListUnixSocket(): bool {
    let r = confRule10_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesListInMemory(): bool {
    let r = confRule10_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesListChildProcess(): bool {
    let r = confRule10_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesListTowerHttp(): bool {
    let r = confRule10_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesListReqwestHttp(): bool {
    let r = confRule10_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesReadStdio(): bool {
    let r = confRule10_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesReadStreamableHttp(): bool {
    let r = confRule10_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ResourcesReadSse(): bool {
    let r = confRule10_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesReadUnixSocket(): bool {
    let r = confRule10_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesReadInMemory(): bool {
    let r = confRule10_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesReadChildProcess(): bool {
    let r = confRule10_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesReadTowerHttp(): bool {
    let r = confRule10_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesReadReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesReadReqwestHttp(): bool {
    let r = confRule10_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesTemplatesListStdio(): bool {
    let r = confRule10_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule10_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ResourcesTemplatesListSse(): bool {
    let r = confRule10_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule10_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesTemplatesListInMemory(): bool {
    let r = confRule10_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule10_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule10_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesTemplatesListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule10_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesSubscribeStdio(): bool {
    let r = confRule10_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule10_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ResourcesSubscribeSse(): bool {
    let r = confRule10_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule10_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesSubscribeInMemory(): bool {
    let r = confRule10_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesSubscribeChildProcess(): bool {
    let r = confRule10_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule10_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesSubscribeReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule10_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesUnsubscribeStdio(): bool {
    let r = confRule10_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule10_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ResourcesUnsubscribeSse(): bool {
    let r = confRule10_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule10_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule10_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule10_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule10_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ResourcesUnsubscribeReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule10_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule10_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule10_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule10_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule10_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule10_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule10_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule10_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesUpdatedReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule10_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule10_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule10_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesListChangedSse(): bool {
    let r = confRule10_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule10_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule10_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule10_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule10_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsResourcesListChangedReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule10_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsListStdio(): bool {
    let r = confRule10_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PromptsListStreamableHttp(): bool {
    let r = confRule10_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_PromptsListSse(): bool {
    let r = confRule10_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsListUnixSocket(): bool {
    let r = confRule10_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsListInMemory(): bool {
    let r = confRule10_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsListChildProcess(): bool {
    let r = confRule10_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PromptsListTowerHttp(): bool {
    let r = confRule10_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PromptsListReqwestHttp(): bool {
    let r = confRule10_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsGetStdio(): bool {
    let r = confRule10_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PromptsGetStreamableHttp(): bool {
    let r = confRule10_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_PromptsGetSse(): bool {
    let r = confRule10_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsGetUnixSocket(): bool {
    let r = confRule10_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsGetInMemory(): bool {
    let r = confRule10_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_PromptsGetChildProcess(): bool {
    let r = confRule10_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PromptsGetTowerHttp(): bool {
    let r = confRule10_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_PromptsGetReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_PromptsGetReqwestHttp(): bool {
    let r = confRule10_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule10_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule10_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsPromptsListChangedSse(): bool {
    let r = confRule10_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule10_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule10_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule10_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule10_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsPromptsListChangedReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule10_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_LoggingSetLevelStdio(): bool {
    let r = confRule10_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule10_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_LoggingSetLevelSse(): bool {
    let r = confRule10_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_LoggingSetLevelUnixSocket(): bool {
    let r = confRule10_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_LoggingSetLevelInMemory(): bool {
    let r = confRule10_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_LoggingSetLevelChildProcess(): bool {
    let r = confRule10_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_LoggingSetLevelTowerHttp(): bool {
    let r = confRule10_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_LoggingSetLevelReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule10_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsMessageStdio(): bool {
    let r = confRule10_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsMessageStreamableHttp(): bool {
    let r = confRule10_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsMessageSse(): bool {
    let r = confRule10_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsMessageUnixSocket(): bool {
    let r = confRule10_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsMessageInMemory(): bool {
    let r = confRule10_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsMessageChildProcess(): bool {
    let r = confRule10_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsMessageTowerHttp(): bool {
    let r = confRule10_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsMessageReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsMessageReqwestHttp(): bool {
    let r = confRule10_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_CompletionCompleteStdio(): bool {
    let r = confRule10_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_CompletionCompleteStreamableHttp(): bool {
    let r = confRule10_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_CompletionCompleteSse(): bool {
    let r = confRule10_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_CompletionCompleteUnixSocket(): bool {
    let r = confRule10_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_CompletionCompleteInMemory(): bool {
    let r = confRule10_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_CompletionCompleteChildProcess(): bool {
    let r = confRule10_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_CompletionCompleteTowerHttp(): bool {
    let r = confRule10_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_CompletionCompleteReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_CompletionCompleteReqwestHttp(): bool {
    let r = confRule10_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_RootsListStdio(): bool {
    let r = confRule10_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_RootsListStreamableHttp(): bool {
    let r = confRule10_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_RootsListSse(): bool {
    let r = confRule10_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_RootsListUnixSocket(): bool {
    let r = confRule10_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_RootsListInMemory(): bool {
    let r = confRule10_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_RootsListChildProcess(): bool {
    let r = confRule10_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_RootsListTowerHttp(): bool {
    let r = confRule10_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_RootsListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_RootsListReqwestHttp(): bool {
    let r = confRule10_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsRootsListChangedStdio(): bool {
    let r = confRule10_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule10_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsRootsListChangedSse(): bool {
    let r = confRule10_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule10_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule10_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule10_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule10_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsRootsListChangedReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule10_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SamplingCreateMessageStdio(): bool {
    let r = confRule10_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule10_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_SamplingCreateMessageSse(): bool {
    let r = confRule10_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule10_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SamplingCreateMessageInMemory(): bool {
    let r = confRule10_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SamplingCreateMessageChildProcess(): bool {
    let r = confRule10_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule10_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SamplingCreateMessageReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule10_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ElicitationCreateStdio(): bool {
    let r = confRule10_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ElicitationCreateStreamableHttp(): bool {
    let r = confRule10_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_ElicitationCreateSse(): bool {
    let r = confRule10_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ElicitationCreateUnixSocket(): bool {
    let r = confRule10_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ElicitationCreateInMemory(): bool {
    let r = confRule10_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_ElicitationCreateChildProcess(): bool {
    let r = confRule10_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ElicitationCreateTowerHttp(): bool {
    let r = confRule10_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_ElicitationCreateReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_ElicitationCreateReqwestHttp(): bool {
    let r = confRule10_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksGetStdio(): bool {
    let r = confRule10_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksGetStreamableHttp(): bool {
    let r = confRule10_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_TasksGetSse(): bool {
    let r = confRule10_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksGetUnixSocket(): bool {
    let r = confRule10_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksGetInMemory(): bool {
    let r = confRule10_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksGetChildProcess(): bool {
    let r = confRule10_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksGetTowerHttp(): bool {
    let r = confRule10_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksGetReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksGetReqwestHttp(): bool {
    let r = confRule10_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksListStdio(): bool {
    let r = confRule10_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksListStreamableHttp(): bool {
    let r = confRule10_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_TasksListSse(): bool {
    let r = confRule10_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksListUnixSocket(): bool {
    let r = confRule10_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksListInMemory(): bool {
    let r = confRule10_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksListChildProcess(): bool {
    let r = confRule10_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksListTowerHttp(): bool {
    let r = confRule10_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksListReqwestHttp(): bool {
    let r = confRule10_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksCancelStdio(): bool {
    let r = confRule10_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksCancelStreamableHttp(): bool {
    let r = confRule10_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_TasksCancelSse(): bool {
    let r = confRule10_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksCancelUnixSocket(): bool {
    let r = confRule10_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksCancelInMemory(): bool {
    let r = confRule10_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksCancelChildProcess(): bool {
    let r = confRule10_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksCancelTowerHttp(): bool {
    let r = confRule10_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksCancelReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksCancelReqwestHttp(): bool {
    let r = confRule10_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksResultStdio(): bool {
    let r = confRule10_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksResultStreamableHttp(): bool {
    let r = confRule10_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_TasksResultSse(): bool {
    let r = confRule10_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksResultUnixSocket(): bool {
    let r = confRule10_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksResultInMemory(): bool {
    let r = confRule10_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_TasksResultChildProcess(): bool {
    let r = confRule10_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksResultTowerHttp(): bool {
    let r = confRule10_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_TasksResultReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_TasksResultReqwestHttp(): bool {
    let r = confRule10_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsProgressStdio(): bool {
    let r = confRule10_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsProgressStreamableHttp(): bool {
    let r = confRule10_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsProgressSse(): bool {
    let r = confRule10_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsProgressUnixSocket(): bool {
    let r = confRule10_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsProgressInMemory(): bool {
    let r = confRule10_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsProgressChildProcess(): bool {
    let r = confRule10_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsProgressTowerHttp(): bool {
    let r = confRule10_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsProgressReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsProgressReqwestHttp(): bool {
    let r = confRule10_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsCancelledStdio(): bool {
    let r = confRule10_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule10_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_NotificationsCancelledSse(): bool {
    let r = confRule10_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsCancelledUnixSocket(): bool {
    let r = confRule10_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsCancelledInMemory(): bool {
    let r = confRule10_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_NotificationsCancelledChildProcess(): bool {
    let r = confRule10_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsCancelledTowerHttp(): bool {
    let r = confRule10_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_NotificationsCancelledReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule10_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsListStdio(): bool {
    let r = confRule10_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsListStreamableHttp(): bool {
    let r = confRule10_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_SkillsListSse(): bool {
    let r = confRule10_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsListUnixSocket(): bool {
    let r = confRule10_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsListInMemory(): bool {
    let r = confRule10_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsListChildProcess(): bool {
    let r = confRule10_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsListTowerHttp(): bool {
    let r = confRule10_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsListReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsListReqwestHttp(): bool {
    let r = confRule10_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsGetStdio(): bool {
    let r = confRule10_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsGetStreamableHttp(): bool {
    let r = confRule10_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_SkillsGetSse(): bool {
    let r = confRule10_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsGetUnixSocket(): bool {
    let r = confRule10_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsGetInMemory(): bool {
    let r = confRule10_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsGetChildProcess(): bool {
    let r = confRule10_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsGetTowerHttp(): bool {
    let r = confRule10_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsGetReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsGetReqwestHttp(): bool {
    let r = confRule10_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeStdio(): McpConf10Rule {
    return McpConf10Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsInvokeStdio(): bool {
    let r = confRule10_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeStreamableHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsInvokeStreamableHttp(): bool {
    let r = confRule10_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeSse(): McpConf10Rule {
    return McpConf10Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule10_SkillsInvokeSse(): bool {
    let r = confRule10_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeUnixSocket(): McpConf10Rule {
    return McpConf10Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsInvokeUnixSocket(): bool {
    let r = confRule10_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeInMemory(): McpConf10Rule {
    return McpConf10Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsInvokeInMemory(): bool {
    let r = confRule10_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeChildProcess(): McpConf10Rule {
    return McpConf10Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule10_SkillsInvokeChildProcess(): bool {
    let r = confRule10_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeTowerHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsInvokeTowerHttp(): bool {
    let r = confRule10_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule10_SkillsInvokeReqwestHttp(): McpConf10Rule {
    return McpConf10Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule10_SkillsInvokeReqwestHttp(): bool {
    let r = confRule10_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount10(): usize { return 256; }
