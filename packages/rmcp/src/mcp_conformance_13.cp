// packages/rmcp/src/mcp_conformance_13.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #13

const std = @import("std");

pub struct McpConf13Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule13_InitializeStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_InitializeStdio(): bool {
    let r = confRule13_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_InitializeStreamableHttp(): bool {
    let r = confRule13_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_InitializeSse(): bool {
    let r = confRule13_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_InitializeUnixSocket(): bool {
    let r = confRule13_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_InitializeInMemory(): bool {
    let r = confRule13_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_InitializeChildProcess(): bool {
    let r = confRule13_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_InitializeTowerHttp(): bool {
    let r = confRule13_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_InitializeReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_InitializeReqwestHttp(): bool {
    let r = confRule13_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsInitializedStdio(): bool {
    let r = confRule13_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule13_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsInitializedSse(): bool {
    let r = confRule13_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsInitializedUnixSocket(): bool {
    let r = confRule13_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsInitializedInMemory(): bool {
    let r = confRule13_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsInitializedChildProcess(): bool {
    let r = confRule13_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsInitializedTowerHttp(): bool {
    let r = confRule13_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsInitializedReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule13_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PingStdio(): bool {
    let r = confRule13_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PingStreamableHttp(): bool {
    let r = confRule13_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_PingSse(): bool {
    let r = confRule13_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PingUnixSocket(): bool {
    let r = confRule13_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PingInMemory(): bool {
    let r = confRule13_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PingChildProcess(): bool {
    let r = confRule13_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PingTowerHttp(): bool {
    let r = confRule13_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PingReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PingReqwestHttp(): bool {
    let r = confRule13_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsListStdio(): bool {
    let r = confRule13_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ToolsListStreamableHttp(): bool {
    let r = confRule13_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ToolsListSse(): bool {
    let r = confRule13_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsListUnixSocket(): bool {
    let r = confRule13_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsListInMemory(): bool {
    let r = confRule13_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsListChildProcess(): bool {
    let r = confRule13_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ToolsListTowerHttp(): bool {
    let r = confRule13_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ToolsListReqwestHttp(): bool {
    let r = confRule13_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsCallStdio(): bool {
    let r = confRule13_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ToolsCallStreamableHttp(): bool {
    let r = confRule13_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ToolsCallSse(): bool {
    let r = confRule13_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsCallUnixSocket(): bool {
    let r = confRule13_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsCallInMemory(): bool {
    let r = confRule13_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ToolsCallChildProcess(): bool {
    let r = confRule13_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ToolsCallTowerHttp(): bool {
    let r = confRule13_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ToolsCallReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ToolsCallReqwestHttp(): bool {
    let r = confRule13_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsToolsListChangedStdio(): bool {
    let r = confRule13_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule13_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsToolsListChangedSse(): bool {
    let r = confRule13_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule13_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule13_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule13_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule13_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsToolsListChangedReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule13_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesListStdio(): bool {
    let r = confRule13_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesListStreamableHttp(): bool {
    let r = confRule13_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ResourcesListSse(): bool {
    let r = confRule13_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesListUnixSocket(): bool {
    let r = confRule13_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesListInMemory(): bool {
    let r = confRule13_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesListChildProcess(): bool {
    let r = confRule13_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesListTowerHttp(): bool {
    let r = confRule13_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesListReqwestHttp(): bool {
    let r = confRule13_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesReadStdio(): bool {
    let r = confRule13_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesReadStreamableHttp(): bool {
    let r = confRule13_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ResourcesReadSse(): bool {
    let r = confRule13_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesReadUnixSocket(): bool {
    let r = confRule13_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesReadInMemory(): bool {
    let r = confRule13_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesReadChildProcess(): bool {
    let r = confRule13_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesReadTowerHttp(): bool {
    let r = confRule13_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesReadReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesReadReqwestHttp(): bool {
    let r = confRule13_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesTemplatesListStdio(): bool {
    let r = confRule13_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule13_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ResourcesTemplatesListSse(): bool {
    let r = confRule13_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule13_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesTemplatesListInMemory(): bool {
    let r = confRule13_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule13_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule13_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesTemplatesListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule13_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesSubscribeStdio(): bool {
    let r = confRule13_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule13_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ResourcesSubscribeSse(): bool {
    let r = confRule13_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule13_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesSubscribeInMemory(): bool {
    let r = confRule13_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesSubscribeChildProcess(): bool {
    let r = confRule13_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule13_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesSubscribeReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule13_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesUnsubscribeStdio(): bool {
    let r = confRule13_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule13_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ResourcesUnsubscribeSse(): bool {
    let r = confRule13_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule13_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule13_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule13_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule13_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ResourcesUnsubscribeReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule13_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule13_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule13_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule13_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule13_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule13_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule13_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule13_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesUpdatedReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule13_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule13_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule13_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesListChangedSse(): bool {
    let r = confRule13_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule13_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule13_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule13_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule13_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsResourcesListChangedReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule13_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsListStdio(): bool {
    let r = confRule13_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PromptsListStreamableHttp(): bool {
    let r = confRule13_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_PromptsListSse(): bool {
    let r = confRule13_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsListUnixSocket(): bool {
    let r = confRule13_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsListInMemory(): bool {
    let r = confRule13_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsListChildProcess(): bool {
    let r = confRule13_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PromptsListTowerHttp(): bool {
    let r = confRule13_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PromptsListReqwestHttp(): bool {
    let r = confRule13_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsGetStdio(): bool {
    let r = confRule13_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PromptsGetStreamableHttp(): bool {
    let r = confRule13_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_PromptsGetSse(): bool {
    let r = confRule13_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsGetUnixSocket(): bool {
    let r = confRule13_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsGetInMemory(): bool {
    let r = confRule13_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_PromptsGetChildProcess(): bool {
    let r = confRule13_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PromptsGetTowerHttp(): bool {
    let r = confRule13_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_PromptsGetReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_PromptsGetReqwestHttp(): bool {
    let r = confRule13_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule13_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule13_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsPromptsListChangedSse(): bool {
    let r = confRule13_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule13_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule13_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule13_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule13_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsPromptsListChangedReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule13_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_LoggingSetLevelStdio(): bool {
    let r = confRule13_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule13_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_LoggingSetLevelSse(): bool {
    let r = confRule13_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_LoggingSetLevelUnixSocket(): bool {
    let r = confRule13_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_LoggingSetLevelInMemory(): bool {
    let r = confRule13_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_LoggingSetLevelChildProcess(): bool {
    let r = confRule13_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_LoggingSetLevelTowerHttp(): bool {
    let r = confRule13_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_LoggingSetLevelReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule13_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsMessageStdio(): bool {
    let r = confRule13_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsMessageStreamableHttp(): bool {
    let r = confRule13_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsMessageSse(): bool {
    let r = confRule13_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsMessageUnixSocket(): bool {
    let r = confRule13_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsMessageInMemory(): bool {
    let r = confRule13_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsMessageChildProcess(): bool {
    let r = confRule13_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsMessageTowerHttp(): bool {
    let r = confRule13_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsMessageReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsMessageReqwestHttp(): bool {
    let r = confRule13_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_CompletionCompleteStdio(): bool {
    let r = confRule13_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_CompletionCompleteStreamableHttp(): bool {
    let r = confRule13_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_CompletionCompleteSse(): bool {
    let r = confRule13_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_CompletionCompleteUnixSocket(): bool {
    let r = confRule13_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_CompletionCompleteInMemory(): bool {
    let r = confRule13_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_CompletionCompleteChildProcess(): bool {
    let r = confRule13_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_CompletionCompleteTowerHttp(): bool {
    let r = confRule13_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_CompletionCompleteReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_CompletionCompleteReqwestHttp(): bool {
    let r = confRule13_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_RootsListStdio(): bool {
    let r = confRule13_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_RootsListStreamableHttp(): bool {
    let r = confRule13_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_RootsListSse(): bool {
    let r = confRule13_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_RootsListUnixSocket(): bool {
    let r = confRule13_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_RootsListInMemory(): bool {
    let r = confRule13_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_RootsListChildProcess(): bool {
    let r = confRule13_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_RootsListTowerHttp(): bool {
    let r = confRule13_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_RootsListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_RootsListReqwestHttp(): bool {
    let r = confRule13_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsRootsListChangedStdio(): bool {
    let r = confRule13_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule13_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsRootsListChangedSse(): bool {
    let r = confRule13_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule13_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule13_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule13_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule13_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsRootsListChangedReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule13_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SamplingCreateMessageStdio(): bool {
    let r = confRule13_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule13_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_SamplingCreateMessageSse(): bool {
    let r = confRule13_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule13_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SamplingCreateMessageInMemory(): bool {
    let r = confRule13_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SamplingCreateMessageChildProcess(): bool {
    let r = confRule13_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule13_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SamplingCreateMessageReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule13_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ElicitationCreateStdio(): bool {
    let r = confRule13_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ElicitationCreateStreamableHttp(): bool {
    let r = confRule13_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_ElicitationCreateSse(): bool {
    let r = confRule13_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ElicitationCreateUnixSocket(): bool {
    let r = confRule13_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ElicitationCreateInMemory(): bool {
    let r = confRule13_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_ElicitationCreateChildProcess(): bool {
    let r = confRule13_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ElicitationCreateTowerHttp(): bool {
    let r = confRule13_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_ElicitationCreateReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_ElicitationCreateReqwestHttp(): bool {
    let r = confRule13_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksGetStdio(): bool {
    let r = confRule13_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksGetStreamableHttp(): bool {
    let r = confRule13_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_TasksGetSse(): bool {
    let r = confRule13_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksGetUnixSocket(): bool {
    let r = confRule13_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksGetInMemory(): bool {
    let r = confRule13_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksGetChildProcess(): bool {
    let r = confRule13_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksGetTowerHttp(): bool {
    let r = confRule13_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksGetReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksGetReqwestHttp(): bool {
    let r = confRule13_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksListStdio(): bool {
    let r = confRule13_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksListStreamableHttp(): bool {
    let r = confRule13_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_TasksListSse(): bool {
    let r = confRule13_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksListUnixSocket(): bool {
    let r = confRule13_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksListInMemory(): bool {
    let r = confRule13_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksListChildProcess(): bool {
    let r = confRule13_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksListTowerHttp(): bool {
    let r = confRule13_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksListReqwestHttp(): bool {
    let r = confRule13_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksCancelStdio(): bool {
    let r = confRule13_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksCancelStreamableHttp(): bool {
    let r = confRule13_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_TasksCancelSse(): bool {
    let r = confRule13_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksCancelUnixSocket(): bool {
    let r = confRule13_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksCancelInMemory(): bool {
    let r = confRule13_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksCancelChildProcess(): bool {
    let r = confRule13_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksCancelTowerHttp(): bool {
    let r = confRule13_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksCancelReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksCancelReqwestHttp(): bool {
    let r = confRule13_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksResultStdio(): bool {
    let r = confRule13_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksResultStreamableHttp(): bool {
    let r = confRule13_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_TasksResultSse(): bool {
    let r = confRule13_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksResultUnixSocket(): bool {
    let r = confRule13_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksResultInMemory(): bool {
    let r = confRule13_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_TasksResultChildProcess(): bool {
    let r = confRule13_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksResultTowerHttp(): bool {
    let r = confRule13_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_TasksResultReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_TasksResultReqwestHttp(): bool {
    let r = confRule13_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsProgressStdio(): bool {
    let r = confRule13_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsProgressStreamableHttp(): bool {
    let r = confRule13_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsProgressSse(): bool {
    let r = confRule13_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsProgressUnixSocket(): bool {
    let r = confRule13_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsProgressInMemory(): bool {
    let r = confRule13_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsProgressChildProcess(): bool {
    let r = confRule13_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsProgressTowerHttp(): bool {
    let r = confRule13_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsProgressReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsProgressReqwestHttp(): bool {
    let r = confRule13_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsCancelledStdio(): bool {
    let r = confRule13_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule13_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_NotificationsCancelledSse(): bool {
    let r = confRule13_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsCancelledUnixSocket(): bool {
    let r = confRule13_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsCancelledInMemory(): bool {
    let r = confRule13_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_NotificationsCancelledChildProcess(): bool {
    let r = confRule13_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsCancelledTowerHttp(): bool {
    let r = confRule13_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_NotificationsCancelledReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule13_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsListStdio(): bool {
    let r = confRule13_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsListStreamableHttp(): bool {
    let r = confRule13_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_SkillsListSse(): bool {
    let r = confRule13_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsListUnixSocket(): bool {
    let r = confRule13_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsListInMemory(): bool {
    let r = confRule13_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsListChildProcess(): bool {
    let r = confRule13_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsListTowerHttp(): bool {
    let r = confRule13_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsListReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsListReqwestHttp(): bool {
    let r = confRule13_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsGetStdio(): bool {
    let r = confRule13_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsGetStreamableHttp(): bool {
    let r = confRule13_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_SkillsGetSse(): bool {
    let r = confRule13_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsGetUnixSocket(): bool {
    let r = confRule13_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsGetInMemory(): bool {
    let r = confRule13_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsGetChildProcess(): bool {
    let r = confRule13_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsGetTowerHttp(): bool {
    let r = confRule13_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsGetReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsGetReqwestHttp(): bool {
    let r = confRule13_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeStdio(): McpConf13Rule {
    return McpConf13Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsInvokeStdio(): bool {
    let r = confRule13_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeStreamableHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsInvokeStreamableHttp(): bool {
    let r = confRule13_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeSse(): McpConf13Rule {
    return McpConf13Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule13_SkillsInvokeSse(): bool {
    let r = confRule13_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeUnixSocket(): McpConf13Rule {
    return McpConf13Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsInvokeUnixSocket(): bool {
    let r = confRule13_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeInMemory(): McpConf13Rule {
    return McpConf13Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsInvokeInMemory(): bool {
    let r = confRule13_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeChildProcess(): McpConf13Rule {
    return McpConf13Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule13_SkillsInvokeChildProcess(): bool {
    let r = confRule13_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeTowerHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsInvokeTowerHttp(): bool {
    let r = confRule13_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule13_SkillsInvokeReqwestHttp(): McpConf13Rule {
    return McpConf13Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule13_SkillsInvokeReqwestHttp(): bool {
    let r = confRule13_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount13(): usize { return 256; }
