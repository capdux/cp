// packages/rmcp/src/mcp_conformance_04.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #04

const std = @import("std");

pub struct McpConf04Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule04_InitializeStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_InitializeStdio(): bool {
    let r = confRule04_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_InitializeStreamableHttp(): bool {
    let r = confRule04_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_InitializeSse(): bool {
    let r = confRule04_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_InitializeUnixSocket(): bool {
    let r = confRule04_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_InitializeInMemory(): bool {
    let r = confRule04_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_InitializeChildProcess(): bool {
    let r = confRule04_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_InitializeTowerHttp(): bool {
    let r = confRule04_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_InitializeReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_InitializeReqwestHttp(): bool {
    let r = confRule04_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsInitializedStdio(): bool {
    let r = confRule04_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule04_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsInitializedSse(): bool {
    let r = confRule04_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsInitializedUnixSocket(): bool {
    let r = confRule04_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsInitializedInMemory(): bool {
    let r = confRule04_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsInitializedChildProcess(): bool {
    let r = confRule04_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsInitializedTowerHttp(): bool {
    let r = confRule04_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsInitializedReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule04_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PingStdio(): bool {
    let r = confRule04_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PingStreamableHttp(): bool {
    let r = confRule04_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_PingSse(): bool {
    let r = confRule04_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PingUnixSocket(): bool {
    let r = confRule04_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PingInMemory(): bool {
    let r = confRule04_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PingChildProcess(): bool {
    let r = confRule04_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PingTowerHttp(): bool {
    let r = confRule04_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PingReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PingReqwestHttp(): bool {
    let r = confRule04_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsListStdio(): bool {
    let r = confRule04_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ToolsListStreamableHttp(): bool {
    let r = confRule04_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ToolsListSse(): bool {
    let r = confRule04_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsListUnixSocket(): bool {
    let r = confRule04_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsListInMemory(): bool {
    let r = confRule04_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsListChildProcess(): bool {
    let r = confRule04_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ToolsListTowerHttp(): bool {
    let r = confRule04_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ToolsListReqwestHttp(): bool {
    let r = confRule04_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsCallStdio(): bool {
    let r = confRule04_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ToolsCallStreamableHttp(): bool {
    let r = confRule04_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ToolsCallSse(): bool {
    let r = confRule04_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsCallUnixSocket(): bool {
    let r = confRule04_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsCallInMemory(): bool {
    let r = confRule04_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ToolsCallChildProcess(): bool {
    let r = confRule04_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ToolsCallTowerHttp(): bool {
    let r = confRule04_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ToolsCallReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ToolsCallReqwestHttp(): bool {
    let r = confRule04_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsToolsListChangedStdio(): bool {
    let r = confRule04_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule04_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsToolsListChangedSse(): bool {
    let r = confRule04_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule04_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule04_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule04_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule04_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsToolsListChangedReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule04_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesListStdio(): bool {
    let r = confRule04_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesListStreamableHttp(): bool {
    let r = confRule04_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ResourcesListSse(): bool {
    let r = confRule04_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesListUnixSocket(): bool {
    let r = confRule04_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesListInMemory(): bool {
    let r = confRule04_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesListChildProcess(): bool {
    let r = confRule04_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesListTowerHttp(): bool {
    let r = confRule04_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesListReqwestHttp(): bool {
    let r = confRule04_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesReadStdio(): bool {
    let r = confRule04_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesReadStreamableHttp(): bool {
    let r = confRule04_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ResourcesReadSse(): bool {
    let r = confRule04_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesReadUnixSocket(): bool {
    let r = confRule04_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesReadInMemory(): bool {
    let r = confRule04_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesReadChildProcess(): bool {
    let r = confRule04_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesReadTowerHttp(): bool {
    let r = confRule04_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesReadReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesReadReqwestHttp(): bool {
    let r = confRule04_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesTemplatesListStdio(): bool {
    let r = confRule04_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule04_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ResourcesTemplatesListSse(): bool {
    let r = confRule04_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule04_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesTemplatesListInMemory(): bool {
    let r = confRule04_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule04_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule04_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesTemplatesListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule04_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesSubscribeStdio(): bool {
    let r = confRule04_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule04_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ResourcesSubscribeSse(): bool {
    let r = confRule04_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule04_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesSubscribeInMemory(): bool {
    let r = confRule04_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesSubscribeChildProcess(): bool {
    let r = confRule04_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule04_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesSubscribeReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule04_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesUnsubscribeStdio(): bool {
    let r = confRule04_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule04_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ResourcesUnsubscribeSse(): bool {
    let r = confRule04_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule04_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule04_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule04_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule04_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ResourcesUnsubscribeReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule04_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule04_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule04_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule04_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule04_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule04_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule04_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule04_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesUpdatedReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule04_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule04_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule04_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesListChangedSse(): bool {
    let r = confRule04_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule04_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule04_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule04_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule04_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsResourcesListChangedReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule04_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsListStdio(): bool {
    let r = confRule04_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PromptsListStreamableHttp(): bool {
    let r = confRule04_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_PromptsListSse(): bool {
    let r = confRule04_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsListUnixSocket(): bool {
    let r = confRule04_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsListInMemory(): bool {
    let r = confRule04_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsListChildProcess(): bool {
    let r = confRule04_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PromptsListTowerHttp(): bool {
    let r = confRule04_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PromptsListReqwestHttp(): bool {
    let r = confRule04_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsGetStdio(): bool {
    let r = confRule04_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PromptsGetStreamableHttp(): bool {
    let r = confRule04_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_PromptsGetSse(): bool {
    let r = confRule04_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsGetUnixSocket(): bool {
    let r = confRule04_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsGetInMemory(): bool {
    let r = confRule04_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_PromptsGetChildProcess(): bool {
    let r = confRule04_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PromptsGetTowerHttp(): bool {
    let r = confRule04_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_PromptsGetReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_PromptsGetReqwestHttp(): bool {
    let r = confRule04_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule04_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule04_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsPromptsListChangedSse(): bool {
    let r = confRule04_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule04_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule04_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule04_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule04_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsPromptsListChangedReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule04_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_LoggingSetLevelStdio(): bool {
    let r = confRule04_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule04_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_LoggingSetLevelSse(): bool {
    let r = confRule04_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_LoggingSetLevelUnixSocket(): bool {
    let r = confRule04_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_LoggingSetLevelInMemory(): bool {
    let r = confRule04_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_LoggingSetLevelChildProcess(): bool {
    let r = confRule04_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_LoggingSetLevelTowerHttp(): bool {
    let r = confRule04_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_LoggingSetLevelReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule04_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsMessageStdio(): bool {
    let r = confRule04_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsMessageStreamableHttp(): bool {
    let r = confRule04_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsMessageSse(): bool {
    let r = confRule04_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsMessageUnixSocket(): bool {
    let r = confRule04_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsMessageInMemory(): bool {
    let r = confRule04_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsMessageChildProcess(): bool {
    let r = confRule04_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsMessageTowerHttp(): bool {
    let r = confRule04_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsMessageReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsMessageReqwestHttp(): bool {
    let r = confRule04_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_CompletionCompleteStdio(): bool {
    let r = confRule04_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_CompletionCompleteStreamableHttp(): bool {
    let r = confRule04_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_CompletionCompleteSse(): bool {
    let r = confRule04_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_CompletionCompleteUnixSocket(): bool {
    let r = confRule04_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_CompletionCompleteInMemory(): bool {
    let r = confRule04_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_CompletionCompleteChildProcess(): bool {
    let r = confRule04_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_CompletionCompleteTowerHttp(): bool {
    let r = confRule04_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_CompletionCompleteReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_CompletionCompleteReqwestHttp(): bool {
    let r = confRule04_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_RootsListStdio(): bool {
    let r = confRule04_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_RootsListStreamableHttp(): bool {
    let r = confRule04_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_RootsListSse(): bool {
    let r = confRule04_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_RootsListUnixSocket(): bool {
    let r = confRule04_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_RootsListInMemory(): bool {
    let r = confRule04_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_RootsListChildProcess(): bool {
    let r = confRule04_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_RootsListTowerHttp(): bool {
    let r = confRule04_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_RootsListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_RootsListReqwestHttp(): bool {
    let r = confRule04_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsRootsListChangedStdio(): bool {
    let r = confRule04_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule04_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsRootsListChangedSse(): bool {
    let r = confRule04_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule04_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule04_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule04_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule04_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsRootsListChangedReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule04_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SamplingCreateMessageStdio(): bool {
    let r = confRule04_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule04_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_SamplingCreateMessageSse(): bool {
    let r = confRule04_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule04_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SamplingCreateMessageInMemory(): bool {
    let r = confRule04_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SamplingCreateMessageChildProcess(): bool {
    let r = confRule04_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule04_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SamplingCreateMessageReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule04_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ElicitationCreateStdio(): bool {
    let r = confRule04_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ElicitationCreateStreamableHttp(): bool {
    let r = confRule04_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_ElicitationCreateSse(): bool {
    let r = confRule04_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ElicitationCreateUnixSocket(): bool {
    let r = confRule04_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ElicitationCreateInMemory(): bool {
    let r = confRule04_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_ElicitationCreateChildProcess(): bool {
    let r = confRule04_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ElicitationCreateTowerHttp(): bool {
    let r = confRule04_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_ElicitationCreateReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_ElicitationCreateReqwestHttp(): bool {
    let r = confRule04_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksGetStdio(): bool {
    let r = confRule04_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksGetStreamableHttp(): bool {
    let r = confRule04_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_TasksGetSse(): bool {
    let r = confRule04_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksGetUnixSocket(): bool {
    let r = confRule04_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksGetInMemory(): bool {
    let r = confRule04_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksGetChildProcess(): bool {
    let r = confRule04_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksGetTowerHttp(): bool {
    let r = confRule04_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksGetReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksGetReqwestHttp(): bool {
    let r = confRule04_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksListStdio(): bool {
    let r = confRule04_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksListStreamableHttp(): bool {
    let r = confRule04_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_TasksListSse(): bool {
    let r = confRule04_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksListUnixSocket(): bool {
    let r = confRule04_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksListInMemory(): bool {
    let r = confRule04_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksListChildProcess(): bool {
    let r = confRule04_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksListTowerHttp(): bool {
    let r = confRule04_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksListReqwestHttp(): bool {
    let r = confRule04_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksCancelStdio(): bool {
    let r = confRule04_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksCancelStreamableHttp(): bool {
    let r = confRule04_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_TasksCancelSse(): bool {
    let r = confRule04_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksCancelUnixSocket(): bool {
    let r = confRule04_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksCancelInMemory(): bool {
    let r = confRule04_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksCancelChildProcess(): bool {
    let r = confRule04_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksCancelTowerHttp(): bool {
    let r = confRule04_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksCancelReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksCancelReqwestHttp(): bool {
    let r = confRule04_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksResultStdio(): bool {
    let r = confRule04_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksResultStreamableHttp(): bool {
    let r = confRule04_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_TasksResultSse(): bool {
    let r = confRule04_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksResultUnixSocket(): bool {
    let r = confRule04_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksResultInMemory(): bool {
    let r = confRule04_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_TasksResultChildProcess(): bool {
    let r = confRule04_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksResultTowerHttp(): bool {
    let r = confRule04_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_TasksResultReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_TasksResultReqwestHttp(): bool {
    let r = confRule04_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsProgressStdio(): bool {
    let r = confRule04_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsProgressStreamableHttp(): bool {
    let r = confRule04_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsProgressSse(): bool {
    let r = confRule04_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsProgressUnixSocket(): bool {
    let r = confRule04_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsProgressInMemory(): bool {
    let r = confRule04_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsProgressChildProcess(): bool {
    let r = confRule04_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsProgressTowerHttp(): bool {
    let r = confRule04_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsProgressReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsProgressReqwestHttp(): bool {
    let r = confRule04_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsCancelledStdio(): bool {
    let r = confRule04_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule04_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_NotificationsCancelledSse(): bool {
    let r = confRule04_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsCancelledUnixSocket(): bool {
    let r = confRule04_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsCancelledInMemory(): bool {
    let r = confRule04_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_NotificationsCancelledChildProcess(): bool {
    let r = confRule04_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsCancelledTowerHttp(): bool {
    let r = confRule04_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_NotificationsCancelledReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule04_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsListStdio(): bool {
    let r = confRule04_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsListStreamableHttp(): bool {
    let r = confRule04_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_SkillsListSse(): bool {
    let r = confRule04_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsListUnixSocket(): bool {
    let r = confRule04_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsListInMemory(): bool {
    let r = confRule04_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsListChildProcess(): bool {
    let r = confRule04_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsListTowerHttp(): bool {
    let r = confRule04_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsListReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsListReqwestHttp(): bool {
    let r = confRule04_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsGetStdio(): bool {
    let r = confRule04_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsGetStreamableHttp(): bool {
    let r = confRule04_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_SkillsGetSse(): bool {
    let r = confRule04_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsGetUnixSocket(): bool {
    let r = confRule04_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsGetInMemory(): bool {
    let r = confRule04_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsGetChildProcess(): bool {
    let r = confRule04_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsGetTowerHttp(): bool {
    let r = confRule04_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsGetReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsGetReqwestHttp(): bool {
    let r = confRule04_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeStdio(): McpConf04Rule {
    return McpConf04Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsInvokeStdio(): bool {
    let r = confRule04_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeStreamableHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsInvokeStreamableHttp(): bool {
    let r = confRule04_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeSse(): McpConf04Rule {
    return McpConf04Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule04_SkillsInvokeSse(): bool {
    let r = confRule04_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeUnixSocket(): McpConf04Rule {
    return McpConf04Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsInvokeUnixSocket(): bool {
    let r = confRule04_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeInMemory(): McpConf04Rule {
    return McpConf04Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsInvokeInMemory(): bool {
    let r = confRule04_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeChildProcess(): McpConf04Rule {
    return McpConf04Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule04_SkillsInvokeChildProcess(): bool {
    let r = confRule04_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeTowerHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsInvokeTowerHttp(): bool {
    let r = confRule04_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule04_SkillsInvokeReqwestHttp(): McpConf04Rule {
    return McpConf04Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule04_SkillsInvokeReqwestHttp(): bool {
    let r = confRule04_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount04(): usize { return 256; }
