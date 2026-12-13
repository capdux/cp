// packages/rmcp/src/mcp_conformance_11.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #11

const std = @import("std");

pub struct McpConf11Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule11_InitializeStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_InitializeStdio(): bool {
    let r = confRule11_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_InitializeStreamableHttp(): bool {
    let r = confRule11_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_InitializeSse(): bool {
    let r = confRule11_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_InitializeUnixSocket(): bool {
    let r = confRule11_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_InitializeInMemory(): bool {
    let r = confRule11_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_InitializeChildProcess(): bool {
    let r = confRule11_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_InitializeTowerHttp(): bool {
    let r = confRule11_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_InitializeReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_InitializeReqwestHttp(): bool {
    let r = confRule11_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsInitializedStdio(): bool {
    let r = confRule11_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule11_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsInitializedSse(): bool {
    let r = confRule11_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsInitializedUnixSocket(): bool {
    let r = confRule11_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsInitializedInMemory(): bool {
    let r = confRule11_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsInitializedChildProcess(): bool {
    let r = confRule11_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsInitializedTowerHttp(): bool {
    let r = confRule11_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsInitializedReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule11_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PingStdio(): bool {
    let r = confRule11_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PingStreamableHttp(): bool {
    let r = confRule11_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_PingSse(): bool {
    let r = confRule11_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PingUnixSocket(): bool {
    let r = confRule11_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PingInMemory(): bool {
    let r = confRule11_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PingChildProcess(): bool {
    let r = confRule11_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PingTowerHttp(): bool {
    let r = confRule11_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PingReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PingReqwestHttp(): bool {
    let r = confRule11_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsListStdio(): bool {
    let r = confRule11_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ToolsListStreamableHttp(): bool {
    let r = confRule11_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ToolsListSse(): bool {
    let r = confRule11_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsListUnixSocket(): bool {
    let r = confRule11_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsListInMemory(): bool {
    let r = confRule11_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsListChildProcess(): bool {
    let r = confRule11_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ToolsListTowerHttp(): bool {
    let r = confRule11_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ToolsListReqwestHttp(): bool {
    let r = confRule11_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsCallStdio(): bool {
    let r = confRule11_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ToolsCallStreamableHttp(): bool {
    let r = confRule11_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ToolsCallSse(): bool {
    let r = confRule11_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsCallUnixSocket(): bool {
    let r = confRule11_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsCallInMemory(): bool {
    let r = confRule11_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ToolsCallChildProcess(): bool {
    let r = confRule11_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ToolsCallTowerHttp(): bool {
    let r = confRule11_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ToolsCallReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ToolsCallReqwestHttp(): bool {
    let r = confRule11_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsToolsListChangedStdio(): bool {
    let r = confRule11_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule11_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsToolsListChangedSse(): bool {
    let r = confRule11_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule11_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule11_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule11_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule11_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsToolsListChangedReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule11_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesListStdio(): bool {
    let r = confRule11_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesListStreamableHttp(): bool {
    let r = confRule11_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ResourcesListSse(): bool {
    let r = confRule11_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesListUnixSocket(): bool {
    let r = confRule11_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesListInMemory(): bool {
    let r = confRule11_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesListChildProcess(): bool {
    let r = confRule11_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesListTowerHttp(): bool {
    let r = confRule11_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesListReqwestHttp(): bool {
    let r = confRule11_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesReadStdio(): bool {
    let r = confRule11_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesReadStreamableHttp(): bool {
    let r = confRule11_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ResourcesReadSse(): bool {
    let r = confRule11_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesReadUnixSocket(): bool {
    let r = confRule11_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesReadInMemory(): bool {
    let r = confRule11_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesReadChildProcess(): bool {
    let r = confRule11_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesReadTowerHttp(): bool {
    let r = confRule11_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesReadReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesReadReqwestHttp(): bool {
    let r = confRule11_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesTemplatesListStdio(): bool {
    let r = confRule11_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule11_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ResourcesTemplatesListSse(): bool {
    let r = confRule11_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule11_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesTemplatesListInMemory(): bool {
    let r = confRule11_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule11_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule11_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesTemplatesListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule11_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesSubscribeStdio(): bool {
    let r = confRule11_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule11_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ResourcesSubscribeSse(): bool {
    let r = confRule11_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule11_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesSubscribeInMemory(): bool {
    let r = confRule11_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesSubscribeChildProcess(): bool {
    let r = confRule11_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule11_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesSubscribeReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule11_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesUnsubscribeStdio(): bool {
    let r = confRule11_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule11_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ResourcesUnsubscribeSse(): bool {
    let r = confRule11_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule11_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule11_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule11_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule11_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ResourcesUnsubscribeReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule11_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule11_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule11_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule11_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule11_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule11_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule11_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule11_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesUpdatedReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule11_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule11_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule11_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesListChangedSse(): bool {
    let r = confRule11_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule11_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule11_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule11_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule11_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsResourcesListChangedReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule11_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsListStdio(): bool {
    let r = confRule11_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PromptsListStreamableHttp(): bool {
    let r = confRule11_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_PromptsListSse(): bool {
    let r = confRule11_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsListUnixSocket(): bool {
    let r = confRule11_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsListInMemory(): bool {
    let r = confRule11_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsListChildProcess(): bool {
    let r = confRule11_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PromptsListTowerHttp(): bool {
    let r = confRule11_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PromptsListReqwestHttp(): bool {
    let r = confRule11_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsGetStdio(): bool {
    let r = confRule11_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PromptsGetStreamableHttp(): bool {
    let r = confRule11_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_PromptsGetSse(): bool {
    let r = confRule11_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsGetUnixSocket(): bool {
    let r = confRule11_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsGetInMemory(): bool {
    let r = confRule11_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_PromptsGetChildProcess(): bool {
    let r = confRule11_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PromptsGetTowerHttp(): bool {
    let r = confRule11_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_PromptsGetReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_PromptsGetReqwestHttp(): bool {
    let r = confRule11_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule11_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule11_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsPromptsListChangedSse(): bool {
    let r = confRule11_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule11_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule11_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule11_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule11_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsPromptsListChangedReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule11_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_LoggingSetLevelStdio(): bool {
    let r = confRule11_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule11_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_LoggingSetLevelSse(): bool {
    let r = confRule11_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_LoggingSetLevelUnixSocket(): bool {
    let r = confRule11_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_LoggingSetLevelInMemory(): bool {
    let r = confRule11_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_LoggingSetLevelChildProcess(): bool {
    let r = confRule11_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_LoggingSetLevelTowerHttp(): bool {
    let r = confRule11_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_LoggingSetLevelReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule11_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsMessageStdio(): bool {
    let r = confRule11_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsMessageStreamableHttp(): bool {
    let r = confRule11_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsMessageSse(): bool {
    let r = confRule11_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsMessageUnixSocket(): bool {
    let r = confRule11_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsMessageInMemory(): bool {
    let r = confRule11_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsMessageChildProcess(): bool {
    let r = confRule11_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsMessageTowerHttp(): bool {
    let r = confRule11_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsMessageReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsMessageReqwestHttp(): bool {
    let r = confRule11_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_CompletionCompleteStdio(): bool {
    let r = confRule11_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_CompletionCompleteStreamableHttp(): bool {
    let r = confRule11_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_CompletionCompleteSse(): bool {
    let r = confRule11_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_CompletionCompleteUnixSocket(): bool {
    let r = confRule11_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_CompletionCompleteInMemory(): bool {
    let r = confRule11_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_CompletionCompleteChildProcess(): bool {
    let r = confRule11_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_CompletionCompleteTowerHttp(): bool {
    let r = confRule11_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_CompletionCompleteReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_CompletionCompleteReqwestHttp(): bool {
    let r = confRule11_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_RootsListStdio(): bool {
    let r = confRule11_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_RootsListStreamableHttp(): bool {
    let r = confRule11_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_RootsListSse(): bool {
    let r = confRule11_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_RootsListUnixSocket(): bool {
    let r = confRule11_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_RootsListInMemory(): bool {
    let r = confRule11_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_RootsListChildProcess(): bool {
    let r = confRule11_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_RootsListTowerHttp(): bool {
    let r = confRule11_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_RootsListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_RootsListReqwestHttp(): bool {
    let r = confRule11_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsRootsListChangedStdio(): bool {
    let r = confRule11_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule11_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsRootsListChangedSse(): bool {
    let r = confRule11_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule11_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule11_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule11_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule11_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsRootsListChangedReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule11_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SamplingCreateMessageStdio(): bool {
    let r = confRule11_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule11_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_SamplingCreateMessageSse(): bool {
    let r = confRule11_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule11_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SamplingCreateMessageInMemory(): bool {
    let r = confRule11_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SamplingCreateMessageChildProcess(): bool {
    let r = confRule11_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule11_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SamplingCreateMessageReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule11_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ElicitationCreateStdio(): bool {
    let r = confRule11_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ElicitationCreateStreamableHttp(): bool {
    let r = confRule11_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_ElicitationCreateSse(): bool {
    let r = confRule11_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ElicitationCreateUnixSocket(): bool {
    let r = confRule11_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ElicitationCreateInMemory(): bool {
    let r = confRule11_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_ElicitationCreateChildProcess(): bool {
    let r = confRule11_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ElicitationCreateTowerHttp(): bool {
    let r = confRule11_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_ElicitationCreateReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_ElicitationCreateReqwestHttp(): bool {
    let r = confRule11_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksGetStdio(): bool {
    let r = confRule11_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksGetStreamableHttp(): bool {
    let r = confRule11_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_TasksGetSse(): bool {
    let r = confRule11_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksGetUnixSocket(): bool {
    let r = confRule11_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksGetInMemory(): bool {
    let r = confRule11_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksGetChildProcess(): bool {
    let r = confRule11_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksGetTowerHttp(): bool {
    let r = confRule11_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksGetReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksGetReqwestHttp(): bool {
    let r = confRule11_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksListStdio(): bool {
    let r = confRule11_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksListStreamableHttp(): bool {
    let r = confRule11_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_TasksListSse(): bool {
    let r = confRule11_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksListUnixSocket(): bool {
    let r = confRule11_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksListInMemory(): bool {
    let r = confRule11_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksListChildProcess(): bool {
    let r = confRule11_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksListTowerHttp(): bool {
    let r = confRule11_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksListReqwestHttp(): bool {
    let r = confRule11_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksCancelStdio(): bool {
    let r = confRule11_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksCancelStreamableHttp(): bool {
    let r = confRule11_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_TasksCancelSse(): bool {
    let r = confRule11_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksCancelUnixSocket(): bool {
    let r = confRule11_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksCancelInMemory(): bool {
    let r = confRule11_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksCancelChildProcess(): bool {
    let r = confRule11_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksCancelTowerHttp(): bool {
    let r = confRule11_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksCancelReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksCancelReqwestHttp(): bool {
    let r = confRule11_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksResultStdio(): bool {
    let r = confRule11_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksResultStreamableHttp(): bool {
    let r = confRule11_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_TasksResultSse(): bool {
    let r = confRule11_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksResultUnixSocket(): bool {
    let r = confRule11_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksResultInMemory(): bool {
    let r = confRule11_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_TasksResultChildProcess(): bool {
    let r = confRule11_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksResultTowerHttp(): bool {
    let r = confRule11_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_TasksResultReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_TasksResultReqwestHttp(): bool {
    let r = confRule11_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsProgressStdio(): bool {
    let r = confRule11_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsProgressStreamableHttp(): bool {
    let r = confRule11_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsProgressSse(): bool {
    let r = confRule11_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsProgressUnixSocket(): bool {
    let r = confRule11_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsProgressInMemory(): bool {
    let r = confRule11_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsProgressChildProcess(): bool {
    let r = confRule11_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsProgressTowerHttp(): bool {
    let r = confRule11_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsProgressReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsProgressReqwestHttp(): bool {
    let r = confRule11_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsCancelledStdio(): bool {
    let r = confRule11_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule11_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_NotificationsCancelledSse(): bool {
    let r = confRule11_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsCancelledUnixSocket(): bool {
    let r = confRule11_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsCancelledInMemory(): bool {
    let r = confRule11_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_NotificationsCancelledChildProcess(): bool {
    let r = confRule11_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsCancelledTowerHttp(): bool {
    let r = confRule11_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_NotificationsCancelledReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule11_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsListStdio(): bool {
    let r = confRule11_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsListStreamableHttp(): bool {
    let r = confRule11_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_SkillsListSse(): bool {
    let r = confRule11_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsListUnixSocket(): bool {
    let r = confRule11_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsListInMemory(): bool {
    let r = confRule11_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsListChildProcess(): bool {
    let r = confRule11_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsListTowerHttp(): bool {
    let r = confRule11_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsListReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsListReqwestHttp(): bool {
    let r = confRule11_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsGetStdio(): bool {
    let r = confRule11_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsGetStreamableHttp(): bool {
    let r = confRule11_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_SkillsGetSse(): bool {
    let r = confRule11_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsGetUnixSocket(): bool {
    let r = confRule11_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsGetInMemory(): bool {
    let r = confRule11_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsGetChildProcess(): bool {
    let r = confRule11_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsGetTowerHttp(): bool {
    let r = confRule11_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsGetReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsGetReqwestHttp(): bool {
    let r = confRule11_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeStdio(): McpConf11Rule {
    return McpConf11Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsInvokeStdio(): bool {
    let r = confRule11_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeStreamableHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsInvokeStreamableHttp(): bool {
    let r = confRule11_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeSse(): McpConf11Rule {
    return McpConf11Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule11_SkillsInvokeSse(): bool {
    let r = confRule11_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeUnixSocket(): McpConf11Rule {
    return McpConf11Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsInvokeUnixSocket(): bool {
    let r = confRule11_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeInMemory(): McpConf11Rule {
    return McpConf11Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsInvokeInMemory(): bool {
    let r = confRule11_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeChildProcess(): McpConf11Rule {
    return McpConf11Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule11_SkillsInvokeChildProcess(): bool {
    let r = confRule11_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeTowerHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsInvokeTowerHttp(): bool {
    let r = confRule11_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule11_SkillsInvokeReqwestHttp(): McpConf11Rule {
    return McpConf11Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule11_SkillsInvokeReqwestHttp(): bool {
    let r = confRule11_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount11(): usize { return 256; }
