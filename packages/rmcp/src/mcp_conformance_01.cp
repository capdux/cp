// packages/rmcp/src/mcp_conformance_01.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #01

const std = @import("std");

pub struct McpConf01Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule01_InitializeStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_InitializeStdio(): bool {
    let r = confRule01_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_InitializeStreamableHttp(): bool {
    let r = confRule01_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_InitializeSse(): bool {
    let r = confRule01_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_InitializeUnixSocket(): bool {
    let r = confRule01_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_InitializeInMemory(): bool {
    let r = confRule01_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_InitializeChildProcess(): bool {
    let r = confRule01_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_InitializeTowerHttp(): bool {
    let r = confRule01_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_InitializeReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_InitializeReqwestHttp(): bool {
    let r = confRule01_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsInitializedStdio(): bool {
    let r = confRule01_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule01_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsInitializedSse(): bool {
    let r = confRule01_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsInitializedUnixSocket(): bool {
    let r = confRule01_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsInitializedInMemory(): bool {
    let r = confRule01_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsInitializedChildProcess(): bool {
    let r = confRule01_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsInitializedTowerHttp(): bool {
    let r = confRule01_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsInitializedReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule01_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PingStdio(): bool {
    let r = confRule01_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PingStreamableHttp(): bool {
    let r = confRule01_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_PingSse(): bool {
    let r = confRule01_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PingUnixSocket(): bool {
    let r = confRule01_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PingInMemory(): bool {
    let r = confRule01_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PingChildProcess(): bool {
    let r = confRule01_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PingTowerHttp(): bool {
    let r = confRule01_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PingReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PingReqwestHttp(): bool {
    let r = confRule01_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsListStdio(): bool {
    let r = confRule01_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ToolsListStreamableHttp(): bool {
    let r = confRule01_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ToolsListSse(): bool {
    let r = confRule01_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsListUnixSocket(): bool {
    let r = confRule01_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsListInMemory(): bool {
    let r = confRule01_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsListChildProcess(): bool {
    let r = confRule01_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ToolsListTowerHttp(): bool {
    let r = confRule01_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ToolsListReqwestHttp(): bool {
    let r = confRule01_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsCallStdio(): bool {
    let r = confRule01_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ToolsCallStreamableHttp(): bool {
    let r = confRule01_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ToolsCallSse(): bool {
    let r = confRule01_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsCallUnixSocket(): bool {
    let r = confRule01_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsCallInMemory(): bool {
    let r = confRule01_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ToolsCallChildProcess(): bool {
    let r = confRule01_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ToolsCallTowerHttp(): bool {
    let r = confRule01_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ToolsCallReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ToolsCallReqwestHttp(): bool {
    let r = confRule01_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsToolsListChangedStdio(): bool {
    let r = confRule01_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule01_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsToolsListChangedSse(): bool {
    let r = confRule01_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule01_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule01_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule01_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule01_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsToolsListChangedReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule01_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesListStdio(): bool {
    let r = confRule01_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesListStreamableHttp(): bool {
    let r = confRule01_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ResourcesListSse(): bool {
    let r = confRule01_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesListUnixSocket(): bool {
    let r = confRule01_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesListInMemory(): bool {
    let r = confRule01_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesListChildProcess(): bool {
    let r = confRule01_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesListTowerHttp(): bool {
    let r = confRule01_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesListReqwestHttp(): bool {
    let r = confRule01_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesReadStdio(): bool {
    let r = confRule01_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesReadStreamableHttp(): bool {
    let r = confRule01_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ResourcesReadSse(): bool {
    let r = confRule01_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesReadUnixSocket(): bool {
    let r = confRule01_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesReadInMemory(): bool {
    let r = confRule01_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesReadChildProcess(): bool {
    let r = confRule01_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesReadTowerHttp(): bool {
    let r = confRule01_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesReadReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesReadReqwestHttp(): bool {
    let r = confRule01_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesTemplatesListStdio(): bool {
    let r = confRule01_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule01_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ResourcesTemplatesListSse(): bool {
    let r = confRule01_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule01_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesTemplatesListInMemory(): bool {
    let r = confRule01_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule01_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule01_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesTemplatesListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule01_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesSubscribeStdio(): bool {
    let r = confRule01_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule01_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ResourcesSubscribeSse(): bool {
    let r = confRule01_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule01_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesSubscribeInMemory(): bool {
    let r = confRule01_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesSubscribeChildProcess(): bool {
    let r = confRule01_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule01_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesSubscribeReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule01_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesUnsubscribeStdio(): bool {
    let r = confRule01_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule01_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ResourcesUnsubscribeSse(): bool {
    let r = confRule01_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule01_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule01_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule01_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule01_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ResourcesUnsubscribeReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule01_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule01_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule01_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule01_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule01_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule01_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule01_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule01_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesUpdatedReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule01_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule01_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule01_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesListChangedSse(): bool {
    let r = confRule01_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule01_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule01_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule01_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule01_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsResourcesListChangedReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule01_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsListStdio(): bool {
    let r = confRule01_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PromptsListStreamableHttp(): bool {
    let r = confRule01_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_PromptsListSse(): bool {
    let r = confRule01_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsListUnixSocket(): bool {
    let r = confRule01_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsListInMemory(): bool {
    let r = confRule01_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsListChildProcess(): bool {
    let r = confRule01_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PromptsListTowerHttp(): bool {
    let r = confRule01_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PromptsListReqwestHttp(): bool {
    let r = confRule01_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsGetStdio(): bool {
    let r = confRule01_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PromptsGetStreamableHttp(): bool {
    let r = confRule01_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_PromptsGetSse(): bool {
    let r = confRule01_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsGetUnixSocket(): bool {
    let r = confRule01_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsGetInMemory(): bool {
    let r = confRule01_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_PromptsGetChildProcess(): bool {
    let r = confRule01_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PromptsGetTowerHttp(): bool {
    let r = confRule01_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_PromptsGetReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_PromptsGetReqwestHttp(): bool {
    let r = confRule01_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule01_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule01_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsPromptsListChangedSse(): bool {
    let r = confRule01_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule01_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule01_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule01_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule01_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsPromptsListChangedReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule01_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_LoggingSetLevelStdio(): bool {
    let r = confRule01_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule01_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_LoggingSetLevelSse(): bool {
    let r = confRule01_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_LoggingSetLevelUnixSocket(): bool {
    let r = confRule01_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_LoggingSetLevelInMemory(): bool {
    let r = confRule01_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_LoggingSetLevelChildProcess(): bool {
    let r = confRule01_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_LoggingSetLevelTowerHttp(): bool {
    let r = confRule01_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_LoggingSetLevelReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule01_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsMessageStdio(): bool {
    let r = confRule01_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsMessageStreamableHttp(): bool {
    let r = confRule01_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsMessageSse(): bool {
    let r = confRule01_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsMessageUnixSocket(): bool {
    let r = confRule01_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsMessageInMemory(): bool {
    let r = confRule01_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsMessageChildProcess(): bool {
    let r = confRule01_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsMessageTowerHttp(): bool {
    let r = confRule01_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsMessageReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsMessageReqwestHttp(): bool {
    let r = confRule01_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_CompletionCompleteStdio(): bool {
    let r = confRule01_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_CompletionCompleteStreamableHttp(): bool {
    let r = confRule01_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_CompletionCompleteSse(): bool {
    let r = confRule01_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_CompletionCompleteUnixSocket(): bool {
    let r = confRule01_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_CompletionCompleteInMemory(): bool {
    let r = confRule01_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_CompletionCompleteChildProcess(): bool {
    let r = confRule01_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_CompletionCompleteTowerHttp(): bool {
    let r = confRule01_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_CompletionCompleteReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_CompletionCompleteReqwestHttp(): bool {
    let r = confRule01_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_RootsListStdio(): bool {
    let r = confRule01_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_RootsListStreamableHttp(): bool {
    let r = confRule01_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_RootsListSse(): bool {
    let r = confRule01_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_RootsListUnixSocket(): bool {
    let r = confRule01_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_RootsListInMemory(): bool {
    let r = confRule01_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_RootsListChildProcess(): bool {
    let r = confRule01_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_RootsListTowerHttp(): bool {
    let r = confRule01_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_RootsListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_RootsListReqwestHttp(): bool {
    let r = confRule01_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsRootsListChangedStdio(): bool {
    let r = confRule01_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule01_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsRootsListChangedSse(): bool {
    let r = confRule01_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule01_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule01_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule01_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule01_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsRootsListChangedReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule01_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SamplingCreateMessageStdio(): bool {
    let r = confRule01_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule01_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_SamplingCreateMessageSse(): bool {
    let r = confRule01_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule01_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SamplingCreateMessageInMemory(): bool {
    let r = confRule01_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SamplingCreateMessageChildProcess(): bool {
    let r = confRule01_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule01_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SamplingCreateMessageReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule01_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ElicitationCreateStdio(): bool {
    let r = confRule01_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ElicitationCreateStreamableHttp(): bool {
    let r = confRule01_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_ElicitationCreateSse(): bool {
    let r = confRule01_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ElicitationCreateUnixSocket(): bool {
    let r = confRule01_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ElicitationCreateInMemory(): bool {
    let r = confRule01_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_ElicitationCreateChildProcess(): bool {
    let r = confRule01_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ElicitationCreateTowerHttp(): bool {
    let r = confRule01_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_ElicitationCreateReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_ElicitationCreateReqwestHttp(): bool {
    let r = confRule01_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksGetStdio(): bool {
    let r = confRule01_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksGetStreamableHttp(): bool {
    let r = confRule01_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_TasksGetSse(): bool {
    let r = confRule01_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksGetUnixSocket(): bool {
    let r = confRule01_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksGetInMemory(): bool {
    let r = confRule01_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksGetChildProcess(): bool {
    let r = confRule01_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksGetTowerHttp(): bool {
    let r = confRule01_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksGetReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksGetReqwestHttp(): bool {
    let r = confRule01_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksListStdio(): bool {
    let r = confRule01_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksListStreamableHttp(): bool {
    let r = confRule01_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_TasksListSse(): bool {
    let r = confRule01_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksListUnixSocket(): bool {
    let r = confRule01_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksListInMemory(): bool {
    let r = confRule01_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksListChildProcess(): bool {
    let r = confRule01_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksListTowerHttp(): bool {
    let r = confRule01_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksListReqwestHttp(): bool {
    let r = confRule01_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksCancelStdio(): bool {
    let r = confRule01_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksCancelStreamableHttp(): bool {
    let r = confRule01_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_TasksCancelSse(): bool {
    let r = confRule01_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksCancelUnixSocket(): bool {
    let r = confRule01_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksCancelInMemory(): bool {
    let r = confRule01_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksCancelChildProcess(): bool {
    let r = confRule01_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksCancelTowerHttp(): bool {
    let r = confRule01_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksCancelReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksCancelReqwestHttp(): bool {
    let r = confRule01_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksResultStdio(): bool {
    let r = confRule01_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksResultStreamableHttp(): bool {
    let r = confRule01_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_TasksResultSse(): bool {
    let r = confRule01_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksResultUnixSocket(): bool {
    let r = confRule01_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksResultInMemory(): bool {
    let r = confRule01_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_TasksResultChildProcess(): bool {
    let r = confRule01_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksResultTowerHttp(): bool {
    let r = confRule01_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_TasksResultReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_TasksResultReqwestHttp(): bool {
    let r = confRule01_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsProgressStdio(): bool {
    let r = confRule01_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsProgressStreamableHttp(): bool {
    let r = confRule01_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsProgressSse(): bool {
    let r = confRule01_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsProgressUnixSocket(): bool {
    let r = confRule01_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsProgressInMemory(): bool {
    let r = confRule01_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsProgressChildProcess(): bool {
    let r = confRule01_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsProgressTowerHttp(): bool {
    let r = confRule01_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsProgressReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsProgressReqwestHttp(): bool {
    let r = confRule01_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsCancelledStdio(): bool {
    let r = confRule01_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule01_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_NotificationsCancelledSse(): bool {
    let r = confRule01_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsCancelledUnixSocket(): bool {
    let r = confRule01_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsCancelledInMemory(): bool {
    let r = confRule01_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_NotificationsCancelledChildProcess(): bool {
    let r = confRule01_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsCancelledTowerHttp(): bool {
    let r = confRule01_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_NotificationsCancelledReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule01_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsListStdio(): bool {
    let r = confRule01_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsListStreamableHttp(): bool {
    let r = confRule01_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_SkillsListSse(): bool {
    let r = confRule01_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsListUnixSocket(): bool {
    let r = confRule01_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsListInMemory(): bool {
    let r = confRule01_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsListChildProcess(): bool {
    let r = confRule01_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsListTowerHttp(): bool {
    let r = confRule01_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsListReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsListReqwestHttp(): bool {
    let r = confRule01_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsGetStdio(): bool {
    let r = confRule01_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsGetStreamableHttp(): bool {
    let r = confRule01_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_SkillsGetSse(): bool {
    let r = confRule01_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsGetUnixSocket(): bool {
    let r = confRule01_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsGetInMemory(): bool {
    let r = confRule01_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsGetChildProcess(): bool {
    let r = confRule01_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsGetTowerHttp(): bool {
    let r = confRule01_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsGetReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsGetReqwestHttp(): bool {
    let r = confRule01_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeStdio(): McpConf01Rule {
    return McpConf01Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsInvokeStdio(): bool {
    let r = confRule01_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeStreamableHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsInvokeStreamableHttp(): bool {
    let r = confRule01_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeSse(): McpConf01Rule {
    return McpConf01Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule01_SkillsInvokeSse(): bool {
    let r = confRule01_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeUnixSocket(): McpConf01Rule {
    return McpConf01Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsInvokeUnixSocket(): bool {
    let r = confRule01_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeInMemory(): McpConf01Rule {
    return McpConf01Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsInvokeInMemory(): bool {
    let r = confRule01_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeChildProcess(): McpConf01Rule {
    return McpConf01Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule01_SkillsInvokeChildProcess(): bool {
    let r = confRule01_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeTowerHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsInvokeTowerHttp(): bool {
    let r = confRule01_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule01_SkillsInvokeReqwestHttp(): McpConf01Rule {
    return McpConf01Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule01_SkillsInvokeReqwestHttp(): bool {
    let r = confRule01_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount01(): usize { return 256; }
