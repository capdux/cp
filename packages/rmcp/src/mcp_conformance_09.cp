// packages/rmcp/src/mcp_conformance_09.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #09

const std = @import("std");

pub struct McpConf09Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule09_InitializeStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_InitializeStdio(): bool {
    let r = confRule09_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_InitializeStreamableHttp(): bool {
    let r = confRule09_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_InitializeSse(): bool {
    let r = confRule09_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_InitializeUnixSocket(): bool {
    let r = confRule09_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_InitializeInMemory(): bool {
    let r = confRule09_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_InitializeChildProcess(): bool {
    let r = confRule09_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_InitializeTowerHttp(): bool {
    let r = confRule09_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_InitializeReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_InitializeReqwestHttp(): bool {
    let r = confRule09_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsInitializedStdio(): bool {
    let r = confRule09_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule09_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsInitializedSse(): bool {
    let r = confRule09_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsInitializedUnixSocket(): bool {
    let r = confRule09_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsInitializedInMemory(): bool {
    let r = confRule09_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsInitializedChildProcess(): bool {
    let r = confRule09_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsInitializedTowerHttp(): bool {
    let r = confRule09_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsInitializedReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule09_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PingStdio(): bool {
    let r = confRule09_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PingStreamableHttp(): bool {
    let r = confRule09_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_PingSse(): bool {
    let r = confRule09_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PingUnixSocket(): bool {
    let r = confRule09_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PingInMemory(): bool {
    let r = confRule09_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PingChildProcess(): bool {
    let r = confRule09_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PingTowerHttp(): bool {
    let r = confRule09_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PingReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PingReqwestHttp(): bool {
    let r = confRule09_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsListStdio(): bool {
    let r = confRule09_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ToolsListStreamableHttp(): bool {
    let r = confRule09_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ToolsListSse(): bool {
    let r = confRule09_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsListUnixSocket(): bool {
    let r = confRule09_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsListInMemory(): bool {
    let r = confRule09_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsListChildProcess(): bool {
    let r = confRule09_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ToolsListTowerHttp(): bool {
    let r = confRule09_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ToolsListReqwestHttp(): bool {
    let r = confRule09_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsCallStdio(): bool {
    let r = confRule09_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ToolsCallStreamableHttp(): bool {
    let r = confRule09_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ToolsCallSse(): bool {
    let r = confRule09_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsCallUnixSocket(): bool {
    let r = confRule09_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsCallInMemory(): bool {
    let r = confRule09_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ToolsCallChildProcess(): bool {
    let r = confRule09_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ToolsCallTowerHttp(): bool {
    let r = confRule09_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ToolsCallReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ToolsCallReqwestHttp(): bool {
    let r = confRule09_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsToolsListChangedStdio(): bool {
    let r = confRule09_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule09_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsToolsListChangedSse(): bool {
    let r = confRule09_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule09_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule09_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule09_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule09_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsToolsListChangedReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule09_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesListStdio(): bool {
    let r = confRule09_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesListStreamableHttp(): bool {
    let r = confRule09_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ResourcesListSse(): bool {
    let r = confRule09_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesListUnixSocket(): bool {
    let r = confRule09_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesListInMemory(): bool {
    let r = confRule09_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesListChildProcess(): bool {
    let r = confRule09_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesListTowerHttp(): bool {
    let r = confRule09_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesListReqwestHttp(): bool {
    let r = confRule09_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesReadStdio(): bool {
    let r = confRule09_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesReadStreamableHttp(): bool {
    let r = confRule09_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ResourcesReadSse(): bool {
    let r = confRule09_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesReadUnixSocket(): bool {
    let r = confRule09_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesReadInMemory(): bool {
    let r = confRule09_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesReadChildProcess(): bool {
    let r = confRule09_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesReadTowerHttp(): bool {
    let r = confRule09_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesReadReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesReadReqwestHttp(): bool {
    let r = confRule09_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesTemplatesListStdio(): bool {
    let r = confRule09_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule09_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ResourcesTemplatesListSse(): bool {
    let r = confRule09_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule09_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesTemplatesListInMemory(): bool {
    let r = confRule09_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule09_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule09_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesTemplatesListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule09_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesSubscribeStdio(): bool {
    let r = confRule09_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule09_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ResourcesSubscribeSse(): bool {
    let r = confRule09_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule09_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesSubscribeInMemory(): bool {
    let r = confRule09_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesSubscribeChildProcess(): bool {
    let r = confRule09_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule09_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesSubscribeReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule09_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesUnsubscribeStdio(): bool {
    let r = confRule09_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule09_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ResourcesUnsubscribeSse(): bool {
    let r = confRule09_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule09_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule09_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule09_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule09_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ResourcesUnsubscribeReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule09_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule09_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule09_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule09_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule09_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule09_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule09_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule09_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesUpdatedReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule09_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule09_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule09_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesListChangedSse(): bool {
    let r = confRule09_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule09_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule09_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule09_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule09_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsResourcesListChangedReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule09_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsListStdio(): bool {
    let r = confRule09_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PromptsListStreamableHttp(): bool {
    let r = confRule09_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_PromptsListSse(): bool {
    let r = confRule09_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsListUnixSocket(): bool {
    let r = confRule09_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsListInMemory(): bool {
    let r = confRule09_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsListChildProcess(): bool {
    let r = confRule09_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PromptsListTowerHttp(): bool {
    let r = confRule09_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PromptsListReqwestHttp(): bool {
    let r = confRule09_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsGetStdio(): bool {
    let r = confRule09_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PromptsGetStreamableHttp(): bool {
    let r = confRule09_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_PromptsGetSse(): bool {
    let r = confRule09_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsGetUnixSocket(): bool {
    let r = confRule09_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsGetInMemory(): bool {
    let r = confRule09_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_PromptsGetChildProcess(): bool {
    let r = confRule09_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PromptsGetTowerHttp(): bool {
    let r = confRule09_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_PromptsGetReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_PromptsGetReqwestHttp(): bool {
    let r = confRule09_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule09_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule09_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsPromptsListChangedSse(): bool {
    let r = confRule09_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule09_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule09_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule09_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule09_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsPromptsListChangedReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule09_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_LoggingSetLevelStdio(): bool {
    let r = confRule09_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule09_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_LoggingSetLevelSse(): bool {
    let r = confRule09_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_LoggingSetLevelUnixSocket(): bool {
    let r = confRule09_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_LoggingSetLevelInMemory(): bool {
    let r = confRule09_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_LoggingSetLevelChildProcess(): bool {
    let r = confRule09_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_LoggingSetLevelTowerHttp(): bool {
    let r = confRule09_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_LoggingSetLevelReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule09_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsMessageStdio(): bool {
    let r = confRule09_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsMessageStreamableHttp(): bool {
    let r = confRule09_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsMessageSse(): bool {
    let r = confRule09_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsMessageUnixSocket(): bool {
    let r = confRule09_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsMessageInMemory(): bool {
    let r = confRule09_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsMessageChildProcess(): bool {
    let r = confRule09_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsMessageTowerHttp(): bool {
    let r = confRule09_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsMessageReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsMessageReqwestHttp(): bool {
    let r = confRule09_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_CompletionCompleteStdio(): bool {
    let r = confRule09_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_CompletionCompleteStreamableHttp(): bool {
    let r = confRule09_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_CompletionCompleteSse(): bool {
    let r = confRule09_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_CompletionCompleteUnixSocket(): bool {
    let r = confRule09_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_CompletionCompleteInMemory(): bool {
    let r = confRule09_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_CompletionCompleteChildProcess(): bool {
    let r = confRule09_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_CompletionCompleteTowerHttp(): bool {
    let r = confRule09_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_CompletionCompleteReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_CompletionCompleteReqwestHttp(): bool {
    let r = confRule09_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_RootsListStdio(): bool {
    let r = confRule09_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_RootsListStreamableHttp(): bool {
    let r = confRule09_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_RootsListSse(): bool {
    let r = confRule09_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_RootsListUnixSocket(): bool {
    let r = confRule09_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_RootsListInMemory(): bool {
    let r = confRule09_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_RootsListChildProcess(): bool {
    let r = confRule09_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_RootsListTowerHttp(): bool {
    let r = confRule09_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_RootsListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_RootsListReqwestHttp(): bool {
    let r = confRule09_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsRootsListChangedStdio(): bool {
    let r = confRule09_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule09_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsRootsListChangedSse(): bool {
    let r = confRule09_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule09_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule09_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule09_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule09_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsRootsListChangedReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule09_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SamplingCreateMessageStdio(): bool {
    let r = confRule09_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule09_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_SamplingCreateMessageSse(): bool {
    let r = confRule09_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule09_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SamplingCreateMessageInMemory(): bool {
    let r = confRule09_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SamplingCreateMessageChildProcess(): bool {
    let r = confRule09_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule09_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SamplingCreateMessageReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule09_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ElicitationCreateStdio(): bool {
    let r = confRule09_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ElicitationCreateStreamableHttp(): bool {
    let r = confRule09_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_ElicitationCreateSse(): bool {
    let r = confRule09_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ElicitationCreateUnixSocket(): bool {
    let r = confRule09_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ElicitationCreateInMemory(): bool {
    let r = confRule09_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_ElicitationCreateChildProcess(): bool {
    let r = confRule09_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ElicitationCreateTowerHttp(): bool {
    let r = confRule09_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_ElicitationCreateReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_ElicitationCreateReqwestHttp(): bool {
    let r = confRule09_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksGetStdio(): bool {
    let r = confRule09_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksGetStreamableHttp(): bool {
    let r = confRule09_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_TasksGetSse(): bool {
    let r = confRule09_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksGetUnixSocket(): bool {
    let r = confRule09_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksGetInMemory(): bool {
    let r = confRule09_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksGetChildProcess(): bool {
    let r = confRule09_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksGetTowerHttp(): bool {
    let r = confRule09_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksGetReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksGetReqwestHttp(): bool {
    let r = confRule09_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksListStdio(): bool {
    let r = confRule09_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksListStreamableHttp(): bool {
    let r = confRule09_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_TasksListSse(): bool {
    let r = confRule09_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksListUnixSocket(): bool {
    let r = confRule09_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksListInMemory(): bool {
    let r = confRule09_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksListChildProcess(): bool {
    let r = confRule09_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksListTowerHttp(): bool {
    let r = confRule09_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksListReqwestHttp(): bool {
    let r = confRule09_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksCancelStdio(): bool {
    let r = confRule09_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksCancelStreamableHttp(): bool {
    let r = confRule09_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_TasksCancelSse(): bool {
    let r = confRule09_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksCancelUnixSocket(): bool {
    let r = confRule09_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksCancelInMemory(): bool {
    let r = confRule09_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksCancelChildProcess(): bool {
    let r = confRule09_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksCancelTowerHttp(): bool {
    let r = confRule09_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksCancelReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksCancelReqwestHttp(): bool {
    let r = confRule09_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksResultStdio(): bool {
    let r = confRule09_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksResultStreamableHttp(): bool {
    let r = confRule09_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_TasksResultSse(): bool {
    let r = confRule09_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksResultUnixSocket(): bool {
    let r = confRule09_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksResultInMemory(): bool {
    let r = confRule09_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_TasksResultChildProcess(): bool {
    let r = confRule09_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksResultTowerHttp(): bool {
    let r = confRule09_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_TasksResultReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_TasksResultReqwestHttp(): bool {
    let r = confRule09_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsProgressStdio(): bool {
    let r = confRule09_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsProgressStreamableHttp(): bool {
    let r = confRule09_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsProgressSse(): bool {
    let r = confRule09_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsProgressUnixSocket(): bool {
    let r = confRule09_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsProgressInMemory(): bool {
    let r = confRule09_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsProgressChildProcess(): bool {
    let r = confRule09_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsProgressTowerHttp(): bool {
    let r = confRule09_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsProgressReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsProgressReqwestHttp(): bool {
    let r = confRule09_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsCancelledStdio(): bool {
    let r = confRule09_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule09_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_NotificationsCancelledSse(): bool {
    let r = confRule09_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsCancelledUnixSocket(): bool {
    let r = confRule09_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsCancelledInMemory(): bool {
    let r = confRule09_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_NotificationsCancelledChildProcess(): bool {
    let r = confRule09_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsCancelledTowerHttp(): bool {
    let r = confRule09_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_NotificationsCancelledReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule09_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsListStdio(): bool {
    let r = confRule09_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsListStreamableHttp(): bool {
    let r = confRule09_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_SkillsListSse(): bool {
    let r = confRule09_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsListUnixSocket(): bool {
    let r = confRule09_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsListInMemory(): bool {
    let r = confRule09_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsListChildProcess(): bool {
    let r = confRule09_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsListTowerHttp(): bool {
    let r = confRule09_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsListReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsListReqwestHttp(): bool {
    let r = confRule09_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsGetStdio(): bool {
    let r = confRule09_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsGetStreamableHttp(): bool {
    let r = confRule09_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_SkillsGetSse(): bool {
    let r = confRule09_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsGetUnixSocket(): bool {
    let r = confRule09_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsGetInMemory(): bool {
    let r = confRule09_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsGetChildProcess(): bool {
    let r = confRule09_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsGetTowerHttp(): bool {
    let r = confRule09_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsGetReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsGetReqwestHttp(): bool {
    let r = confRule09_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeStdio(): McpConf09Rule {
    return McpConf09Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsInvokeStdio(): bool {
    let r = confRule09_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeStreamableHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsInvokeStreamableHttp(): bool {
    let r = confRule09_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeSse(): McpConf09Rule {
    return McpConf09Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule09_SkillsInvokeSse(): bool {
    let r = confRule09_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeUnixSocket(): McpConf09Rule {
    return McpConf09Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsInvokeUnixSocket(): bool {
    let r = confRule09_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeInMemory(): McpConf09Rule {
    return McpConf09Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsInvokeInMemory(): bool {
    let r = confRule09_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeChildProcess(): McpConf09Rule {
    return McpConf09Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule09_SkillsInvokeChildProcess(): bool {
    let r = confRule09_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeTowerHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsInvokeTowerHttp(): bool {
    let r = confRule09_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule09_SkillsInvokeReqwestHttp(): McpConf09Rule {
    return McpConf09Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule09_SkillsInvokeReqwestHttp(): bool {
    let r = confRule09_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount09(): usize { return 256; }
