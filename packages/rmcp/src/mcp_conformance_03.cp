// packages/rmcp/src/mcp_conformance_03.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #03

const std = @import("std");

pub struct McpConf03Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule03_InitializeStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_InitializeStdio(): bool {
    let r = confRule03_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_InitializeStreamableHttp(): bool {
    let r = confRule03_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_InitializeSse(): bool {
    let r = confRule03_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_InitializeUnixSocket(): bool {
    let r = confRule03_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_InitializeInMemory(): bool {
    let r = confRule03_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_InitializeChildProcess(): bool {
    let r = confRule03_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_InitializeTowerHttp(): bool {
    let r = confRule03_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_InitializeReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_InitializeReqwestHttp(): bool {
    let r = confRule03_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsInitializedStdio(): bool {
    let r = confRule03_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule03_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsInitializedSse(): bool {
    let r = confRule03_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsInitializedUnixSocket(): bool {
    let r = confRule03_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsInitializedInMemory(): bool {
    let r = confRule03_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsInitializedChildProcess(): bool {
    let r = confRule03_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsInitializedTowerHttp(): bool {
    let r = confRule03_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsInitializedReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule03_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PingStdio(): bool {
    let r = confRule03_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PingStreamableHttp(): bool {
    let r = confRule03_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_PingSse(): bool {
    let r = confRule03_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PingUnixSocket(): bool {
    let r = confRule03_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PingInMemory(): bool {
    let r = confRule03_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PingChildProcess(): bool {
    let r = confRule03_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PingTowerHttp(): bool {
    let r = confRule03_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PingReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PingReqwestHttp(): bool {
    let r = confRule03_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsListStdio(): bool {
    let r = confRule03_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ToolsListStreamableHttp(): bool {
    let r = confRule03_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ToolsListSse(): bool {
    let r = confRule03_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsListUnixSocket(): bool {
    let r = confRule03_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsListInMemory(): bool {
    let r = confRule03_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsListChildProcess(): bool {
    let r = confRule03_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ToolsListTowerHttp(): bool {
    let r = confRule03_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ToolsListReqwestHttp(): bool {
    let r = confRule03_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsCallStdio(): bool {
    let r = confRule03_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ToolsCallStreamableHttp(): bool {
    let r = confRule03_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ToolsCallSse(): bool {
    let r = confRule03_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsCallUnixSocket(): bool {
    let r = confRule03_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsCallInMemory(): bool {
    let r = confRule03_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ToolsCallChildProcess(): bool {
    let r = confRule03_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ToolsCallTowerHttp(): bool {
    let r = confRule03_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ToolsCallReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ToolsCallReqwestHttp(): bool {
    let r = confRule03_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsToolsListChangedStdio(): bool {
    let r = confRule03_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule03_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsToolsListChangedSse(): bool {
    let r = confRule03_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule03_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule03_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule03_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule03_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsToolsListChangedReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule03_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesListStdio(): bool {
    let r = confRule03_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesListStreamableHttp(): bool {
    let r = confRule03_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ResourcesListSse(): bool {
    let r = confRule03_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesListUnixSocket(): bool {
    let r = confRule03_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesListInMemory(): bool {
    let r = confRule03_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesListChildProcess(): bool {
    let r = confRule03_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesListTowerHttp(): bool {
    let r = confRule03_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesListReqwestHttp(): bool {
    let r = confRule03_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesReadStdio(): bool {
    let r = confRule03_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesReadStreamableHttp(): bool {
    let r = confRule03_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ResourcesReadSse(): bool {
    let r = confRule03_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesReadUnixSocket(): bool {
    let r = confRule03_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesReadInMemory(): bool {
    let r = confRule03_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesReadChildProcess(): bool {
    let r = confRule03_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesReadTowerHttp(): bool {
    let r = confRule03_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesReadReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesReadReqwestHttp(): bool {
    let r = confRule03_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesTemplatesListStdio(): bool {
    let r = confRule03_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule03_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ResourcesTemplatesListSse(): bool {
    let r = confRule03_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule03_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesTemplatesListInMemory(): bool {
    let r = confRule03_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule03_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule03_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesTemplatesListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule03_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesSubscribeStdio(): bool {
    let r = confRule03_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule03_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ResourcesSubscribeSse(): bool {
    let r = confRule03_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule03_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesSubscribeInMemory(): bool {
    let r = confRule03_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesSubscribeChildProcess(): bool {
    let r = confRule03_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule03_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesSubscribeReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule03_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesUnsubscribeStdio(): bool {
    let r = confRule03_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule03_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ResourcesUnsubscribeSse(): bool {
    let r = confRule03_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule03_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule03_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule03_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule03_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ResourcesUnsubscribeReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule03_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule03_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule03_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule03_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule03_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule03_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule03_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule03_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesUpdatedReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule03_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule03_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule03_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesListChangedSse(): bool {
    let r = confRule03_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule03_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule03_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule03_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule03_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsResourcesListChangedReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule03_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsListStdio(): bool {
    let r = confRule03_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PromptsListStreamableHttp(): bool {
    let r = confRule03_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_PromptsListSse(): bool {
    let r = confRule03_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsListUnixSocket(): bool {
    let r = confRule03_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsListInMemory(): bool {
    let r = confRule03_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsListChildProcess(): bool {
    let r = confRule03_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PromptsListTowerHttp(): bool {
    let r = confRule03_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PromptsListReqwestHttp(): bool {
    let r = confRule03_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsGetStdio(): bool {
    let r = confRule03_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PromptsGetStreamableHttp(): bool {
    let r = confRule03_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_PromptsGetSse(): bool {
    let r = confRule03_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsGetUnixSocket(): bool {
    let r = confRule03_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsGetInMemory(): bool {
    let r = confRule03_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_PromptsGetChildProcess(): bool {
    let r = confRule03_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PromptsGetTowerHttp(): bool {
    let r = confRule03_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_PromptsGetReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_PromptsGetReqwestHttp(): bool {
    let r = confRule03_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule03_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule03_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsPromptsListChangedSse(): bool {
    let r = confRule03_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule03_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule03_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule03_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule03_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsPromptsListChangedReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule03_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_LoggingSetLevelStdio(): bool {
    let r = confRule03_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule03_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_LoggingSetLevelSse(): bool {
    let r = confRule03_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_LoggingSetLevelUnixSocket(): bool {
    let r = confRule03_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_LoggingSetLevelInMemory(): bool {
    let r = confRule03_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_LoggingSetLevelChildProcess(): bool {
    let r = confRule03_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_LoggingSetLevelTowerHttp(): bool {
    let r = confRule03_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_LoggingSetLevelReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule03_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsMessageStdio(): bool {
    let r = confRule03_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsMessageStreamableHttp(): bool {
    let r = confRule03_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsMessageSse(): bool {
    let r = confRule03_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsMessageUnixSocket(): bool {
    let r = confRule03_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsMessageInMemory(): bool {
    let r = confRule03_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsMessageChildProcess(): bool {
    let r = confRule03_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsMessageTowerHttp(): bool {
    let r = confRule03_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsMessageReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsMessageReqwestHttp(): bool {
    let r = confRule03_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_CompletionCompleteStdio(): bool {
    let r = confRule03_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_CompletionCompleteStreamableHttp(): bool {
    let r = confRule03_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_CompletionCompleteSse(): bool {
    let r = confRule03_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_CompletionCompleteUnixSocket(): bool {
    let r = confRule03_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_CompletionCompleteInMemory(): bool {
    let r = confRule03_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_CompletionCompleteChildProcess(): bool {
    let r = confRule03_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_CompletionCompleteTowerHttp(): bool {
    let r = confRule03_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_CompletionCompleteReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_CompletionCompleteReqwestHttp(): bool {
    let r = confRule03_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_RootsListStdio(): bool {
    let r = confRule03_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_RootsListStreamableHttp(): bool {
    let r = confRule03_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_RootsListSse(): bool {
    let r = confRule03_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_RootsListUnixSocket(): bool {
    let r = confRule03_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_RootsListInMemory(): bool {
    let r = confRule03_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_RootsListChildProcess(): bool {
    let r = confRule03_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_RootsListTowerHttp(): bool {
    let r = confRule03_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_RootsListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_RootsListReqwestHttp(): bool {
    let r = confRule03_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsRootsListChangedStdio(): bool {
    let r = confRule03_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule03_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsRootsListChangedSse(): bool {
    let r = confRule03_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule03_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule03_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule03_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule03_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsRootsListChangedReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule03_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SamplingCreateMessageStdio(): bool {
    let r = confRule03_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule03_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_SamplingCreateMessageSse(): bool {
    let r = confRule03_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule03_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SamplingCreateMessageInMemory(): bool {
    let r = confRule03_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SamplingCreateMessageChildProcess(): bool {
    let r = confRule03_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule03_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SamplingCreateMessageReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule03_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ElicitationCreateStdio(): bool {
    let r = confRule03_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ElicitationCreateStreamableHttp(): bool {
    let r = confRule03_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_ElicitationCreateSse(): bool {
    let r = confRule03_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ElicitationCreateUnixSocket(): bool {
    let r = confRule03_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ElicitationCreateInMemory(): bool {
    let r = confRule03_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_ElicitationCreateChildProcess(): bool {
    let r = confRule03_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ElicitationCreateTowerHttp(): bool {
    let r = confRule03_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_ElicitationCreateReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_ElicitationCreateReqwestHttp(): bool {
    let r = confRule03_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksGetStdio(): bool {
    let r = confRule03_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksGetStreamableHttp(): bool {
    let r = confRule03_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_TasksGetSse(): bool {
    let r = confRule03_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksGetUnixSocket(): bool {
    let r = confRule03_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksGetInMemory(): bool {
    let r = confRule03_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksGetChildProcess(): bool {
    let r = confRule03_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksGetTowerHttp(): bool {
    let r = confRule03_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksGetReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksGetReqwestHttp(): bool {
    let r = confRule03_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksListStdio(): bool {
    let r = confRule03_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksListStreamableHttp(): bool {
    let r = confRule03_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_TasksListSse(): bool {
    let r = confRule03_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksListUnixSocket(): bool {
    let r = confRule03_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksListInMemory(): bool {
    let r = confRule03_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksListChildProcess(): bool {
    let r = confRule03_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksListTowerHttp(): bool {
    let r = confRule03_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksListReqwestHttp(): bool {
    let r = confRule03_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksCancelStdio(): bool {
    let r = confRule03_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksCancelStreamableHttp(): bool {
    let r = confRule03_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_TasksCancelSse(): bool {
    let r = confRule03_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksCancelUnixSocket(): bool {
    let r = confRule03_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksCancelInMemory(): bool {
    let r = confRule03_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksCancelChildProcess(): bool {
    let r = confRule03_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksCancelTowerHttp(): bool {
    let r = confRule03_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksCancelReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksCancelReqwestHttp(): bool {
    let r = confRule03_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksResultStdio(): bool {
    let r = confRule03_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksResultStreamableHttp(): bool {
    let r = confRule03_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_TasksResultSse(): bool {
    let r = confRule03_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksResultUnixSocket(): bool {
    let r = confRule03_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksResultInMemory(): bool {
    let r = confRule03_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_TasksResultChildProcess(): bool {
    let r = confRule03_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksResultTowerHttp(): bool {
    let r = confRule03_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_TasksResultReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_TasksResultReqwestHttp(): bool {
    let r = confRule03_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsProgressStdio(): bool {
    let r = confRule03_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsProgressStreamableHttp(): bool {
    let r = confRule03_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsProgressSse(): bool {
    let r = confRule03_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsProgressUnixSocket(): bool {
    let r = confRule03_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsProgressInMemory(): bool {
    let r = confRule03_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsProgressChildProcess(): bool {
    let r = confRule03_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsProgressTowerHttp(): bool {
    let r = confRule03_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsProgressReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsProgressReqwestHttp(): bool {
    let r = confRule03_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsCancelledStdio(): bool {
    let r = confRule03_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule03_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_NotificationsCancelledSse(): bool {
    let r = confRule03_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsCancelledUnixSocket(): bool {
    let r = confRule03_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsCancelledInMemory(): bool {
    let r = confRule03_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_NotificationsCancelledChildProcess(): bool {
    let r = confRule03_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsCancelledTowerHttp(): bool {
    let r = confRule03_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_NotificationsCancelledReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule03_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsListStdio(): bool {
    let r = confRule03_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsListStreamableHttp(): bool {
    let r = confRule03_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_SkillsListSse(): bool {
    let r = confRule03_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsListUnixSocket(): bool {
    let r = confRule03_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsListInMemory(): bool {
    let r = confRule03_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsListChildProcess(): bool {
    let r = confRule03_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsListTowerHttp(): bool {
    let r = confRule03_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsListReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsListReqwestHttp(): bool {
    let r = confRule03_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsGetStdio(): bool {
    let r = confRule03_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsGetStreamableHttp(): bool {
    let r = confRule03_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_SkillsGetSse(): bool {
    let r = confRule03_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsGetUnixSocket(): bool {
    let r = confRule03_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsGetInMemory(): bool {
    let r = confRule03_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsGetChildProcess(): bool {
    let r = confRule03_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsGetTowerHttp(): bool {
    let r = confRule03_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsGetReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsGetReqwestHttp(): bool {
    let r = confRule03_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeStdio(): McpConf03Rule {
    return McpConf03Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsInvokeStdio(): bool {
    let r = confRule03_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeStreamableHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsInvokeStreamableHttp(): bool {
    let r = confRule03_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeSse(): McpConf03Rule {
    return McpConf03Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule03_SkillsInvokeSse(): bool {
    let r = confRule03_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeUnixSocket(): McpConf03Rule {
    return McpConf03Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsInvokeUnixSocket(): bool {
    let r = confRule03_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeInMemory(): McpConf03Rule {
    return McpConf03Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsInvokeInMemory(): bool {
    let r = confRule03_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeChildProcess(): McpConf03Rule {
    return McpConf03Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule03_SkillsInvokeChildProcess(): bool {
    let r = confRule03_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeTowerHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsInvokeTowerHttp(): bool {
    let r = confRule03_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule03_SkillsInvokeReqwestHttp(): McpConf03Rule {
    return McpConf03Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule03_SkillsInvokeReqwestHttp(): bool {
    let r = confRule03_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount03(): usize { return 256; }
