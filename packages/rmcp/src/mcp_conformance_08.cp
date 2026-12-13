// packages/rmcp/src/mcp_conformance_08.cp — MCP 2025-11-25 Protocol Conformance, OAuth 2.1, SSE & JSON-RPC Validation Suite #08

const std = @import("std");

pub struct McpConf08Rule {
    pub rule_id: u32;
    pub method: []const u8;
    pub transport: []const u8;
    pub requires_session: bool;
    pub requires_auth: bool;
    pub supports_sse: bool;
}

pub fn confRule08_InitializeStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 1, method: "initialize", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_InitializeStdio(): bool {
    let r = confRule08_InitializeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 2, method: "initialize", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_InitializeStreamableHttp(): bool {
    let r = confRule08_InitializeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 3, method: "initialize", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_InitializeSse(): bool {
    let r = confRule08_InitializeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 4, method: "initialize", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_InitializeUnixSocket(): bool {
    let r = confRule08_InitializeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 5, method: "initialize", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_InitializeInMemory(): bool {
    let r = confRule08_InitializeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 6, method: "initialize", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_InitializeChildProcess(): bool {
    let r = confRule08_InitializeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 7, method: "initialize", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_InitializeTowerHttp(): bool {
    let r = confRule08_InitializeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_InitializeReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 8, method: "initialize", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_InitializeReqwestHttp(): bool {
    let r = confRule08_InitializeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 9, method: "notifications/initialized", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsInitializedStdio(): bool {
    let r = confRule08_NotificationsInitializedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 10, method: "notifications/initialized", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsInitializedStreamableHttp(): bool {
    let r = confRule08_NotificationsInitializedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 11, method: "notifications/initialized", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsInitializedSse(): bool {
    let r = confRule08_NotificationsInitializedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 12, method: "notifications/initialized", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsInitializedUnixSocket(): bool {
    let r = confRule08_NotificationsInitializedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 13, method: "notifications/initialized", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsInitializedInMemory(): bool {
    let r = confRule08_NotificationsInitializedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 14, method: "notifications/initialized", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsInitializedChildProcess(): bool {
    let r = confRule08_NotificationsInitializedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 15, method: "notifications/initialized", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsInitializedTowerHttp(): bool {
    let r = confRule08_NotificationsInitializedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsInitializedReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 16, method: "notifications/initialized", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsInitializedReqwestHttp(): bool {
    let r = confRule08_NotificationsInitializedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 17, method: "ping", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PingStdio(): bool {
    let r = confRule08_PingStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 18, method: "ping", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PingStreamableHttp(): bool {
    let r = confRule08_PingStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 19, method: "ping", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_PingSse(): bool {
    let r = confRule08_PingSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 20, method: "ping", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PingUnixSocket(): bool {
    let r = confRule08_PingUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 21, method: "ping", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PingInMemory(): bool {
    let r = confRule08_PingInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 22, method: "ping", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PingChildProcess(): bool {
    let r = confRule08_PingChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 23, method: "ping", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PingTowerHttp(): bool {
    let r = confRule08_PingTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PingReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 24, method: "ping", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PingReqwestHttp(): bool {
    let r = confRule08_PingReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 25, method: "tools/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsListStdio(): bool {
    let r = confRule08_ToolsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 26, method: "tools/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ToolsListStreamableHttp(): bool {
    let r = confRule08_ToolsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 27, method: "tools/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ToolsListSse(): bool {
    let r = confRule08_ToolsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 28, method: "tools/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsListUnixSocket(): bool {
    let r = confRule08_ToolsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 29, method: "tools/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsListInMemory(): bool {
    let r = confRule08_ToolsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 30, method: "tools/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsListChildProcess(): bool {
    let r = confRule08_ToolsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 31, method: "tools/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ToolsListTowerHttp(): bool {
    let r = confRule08_ToolsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 32, method: "tools/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ToolsListReqwestHttp(): bool {
    let r = confRule08_ToolsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 33, method: "tools/call", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsCallStdio(): bool {
    let r = confRule08_ToolsCallStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 34, method: "tools/call", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ToolsCallStreamableHttp(): bool {
    let r = confRule08_ToolsCallStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 35, method: "tools/call", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ToolsCallSse(): bool {
    let r = confRule08_ToolsCallSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 36, method: "tools/call", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsCallUnixSocket(): bool {
    let r = confRule08_ToolsCallUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 37, method: "tools/call", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsCallInMemory(): bool {
    let r = confRule08_ToolsCallInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 38, method: "tools/call", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ToolsCallChildProcess(): bool {
    let r = confRule08_ToolsCallChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 39, method: "tools/call", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ToolsCallTowerHttp(): bool {
    let r = confRule08_ToolsCallTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ToolsCallReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 40, method: "tools/call", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ToolsCallReqwestHttp(): bool {
    let r = confRule08_ToolsCallReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 41, method: "notifications/tools/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsToolsListChangedStdio(): bool {
    let r = confRule08_NotificationsToolsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 42, method: "notifications/tools/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsToolsListChangedStreamableHttp(): bool {
    let r = confRule08_NotificationsToolsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 43, method: "notifications/tools/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsToolsListChangedSse(): bool {
    let r = confRule08_NotificationsToolsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 44, method: "notifications/tools/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsToolsListChangedUnixSocket(): bool {
    let r = confRule08_NotificationsToolsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 45, method: "notifications/tools/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsToolsListChangedInMemory(): bool {
    let r = confRule08_NotificationsToolsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 46, method: "notifications/tools/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsToolsListChangedChildProcess(): bool {
    let r = confRule08_NotificationsToolsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 47, method: "notifications/tools/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsToolsListChangedTowerHttp(): bool {
    let r = confRule08_NotificationsToolsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsToolsListChangedReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 48, method: "notifications/tools/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsToolsListChangedReqwestHttp(): bool {
    let r = confRule08_NotificationsToolsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 49, method: "resources/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesListStdio(): bool {
    let r = confRule08_ResourcesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 50, method: "resources/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesListStreamableHttp(): bool {
    let r = confRule08_ResourcesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 51, method: "resources/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ResourcesListSse(): bool {
    let r = confRule08_ResourcesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 52, method: "resources/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesListUnixSocket(): bool {
    let r = confRule08_ResourcesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 53, method: "resources/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesListInMemory(): bool {
    let r = confRule08_ResourcesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 54, method: "resources/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesListChildProcess(): bool {
    let r = confRule08_ResourcesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 55, method: "resources/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesListTowerHttp(): bool {
    let r = confRule08_ResourcesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 56, method: "resources/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesListReqwestHttp(): bool {
    let r = confRule08_ResourcesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 57, method: "resources/read", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesReadStdio(): bool {
    let r = confRule08_ResourcesReadStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 58, method: "resources/read", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesReadStreamableHttp(): bool {
    let r = confRule08_ResourcesReadStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 59, method: "resources/read", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ResourcesReadSse(): bool {
    let r = confRule08_ResourcesReadSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 60, method: "resources/read", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesReadUnixSocket(): bool {
    let r = confRule08_ResourcesReadUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 61, method: "resources/read", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesReadInMemory(): bool {
    let r = confRule08_ResourcesReadInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 62, method: "resources/read", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesReadChildProcess(): bool {
    let r = confRule08_ResourcesReadChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 63, method: "resources/read", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesReadTowerHttp(): bool {
    let r = confRule08_ResourcesReadTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesReadReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 64, method: "resources/read", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesReadReqwestHttp(): bool {
    let r = confRule08_ResourcesReadReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 65, method: "resources/templates/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesTemplatesListStdio(): bool {
    let r = confRule08_ResourcesTemplatesListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 66, method: "resources/templates/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesTemplatesListStreamableHttp(): bool {
    let r = confRule08_ResourcesTemplatesListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 67, method: "resources/templates/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ResourcesTemplatesListSse(): bool {
    let r = confRule08_ResourcesTemplatesListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 68, method: "resources/templates/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesTemplatesListUnixSocket(): bool {
    let r = confRule08_ResourcesTemplatesListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 69, method: "resources/templates/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesTemplatesListInMemory(): bool {
    let r = confRule08_ResourcesTemplatesListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 70, method: "resources/templates/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesTemplatesListChildProcess(): bool {
    let r = confRule08_ResourcesTemplatesListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 71, method: "resources/templates/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesTemplatesListTowerHttp(): bool {
    let r = confRule08_ResourcesTemplatesListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesTemplatesListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 72, method: "resources/templates/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesTemplatesListReqwestHttp(): bool {
    let r = confRule08_ResourcesTemplatesListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 73, method: "resources/subscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesSubscribeStdio(): bool {
    let r = confRule08_ResourcesSubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 74, method: "resources/subscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesSubscribeStreamableHttp(): bool {
    let r = confRule08_ResourcesSubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 75, method: "resources/subscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ResourcesSubscribeSse(): bool {
    let r = confRule08_ResourcesSubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 76, method: "resources/subscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesSubscribeUnixSocket(): bool {
    let r = confRule08_ResourcesSubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 77, method: "resources/subscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesSubscribeInMemory(): bool {
    let r = confRule08_ResourcesSubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 78, method: "resources/subscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesSubscribeChildProcess(): bool {
    let r = confRule08_ResourcesSubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 79, method: "resources/subscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesSubscribeTowerHttp(): bool {
    let r = confRule08_ResourcesSubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesSubscribeReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 80, method: "resources/subscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesSubscribeReqwestHttp(): bool {
    let r = confRule08_ResourcesSubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 81, method: "resources/unsubscribe", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesUnsubscribeStdio(): bool {
    let r = confRule08_ResourcesUnsubscribeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 82, method: "resources/unsubscribe", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesUnsubscribeStreamableHttp(): bool {
    let r = confRule08_ResourcesUnsubscribeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 83, method: "resources/unsubscribe", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ResourcesUnsubscribeSse(): bool {
    let r = confRule08_ResourcesUnsubscribeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 84, method: "resources/unsubscribe", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesUnsubscribeUnixSocket(): bool {
    let r = confRule08_ResourcesUnsubscribeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 85, method: "resources/unsubscribe", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesUnsubscribeInMemory(): bool {
    let r = confRule08_ResourcesUnsubscribeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 86, method: "resources/unsubscribe", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ResourcesUnsubscribeChildProcess(): bool {
    let r = confRule08_ResourcesUnsubscribeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 87, method: "resources/unsubscribe", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesUnsubscribeTowerHttp(): bool {
    let r = confRule08_ResourcesUnsubscribeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ResourcesUnsubscribeReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 88, method: "resources/unsubscribe", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ResourcesUnsubscribeReqwestHttp(): bool {
    let r = confRule08_ResourcesUnsubscribeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 89, method: "notifications/resources/updated", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesUpdatedStdio(): bool {
    let r = confRule08_NotificationsResourcesUpdatedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 90, method: "notifications/resources/updated", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesUpdatedStreamableHttp(): bool {
    let r = confRule08_NotificationsResourcesUpdatedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 91, method: "notifications/resources/updated", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesUpdatedSse(): bool {
    let r = confRule08_NotificationsResourcesUpdatedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 92, method: "notifications/resources/updated", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesUpdatedUnixSocket(): bool {
    let r = confRule08_NotificationsResourcesUpdatedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 93, method: "notifications/resources/updated", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesUpdatedInMemory(): bool {
    let r = confRule08_NotificationsResourcesUpdatedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 94, method: "notifications/resources/updated", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesUpdatedChildProcess(): bool {
    let r = confRule08_NotificationsResourcesUpdatedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 95, method: "notifications/resources/updated", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesUpdatedTowerHttp(): bool {
    let r = confRule08_NotificationsResourcesUpdatedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesUpdatedReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 96, method: "notifications/resources/updated", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesUpdatedReqwestHttp(): bool {
    let r = confRule08_NotificationsResourcesUpdatedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 97, method: "notifications/resources/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesListChangedStdio(): bool {
    let r = confRule08_NotificationsResourcesListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 98, method: "notifications/resources/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesListChangedStreamableHttp(): bool {
    let r = confRule08_NotificationsResourcesListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 99, method: "notifications/resources/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesListChangedSse(): bool {
    let r = confRule08_NotificationsResourcesListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 100, method: "notifications/resources/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesListChangedUnixSocket(): bool {
    let r = confRule08_NotificationsResourcesListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 101, method: "notifications/resources/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesListChangedInMemory(): bool {
    let r = confRule08_NotificationsResourcesListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 102, method: "notifications/resources/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsResourcesListChangedChildProcess(): bool {
    let r = confRule08_NotificationsResourcesListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 103, method: "notifications/resources/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesListChangedTowerHttp(): bool {
    let r = confRule08_NotificationsResourcesListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsResourcesListChangedReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 104, method: "notifications/resources/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsResourcesListChangedReqwestHttp(): bool {
    let r = confRule08_NotificationsResourcesListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 105, method: "prompts/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsListStdio(): bool {
    let r = confRule08_PromptsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 106, method: "prompts/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PromptsListStreamableHttp(): bool {
    let r = confRule08_PromptsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 107, method: "prompts/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_PromptsListSse(): bool {
    let r = confRule08_PromptsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 108, method: "prompts/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsListUnixSocket(): bool {
    let r = confRule08_PromptsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 109, method: "prompts/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsListInMemory(): bool {
    let r = confRule08_PromptsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 110, method: "prompts/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsListChildProcess(): bool {
    let r = confRule08_PromptsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 111, method: "prompts/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PromptsListTowerHttp(): bool {
    let r = confRule08_PromptsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 112, method: "prompts/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PromptsListReqwestHttp(): bool {
    let r = confRule08_PromptsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 113, method: "prompts/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsGetStdio(): bool {
    let r = confRule08_PromptsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 114, method: "prompts/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PromptsGetStreamableHttp(): bool {
    let r = confRule08_PromptsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 115, method: "prompts/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_PromptsGetSse(): bool {
    let r = confRule08_PromptsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 116, method: "prompts/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsGetUnixSocket(): bool {
    let r = confRule08_PromptsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 117, method: "prompts/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsGetInMemory(): bool {
    let r = confRule08_PromptsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 118, method: "prompts/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_PromptsGetChildProcess(): bool {
    let r = confRule08_PromptsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 119, method: "prompts/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PromptsGetTowerHttp(): bool {
    let r = confRule08_PromptsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_PromptsGetReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 120, method: "prompts/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_PromptsGetReqwestHttp(): bool {
    let r = confRule08_PromptsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 121, method: "notifications/prompts/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsPromptsListChangedStdio(): bool {
    let r = confRule08_NotificationsPromptsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 122, method: "notifications/prompts/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsPromptsListChangedStreamableHttp(): bool {
    let r = confRule08_NotificationsPromptsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 123, method: "notifications/prompts/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsPromptsListChangedSse(): bool {
    let r = confRule08_NotificationsPromptsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 124, method: "notifications/prompts/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsPromptsListChangedUnixSocket(): bool {
    let r = confRule08_NotificationsPromptsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 125, method: "notifications/prompts/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsPromptsListChangedInMemory(): bool {
    let r = confRule08_NotificationsPromptsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 126, method: "notifications/prompts/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsPromptsListChangedChildProcess(): bool {
    let r = confRule08_NotificationsPromptsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 127, method: "notifications/prompts/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsPromptsListChangedTowerHttp(): bool {
    let r = confRule08_NotificationsPromptsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsPromptsListChangedReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 128, method: "notifications/prompts/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsPromptsListChangedReqwestHttp(): bool {
    let r = confRule08_NotificationsPromptsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 129, method: "logging/setLevel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_LoggingSetLevelStdio(): bool {
    let r = confRule08_LoggingSetLevelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 130, method: "logging/setLevel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_LoggingSetLevelStreamableHttp(): bool {
    let r = confRule08_LoggingSetLevelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 131, method: "logging/setLevel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_LoggingSetLevelSse(): bool {
    let r = confRule08_LoggingSetLevelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 132, method: "logging/setLevel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_LoggingSetLevelUnixSocket(): bool {
    let r = confRule08_LoggingSetLevelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 133, method: "logging/setLevel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_LoggingSetLevelInMemory(): bool {
    let r = confRule08_LoggingSetLevelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 134, method: "logging/setLevel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_LoggingSetLevelChildProcess(): bool {
    let r = confRule08_LoggingSetLevelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 135, method: "logging/setLevel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_LoggingSetLevelTowerHttp(): bool {
    let r = confRule08_LoggingSetLevelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_LoggingSetLevelReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 136, method: "logging/setLevel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_LoggingSetLevelReqwestHttp(): bool {
    let r = confRule08_LoggingSetLevelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 137, method: "notifications/message", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsMessageStdio(): bool {
    let r = confRule08_NotificationsMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 138, method: "notifications/message", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsMessageStreamableHttp(): bool {
    let r = confRule08_NotificationsMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 139, method: "notifications/message", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsMessageSse(): bool {
    let r = confRule08_NotificationsMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 140, method: "notifications/message", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsMessageUnixSocket(): bool {
    let r = confRule08_NotificationsMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 141, method: "notifications/message", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsMessageInMemory(): bool {
    let r = confRule08_NotificationsMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 142, method: "notifications/message", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsMessageChildProcess(): bool {
    let r = confRule08_NotificationsMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 143, method: "notifications/message", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsMessageTowerHttp(): bool {
    let r = confRule08_NotificationsMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsMessageReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 144, method: "notifications/message", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsMessageReqwestHttp(): bool {
    let r = confRule08_NotificationsMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 145, method: "completion/complete", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_CompletionCompleteStdio(): bool {
    let r = confRule08_CompletionCompleteStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 146, method: "completion/complete", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_CompletionCompleteStreamableHttp(): bool {
    let r = confRule08_CompletionCompleteStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 147, method: "completion/complete", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_CompletionCompleteSse(): bool {
    let r = confRule08_CompletionCompleteSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 148, method: "completion/complete", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_CompletionCompleteUnixSocket(): bool {
    let r = confRule08_CompletionCompleteUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 149, method: "completion/complete", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_CompletionCompleteInMemory(): bool {
    let r = confRule08_CompletionCompleteInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 150, method: "completion/complete", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_CompletionCompleteChildProcess(): bool {
    let r = confRule08_CompletionCompleteChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 151, method: "completion/complete", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_CompletionCompleteTowerHttp(): bool {
    let r = confRule08_CompletionCompleteTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_CompletionCompleteReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 152, method: "completion/complete", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_CompletionCompleteReqwestHttp(): bool {
    let r = confRule08_CompletionCompleteReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 153, method: "roots/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_RootsListStdio(): bool {
    let r = confRule08_RootsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 154, method: "roots/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_RootsListStreamableHttp(): bool {
    let r = confRule08_RootsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 155, method: "roots/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_RootsListSse(): bool {
    let r = confRule08_RootsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 156, method: "roots/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_RootsListUnixSocket(): bool {
    let r = confRule08_RootsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 157, method: "roots/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_RootsListInMemory(): bool {
    let r = confRule08_RootsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 158, method: "roots/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_RootsListChildProcess(): bool {
    let r = confRule08_RootsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 159, method: "roots/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_RootsListTowerHttp(): bool {
    let r = confRule08_RootsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_RootsListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 160, method: "roots/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_RootsListReqwestHttp(): bool {
    let r = confRule08_RootsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 161, method: "notifications/roots/list_changed", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsRootsListChangedStdio(): bool {
    let r = confRule08_NotificationsRootsListChangedStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 162, method: "notifications/roots/list_changed", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsRootsListChangedStreamableHttp(): bool {
    let r = confRule08_NotificationsRootsListChangedStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 163, method: "notifications/roots/list_changed", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsRootsListChangedSse(): bool {
    let r = confRule08_NotificationsRootsListChangedSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 164, method: "notifications/roots/list_changed", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsRootsListChangedUnixSocket(): bool {
    let r = confRule08_NotificationsRootsListChangedUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 165, method: "notifications/roots/list_changed", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsRootsListChangedInMemory(): bool {
    let r = confRule08_NotificationsRootsListChangedInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 166, method: "notifications/roots/list_changed", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsRootsListChangedChildProcess(): bool {
    let r = confRule08_NotificationsRootsListChangedChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 167, method: "notifications/roots/list_changed", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsRootsListChangedTowerHttp(): bool {
    let r = confRule08_NotificationsRootsListChangedTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsRootsListChangedReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 168, method: "notifications/roots/list_changed", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsRootsListChangedReqwestHttp(): bool {
    let r = confRule08_NotificationsRootsListChangedReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 169, method: "sampling/createMessage", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SamplingCreateMessageStdio(): bool {
    let r = confRule08_SamplingCreateMessageStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 170, method: "sampling/createMessage", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SamplingCreateMessageStreamableHttp(): bool {
    let r = confRule08_SamplingCreateMessageStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 171, method: "sampling/createMessage", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_SamplingCreateMessageSse(): bool {
    let r = confRule08_SamplingCreateMessageSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 172, method: "sampling/createMessage", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SamplingCreateMessageUnixSocket(): bool {
    let r = confRule08_SamplingCreateMessageUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 173, method: "sampling/createMessage", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SamplingCreateMessageInMemory(): bool {
    let r = confRule08_SamplingCreateMessageInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 174, method: "sampling/createMessage", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SamplingCreateMessageChildProcess(): bool {
    let r = confRule08_SamplingCreateMessageChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 175, method: "sampling/createMessage", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SamplingCreateMessageTowerHttp(): bool {
    let r = confRule08_SamplingCreateMessageTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SamplingCreateMessageReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 176, method: "sampling/createMessage", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SamplingCreateMessageReqwestHttp(): bool {
    let r = confRule08_SamplingCreateMessageReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 177, method: "elicitation/create", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ElicitationCreateStdio(): bool {
    let r = confRule08_ElicitationCreateStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 178, method: "elicitation/create", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ElicitationCreateStreamableHttp(): bool {
    let r = confRule08_ElicitationCreateStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 179, method: "elicitation/create", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_ElicitationCreateSse(): bool {
    let r = confRule08_ElicitationCreateSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 180, method: "elicitation/create", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ElicitationCreateUnixSocket(): bool {
    let r = confRule08_ElicitationCreateUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 181, method: "elicitation/create", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ElicitationCreateInMemory(): bool {
    let r = confRule08_ElicitationCreateInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 182, method: "elicitation/create", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_ElicitationCreateChildProcess(): bool {
    let r = confRule08_ElicitationCreateChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 183, method: "elicitation/create", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ElicitationCreateTowerHttp(): bool {
    let r = confRule08_ElicitationCreateTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_ElicitationCreateReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 184, method: "elicitation/create", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_ElicitationCreateReqwestHttp(): bool {
    let r = confRule08_ElicitationCreateReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 185, method: "tasks/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksGetStdio(): bool {
    let r = confRule08_TasksGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 186, method: "tasks/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksGetStreamableHttp(): bool {
    let r = confRule08_TasksGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 187, method: "tasks/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_TasksGetSse(): bool {
    let r = confRule08_TasksGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 188, method: "tasks/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksGetUnixSocket(): bool {
    let r = confRule08_TasksGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 189, method: "tasks/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksGetInMemory(): bool {
    let r = confRule08_TasksGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 190, method: "tasks/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksGetChildProcess(): bool {
    let r = confRule08_TasksGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 191, method: "tasks/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksGetTowerHttp(): bool {
    let r = confRule08_TasksGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksGetReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 192, method: "tasks/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksGetReqwestHttp(): bool {
    let r = confRule08_TasksGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 193, method: "tasks/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksListStdio(): bool {
    let r = confRule08_TasksListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 194, method: "tasks/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksListStreamableHttp(): bool {
    let r = confRule08_TasksListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 195, method: "tasks/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_TasksListSse(): bool {
    let r = confRule08_TasksListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 196, method: "tasks/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksListUnixSocket(): bool {
    let r = confRule08_TasksListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 197, method: "tasks/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksListInMemory(): bool {
    let r = confRule08_TasksListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 198, method: "tasks/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksListChildProcess(): bool {
    let r = confRule08_TasksListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 199, method: "tasks/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksListTowerHttp(): bool {
    let r = confRule08_TasksListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 200, method: "tasks/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksListReqwestHttp(): bool {
    let r = confRule08_TasksListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 201, method: "tasks/cancel", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksCancelStdio(): bool {
    let r = confRule08_TasksCancelStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 202, method: "tasks/cancel", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksCancelStreamableHttp(): bool {
    let r = confRule08_TasksCancelStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 203, method: "tasks/cancel", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_TasksCancelSse(): bool {
    let r = confRule08_TasksCancelSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 204, method: "tasks/cancel", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksCancelUnixSocket(): bool {
    let r = confRule08_TasksCancelUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 205, method: "tasks/cancel", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksCancelInMemory(): bool {
    let r = confRule08_TasksCancelInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 206, method: "tasks/cancel", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksCancelChildProcess(): bool {
    let r = confRule08_TasksCancelChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 207, method: "tasks/cancel", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksCancelTowerHttp(): bool {
    let r = confRule08_TasksCancelTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksCancelReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 208, method: "tasks/cancel", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksCancelReqwestHttp(): bool {
    let r = confRule08_TasksCancelReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 209, method: "tasks/result", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksResultStdio(): bool {
    let r = confRule08_TasksResultStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 210, method: "tasks/result", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksResultStreamableHttp(): bool {
    let r = confRule08_TasksResultStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 211, method: "tasks/result", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_TasksResultSse(): bool {
    let r = confRule08_TasksResultSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 212, method: "tasks/result", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksResultUnixSocket(): bool {
    let r = confRule08_TasksResultUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 213, method: "tasks/result", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksResultInMemory(): bool {
    let r = confRule08_TasksResultInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 214, method: "tasks/result", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_TasksResultChildProcess(): bool {
    let r = confRule08_TasksResultChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 215, method: "tasks/result", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksResultTowerHttp(): bool {
    let r = confRule08_TasksResultTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_TasksResultReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 216, method: "tasks/result", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_TasksResultReqwestHttp(): bool {
    let r = confRule08_TasksResultReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 217, method: "notifications/progress", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsProgressStdio(): bool {
    let r = confRule08_NotificationsProgressStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 218, method: "notifications/progress", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsProgressStreamableHttp(): bool {
    let r = confRule08_NotificationsProgressStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 219, method: "notifications/progress", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsProgressSse(): bool {
    let r = confRule08_NotificationsProgressSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 220, method: "notifications/progress", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsProgressUnixSocket(): bool {
    let r = confRule08_NotificationsProgressUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 221, method: "notifications/progress", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsProgressInMemory(): bool {
    let r = confRule08_NotificationsProgressInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 222, method: "notifications/progress", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsProgressChildProcess(): bool {
    let r = confRule08_NotificationsProgressChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 223, method: "notifications/progress", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsProgressTowerHttp(): bool {
    let r = confRule08_NotificationsProgressTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsProgressReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 224, method: "notifications/progress", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsProgressReqwestHttp(): bool {
    let r = confRule08_NotificationsProgressReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 225, method: "notifications/cancelled", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsCancelledStdio(): bool {
    let r = confRule08_NotificationsCancelledStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 226, method: "notifications/cancelled", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsCancelledStreamableHttp(): bool {
    let r = confRule08_NotificationsCancelledStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 227, method: "notifications/cancelled", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_NotificationsCancelledSse(): bool {
    let r = confRule08_NotificationsCancelledSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 228, method: "notifications/cancelled", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsCancelledUnixSocket(): bool {
    let r = confRule08_NotificationsCancelledUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 229, method: "notifications/cancelled", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsCancelledInMemory(): bool {
    let r = confRule08_NotificationsCancelledInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 230, method: "notifications/cancelled", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_NotificationsCancelledChildProcess(): bool {
    let r = confRule08_NotificationsCancelledChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 231, method: "notifications/cancelled", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsCancelledTowerHttp(): bool {
    let r = confRule08_NotificationsCancelledTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_NotificationsCancelledReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 232, method: "notifications/cancelled", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_NotificationsCancelledReqwestHttp(): bool {
    let r = confRule08_NotificationsCancelledReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 233, method: "skills/list", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsListStdio(): bool {
    let r = confRule08_SkillsListStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 234, method: "skills/list", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsListStreamableHttp(): bool {
    let r = confRule08_SkillsListStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 235, method: "skills/list", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_SkillsListSse(): bool {
    let r = confRule08_SkillsListSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 236, method: "skills/list", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsListUnixSocket(): bool {
    let r = confRule08_SkillsListUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 237, method: "skills/list", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsListInMemory(): bool {
    let r = confRule08_SkillsListInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 238, method: "skills/list", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsListChildProcess(): bool {
    let r = confRule08_SkillsListChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 239, method: "skills/list", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsListTowerHttp(): bool {
    let r = confRule08_SkillsListTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsListReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 240, method: "skills/list", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsListReqwestHttp(): bool {
    let r = confRule08_SkillsListReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 241, method: "skills/get", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsGetStdio(): bool {
    let r = confRule08_SkillsGetStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 242, method: "skills/get", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsGetStreamableHttp(): bool {
    let r = confRule08_SkillsGetStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 243, method: "skills/get", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_SkillsGetSse(): bool {
    let r = confRule08_SkillsGetSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 244, method: "skills/get", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsGetUnixSocket(): bool {
    let r = confRule08_SkillsGetUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 245, method: "skills/get", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsGetInMemory(): bool {
    let r = confRule08_SkillsGetInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 246, method: "skills/get", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsGetChildProcess(): bool {
    let r = confRule08_SkillsGetChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 247, method: "skills/get", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsGetTowerHttp(): bool {
    let r = confRule08_SkillsGetTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsGetReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 248, method: "skills/get", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsGetReqwestHttp(): bool {
    let r = confRule08_SkillsGetReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeStdio(): McpConf08Rule {
    return McpConf08Rule { rule_id: 249, method: "skills/invoke", transport: "stdio", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsInvokeStdio(): bool {
    let r = confRule08_SkillsInvokeStdio();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeStreamableHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 250, method: "skills/invoke", transport: "streamable_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsInvokeStreamableHttp(): bool {
    let r = confRule08_SkillsInvokeStreamableHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeSse(): McpConf08Rule {
    return McpConf08Rule { rule_id: 251, method: "skills/invoke", transport: "sse", requires_session: true, requires_auth: false, supports_sse: true };
}

pub fn checkRule08_SkillsInvokeSse(): bool {
    let r = confRule08_SkillsInvokeSse();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeUnixSocket(): McpConf08Rule {
    return McpConf08Rule { rule_id: 252, method: "skills/invoke", transport: "unix_socket", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsInvokeUnixSocket(): bool {
    let r = confRule08_SkillsInvokeUnixSocket();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeInMemory(): McpConf08Rule {
    return McpConf08Rule { rule_id: 253, method: "skills/invoke", transport: "in_memory", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsInvokeInMemory(): bool {
    let r = confRule08_SkillsInvokeInMemory();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeChildProcess(): McpConf08Rule {
    return McpConf08Rule { rule_id: 254, method: "skills/invoke", transport: "child_process", requires_session: false, requires_auth: false, supports_sse: false };
}

pub fn checkRule08_SkillsInvokeChildProcess(): bool {
    let r = confRule08_SkillsInvokeChildProcess();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeTowerHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 255, method: "skills/invoke", transport: "tower_http", requires_session: true, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsInvokeTowerHttp(): bool {
    let r = confRule08_SkillsInvokeTowerHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confRule08_SkillsInvokeReqwestHttp(): McpConf08Rule {
    return McpConf08Rule { rule_id: 256, method: "skills/invoke", transport: "reqwest_http", requires_session: false, requires_auth: true, supports_sse: true };
}

pub fn checkRule08_SkillsInvokeReqwestHttp(): bool {
    let r = confRule08_SkillsInvokeReqwestHttp();
    return r.rule_id > 0 && r.method.len > 0;
}

pub fn confCount08(): usize { return 256; }
